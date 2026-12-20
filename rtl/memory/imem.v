`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// imem: memoria de programa, con dos lecturas independientes.
//
// - Instrucciones: toma la dirección en el flanco de subida; la instrucción queda lista
//   para todo el ciclo que empieza.
// - Datos (constantes del programa): toma la dirección a medio ciclo, en el flanco de
//   bajada; el dato queda listo antes de que el ciclo termine.
// -----------------------------------------------------------------------------
module imem #(
    parameter WORDS = 16384,
    parameter FILE  = ""               // Programa en hexadecimal, una palabra por línea
)(
    input  wire                     clk,
    input  wire                     i_en,
    input  wire [$clog2(WORDS)-1:0] i_index,
    output reg  [31:0]              i_rdata,
    input  wire                     d_en,
    input  wire [$clog2(WORDS)-1:0] d_index,
    output reg  [31:0]              d_rdata
);
    (* ram_style = "block" *) reg [31:0] mem [0:WORDS-1];
    initial if (FILE != "") $readmemh(FILE, mem);

    always @(posedge clk) if (i_en) i_rdata <= mem[i_index];
    always @(negedge clk) if (d_en) d_rdata <= mem[d_index];
endmodule
