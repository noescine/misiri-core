`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// multiplier: MUL, MULH, MULHSU y MULHU en un ciclo.
//
// Cada operando se extiende a 33 bits, con su signo o con un 0; así una sola
// multiplicación con signo sirve para las cuatro instrucciones.
// -----------------------------------------------------------------------------
module multiplier (
    input  wire [31:0] a,
    input  wire [31:0] b,
    input  wire [1:0]  op,             // 0 = MUL, 1 = MULH, 2 = MULHSU, 3 = MULHU
    output wire [31:0] result
);
    wire a_signed = (op != 2'd3);
    wire b_signed = ~op[1];

    wire signed [32:0] x = {a_signed & a[31], a};
    wire signed [32:0] y = {b_signed & b[31], b};
    wire signed [63:0] product = x * y;

    assign result = (op == 2'd0) ? product[31:0] : product[63:32];
endmodule
