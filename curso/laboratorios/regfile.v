`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 4. Los 16 registros de 4 bits (capítulo 6)
//
// Se leen dos a la vez, sin esperar al reloj: rd_data y rs_data. Se escribe uno, en el flanco de subida de clk y solo si
// reg_write = 1. Prueba: python3 probar.py 4
// -----------------------------------------------------------------------------
module regfile (
    input  wire       clk,
    input  wire [3:0] rd,              // El que se lee y se escribe
    input  wire [3:0] rs,              // El otro que se lee
    output wire [3:0] rd_data,
    output wire [3:0] rs_data,
    input  wire       reg_write,
    input  wire [3:0] result           // Lo que se escribe
);
    reg [3:0] regs [0:15];

    // AQUÍ VA LA ESCRITURA

    assign rd_data = 4'd0;             // Y AQUÍ, LAS DOS LECTURAS
    assign rs_data = 4'd0;
endmodule
