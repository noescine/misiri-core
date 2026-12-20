`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// branch_unit: decide si un salto condicional se toma.
//
// branch_type es funct3: los bits 2 y 1 eligen la comparación y el bit 0 la invierte.
// -----------------------------------------------------------------------------
module branch_unit (
    input  wire       is_branch,
    input  wire [2:0] branch_type,
    input  wire       eq,
    input  wire       lt,
    input  wire       ltu,
    output wire       branch_taken
);
    wire cond = ~branch_type[2] ? eq :      // BEQ, BNE
                ~branch_type[1] ? lt :      // BLT, BGE
                ltu;                        // BLTU, BGEU

    assign branch_taken = is_branch & (cond ^ branch_type[0]);
endmodule
