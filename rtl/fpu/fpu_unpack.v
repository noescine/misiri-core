`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// fpu_unpack: separa un flotante en sus campos y dice de qué clase es.
// -----------------------------------------------------------------------------
module fpu_unpack (
    input  wire [31:0] x,
    output wire        sign,
    output wire [7:0]  exp,            // Los subnormales valen 1, como el menor normal
    output wire [23:0] man,            // Con el bit que el formato no guarda; 0 solo si x es cero
    output wire        is_inf,
    output wire        is_nan,
    output wire        is_snan         // NaN que señala: usarlo es una operación inválida
);
    wire exp_zero = ~|x[30:23];
    wire exp_ones = &x[30:23];
    wire frac_zero = ~|x[22:0];

    assign sign    = x[31];
    assign exp     = {x[30:24], x[23] | exp_zero};
    assign man     = {~exp_zero, x[22:0]};
    assign is_inf  = exp_ones & frac_zero;
    assign is_nan  = exp_ones & ~frac_zero;
    assign is_snan = is_nan & ~x[22];
endmodule
