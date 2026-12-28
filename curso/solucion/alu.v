`timescale 1ns / 1ps
`include "instrucciones.v"
// -----------------------------------------------------------------------------
// alu: todas las cuentas de Chapulín con un solo sumador.
//
// Cada operación escoge qué se le suma a a, y con qué acarreo. Restar es sumar b volteado; el 1 que falta entra por el acarreo.
// -----------------------------------------------------------------------------
module alu (
    input  wire [3:0] a,
    input  wire [3:0] b,
    input  wire       c,               // El acarreo que se guardó
    input  wire [2:0] alu_op,
    output wire [3:0] result,
    output reg        c_next           // El acarreo que queda
);
    reg  [3:0] b_sum;                  // Lo que se le suma a a
    reg        ci;
    wire [3:0] sum;
    wire       co;
    sumador u_sumador (.a(a), .b(b_sum), .ci(ci), .s(sum), .co(co));

    assign result = (alu_op == `ALU_COPIA) ? b : sum;

    wire pasa_de_9 = c | (a > 4'd9);   // Un dígito decimal no llega a tanto: le falta sumar 6
    always @(*) begin
        b_sum  = b;
        ci     = 1'b0;
        c_next = co;
        case (alu_op)
            `ALU_ADD: ci = c;
            `ALU_SUB: begin b_sum = ~b; ci = c; end
            `ALU_DAA: begin b_sum = pasa_de_9 ? 4'd6 : 4'd0; c_next = pasa_de_9; end
            `ALU_DAS: begin b_sum = c ? 4'd0 : 4'd10; c_next = c; end
            `ALU_CLC: c_next = 1'b0;
            `ALU_STC: c_next = 1'b1;
            default: ;                 // ALU_ADI: b, sin acarreo. ALU_COPIA: no suma
        endcase
    end
endmodule
