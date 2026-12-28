`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// pc: el contador de programa, que dice qué instrucción sigue, y la pila de tres direcciones de regreso.
//
// La pila no avisa si se llena: el cuarto CALL seguido olvida el primero.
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
        if (!rst_n)    pc <= 8'd0;
        else if (jump) pc <= target;
        else if (ret)  pc <= pila0;
        else           pc <= pc_plus1;
    end

    always @(posedge clk) begin
        if (call) begin
            pila0 <= pc_plus1;
            pila1 <= pila0;
            pila2 <= pila1;
        end else if (ret) begin
            pila0 <= pila1;
            pila1 <= pila2;
        end
    end
endmodule
