`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// ax7035b_top: misiri_completo en la placa Alinx AX7035B. Pone lo que es de la placa: los relojes, la DDR3 (por la
// MIG), los símbolos de HDMI1, los pines de dos sentidos y, en su bus, los cuatro LEDs, el display de siete segmentos
// y Ethernet.
//
// - La flash N25Q128 de la placa es solo de la configuración de la FPGA: el diseño no la usa y la
//   deja sin seleccionar (qspi_cs_n en 1). La de los programas va en J10.
// - En el bus externo, 0x2000_0010 son los LEDs: bit k en 1 prende LEDk+1. 0x2000_0014 es el
//   display: seis dígitos hexadecimales y sus puntos (siete_segmentos). Los dos se leen igual, y se apagan
//   mientras se carga un programa.
// - De 0x2000_0080 a 0x2000_008C (red): Ethernet a 100 Mb por el JL2121 de la placa. Hasta que un programa lo
//   saca del reset, el chip está apagado y la placa no aparece en la red.
// - De J9 salen los 32 pines de propósito general (perifericos); el I2C llega a la EEPROM y al sensor de temperatura
//   de la placa y a dos pines más de J9.
// - El núcleo y lo que habla con él van a 60 MHz, de un MMCM: 50 × 24 / 20, exactos. Nada corre
//   hasta que ese MMCM da su reloj estable. Los relojes de HDMI1, 74.22 MHz de píxel y 371.09 MHz para serializar,
//   salen de otro.
// - La DDR3 la maneja la MIG de Xilinx (el IP ddr3, que genera build.tcl desde ddr3.prj) a 400 MHz,
//   con 200 MHz de un PLL: su lado de usuario va a 100 MHz.
// -----------------------------------------------------------------------------
module ax7035b_top #(
    parameter IMEM_FILE = "",
    parameter SILENCIO  = 30000000,          // Medio segundo sin bytes a media carga: el cargador la deja
    parameter AVISO     = 134217728,         // 2.2 s entre avisos de por dónde va la consola
    parameter CON_GPU   = 1                  // 0: sin gpu; la imagen va directo a la MIG
)(
    input  wire       clk_50m,
    input  wire       rst_n,              // Botón RESET: 0 mientras está apretado
    output wire [3:0] led_n,              // 0 prende el LED
    output wire [7:0] seg_n,              // Segmentos A..G y punto del display: 0 prende
    output wire [5:0] sel_n,              // Dígito del display, sel_n[0] el de la derecha: 0 lo prende
    input  wire       uart_rx,            // Lo que manda la PC
    output wire       uart_tx,            // Lo que recibe la PC

    inout  wire [7:0] usb_d,              // USB 2.0: el FT232H, en FIFO 245 asíncrono
    input  wire       usb_rxf_n,
    input  wire       usb_txe_n,
    output wire       usb_rd_n,
    output wire       usb_wr_n,
    output wire       usb_siwu_n,
    output wire       usb_oe_n,           // Solo sirve en el modo síncrono: siempre en 1

    output wire       flash_cs_n,         // Flash externa del programa (J10)
    output wire       flash_sck,
    output wire       flash_mosi,
    input  wire       flash_miso,
    output wire       qspi_cs_n,          // Flash de configuración: siempre sin seleccionar

    output wire       tmds_clk_p,         // HDMI1: reloj y canales azul, verde y rojo
    output wire       tmds_clk_n,
    output wire [2:0] tmds_p,
    output wire [2:0] tmds_n,
    output wire       hdmi_out_en,        // 1: da los 5 V del conector al monitor

    inout  wire [31:0] gpio,              // J9: el puerto A (15:0) en sus pines 3 a 18 y el B en los 19 a 34
    inout  wire [2:0]  i2c_scl,           // 0, la EEPROM; 1, el sensor de temperatura; 2, los pines 35 y 36 de J9
    inout  wire [2:0]  i2c_sda,

    input  wire        red_rxc,           // Ethernet: el JL2121, por RGMII
    input  wire [3:0]  red_rxd,
    input  wire        red_rx_dv,
    output wire        red_txc,
    output wire [3:0]  red_txd,
    output wire        red_tx_en,
    output wire        red_mdc,
    inout  wire        red_mdio,
    output wire        red_rst_n,

    inout  wire [15:0] ddr3_dq,           // DDR3 MT41J128M16 (U4), en el banco 34
    inout  wire [1:0]  ddr3_dqs_n,
    inout  wire [1:0]  ddr3_dqs_p,
    output wire [13:0] ddr3_addr,
    output wire [2:0]  ddr3_ba,
    output wire        ddr3_ras_n,
    output wire        ddr3_cas_n,
    output wire        ddr3_we_n,
    output wire        ddr3_reset_n,
    output wire [0:0]  ddr3_ck_p,
    output wire [0:0]  ddr3_ck_n,
    output wire [0:0]  ddr3_cke,
    output wire [0:0]  ddr3_cs_n,
    output wire [1:0]  ddr3_dm,
    output wire [0:0]  ddr3_odt
);
    assign qspi_cs_n   = 1'b1;
    assign usb_oe_n    = 1'b1;
    assign hdmi_out_en = 1'b1;

    // ---- El reloj del núcleo: 50 MHz × 24 = 1,200 MHz en el MMCM, entre 20 da 60 MHz. Baja al 55 % del
    // ciclo, porque lo de antes de la bajada (la instrucción y su dirección) tarda más que lo de después.
    // Hasta que el MMCM avisa que es estable, todo lo que lo usa se queda en reset y arranque no empieza
    wire reloj_fb, reloj_nucleo, reloj_listo, clk;
    wire sin_uso_r0b, sin_uso_rfbb, sin_uso_r1, sin_uso_r1b, sin_uso_r2, sin_uso_r2b, sin_uso_r3, sin_uso_r3b;
    wire sin_uso_r4, sin_uso_r5, sin_uso_r6;
    MMCME2_BASE #(
        .CLKIN1_PERIOD (20.0), .CLKFBOUT_MULT_F (24.0), .DIVCLK_DIVIDE (1), .CLKOUT0_DIVIDE_F (20.0),
        .CLKOUT0_DUTY_CYCLE (0.55)
    ) u_reloj (
        .CLKIN1 (clk_50m), .CLKFBIN (reloj_fb), .RST (1'b0), .PWRDWN (1'b0),
        .CLKFBOUT (reloj_fb), .CLKOUT0 (reloj_nucleo), .LOCKED (reloj_listo),
        .CLKFBOUTB (sin_uso_rfbb), .CLKOUT0B (sin_uso_r0b), .CLKOUT1 (sin_uso_r1), .CLKOUT1B (sin_uso_r1b),
        .CLKOUT2 (sin_uso_r2), .CLKOUT2B (sin_uso_r2b), .CLKOUT3 (sin_uso_r3), .CLKOUT3B (sin_uso_r3b),
        .CLKOUT4 (sin_uso_r4), .CLKOUT5 (sin_uso_r5), .CLKOUT6 (sin_uso_r6)
    );
    BUFG b_nucleo (.I (reloj_nucleo), .O (clk));

    // ---- HDMI1: 50 MHz / 4 × 59.375 = 742.1875 MHz en el MMCM; entre 2 da 371.09 MHz para
    // serializar y entre 10, 74.22 MHz para el píxel. El estándar pide 74.25 MHz con 0.5 % de
    // tolerancia: este queda 0.04 % abajo, y el MMCM no puede dar el exacto desde 50 MHz
    wire mmcm_fb, mmcm_serial, mmcm_pixel, mmcm_listo, clk_serial, clk_pixel;
    wire sin_uso_fbb, sin_uso_0b, sin_uso_1b, sin_uso_2, sin_uso_2b, sin_uso_3, sin_uso_3b;
    wire sin_uso_4, sin_uso_5, sin_uso_6;
    MMCME2_BASE #(
        .CLKIN1_PERIOD (20.0), .CLKFBOUT_MULT_F (59.375), .DIVCLK_DIVIDE (4),
        .CLKOUT0_DIVIDE_F (2.0), .CLKOUT1_DIVIDE (10)
    ) u_mmcm (
        .CLKIN1 (clk_50m), .CLKFBIN (mmcm_fb), .RST (1'b0), .PWRDWN (1'b0),
        .CLKFBOUT (mmcm_fb), .CLKOUT0 (mmcm_serial), .CLKOUT1 (mmcm_pixel), .LOCKED (mmcm_listo),
        .CLKFBOUTB (sin_uso_fbb), .CLKOUT0B (sin_uso_0b), .CLKOUT1B (sin_uso_1b),
        .CLKOUT2 (sin_uso_2), .CLKOUT2B (sin_uso_2b), .CLKOUT3 (sin_uso_3), .CLKOUT3B (sin_uso_3b),
        .CLKOUT4 (sin_uso_4), .CLKOUT5 (sin_uso_5), .CLKOUT6 (sin_uso_6)
    );
    BUFG b_serial (.I (mmcm_serial), .O (clk_serial));
    BUFG b_pixel  (.I (mmcm_pixel),  .O (clk_pixel));

    // El video arranca cuando el MMCM tiene los relojes estables; LOCKED no va con ningún reloj
    reg [1:0] video_listo = 2'b00;
    always @(posedge clk_pixel) video_listo <= {video_listo[0], mmcm_listo};

    wire [1:0]  modo;                        // Lo que se ve, en clk_pixel
    wire [11:0] px;
    wire [10:0] py;
    wire [23:0] tono;
    wire        de, vsync, hsync;
    wire [31:0] muestra;                     // El sonido, en clk
    wire        cambia;
    wire [9:0]  azul, verde, rojo;
    hdmi u_hdmi (.clk_pixel(clk_pixel), .rst_n(video_listo[1]), .modo(modo), .x(px), .y(py),
                 .tono(tono), .de(de), .vsync(vsync), .hsync(hsync), .muestra(muestra), .cambia(cambia),
                 .azul(azul), .verde(verde), .rojo(rojo));
    serializador s_reloj (.clk_pixel(clk_pixel), .clk_serial(clk_serial), .rst_n(video_listo[1]), .simbolo(10'b0000011111), .p(tmds_clk_p), .n(tmds_clk_n));
    serializador s_azul  (.clk_pixel(clk_pixel), .clk_serial(clk_serial), .rst_n(video_listo[1]), .simbolo(azul),  .p(tmds_p[0]), .n(tmds_n[0]));
    serializador s_verde (.clk_pixel(clk_pixel), .clk_serial(clk_serial), .rst_n(video_listo[1]), .simbolo(verde), .p(tmds_p[1]), .n(tmds_n[1]));
    serializador s_rojo  (.clk_pixel(clk_pixel), .clk_serial(clk_serial), .rst_n(video_listo[1]), .simbolo(rojo),  .p(tmds_p[2]), .n(tmds_n[2]));

    // ---- DDR3: 50 MHz × 16 = 800 MHz en un PLL, entre 4 da los 200 MHz que pide la MIG
    wire pll_fb, pll_200, pll_listo, clk_200;
    wire sin_uso_p1, sin_uso_p2, sin_uso_p3, sin_uso_p4, sin_uso_p5;
    PLLE2_BASE #(
        .CLKIN1_PERIOD (20.0), .CLKFBOUT_MULT (16), .DIVCLK_DIVIDE (1), .CLKOUT0_DIVIDE (4)
    ) u_pll (
        .CLKIN1 (clk_50m), .CLKFBIN (pll_fb), .RST (1'b0), .PWRDWN (1'b0),
        .CLKFBOUT (pll_fb), .CLKOUT0 (pll_200), .LOCKED (pll_listo),
        .CLKOUT1 (sin_uso_p1), .CLKOUT2 (sin_uso_p2), .CLKOUT3 (sin_uso_p3), .CLKOUT4 (sin_uso_p4),
        .CLKOUT5 (sin_uso_p5)
    );
    BUFG b_200 (.I (pll_200), .O (clk_200));

    wire         ui_clk, ui_clk_sync_rst, calibrada, app_en, app_rdy, app_wdf_wren, app_wdf_rdy;
    wire         app_rd_data_valid, sin_uso_fin, sin_uso_sr, sin_uso_ref, sin_uso_zq;
    wire [27:0]  app_addr;
    wire [2:0]   app_cmd;
    wire [127:0] app_wdf_data, app_rd_data;
    wire [15:0]  app_wdf_mask;
    wire [11:0]  sin_uso_temp;
    ddr3 u_ddr3 (
        .ddr3_dq (ddr3_dq), .ddr3_dqs_n (ddr3_dqs_n), .ddr3_dqs_p (ddr3_dqs_p), .ddr3_addr (ddr3_addr),
        .ddr3_ba (ddr3_ba), .ddr3_ras_n (ddr3_ras_n), .ddr3_cas_n (ddr3_cas_n), .ddr3_we_n (ddr3_we_n),
        .ddr3_reset_n (ddr3_reset_n), .ddr3_ck_p (ddr3_ck_p), .ddr3_ck_n (ddr3_ck_n), .ddr3_cke (ddr3_cke),
        .ddr3_cs_n (ddr3_cs_n), .ddr3_dm (ddr3_dm), .ddr3_odt (ddr3_odt),
        .sys_clk_i (clk_200), .sys_rst (pll_listo),
        .app_addr (app_addr), .app_cmd (app_cmd), .app_en (app_en), .app_rdy (app_rdy),
        .app_wdf_data (app_wdf_data), .app_wdf_end (app_wdf_wren), .app_wdf_mask (app_wdf_mask),
        .app_wdf_wren (app_wdf_wren), .app_wdf_rdy (app_wdf_rdy),
        .app_rd_data (app_rd_data), .app_rd_data_end (sin_uso_fin), .app_rd_data_valid (app_rd_data_valid),
        .app_sr_req (1'b0), .app_ref_req (1'b0), .app_zq_req (1'b0),
        .app_sr_active (sin_uso_sr), .app_ref_ack (sin_uso_ref), .app_zq_ack (sin_uso_zq),
        .ui_clk (ui_clk), .ui_clk_sync_rst (ui_clk_sync_rst), .init_calib_complete (calibrada),
        .device_temp (sin_uso_temp)
    );

    // Hasta que el reloj del núcleo es estable, todo lo que lo usa se queda en reset. LOCKED no va con ningún
    // reloj: pasa por dos registros
    reg [1:0] estable = 2'b00;
    always @(posedge clk) estable <= {estable[0], reloj_listo};
    wire encendido = estable[1];

    // ---- En el bus externo, lo de la placa. Como dmem con su dirección, en la bajada del reloj se guarda a quién le
    // toca y cuál de sus registros: la segunda mitad del ciclo es toda para escoger el dato
    wire [27:2] x_addr;
    wire [31:0] x_wdata, r_leido, p_leido;
    wire [3:0]  x_we;
    wire        x_req, rst_programa_n;       // 0 mientras no corre ningún programa
    reg         en_leds, en_display, en_red, en_producto;
    reg  [3:2]  cual;
    always @(negedge clk) begin
        cual       <= x_addr[3:2];
        en_leds    <= x_req & (x_addr == 26'd4);
        en_display <= x_req & (x_addr == 26'd5);
        en_red     <= x_req & (x_addr[27:4] == 24'd8);             // 0x2000_0080 a 0x2000_008C
        en_producto <= x_req & (x_addr[27:4] == 24'd9);        // 0x2000_0090 a 0x2000_009C
    end

    reg  [3:0]  leds;
    wire [29:0] display;
    always @(posedge clk) begin
        if (!rst_programa_n) leds <= 4'd0;
        else if (en_leds & x_we[0]) leds <= x_wdata[3:0];
    end
    assign led_n = ~leds;

    siete_segmentos u_display (
        .clk      (clk),
        .rst_n    (rst_programa_n),
        .escribir (en_display & (x_we == 4'b1111)),
        .dato     (x_wdata[29:0]),
        .valor    (display),
        .seg_n    (seg_n),
        .sel_n    (sel_n)
    );

    wire mdio_sale, mdio_manda;
    assign red_mdio = mdio_manda ? mdio_sale : 1'bz;
    red u_red (
        .clk        (clk),
        .rst_n      (rst_programa_n),
        .pedir      (en_red),
        .indice     (cual),
        .bytes      (x_we),
        .dato       (x_wdata),
        .leido      (r_leido),
        .ui_clk     (ui_clk),
        .rxc        (red_rxc),
        .rxd        (red_rxd),
        .rx_dv      (red_rx_dv),
        .txc        (red_txc),
        .txd        (red_txd),
        .tx_en      (red_tx_en),
        .mdc        (red_mdc),
        .mdio_sale  (mdio_sale),
        .mdio_manda (mdio_manda),
        .mdio_entra (red_mdio),
        .phy_rst_n  (red_rst_n)
    );

    producto u_producto (
        .clk    (clk),
        .rst_n  (rst_programa_n),
        .pedir  (en_producto),
        .indice (cual),
        .bytes  (x_we),
        .dato   (x_wdata),
        .leido  (p_leido)
    );

    // ---- Lo demás. Un pin que no es de salida se queda suelto; las líneas del I2C solo se bajan
    wire [7:0]  usb_sale;
    wire        usb_maneja;
    wire [31:0] salen, son_salida;
    wire [2:0]  baja_scl, baja_sda;
    genvar k;
    generate
        for (k = 0; k < 32; k = k + 1) begin : pin
            assign gpio[k] = son_salida[k] ? salen[k] : 1'bz;
        end
        for (k = 0; k < 3; k = k + 1) begin : linea
            assign i2c_scl[k] = baja_scl[k] ? 1'b0 : 1'bz;
            assign i2c_sda[k] = baja_sda[k] ? 1'b0 : 1'bz;
        end
    endgenerate
    assign usb_d = usb_maneja ? usb_sale : 8'bz;

    misiri_completo #(.IMEM_FILE(IMEM_FILE), .SILENCIO(SILENCIO), .AVISO(AVISO), .CON_GPU(CON_GPU)) u_completo (
        .clk (clk), .encendido (encendido), .rst_n (rst_n), .rst_programa_n (rst_programa_n),
        .uart_rx (uart_rx), .uart_tx (uart_tx),
        .usb_entra (usb_d), .usb_sale (usb_sale), .usb_maneja (usb_maneja), .usb_rxf_n (usb_rxf_n),
        .usb_txe_n (usb_txe_n), .usb_rd_n (usb_rd_n), .usb_wr_n (usb_wr_n), .usb_siwu_n (usb_siwu_n),
        .flash_cs_n (flash_cs_n), .flash_sck (flash_sck), .flash_mosi (flash_mosi), .flash_miso (flash_miso),
        .pines (gpio), .salen (salen), .son_salida (son_salida),
        .scl (i2c_scl), .sda (i2c_sda), .baja_scl (baja_scl), .baja_sda (baja_sda),
        .x_addr (x_addr), .x_wdata (x_wdata), .x_we (x_we), .x_req (x_req),
        .x_otros (({32{en_leds}} & {28'd0, leds}) | ({32{en_display}} & {2'd0, display}) | ({32{en_red}} & r_leido) | p_leido),
        .ui_clk (ui_clk), .ui_rst_n (~ui_clk_sync_rst), .calibrada (calibrada),
        .app_addr (app_addr), .app_cmd (app_cmd), .app_en (app_en), .app_rdy (app_rdy),
        .app_wdf_data (app_wdf_data), .app_wdf_mask (app_wdf_mask), .app_wdf_wren (app_wdf_wren),
        .app_wdf_rdy (app_wdf_rdy), .app_rd_data (app_rd_data), .app_rd_data_valid (app_rd_data_valid),
        .clk_pixel (clk_pixel), .rst_pixel_n (video_listo[1]), .modo (modo), .x (px), .y (py),
        .tono (tono), .de (de), .vsync (vsync), .hsync (hsync), .muestra (muestra), .cambia (cambia)
    );
endmodule
