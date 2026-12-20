`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// pc_reg: guarda la dirección de la instrucción en curso. No lleva los bits 1 y 0, que
// siempre son 0: las instrucciones ocupan 4 bytes.
//
// valid vale 0 en el primer ciclo después del reset: la memoria apenas está leyendo
// la primera instrucción y todavía no hay nada que ejecutar.
// -----------------------------------------------------------------------------
module pc_reg #(
    parameter [31:0] RESET_VECTOR = 32'h0000_0000   // Constante: cargar un puerto aquí infiere latches
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        pc_en,
    input  wire [31:2] pc_next,
    output reg  [31:2] pc,
    output reg         valid
);
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            pc    <= RESET_VECTOR[31:2];
            valid <= 1'b0;
        end else if (pc_en) begin
            pc    <= pc_next;
            valid <= 1'b1;
        end
    end
endmodule
