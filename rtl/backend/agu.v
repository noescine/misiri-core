`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// agu: calcula direcciones, base + desplazamiento, para cargas, almacenamientos y JALR.
//
// Es un sumador aparte del de la ALU porque la memoria de datos toma la dirección a medio
// ciclo: así no espera a que decode elija la operación y los operandos.
// -----------------------------------------------------------------------------
module agu (
    input  wire [31:0] base,
    input  wire [11:0] offset,         // Con signo
    output wire [31:0] addr
);
    assign addr = base + {{20{offset[11]}}, offset};
endmodule
