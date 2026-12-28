`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// sumador: cuatro sumadores de un bit en cadena. El acarreo que sale de uno entra al que sigue.
// -----------------------------------------------------------------------------
module sumador (
    input  wire [3:0] a,
    input  wire [3:0] b,
    input  wire       ci,              // Acarreo que entra
    output wire [3:0] s,
    output wire       co               // Acarreo que sale
);
    wire [4:0] c;                      // c[i] es el acarreo que entra al bit i
    assign c[0] = ci;
    assign co   = c[4];

    genvar i;
    generate
        for (i = 0; i < 4; i = i + 1) begin : g_bit
            assign s[i]     = a[i] ^ b[i] ^ c[i];
            assign c[i + 1] = (a[i] & b[i]) | (c[i] & (a[i] ^ b[i]));
        end
    endgenerate
endmodule
