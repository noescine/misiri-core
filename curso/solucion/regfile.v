`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// regfile: los 16 registros de 4 bits. Dos lecturas sin esperar al reloj y una escritura en el flanco de subida.
//
// No tiene reset: al encender, los registros traen basura y cada programa escribe los que usa.
// -----------------------------------------------------------------------------
module regfile (
    input  wire       clk,
    input  wire [3:0] rd,              // El que se lee y se escribe
    input  wire [3:0] rs,              // El otro que se lee
    output wire [3:0] rd_data,
    output wire [3:0] rs_data,
    input  wire       reg_write,
    input  wire [3:0] result           // Lo que se escribe
);
    reg [3:0] regs [0:15];

    always @(posedge clk)
        if (reg_write) regs[rd] <= result;

    assign rd_data = regs[rd];
    assign rs_data = regs[rs];
endmodule
