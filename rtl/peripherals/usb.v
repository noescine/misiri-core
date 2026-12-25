`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// usb: el FT232H de la placa en FIFO 245 asíncrono. En la PC sale como otro puerto serie, y la
// velocidad que se le ponga no importa. Del lado del núcleo se ve como la UART.
//
// - Mandar: con `enviar` en 1 y `ocupada` en 0, `dato_tx` se guarda y sale en cuanto el chip tiene
//   lugar (TXE# en 0). Después de un \n, SIWU# baja para que el chip lo mande ya y no espere a
//   juntar un paquete. Si la PC no lee y el chip sigue lleno ESPERA ciclos, lo guardado y todo lo
//   que se mande se descarta sin esperar hasta que vuelva a haber lugar: un programa nunca se
//   queda esperando a una PC que no está.
// - Recibir: con RXF# en 0, lee un byte. Entra a una cola de 16 como la de la UART (`recibido`,
//   `dato_rx`, `leido`) y `llego` dura un ciclo con él en `ultimo`. Con la cola llena, los demás
//   esperan en el chip, que detiene a la PC; si en ESPERA ciclos nadie lee, se descartan hasta que
//   haya lugar: así el cargador ve su marca aunque el programa no lea lo que le llega.
// - Tiempos: RD# y WR# bajan 3 ciclos (50 ns); el dato a escribir está en el bus un ciclo antes y
//   uno después de WR#, y el bus solo se maneja para escribir. RXF# y TXE# pasan por dos registros,
//   y después de cada RD# o WR# se esperan los ciclos para que esos registros ya vean lo que el
//   chip contestó a él. Un byte cada 9 o 10 ciclos: unos 6 MB/s.
// -----------------------------------------------------------------------------
module usb #(
    parameter ESPERA = 524288                // 8.7 ms con el chip, o la cola, llenos antes de empezar a descartar
)(
    input  wire       clk,
    input  wire       rst_n,
    input  wire       enviar,
    input  wire [7:0] dato_tx,
    output wire       ocupada,
    input  wire       leido,
    output wire [7:0] dato_rx,
    output wire       recibido,
    output reg        llego,
    output reg  [7:0] ultimo,

    input  wire [7:0] d_entra,               // Del FT232H y hacia él: con maneja en 1, el bus lleva d_sale
    output wire [7:0] d_sale,
    output reg        maneja,
    input  wire       rxf_n,                 // 0: la PC mandó algo
    input  wire       txe_n,                 // 0: cabe un byte hacia la PC
    output reg        rd_n,
    output reg        wr_n,
    output reg        siwu_n
);
    localparam [1:0] REPOSO = 2'd0, ESCRIBE = 2'd1, LEE = 2'd2;

    (* ASYNC_REG = "TRUE" *) reg [1:0] s_rxf, s_txe;
    wire hay   = ~s_rxf[1];
    wire libre = ~s_txe[1];

    reg [1:0] accion;
    reg [2:0] paso;
    reg       nueva;                         // Lo que sale es un \n
    reg [7:0] sale, guardado;
    reg       pendiente, tirando, ignora;    // tirando: lo que se manda se descarta; ignora: lo que llega
    reg [$clog2(ESPERA)-1:0] lleno;          // Ciclos con algo guardado y el chip lleno
    reg [$clog2(ESPERA)-1:0] sin_leer;       // Ciclos con algo en el chip y la cola llena
    assign d_sale  = sale;
    assign ocupada = pendiente & ~tirando;
    wire   empieza = accion == REPOSO && pendiente && libre && !tirando;

    // ---- La cola, como en uart. Los índices llevan un bit de más: iguales es vacía
    reg [7:0] cola [0:15];
    reg [4:0] pone, saca;
    wire      vacia = pone == saca;
    wire      llena = pone == {~saca[4], saca[3:0]};
    wire      toma  = accion == LEE && paso == 3'd2;
    assign recibido = !vacia;
    assign dato_rx  = cola[saca[3:0]];
    always @(posedge clk) if (rst_n && toma && !llena) cola[pone[3:0]] <= d_entra;

    always @(posedge clk) begin
        if (!rst_n) begin
            s_rxf     <= 2'b11;
            s_txe     <= 2'b11;
            accion    <= REPOSO;
            paso      <= 3'd0;
            maneja    <= 1'b0;
            nueva     <= 1'b0;
            sale      <= 8'd0;
            guardado  <= 8'd0;
            pendiente <= 1'b0;
            tirando   <= 1'b0;
            ignora    <= 1'b0;
            lleno     <= 0;
            sin_leer  <= 0;
            rd_n      <= 1'b1;
            wr_n      <= 1'b1;
            siwu_n    <= 1'b1;
            llego     <= 1'b0;
            ultimo    <= 8'd0;
            pone      <= 5'd0;
            saca      <= 5'd0;
        end else begin
            s_rxf <= {s_rxf[0], rxf_n};
            s_txe <= {s_txe[0], txe_n};
            llego <= 1'b0;
            if (leido && !vacia) saca <= saca + 5'd1;

            // La PC no lee: después de ESPERA ciclos se descarta hasta que haya lugar
            lleno <= (pendiente && !libre && !tirando) ? lleno + 1'b1 : 0;
            if (libre) tirando <= 1'b0;
            else if (lleno == ESPERA - 1) tirando <= 1'b1;
            // El programa no lee: lo mismo
            sin_leer <= (hay && llena && !ignora) ? sin_leer + 1'b1 : 0;
            if (!llena) ignora <= 1'b0;
            else if (sin_leer == ESPERA - 1) ignora <= 1'b1;

            if (empieza || tirando) pendiente <= 1'b0;
            if (enviar && !pendiente && !tirando) begin
                pendiente <= 1'b1;
                guardado  <= dato_tx;
            end

            case (accion)
                REPOSO:
                    if (empieza) begin
                        accion <= ESCRIBE;
                        maneja <= 1'b1;
                        sale   <= guardado;
                        nueva  <= guardado == 8'h0A;
                        paso   <= 3'd0;
                    end else if (hay && (!llena || ignora)) begin
                        accion <= LEE;
                        rd_n   <= 1'b0;
                        paso   <= 3'd0;
                    end
                ESCRIBE: begin                   // 0: dato; 1-3: WR#; 4: dato; 5-6: SIWU#, si fue \n
                    paso <= paso + 3'd1;
                    if (paso == 3'd0) wr_n <= 1'b0;
                    if (paso == 3'd3) wr_n <= 1'b1;
                    if (paso == 3'd4) begin maneja <= 1'b0; siwu_n <= ~nueva; end
                    if (paso == 3'd6) begin siwu_n <= 1'b1; accion <= REPOSO; end
                end
                default: begin                   // LEE. 0-2: RD#, y el dato se toma al final; 3-5: RXF# sube
                    paso <= paso + 3'd1;
                    if (toma) begin
                        rd_n   <= 1'b1;
                        llego  <= 1'b1;
                        ultimo <= d_entra;
                        if (!llena) pone <= pone + 5'd1;
                    end
                    if (paso == 3'd5) accion <= REPOSO;
                end
            endcase
        end
    end
endmodule
