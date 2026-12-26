`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// pantalla: la terminal de texto que dibuja hdmi, del lado del núcleo. Su tamaño y su lugar se
// escogen: de 1 a 240 columnas y de 1 a 67 renglones, con letras de 8×16, 16×32 o 32×64 pixeles,
// en cualquier punto de la imagen de 1920×1080. Al reiniciarse es de 120 × 33 con letras de
// 16×32, desde (0, 12): cubre la imagen completa.
// - Las letras viven en un bloque de RAM de doble puerto de 2^BITS: el núcleo escribe con clk y el
//   video lee con clk_pixel. La letra (f, c) está en ((f + arriba) mod renglones) × columnas + c:
//   subir el texto no copia nada, solo cambia arriba, el renglón de la memoria que se ve arriba.
//   Con 14 cabe cualquier formato; con 11, 2,047 letras: al reiniciarse es de 80 × 25, y pedir más
//   deja las columnas y los renglones como estaban.
// - escribir: un byte, en dato[7:0]. Lo imprimible (0x20 a 0x7E) va en el cursor y lo avanza; de
//   0x7F a 0xFF sale un recuadro. Después de la última columna, lo siguiente va al inicio del
//   renglón de abajo. \r regresa al inicio del renglón, \n baja al inicio del siguiente, \b
//   retrocede y \f borra todo y lleva el cursor a (0, 0). Bajar desde el último renglón sube todo el
//   texto. Los demás caracteres de control no hacen nada.
// - Borrar escribe un espacio por ciclo: un renglón al subir (uno menos si sube con una letra, que
//   ya está en la columna 0) y la terminal completa con \f, al cambiar el formato o al reiniciar.
//   Mientras, ocupada está en 1 y lo que se escribe se pierde.
// - poner_cursor: fila en dato[15:8] y columna en dato[7:0], recortadas a la última; sirve aunque
//   esté ocupada. cursor da fila << 8 | columna.
// - poner_formato: columnas en dato[7:0], renglones en dato[14:8], tamaño de letra en dato[17:16]
//   (0: 8×16, 1: 16×32, 2: 32×64) y opaca en dato[20]: con 1, donde no hay letra se ve negro; con 0,
//   la imagen de atrás. Se recortan a lo que cabe (de 1 a 240, de 1 a 67, a lo más 2), y se borra
//   todo. formato lo da como quedó.
// - poner_lugar: la esquina de arriba a la izquierda, en pixeles: x en dato[10:0] e y en
//   dato[26:16]. No borra nada. Lo que no cabe en la imagen no se ve.
// -----------------------------------------------------------------------------
module pantalla #(
    parameter BITS = 14
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        escribir,
    input  wire        poner_cursor,
    input  wire        poner_formato,
    input  wire        poner_lugar,
    input  wire [26:0] dato,             // Lo más ancho es el lugar: y en [26:16]
    output wire        ocupada,
    output wire [15:0] cursor,
    output wire [31:0] formato,            // {11'd0, opaca, 2'd0, tamano, 1'd0, renglones, columnas}
    output wire [31:0] lugar,              // {5'd0, y, 5'd0, x}
    input  wire        clk_pixel,          // El video
    input  wire [6:0]  renglon,            // De la terminal
    input  wire [7:0]  columna,
    output wire [6:0]  letra               // Dos ciclos de clk_pixel después
);
    localparam [6:0] ESPACIO = 7'h20;
    localparam [7:0] C0 = BITS < 12 ? 80 : 120;    // Al reiniciarse
    localparam [6:0] R0 = BITS < 12 ? 25 : 33;

    reg  [7:0]  columnas;
    reg  [6:0]  renglones;
    reg  [1:0]  tamano;
    reg         opaca;
    reg  [10:0] x0, y0;
    assign formato = {11'd0, opaca, 2'd0, tamano, 1'b0, renglones, columnas};
    assign lugar   = {5'd0, y0, 5'd0, x0};

    reg  [6:0]  arriba;                    // El renglón de la memoria que se ve arriba
    reg  [6:0]  fila;
    reg  [7:0]  col;
    reg         pendiente;                 // Se escribió en la última columna: lo siguiente va abajo
    reg  [BITS-1:0] borra, quedan;         // Lo siguiente que se borra y cuántas letras faltan

    assign ocupada = |quedan;
    assign cursor  = {1'b0, fila, col};

    // El renglón de la memoria de una fila de la terminal
    function [6:0] fisico(input [6:0] f, input [6:0] a, input [6:0] r);
        fisico = ({1'b0, f} + {1'b0, a} >= {1'b0, r}) ? f + a - r : f + a;
    endfunction

    wire [7:0]  b     = dato[7:0];
    wire        toma  = escribir & ~ocupada;
    wire        letra_nueva = toma & (b >= 8'h20);
    wire        abajo = fila == renglones - 7'd1;
    wire [6:0]  arriba_sig = (arriba == renglones - 7'd1) ? 7'd0 : arriba + 7'd1;
    // Una letra después de la última columna va al inicio del renglón de abajo; desde el último, sube
    wire [6:0]  a_letra = pendiente & abajo  ? arriba_sig : arriba;
    wire [6:0]  f_letra = pendiente & ~abajo ? fila + 7'd1 : fila;
    wire [7:0]  c_letra = pendiente ? 8'd0 : col;
    (* use_dsp = "yes" *) wire [BITS-1:0] dir_letra = fisico(f_letra, a_letra, renglones) * columnas + c_letra;
    (* use_dsp = "yes" *) wire [BITS-1:0] todo = renglones * columnas;
    (* use_dsp = "yes" *) wire [BITS-1:0] de_arriba = arriba * columnas;

    // El puerto del núcleo: borrar, si está ocupada, o la letra nueva
    wire            we      = ocupada | letra_nueva;
    wire [BITS-1:0] dir     = ocupada ? borra : dir_letra;
    wire [6:0]      escrita = ocupada ? ESPACIO : (b >= 8'h7F ? 7'h7F : b[6:0]);

    // El formato que se pide, recortado a lo que cabe
    wire [7:0] c_pedidas = (dato[7:0] == 8'd0) ? 8'd1 : (dato[7:0] > 8'd240) ? 8'd240 : dato[7:0];
    wire [6:0] r_pedidos = (dato[14:8] == 7'd0) ? 7'd1 : (dato[14:8] > 7'd67) ? 7'd67 : dato[14:8];

    (* use_dsp = "yes" *) wire [13:0] pedidas = r_pedidos * c_pedidas;
    wire        cabe = ~|(pedidas >> BITS);

    always @(posedge clk) begin
        if (!rst_n) begin
            columnas  <= C0;
            renglones <= R0;
            tamano    <= 2'd1;
            opaca     <= 1'b0;
            x0        <= 11'd0;
            y0        <= 11'd12;
            arriba    <= 7'd0;
            fila      <= 7'd0;
            col       <= 8'd0;
            pendiente <= 1'b0;
            borra     <= 0;
            quedan    <= R0 * C0;
        end else begin
            if (ocupada) begin
                borra  <= borra + 1'b1;
                quedan <= quedan - 1'b1;
            end
            if (poner_lugar) begin
                x0 <= dato[10:0];
                y0 <= dato[26:16];
            end
            if (poner_formato) begin
                if (cabe) begin
                    columnas  <= c_pedidas;
                    renglones <= r_pedidos;
                end
                tamano    <= dato[17] ? 2'd2 : dato[17:16];
                opaca     <= dato[20];
                arriba    <= 7'd0;
                fila      <= 7'd0;
                col       <= 8'd0;
                pendiente <= 1'b0;
                borra     <= 0;
                quedan    <= cabe ? pedidas[BITS-1:0] : todo;
            end else if (poner_cursor) begin
                fila      <= (dato[15:8] >= {1'b0, renglones}) ? renglones - 7'd1 : dato[14:8];
                col       <= (dato[7:0] >= columnas) ? columnas - 8'd1 : dato[7:0];
                pendiente <= 1'b0;
            end else if (letra_nueva) begin
                arriba <= a_letra;
                fila   <= f_letra;
                if (pendiente) begin               // Con una sola columna, la 0 vuelve a ser la última
                    col       <= {7'd0, columnas != 8'd1};
                    pendiente <= columnas == 8'd1;
                    if (abajo) begin               // Subió: se borra el resto del renglón nuevo
                        borra  <= de_arriba + 1'b1;
                        quedan <= columnas - 8'd1;
                    end
                end else if (col == columnas - 8'd1) begin
                    pendiente <= 1'b1;
                end else begin
                    col <= col + 8'd1;
                end
            end else if (toma) begin
                case (b)
                    8'h0D: begin col <= 8'd0; pendiente <= 1'b0; end
                    8'h0A: begin
                        col       <= 8'd0;
                        pendiente <= 1'b0;
                        if (abajo) begin           // El renglón que era el de arriba queda abajo, en blanco
                            arriba <= arriba_sig;
                            borra  <= de_arriba;
                            quedan <= columnas;
                        end else begin
                            fila <= fila + 7'd1;
                        end
                    end
                    8'h08: begin
                        if (pendiente) pendiente <= 1'b0;
                        else if (col != 8'd0) col <= col - 8'd1;
                    end
                    8'h0C: begin
                        arriba    <= 7'd0;
                        fila      <= 7'd0;
                        col       <= 8'd0;
                        pendiente <= 1'b0;
                        borra     <= 0;
                        quedan    <= todo;
                    end
                    default: ;                     // Los demás de control no hacen nada
                endcase
            end
        end
    end

    // ---- El puerto del video: el renglón de la terminal se vuelve el de la memoria, y luego la letra.
    // El formato cruza de clk: si cambia a medio cuadro, ese cuadro puede verse mal
    (* use_dsp = "yes" *) reg [BITS-1:0] base;
    reg  [7:0]      col_1;
    wire [BITS-1:0] vista = base + col_1;
    always @(posedge clk_pixel) begin
        base  <= fisico(renglon, arriba, renglones) * columnas;
        col_1 <= columna;
    end
    ram #(.ANCHO(7), .BITS(BITS), .MEMORIA("block")) u_letras (
        .clk_a (clk),       .pone (we),   .dir_a (dir),   .dato_a (escrita),
        .clk_b (clk_pixel), .lee  (1'b1), .dir_b (vista), .dato_b (letra)
    );
endmodule
