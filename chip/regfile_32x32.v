`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// regfile_32x32: lo mismo que rtl/backend/regfile_32x32.v, con registros: en un chip x0 no puede empezar en 0 solo
// porque lo diga el .bit, así que aquí es un 0 de verdad.
// -----------------------------------------------------------------------------
module regfile_32x32 (
    input  wire        clk,
    input  wire [4:0]  rs1,
    input  wire [4:0]  rs2,
    input  wire [4:0]  rs3,
    output wire [31:0] rs1_data,
    output wire [31:0] rs2_data,
    output wire [31:0] rs3_data,
    input  wire        write_en,
    input  wire [4:0]  rd,
    input  wire [31:0] rd_data
);
    wire [31:0] regs [0:31];
    assign regs[0] = 32'd0;
    genvar k;
    generate for (k = 1; k < 32; k = k + 1) begin : x
        reg [31:0] v;
        always @(posedge clk) if (write_en & rd == k) v <= rd_data;
        assign regs[k] = v;
    end endgenerate

    assign rs1_data = regs[rs1];
    assign rs2_data = regs[rs2];
    assign rs3_data = regs[rs3];
endmodule
