`timescale 1ns / 1ps
`include "../common/instructions.v"
// -----------------------------------------------------------------------------
// alu: sumas, restas, comparaciones, lógica y corrimientos.
//
// Un solo sumador hace ADD, SUB, SLT, SLTU y la comparación de los saltos: para
// restar invierte b y suma 1. Un solo desplazador hace los tres corrimientos: para ir
// a la izquierda voltea los bits a la entrada y a la salida.
// -----------------------------------------------------------------------------
module alu (
    input  wire [31:0] a,
    input  wire [31:0] b,
    input  wire [3:0]  alu_op,
    output reg  [31:0] result,
    output wire        eq,             // a == b
    output wire        lt,             // a < b con signo
    output wire        ltu             // a < b sin signo
);
    // ---- Sumador
    wire        sub   = (alu_op == `ALU_SUB) | (alu_op == `ALU_SLT) | (alu_op == `ALU_SLTU);
    wire [31:0] b_sum = b ^ {32{sub}};
    wire [31:0] sum;
    wire        carry;
    assign {carry, sum} = {1'b0, a} + {1'b0, b_sum} + {32'd0, sub};

    // ---- Comparaciones, a partir de a - b
    wire overflow = (a[31] ^ b[31]) & (a[31] ^ sum[31]);
    assign eq  = (a == b);
    assign lt  = sum[31] ^ overflow;
    assign ltu = ~carry;

    // ---- Desplazador a la derecha
    wire        left = (alu_op == `ALU_SLL);
    wire        fill = (alu_op == `ALU_SRA) & a[31];
    wire [31:0] a_rev, right_rev;
    wire [31:0] shift_in = left ? a_rev : a;
    wire [31:0] right    = $signed({fill, shift_in}) >>> b[4:0];
    genvar i;
    generate
        for (i = 0; i < 32; i = i + 1) begin : g_rev
            assign a_rev[i]     = a[31 - i];
            assign right_rev[i] = right[31 - i];
        end
    endgenerate

    always @(*) begin
        case (alu_op)
            `ALU_SLL:            result = right_rev;
            `ALU_SRL, `ALU_SRA:  result = right;
            `ALU_SLT:            result = {31'd0, lt};
            `ALU_SLTU:           result = {31'd0, ltu};
            `ALU_XOR:            result = a ^ b;
            `ALU_OR:             result = a | b;
            `ALU_AND:            result = a & b;
            `ALU_COPY_B:         result = b;
            default:             result = sum;       // ADD, SUB
        endcase
    end
endmodule
