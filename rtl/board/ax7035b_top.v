`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// ax7035b_top: misiri_soc en la placa Alinx AX7035B. Lo conecta con el reloj de 50 MHz, el botón
// de reset, los cuatro LEDs, el display de siete segmentos, la UART (por el chip USB de la placa)
// y una flash SPI externa para los programas, en el conector J10.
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
// - El cargador escucha la UART: con la marca A5 5A C3 3C detiene el núcleo, recibe un programa,
//   lo escribe en imem y lo arranca (protocolo en cargador.v). Mientras carga, la UART es suya y
//   los LEDs y el display se apagan.
//   Las demás direcciones del bus contestan 0 y no guardan nada.
// -----------------------------------------------------------------------------
module ax7035b_top #(
    parameter IMEM_FILE = "",
    parameter SILENCIO  = 25000000           // Medio segundo sin bytes a media carga: el cargador la deja
)(
    input  wire       clk_50m,
    input  wire       rst_n,              // Botón RESET: 0 mientras está apretado
    output wire [3:0] led_n,              // 0 prende el LED
    output wire [7:0] seg_n,              // Segmentos A..G y punto del display: 0 prende
    output wire [5:0] sel_n,              // Dígito del display, sel_n[0] el de la derecha: 0 lo prende
    input  wire       uart_rx,            // Lo que manda la PC
    output wire       uart_tx,            // Lo que recibe la PC

    output wire       flash_cs_n,         // Flash externa del programa (J10)
    output wire       flash_sck,
    output wire       flash_mosi,
    input  wire       flash_miso,
    output wire       qspi_cs_n           // Flash de configuración: siempre sin seleccionar
);
    assign qspi_cs_n = 1'b1;

    // Un ciclo de reset al configurarse la FPGA, para la UART y el cargador, que trabajan desde
    // antes de que termine el arranque
    reg encendido = 1'b0;
    always @(posedge clk_50m) encendido <= 1'b1;

    // Lo que el cargador contesta a una carga desde la flash no sale por la UART: nadie lo espera,
    // y la trama llega más rápido de lo que la UART lo mandaría
    reg callado = 1'b1;

    // ---- Arranque: el programa guardado, si hay
    wire       listo, a_llego, a_sck, a_cs_n, a_mosi, s_sck, s_cs_n, s_mosi;
    wire [7:0] a_dato;
    arranque u_arranque (
        .clk   (clk_50m),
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
    wire        en_leds = x_req & (x_addr == 26'd4);
    wire        en_display = x_req & (x_addr == 26'd5);
    wire [29:0] display;
    wire        en_consola = x_req & (x_addr == 26'd0);
    wire        en_estado  = x_req & (x_addr == 26'd6);
    wire        en_dato    = x_req & (x_addr == 26'd7);
    wire        ocupada, recibido, llego;
    wire [7:0]  dato_rx, ultimo;
    wire        cargando, carga_we, c_enviar;
    wire [11:0] carga_indice;                // imem: 4,096 palabras
    wire [31:0] carga_dato;
    wire [7:0]  c_dato;
    wire        corre = listo & ~cargando;   // Lo que se reinicia con el núcleo
    always @(posedge clk_50m) if (corre) callado <= 1'b0;

    always @(posedge clk_50m) begin
        if (!corre || !rst_n) leds <= 4'd0;
        else if (en_leds & x_we[0]) leds <= x_wdata[3:0];
    end
    assign led_n = ~leds;

    siete_segmentos u_display (
        .clk      (clk_50m),
        .rst_n    (rst_n & corre),
        .escribir (en_display & (x_we == 4'b1111)),
        .dato     (x_wdata[29:0]),
        .valor    (display),
        .seg_n    (seg_n),
        .sel_n    (sel_n)
    );

    uart u_uart (
        .clk      (clk_50m),
        .rst_n    (rst_n & encendido),
        .rx       (uart_rx),
        .tx       (uart_tx),
        .enviar   (cargando ? c_enviar & ~callado : en_consola & x_we[0]),
        .dato_tx  (cargando ? c_dato : x_wdata[7:0]),
        .ocupada  (ocupada),
        .leido    ((en_dato & (x_we == 4'd0)) | cargando),   // Los bytes de una carga son del cargador, no del programa
        .dato_rx  (dato_rx),
        .recibido (recibido),
        .llego    (llego),
        .ultimo   (ultimo)
    );

    cargador #(.SILENCIO(SILENCIO)) u_cargador (
        .clk          (clk_50m),
        .rst_n        (rst_n & encendido),
        .llego        (listo ? llego : a_llego),
        .byte_rx      (listo ? ultimo : a_dato),
        .ocupada      (ocupada & ~callado),
        .enviar       (c_enviar),
        .dato_tx      (c_dato),
        .cargando     (cargando),
        .carga_we     (carga_we),
        .carga_indice (carga_indice),
        .carga_dato   (carga_dato)
    );

    misiri_soc #(.IMEM_FILE(IMEM_FILE)) u_soc (
        .clk         (clk_50m),
        .rst_n       (rst_n & corre),
        .core_enable (1'b1),
        .carga_we     (carga_we),
        .carga_indice (carga_indice),
        .carga_dato   (carga_dato),
        .irq_vect    (7'd0),
        .irq_ack     (),
        .x_addr      (x_addr),
        .x_wdata     (x_wdata),
        .x_we        (x_we),
        .x_req       (x_req),
        .x_rdata     (en_leds    ? {28'd0, leds}
                    : en_display ? {2'd0, display}
                    : en_estado  ? {30'd0, recibido, ocupada}
                    : en_dato    ? {24'd0, dato_rx}
                    : 32'd0),
        .x_ready     (1'b1),
        .flash_sck   (s_sck),
        .flash_cs_n  (s_cs_n),
        .flash_mosi  (s_mosi),
        .flash_miso  (flash_miso)
    );
endmodule
