`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 6. El contador de programa: qué instrucción sigue (capítulo 11)
//
// Normalmente, la de enseguida. Con jump = 1, la de target. Con call = 1 (que llega junto con jump) además apunta a dónde hay que
// regresar, en una pila de tres; con ret = 1 regresa al último que apuntó. Prueba: python3 probar.py 6
// -----------------------------------------------------------------------------
module pc (
    input  wire       clk,
    input  wire       rst_n,
    input  wire       jump,
    input  wire       call,
    input  wire       ret,
    input  wire [7:0] target,
    output reg  [7:0] pc
);
    wire [7:0] pc_plus1 = pc + 8'd1;
    reg  [7:0] pila0, pila1, pila2;    // A dónde se regresa: pila0 es el último CALL

    always @(posedge clk) begin
        if (!rst_n) pc <= 8'd0;
        else        pc <= pc_plus1;    // AQUÍ VAN EL SALTO Y EL REGRESO
    end

    // Y AQUÍ, LA PILA
endmodule
