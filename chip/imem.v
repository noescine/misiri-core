`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// imem: lo mismo que rtl/memory/imem.v, con una memoria de IHP. Es de un puerto y se usa dos veces por ciclo: en la
// subida de clk da la instrucción, o escribe, y en la bajada, una constante. Para eso su reloj, clk_2, sube en los dos
// flancos de clk; misiri_chip se lo da directo, por su nombre, y así los puertos son los mismos que en la placa.
// - La instrucción pasa por un latch: abierto en la primera mitad del ciclo y quieto en la segunda, cuando la memoria
//   ya da otra cosa. Si el núcleo sigue con la misma, se vuelve a leer.
// - Una escritura también sale por i_rdata, como en la placa. Al encender trae basura.
// -----------------------------------------------------------------------------
module imem #(
    parameter WORDS = 8192,
    parameter FILE  = ""                     // Solo para la FPGA
)(
    input  wire                     clk,
    input  wire                     w_en,
    input  wire [$clog2(WORDS)-1:0] w_index,
    input  wire [31:0]              w_data,
    input  wire                     i_en,
    input  wire [$clog2(WORDS)-1:0] i_index,
    output wire [31:0]              i_rdata,
    input  wire                     d_en,
    input  wire [$clog2(WORDS)-1:0] d_index,
    output wire [31:0]              d_rdata
);
    // Distintos en la primera mitad del ciclo. Cambian un poco después que clk, cuando el núcleo ya guardó lo que dejó
    // la instrucción que termina
    reg sube, baja;
    always @(posedge clk) sube <= ~baja;
    always @(negedge clk) baja <= sube;
    wire primera = sube ^ baja;

    wire                     clk_2;
    reg  [$clog2(WORDS)-1:0] esta;           // La que se leyó o se escribió en la última subida
    wire [$clog2(WORDS)-1:0] sigue = w_en ? w_index : i_en ? i_index : esta;
    always @(posedge clk) esta <= sigue;
    RM_IHPSG13_1P_8192x32_c4 u_programa (
        .A_CLK(clk_2), .A_MEN(~primera | d_en), .A_WEN(~primera & w_en), .A_REN(1'b1), .A_ADDR(primera ? d_index : sigue), .A_DIN(w_data), .A_DLY(1'b1), .A_DOUT(d_rdata));

    reg  [31:0] instruccion;
    always @(*) if (primera) instruccion = d_rdata;
    assign i_rdata = instruccion;
endmodule
