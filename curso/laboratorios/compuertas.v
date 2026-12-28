`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 1. Compuertas hechas con transistores (capítulo 3)
//
//   nmos nombre (salida, entrada, puerta);   conduce con la puerta en 1: sirve para bajar a gnd
//   pmos nombre (salida, entrada, puerta);   conduce con la puerta en 0: sirve para subir a vdd
//
// El inversor ya está. Haz las otras cuatro. Prueba: python3 probar.py 1
// -----------------------------------------------------------------------------
module inversor (output wire y, input wire a);
    supply1 vdd;
    supply0 gnd;
    pmos p1 (y, vdd, a);
    nmos n1 (y, gnd, a);
endmodule

// y = 0 solo si las dos entradas son 1. Cuatro transistores
module nand2 (output wire y, input wire a, input wire b);
    supply1 vdd;
    supply0 gnd;
    // AQUÍ VA TU CIRCUITO
endmodule

// y = 1 solo si las dos entradas son 0. Cuatro transistores
module nor2 (output wire y, input wire a, input wire b);
    supply1 vdd;
    supply0 gnd;
    // AQUÍ VA TU CIRCUITO
endmodule

// y = 1 si las entradas son distintas. Se puede armar con cuatro nand2
module xor2 (output wire y, input wire a, input wire b);
    // AQUÍ VA TU CIRCUITO
endmodule

// y = a si s = 0; y = b si s = 1. Con inversor y nand2
module mux2 (output wire y, input wire a, input wire b, input wire s);
    // AQUÍ VA TU CIRCUITO
endmodule
