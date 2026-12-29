`timescale 1ns / 1ps
`include "instrucciones.v"
// -----------------------------------------------------------------------------
// Laboratorio 7. El control: convierte la instrucción en las señales que obedecen los demás (capítulo 11)
//
// Prueba: python3 probar.py 7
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
            // AQUÍ VAN LAS DEMÁS
            default: ;
        endcase
    end
endmodule
