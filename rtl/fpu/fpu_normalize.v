`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// fpu_normalize: sube la mantisa de un subnormal hasta que empieza con 1, que es como la
// necesitan la división y la raíz. Los normales pasan igual.
// -----------------------------------------------------------------------------
module fpu_normalize (
    input  wire [7:0]         exp,
    input  wire [23:0]        man,
    output wire signed [9:0]  exp_n,
    output wire [23:0]        man_n
);
    wire [4:0] zeros;
    lzc #(.GROUPS(2)) u_lzc (.x({man, 8'hFF}), .count(zeros));

    assign man_n = man << zeros;
    assign exp_n = $signed({2'b00, exp}) - $signed({5'd0, zeros});
endmodule
