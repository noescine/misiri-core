`timescale 1ns / 1ps
`include "../common/imm_types.v"
// -----------------------------------------------------------------------------
// imm_gen: junta los bits del inmediato, que cada formato reparte distinto, y
// extiende el signo, que siempre es el bit 31 de la instrucción. El de los
// almacenamientos (tipo S) no pasa por aquí: decode lo manda directo a agu.
// -----------------------------------------------------------------------------
module imm_gen (
    input  wire [31:7] instr,
    input  wire [2:0]  imm_type,
    output reg  [31:0] imm
);
    always @(*) begin
        case (imm_type)
            `IMM_B:  imm = {{20{instr[31]}}, instr[7], instr[30:25], instr[11:8], 1'b0};
            `IMM_U:  imm = {instr[31:12], 12'd0};
            `IMM_J:  imm = {{12{instr[31]}}, instr[19:12], instr[20], instr[30:21], 1'b0};
            `IMM_Z:  imm = {27'd0, instr[19:15]};
            default: imm = {{20{instr[31]}}, instr[31:20]};
        endcase
    end
endmodule
