`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// dmem: lo mismo que rtl/memory/dmem.v, con ocho memorias de IHP de 2048 × 64. Son de un puerto: aquí también se
// escribe a medio ciclo, en la bajada, y la carga que sigue lo ve igual. Se puede porque después de la bajada nada
// cancela una escritura: la deciden la instrucción y lo que el núcleo ya sabía al empezar el ciclo.
// -----------------------------------------------------------------------------
module dmem #(
    parameter WORDS = 32768
)(
    input  wire                     clk,
    input  wire [$clog2(WORDS)-1:0] index,
    input  wire                     read_en,
    output reg  [31:0]              rdata,
    input  wire [3:0]               write_en,
    input  wire [31:0]              wdata
);
    wire        escribe = |write_en;
    wire [31:0] bytes   = {{8{write_en[3]}}, {8{write_en[2]}}, {8{write_en[1]}}, {8{write_en[0]}}};
    wire [31:0] sale [0:15];
    reg  [15:0] cual;                        // La memoria y la mitad que se leyeron, de uno en uno
    always @(negedge clk) if (read_en) cual <= 16'd1 << {index[14:12], index[0]};

    genvar k;
    generate for (k = 0; k < 8; k = k + 1) begin : banco
        RM_IHPSG13_1P_2048x64_c2_bm_bist u (
            .A_CLK(~clk), .A_MEN((read_en | escribe) & index[14:12] == k), .A_WEN(escribe), .A_REN(~escribe), .A_ADDR(index[11:1]), .A_DIN({2{wdata}}),
            .A_BM({bytes & {32{index[0]}}, bytes & {32{~index[0]}}}), .A_DOUT({sale[2*k+1], sale[2*k]}), .A_DLY(1'b1),
            .A_BIST_CLK(1'b0), .A_BIST_EN(1'b0), .A_BIST_MEN(1'b0), .A_BIST_WEN(1'b0), .A_BIST_REN(1'b0), .A_BIST_ADDR(11'd0), .A_BIST_DIN(64'd0), .A_BIST_BM(64'd0));
    end endgenerate

    // Las cuatro memorias de atrás se juntan allá, junto a ellas: por los pasillos pasan 32 cables y no 256
    reg [31:0] atras;
    integer j;
    always @(*) begin
        atras = 32'd0;
        for (j = 8; j < 16; j = j + 1) atras = atras | (sale[j] & {32{cual[j]}});
        rdata = atras;
        for (j = 0; j < 8; j = j + 1) rdata = rdata | (sale[j] & {32{cual[j]}});
    end
endmodule
