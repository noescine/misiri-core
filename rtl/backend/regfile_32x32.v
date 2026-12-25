`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// regfile_32x32: los 32 registros. Tres lecturas combinacionales y una escritura en
// el flanco de subida. x0 siempre se lee como 0.
//
// Es una RAM sin reset, como la de un chip real: al arrancar, los registros no tienen
// un valor definido y cada programa inicializa los que usa.
// -----------------------------------------------------------------------------
module regfile_32x32 (
    input  wire        clk,
    input  wire [4:0]  rs1,
    input  wire [4:0]  rs2,
    input  wire [4:0]  rs3,            // Solo lo usan las instrucciones de tres operandos
    output wire [31:0] rs1_data,
    output wire [31:0] rs2_data,
    output wire [31:0] rs3_data,
    input  wire        write_en,
    input  wire [4:0]  rd,
    input  wire [31:0] rd_data
);
    reg [31:0] regs [0:31];
    initial regs[0] = 32'd0;           // Nadie lo escribe: x0 vale 0 sin una compuerta en cada lectura

    always @(posedge clk)
        if (write_en & |rd) regs[rd] <= rd_data;

    assign rs1_data = regs[rs1];
    assign rs2_data = regs[rs2];
    assign rs3_data = regs[rs3];
endmodule
