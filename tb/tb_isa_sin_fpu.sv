`timescale 1ns / 1ps
// tb_isa con el núcleo sin FPU: las instrucciones de punto flotante y sus CSR deben ser ilegales
module tb_isa_sin_fpu;
    tb_isa #(.FPU(0)) prueba ();
endmodule
