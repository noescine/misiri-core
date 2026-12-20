`timescale 1ns / 1ps
`ifndef MISIRI_BRANCH_UNIT_V
`define MISIRI_BRANCH_UNIT_V

// -----------------------------------------------------------------------------
// branch_unit.v
// Proyecto: MISIRI Core
// Descripción:
//  Decide si un branch RV32I es tomado o no.
//  Usa flags provenientes de la ALU.
// -----------------------------------------------------------------------------

module branch_unit (
    input  wire       is_branch,    // 1 solo en instrucciones de salto condicional
    input  wire [2:0] branch_type,
    input  wire       flag_zero,
    input  wire       flag_neg,
    input  wire       flag_carry,   // en una resta, 1 = no hubo prestamo (a >= b sin signo)
    input  wire       flag_ovf,
    output reg        branch_taken
);

    // El signo de a - b se invierte cuando la resta desborda
    wire less_signed = flag_neg ^ flag_ovf;

    always @(*) begin
        // branch_type vale 000 (BEQ) en las demas instrucciones: sin is_branch,
        // cualquier resultado en 0 se tomaria como un salto y detendria el PC.
        if (!is_branch)
            branch_taken = 1'b0;
        else case (branch_type)
            3'b000: branch_taken = flag_zero;             // BEQ
            3'b001: branch_taken = ~flag_zero;            // BNE
            3'b100: branch_taken = less_signed;           // BLT
            3'b101: branch_taken = ~less_signed;          // BGE
            3'b110: branch_taken = ~flag_carry;           // BLTU
            3'b111: branch_taken = flag_carry;            // BGEU
            default: branch_taken = 1'b0;                 // No branch
        endcase
    end

endmodule

`endif
