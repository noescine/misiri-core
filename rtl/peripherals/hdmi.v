`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// hdmi: vuelve la imagen de video y el sonido los símbolos de HDMI1, uno TMDS por canal y por ciclo, para un
// serializador cada uno: azul (con las sincronías en su control), verde y rojo (con los avisos). Un cuarto par
// lleva el reloj, 0000011111.
// - x, y y modo son los de video; tono, de, vsync y hsync, los del punto de hace tres ciclos.
// - El sonido va en paquetes (HDMI 1.3, 5.2), dos después de cada renglón, antes de la sincronía: `isla` cuenta
//   sus ciclos. Antes, 8 de aviso, y dos de guarda de cada lado; cada canal lleva 4 bits por ciclo, en símbolos
//   propios (terc4), y en azul siguen yendo las sincronías. Desde que hay paquetes, también cada renglón de la
//   imagen se avisa. Un monitor DVI (con un adaptador) tomaría todo eso por imagen: para él está el modo sin sonido.
// -----------------------------------------------------------------------------
module hdmi (
    input  wire       clk_pixel,
    input  wire       rst_n,
    input  wire [1:0] modo,
    input  wire [11:0] x,
    input  wire [10:0] y,
    input  wire [23:0] tono,
    input  wire       de,
    input  wire       vsync,
    input  wire       hsync,
    input  wire [31:0] muestra,           // El sonido, de otro reloj: quieta desde que cambia se voltea
    input  wire       cambia,
    output wire [9:0] azul,               // Canal 0
    output wire [9:0] verde,              // Canal 1
    output wire [9:0] rojo                // Canal 2
);
    wire x_fin = x == (modo[0] ? 12'd1649 : 12'd2199);
    wire y_fin = y == (modo[0] ? 11'd749 : 11'd1124);
    // Los últimos 10 ciclos antes de un renglón con imagen: 8 de aviso y 2 de guarda
    wire final_ = !modo[1] && x >= (modo[0] ? 12'd1640 : 12'd2190) && (y_fin || y < (modo[0] ? 11'd719 : 11'd1079));
    wire guarda = final_ && x >= (modo[0] ? 12'd1648 : 12'd2198);
    reg [1:0] antes_1, antes_2, antes_3;   // {guarda, aviso}, tres ciclos después, como la imagen
    always @(posedge clk_pixel) begin
        antes_1 <= {guarda, final_ & ~guarda};
        antes_2 <= antes_1;
        antes_3 <= antes_2;
    end

    // ---- El sonido. isla va con la imagen que llega: de F6 a FD, el aviso; FE y FF, la guarda; de 0 a 63, los dos paquetes, y
    // 64 y 65, la otra guarda. En 66 espera al renglón que sigue
    reg  [7:0] isla;
    always @(posedge clk_pixel) begin
        if (!rst_n) isla <= 8'd66;
        else if (!modo[1] && x == (modo[0] ? 12'd1282 : 12'd1922)) isla <= 8'hF0;
        else if (isla != 8'd66) isla <= isla + 8'd1;
    end
    wire       paquete = isla < 8'd64;
    wire       orilla  = isla[7:1] == 7'h7F || isla[7:1] == 7'h20;
    wire       aviso   = isla >= 8'hF6 && isla < 8'hFE;
    wire       cabeza, copiar;
    wire [1:0] cuerpo;
    paquetes u_paquetes (.clk(clk_pixel), .rst_n(rst_n), .muestra(muestra), .cambia(cambia), .cuadro(x_fin & y_fin),
                         .elige(isla == 8'hFF || isla == 8'd31), .cabeza(cabeza), .cuerpo(cuerpo), .copiar(copiar));

    function [9:0] terc4(input [3:0] n);
        case (n)
            4'd0:    terc4 = 10'b1010011100;
            4'd1:    terc4 = 10'b1001100011;
            4'd2:    terc4 = 10'b1011100100;
            4'd3:    terc4 = 10'b1011100010;
            4'd4:    terc4 = 10'b0101110001;
            4'd5:    terc4 = 10'b0100011110;
            4'd6:    terc4 = 10'b0110001110;
            4'd7:    terc4 = 10'b0100111100;
            4'd8:    terc4 = 10'b1011001100;
            4'd9:    terc4 = 10'b0100111001;
            4'd10:   terc4 = 10'b0110011100;
            4'd11:   terc4 = 10'b1011000110;
            4'd12:   terc4 = 10'b1010001110;
            4'd13:   terc4 = 10'b1001110001;
            4'd14:   terc4 = 10'b0101100011;
            default: terc4 = 10'b1011000011;
        endcase
    endfunction
    localparam [9:0] GUARDA = 10'b0100110011;              // En azul y rojo, la de la imagen es el símbolo del 8
    wire       especial   = antes_3[1] | orilla | paquete;
    wire [9:0] otro_azul  = terc4(antes_3[1] ? 4'd8 : {!paquete || isla != 8'd0, !paquete || cabeza, vsync, hsync});
    wire [9:0] otro_verde = paquete ? terc4({{3{copiar & cuerpo[0]}}, cuerpo[0]}) : GUARDA;
    wire [9:0] otro_rojo  = paquete ? terc4({{3{copiar & cuerpo[1]}}, cuerpo[1]}) : antes_3[1] ? terc4(4'd8) : GUARDA;

    tmds u_azul  (.clk(clk_pixel), .rst_n(rst_n), .de(de), .dato(tono[7:0]),   .control({vsync, hsync}),
                  .especial(especial), .otro(otro_azul), .simbolo(azul));
    tmds u_verde (.clk(clk_pixel), .rst_n(rst_n), .de(de), .dato(tono[15:8]),  .control({1'b0, antes_3[0] | aviso}),
                  .especial(especial), .otro(otro_verde), .simbolo(verde));
    tmds u_rojo  (.clk(clk_pixel), .rst_n(rst_n), .de(de), .dato(tono[23:16]), .control({1'b0, aviso}),
                  .especial(especial), .otro(otro_rojo), .simbolo(rojo));
endmodule
