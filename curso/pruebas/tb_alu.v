`timescale 1ns / 1ps
`include "instrucciones.v"
// Prueba 3: el sumador y la ALU con todas las entradas que existen: 512 y 4,096 casos
module tb_alu;
    reg  [3:0] a, b;
    reg        c;
    reg  [2:0] op;
    wire [3:0] s, result;
    wire       co, c_next;
    sumador u_sumador (.a(a), .b(b), .ci(c), .s(s), .co(co));
    alu     u_alu     (.a(a), .b(b), .c(c), .alu_op(op), .result(result), .c_next(c_next));

    integer k, t, errores = 0;
    reg [3:0] debe;
    reg       debe_c;
    reg [31:0] nombre;

    initial begin
        for (k = 0; k < 512; k = k + 1) begin
            {c, a, b} = k[8:0]; #1; t = a + b + c;
            if ({co, s} !== t[4:0]) begin
                errores = errores + 1;
                if (errores <= 4) $display("sumador: %0d + %0d + %0d dio %0d con acarreo %b; debe dar %0d con %b",
                                           a, b, c, s, co, t[3:0], t[4]);
            end
        end
        for (k = 0; k < 4096; k = k + 1) begin
            {op, c, a, b} = k[11:0]; #1;
            // Lo que debe salir, con cuentas y no con compuertas
            debe_c = c; t = b; nombre = "MOV";
            case (op)
                `ALU_ADD: begin nombre = "ADD"; t = a + b + c;          debe_c = t > 15; end
                `ALU_SUB: begin nombre = "SUB"; t = a - b - (c ? 0 : 1); debe_c = t >= 0; end
                `ALU_ADI: begin nombre = "ADI"; t = a + b;              debe_c = t > 15; end
                `ALU_DAA: begin nombre = "DAA"; debe_c = c || a > 9; t = debe_c ? a + 6 : a; end
                `ALU_DAS: begin nombre = "DAS"; t = c ? a : a - 6; end
                `ALU_CLC: begin nombre = "CLC"; debe_c = 0; end
                `ALU_STC: begin nombre = "STC"; debe_c = 1; end
                default: ;
            endcase
            debe = t[3:0];
            if ((op < `ALU_CLC && result !== debe) || (op != `ALU_COPIA && c_next !== debe_c)) begin
                errores = errores + 1;
                if (errores <= 8) $display("%0s con a=%0d b=%0d c=%0d: result=%0d c_next=%b; debe ser %0d y %b",
                                           nombre, a, b, c, result, c_next, debe, debe_c);
            end
        end
        if (errores == 0) $display("APROBADO"); else $display("FALTA: %0d casos mal de 4608", errores);
        $finish(0);
    end
endmodule
