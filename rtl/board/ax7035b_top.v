`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// ax7035b_top: misiri_soc en la placa Alinx AX7035B. Lo conecta con el reloj de 50 MHz, el botón
// de reset, los cuatro LEDs y la flash N25Q128 donde la FPGA guarda su configuración.
//
// - El reloj de la flash sale por el pin CCLK, que solo se maneja con STARTUPE2. Después de
//   configurar la FPGA, STARTUPE2 se come los tres primeros flancos: el top da cuatro pulsos
//   con la flash sin seleccionar y hasta entonces suelta el reset.
// - En el bus externo, 0x2000_0010 son los LEDs: bit k en 1 prende LEDk+1. Se leen igual.
//   Las demás direcciones del bus contestan 0 y no guardan nada.
// -----------------------------------------------------------------------------
module ax7035b_top #(
    parameter IMEM_FILE = ""
)(
    input  wire       clk_50m,
    input  wire       rst_n,              // Botón RESET: 0 mientras está apretado
    output wire [3:0] led_n,              // 0 prende el LED

    output wire       flash_cs_n,
    output wire       flash_mosi,         // DQ0
    input  wire       flash_miso,         // DQ1
    output wire       flash_wp_n,         // DQ2: en 1, la flash acepta escrituras
    output wire       flash_hold_n        // DQ3: en 0 pausaría la transferencia
);
    // ---- Arranque: cuatro pulsos de CCLK y entonces corre el núcleo
    reg  [3:0] pulsos = 4'd0;
    wire       listo  = pulsos[3];
    always @(posedge clk_50m) if (!listo) pulsos <= pulsos + 4'd1;

    wire flash_sck, cs_n;
    assign flash_cs_n = cs_n | ~listo;  // Al configurar, cs_n vale 0 hasta que llega el reset
    STARTUPE2 #(.PROG_USR("FALSE"), .SIM_CCLK_FREQ(0.0)) u_startup (
        .CFGCLK    (),
        .CFGMCLK   (),
        .EOS       (),
        .PREQ      (),
        .CLK       (1'b0),
        .GSR       (1'b0),
        .GTS       (1'b0),
        .KEYCLEARB (1'b1),
        .PACK      (1'b0),
        .USRCCLKO  (listo ? flash_sck : pulsos[0]),
        .USRCCLKTS (1'b0),
        .USRDONEO  (1'b1),
        .USRDONETS (1'b1)
    );
    assign flash_wp_n   = 1'b1;
    assign flash_hold_n = 1'b1;

    // ---- Bus externo: los LEDs
    wire [27:2] x_addr;
    wire [31:0] x_wdata;
    wire [3:0]  x_we;
    wire        x_req;
    reg  [3:0]  leds;
    wire        en_leds = x_req & (x_addr == 26'd4);

    always @(posedge clk_50m) begin
        if (!listo || !rst_n) leds <= 4'd0;
        else if (en_leds & x_we[0]) leds <= x_wdata[3:0];
    end
    assign led_n = ~leds;

    misiri_soc #(.IMEM_FILE(IMEM_FILE)) u_soc (
        .clk         (clk_50m),
        .rst_n       (rst_n & listo),
        .core_enable (1'b1),
        .irq_vect    (7'd0),
        .irq_ack     (),
        .x_addr      (x_addr),
        .x_wdata     (x_wdata),
        .x_we        (x_we),
        .x_req       (x_req),
        .x_rdata     (en_leds ? {28'd0, leds} : 32'd0),
        .x_ready     (1'b1),
        .flash_sck   (flash_sck),
        .flash_cs_n  (cs_n),
        .flash_mosi  (flash_mosi),
        .flash_miso  (flash_miso)
    );
endmodule
