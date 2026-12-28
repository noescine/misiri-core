`timescale 1ns / 1ps
`include "instrucciones.v"
// -----------------------------------------------------------------------------
// Laboratorio 3b. La ALU: todas las cuentas de Chapulín con un solo sumador (capítulo 5)
//
// Cada operación escoge qué entra a sumarse con a, y con qué acarreo:
//   ALU_ADD: b y c                ALU_DAA: 6 si c = 1 o a > 9; si no, 0
//   ALU_SUB: b volteado y c       ALU_DAS: 10 si c = 0; si no, 0
//   ALU_ADI: b y 0                ALU_COPIA, ALU_CLC y ALU_STC no suman
// Prueba: python3 probar.py 3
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

    always @(*) begin
        b_sum  = b;
        ci     = 1'b0;
        c_next = co;
        case (alu_op)
            `ALU_ADD: ci = c;
            // AQUÍ VAN LAS DEMÁS
            default: ;
        endcase
    end
endmodule
