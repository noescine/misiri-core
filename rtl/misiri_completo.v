`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// misiri_completo: MISIRI con todo lo que es igual en una placa o en un chip: misiri_soc, su consola (UART, USB y
// pantalla), la carga de programas, los pines, el sonido, el video y la GPU. Afuera quedan los relojes, la
// memoria de la imagen, los pines de dos sentidos y lo que cada placa agregue a su bus.
//
// - Reinicios: encendido vale 0 solo al encender, hasta que clk es estable; rst_n es el botón, que reinicia el
//   programa. rst_programa_n vale 0 mientras no corre ninguno: con el botón, durante una carga o al arrancar.
//   Los de los otros relojes, ui_rst_n y rst_pixel_n, son también solo para encender.
// - Al encender, arranque busca un programa guardado en la flash externa y, si está
//   bien, se lo da al cargador. Mientras tanto la flash es suya y el núcleo no corre; después la
//   flash es de misiri_soc (spi_flash).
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
// - La pantalla: una terminal de texto (pantalla y video) a 1920×1080 y 30 Hz. CONSOLA también escribe en
//   ella, y el bit 0 de 0x2000_0018 está en 1 si la UART o la pantalla están ocupadas: quien espera
//   a la UART espera a las dos. 0x2000_0020 (PANTALLA) escribe solo en la pantalla; leído, su bit 0
//   dice si está ocupada. 0x2000_0024 (PANTALLA_CURSOR), con una palabra completa, pone el cursor
//   en fila << 8 | columna, y leído lo da. 0x2000_0030 (PANTALLA_FORMATO) y 0x2000_0034
//   (PANTALLA_LUGAR), con palabras completas, cambian su tamaño y su lugar (ver pantalla), y leídos
//   los dan. 0x2000_0038 (VIDEO_MODO), con una palabra completa, escoge 1920×1080 a 30 Hz (0) o
//   1280×720 a 60 Hz (1) desde el cuadro siguiente; con el bit 1, sin sonido: solo la imagen, para un monitor
//   DVI. Leído da el que se ve, y el reset vuelve al 0.
// - Detrás de la terminal va una imagen que está en la memoria de afuera (grafico): el núcleo la escribe en la
//   ventana de 0x2800_0000 a 0x2FFF_FFFF, que da a sus primeros 128 MiB, y no la lee (da 0). Solo
//   espera si la cola de escrituras está llena. 0x2000_0028 (GRAFICO_ESCALA) es la escala, de 0
//   (sin imagen) a 15; leído, su bit 8 dice si esa memoria ya está lista. 0x2000_002C (GRAFICO_PAGINA)
//   escoge la imagen que se ve, de 0 a 31, cada una de 4 MiB; leído da la que se ve. De
//   0x2000_0400 a 0x2000_07FC, con palabras completas, los 256 colores de la paleta (0x00RRGGBB);
//   leídos dan 0.
// - gpu dibuja en esa imagen sin el núcleo: de 0x2000_1004 a 0x2000_1068 están sus registros (ver
//   gpu), que se escriben con palabras completas y entran a una cola; con la cola llena, el núcleo
//   espera. Escribir en 0x2000_1000 (GPU_ESTADO) los deja en 0, como cada reset del núcleo. Leído,
//   de ahí a 0x2000_107C da lo mismo: en el bit 0, si queda algo por hacer, y en 14:8, los lugares
//   libres de la cola. Su aviso es la interrupción 1. Con CON_GPU en 0 no está, y todo eso da 0.
// - De 0x2000_0040 a 0x2000_007C (perifericos): 32 pines de propósito general, dos temporizadores con PWM
//   (interrupciones 2 y 3), una cola de sonido a 48 kHz (la 4; con la cola llena, el núcleo espera) y un I2C en
//   uno de tres pares de líneas.
// - app_*, la memoria de la imagen: la interfaz de usuario de la MIG de Xilinx, con palabras de 16 bytes y ui_clk.
// - El cargador escucha la UART y el USB: con la marca A5 5A C3 3C por uno de los dos detiene el
//   núcleo, recibe un programa por ese, lo escribe en imem y lo arranca (protocolo en cargador.v).
//   Mientras carga, la UART y el USB son suyos.
// - Las demás direcciones salen por x_*, para lo que tenga la placa, que contesta en x_otros en el mismo ciclo: 0 si
//   no es suya. Nadie más las guarda.
// -----------------------------------------------------------------------------
module misiri_completo #(
    parameter IMEM_FILE  = "",
    parameter FRECUENCIA = 60000000,         // La de clk, en Hz: de ahí salen los tiempos de la UART, el sonido y el I2C
    parameter SILENCIO   = FRECUENCIA / 2,   // Medio segundo sin bytes a media carga: el cargador la deja
    parameter AVISO      = 134217728,        // Ciclos entre avisos de por dónde va la consola: 2.2 s a 60 MHz
    parameter LETRAS     = 14,               // La terminal guarda 2^LETRAS (ver pantalla)
    parameter COLA       = 9,                // Y la cola de escrituras a la imagen, 2^COLA (ver grafico)
    parameter CON_GPU    = 1                 // 0: sin gpu; grafico va directo a la memoria
)(
    input  wire         clk,
    input  wire         encendido,
    input  wire         rst_n,
    output wire         rst_programa_n,

    input  wire         uart_rx,
    output wire         uart_tx,
    input  wire [7:0]   usb_entra,          // El FT232H, en FIFO 245 asíncrono: con usb_maneja en 1, el bus lleva usb_sale
    output wire [7:0]   usb_sale,
    output wire         usb_maneja,
    input  wire         usb_rxf_n,
    input  wire         usb_txe_n,
    output wire         usb_rd_n,
    output wire         usb_wr_n,
    output wire         usb_siwu_n,
    output wire         flash_cs_n,
    output wire         flash_sck,
    output wire         flash_mosi,
    input  wire         flash_miso,

    input  wire [31:0]  pines,              // Un pin que no es de salida se queda suelto; las líneas del I2C solo se bajan
    output wire [31:0]  salen,
    output wire [31:0]  son_salida,
    input  wire [2:0]   scl,
    input  wire [2:0]   sda,
    output wire [2:0]   baja_scl,
    output wire [2:0]   baja_sda,

    output wire [27:2]  x_addr,
    output wire [31:0]  x_wdata,
    output wire [3:0]   x_we,
    output wire         x_req,
    input  wire [31:0]  x_otros,

    input  wire         ui_clk,
    input  wire         ui_rst_n,
    input  wire         calibrada,          // La memoria ya se puede usar
    output wire [27:0]  app_addr,
    output wire [2:0]   app_cmd,
    output wire         app_en,
    input  wire         app_rdy,
    output wire [127:0] app_wdf_data,
    output wire [15:0]  app_wdf_mask,
    output wire         app_wdf_wren,
    input  wire         app_wdf_rdy,
    input  wire [127:0] app_rd_data,
    input  wire         app_rd_data_valid,

    input  wire         clk_pixel,
    input  wire         rst_pixel_n,
    output wire [1:0]   modo,               // Lo que se ve (ver video)
    output wire [11:0]  x,
    output wire [10:0]  y,
    output wire [23:0]  tono,
    output wire         de,
    output wire         vsync,
    output wire         hsync,
    output wire [31:0]  muestra,            // Lo que suena (ver sonido)
    output wire         cambia
);
    // Lo que el cargador contesta a una carga desde la flash no sale por la UART: nadie lo espera,
    // y la trama llega más rápido de lo que la UART lo mandaría
    reg callado;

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

    // ---- Bus externo
    // Como dmem con su dirección, en la bajada del reloj se guarda a quién le toca y cuál de sus
    // registros: la segunda mitad del ciclo es toda para escoger el dato
    reg         en_consola, en_estado, en_dato, en_pantalla, en_cursor, en_escala, en_pagina;
    reg         en_formato, en_lugar, en_modo, en_salida, en_perif, en_color, en_gpu, en_imagen;
    reg  [5:2]  cual;
    always @(negedge clk) begin
        cual        <= x_addr[5:2];
        en_consola  <= x_req & (x_addr == 26'd0);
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
        en_color    <= x_req & (x_addr[27:10] == 18'd1);           // 0x2000_0400 a 0x2000_07FC
        en_gpu      <= x_req & (x_addr[27:7] == 21'h20);           // 0x2000_1000 a 0x2000_107C
        en_imagen   <= x_req & x_addr[27];                         // 0x2800_0000 en adelante
    end
    wire        a_imagen = en_imagen & (x_we != 4'd0);
    wire [31:0] p_leido, formato, lugar;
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
    wire        corre = listo & ~cargando;
    assign rst_programa_n = rst_n & corre;   // Lo que se reinicia con el núcleo
    always @(posedge clk) callado <= ~encendido | (callado & ~corre);

    reg  [1:0]  modo_pedido;
    (* ASYNC_REG = "TRUE" *) reg [1:0] modo_visto_1, modo_visto;
    always @(posedge clk) begin
        if (!rst_programa_n) modo_pedido <= 2'd0;
        else if (en_modo & (x_we == 4'b1111)) modo_pedido <= x_wdata[1:0];
        modo_visto_1 <= modo;
        modo_visto   <= modo_visto_1;
    end

    reg hay_byte;                            // Interrupción 5: llegó un byte para el programa
    always @(posedge clk) hay_byte <= rst_programa_n & (llego | u_llego | (hay_byte & ~irq_ack[4]));

    reg [1:0] salida;                        // SALIDA: bit 0 la UART, bit 1 el USB
    always @(posedge clk) begin
        if (!rst_programa_n) salida <= {c_usb, ~c_usb};   // Por donde se cargó el programa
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
        if (!rst_programa_n) begin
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

    wire [6:0]  renglon, letra;
    wire [7:0]  columna;
    wire [23:0] fondo;
    pantalla #(.BITS(LETRAS)) u_pantalla (
        .clk          (clk),
        .rst_n        (rst_programa_n),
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

    video u_video (.clk_pixel(clk_pixel), .rst_n(rst_pixel_n), .modo_pedido(modo_pedido), .modo(modo),
                   .columnas(formato[7:0]), .renglones(formato[14:8]), .tamano(formato[17:16]), .opaca(formato[20]),
                   .x0(lugar[10:0]), .y0(lugar[26:16]), .renglon(renglon), .columna(columna), .letra(letra),
                   .x(x), .y(y), .fondo(fondo), .tono(tono), .de(de), .vsync(vsync), .hsync(hsync));

    // ---- Pines, temporizadores, sonido e I2C
    wire [2:0]  p_irq;
    perifericos #(.FRECUENCIA(FRECUENCIA)) u_perifericos (
        .clk        (clk),
        .rst_n      (rst_programa_n),
        .pedir      (en_perif),
        .indice     (cual),
        .bytes      (x_we),
        .dato       (x_wdata),
        .leido      (p_leido),
        .espera     (p_espera),
        .irq        (p_irq),
        .ack        (irq_ack[3:1]),
        .pines      (pines),
        .salen      (salen),
        .son_salida (son_salida),
        .muestra    (muestra),
        .cambia     (cambia),
        .scl        (scl),
        .sda        (sda),
        .baja_scl   (baja_scl),
        .baja_sda   (baja_sda)
    );

    // La imagen va a su memoria por gpu, que mete lo que dibuja cuando grafico no pide nada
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
            .encendido    (encendido),
            .rst_n        (rst_programa_n),
            .escribir     (en_gpu & (x_we == 4'b1111)),
            .cual         (x_addr[6:2]),
            .dato         (x_wdata),
            .llena        (gpu_llena),
            .ocupada      (gpu_ocupada),
            .libres       (gpu_libres),
            .irq          (gpu_irq),
            .ack          (irq_ack[0]),
            .ui_clk       (ui_clk),
            .ui_rst_n     (ui_rst_n),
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

    grafico #(.COLA(COLA)) u_grafico (
        .clk          (clk),
        .encendido    (encendido),
        .rst_n        (rst_programa_n),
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
        .ui_rst_n     (ui_rst_n),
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
        .rst_pixel_n  (rst_pixel_n),
        .modo         (modo[0]),
        .x            (x),
        .y            (y),
        .color        (fondo)
    );

    uart #(.CICLOS_BIT((FRECUENCIA + 460800) / 921600)) u_uart (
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
        .d_entra  (usb_entra),
        .d_sale   (usb_sale),
        .maneja   (usb_maneja),
        .rxf_n    (usb_rxf_n),
        .txe_n    (usb_txe_n),
        .rd_n     (usb_rd_n),
        .wr_n     (usb_wr_n),
        .siwu_n   (usb_siwu_n)
    );

    cargador #(.SILENCIO(SILENCIO)) u_cargador (
        .clk          (clk),
        .encendido    (encendido),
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
    wire [31:0] x_rdata = x_otros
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
                        | ({32{en_gpu}}      & {17'd0, gpu_libres, 7'd0, gpu_ocupada});

    misiri_soc #(.IMEM_FILE(IMEM_FILE)) u_soc (
        .clk         (clk),
        .rst_n       (rst_programa_n),
        .core_enable (1'b1),
        .carga_we     (carga_we),
        .carga_indice (carga_indice),
        .carga_dato   (carga_dato),
        .irq_vect    ({2'd0, hay_byte, p_irq, gpu_irq}),
        .irq_ack     (irq_ack),
        .x_addr      (x_addr),
        .x_wdata     (x_wdata),
        .x_we        (x_we),
        .x_req       (x_req),
        .x_rdata     (x_rdata),
        .x_ready     (~((a_imagen & g_lleno) | (en_gpu & (x_we != 4'd0) & gpu_llena) | p_espera)),
        .x_firme     (1'b0),
        .flash_sck   (s_sck),
        .flash_cs_n  (s_cs_n),
        .flash_mosi  (s_mosi),
        .flash_miso  (flash_miso)
    );
endmodule
