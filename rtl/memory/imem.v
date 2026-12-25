`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// imem: memoria de programa, con dos lecturas independientes.
//
// - Instrucciones: toma la dirección en el flanco de subida; la instrucción queda lista
//   para todo el ciclo que empieza.
// - Datos (constantes del programa): toma la dirección a medio ciclo, en el flanco de
//   bajada; el dato queda listo antes de que el ciclo termine.
// - Escritura (w_en): por el puerto de las instrucciones, en el flanco de subida. La usan el
//   cargador, con el núcleo detenido en reset, y la palabra que llega de la flash para ejecutarse.
// -----------------------------------------------------------------------------
module imem #(
    parameter WORDS = 8192,
    parameter FILE  = ""               // Programa en hexadecimal, una palabra por línea
)(
    input  wire                     clk,
    input  wire                     w_en,
    input  wire [$clog2(WORDS)-1:0] w_index,
    input  wire [31:0]              w_data,
    input  wire                     i_en,
    input  wire [$clog2(WORDS)-1:0] i_index,
    output reg  [31:0]              i_rdata,
    input  wire                     d_en,
    input  wire [$clog2(WORDS)-1:0] d_index,
    output reg  [31:0]              d_rdata
);
    (* ram_style = "block" *) reg [31:0] mem [0:WORDS-1];
    initial if (FILE != "") $readmemh(FILE, mem);

    wire [$clog2(WORDS)-1:0] a = w_en ? w_index : i_index;
    always @(posedge clk) if (w_en | i_en) begin
        if (w_en) begin
            mem[a]  <= w_data;
            i_rdata <= w_data;
        end else i_rdata <= mem[a];
    end
    always @(negedge clk) if (d_en) d_rdata <= mem[d_index];
endmodule
