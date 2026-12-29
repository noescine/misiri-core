`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 5, resuelto. Una cerradura que abre con 1 9 7 1
// -----------------------------------------------------------------------------
module cerradura (
    input  wire       clk,
    input  wire       rst_n,
    input  wire       hay,             // 1: en este ciclo llega una tecla
    input  wire [3:0] tecla,
    output wire       abierta
);
    localparam NADA = 3'd0, UNO = 3'd1, NUEVE = 3'd2, SIETE = 3'd3, ABIERTA = 3'd4;
    reg [2:0] estado;

    assign abierta = (estado == ABIERTA);

    // Si la tecla no es la que sigue, un 1 deja puesto el primer paso; cualquier otra, ninguno
    wire [2:0] otra_vez = (tecla == 4'd1) ? UNO : NADA;
    always @(posedge clk) begin
        if (!rst_n) estado <= NADA;
        else if (hay) case (estado)
            UNO:     estado <= (tecla == 4'd9) ? NUEVE   : otra_vez;
            NUEVE:   estado <= (tecla == 4'd7) ? SIETE   : otra_vez;
            SIETE:   estado <= (tecla == 4'd1) ? ABIERTA : NADA;
            ABIERTA: estado <= (tecla == 4'd9) ? NUEVE   : otra_vez;    // Su último 1 es el primero de otra clave
            default: estado <= otra_vez;
        endcase
    end
endmodule
