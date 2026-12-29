`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 1, resuelto. Compuertas hechas con transistores
//
// Cada una tiene dos mitades que nunca conducen a la vez: los pmos conectan la salida con vdd; los nmos, con gnd.
// -----------------------------------------------------------------------------
module inversor (output wire y, input wire a);
    supply1 vdd;
    supply0 gnd;
    pmos p1 (y, vdd, a);
    nmos n1 (y, gnd, a);
endmodule

// Los pmos, lado a lado: con cualquier entrada en 0, y sube. Los nmos, uno tras otro: y baja solo si las dos están en 1
module nand2 (output wire y, input wire a, input wire b);
    supply1 vdd;
    supply0 gnd;
    wire    medio;
    pmos p1 (y, vdd, a);
    pmos p2 (y, vdd, b);
    nmos n1 (y, medio, a);
    nmos n2 (medio, gnd, b);
endmodule

// Al revés que la nand2
module nor2 (output wire y, input wire a, input wire b);
    supply1 vdd;
    supply0 gnd;
    wire    medio;
    pmos p1 (medio, vdd, a);
    pmos p2 (y, medio, b);
    nmos n1 (y, gnd, a);
    nmos n2 (y, gnd, b);
endmodule

module xor2 (output wire y, input wire a, input wire b);
    wire n, na, nb;
    nand2 u1 (n,  a, b);
    nand2 u2 (na, a, n);
    nand2 u3 (nb, b, n);
    nand2 u4 (y,  na, nb);
endmodule

module mux2 (output wire y, input wire a, input wire b, input wire s);
    wire no_s, na, nb;
    inversor u1 (no_s, s);
    nand2    u2 (na, a, no_s);
    nand2    u3 (nb, b, s);
    nand2    u4 (y, na, nb);
endmodule
