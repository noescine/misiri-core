`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// ram: 2^BITS datos que se escriben con un reloj y se leen con otro, o con el mismo. Con lee en 1, dato_b da un
// ciclo después lo que hay en dir_b; con 0, se queda como está. Lo que se lee mientras se escribe ahí mismo puede
// salir mal, pero lo escrito queda bien.
// En un chip se cambia por las memorias de su proceso.
// -----------------------------------------------------------------------------
module ram #(
    parameter ANCHO   = 8,
    parameter BITS    = 4,
    parameter MEMORIA = "auto"               // Como ram_style: en qué memoria de la FPGA va
)(
    input  wire             clk_a,
    input  wire             pone,
    input  wire [BITS-1:0]  dir_a,
    input  wire [ANCHO-1:0] dato_a,
    input  wire             clk_b,
    input  wire             lee,
    input  wire [BITS-1:0]  dir_b,
    output reg  [ANCHO-1:0] dato_b
);
    (* ram_style = MEMORIA *) reg [ANCHO-1:0] datos [0:(1 << BITS) - 1];
    always @(posedge clk_a) if (pone) datos[dir_a] <= dato_a;
    always @(posedge clk_b) if (lee) dato_b <= datos[dir_b];
endmodule
