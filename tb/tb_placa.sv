`timescale 1ns / 1ps
`include "w25q.svh"
`include "ddr3.svh"
`include "ft232h.svh"
`include "i2c.svh"

// -----------------------------------------------------------------------------
// tb_placa: ax7035b_top con sw/hex/placa.hex y una flash W25Q vacía en J10. Comprueba que el
// programa identifica la flash y la muestra en el display, prende el primer LED, saluda en la pantalla
// de HDMI1, en la UART y en el USB, devuelve el texto que le llega y ejecuta el C y el ensamblador,
// también si por el USB llega de un golpe más de lo que cabe en la cola; que el botón de reset apaga
// los LEDs y que la flash de configuración nunca se selecciona. Lo que hace el arranque con un
// programa guardado: tb_arranque. Después carga otro programa por la UART
// (cargador): con la suma bien corre, con la suma mal contesta ERR y deja el núcleo detenido.
// Al final carga uno que escribe en la ventana de la DDR3 (con ddr3.svh en lugar de la MIG)
// mientras la MIG no acepta nada: la cola se llena, el núcleo espera y, cuando la MIG vuelve, todo
// llega a su lugar. Otro le manda una orden a gpu, que dibuja en la DDR3 y avisa con la interrupción
// 1. Otro usa los pines, un temporizador, el sonido y el I2C (con i2c.svh), y otro manda una trama por la red, que el
// cable le regresa. Otro lee de vuelta cada registro. El USB 2.0 (con ft232h.svh): con la consola en la UART, el USB repite el aviso; y un programa
// cargado por el USB pone la consola en el USB: lo que imprime sale solo por ahí, y la UART repite
// el aviso.
// -----------------------------------------------------------------------------

module tb_placa;
    localparam BIT = 65;                      // 921600 baudios a 60 MHz
    reg        clk = 0, rst_n = 1, uart_rx = 1;
    wire       uart_tx;
    string     texto = "";                    // Lo que ha salido por la UART
    wire [3:0] led_n;
    wire [7:0] seg_n;
    wire [5:0] sel_n;
    wire       cs_n, sck, mosi, miso, qspi_cs_n;
    wire       tmds_clk_p, tmds_clk_n, hdmi_out_en;
    wire [7:0] usb_d;
    wire       usb_rxf_n, usb_txe_n, usb_rd_n, usb_wr_n, usb_siwu_n, usb_oe_n;
    localparam AVISO = 30000;
    wire [2:0] tmds_p, tmds_n;
    tri1 [31:0] gpio;                         // Con las resistencias de la FPGA
    tri1 [2:0]  i2c_scl, i2c_sda;
    wire        red_txc, red_tx_en, red_mdc, red_rst_n;
    wire [3:0]  red_txd;
    tri1        red_mdio;
    reg         red_rxc = 0, red_rx_dv = 0;
    reg  [3:0]  red_rxd = 0;                  // Lo que sale regresa, con el reloj 2 ns atrás, como en el chip
    always @(red_txc) red_rxc <= #2 red_txc;
    always @(posedge red_txc) {red_rx_dv, red_rxd} <= {red_tx_en, red_txd};
    int        malos = 0;
    always #8.3333 clk = ~clk;                // 60 MHz
    // El video lo prueba tb_hdmi. Aquí el MMCM se queda en reset, y el video también: los
    // modelos del MMCM y de OSERDESE2 hacían la simulación veinte veces más lenta
    initial force dut.u_mmcm.RST = 1'b1;
    // El MMCM del núcleo también: su reloj de 60 MHz lo da el testbench, estable desde el principio
    initial begin
        force dut.u_reloj.RST = 1'b1;
        force dut.clk = clk;
        force dut.reloj_listo = 1'b1;
    end
    // Lo mismo con el PLL de la DDR3: sus 200 MHz los da el testbench
    reg clk_200 = 0;
    always #2.5 clk_200 = ~clk_200;
    initial begin
        force dut.u_pll.RST = 1'b1;
        force dut.clk_200 = clk_200;
        force dut.pll_listo = 1'b1;
    end
    wire [15:0] ddr3_dq;
    wire [1:0]  ddr3_dqs_n, ddr3_dqs_p, ddr3_dm;
    wire [13:0] ddr3_addr;
    wire [2:0]  ddr3_ba;
    wire        ddr3_ras_n, ddr3_cas_n, ddr3_we_n, ddr3_reset_n, ddr3_ck_p, ddr3_ck_n, ddr3_cke, ddr3_cs_n, ddr3_odt;

    ax7035b_top #(.IMEM_FILE("../../sw/hex/placa.hex"), .SILENCIO(100 * BIT), .AVISO(AVISO)) dut (
        .clk_50m(clk), .rst_n(rst_n), .led_n(led_n), .seg_n(seg_n), .sel_n(sel_n),
        .uart_rx(uart_rx), .uart_tx(uart_tx), .usb_d(usb_d), .usb_rxf_n(usb_rxf_n), .usb_txe_n(usb_txe_n),
        .usb_rd_n(usb_rd_n), .usb_wr_n(usb_wr_n), .usb_siwu_n(usb_siwu_n), .usb_oe_n(usb_oe_n),
        .flash_cs_n(cs_n), .flash_sck(sck), .flash_mosi(mosi),
        .flash_miso(miso), .qspi_cs_n(qspi_cs_n), .tmds_clk_p(tmds_clk_p), .tmds_clk_n(tmds_clk_n),
        .tmds_p(tmds_p), .tmds_n(tmds_n), .hdmi_out_en(hdmi_out_en),
        .gpio(gpio), .i2c_scl(i2c_scl), .i2c_sda(i2c_sda),
        .red_rxc(red_rxc), .red_rxd(red_rxd), .red_rx_dv(red_rx_dv), .red_txc(red_txc), .red_txd(red_txd),
        .red_tx_en(red_tx_en), .red_mdc(red_mdc), .red_mdio(red_mdio), .red_rst_n(red_rst_n),
        .ddr3_dq(ddr3_dq), .ddr3_dqs_n(ddr3_dqs_n), .ddr3_dqs_p(ddr3_dqs_p), .ddr3_addr(ddr3_addr),
        .ddr3_ba(ddr3_ba), .ddr3_ras_n(ddr3_ras_n), .ddr3_cas_n(ddr3_cas_n), .ddr3_we_n(ddr3_we_n),
        .ddr3_reset_n(ddr3_reset_n), .ddr3_ck_p(ddr3_ck_p), .ddr3_ck_n(ddr3_ck_n), .ddr3_cke(ddr3_cke),
        .ddr3_cs_n(ddr3_cs_n), .ddr3_dm(ddr3_dm), .ddr3_odt(ddr3_odt)
    );
    pullup (miso);
    i2c_esclavo eeprom (.scl(i2c_scl[0]), .sda(i2c_sda[0]));
    w25q chip (.sck(sck), .cs_n(cs_n), .mosi(mosi), .miso(miso));
    ft232h ft (.d(usb_d), .rxf_n(usb_rxf_n), .txe_n(usb_txe_n), .rd_n(usb_rd_n), .wr_n(usb_wr_n), .siwu_n(usb_siwu_n));
    always @(posedge clk) if (usb_oe_n !== 1) revisar(0, "OE# del FT232H no está en 1");

    task automatic revisar(bit bien, string que);
        if (!bien) begin malos++; $display("FALLA: %s", que); end
    endtask

    always @(posedge clk) if (qspi_cs_n !== 1) revisar(0, "se seleccionó la flash de configuración");
    always @(posedge clk) if (hdmi_out_en !== 1) revisar(0, "HDMI1 no da los 5 V al monitor");

    task automatic esperar_leds(bit [3:0] leds, int ciclos, string que);
        int k = 0;
        while (led_n !== ~leds && k < ciclos) begin @(posedge clk); k++; end
        revisar(led_n === ~leds, $sformatf("%s: led_n = %b", que, led_n));
    endtask

    // Lo que sale por la UART, byte por byte, tomando cada bit a su mitad
    initial forever begin
        byte b;
        @(negedge uart_tx);
        repeat (BIT / 2) @(posedge clk);
        if (uart_tx !== 0) continue;
        for (int i = 0; i < 8; i++) begin repeat (BIT) @(posedge clk); b[i] = uart_tx; end
        repeat (BIT) @(posedge clk);
        revisar(uart_tx === 1, $sformatf("el byte %h salió sin bit de parada", b));
        texto = {texto, string'(b)};
    end

    task automatic mandar_uart(byte b);
        bit [9:0] bits = {1'b1, b, 1'b0};
        foreach (bits[i]) begin uart_rx = bits[9 - i]; repeat (BIT) @(negedge clk); end
    endtask

    // Una palabra por la UART, del byte menos significativo al más, como queda en la memoria
    task automatic mandar_palabra(bit [31:0] w);
        for (int i = 0; i < 4; i++) mandar_uart(w[8 * i +: 8]);
    endtask

    // Un programa para el cargador: escribe 0x123456 en el display y se queda en un bucle
    bit [31:0] nuevo[] = '{32'h200002B7,           // lui  t0, 0x20000
                          32'h00123337,           // lui  t1, 0x123
                          32'h45630313,           // addi t1, t1, 0x456
                          32'h0062AA23,           // sw   t1, 0x14(t0)
                          32'h0000006F};          // j    .
    // Otro: espera a que la DDR3 esté lista, pone escala 3 y la imagen 1, escribe 600 palabras en
    // ella, de 600 a 1, y pone en el display lo que lee de GRAFICO_ESCALA
    bit [31:0] dibuja[] = '{32'h200002B7,          // lui  t0, 0x20000
                           32'h0282A303,           // 1: lw t1, 0x28(t0)
                           32'h10037313,           // andi t1, t1, 0x100
                           32'hFE030CE3,           // beqz t1, 1b
                           32'h00300313,           // li   t1, 3
                           32'h0262A423,           // sw   t1, 0x28(t0)
                           32'h00100313,           // li   t1, 1
                           32'h0262A623,           // sw   t1, 0x2C(t0)
                           32'h284003B7,           // lui  t2, 0x28400
                           32'h25800E13,           // li   t3, 600
                           32'h01C3A023,           // 2: sw t3, 0(t2)
                           32'h00438393,           // addi t2, t2, 4
                           32'hFFFE0E13,           // addi t3, t3, -1
                           32'hFE0E1AE3,           // bnez t3, 2b
                           32'h0282A303,           // lw   t1, 0x28(t0)
                           32'h0062AA23,           // sw   t1, 0x14(t0)
                           32'h0000006F};          // j    .
    // Otro, que imprime una U sin tocar SALIDA: sale por donde se cargó. Con el primer byte que le
    // llega pone la consola en la UART (SALIDA = 1) e imprime una V
    bit [31:0] por_usb[] = '{32'h200002B7,         // lui  t0, 0x20000
                            32'h0182A303,         // 1: lw t1, 0x18(t0)    Como imprimir_car: espera
                            32'h00137313,         // andi t1, t1, 1         a que el canal termine el RDY
                            32'hFE031CE3,         // bnez t1, 1b
                            32'h05500313,         // li   t1, 'U'
                            32'h0062A023,         // sw   t1, 0(t0)
                            32'h0182A303,         // 2: lw t1, 0x18(t0)
                            32'h00237313,         // andi t1, t1, 2
                            32'hFE030CE3,         // beqz t1, 2b
                            32'h00100313,         // li   t1, 1
                            32'h0262AE23,         // sw   t1, 0x3C(t0)
                            32'h0182A303,         // 3: lw t1, 0x18(t0)
                            32'h00137313,         // andi t1, t1, 1
                            32'hFE031CE3,         // bnez t1, 3b
                            32'h05600313,         // li   t1, 'V'
                            32'h0062A023,         // sw   t1, 0(t0)
                            32'h0000006F};        // j    .
    // Otro, para gpu: llena 40 x 3 puntos con 5A desde el (5, 0) de la imagen 5 y pide el aviso; la
    // interrupción 1 pone mcause en el display
    bit [31:0] llena[] = '{32'h200012B7,           // lui  t0, 0x20001
                          32'h04000313,           // li   t1, 0x40
                          32'h30531073,           // csrw mtvec, t1
                          32'h00020337,           // lui  t1, 0x20
                          32'h30431073,           // csrw mie, t1          Solo la línea 1
                          32'h30046073,           // csrsi mstatus, 8
                          32'h01400337,           // lui  t1, 0x1400
                          32'h00530313,           // addi t1, t1, 5
                          32'h0062A223,           // sw   t1, 4(t0)        GPU_DESTINO: el (5, 0) de la imagen 5
                          32'h00030337,           // lui  t1, 0x30
                          32'h02830313,           // addi t1, t1, 40
                          32'h0062A623,           // sw   t1, 0xC(t0)      GPU_TAMANO: 40 x 3
                          32'h05A00313,           // li   t1, 0x5A
                          32'h0062A823,           // sw   t1, 0x10(t0)     GPU_LLENAR
                          32'h0002AC23,           // sw   x0, 0x18(t0)     GPU_AVISO
                          32'h0000006F,           // j    .
                          32'h34202373,           // csrr t1, mcause       La trampa, en 0x40
                          32'h200002B7,           // lui  t0, 0x20000
                          32'h0062AA23,           // sw   t1, 0x14(t0)
                          32'h0000006F};          // j    .
    // Otro: duerme, y la interrupción 5 pone en el display mcause y el byte que llegó
    bit [31:0] teclas[] = '{32'h200002B7,          // lui  t0, 0x20000
                           32'h02000313,          // li   t1, 0x20
                           32'h30531073,          // csrw mtvec, t1
                           32'h00200337,          // lui  t1, 0x200
                           32'h30431073,          // csrw mie, t1          Solo la línea 5
                           32'h30046073,          // csrsi mstatus, 8
                           32'h10500073,          // 1: wfi
                           32'hFFDFF06F,          // j    1b
                           32'h34202373,          // csrr t1, mcause       La trampa, en 0x20
                           32'h01031313,          // slli t1, t1, 16
                           32'h01C2A383,          // lw   t2, 0x1C(t0)     UART_DATO
                           32'h00736333,          // or   t1, t1, t2
                           32'h0062AA23,          // sw   t1, 0x14(t0)
                           32'h30200073};         // mret
    // Otro, para los pines, el PWM, el sonido y el I2C; la interrupción 2 pone mcause en el display
    bit [31:0] aparatos[] = '{32'h200002B7,           // lui   t0,0x20000
                             32'h06000313,           // li    t1,96
                             32'h30531073,           // csrw  mtvec,t1
                             32'h00040337,           // lui   t1,0x40
                             32'h30431073,           // csrw  mie,t1
                             32'h30046073,           // csrsi mstatus,8
                             32'h3A000313,           // li    t1,928
                             32'h0662AC23,           // sw    t1,120(t0)      I2C_ORDEN: ¿está la EEPROM?
                             32'h12C00313,           // li    t1,300
                             32'h0662A823,           // sw    t1,112(t0)      SONIDO: 300 muestras no caben, y el núcleo espera
                             32'hFFF30313,           // addi  t1,t1,-1
                             32'hFE031CE3,           // bnez  t1,24
                             32'h00100313,           // li    t1,1
                             32'h0462A623,           // sw    t1,76(t0)       GPIO_FUNCION: A0 saca el PWM 1
                             32'h00300313,           // li    t1,3
                             32'h0462AC23,           // sw    t1,88(t0)       T1_COMPARA
                             32'h00A00313,           // li    t1,10
                             32'h0462AA23,           // sw    t1,84(t0)       T1_PERIODO
                             32'h55A00313,           // li    t1,1370
                             32'h04629123,           // sh    t1,66(t0)       GPIO_B_SALIDA
                             32'hFFF00313,           // li    t1,-1
                             32'h04629323,           // sh    t1,70(t0)       GPIO_B_DIRECCION
                             32'h0000006F,           // j     58
                             32'h00000000,           // relleno
                             32'h34202373,           // csrr  t1,mcause       La trampa, en 0x60
                             32'h0062AA23,           // sw    t1,20(t0)
                             32'h00000313,           // li    t1,0
                             32'h30431073,           // csrw  mie,t1
                             32'h30200073};          // mret
    // Otro, para la red: manda 60, 56, ... 4 y pone en el display los bytes que regresan, la segunda palabra y lo que
    // lee en MDIO cuando pone un 0 y cuando lo suelta
    bit [31:0] lazo[] = '{32'h200002B7,            // lui   t0, 0x20000
                         32'h01C00313,            // li    t1, 0x1C
                         32'h0862A623,            // sw    t1, 0x8C(t0)    RED_CHIP: un 0 en MDIO
                         32'h08C2A503,            // lw    a0, 0x8C(t0)
                         32'h01800313,            // li    t1, 0x18
                         32'h0862A623,            // sw    t1, 0x8C(t0)    MDIO suelto, el chip prendido y activo
                         32'h08C2A583,            // lw    a1, 0x8C(t0)
                         32'h03C00393,            // li    t2, 60
                         32'h0872A223,            // 1: sw t2, 0x84(t0)    RED_DATO
                         32'hFFC38393,            // addi  t2, t2, -4
                         32'hFE039CE3,            // bnez  t2, 1b
                         32'h03C00313,            // li    t1, 60
                         32'h0862A423,            // sw    t1, 0x88(t0)    RED_ENVIA
                         32'h0802A303,            // 2: lw t1, 0x80(t0)    RED_ESTADO
                         32'hFE035EE3,            // bgez  t1, 2b
                         32'h0842A383,            // lw    t2, 0x84(t0)
                         32'h0842A383,            // lw    t2, 0x84(t0)
                         32'h00839393,            // slli  t2, t2, 8
                         32'h00730333,            // add   t1, t1, t2
                         32'h01051513,            // slli  a0, a0, 16
                         32'h00A30333,            // add   t1, t1, a0
                         32'h01459593,            // slli  a1, a1, 20
                         32'h00B30333,            // add   t1, t1, a1
                         32'h0062AA23,            // sw    t1, 0x14(t0)
                         32'h0000006F};           // j     .
    // Otro, que arma leer_registros: escribe cada registro, lo lee y deja lo que leyó en dmem. Dirección, lo que se
    // escribe y lo que se debe leer; con un 1 en el bit 0 de la dirección, solo se lee
    bit [31:0] registros[][3] = '{'{32'h20000010, 32'hFFFFFFFA, 32'h0000000A},     // LEDS
                                 '{32'h20000014, 32'hD2345678, 32'h12345678},     // DISPLAY: 30 bits
                                 '{32'h20000028, 32'h00000005, 32'h00000105},     // GRAFICO_ESCALA: la DDR3 está lista
                                 '{32'h2000002D, 32'h00000000, 32'h00000015},     // GRAFICO_PAGINA: la que se ve
                                 '{32'h20000030, 32'h00111E64, 32'h00111E64},     // PANTALLA_FORMATO: 30 renglones de 100
                                 '{32'h20000034, 32'h01230245, 32'h01230245},     // PANTALLA_LUGAR
                                 '{32'h20000024, 32'h00000507, 32'h00000507},     // PANTALLA_CURSOR
                                 '{32'h20000021, 32'h00000000, 32'h00000001},     // PANTALLA: borrando, por el formato
                                 '{32'h20000019, 32'h00000000, 32'h00000001},     // UART_ESTADO: espera a la pantalla
                                 '{32'h20000038, 32'h00000001, 32'h00000002},     // VIDEO_MODO: el que se ve
                                 '{32'h2000003C, 32'h00000003, 32'h00000003},     // SALIDA
                                 '{32'h20000040, 32'h89ABCDEF, 32'h89ABCDEF},     // GPIO_SALIDA
                                 '{32'h20000071, 32'h00000000, 32'h00000100},     // SONIDO: caben 256
                                 '{32'h2000007C, 32'h00000005, 32'h00000005},     // I2C_MODO
                                 '{32'h2000009C, 32'h00000001, 32'h00000000},     // PRODUCTO_LARGO: 16 valores
                                 '{32'h20000090, 32'h01010101, 32'h00000000},     // PRODUCTO_VECTOR: cuatro 1, cuatro veces
                                 '{32'h20000090, 32'h01010101, 32'h00000000},
                                 '{32'h20000090, 32'h01010101, 32'h00000000},
                                 '{32'h20000090, 32'h01010101, 32'h00000000},
                                 '{32'h20000094, 32'hFFFFFFFE, 32'h00000000},     // PRODUCTO_PESOS: un 1 y quince 3
                                 '{32'h20000099, 32'h00000000, 32'h0000002E},     // PRODUCTO_SUMA
                                 '{32'h20000201, 32'h00000000, 32'h00000000},     // Aquí no hay nada
                                 '{32'h20001001, 32'h00000000, 32'h00004000}};    // GPU_ESTADO: caben 64 y está libre
    bit [31:0] programa[];

    // Al final lee la imagen, que solo se escribe: es una trampa, y deja su causa
    function automatic void leer_registros();
        int n = 0;
        bit [31:0] imagen [0:6] = '{32'h00000297,  // auipc t0, 0
                                    32'h01428293,  // addi t0, t0, 20
                                    32'h30529073,  // csrw mtvec, t0: el csrr de abajo
                                    32'h28000337,  // lui  t1, 0x28000
                                    32'h00032383,  // lw   t2, 0(t1)
                                    32'h342023F3,  // csrr t2, mcause
                                    32'h00752023}; // sw   t2, 0(a0)
        programa = new[9 + 6 * registros.size()];
        programa[n++] = 32'h10000537;              // lui  a0, 0x10000
        foreach (registros[k]) begin
            bit [31:0] d = registros[k][0] & ~32'd1, v = registros[k][1], arriba = v + 32'h800;
            bit [11:0] a = 4 * (k + 1);
            programa[n++] = {d[31:12], 12'h2B7};                                     // lui  t0, registro
            if (!registros[k][0][0]) begin
                programa[n++] = {arriba[31:12], 12'h337};                            // lui  t1, valor
                programa[n++] = {v[11:0], 20'h30313};                                // addi t1, t1, valor
                programa[n++] = {d[11:5], 5'd6, 5'd5, 3'd2, d[4:0], 7'h23};          // sw   t1, registro(t0)
            end
            programa[n++] = {d[11:0], 20'h2A303};                                    // lw   t1, registro(t0)
            programa[n++] = {a[11:5], 5'd6, 5'd10, 3'd2, a[4:0], 7'h23};             // sw   t1, 4(k+1)(a0)
        end
        foreach (imagen[i]) programa[n++] = imagen[i];
        while (n < programa.size()) programa[n++] = 32'h0000006F;                    // j    .
    endfunction

    task automatic mandar_usb(bit [31:0] w);      // Una palabra por el USB, como mandar_palabra
        for (int i = 0; i < 4; i++) ft.de_pc.push_back(w[8 * i +: 8]);
    endtask

    // Lo que la PC ya recibió por el USB termina con `que`
    task automatic esperar_usb(string que, int ciclos);
        string hay;
        for (int k = 0; k < ciclos; k++) begin
            hay = ft.recibido();
            if (hay.len() >= que.len() && hay.substr(hay.len() - que.len(), hay.len() - 1) == que) break;
            @(posedge clk);
        end
        revisar(hay.len() >= que.len() && hay.substr(hay.len() - que.len(), hay.len() - 1) == que,
                $sformatf("por el USB salió \"%s\", que no termina en \"%s\"", hay, que));
    endtask

    task automatic cargar_usb();                  // `programa`, por el USB
        bit [31:0] suma = 0;
        ft.a_pc.delete();
        mandar_usb(32'h3CC35AA5);
        esperar_usb("STRT\015\n", 2000);
        mandar_usb(programa.size());
        foreach (programa[i]) begin mandar_usb(programa[i]); suma += programa[i]; end
        mandar_usb(suma);
    endtask

    task automatic cargar(bit [31:0] suma);
        foreach (programa[i]) suma += programa[i];
        mandar_palabra(32'h3CC35AA5);             // La marca: A5 5A C3 3C
        esperar_final("STRT\015\n", 80 * BIT);   // La PC espera la respuesta antes de seguir
        mandar_palabra(programa.size());
        foreach (programa[i]) mandar_palabra(programa[i]);
        mandar_palabra(suma);
    endtask

    int esperas = 0;                              // Ciclos que el núcleo esperó a la cola de la imagen
    always @(posedge clk) if (dut.u_completo.a_imagen && dut.u_completo.g_lleno) esperas++;

    // Para el cargador: lo que sale termina con `que` (antes pueden venir los ecos del programa)
    task automatic esperar_final(string que, int ciclos);
        int k = 0;
        while (!(texto.len() >= que.len() && texto.substr(texto.len() - que.len(), texto.len() - 1) == que)
               && k < ciclos) begin @(posedge clk); k++; end
        revisar(texto.len() >= que.len() && texto.substr(texto.len() - que.len(), texto.len() - 1) == que,
                $sformatf("por la UART salió \"%s\", que no termina en \"%s\"", texto, que));
    endtask

    task automatic esperar_texto(string que, int ciclos);
        int k = 0;
        while (texto != que && k < ciclos) begin @(posedge clk); k++; end
        revisar(texto == que, $sformatf("por la UART salió \"%s\", no \"%s\"", texto, que));
    endtask

    // La terminal de HDMI1: aquí el MMCM no corre, así que se lee su memoria. Con la pantalla recién
    // borrada, el renglón 0 de la pantalla es el de la memoria
    task automatic revisar_pantalla(string que, bit [15:0] cursor, string falla);
        string hay = "";
        for (int k = 0; k < que.len(); k++) hay = {hay, string'(byte'(dut.u_completo.u_pantalla.u_letras.datos[k]))};
        revisar(hay == que && dut.u_completo.u_pantalla.cursor == cursor,
                $sformatf("%s: dice \"%s\" y el cursor está en %h", falla, hay, dut.u_completo.u_pantalla.cursor));
    endtask

    // Lo que debe prender cada carácter, según el manual de la placa: seg_n[0] es A ... seg_n[6] es G
    // y seg_n[7] el punto, todos con 0
    function automatic bit [7:0] segmentos(byte c);
        string prende;
        case (c)
            "0": prende = "abcdef";  "1": prende = "bc";    "4": prende = "bcfg";
            "2": prende = "abdeg";   "3": prende = "abcdg"; "5": prende = "acdfg"; "6": prende = "acdefg";
            "8": prende = "abcdefg"; "E": prende = "adefg"; "F": prende = "aefg";
            default: prende = "g";   // Guion
        endcase
        segmentos = 8'hFF;
        foreach (prende[i]) segmentos[prende[i] - "a"] = 0;
    endfunction

    // Recorre los seis dígitos y compara con el texto, que se lee de izquierda a derecha
    task automatic revisar_display(string texto, string que);
        for (int k = 0; k < 6; k++) begin
            int espera = 0;
            while (sel_n !== ~(6'd1 << k) && espera < 400000) begin @(posedge clk); espera++; end
            @(negedge clk);
            revisar(sel_n === ~(6'd1 << k) && seg_n === segmentos(texto[5 - k]),
                    $sformatf("%s: dígito %0d desde la derecha: sel_n = %b, seg_n = %b", que, k, sel_n, seg_n));
        end
    endtask

    initial begin
        automatic string hola = "Hola, MISIRI\n", codigo = "int x = 40; while (x % 7) x++; printf(\"%d\", x);\nlw a0, 1(zero)\n2.5 * 2\n";
        wait (dut.u_completo.listo);
        repeat (3) @(negedge clk);
        revisar(seg_n === segmentos("-") && $countones(~sel_n) == 1,
                $sformatf("antes de que escriba el programa no hay guiones: seg_n = %b, sel_n = %b", seg_n, sel_n));
        esperar_leds(4'b0001, 200000, "al arrancar no se prendió el primer LED");   // Antes borra su memoria
        revisar_display("EF4018", "el display no muestra la identificación de la flash");
        esperar_final("\n> ", 1000000);           // El saludo y el lugar donde se escribe
        revisar(texto.substr(0, 5) == "MISIRI", $sformatf("el saludo es \"%s\"", texto));
        esperar_usb(texto, 2000);                 // Antes de que el programa escoja, el USB alcanza a repetir el aviso
        revisar_pantalla("MISIRI", 16'h0602, "el saludo no quedó en la pantalla");
        texto = "";
        foreach (hola[i]) mandar_uart(hola[i]);   // Un texto se queda en texto
        esperar_texto("Hola, MISIRI\015\n> ", 100000);
        texto = "";
        foreach (codigo[i]) ft.de_pc.push_back(codigo[i]);
        esperar_texto({"int x = 40; while (x % 7) x++; printf(\"%d\", x);\015\n42\015\n",
                       "> lw a0, 1(zero)\015\n  ! lectura desalineada: 0x1\015\n> 2.5 * 2\015\n  = 5.0\015\n> "}, 1000000);
        revisar(led_n === 4'b1110, "escribir un texto o un programa movió los LEDs");
        rst_n = 0;
        repeat (5) @(negedge clk);
        revisar(led_n === 4'b1111, "el botón de reset no apagó los LEDs");
        revisar(seg_n === segmentos("-"), "el botón de reset no regresó los guiones");
        rst_n = 1;
        esperar_leds(4'b0001, 200000, "después del reset no se prendió el primer LED");
        revisar(chip.faltas == 0, $sformatf("la flash vio %0d faltas; la primera: %s", chip.faltas, chip.falta));

        // Cargador: un programa nuevo por la UART
        texto = "";
        programa = nuevo;
        cargar(0);
        esperar_final("STRT\015\nRDY\015\n", 80 * BIT);
        revisar_display("123456", "el programa cargado no escribió en el display");
        revisar(!dut.u_completo.recibido, "el último byte de la trama quedó como recibido: el programa cargado lo leería");
        ft.a_pc.delete();                         // No escoge salida: su consola va por la UART, y el USB solo repite el aviso
        repeat (2 * AVISO) @(negedge clk);
        begin
            automatic string h = ft.recibido(), aviso = "MISIRI: consola por UART\015\n";
            automatic bit bien = h.len() > 0 && h.len() % aviso.len() == 0;
            for (int i = 0; i < h.len(); i += aviso.len()) bien &= h.substr(i, i + aviso.len() - 1) == aviso;
            revisar(bien, $sformatf("por el USB salió \"%s\", no solo avisos", h));
        end
        // El aviso de que llegó un byte, por la UART y por el USB. Los de la carga no cuentan
        texto = "";
        programa = teclas;
        cargar(0);
        esperar_final("STRT\015\nRDY\015\n", 80 * BIT);
        repeat (100) @(negedge clk);
        revisar(dut.display == 0, $sformatf("los bytes de la carga avisaron al programa: %h", dut.display));
        mandar_uart("m");
        repeat (100) @(negedge clk);
        revisar(dut.display == 30'h15006D, $sformatf("con un byte por la UART, mcause y el byte fueron %h", dut.display));
        ft.de_pc.push_back("x");
        repeat (200) @(negedge clk);
        revisar(dut.display == 30'h150078, $sformatf("con un byte por el USB, mcause y el byte fueron %h", dut.display));
        programa = nuevo;

        // Una carga que se corta a la mitad (se desconectó el cable): el cargador no se queda esperando
        texto = "";
        mandar_palabra(32'h3CC35AA5);
        esperar_final("STRT\015\n", 80 * BIT);
        mandar_palabra(nuevo.size());
        mandar_palabra(nuevo[0]);
        esperar_final("STRT\015\nERR\015\n", 200 * BIT);
        texto = "";
        cargar(0);
        esperar_final("STRT\015\nRDY\015\n", 80 * BIT);
        texto = "";
        cargar(1);                                // La suma no cuadra
        esperar_final("STRT\015\nERR\015\n", 80 * BIT);
        repeat (10) @(negedge clk);
        revisar(seg_n === segmentos("-") && led_n === 4'b1111, "con ERR el núcleo no quedó detenido");
        rst_n = 0;
        repeat (5) @(negedge clk);
        rst_n = 1;
        repeat (100) @(negedge clk);              // Lo que tarda en escribir el display
        revisar_display("123456", "después de ERR y del botón de reset no corrió lo que quedó en imem");

        // La imagen de la DDR3, con la MIG detenida mientras el programa escribe
        force dut.u_ddr3.app_rdy = 1'b0;
        texto = "";
        programa = dibuja;
        cargar(0);
        esperar_final("STRT\015\nRDY\015\n", 80 * BIT);
        repeat (20000) @(negedge clk);
        revisar(esperas > 10000 && dut.display != 30'h103, $sformatf("con la cola llena el núcleo no esperó: %0d ciclos", esperas));
        release dut.u_ddr3.app_rdy;
        for (int k = 0; k < 2000 && dut.display != 30'h103; k++) @(negedge clk);
        revisar(dut.display == 30'h103, $sformatf("GRAFICO_ESCALA se leyó %h y no 103", dut.display));
        repeat (2000) @(negedge clk);
        for (int k = 0; k < 600; k++) begin
            automatic int b = 4194304 + 4 * k;
            automatic logic [127:0] w = dut.u_ddr3.mem.exists(b >> 4) ? dut.u_ddr3.mem[b >> 4] : 'x;
            revisar(w[32 * ((b >> 2) % 4) +: 32] === 600 - k, $sformatf("la palabra %0d de la imagen 1 es %h", k, w[32 * ((b >> 2) % 4) +: 32]));
        end
        if (dut.CON_GPU != 0) begin                // gpu, desde el núcleo y hasta la DDR3
            texto = "";
            programa = llena;
            cargar(0);
            esperar_final("STRT\015\nRDY\015\n", 80 * BIT);
            for (int k = 0; k < 2000 && dut.display != 30'h11; k++) @(negedge clk);
            revisar(dut.display == 30'h11 && !dut.u_completo.gpu_irq, $sformatf("gpu: mcause es %h y su línea %b", dut.display, dut.u_completo.gpu_irq));
            for (int k = 0; k < 48 * 3; k++) begin
                automatic int x = k % 48, b = 5 * 4194304 + 2048 * (k / 48) + x;
                automatic logic [127:0] w = dut.u_ddr3.mem.exists(b >> 4) ? dut.u_ddr3.mem[b >> 4] : '0;
                revisar(w[8 * (b % 16) +: 8] === (x >= 5 && x < 45 ? 8'h5A : 8'h00), $sformatf("gpu: el punto (%0d, %0d) es %h", x, k / 48, w[8 * (b % 16) +: 8]));
            end
        end
        begin                                     // Los pines, el PWM, el sonido y el I2C, desde el núcleo
            automatic int arriba = 0, espero = 0;
            revisar(gpio === '1, "los pines no empezaron sueltos");
            texto = "";
            programa = aparatos;
            cargar(0);
            for (int k = 0; k < 80000 && dut.display != 30'h12; k++) begin @(negedge clk); espero += dut.u_completo.p_espera; end
            revisar(dut.display == 30'h12, $sformatf("la interrupción del temporizador 1: mcause es %h", dut.display));
            revisar(espero > 42 * 1250 && espero < 44 * 1250, $sformatf("con la cola de sonido llena el núcleo esperó %0d ciclos", espero));
            repeat (40) @(negedge clk);
            repeat (100) begin @(negedge clk); arriba += gpio[0]; end
            revisar(arriba == 30, $sformatf("el PWM estuvo arriba %0d ciclos de 100", arriba));
            revisar(gpio[31:1] === {16'h055A, 15'h7FFF}, $sformatf("los pines tienen %h", gpio));
            revisar(eeprom.inicios == 1 && eeprom.finales == 1 && eeprom.faltas == 0 && dut.u_completo.p_irq[2] === 0, $sformatf("la EEPROM vio %0d inicios y %0d finales; %s", eeprom.inicios, eeprom.finales, eeprom.falta));
        end
        revisar(red_rst_n === 0, "el chip de la red no empezó apagado");
        texto = "";
        programa = lazo;
        cargar(0);
        esperar_final("STRT\015\nRDY\015\n", 80 * BIT);
        for (int k = 0; k < 20000 && dut.display != 30'h20383C; k++) @(negedge clk);
        revisar(dut.display == 30'h20383C && red_rst_n === 1, $sformatf("la red: el display dice %h", dut.display));
        revisar(dut.u_ddr3.faltas == 0, $sformatf("la MIG vio: %s", dut.u_ddr3.falta));

        // Los registros de la placa, leídos por el núcleo. El video está detenido: aquí se dice qué modo y qué imagen se ven
        force dut.u_ddr3.app_rdy = 1'b0;
        force dut.u_completo.modo = 2'd2;
        force dut.u_completo.g_mostrada = 5'h15;
        leer_registros();
        cargar_usb();
        esperar_usb("STRT\015\nRDY\015\n", 20000);
        repeat (4000) @(negedge clk);
        revisar(dut.u_completo.u_soc.u_memory_controller.u_dmem.mem[0] === 5, "leer la imagen no fue una trampa");
        foreach (registros[k])
            if (registros[k][0] != 32'h20001001 || dut.CON_GPU != 0)
                revisar(dut.u_completo.u_soc.u_memory_controller.u_dmem.mem[k + 1] === registros[k][2],
                        $sformatf("en %h se leyó %h y no %h", registros[k][0] & ~32'd1, dut.u_completo.u_soc.u_memory_controller.u_dmem.mem[k + 1], registros[k][2]));
        release dut.u_ddr3.app_rdy;
        release dut.u_completo.modo;
        release dut.u_completo.g_mostrada;

        // Un programa por el USB: su consola sale por el USB sin que lo pida
        texto = "";
        programa = por_usb;
        cargar_usb();
        esperar_usb("STRT\015\nRDY\015\nU", 20000);   // Antes la pantalla se borra: 3,960 ciclos
        revisar(texto == "", $sformatf("la carga por el USB contestó por la UART: \"%s\"", texto));
        esperar_texto("MISIRI: consola por USB\015\n", AVISO + 30 * 10 * BIT);
        // El botón de reset lo vuelve a empezar, y su consola sigue en el USB
        ft.a_pc.delete();
        rst_n = 0;
        repeat (5) @(negedge clk);
        rst_n = 1;
        esperar_usb("U", 20000);
        repeat (12 * BIT) @(negedge clk);         // Lo que quede de un aviso cortado por el reset
        texto = "";
        ft.de_pc.push_back("x");                  // El programa la pasa a la UART
        esperar_final("V", 40 * BIT);
        // El mismo por la UART: la consola vuelve a la UART
        texto = "";
        ft.a_pc.delete();
        programa = por_usb;
        cargar(0);
        esperar_final("STRT\015\nRDY\015\nU", 20000);
        revisar(ft.recibido() == "", $sformatf("la carga por la UART contestó por el USB: \"%s\"", ft.recibido()));
        revisar(ft.saltos == ft.nuevas, $sformatf("%0d \\n y %0d pulsos de SIWU#", ft.nuevas, ft.saltos));
        revisar(ft.faltas == 0, $sformatf("el FT232H vio %0d faltas; la primera: %s", ft.faltas, ft.falta));
        $display("Ordenes 9F a la flash: %0d", chip.ordenes[8'h9F]);
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
