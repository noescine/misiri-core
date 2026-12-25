`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// hdmi: la imagen y el sonido de HDMI1: 1920×1080 a 30 Hz o 1280×720 a 60. Atrás, la imagen de
// grafico; encima, la terminal de texto de letras blancas que guarda pantalla, con el tamaño, el
// lugar y las letras que ella diga. Donde una letra no tiene punto se ve la imagen, o negro si la
// terminal es opaca.
// - Cada letra es su fuente de 8×16 al tamaño 1, 2 o 4 (tamano 0, 1 o 2).
// - La fuente es unscii-16, de dominio público (viznut.fi/unscii): sus letras 0x20 a 0x7E y, en
//   0x7F, su cuadro blanco (U+25A1). Cada letra son 16 renglones de 8 puntos, el primero arriba;
//   en cada renglón, el bit 7 es el punto de la izquierda.
// - modo 0: cada línea son 2200 píxeles: 1920 de imagen, 88 de pórtico, 44 de sincronía y 148 de
//   pórtico. Cada cuadro, 1125 líneas: 1080, 4, 5 y 36 (CEA-861, formato 34).
// - modo 1: cada línea son 1650 píxeles: 1280, 110, 40 y 220. Cada cuadro, 750 líneas: 720, 5, 5 y
//   20 (CEA-861, formato 4). En los dos modos las sincronías son positivas.
// - modo_pedido llega de otro reloj; modo lo toma al terminar un cuadro, y con el reset vuelve a 0.
// - El sonido va en paquetes (HDMI 1.3, 5.2), dos después de cada renglón, antes de la sincronía: `isla` cuenta
//   sus ciclos. Antes, 8 de aviso, y dos de guarda de cada lado; cada canal lleva 4 bits por ciclo, en símbolos
//   propios (terc4), y en azul siguen yendo las sincronías. Desde que hay paquetes, también cada renglón de la
//   imagen se avisa. Un monitor DVI (con un adaptador) tomaría todo eso por imagen: para él está el modo sin sonido.
// - El estándar pide clk_pixel de 74.25 MHz, para 30 o 60 cuadros por segundo; en la placa es
//   0.04 % más lento.
// - Cada punto tarda tres ciclos: pedir su letra a pantalla (dos) y leer su renglón en la fuente.
//   grafico da su color en dos y aquí espera uno más; las sincronías esperan lo mismo, para salir
//   juntas.
// - Da un símbolo TMDS por canal y por ciclo, para un serializador cada uno: azul (con las
//   sincronías en su control), verde y rojo (con los avisos). Un cuarto par lleva el reloj, 0000011111.
// -----------------------------------------------------------------------------
module hdmi (
    input  wire       clk_pixel,          // 74.25 MHz
    input  wire       rst_n,
    input  wire [1:0] modo_pedido,        // Bit 0: 1280×720 a 60 Hz, y no 1920×1080 a 30; bit 1: solo la imagen, sin sonido
    output reg  [1:0] modo,               // El de este cuadro
    input  wire [31:0] muestra,           // El sonido, de otro reloj: quieta desde que cambia se voltea
    input  wire       cambia,
    input  wire [7:0] columnas,           // La terminal: su tamaño y su lugar
    input  wire [6:0] renglones,
    input  wire [1:0] tamano,
    input  wire       opaca,
    input  wire [10:0] x0,
    input  wire [10:0] y0,
    output wire [6:0] renglon,            // La letra que se dibuja; llega dos ciclos después
    output wire [7:0] columna,
    input  wire [6:0] letra,
    output reg  [11:0] x,                 // El punto que se dibuja, para grafico
    output reg  [10:0] y,
    input  wire [23:0] fondo,             // Su color, dos ciclos después: 0xRRGGBB
    output wire [9:0] azul,               // Canal 0
    output wire [9:0] verde,              // Canal 1
    output wire [9:0] rojo                // Canal 2
);
    (* ASYNC_REG = "TRUE" *) reg [1:0] pedido_1, pedido;
    wire x_fin = x == (modo[0] ? 12'd1649 : 12'd2199);
    wire y_fin = y == (modo[0] ? 11'd749 : 11'd1124);
    always @(posedge clk_pixel) begin
        pedido_1 <= modo_pedido;
        pedido   <= pedido_1;
        if (!rst_n) begin
            x <= 12'd0;
            y <= 11'd0;
            modo <= 2'd0;
        end else if (x_fin) begin
            x <= 12'd0;
            if (y_fin) begin
                y <= 11'd0;
                modo <= pedido;
            end else y <= y + 11'd1;
        end else begin
            x <= x + 12'd1;
        end
    end

    wire de    = modo[0] ? x < 12'd1280 && y < 11'd720 : x < 12'd1920 && y < 11'd1080;
    wire hsync = modo[0] ? x >= 12'd1390 && x < 12'd1430 : x >= 12'd2008 && x < 12'd2052;
    wire vsync = modo[0] ? y >= 11'd725 && y < 11'd730 : y >= 11'd1084 && y < 11'd1089;
    // Los últimos 10 ciclos antes de un renglón con imagen: 8 de aviso y 2 de guarda
    wire final_ = !modo[1] && x >= (modo[0] ? 12'd1640 : 12'd2190) && (y_fin || y < (modo[0] ? 11'd719 : 11'd1079));
    wire guarda = final_ && x >= (modo[0] ? 12'd1648 : 12'd2198);
    // La terminal. Su formato cruza de clk: si cambia a medio cuadro, ese cuadro puede verse mal
    wire [12:0] tx = {1'b0, x} - {2'b0, x0};
    wire [12:0] ty = {2'b0, y} - {2'b0, y0};
    wire [12:0] ancho = {5'd0, columnas} << (3 + tamano);
    wire [12:0] alto  = {6'd0, renglones} << (4 + tamano);
    wire texto = !tx[12] && !ty[12] && tx < ancho && ty < alto;
    wire [12:0] tx_t = tx >> tamano, ty_t = ty >> tamano;    // En puntos de la fuente
    assign renglon = ty_t[10:4];
    assign columna = tx_t[10:3];

    // ---- La fuente: 128 letras de 16 renglones; las de control nunca se guardan
    function [127:0] glifo(input [6:0] c);
        case (c)
            7'h20: glifo = 128'h00000000000000000000000000000000;   // espacio
            7'h21: glifo = 128'h00181818181818181800001818000000;   // !
            7'h22: glifo = 128'h00666666000000000000000000000000;   // "
            7'h23: glifo = 128'h00006C6C6CFE6C6C6CFE6C6C6C000000;   // #
            7'h24: glifo = 128'h0018183C666030180C06663C18180000;   // $
            7'h25: glifo = 128'h000006C6CCCC181830306666C6C00000;   // %
            7'h26: glifo = 128'h0000386C6C38307ADECCCCCC76000000;   // &
            7'h27: glifo = 128'h00181818300000000000000000000000;   // '
            7'h28: glifo = 128'h000C18183030303030303018180C0000;   // (
            7'h29: glifo = 128'h003018180C0C0C0C0C0C0C1818300000;   // )
            7'h2A: glifo = 128'h0000000066663CFF3C66660000000000;   // *
            7'h2B: glifo = 128'h000000001818187E1818180000000000;   // +
            7'h2C: glifo = 128'h00000000000000000000381818306000;   // ,
            7'h2D: glifo = 128'h000000000000007E0000000000000000;   // -
            7'h2E: glifo = 128'h00000000000000000000181818000000;   // .
            7'h2F: glifo = 128'h030306060C0C181830306060C0C00000;   // /
            7'h30: glifo = 128'h0000386CC6C6CED6E6C6C66C38000000;   // 0
            7'h31: glifo = 128'h0000183878181818181818187E000000;   // 1
            7'h32: glifo = 128'h00003C666606060C183060607E000000;   // 2
            7'h33: glifo = 128'h00003C666606061C060666663C000000;   // 3
            7'h34: glifo = 128'h00000C1C3C6CCCCCFE0C0C0C0C000000;   // 4
            7'h35: glifo = 128'h00007E6060607C06060666663C000000;   // 5
            7'h36: glifo = 128'h00001C3060607C66666666663C000000;   // 6
            7'h37: glifo = 128'h00007E0606060C0C1818181818000000;   // 7
            7'h38: glifo = 128'h00003C666666763C6E6666663C000000;   // 8
            7'h39: glifo = 128'h00003C666666663E0606060C38000000;   // 9
            7'h3A: glifo = 128'h00000018181800000000181818000000;   // :
            7'h3B: glifo = 128'h00000018181800000000381818306000;   // ;
            7'h3C: glifo = 128'h000000060C18306030180C0600000000;   // <
            7'h3D: glifo = 128'h00000000007E0000007E000000000000;   // =
            7'h3E: glifo = 128'h0000006030180C060C18306000000000;   // >
            7'h3F: glifo = 128'h003C6666060C18181800001818000000;   // ?
            7'h40: glifo = 128'h00007CC6C6C6DEDEDEDCC0C07C000000;   // @
            7'h41: glifo = 128'h0000183C6666667E6666666666000000;   // A
            7'h42: glifo = 128'h00007C6666666C786C6666667C000000;   // B
            7'h43: glifo = 128'h00003C6666606060606066663C000000;   // C
            7'h44: glifo = 128'h0000786C666666666666666C78000000;   // D
            7'h45: glifo = 128'h00007E606060607C606060607E000000;   // E
            7'h46: glifo = 128'h00007E6060607C606060606060000000;   // F
            7'h47: glifo = 128'h00003C666660606E666666663E000000;   // G
            7'h48: glifo = 128'h000066666666667E6666666666000000;   // H
            7'h49: glifo = 128'h00007E1818181818181818187E000000;   // I
            7'h4A: glifo = 128'h0000060606060606060666663C000000;   // J
            7'h4B: glifo = 128'h0000C6C6CCCCD8F0D8CCCCC6C6000000;   // K
            7'h4C: glifo = 128'h0000606060606060606060607E000000;   // L
            7'h4D: glifo = 128'h0000C6EEEEFED6D6C6C6C6C6C6000000;   // M
            7'h4E: glifo = 128'h0000C6C6E6E6F6FEDECECEC6C6000000;   // N
            7'h4F: glifo = 128'h00003C6666666666666666663C000000;   // O
            7'h50: glifo = 128'h00007C666666667C6060606060000000;   // P
            7'h51: glifo = 128'h00003C6666666666666666663C0C0600;   // Q
            7'h52: glifo = 128'h00007C666666667C6C66666666000000;   // R
            7'h53: glifo = 128'h00003C66666030180C0666663C000000;   // S
            7'h54: glifo = 128'h00007E18181818181818181818000000;   // T
            7'h55: glifo = 128'h0000666666666666666666663C000000;   // U
            7'h56: glifo = 128'h0000666666666666663C3C1818000000;   // V
            7'h57: glifo = 128'h0000C6C6C6C6C6D6D6FEEEEEC6000000;   // W
            7'h58: glifo = 128'h0000C3C3663C1818183C66C3C3000000;   // X
            7'h59: glifo = 128'h0000C3C366663C181818181818000000;   // Y
            7'h5A: glifo = 128'h00007E06060C0C18303060607E000000;   // Z
            7'h5B: glifo = 128'h003C30303030303030303030303C0000;   // [
            7'h5C: glifo = 128'hC0C06060303018180C0C060603030000;   // \
            7'h5D: glifo = 128'h003C0C0C0C0C0C0C0C0C0C0C0C3C0000;   // ]
            7'h5E: glifo = 128'h0010386C6CC6C6000000000000000000;   // ^
            7'h5F: glifo = 128'h000000000000000000000000000000FF;   // _
            7'h60: glifo = 128'h0018180C060000000000000000000000;   // `
            7'h61: glifo = 128'h0000000000003C063E6666663E000000;   // a
            7'h62: glifo = 128'h0000606060607C66666666667C000000;   // b
            7'h63: glifo = 128'h0000000000003C66606060663C000000;   // c
            7'h64: glifo = 128'h0000060606063E66666666663E000000;   // d
            7'h65: glifo = 128'h0000000000003C66667E60603C000000;   // e
            7'h66: glifo = 128'h00001E3030307E303030303030000000;   // f
            7'h67: glifo = 128'h0000000000003E66666666663E06067C;   // g
            7'h68: glifo = 128'h0000606060607C666666666666000000;   // h
            7'h69: glifo = 128'h0000181800007818181818181E000000;   // i
            7'h6A: glifo = 128'h00000C0C00000C0C0C0C0C0C0C0C0C78;   // j
            7'h6B: glifo = 128'h00006060606066666C786C6666000000;   // k
            7'h6C: glifo = 128'h0000781818181818181818181E000000;   // l
            7'h6D: glifo = 128'h000000000000CCFED6D6D6D6C6000000;   // m
            7'h6E: glifo = 128'h0000000000007C666666666666000000;   // n
            7'h6F: glifo = 128'h0000000000003C66666666663C000000;   // o
            7'h70: glifo = 128'h0000000000007C66666666667C606060;   // p
            7'h71: glifo = 128'h0000000000003E66666666663E060606;   // q
            7'h72: glifo = 128'h0000000000007C666660606060000000;   // r
            7'h73: glifo = 128'h0000000000003E60603C06067C000000;   // s
            7'h74: glifo = 128'h0000003030307E30303030301E000000;   // t
            7'h75: glifo = 128'h0000000000006666666666663E000000;   // u
            7'h76: glifo = 128'h00000000000066666666663C18000000;   // v
            7'h77: glifo = 128'h000000000000C6C6D6D6D67C6C000000;   // w
            7'h78: glifo = 128'h000000000000C6C66C386CC6C6000000;   // x
            7'h79: glifo = 128'h0000000000006666666666663E06063C;   // y
            7'h7A: glifo = 128'h0000000000007E060C1830607E000000;   // z
            7'h7B: glifo = 128'h000E1818181818F018181818180E0000;   // {
            7'h7C: glifo = 128'h18181818181818181818181818180000;   // |
            7'h7D: glifo = 128'h00E030303030301E3030303030E00000;   // }
            7'h7E: glifo = 128'h0072D69C000000000000000000000000;   // ~
            7'h7F: glifo = 128'h00007E7E66666666666666667E7E0000;   // recuadro
            default: glifo = 128'd0;
        endcase
    endfunction
    (* rom_style = "block" *) reg [7:0] fuente [0:2047];     // {letra, renglón}
    integer i;
    initial for (i = 0; i < 2048; i = i + 1) fuente[i] = glifo(i / 16) >> (8 * (15 - i % 16));

    // ---- Tres ciclos: la letra llega de pantalla en dos, y después su renglón de la fuente
    reg [3:0]  fila_1, fila_2;
    reg [2:0]  punto_1, punto_2, punto_3;  // Columna dentro de la letra
    reg [5:0]  sinc_1, sinc_2, sinc_3;     // {guarda, aviso, texto, de, vsync, hsync}
    reg [7:0]  puntos;
    reg [23:0] fondo_3;
    always @(posedge clk_pixel) begin
        fila_1  <= ty_t[3:0];
        fila_2  <= fila_1;
        punto_1 <= tx_t[2:0];
        punto_2 <= punto_1;
        punto_3 <= punto_2;
        sinc_1  <= {guarda, final_ & ~guarda, texto, de, vsync, hsync};
        sinc_2  <= sinc_1;
        sinc_3  <= sinc_2;
        puntos  <= fuente[{letra, fila_2}];
        fondo_3 <= fondo;
    end
    wire [23:0] tono = (sinc_3[3] & puntos[~punto_3]) ? 24'hFFFFFF
                     : (sinc_3[3] & opaca)            ? 24'h000000 : fondo_3;

    // ---- El sonido. isla va con sinc_3: de F6 a FD, el aviso; FE y FF, la guarda; de 0 a 63, los dos paquetes, y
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
    wire       especial   = sinc_3[5] | orilla | paquete;
    wire [9:0] otro_azul  = terc4(sinc_3[5] ? 4'd8 : {!paquete || isla != 8'd0, !paquete || cabeza, sinc_3[1:0]});
    wire [9:0] otro_verde = paquete ? terc4({{3{copiar & cuerpo[0]}}, cuerpo[0]}) : GUARDA;
    wire [9:0] otro_rojo  = paquete ? terc4({{3{copiar & cuerpo[1]}}, cuerpo[1]}) : sinc_3[5] ? terc4(4'd8) : GUARDA;

    tmds u_azul  (.clk(clk_pixel), .rst_n(rst_n), .de(sinc_3[2]), .dato(tono[7:0]),   .control(sinc_3[1:0]),
                  .especial(especial), .otro(otro_azul), .simbolo(azul));
    tmds u_verde (.clk(clk_pixel), .rst_n(rst_n), .de(sinc_3[2]), .dato(tono[15:8]),  .control({1'b0, sinc_3[4] | aviso}),
                  .especial(especial), .otro(otro_verde), .simbolo(verde));
    tmds u_rojo  (.clk(clk_pixel), .rst_n(rst_n), .de(sinc_3[2]), .dato(tono[23:16]), .control({1'b0, aviso}),
                  .especial(especial), .otro(otro_rojo), .simbolo(rojo));
endmodule
