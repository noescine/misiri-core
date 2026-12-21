`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// hdmi: una imagen fija de 640×480 a 60 Hz por HDMI (señal DVI, sin audio): borde blanco de un
// píxel y ocho barras de 80 píxeles (blanco, amarillo, cian, verde, magenta, rojo, azul, negro).
// - Cada línea son 800 píxeles: 640 de imagen, 16 de pórtico, 96 de sincronía y 48 de pórtico.
//   Cada cuadro, 525 líneas: 480, 10, 2 y 33. Las dos sincronías son negativas.
// - Con clk_pixel a 25 MHz da 59.5 cuadros por segundo; el estándar pide 25.175 MHz, y los
//   monitores aceptan los dos.
// - Da un símbolo TMDS por canal y por ciclo, para un serializador cada uno: azul (con las
//   sincronías en su control), verde y rojo. Un cuarto par lleva el reloj, 0000011111.
// -----------------------------------------------------------------------------
module hdmi (
    input  wire       clk_pixel,          // 25 MHz
    input  wire       rst_n,
    output wire [9:0] azul,               // Canal 0
    output wire [9:0] verde,              // Canal 1
    output wire [9:0] rojo                // Canal 2
);
    reg [9:0] x, y;
    always @(posedge clk_pixel) begin
        if (!rst_n) begin
            x <= 10'd0;
            y <= 10'd0;
        end else if (x == 10'd799) begin
            x <= 10'd0;
            y <= (y == 10'd524) ? 10'd0 : y + 10'd1;
        end else begin
            x <= x + 10'd1;
        end
    end

    wire       de      = x < 10'd640 && y < 10'd480;
    wire       hsync_n = !(x >= 10'd656 && x < 10'd752);
    wire       vsync_n = !(y >= 10'd490 && y < 10'd492);
    wire       borde   = x == 10'd0 || x == 10'd639 || y == 10'd0 || y == 10'd479;
    wire [2:0] barra   = x / 10'd80;
    wire [2:0] rgb     = borde ? 3'b111 : {~barra[1], ~barra[2], ~barra[0]};

    tmds u_azul  (.clk(clk_pixel), .rst_n(rst_n), .de(de), .dato({8{rgb[0]}}), .control({vsync_n, hsync_n}), .simbolo(azul));
    tmds u_verde (.clk(clk_pixel), .rst_n(rst_n), .de(de), .dato({8{rgb[1]}}), .control(2'b00), .simbolo(verde));
    tmds u_rojo  (.clk(clk_pixel), .rst_n(rst_n), .de(de), .dato({8{rgb[2]}}), .control(2'b00), .simbolo(rojo));
endmodule
