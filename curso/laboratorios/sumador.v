`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 3a. Suma dos números de 4 bits y el acarreo que entra (capítulo 5)
//
// Son cuatro sumadores de un bit en cadena: el acarreo que sale de uno entra al que sigue.
// Hazlo con ^, & y |, sin usar +. Prueba: python3 probar.py 3
// -----------------------------------------------------------------------------
module sumador (
    input  wire [3:0] a,
    input  wire [3:0] b,
    input  wire       ci,              // Acarreo que entra
    output wire [3:0] s,
    output wire       co               // Acarreo que sale
);
    // AQUÍ VA TU CIRCUITO
    assign s  = 4'd0;
    assign co = 1'b0;
endmodule
