`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// imem: lo mismo que rtl/memory/imem.v, con las memorias de IHP. Son de un puerto, así que el programa está dos
// veces: de una salen las instrucciones, en la subida, y de la otra las constantes, en la bajada. Las dos se
// escriben juntas, y mientras tanto nadie lee: el núcleo está detenido o espera a la flash. Al encender traen basura.
// -----------------------------------------------------------------------------
module imem #(
    parameter WORDS = 8192,
    parameter FILE  = ""                     // Solo para la FPGA
)(
    input  wire                     clk,
    input  wire                     w_en,
    input  wire [$clog2(WORDS)-1:0] w_index,
    input  wire [31:0]              w_data,
    input  wire                     i_en,
    input  wire [$clog2(WORDS)-1:0] i_index,
    output wire [31:0]              i_rdata,
    input  wire                     d_en,
    input  wire [$clog2(WORDS)-1:0] d_index,
    output wire [31:0]              d_rdata
);
    RM_IHPSG13_1P_8192x32_c4 u_instrucciones (
        .A_CLK(clk),  .A_MEN(w_en | i_en), .A_WEN(w_en), .A_REN(1'b1), .A_ADDR(w_en ? w_index : i_index), .A_DIN(w_data), .A_DLY(1'b1), .A_DOUT(i_rdata));
    RM_IHPSG13_1P_8192x32_c4 u_constantes (
        .A_CLK(~clk), .A_MEN(w_en | d_en), .A_WEN(w_en), .A_REN(d_en), .A_ADDR(w_en ? w_index : d_index), .A_DIN(w_data), .A_DLY(1'b1), .A_DOUT(d_rdata));
endmodule
