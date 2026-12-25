`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// cargador: recibe un programa por la UART o por el USB y lo escribe en imem, sin Vivado. Viene del
// boceto UART_Controller (su modo de programación), con la marca de fin cambiada por un tamaño y una suma.
//
// 1. La PC manda la marca A5 5A C3 3C por cualquiera de los dos. El cargador detiene el núcleo en reset
//    y contesta "STRT\r\n" por el mismo (`usb` dice cuál), y hasta acabar solo escucha ese.
// 2. La PC espera esa respuesta y manda el número de palabras (de 1 a WORDS), las palabras y su
//    suma (módulo 2^32). Cada número va en 4 bytes, del menos significativo al más, como en memoria.
// 3. Si la suma cuadra, contesta "RDY\r\n" y suelta el núcleo, que empieza en 0. Si no, o si el
//    número de palabras no cabe, o si a media carga pasan SILENCIO ciclos sin un byte (se cortó el
//    cable), contesta "ERR\r\n" y lo deja detenido hasta otra carga o el botón de reset.
// `usb` se queda con el canal de la última carga, y el reset no lo cambia: al encender es la UART.
// La marca solo se busca entre cargas: dentro de un programa puede aparecer sin problema.
// -----------------------------------------------------------------------------
module cargador #(
    parameter WORDS    = 8192,
    parameter SILENCIO = 30000000            // Ciclos sin un byte a media carga antes de dejarla con ERR
)(
    input  wire                     clk,
    input  wire                     encendido,      // 0 solo al encender
    input  wire                     rst_n,
    input  wire                     llego,          // Llegó un byte por la UART
    input  wire [7:0]               byte_rx,
    input  wire                     llego_usb,      // Llegó un byte por el USB
    input  wire [7:0]               byte_usb,
    input  wire                     ocupada,        // El canal de `usb` está mandando
    output reg                      usb,            // 1: la carga va, o fue, por el USB; 0, por la UART
    output wire                     enviar,
    output wire [7:0]               dato_tx,
    output reg                      cargando,       // Núcleo detenido; la UART es del cargador
    output reg                      carga_we,
    output reg  [$clog2(WORDS)-1:0] carga_indice,
    output reg  [31:0]              carga_dato
);
    localparam [31:0] MARCA = 32'hA55AC33C;
    localparam [1:0]  ESPERA = 2'd0, CUENTA = 2'd1, PALABRAS = 2'd2, SUMA = 2'd3;
    localparam [1:0]  NADA = 2'd0, STRT = 2'd1, RDY = 2'd2, ERR = 2'd3;

    reg  [1:0]  estado;
    reg  [31:0] ultimos, ultimos_usb;    // Los últimos cuatro bytes de cada uno; el más nuevo abajo
    reg  [1:0]  k;                       // Bytes que van de la palabra
    reg  [$clog2(WORDS):0] faltan;
    reg  [31:0] suma;
    reg  [1:0]  mensaje;
    reg  [2:0]  pos;
    reg         soltar;                  // Al terminar RDY, soltar el núcleo
    reg  [$clog2(SILENCIO + 1)-1:0] calla;   // Ciclos sin un byte a media carga
    wire        llega   = usb ? llego_usb : llego;
    wire [7:0]  b       = usb ? byte_usb : byte_rx;
    wire [31:0] antes   = usb ? ultimos_usb : ultimos;
    wire [31:0] palabra = {b, antes[7:0], antes[15:8], antes[23:16]};

    function [7:0] letra;
        input [1:0] m;
        input [2:0] p;
        case ({m, p})
            {STRT, 3'd0}: letra = "S";  {STRT, 3'd1}: letra = "T";  {STRT, 3'd2}: letra = "R";
            {STRT, 3'd3}: letra = "T";  {STRT, 3'd4}: letra = 8'h0D;
            {RDY,  3'd0}: letra = "R";  {RDY,  3'd1}: letra = "D";  {RDY,  3'd2}: letra = "Y";
            {RDY,  3'd3}: letra = 8'h0D;
            {ERR,  3'd0}: letra = "E";  {ERR,  3'd1}: letra = "R";  {ERR,  3'd2}: letra = "R";
            {ERR,  3'd3}: letra = 8'h0D;
            default:      letra = 8'h0A;
        endcase
    endfunction

    assign enviar  = (mensaje != NADA) & ~ocupada;
    assign dato_tx = letra(mensaje, pos);
    wire   ultima  = pos == ((mensaje == STRT) ? 3'd5 : 3'd4);

    always @(posedge clk) begin
        if (!encendido) usb <= 1'b0;
        if (!rst_n) begin
            estado       <= ESPERA;
            ultimos      <= 32'd0;
            ultimos_usb  <= 32'd0;
            k            <= 2'd0;
            faltan       <= 0;
            suma         <= 32'd0;
            mensaje      <= NADA;
            pos          <= 3'd0;
            soltar       <= 1'b0;
            calla        <= 0;
            cargando     <= 1'b0;
            carga_we     <= 1'b0;
            carga_indice <= 0;
            carga_dato   <= 32'd0;
        end else begin
            carga_we <= 1'b0;
            calla    <= (llega || estado == ESPERA) ? 0 : calla + 1'b1;

            // La PC dejó de mandar a la mitad (se desconectó el cable): ERR, y otra vez a esperar la marca.
            // SILENCIO es mayor que lo que tarda STRT, así que no corta un mensaje
            if (estado != ESPERA && !llega && calla == SILENCIO - 1) begin
                estado  <= ESPERA;
                mensaje <= ERR;
            end

            if (enviar) begin
                if (ultima) begin
                    mensaje <= NADA;
                    pos     <= 3'd0;
                    if (soltar) begin
                        soltar   <= 1'b0;
                        cargando <= 1'b0;
                    end
                end else begin
                    pos <= pos + 3'd1;
                end
            end

            if (llego)     ultimos     <= {ultimos[23:0], byte_rx};
            if (llego_usb) ultimos_usb <= {ultimos_usb[23:0], byte_usb};
            if (estado == ESPERA) begin
                if ((llego && {ultimos[23:0], byte_rx} == MARCA) || (llego_usb && {ultimos_usb[23:0], byte_usb} == MARCA)) begin
                    usb      <= !(llego && {ultimos[23:0], byte_rx} == MARCA);   // Si llega por los dos, la UART
                    cargando <= 1'b1;
                    estado   <= CUENTA;
                    k        <= 2'd0;
                    mensaje  <= STRT;
                end
            end else if (llega) begin
                k <= k + 2'd1;
                if (k == 2'd3) case (estado)
                    CUENTA:
                        if (palabra == 32'd0 || palabra > WORDS) begin
                            estado  <= ESPERA;
                            mensaje <= ERR;
                        end else begin
                            faltan       <= palabra[$clog2(WORDS):0];
                            carga_indice <= {$clog2(WORDS){1'b1}};   // La primera palabra va a 0
                            suma         <= 32'd0;
                            estado       <= PALABRAS;
                        end
                    PALABRAS: begin
                        carga_we     <= 1'b1;
                        carga_dato   <= palabra;
                        carga_indice <= carga_indice + 1'b1;
                        suma         <= suma + palabra;
                        faltan       <= faltan - 1'b1;
                        if (faltan == 1) estado <= SUMA;
                    end
                    default: begin                                     // SUMA
                        estado  <= ESPERA;
                        mensaje <= (palabra == suma) ? RDY : ERR;
                        soltar  <= palabra == suma;
                    end
                endcase
            end
        end
    end
endmodule
