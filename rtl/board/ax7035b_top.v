`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// ax7035b_top: misiri_soc en la placa Alinx AX7035B. Lo conecta con el reloj de 50 MHz, el botón
// de reset, los cuatro LEDs, el display de siete segmentos, la UART (por el chip USB de la placa)
// y la flash N25Q128 donde la FPGA guarda su configuración.
//
// - El reloj de la flash sale por el pin CCLK, que solo se maneja con STARTUPE2. Después de
//   configurar la FPGA, STARTUPE2 se come los tres primeros flancos: el top da cuatro pulsos
//   con la flash sin seleccionar y hasta entonces suelta el reset.
// - En el bus externo, 0x2000_0010 son los LEDs: bit k en 1 prende LEDk+1. 0x2000_0014 es el
//   display: seis dígitos hexadecimales y sus puntos (siete_segmentos). Los dos se leen igual.
// - La UART, a 115200 baudios: escribir en 0x2000_0000 (CONSOLA) manda un byte, si no está
//   ocupada; 0x2000_0018 dice si está ocupada (bit 0) y si llegó un byte (bit 1); leer
//   0x2000_001C da el byte y baja el bit 1. Ocupada en 1 hace que la simulación, donde esa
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
    wire        en_display = x_req & (x_addr == 26'd5);
    wire [29:0] display;
    wire        en_consola = x_req & (x_addr == 26'd0);
    wire        en_estado  = x_req & (x_addr == 26'd6);
    wire        en_dato    = x_req & (x_addr == 26'd7);
    wire        ocupada, recibido, llego;
    wire [7:0]  dato_rx;
    wire        cargando, carga_we, c_enviar;
    wire [13:0] carga_indice;
    wire [31:0] carga_dato;
    wire [7:0]  c_dato;
    wire        corre = listo & ~cargando;   // Lo que se reinicia con el núcleo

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
        .rst_n    (rst_n & listo),
        .rx       (uart_rx),
        .tx       (uart_tx),
        .enviar   (cargando ? c_enviar : en_consola & x_we[0]),
        .dato_tx  (cargando ? c_dato : x_wdata[7:0]),
        .ocupada  (ocupada),
        .leido    (en_dato & (x_we == 4'd0)),
        .dato_rx  (dato_rx),
        .recibido (recibido),
        .llego    (llego)
    );

    cargador #(.SILENCIO(SILENCIO)) u_cargador (
        .clk          (clk_50m),
        .rst_n        (rst_n & listo),
        .llego        (llego),
        .byte_rx      (dato_rx),
        .ocupada      (ocupada),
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
        .flash_sck   (flash_sck),
        .flash_cs_n  (cs_n),
        .flash_mosi  (flash_mosi),
        .flash_miso  (flash_miso)
    );
endmodule
