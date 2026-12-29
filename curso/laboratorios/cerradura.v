`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 5. Una cerradura que abre con 1 9 7 1, el año del 4004 (capítulo 9)
//
// Es una máquina de estados: lo único que recuerda es cuántas teclas buenas lleva seguidas. En cada ciclo en que hay = 1,
// llega una tecla. abierta se queda en 1 hasta la tecla que sigue. Prueba: python3 probar.py 5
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

    always @(posedge clk) begin
        if (!rst_n) estado <= NADA;
        else if (hay) case (estado)
            NADA:    estado <= (tecla == 4'd1) ? UNO : NADA;
            // AQUÍ VAN LOS DEMÁS ESTADOS. Ojo: una tecla equivocada puede ser el 1 con el que empieza otra vez
            default: estado <= NADA;
        endcase
    end
endmodule
