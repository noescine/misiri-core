`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// ram: lo mismo que rtl/common/ram.v, con las memorias de IHP. Cada tamaño que usa el circuito tiene la suya; uno
// que no esté aquí queda sin quien dé dato_b, y la síntesis lo dice.
//
// - Las de dos puertos escriben por el A y leen por el B, cada uno con su reloj.
// - La de texturas y la de luces de la gpu son de un puerto: se escriben y se leen con el mismo reloj, y nunca a
//   la vez en algo que importe, porque cargar una textura y dibujar son órdenes distintas.
// - Lo de 8 bits o menos va de cuatro en cuatro por palabra.
// -----------------------------------------------------------------------------
`define A_QUIETO(D, N) .A_DLY(1'b1), .A_BIST_CLK(1'b0), .A_BIST_EN(1'b0), .A_BIST_MEN(1'b0), .A_BIST_WEN(1'b0), .A_BIST_REN(1'b0), \
        .A_BIST_ADDR({D{1'b0}}), .A_BIST_DIN({N{1'b0}}), .A_BIST_BM({N{1'b0}})
`define B_LEE(D, N) .B_WEN(1'b0), .B_REN(1'b1), .B_DIN({N{1'b0}}), .B_BM({N{1'b0}}), .B_DLY(1'b1), .B_BIST_CLK(1'b0), .B_BIST_EN(1'b0), \
        .B_BIST_MEN(1'b0), .B_BIST_WEN(1'b0), .B_BIST_REN(1'b0), .B_BIST_ADDR({D{1'b0}}), .B_BIST_DIN({N{1'b0}}), .B_BIST_BM({N{1'b0}})
module ram #(
    parameter ANCHO   = 8,
    parameter BITS    = 4,
    parameter MEMORIA = "auto"               // Solo para la FPGA
)(
    input  wire             clk_a,
    input  wire             pone,
    input  wire [BITS-1:0]  dir_a,
    input  wire [ANCHO-1:0] dato_a,
    input  wire             clk_b,
    input  wire             lee,
    input  wire [BITS-1:0]  dir_b,
    output wire [ANCHO-1:0] dato_b
);
    localparam PARTE = BITS == 6 ? 22 : 32, PARTES = (ANCHO + PARTE - 1) / PARTE;   // Las de 22 o 32 bits que hacen el ancho
    wire [PARTE*PARTES-1:0] entra = {{PARTE*PARTES-ANCHO{1'b0}}, dato_a}, sale;
    wire [31:0]             cual  = {24'd0, 8'hFF} << {dir_a[1:0], 3'd0};           // El byte que se escribe
    wire [31:0]             igual = {4{{8-(ANCHO % 9){1'b0}}, dato_a[ANCHO > 8 ? 7 : ANCHO-1:0]}};
    genvar k;
    generate case (BITS)
        6: begin : de64
            for (k = 0; k < PARTES; k = k + 1) begin : parte
                RM_IHPSG13_2P_64x22_c2_bm_bist u (
                    .A_CLK(clk_a), .A_MEN(pone), .A_WEN(1'b1), .A_REN(1'b0), .A_ADDR(dir_a), .A_DIN(entra[22*k +: 22]), .A_BM({22{1'b1}}), .A_DOUT(), `A_QUIETO(6, 22),
                    .B_CLK(clk_b), .B_MEN(lee), .B_ADDR(dir_b), .B_DOUT(sale[22*k +: 22]), `B_LEE(6, 22));
            end
            assign dato_b = sale[ANCHO-1:0];
        end
        8: begin : de256
            for (k = 0; k < PARTES; k = k + 1) begin : parte
                RM_IHPSG13_2P_256x32_c2_bm_bist u (
                    .A_CLK(clk_a), .A_MEN(pone), .A_WEN(1'b1), .A_REN(1'b0), .A_ADDR(dir_a), .A_DIN(entra[32*k +: 32]), .A_BM({32{1'b1}}), .A_DOUT(), `A_QUIETO(8, 32),
                    .B_CLK(clk_b), .B_MEN(lee), .B_ADDR(dir_b), .B_DOUT(sale[32*k +: 32]), `B_LEE(8, 32));
            end
            assign dato_b = sale[ANCHO-1:0];
        end
        9: begin : de512
            for (k = 0; k < PARTES; k = k + 1) begin : parte
                RM_IHPSG13_2P_512x32_c2_bm_bist u (
                    .A_CLK(clk_a), .A_MEN(pone), .A_WEN(1'b1), .A_REN(1'b0), .A_ADDR(dir_a), .A_DIN(entra[32*k +: 32]), .A_BM({32{1'b1}}), .A_DOUT(), `A_QUIETO(9, 32),
                    .B_CLK(clk_b), .B_MEN(lee), .B_ADDR(dir_b), .B_DOUT(sale[32*k +: 32]), `B_LEE(9, 32));
            end
            assign dato_b = sale[ANCHO-1:0];
        end
        default: begin : bytes
            // La palabra que sale trae cuatro; cuál de ellos se guarda junto con la lectura
            reg  [1:0]  lado;
            wire [31:0] palabra;
            wire [31:0] corrida = palabra >> {lado, 3'd0};
            always @(posedge clk_b) if (lee) lado <= dir_b[1:0];
            assign dato_b = corrida[ANCHO-1:0];
            case (BITS)
            14: begin : de16k
                reg  [1:0]  banco;
                wire [31:0] de [0:3];
                always @(posedge clk_b) if (lee) banco <= dir_b[13:12];
                for (k = 0; k < 4; k = k + 1) begin : parte
                    RM_IHPSG13_2P_1024x32_c2_bm_bist u (
                        .A_CLK(clk_a), .A_MEN(pone & dir_a[13:12] == k), .A_WEN(1'b1), .A_REN(1'b0), .A_ADDR(dir_a[11:2]), .A_DIN(igual), .A_BM(cual), .A_DOUT(), `A_QUIETO(10, 32),
                        .B_CLK(clk_b), .B_MEN(lee & dir_b[13:12] == k), .B_ADDR(dir_b[11:2]), .B_DOUT(de[k]), `B_LEE(10, 32));
                end
                assign palabra = de[banco];
            end
            13: begin : de8k
                RM_IHPSG13_1P_2048x32_c2_bm_bist u (
                    .A_CLK(clk_a), .A_MEN(pone | lee), .A_WEN(pone), .A_REN(~pone), .A_ADDR(pone ? dir_a[12:2] : dir_b[12:2]), .A_DIN(igual), .A_BM(cual), .A_DOUT(palabra), `A_QUIETO(11, 32));
            end
            11: begin : de2k
                RM_IHPSG13_1P_512x32_c2_bm_bist u (
                    .A_CLK(clk_a), .A_MEN(pone | lee), .A_WEN(pone), .A_REN(~pone), .A_ADDR(pone ? dir_a[10:2] : dir_b[10:2]), .A_DIN(igual), .A_BM(cual), .A_DOUT(palabra), `A_QUIETO(9, 32));
            end
            endcase
        end
    endcase endgenerate
endmodule
