`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// ax7035b_top: misiri_soc en la placa Alinx AX7035B. Lo conecta con el oscilador de 50 MHz, el botón
// de reset, los cuatro LEDs, el display de siete segmentos, la UART (por el chip USB de la placa),
// el USB 2.0 (su FT232H) y una flash SPI externa para los programas, en el conector J10.
//
// - La flash N25Q128 de la placa es solo de la configuración de la FPGA: el diseño no la usa y la
//   deja sin seleccionar (qspi_cs_n en 1).
// - Al configurarse la FPGA, arranque busca un programa guardado en la flash externa y, si está
//   bien, se lo da al cargador. Mientras tanto la flash es suya y el núcleo no corre; después la
//   flash es de misiri_soc (spi_flash).
// - En el bus externo, 0x2000_0010 son los LEDs: bit k en 1 prende LEDk+1. 0x2000_0014 es el
//   display: seis dígitos hexadecimales y sus puntos (siete_segmentos). Los dos se leen igual.
// - La UART, a 921600 baudios: escribir en 0x2000_0000 (CONSOLA) manda un byte, si no está
//   ocupada; 0x2000_0018 dice si está ocupada (bit 0) y si hay bytes en su cola de 16 (bit 1);
//   leer 0x2000_001C da el más viejo y lo saca. Ocupada en 1 hace que la simulación, donde esa
//   dirección da 0, nunca espere.
// - El USB 2.0, por el FT232H en FIFO 245 asíncrono (usb), se usa como la UART: 0x2000_003C (SALIDA)
//   escoge por dónde sale CONSOLA: bit 0 la UART, bit 1 el USB. Cada programa empieza con el canal
//   por el que se cargó, también después del botón de reset; al encender, la UART. El bit 0 de
//   0x2000_0018 ve solo los escogidos, su bit 1 dice si hay bytes de cualquiera de los dos, y
//   0x2000_001C da primero los de la UART. Con uno solo escogido, el otro repite cada AVISO ciclos
//   (2.2 s) "MISIRI: consola por USB" o "por UART", para quien lo esté viendo.
// - HDMI1 da 1920×1080 a 30 Hz con una terminal de texto (pantalla y hdmi). CONSOLA también escribe en
//   ella, y el bit 0 de 0x2000_0018 está en 1 si la UART o la pantalla están ocupadas: quien espera
//   a la UART espera a las dos. 0x2000_0020 (PANTALLA) escribe solo en la pantalla; leído, su bit 0
//   dice si está ocupada. 0x2000_0024 (PANTALLA_CURSOR), con una palabra completa, pone el cursor
//   en fila << 8 | columna, y leído lo da. 0x2000_0030 (PANTALLA_FORMATO) y 0x2000_0034
//   (PANTALLA_LUGAR), con palabras completas, cambian su tamaño y su lugar (ver pantalla), y leídos
//   los dan. 0x2000_0038 (VIDEO_MODO), con una palabra completa, escoge 1920×1080 a 30 Hz (0) o
//   1280×720 a 60 Hz (1) desde el cuadro siguiente; con el bit 1, sin sonido: solo la imagen, para un monitor
//   DVI. Leído da el que se ve, y el reset vuelve al 0.
//   Los relojes del video, 74.22 MHz de píxel y 371.09 MHz para serializar, salen de un MMCM.
// - El núcleo y lo que habla con él van a 60 MHz, de otro MMCM: 50 × 24 / 20, exactos. Nada corre
//   hasta que ese MMCM da su reloj estable.
// - Detrás de la terminal va una imagen que está en la DDR3 (grafico): el núcleo la escribe en la
//   ventana de 0x2800_0000 a 0x2FFF_FFFF, que da a sus primeros 128 MiB, y no la lee (da 0). Solo
//   espera si la cola de escrituras está llena. 0x2000_0028 (GRAFICO_ESCALA) es la escala, de 0
//   (sin imagen) a 15; leído, su bit 8 dice si la DDR3 ya está lista. 0x2000_002C (GRAFICO_PAGINA)
//   escoge la imagen que se ve, de 0 a 31, cada una de 4 MiB; leído da la que se ve. De
//   0x2000_0400 a 0x2000_07FC, con palabras completas, los 256 colores de la paleta (0x00RRGGBB);
//   leídos dan 0.
// - gpu dibuja en esa imagen sin el núcleo: de 0x2000_1004 a 0x2000_1068 están sus registros (ver
//   gpu), que se escriben con palabras completas y entran a una cola; con la cola llena, el núcleo
//   espera. Escribir en 0x2000_1000 (GPU_ESTADO) los deja en 0, como cada reset del núcleo. Leído,
//   de ahí a 0x2000_107C da lo mismo: en el bit 0, si queda algo por hacer, y en 14:8, los lugares
//   libres de la cola. Su aviso es la interrupción 1. Con CON_GPU en 0 no está, y todo eso da 0.
// - De 0x2000_0040 a 0x2000_007C (perifericos): 32 pines de propósito general en J9, dos temporizadores con PWM
//   (interrupciones 2 y 3), una cola de sonido a 48 kHz (la 4; con la cola llena, el núcleo espera), que sale por
//   HDMI1 y por dos pines, y un I2C que llega a la EEPROM y al sensor de temperatura de la placa y a dos pines más de J9.
// - De 0x2000_0080 a 0x2000_008C (red): Ethernet a 100 Mb por el JL2121 de la placa. Hasta que un programa lo
//   saca del reset, el chip está apagado y la placa no aparece en la red.
// - La DDR3 la maneja la MIG de Xilinx (el IP ddr3, que genera build.tcl desde ddr3.prj) a 400 MHz,
//   con 200 MHz de un PLL: su lado de usuario va a 100 MHz.
// - El cargador escucha la UART y el USB: con la marca A5 5A C3 3C por uno de los dos detiene el
//   núcleo, recibe un programa por ese, lo escribe en imem y lo arranca (protocolo en cargador.v).
//   Mientras carga, la UART y el USB son suyos y los LEDs y el display se apagan.
//   Las demás direcciones del bus contestan 0 y no guardan nada.
// -----------------------------------------------------------------------------
module ax7035b_top #(
    parameter IMEM_FILE = "",
    parameter SILENCIO  = 30000000,          // Medio segundo sin bytes a media carga: el cargador la deja
    parameter AVISO     = 134217728,         // 2.2 s entre avisos de por dónde va la consola
    parameter CON_GPU   = 1                  // 0: sin gpu; grafico va directo a la MIG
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

    wire [9:0]  azul, verde, rojo;
    wire [6:0]  renglon, letra;
    wire [7:0]  columna;
    wire [31:0] formato, lugar;
    wire [11:0] px;
    wire [10:0] py;
    wire [23:0] fondo;
    reg  [1:0]  modo_pedido;                 // VIDEO_MODO, en clk
    wire [1:0]  modo_activo;                 // El que se ve, en clk_pixel
    wire [31:0] muestra;                     // El sonido, en clk
    wire        cambia;
    hdmi u_hdmi (.clk_pixel(clk_pixel), .rst_n(video_listo[1]), .modo_pedido(modo_pedido), .modo(modo_activo),
                 .muestra(muestra), .cambia(cambia), .columnas(formato[7:0]), .renglones(formato[14:8]), .tamano(formato[17:16]), .opaca(formato[20]),
                 .x0(lugar[10:0]), .y0(lugar[26:16]), .renglon(renglon), .columna(columna), .letra(letra),
                 .x(px), .y(py), .fondo(fondo), .azul(azul), .verde(verde), .rojo(rojo));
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

    // Reset para la UART y el cargador, que trabajan desde antes de que termine el arranque, hasta
    // que el reloj es estable. LOCKED no va con ningún reloj: pasa por dos registros
    reg [1:0] estable = 2'b00;
    always @(posedge clk) estable <= {estable[0], reloj_listo};
    wire encendido = estable[1];

    // Lo que el cargador contesta a una carga desde la flash no sale por la UART: nadie lo espera,
    // y la trama llega más rápido de lo que la UART lo mandaría
    reg callado = 1'b1;

    // ---- Arranque: el programa guardado, si hay
    wire       listo, a_llego, a_sck, a_cs_n, a_mosi, s_sck, s_cs_n, s_mosi;
    wire [7:0] a_dato;
    arranque u_arranque (
        .clk   (clk),
        .empieza (encendido),
        .listo (listo),
        .llego (a_llego),
        .dato  (a_dato),
        .sck   (a_sck),
        .cs_n  (a_cs_n),
        .mosi  (a_mosi),
        .miso  (flash_miso)
    );
    assign flash_sck  = listo ? s_sck  : a_sck;
    assign flash_cs_n = listo ? s_cs_n : a_cs_n;
    assign flash_mosi = listo ? s_mosi : a_mosi;

    // ---- Bus externo: los LEDs
    wire [27:2] x_addr;
    wire [31:0] x_wdata;
    wire [3:0]  x_we;
    wire        x_req;
    reg  [3:0]  leds;
    wire [29:0] display;
    // Como dmem con su dirección, en la bajada del reloj se guarda a quién le toca y cuál de sus
    // registros: la segunda mitad del ciclo es toda para escoger el dato
    reg         en_consola, en_leds, en_display, en_estado, en_dato, en_pantalla, en_cursor, en_escala, en_pagina;
    reg         en_formato, en_lugar, en_modo, en_salida, en_perif, en_red, en_color, en_gpu, en_imagen;
    reg  [5:2]  cual;
    always @(negedge clk) begin
        cual        <= x_addr[5:2];
        en_consola  <= x_req & (x_addr == 26'd0);
        en_leds     <= x_req & (x_addr == 26'd4);
        en_display  <= x_req & (x_addr == 26'd5);
        en_estado   <= x_req & (x_addr == 26'd6);
        en_dato     <= x_req & (x_addr == 26'd7);
        en_pantalla <= x_req & (x_addr == 26'd8);
        en_cursor   <= x_req & (x_addr == 26'd9);
        en_escala   <= x_req & (x_addr == 26'd10);
        en_pagina   <= x_req & (x_addr == 26'd11);
        en_formato  <= x_req & (x_addr == 26'd12);
        en_lugar    <= x_req & (x_addr == 26'd13);
        en_modo     <= x_req & (x_addr == 26'd14);
        en_salida   <= x_req & (x_addr == 26'd15);
        en_perif    <= x_req & (x_addr[27:6] == 22'd1);            // 0x2000_0040 a 0x2000_007C
        en_red      <= x_req & (x_addr[27:4] == 24'd8);            // 0x2000_0080 a 0x2000_008C
        en_color    <= x_req & (x_addr[27:10] == 18'd1);           // 0x2000_0400 a 0x2000_07FC
        en_gpu      <= x_req & (x_addr[27:7] == 21'h20);           // 0x2000_1000 a 0x2000_107C
        en_imagen   <= x_req & x_addr[27];                         // 0x2800_0000 en adelante
    end
    wire        a_imagen = en_imagen & (x_we != 4'd0);
    wire [31:0] p_leido, r_leido;
    wire        p_espera;
    wire        g_lleno, g_lista;
    wire [3:0]  g_escala;
    wire [4:0]  g_mostrada;
    wire        p_ocupada;
    wire [6:0]  irq_ack;
    wire [15:0] cursor;
    wire        ocupada, recibido, llego;
    wire [7:0]  dato_rx, ultimo;
    wire        u_ocupada, u_recibido, u_llego;
    wire [7:0]  u_dato, u_ultimo;
    wire        cargando, carga_we, c_enviar, c_usb;
    wire [12:0] carga_indice;                // imem: 8,192 palabras
    wire [31:0] carga_dato;
    wire [7:0]  c_dato;
    wire        corre = listo & ~cargando;   // Lo que se reinicia con el núcleo
    always @(posedge clk) if (corre) callado <= 1'b0;

    always @(posedge clk) begin
        if (!corre || !rst_n) leds <= 4'd0;
        else if (en_leds & x_we[0]) leds <= x_wdata[3:0];
    end
    (* ASYNC_REG = "TRUE" *) reg [1:0] modo_visto_1, modo_visto;
    always @(posedge clk) begin
        if (!corre || !rst_n) modo_pedido <= 2'd0;
        else if (en_modo & (x_we == 4'b1111)) modo_pedido <= x_wdata[1:0];
        modo_visto_1 <= modo_activo;
        modo_visto   <= modo_visto_1;
    end
    assign led_n = ~leds;

    reg [1:0] salida;                        // SALIDA: bit 0 la UART, bit 1 el USB
    always @(posedge clk) begin
        if (!corre || !rst_n) salida <= {c_usb, ~c_usb};   // Por donde se cargó el programa
        else if (en_salida & x_we[0]) salida <= x_wdata[1:0];
    end

    // ---- El aviso, por el que no se escogió: a_pos es la letra que va, de 0 a 24 o 25
    reg [$clog2(AVISO)-1:0] t_aviso;
    reg        avisando, a_usb;              // a_usb: el aviso va por el USB (la consola, por la UART)
    reg  [4:0] a_pos;
    wire [8*26-1:0] a_texto = a_usb ? {"MISIRI: consola por UART", 8'h0D, 8'h0A}
                                    : {"MISIRI: consola por USB", 8'h0D, 8'h0A, 8'h00};
    wire [7:0] a_letra = a_texto[8 * (25 - a_pos) +: 8];
    wire       a_libre = a_usb ? ~salida[1] : ~salida[0];   // Si el programa lo escoge, el aviso se calla
    wire       a_manda = corre & avisando & a_libre & ~(a_usb ? u_ocupada : ocupada);
    always @(posedge clk) begin
        if (!corre || !rst_n) begin
            t_aviso  <= 0;
            avisando <= 1'b0;
            a_usb    <= 1'b0;
            a_pos    <= 5'd0;
        end else begin
            t_aviso <= (t_aviso == AVISO - 1) ? 0 : t_aviso + 1'b1;
            if (!avisando) begin
                if (t_aviso == AVISO - 1 && salida[0] != salida[1]) begin
                    avisando <= 1'b1;
                    a_usb    <= salida[0];
                    a_pos    <= 5'd0;
                end
            end else if (!a_libre || (a_manda && a_pos == (a_usb ? 5'd25 : 5'd24))) avisando <= 1'b0;
            else if (a_manda) a_pos <= a_pos + 5'd1;
        end
    end

    siete_segmentos u_display (
        .clk      (clk),
        .rst_n    (rst_n & corre),
        .escribir (en_display & (x_we == 4'b1111)),
        .dato     (x_wdata[29:0]),
        .valor    (display),
        .seg_n    (seg_n),
        .sel_n    (sel_n)
    );

    pantalla u_pantalla (
        .clk          (clk),
        .rst_n        (rst_n & corre),
        .escribir     ((en_consola | en_pantalla) & x_we[0]),
        .poner_cursor (en_cursor & (x_we == 4'b1111)),
        .poner_formato (en_formato & (x_we == 4'b1111)),
        .poner_lugar  (en_lugar & (x_we == 4'b1111)),
        .dato         (x_wdata[26:0]),
        .ocupada      (p_ocupada),
        .cursor       (cursor),
        .formato      (formato),
        .lugar        (lugar),
        .clk_pixel    (clk_pixel),
        .renglon      (renglon),
        .columna      (columna),
        .letra        (letra)
    );

    // ---- Pines, temporizadores, sonido e I2C. Un pin que no es de salida se queda suelto; las líneas del
    // I2C solo se bajan
    wire [31:0] g_sale, g_es_salida;
    wire [2:0]  baja_scl, baja_sda, p_irq;
    genvar k;
    generate
        for (k = 0; k < 32; k = k + 1) begin : pin
            assign gpio[k] = g_es_salida[k] ? g_sale[k] : 1'bz;
        end
        for (k = 0; k < 3; k = k + 1) begin : linea
            assign i2c_scl[k] = baja_scl[k] ? 1'b0 : 1'bz;
            assign i2c_sda[k] = baja_sda[k] ? 1'b0 : 1'bz;
        end
    endgenerate
    perifericos u_perifericos (
        .clk        (clk),
        .rst_n      (rst_n & corre),
        .pedir      (en_perif),
        .indice     (cual),
        .bytes      (x_we),
        .dato       (x_wdata),
        .leido      (p_leido),
        .espera     (p_espera),
        .irq        (p_irq),
        .ack        (irq_ack[3:1]),
        .pines      (gpio),
        .salen      (g_sale),
        .son_salida (g_es_salida),
        .muestra    (muestra),
        .cambia     (cambia),
        .scl        (i2c_scl),
        .sda        (i2c_sda),
        .baja_scl   (baja_scl),
        .baja_sda   (baja_sda)
    );

    wire mdio_sale, mdio_manda;
    assign red_mdio = mdio_manda ? mdio_sale : 1'bz;
    red u_red (
        .clk        (clk),
        .rst_n      (rst_n & corre),
        .pedir      (en_red),
        .indice     (cual[3:2]),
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

    // La imagen va a la DDR3 por gpu, que mete lo que dibuja cuando grafico no pide nada
    wire [27:0]  g_addr;
    wire [2:0]   g_cmd;
    wire         g_en, g_rdy, g_wdf_wren, g_wdf_rdy, g_rd_valid;
    wire [127:0] g_wdf_data;
    wire [15:0]  g_wdf_mask;
    wire         gpu_llena, gpu_ocupada, gpu_irq;
    wire [6:0]   gpu_libres;
    generate if (CON_GPU) begin : con_gpu
        gpu u_gpu (
            .clk          (clk),
            .rst_n        (rst_n & corre),
            .escribir     (en_gpu & (x_we == 4'b1111)),
            .cual         (x_addr[6:2]),
            .dato         (x_wdata),
            .llena        (gpu_llena),
            .ocupada      (gpu_ocupada),
            .libres       (gpu_libres),
            .irq          (gpu_irq),
            .ack          (irq_ack[0]),
            .ui_clk       (ui_clk),
            .ui_rst_n     (~ui_clk_sync_rst),
            .g_addr       (g_addr),
            .g_cmd        (g_cmd),
            .g_en         (g_en),
            .g_rdy        (g_rdy),
            .g_wdf_data   (g_wdf_data),
            .g_wdf_mask   (g_wdf_mask),
            .g_wdf_wren   (g_wdf_wren),
            .g_wdf_rdy    (g_wdf_rdy),
            .g_rd_data_valid (g_rd_valid),
            .app_addr     (app_addr),
            .app_cmd      (app_cmd),
            .app_en       (app_en),
            .app_rdy      (app_rdy),
            .app_wdf_data (app_wdf_data),
            .app_wdf_mask (app_wdf_mask),
            .app_wdf_wren (app_wdf_wren),
            .app_wdf_rdy  (app_wdf_rdy),
            .app_rd_data  (app_rd_data),
            .app_rd_data_valid (app_rd_data_valid)
        );
    end else begin : sin_gpu
        assign app_addr     = g_addr;
        assign app_cmd      = g_cmd;
        assign app_en       = g_en;
        assign g_rdy        = app_rdy;
        assign app_wdf_data = g_wdf_data;
        assign app_wdf_mask = g_wdf_mask;
        assign app_wdf_wren = g_wdf_wren;
        assign g_wdf_rdy    = app_wdf_rdy;
        assign g_rd_valid   = app_rd_data_valid;
        assign gpu_llena    = 1'b0;
        assign gpu_ocupada  = 1'b0;
        assign gpu_libres   = 7'd0;
        assign gpu_irq      = 1'b0;
    end endgenerate

    grafico u_grafico (
        .clk          (clk),
        .rst_n        (rst_n & corre),
        .escribir     (a_imagen),
        .palabra      (x_addr[26:2]),
        .dato         (x_wdata),
        .bytes        (x_we),
        .lleno        (g_lleno),
        .poner_escala (en_escala & x_we[0]),
        .poner_pagina (en_pagina & x_we[0]),
        .poner_color  (en_color & (x_we == 4'b1111)),
        .indice       (x_addr[9:2]),
        .escala       (g_escala),
        .mostrada     (g_mostrada),
        .lista        (g_lista),
        .ui_clk       (ui_clk),
        .ui_rst_n     (~ui_clk_sync_rst),
        .calibrada    (calibrada),
        .app_addr     (g_addr),
        .app_cmd      (g_cmd),
        .app_en       (g_en),
        .app_rdy      (g_rdy),
        .app_wdf_data (g_wdf_data),
        .app_wdf_mask (g_wdf_mask),
        .app_wdf_wren (g_wdf_wren),
        .app_wdf_rdy  (g_wdf_rdy),
        .app_rd_data  (app_rd_data),
        .app_rd_data_valid (g_rd_valid),
        .clk_pixel    (clk_pixel),
        .rst_pixel_n  (video_listo[1]),
        .modo         (modo_activo[0]),
        .x            (px),
        .y            (py),
        .color        (fondo)
    );

    uart u_uart (
        .clk      (clk),
        .rst_n    (rst_n & encendido),
        .rx       (uart_rx),
        .tx       (uart_tx),
        .enviar   (cargando ? c_enviar & ~callado & ~c_usb : (en_consola & x_we[0] & salida[0]) | (a_manda & ~a_usb)),
        .dato_tx  (cargando ? c_dato : salida[0] ? x_wdata[7:0] : a_letra),
        .ocupada  (ocupada),
        .leido    ((en_dato & (x_we == 4'd0)) | cargando),   // Los bytes de una carga son del cargador, no del programa
        .dato_rx  (dato_rx),
        .recibido (recibido),
        .llego    (llego),
        .ultimo   (ultimo)
    );

    usb u_usb (
        .clk      (clk),
        .rst_n    (rst_n & encendido),
        .enviar   (cargando ? c_enviar & ~callado & c_usb : (en_consola & x_we[0] & salida[1]) | (a_manda & a_usb)),
        .dato_tx  (cargando ? c_dato : salida[1] ? x_wdata[7:0] : a_letra),
        .ocupada  (u_ocupada),
        .leido    ((en_dato & (x_we == 4'd0) & ~recibido) | cargando),   // La UART va primero
        .dato_rx  (u_dato),
        .recibido (u_recibido),
        .llego    (u_llego),
        .ultimo   (u_ultimo),
        .d        (usb_d),
        .rxf_n    (usb_rxf_n),
        .txe_n    (usb_txe_n),
        .rd_n     (usb_rd_n),
        .wr_n     (usb_wr_n),
        .siwu_n   (usb_siwu_n)
    );

    cargador #(.SILENCIO(SILENCIO)) u_cargador (
        .clk          (clk),
        .rst_n        (rst_n & encendido),
        .llego        (listo ? llego : a_llego),
        .byte_rx      (listo ? ultimo : a_dato),
        .llego_usb    (listo & u_llego),
        .byte_usb     (u_ultimo),
        .usb          (c_usb),
        .ocupada      ((c_usb ? u_ocupada : ocupada) & ~callado),
        .enviar       (c_enviar),
        .dato_tx      (c_dato),
        .cargando     (cargando),
        .carga_we     (carga_we),
        .carga_indice (carga_indice),
        .carga_dato   (carga_dato)
    );

    // Contesta uno solo: basta un OR
    wire [31:0] x_rdata = ({32{en_leds}}     & {28'd0, leds})
                        | ({32{en_display}}  & {2'd0, display})
                        | ({32{en_estado}}   & {30'd0, recibido | u_recibido, (salida[0] & ocupada) | (salida[1] & u_ocupada) | p_ocupada})
                        | ({32{en_dato}}     & {24'd0, recibido ? dato_rx : u_dato})
                        | ({32{en_pantalla}} & {31'd0, p_ocupada})
                        | ({32{en_cursor}}   & {16'd0, cursor})
                        | ({32{en_escala}}   & {23'd0, g_lista, 4'd0, g_escala})
                        | ({32{en_pagina}}   & {27'd0, g_mostrada})
                        | ({32{en_formato}}  & formato)
                        | ({32{en_lugar}}    & lugar)
                        | ({32{en_modo}}     & {30'd0, modo_visto})
                        | ({32{en_salida}}   & {30'd0, salida})
                        | ({32{en_perif}}    & p_leido)
                        | ({32{en_red}}      & r_leido)
                        | ({32{en_gpu}}      & {17'd0, gpu_libres, 7'd0, gpu_ocupada});

    misiri_soc #(.IMEM_FILE(IMEM_FILE)) u_soc (
        .clk         (clk),
        .rst_n       (rst_n & corre),
        .core_enable (1'b1),
        .carga_we     (carga_we),
        .carga_indice (carga_indice),
        .carga_dato   (carga_dato),
        .irq_vect    ({3'd0, p_irq, gpu_irq}),
        .irq_ack     (irq_ack),
        .x_addr      (x_addr),
        .x_wdata     (x_wdata),
        .x_we        (x_we),
        .x_req       (x_req),
        .x_rdata     (x_rdata),
        .x_ready     (~((a_imagen & g_lleno) | (en_gpu & (x_we != 4'd0) & gpu_llena) | p_espera)),
        .flash_sck   (s_sck),
        .flash_cs_n  (s_cs_n),
        .flash_mosi  (s_mosi),
        .flash_miso  (flash_miso)
    );
endmodule
