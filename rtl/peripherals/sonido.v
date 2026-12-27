`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// sonido: una cola de 256 muestras de dos canales que toca una cada PASO ciclos: 60 MHz / 1250 = 48,000 por
// segundo, exactas. El programa la llena y no tiene que atender cada muestra.
//
// - Una muestra son dos números de 16 bits con signo: el canal izquierdo en 15:0 y el derecho en 31:16.
// - libres dice cuántas caben. Con la cola llena, quien escribe espera a que haya lugar.
// - irq sube cada vez que toca y quedan 128 muestras o menos; baja con ack. Hasta que se escribe la primera, nunca.
//   Vacía, se queda en la última.
// - Para HDMI, muestra es la que suena, tomada cada PASO ciclos, y cambia se voltea con cada una. Ese paso no se detiene con
//   el reset: mientras se carga un programa, el monitor recibe silencio. El de la cola sí empieza con el programa, que así
//   tarda siempre lo mismo.
// - Cada salida es un solo bit, que está en 1 la parte del tiempo que dice la muestra (sigma-delta de primer
//   orden, con un bit cada cuatro ciclos): un filtro RC la vuelve voltaje.
// -----------------------------------------------------------------------------
module sonido #(
    parameter PASO = 1250
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        escribir,       // Se sostiene mientras llena esté en 1
    input  wire [31:0] dato,
    output wire        llena,
    output wire [8:0]  libres,
    output reg         izquierda,
    output reg         derecha,
    output reg  [31:0] muestra,
    output reg         cambia,
    output reg         irq,
    input  wire        ack
);
    reg  [7:0]  pone, saca;
    reg  [8:0]  hay;
    reg         usada;                 // Ya se escribió la primera
    reg  [$clog2(PASO)-1:0] t;
    reg         toco;                  // Ya sonó la primera; antes, silencio
    wire [31:0] tocada;
    wire [31:0] actual = tocada & {32{toco}};      // La que suena
    wire        toca = t == PASO - 1;
    wire        sale = toca & (hay != 9'd0);
    wire        mete = escribir & ~llena;
    assign llena  = hay[8];
    assign libres = 9'd256 - hay;
    ram #(.ANCHO(32), .BITS(8), .MEMORIA("distributed")) u_cola (
        .clk_a (clk), .pone (mete), .dir_a (pone), .dato_a (dato),
        .clk_b (clk), .lee  (sale), .dir_b (saca), .dato_b (tocada)
    );

    reg  [$clog2(PASO)-1:0] t_hdmi;
    initial {t_hdmi, cambia} = 0;
    always @(posedge clk) begin
        t_hdmi <= t_hdmi + 1'b1;
        if (t_hdmi == PASO - 1) begin
            t_hdmi  <= 0;
            muestra <= actual;
            cambia  <= ~cambia;
        end
    end

    // Con el signo volteado, la muestra es la parte del tiempo en 1: de 0 a 65535 de cada 65536
    reg  [1:0]  fase;
    reg  [15:0] resto_i, resto_d;
    always @(posedge clk) begin
        if (!rst_n) begin
            pone   <= 8'd0;
            saca   <= 8'd0;
            hay    <= 9'd0;
            usada  <= 1'b0;
            t      <= 0;
            toco   <= 1'b0;
            irq    <= 1'b0;
            fase   <= 2'd0;
            {izquierda, resto_i} <= 17'd0;
            {derecha, resto_d}   <= 17'd0;
        end else begin
            t <= toca ? 0 : t + 1'b1;
            if (mete) pone <= pone + 8'd1;
            if (sale) begin
                saca <= saca + 8'd1;
                toco <= 1'b1;
            end
            hay <= hay + {8'd0, mete} - {8'd0, sale};
            usada <= usada | mete;
            irq   <= (toca & usada & (hay <= 9'd129)) | (irq & ~ack);
            fase <= fase + 2'd1;
            if (fase == 2'd0) begin
                {izquierda, resto_i} <= resto_i + {1'b0, ~actual[15], actual[14:0]};
                {derecha, resto_d}   <= resto_d + {1'b0, ~actual[31], actual[30:16]};
            end
        end
    end
endmodule
