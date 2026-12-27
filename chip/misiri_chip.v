`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// misiri_chip: MISIRI como un solo chip, en el proceso SG13G2 de IHP (130 nm). Es misiri_completo, igual que en la
// placa, con sus memorias, el controlador de la SDRAM y las patas.
//
// - Dos relojes de afuera: clk, a 55.296 MHz, y clk_video, a 74.25 MHz, para la imagen, la gpu y la SDRAM. El núcleo y lo
//   que habla con él van a la mitad de clk; solo la memoria del programa lo usa completo, porque se lee dos veces por
//   ciclo. rst_n vale 0 hasta que los dos son estables, y entra a cada lado con dos registros.
// - El programa llega de la flash (al encender), de la UART o del USB. Antes del primero, imem tiene basura.
// - La imagen sale en paralelo, de 24 bits, para un transmisor de DVI o un panel: todo cambia en la bajada de
//   clk_rgb. La SDRAM son dos de 64 MB, una en cada mitad de m_dq; su CKE va fijo a 3.3 V, y su CS#, a tierra.
// - gpio son los pines 0 a 15 de J9 en la placa, y scl y sda, las líneas 0 de su I2C.
// -----------------------------------------------------------------------------
`ifdef USE_POWER_PINS
`define ALIMENTA .vdd(VDD), .vss(VSS), .iovdd(IOVDD), .iovss(IOVSS)
`define Y_ALIMENTA , `ALIMENTA
`else
`define ALIMENTA
`define Y_ALIMENTA
`endif
`define ENTRA(nombre, pata, adentro) sg13g2_IOPadIn nombre (.pad(pata), .p2c(adentro) `Y_ALIMENTA);
`define SALE(nombre, pata, adentro) sg13g2_IOPadOut30mA nombre (.pad(pata), .c2p(adentro) `Y_ALIMENTA);
`define DOBLE(nombre, pata, sale, maneja, entra) sg13g2_IOPadInOut30mA nombre (.pad(pata), .c2p(sale), .c2p_en(maneja), .p2c(entra) `Y_ALIMENTA);
module misiri_chip (
`ifdef USE_POWER_PINS
    inout  wire        VDD, VSS,             // 1.2 V, de adentro
    inout  wire        IOVDD, IOVSS,         // 3.3 V, de las patas
`endif
    input  wire        clk,
    input  wire        clk_video,
    input  wire        rst_n,

    input  wire        uart_rx,
    output wire        uart_tx,
    inout  wire [7:0]  usb_d,                // Un FT232H, en FIFO 245 asíncrono
    input  wire        usb_rxf_n,
    input  wire        usb_txe_n,
    output wire        usb_rd_n,
    output wire        usb_wr_n,
    output wire        usb_siwu_n,
    output wire        flash_cs_n,
    output wire        flash_sck,
    output wire        flash_mosi,
    input  wire        flash_miso,

    output wire        clk_rgb,
    output wire [23:0] rgb,                  // 0xRRGGBB
    output wire        de,
    output wire        hsync,
    output wire        vsync,

    output wire        m_clk,                // La SDRAM
    output wire        m_ras_n,
    output wire        m_cas_n,
    output wire        m_we_n,
    output wire [1:0]  m_ba,
    output wire [12:0] m_a,
    output wire [3:0]  m_dqm,
    inout  wire [31:0] m_dq,

    inout  wire [15:0] gpio,
    inout  wire        scl,
    inout  wire        sda
);
    // ---- Relojes y reset
    wire c_2, v, r, rst_c, rst_v;
    `ENTRA(p_clk,       clk,       c_2)
    `ENTRA(p_clk_video, clk_video, v)
    `ENTRA(p_rst_n,     rst_n,     r)
    // El del núcleo: la mitad del otro y un poco después, 2 ns en el peor caso. La instrucción sale con el otro, así que
    // tiene ese tiempo de más para decidir, antes de la bajada de este, a qué memoria o aparato le habla
    reg  mitad;
    wire c;
    wire tarde_1, tarde_2;
    always @(posedge c_2) mitad <= ~mitad;
    sg13g2_dlygate4sd3_1 u_tarde_1 (.A(mitad),   .X(tarde_1));
    sg13g2_dlygate4sd3_1 u_tarde_2 (.A(tarde_1), .X(tarde_2));
    sg13g2_dlygate4sd3_1 u_tarde_3 (.A(tarde_2), .X(c));
`ifndef __pnr__                              // LibreLane de aquí solo saca la alimentación, y no acepta este nombre
    assign u_completo.u_soc.u_memory_controller.u_imem.clk_2 = c_2;
`endif
    reg [1:0] rst_c_v, rst_v_v;
    always @(posedge c) rst_c_v <= {rst_c_v[0], r};
    always @(posedge v) rst_v_v <= {rst_v_v[0], r};
    assign rst_c = rst_c_v[1];
    assign rst_v = rst_v_v[1];

    // ---- La consola y la flash
    wire       rx, tx, rxf_n, txe_n, rd_n, wr_n, siwu_n, u_maneja, cs_n, sck, mosi, miso;
    wire [7:0] u_entra, u_sale;
    `ENTRA(p_uart_rx,    uart_rx,    rx)
    `SALE (p_uart_tx,    uart_tx,    tx)
    `DOBLE(p_usb_d [7:0], usb_d,     u_sale, u_maneja, u_entra)
    `ENTRA(p_usb_rxf_n,  usb_rxf_n,  rxf_n)
    `ENTRA(p_usb_txe_n,  usb_txe_n,  txe_n)
    `SALE (p_usb_rd_n,   usb_rd_n,   rd_n)
    `SALE (p_usb_wr_n,   usb_wr_n,   wr_n)
    `SALE (p_usb_siwu_n, usb_siwu_n, siwu_n)
    `SALE (p_flash_cs_n, flash_cs_n, cs_n)
    `SALE (p_flash_sck,  flash_sck,  sck)
    `SALE (p_flash_mosi, flash_mosi, mosi)
    `ENTRA(p_flash_miso, flash_miso, miso)

    // ---- Los pines y el I2C, que solo baja sus líneas
    wire [15:0] g_entra;
    wire [31:0] g_sale, g_maneja;
    wire [2:0]  baja_scl, baja_sda;
    wire        scl_v, sda_v;
    `DOBLE(p_gpio [15:0], gpio, g_sale[15:0], g_maneja[15:0], g_entra)
    `DOBLE(p_scl, scl, 1'b0, baja_scl[0], scl_v)
    `DOBLE(p_sda, sda, 1'b0, baja_sda[0], sda_v)

    // ---- La imagen, con un registro antes de las patas
    wire [23:0] tono;
    wire        de_v, h_v, v_v;
    reg  [26:0] imagen;
    always @(posedge v) imagen <= {tono, de_v, h_v, v_v};
    `SALE(p_clk_rgb,    clk_rgb, ~v)
    `SALE(p_rgb [23:0], rgb,     imagen[26:3])
    `SALE(p_de,         de,      imagen[2])
    `SALE(p_hsync,      hsync,   imagen[1])
    `SALE(p_vsync,      vsync,   imagen[0])

    // ---- La SDRAM
    wire [27:0]  dir;
    wire [2:0]   orden;
    wire         pide, puede, lista, llego, ras_n, cas_n, we_n, dq_maneja;
    wire [127:0] escrito, leido;
    wire [15:0]  tapa;
    wire [31:0]  dq_sale, dq_entra;
    wire [12:0]  a;
    wire [3:0]   dqm;
    wire [1:0]   ba;
    // El reloj que va a la SDRAM y el que toma lo que ella contesta salen de la misma celda: así, por más que se acomoden
    // los relojes, entre uno y otro queda lo mismo. Es una NAND porque a un inversor OpenROAD le hace una copia por salida
    wire         m_v, v_lee;
    sg13g2_nand2_2       u_tarde_4 (.A(v), .B(1'b1), .Y(m_v));
    sg13g2_dlygate4sd3_1 u_tarde_5 (.A(m_v), .X(v_lee));
    sdram u_sdram (
        .clk(v), .clk_lee(v_lee), .rst_n(rst_v), .lista(lista),
        .pide(pide), .pide_leer(orden[0]), .pide_dir(dir[25:3]), .pide_dato(escrito), .pide_tapa(tapa), .puede(puede), .leido(leido), .llego(llego),
        .a(a), .ba(ba), .ras_n(ras_n), .cas_n(cas_n), .we_n(we_n), .dqm(dqm), .dq_sale(dq_sale), .dq_maneja(dq_maneja), .dq_entra(dq_entra)
    );
    `SALE (p_m_clk,         m_clk,   m_v)
    `SALE (p_m_ras_n,       m_ras_n, ras_n)
    `SALE (p_m_cas_n,       m_cas_n, cas_n)
    `SALE (p_m_we_n,        m_we_n,  we_n)
    `SALE (p_m_ba [1:0],    m_ba,    ba)
    `SALE (p_m_a [12:0],    m_a,     a)
    `SALE (p_m_dqm [3:0],   m_dqm,   dqm)
    `DOBLE(p_m_dq [31:0],   m_dq,    dq_sale, dq_maneja, dq_entra)

    // ---- La alimentación: una pata por cada cuatro o cinco señales que salen, por los 32 datos que cambian a la vez
    (* keep *) sg13g2_IOPadVdd   p_vdd   [3:0] (`ALIMENTA);
    (* keep *) sg13g2_IOPadVss   p_vss   [3:0] (`ALIMENTA);
    (* keep *) sg13g2_IOPadIOVdd p_iovdd [9:0] (`ALIMENTA);
    (* keep *) sg13g2_IOPadIOVss p_iovss [10:0] (`ALIMENTA);

    // El dato de una escritura llega siempre junto con su orden: los dos se aceptan a la vez
    misiri_completo #(.FRECUENCIA(27648000), .AVISO(67108864), .LETRAS(11), .COLA(6)) u_completo (
        .clk(c), .encendido(rst_c), .rst_n(1'b1), .rst_programa_n(),
        .uart_rx(rx), .uart_tx(tx),
        .usb_entra(u_entra), .usb_sale(u_sale), .usb_maneja(u_maneja), .usb_rxf_n(rxf_n), .usb_txe_n(txe_n), .usb_rd_n(rd_n), .usb_wr_n(wr_n), .usb_siwu_n(siwu_n),
        .flash_cs_n(cs_n), .flash_sck(sck), .flash_mosi(mosi), .flash_miso(miso),
        .pines({16'd0, g_entra}), .salen(g_sale), .son_salida(g_maneja),
        .scl({2'b11, scl_v}), .sda({2'b11, sda_v}), .baja_scl(baja_scl), .baja_sda(baja_sda),
        .x_addr(), .x_wdata(), .x_we(), .x_req(), .x_otros(32'd0),
        .ui_clk(v), .ui_rst_n(rst_v), .calibrada(lista),
        .app_addr(dir), .app_cmd(orden), .app_en(pide), .app_rdy(puede), .app_wdf_data(escrito), .app_wdf_mask(tapa), .app_wdf_wren(), .app_wdf_rdy(puede),
        .app_rd_data(leido), .app_rd_data_valid(llego),
        .clk_pixel(v), .rst_pixel_n(rst_v), .modo(), .x(), .y(), .tono(tono), .de(de_v), .vsync(v_v), .hsync(h_v),
        .muestra(), .cambia()
    );
endmodule
