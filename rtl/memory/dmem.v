`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// dmem: memoria de datos, con un permiso de escritura por byte.
//
// Lee a medio ciclo, en el flanco de bajada, y escribe al final, en el de subida. Así una
// carga termina en su propio ciclo y siempre ve lo que guardó la instrucción anterior.
// -----------------------------------------------------------------------------
module dmem #(
    parameter WORDS = 32768
)(
    input  wire                     clk,
    input  wire [$clog2(WORDS)-1:0] index,
    input  wire                     read_en,
    output reg  [31:0]              rdata,
    input  wire [3:0]               write_en,
    input  wire [31:0]              wdata
);
    (* ram_style = "block" *) reg [31:0] mem [0:WORDS-1];

    integer k;
    always @(posedge clk)
        for (k = 0; k < 4; k = k + 1)
            if (write_en[k]) mem[index][8*k +: 8] <= wdata[8*k +: 8];

    always @(negedge clk) if (read_en) rdata <= mem[index];
endmodule
