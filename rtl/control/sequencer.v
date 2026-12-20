`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// sequencer: cuenta los ciclos de la instrucción en curso.
//
// step es el número de ciclo, desde 0. last vale 1 en el último: solo entonces se
// escriben los registros y avanza el PC. Casi todas las instrucciones tienen
// extra = 0, así que su primer ciclo es también el último.
// -----------------------------------------------------------------------------
module sequencer (
    input  wire       clk,
    input  wire       rst_n,
    input  wire       core_enable,
    input  wire [2:0] extra,          // Ciclos además del primero
    input  wire       hold,           // WFI: esperar una interrupción
    input  wire       abort,          // Una trampa corta la instrucción
    output reg  [2:0] step,
    output wire       last
);
    assign last = (step == extra) & ~hold;

    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            step <= 3'd0;
        else if (core_enable)
            step <= (last | abort) ? 3'd0 : hold ? step : step + 3'd1;
    end
endmodule
