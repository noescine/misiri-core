`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// memory_controller: conecta los dos buses del núcleo con las memorias y con el bus externo.
//
// Los dos lados trabajan a la vez y nunca se estorban, porque cada uno usa un puerto
// distinto. En el flanco de subida que termina una instrucción, dmem escribe su dato y
// imem toma la dirección de la siguiente.
//
//   0x0000_0000   imem: programa y constantes; desde el bus de datos, solo lectura
//   0x1000_0000   dmem: datos
//   0x2000_0000   bus externo, hasta 0x2FFF_FFFF
//
// Cualquier otra dirección es un error, que el núcleo convierte en una trampa.
// -----------------------------------------------------------------------------
module memory_controller #(
    parameter IMEM_WORDS = 16384,      // Potencias de 2
    parameter DMEM_WORDS = 16384,
    parameter IMEM_FILE  = ""
)(
    input  wire        clk,

    // Bus de instrucciones
    input  wire [31:2] i_addr,         // La de la siguiente instrucción
    input  wire        i_req,
    output wire [31:0] i_rdata,
    output reg         i_err,

    // Bus de datos
    input  wire [31:2] d_addr,
    input  wire [31:0] d_wdata,
    input  wire [3:0]  d_we,
    input  wire        d_req,
    output wire [31:0] d_rdata,
    output wire        d_err,

    // Bus externo: lo que se lea debe llegar en el mismo ciclo
    output wire [27:2] x_addr,
    output wire [31:0] x_wdata,
    output wire [3:0]  x_we,
    output wire        x_req,
    input  wire [31:0] x_rdata
);
    localparam IW = $clog2(IMEM_WORDS);
    localparam DW = $clog2(DMEM_WORDS);

    // ---- Lado de instrucciones
    always @(posedge clk) if (i_req) i_err <= |i_addr[31:IW+2];

    // ---- Lado de datos
    wire in_imem = ~|d_addr[31:IW+2];
    wire in_dmem = (d_addr[31:28] == 4'h1) & ~|d_addr[27:DW+2];
    wire in_ext  = (d_addr[31:28] == 4'h2);
    wire reading = ~|d_we;

    assign d_err = d_req & ~((in_imem & reading) | in_dmem | in_ext);

    wire [31:0] imem_data, dmem_data;
    assign d_rdata = in_dmem ? dmem_data : in_ext ? x_rdata : imem_data;

    imem #(.WORDS(IMEM_WORDS), .FILE(IMEM_FILE)) u_imem (
        .clk     (clk),
        .i_en    (i_req),
        .i_index (i_addr[IW+1:2]),
        .i_rdata (i_rdata),
        .d_en    (d_req),
        .d_index (d_addr[IW+1:2]),
        .d_rdata (imem_data)
    );

    dmem #(.WORDS(DMEM_WORDS)) u_dmem (
        .clk      (clk),
        .index    (d_addr[DW+1:2]),
        .read_en  (d_req),
        .rdata    (dmem_data),
        .write_en (d_we & {4{in_dmem}}),
        .wdata    (d_wdata)
    );

    assign x_addr  = d_addr[27:2];
    assign x_wdata = d_wdata;
    assign x_we    = d_we & {4{in_ext}};
    assign x_req   = d_req & in_ext;
endmodule
