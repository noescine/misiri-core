`timescale 1ns / 1ps
`include "instrucciones.v"
// -----------------------------------------------------------------------------
// decode: convierte la instrucción en las señales que obedecen los demás módulos.
// -----------------------------------------------------------------------------
module decode (
    input  wire [3:0] op,              // Qué hacer: la primera cifra de la instrucción
    input  wire [3:0] n,               // La última: en las especiales, cuál
    input  wire       c,               // El acarreo que se guardó
    input  wire       z,               // El último resultado fue 0
    output reg  [2:0] alu_op,
    output reg        alu_src,         // Segundo operando de la ALU: 0 = Rs, 1 = el número que trae la instrucción
    output reg        reg_write,       // Guarda el resultado en Rd
    output reg        c_write,         // Guarda el acarreo
    output reg        in_en,           // Lee una entrada
    output reg        out_en,          // Escribe una salida
    output reg        jump,
    output reg        call,
    output reg        ret
);
    always @(*) begin
        // Lo que pasa si la instrucción no dice otra cosa: nada
        alu_op    = `ALU_COPIA;
        alu_src   = 1'b0;
        reg_write = 1'b0;
        c_write   = 1'b0;
        in_en     = 1'b0;
        out_en    = 1'b0;
        jump      = 1'b0;
        call      = 1'b0;
        ret       = 1'b0;
        case (op)
            `OP_MOV: reg_write = 1'b1;
            `OP_LDI: begin reg_write = 1'b1; alu_src = 1'b1; end
            `OP_ADD: begin reg_write = 1'b1; c_write = 1'b1; alu_op = `ALU_ADD; end
            `OP_SUB: begin reg_write = 1'b1; c_write = 1'b1; alu_op = `ALU_SUB; end
            `OP_ADI: begin reg_write = 1'b1; c_write = 1'b1; alu_op = `ALU_ADI; alu_src = 1'b1; end
            `OP_ESP: case (n)
                `ESP_DAA: begin reg_write = 1'b1; c_write = 1'b1; alu_op = `ALU_DAA; end
                `ESP_DAS: begin reg_write = 1'b1; alu_op = `ALU_DAS; end
                `ESP_CLC: begin c_write = 1'b1; alu_op = `ALU_CLC; end
                `ESP_STC: begin c_write = 1'b1; alu_op = `ALU_STC; end
                `ESP_RET: ret = 1'b1;
                default: ;
            endcase
            `OP_IN:   begin reg_write = 1'b1; in_en = 1'b1; end
            `OP_OUT:  out_en = 1'b1;
            `OP_JMP:  jump = 1'b1;
            `OP_JZ:   jump = z;
            `OP_JNZ:  jump = ~z;
            `OP_JC:   jump = c;
            `OP_JNC:  jump = ~c;
            `OP_CALL: begin jump = 1'b1; call = 1'b1; end
            default: ;                 // 6 y 7, libres
        endcase
    end
endmodule
