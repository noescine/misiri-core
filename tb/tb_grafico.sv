`timescale 1ns / 1ps
`include "ddr3.svh"

// -----------------------------------------------------------------------------
// tb_grafico: la imagen de la DDR3, con grafico y el modelo de la MIG (ddr3.svh). Mientras se
// escribe la primera imagen, la MIG a veces se detiene miles de ciclos: la cola se llena y el
// núcleo espera.
// - Se escriben palabras con bytes al azar en dos imágenes, se cambia media paleta y, con cada escala,
//   se revisa un cuadro completo, punto por punto: el color de la paleta del byte que le toca.
// - Escala 7 (no divide a 1920 ni a 1080: el último punto se ve cortado), escala 1 con escrituras
//   regadas por toda la imagen, escala 3 y escala 0, sin imagen. Un reset no
//   borra la paleta; escala y página cambian solo entre cuadros, y mostrada lo dice.
// - En el modo 1 (1280×720 en cuadros de 1650×750), escalas 1 y 3. En cada cuadro revisado, cada
//   renglón lee de la DDR3 solo las palabras de 16 bytes que se ven: 80 con escala 1 en el modo 1, y
//   120 en el modo 0.
// -----------------------------------------------------------------------------
module tb_grafico;
    int malos = 0;
    task automatic revisar(bit bien, string que);
        if (!bien) begin
            malos++;
            if (malos <= 10) $display("FALLA: %s", que);
        end
    endtask

    reg clk = 0, sys_clk = 0, clk_pixel = 0, encendido = 0, rst_n = 0, rst_pixel_n = 0, sys_rst = 0;
    always #10    clk = ~clk;
    always #2.5   sys_clk = ~sys_clk;
    always #6.734 clk_pixel = ~clk_pixel;

    reg         escribir = 0, poner_escala = 0, poner_pagina = 0, poner_color = 0;
    reg  [24:0] palabra = 0;
    reg  [31:0] dato = 0;
    reg  [3:0]  bytes = 0;
    reg  [7:0]  indice = 0;
    wire        lleno, lista;
    wire [3:0]  escala;
    wire [4:0]  mostrada;

    wire         ui_clk, ui_clk_sync_rst, calibrada, app_en, app_rdy, app_wdf_wren, app_wdf_rdy;
    wire         app_rd_data_valid, app_rd_data_end, sr_activo, ref_ack, zq_ack;
    wire [27:0]  app_addr;
    wire [2:0]   app_cmd;
    wire [127:0] app_wdf_data, app_rd_data;
    wire [15:0]  app_wdf_mask;
    wire [11:0]  temperatura;
    wire [15:0]  dq;
    wire [1:0]   dqs_n, dqs_p, dm;
    wire [13:0]  a;
    wire [2:0]   ba;
    wire         ras_n, cas_n, we_n, reset_n, ck_p, ck_n, cke, cs_n, odt;
    ddr3 u_ddr3 (
        .ddr3_dq(dq), .ddr3_dqs_n(dqs_n), .ddr3_dqs_p(dqs_p), .ddr3_addr(a), .ddr3_ba(ba),
        .ddr3_ras_n(ras_n), .ddr3_cas_n(cas_n), .ddr3_we_n(we_n), .ddr3_reset_n(reset_n),
        .ddr3_ck_p(ck_p), .ddr3_ck_n(ck_n), .ddr3_cke(cke), .ddr3_cs_n(cs_n), .ddr3_dm(dm), .ddr3_odt(odt),
        .sys_clk_i(sys_clk), .app_addr(app_addr), .app_cmd(app_cmd), .app_en(app_en),
        .app_wdf_data(app_wdf_data), .app_wdf_end(app_wdf_wren), .app_wdf_mask(app_wdf_mask),
        .app_wdf_wren(app_wdf_wren), .app_rd_data(app_rd_data), .app_rd_data_end(app_rd_data_end),
        .app_rd_data_valid(app_rd_data_valid), .app_rdy(app_rdy), .app_wdf_rdy(app_wdf_rdy),
        .app_sr_req(1'b0), .app_ref_req(1'b0), .app_zq_req(1'b0), .app_sr_active(sr_activo),
        .app_ref_ack(ref_ack), .app_zq_ack(zq_ack), .ui_clk(ui_clk), .ui_clk_sync_rst(ui_clk_sync_rst),
        .init_calib_complete(calibrada), .device_temp(temperatura), .sys_rst(sys_rst)
    );

    // Las líneas y columnas que recorre hdmi; el modo cambia al empezar un cuadro
    reg [11:0] x = 0;
    reg [10:0] y = 0;
    reg        modo = 0, modo_pedido = 0;
    always @(posedge clk_pixel) begin
        if (x == (modo ? 1649 : 2199)) begin
            x <= 0;
            if (y == (modo ? 749 : 1124)) begin y <= 0; modo <= modo_pedido; end
            else y <= y + 11'd1;
        end else x <= x + 1;
    end
    int lecturas = 0;                       // Las más que pidió un renglón
    always @(posedge ui_clk) if (u.k_pide > lecturas) lecturas = u.k_pide;
    wire [23:0] color;
    grafico u (
        .clk(clk), .encendido(encendido), .rst_n(rst_n), .escribir(escribir), .palabra(palabra), .dato(dato), .bytes(bytes),
        .lleno(lleno), .poner_escala(poner_escala), .poner_pagina(poner_pagina), .poner_color(poner_color),
        .indice(indice), .escala(escala), .mostrada(mostrada), .lista(lista),
        .ui_clk(ui_clk), .ui_rst_n(~ui_clk_sync_rst), .calibrada(calibrada), .app_addr(app_addr),
        .app_cmd(app_cmd), .app_en(app_en), .app_rdy(app_rdy), .app_wdf_data(app_wdf_data),
        .app_wdf_mask(app_wdf_mask), .app_wdf_wren(app_wdf_wren),
        .app_wdf_rdy(app_wdf_rdy), .app_rd_data(app_rd_data), .app_rd_data_valid(app_rd_data_valid),
        .clk_pixel(clk_pixel), .rst_pixel_n(rst_pixel_n), .modo(modo), .x(x), .y(y), .color(color)
    );

    // ---- Lo que debería haber
    byte unsigned imagen [int];             // Byte de la ventana
    bit [23:0]    paleta [256];
    int           esperas = 0;              // Ciclos que el núcleo esperó con la cola llena

    task automatic escribir_palabra(int p, bit [31:0] d, bit [3:0] b);
        @(negedge clk);
        escribir = 1; palabra = p; dato = d; bytes = b;
        while (lleno) begin esperas++; @(negedge clk); end
        @(posedge clk);
        #1 escribir = 0;
        for (int k = 0; k < 4; k++) if (b[k]) imagen[4 * p + k] = d[8 * k +: 8];
    endtask

    task automatic registro(int cual, bit [31:0] d, bit [7:0] i = 0);
        @(negedge clk);
        dato = d; indice = i;
        poner_escala = cual == 0; poner_pagina = cual == 1; poner_color = cual == 2;
        @(negedge clk);
        poner_escala = 0; poner_pagina = 0; poner_color = 0;
        if (cual == 2) paleta[i] = d[23:0];
    endtask

    function automatic bit [23:0] esperado(int px, int py, int e, int p);
        int k = p * 4194304 + (py / e) * 2048 + px / e;
        if (e == 0) return 0;
        return paleta[imagen.exists(k) ? imagen[k] : 0];
    endfunction

    // Revisa un cuadro completo con escala e y página p, en el modo m, desde que se ve
    task automatic revisar_cuadro(int e, int p, bit m = 0);
        int vistos = 0, ancho = m ? 1280 : 1920, alto = m ? 720 : 1080;
        int palabras = e == 0 ? 0 : ((ancho + e - 1) / e + 15) / 16;
        bit [11:0] x1, x2;
        bit [10:0] y1, y2;
        bit        valido1 = 0, valido2 = 0;
        modo_pedido = m;
        // Que ya esté tomada, y desde la línea 0
        while (!(u.e == e && u.ver == p && modo == m)) @(posedge clk_pixel);
        @(posedge clk_pixel iff (x == 0 && y == 0));
        lecturas = 0;
        forever begin
            @(posedge clk_pixel);
            // color ahora es el del punto de hace dos ciclos
            if (valido2 && x2 < ancho && y2 < alto) begin
                bit [23:0] c = esperado(x2, y2, e, p);
                revisar(color == c, $sformatf("escala %0d, (%0d, %0d): %h en vez de %h", e, x2, y2, color, c));
                vistos++;
            end
            x2 = x1; y2 = y1; valido2 = valido1;
            x1 = x;  y1 = y;  valido1 = 1;
            if (x2 == ancho - 1 && y2 == alto - 1) break;
        end
        revisar(lecturas == palabras, $sformatf("modo %0d, escala %0d: un renglón pidió %0d palabras, no %0d", m, e, lecturas, palabras));
        revisar(mostrada == p, $sformatf("mostrada es %0d y no %0d", mostrada, p));
        revisar(escala == e, $sformatf("escala se lee %0d y no %0d", escala, e));
        $display("modo %0d, escala %0d, imagen %0d: %0d puntos revisados, %0d palabras por renglón", m, e, p, vistos, lecturas);
    endtask

    initial begin
        repeat (4) @(negedge clk);
        encendido = 1; rst_n = 1; rst_pixel_n = 1; sys_rst = 1;
        for (int i = 0; i < 256; i++) registro(2, $urandom & 24'hFFFFFF, i);
        rst_n = 0; repeat (4) @(negedge clk); rst_n = 1;
        // Antes de calibrar, se puede escribir: espera en la cola
        escribir_palabra(0, 32'hA1B2C3D4, 4'b1111);
        wait (lista);

        // ---- Escala 7, imagen 1: 275×155 puntos al azar, con bytes sueltos. Mientras se escribe,
        // la MIG se detiene a veces miles de ciclos
        u_ddr3.largas = 1;
        for (int py = 0; py < 155; py++)
            for (int w = 0; w < 69; w++)
                escribir_palabra(1048576 + py * 512 + w, $urandom, ($urandom % 15) + 1);
        u_ddr3.largas = 0;
        for (int i = 0; i < 128; i++) registro(2, $urandom & 24'hFFFFFF, $urandom);
        registro(0, 7); registro(1, 1);
        revisar_cuadro(7, 1);

        // ---- Escala 1, imagen 2: escrituras regadas
        for (int i = 0; i < 3000; i++)
            escribir_palabra(2097152 + ($urandom % 1080) * 512 + $urandom % 480, $urandom, 4'b1111);
        registro(0, 1); registro(1, 2);
        revisar_cuadro(1, 2);

        // ---- Escala 3, otra vez la imagen 1; y sin imagen
        registro(0, 3); registro(1, 1);
        revisar_cuadro(3, 1);
        // ---- En 1280×720: escala 1 con la imagen 2 y escala 3 con la 1
        registro(0, 1); registro(1, 2);
        revisar_cuadro(1, 2, 1);
        registro(0, 3); registro(1, 1);
        revisar_cuadro(3, 1, 1);
        registro(0, 0);
        revisar_cuadro(0, 1);

        revisar(u_ddr3.faltas == 0, $sformatf("la MIG vio: %s", u_ddr3.falta));
        revisar(esperas > 0, "la cola nunca se llenó");
        $display("%0d escrituras en la DDR3, %0d lecturas; el núcleo esperó %0d ciclos", u_ddr3.escrituras, u_ddr3.lecturas, esperas);
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
