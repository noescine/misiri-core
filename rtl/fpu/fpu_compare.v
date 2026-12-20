`timescale 1ns / 1ps
`include "../common/instructions.v"
// -----------------------------------------------------------------------------
// fpu_compare: lo que se resuelve mirando los bits, sin operar ni redondear:
// comparaciones, mínimo, máximo, copiar signo y clasificar.
// -----------------------------------------------------------------------------
module fpu_compare (
    input  wire [31:0] a,
    input  wire [31:0] b,
    input  wire [5:0]  op,
    input  wire [1:0]  fn,
    output reg  [31:0] result,
    output reg         nv
);
    wire sa = a[31];
    wire sb = b[31];
    wire za = ~|a[30:0];
    wire zb = ~|b[30:0];
    wire ea_ones = &a[30:23];
    wire fa_zero = ~|a[22:0];
    wire ia = ea_ones & fa_zero;
    wire na = ea_ones & ~fa_zero;
    wire nb = &b[30:23] & (|b[22:0]);
    wire xa = na & ~a[22];             // NaN que señala
    wire xb = nb & ~b[22];
    wire normal    = (|a[30:23]) & ~ea_ones;
    wire subnormal = ~(|a[30:23]) & ~fa_zero;

    // Sin el signo, los flotantes se ordenan igual que los enteros
    wire below = (sa != sb) ? sa :                                     // Aquí -0 < +0
                 sa ? (a[30:0] > b[30:0]) : (a[30:0] < b[30:0]);
    wire zeros = za & zb;
    wire eq    = (a == b) | zeros;                                     // Y aquí -0 = +0
    wire lt    = below & ~zeros;
    wire any_nan = na | nb;

    wire take_a = nb | (~na & (below ^ fn[0]));                        // fn = 0: el menor

    always @(*) begin
        nv = 1'b0;
        case (op)
            `FP_SGNJ: result = {fn[1] ? sa ^ sb : sb ^ fn[0], a[30:0]};
            `FP_MINMAX: begin
                result = (na & nb) ? 32'h7FC0_0000 : take_a ? a : b;
                nv     = xa | xb;
            end
            `FP_CMP: begin
                result = {31'd0, ~any_nan & (fn[1] ? eq : lt | (eq & ~fn[0]))};
                nv     = fn[1] ? xa | xb : any_nan;                    // FEQ tolera un NaN común
            end
            default: result = {22'd0,                                  // FCLASS.S: un bit por clase
                na & ~xa, xa,
                ~sa & ia, ~sa & normal, ~sa & subnormal, ~sa & za,
                sa & za, sa & subnormal, sa & normal, sa & ia};
        endcase
    end
endmodule
