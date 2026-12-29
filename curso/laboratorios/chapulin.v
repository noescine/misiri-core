`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 8. Chapulín: tus piezas, unidas (capítulo 11)
//
// Un procesador de 4 bits, con 16 registros y programas de hasta 256 instrucciones de 12 bits. Cada una tarda un ciclo.
// Prueba: python3 probar.py 8
// -----------------------------------------------------------------------------
module chapulin (
    input  wire        clk,
    input  wire        rst_n,
    output wire [7:0]  pc,             // Dirección de la instrucción que quiere
    input  wire [11:0] instr,          // La instrucción
    output wire [3:0]  port,           // Qué entrada o salida usa
    input  wire [3:0]  in_data,
    output wire [3:0]  out_data,
    output wire        out_en          // 1: out_data va a la salida port
);
    wire [3:0] rd = instr[7:4];
    wire [3:0] rs = instr[3:0];
    reg        c, z;                   // Acarreo, y si el último resultado fue 0

    // AQUÍ VAN decode, regfile, alu Y pc, Y LO QUE LOS UNE

    assign pc       = 8'd0;
    assign port     = 4'd0;
    assign out_data = 4'd0;
    assign out_en   = 1'b0;
endmodule
