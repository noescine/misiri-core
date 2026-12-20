`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// misiri_soc: el sistema que corre programas. Une el núcleo con su controlador de
// memoria, que contiene la memoria de programa y la de datos.
// -----------------------------------------------------------------------------
module misiri_soc #(
    parameter IMEM_WORDS = 16384,          // 64 KiB
    parameter DMEM_WORDS = 16384,          // 64 KiB
    parameter IMEM_FILE  = "",             // El programa, en hexadecimal
    parameter FPU        = 1
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        core_enable,

    input  wire [7:0]  irq_vect,
    output wire [7:0]  irq_ack,

    // Bus externo: 0x2000_0000 a 0x2FFF_FFFF
    output wire [27:2] x_addr,
    output wire [31:0] x_wdata,
    output wire [3:0]  x_we,
    output wire        x_req,
    input  wire [31:0] x_rdata
);
    wire [31:2] i_addr, d_addr;
    wire [31:0] i_rdata, d_wdata, d_rdata;
    wire [3:0]  d_we;
    wire        i_req, i_err, d_req, d_err;

    misiri_top #(.FPU(FPU)) u_core (
        .clk         (clk),
        .rst_n       (rst_n),
        .core_enable (core_enable),
        .i_addr      (i_addr),
        .i_req       (i_req),
        .i_rdata     (i_rdata),
        .i_err       (i_err),
        .d_addr      (d_addr),
        .d_wdata     (d_wdata),
        .d_we        (d_we),
        .d_req       (d_req),
        .d_rdata     (d_rdata),
        .d_err       (d_err),
        .irq_vect    (irq_vect),
        .irq_ack     (irq_ack)
    );

    memory_controller #(
        .IMEM_WORDS (IMEM_WORDS),
        .DMEM_WORDS (DMEM_WORDS),
        .IMEM_FILE  (IMEM_FILE)
    ) u_memory_controller (
        .clk     (clk),
        .i_addr  (i_addr),
        .i_req   (i_req),
        .i_rdata (i_rdata),
        .i_err   (i_err),
        .d_addr  (d_addr),
        .d_wdata (d_wdata),
        .d_we    (d_we),
        .d_req   (d_req),
        .d_rdata (d_rdata),
        .d_err   (d_err),
        .x_addr  (x_addr),
        .x_wdata (x_wdata),
        .x_we    (x_we),
        .x_req   (x_req),
        .x_rdata (x_rdata)
    );
endmodule
