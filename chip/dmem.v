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
    output wire [31:0]              rdata,
    input  wire [3:0]               write_en,
    input  wire [31:0]              wdata
);
    wire        escribe = |write_en;
    wire [31:0] bytes   = {{8{write_en[3]}}, {8{write_en[2]}}, {8{write_en[1]}}, {8{write_en[0]}}};
    wire [31:0] sale [0:15];
    reg  [15:0] cual;                        // La memoria y la mitad que se leyeron, de uno en uno
    always @(negedge clk) if (read_en) cual <= 16'd1 << {index[14:12], index[0]};

    // Cada pareja de memorias se junta entre las dos: de ahí salen 32 cables y no 128
    wire [31:0] pareja [0:3];
    assign rdata = pareja[0] | pareja[1] | pareja[2] | pareja[3];

    genvar k;
    generate for (k = 0; k < 4; k = k + 1) begin : junta
        assign pareja[k] = sale[4*k]   & {32{cual[4*k]}}   | sale[4*k+1] & {32{cual[4*k+1]}}
                         | sale[4*k+2] & {32{cual[4*k+2]}} | sale[4*k+3] & {32{cual[4*k+3]}};
    end
    for (k = 0; k < 8; k = k + 1) begin : banco
        RM_IHPSG13_1P_2048x64_c2_bm_bist u (
            .A_CLK(~clk), .A_MEN((read_en | escribe) & index[14:12] == k), .A_WEN(escribe), .A_REN(~escribe), .A_ADDR(index[11:1]), .A_DIN({2{wdata}}),
            .A_BM({bytes & {32{index[0]}}, bytes & {32{~index[0]}}}), .A_DOUT({sale[2*k+1], sale[2*k]}), .A_DLY(1'b1),
            .A_BIST_CLK(1'b0), .A_BIST_EN(1'b0), .A_BIST_MEN(1'b0), .A_BIST_WEN(1'b0), .A_BIST_REN(1'b0), .A_BIST_ADDR(11'd0), .A_BIST_DIN(64'd0), .A_BIST_BM(64'd0));
    end endgenerate
endmodule
