`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// misiri_soc: el sistema que corre programas. Une el núcleo con su controlador de memoria,
// que contiene la de programa y la de datos, con el temporizador y con la memoria flash.
//
// rst_n e irq_vect pueden cambiar en cualquier momento; core_enable, solo con el reloj.
// -----------------------------------------------------------------------------
module misiri_soc #(
    parameter IMEM_WORDS = 8192,           // 32 KiB
    parameter DMEM_WORDS = 32768,          // 128 KiB
    parameter IMEM_FILE  = "",             // El programa, en hexadecimal
    parameter FPU        = 1
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        core_enable,

    // Escribir una palabra de imem. Solo con rst_n en 0: así la usa el cargador de la placa
    input  wire                          carga_we,
    input  wire [$clog2(IMEM_WORDS)-1:0] carga_indice,
    input  wire [31:0]                   carga_dato,

    input  wire [7:1]  irq_vect,           // La línea 0 es la del temporizador
    output wire [7:1]  irq_ack,

    // Bus externo: 0x2000_0000 a 0x2FFF_FFFF. La petición se sostiene hasta que x_ready vale 1
    output wire [27:2] x_addr,
    output wire [31:0] x_wdata,
    output wire [3:0]  x_we,
    output wire        x_req,
    input  wire [31:0] x_rdata,
    input  wire        x_ready,
    input  wire        x_firme,            // Una interrupción no la puede cortar: del otro lado ya se hizo (ver chip/puente_nucleo.v)

    // Memoria flash W25Q
    output wire        flash_sck,
    output wire        flash_cs_n,
    output wire        flash_mosi,
    input  wire        flash_miso
);
    // El reset pasa por dos registros para que el núcleo lo vea cambiar junto con el reloj. Si
    // llegara en pleno flanco, una memoria tomaría la dirección a medias y podría dañar su contenido
    (* ASYNC_REG = "TRUE" *) reg rst_meta, rst_core_n;
    always @(posedge clk) {rst_core_n, rst_meta} <= {rst_meta, rst_n};

    wire [31:2] i_addr, d_addr;
    wire [31:0] i_rdata, d_wdata, d_rdata;
    wire [3:0]  d_we;
    wire        i_req, i_err, i_ready, d_req, d_err, d_ready;
    wire        timer_irq, timer_ack;

    misiri_top #(.FPU(FPU)) u_core (
        .clk         (clk),
        .rst_n       (rst_core_n),
        .core_enable (core_enable),
        .i_addr      (i_addr),
        .i_req       (i_req),
        .i_rdata     (i_rdata),
        .i_err       (i_err),
        .i_ready     (i_ready),
        .d_addr      (d_addr),
        .d_wdata     (d_wdata),
        .d_we        (d_we),
        .d_req       (d_req),
        .d_rdata     (d_rdata),
        .d_err       (d_err),
        .d_ready     (d_ready),
        .d_firme     (x_firme),
        .irq_vect    ({irq_vect, timer_irq}),
        .irq_ack     ({irq_ack, timer_ack})
    );

    wire        timer_we, flash_req, flash_ready, flash_err, spi_byte_we, spi_select_we, spi_selected, spi_busy;
    wire [31:0] timer_period, timer_count, flash_rdata;
    wire [23:2] flash_addr;
    wire [7:0]  spi_byte;

    memory_controller #(
        .IMEM_WORDS (IMEM_WORDS),
        .DMEM_WORDS (DMEM_WORDS),
        .IMEM_FILE  (IMEM_FILE)
    ) u_memory_controller (
        .clk     (clk),
        .rst_n   (rst_core_n),
        .carga_we     (carga_we),
        .carga_indice (carga_indice),
        .carga_dato   (carga_dato),
        .i_addr  (i_addr),
        .i_req   (i_req),
        .i_rdata (i_rdata),
        .i_err   (i_err),
        .i_ready (i_ready),
        .d_addr  (d_addr),
        .d_wdata (d_wdata),
        .d_we    (d_we),
        .d_req   (d_req),
        .d_rdata (d_rdata),
        .d_err   (d_err),
        .d_ready (d_ready),
        .x_addr  (x_addr),
        .x_wdata (x_wdata),
        .x_we    (x_we),
        .x_req   (x_req),
        .x_rdata (x_rdata),
        .x_ready (x_ready),
        .flash_req     (flash_req),
        .flash_addr    (flash_addr),
        .flash_rdata   (flash_rdata),
        .flash_ready   (flash_ready),
        .flash_err     (flash_err),
        .timer_we      (timer_we),
        .timer_period  (timer_period),
        .timer_count   (timer_count),
        .spi_byte_we   (spi_byte_we),
        .spi_select_we (spi_select_we),
        .spi_byte      (spi_byte),
        .spi_selected  (spi_selected),
        .spi_busy      (spi_busy)
    );

    timer u_timer (
        .clk    (clk),
        .rst_n  (rst_core_n),
        .we     (timer_we),
        .wdata  (d_wdata),
        .period (timer_period),
        .count  (timer_count),
        .irq    (timer_irq),
        .ack    (timer_ack)
    );

    spi_flash u_spi_flash (
        .clk       (clk),
        .rst_n     (rst_core_n),
        .req       (flash_req),
        .addr      (flash_addr),
        .rdata     (flash_rdata),
        .ready     (flash_ready),
        .err       (flash_err),
        .byte_we   (spi_byte_we),
        .select_we (spi_select_we),
        .wdata     (d_wdata[7:0]),
        .byte_in   (spi_byte),
        .selected  (spi_selected),
        .busy      (spi_busy),
        .sck       (flash_sck),
        .cs_n      (flash_cs_n),
        .mosi      (flash_mosi),
        .miso      (flash_miso)
    );
endmodule
