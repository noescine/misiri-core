`timescale 1ns / 1ps
`include "ddr3.svh"

// -----------------------------------------------------------------------------
// tb_gpu: gpu entre grafico y el modelo de la MIG (ddr3.svh), que a ratos no acepta órdenes ni datos.
// - Rectángulos llenos y copias con tamaños, lugares, escalas, espejos y transparencia al azar, y
//   escrituras del núcleo entre ellos. Un modelo hace lo mismo byte por byte, y al final la DDR3
//   tiene que ser igual, también alrededor de lo dibujado.
// - Lo que el núcleo escribe en la imagen justo antes de una orden ya está cuando empieza: se
//   sube un dibujo y se copia sin esperar.
// - Todo el tiempo HDMI1 lee otra imagen con escala 1 en 1920×1080, la que más pide, y cada punto
//   que da tiene que ser el suyo: lo que dibuja la gpu nunca le quita el paso.
// - El estado: ocupada sube con la orden, los lugares libres cuadran, la cola se llena y hace
//   esperar; y cada aviso sube la interrupción cuando ya está escrito lo de antes, hasta ack.
// -----------------------------------------------------------------------------
module tb_gpu;
    int malos = 0;
    task automatic revisar(bit bien, string que);
        if (!bien) begin
            malos++;
            if (malos <= 10) $display("FALLA: %s", que);
        end
    endtask

    reg clk = 0, sys_clk = 0, clk_pixel = 0, rst_n = 0, rst_pixel_n = 0, sys_rst = 0;
    always #9.259 clk = ~clk;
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

    wire         ui_clk, ui_clk_sync_rst, calibrada, app_en, app_rdy, app_wdf_end, app_wdf_wren, app_wdf_rdy;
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
        .app_wdf_data(app_wdf_data), .app_wdf_end(app_wdf_end), .app_wdf_mask(app_wdf_mask),
        .app_wdf_wren(app_wdf_wren), .app_rd_data(app_rd_data), .app_rd_data_end(app_rd_data_end),
        .app_rd_data_valid(app_rd_data_valid), .app_rdy(app_rdy), .app_wdf_rdy(app_wdf_rdy),
        .app_sr_req(1'b0), .app_ref_req(1'b0), .app_zq_req(1'b0), .app_sr_active(sr_activo),
        .app_ref_ack(ref_ack), .app_zq_ack(zq_ack), .ui_clk(ui_clk), .ui_clk_sync_rst(ui_clk_sync_rst),
        .init_calib_complete(calibrada), .device_temp(temperatura), .sys_rst(sys_rst)
    );

    // hdmi: se queda en la última línea que se ve hasta que la imagen está lista, y ahí empieza
    bit        fondo = 0;
    reg [11:0] x = 0;
    reg [10:0] y = 1078;
    always @(posedge clk_pixel) begin
        if (x == 2199) begin
            x <= 0;
            if (fondo) y <= (y == 1124) ? 11'd0 : y + 11'd1;
        end else x <= x + 12'd1;
    end

    wire [27:0]  g_addr;
    wire [2:0]   g_cmd;
    wire         g_en, g_rdy, g_wdf_end, g_wdf_wren, g_wdf_rdy, g_rd_valid;
    wire [127:0] g_wdf_data;
    wire [15:0]  g_wdf_mask;
    wire [23:0]  color;
    grafico u_grafico (
        .clk(clk), .rst_n(rst_n), .escribir(escribir), .palabra(palabra), .dato(dato), .bytes(bytes),
        .lleno(lleno), .poner_escala(poner_escala), .poner_pagina(poner_pagina), .poner_color(poner_color),
        .indice(indice), .escala(escala), .mostrada(mostrada), .lista(lista),
        .ui_clk(ui_clk), .ui_rst_n(~ui_clk_sync_rst), .calibrada(calibrada), .app_addr(g_addr),
        .app_cmd(g_cmd), .app_en(g_en), .app_rdy(g_rdy), .app_wdf_data(g_wdf_data),
        .app_wdf_end(g_wdf_end), .app_wdf_mask(g_wdf_mask), .app_wdf_wren(g_wdf_wren),
        .app_wdf_rdy(g_wdf_rdy), .app_rd_data(app_rd_data), .app_rd_data_valid(g_rd_valid),
        .clk_pixel(clk_pixel), .rst_pixel_n(rst_pixel_n), .modo(1'b0), .x(x), .y(y), .color(color)
    );

    reg         g_escribir = 0, ack = 0;
    reg  [3:0]  cual = 0;
    wire        llena, ocupada, irq;
    wire [6:0]  libres;
    gpu u (
        .clk(clk), .rst_n(rst_n), .escribir(g_escribir), .cual(cual), .dato(dato), .llena(llena),
        .ocupada(ocupada), .libres(libres), .irq(irq), .ack(ack),
        .ui_clk(ui_clk), .ui_rst_n(~ui_clk_sync_rst), .g_addr(g_addr), .g_cmd(g_cmd), .g_en(g_en),
        .g_rdy(g_rdy), .g_wdf_data(g_wdf_data), .g_wdf_mask(g_wdf_mask), .g_wdf_wren(g_wdf_wren),
        .g_wdf_rdy(g_wdf_rdy), .g_rd_data_valid(g_rd_valid),
        .app_addr(app_addr), .app_cmd(app_cmd), .app_en(app_en), .app_rdy(app_rdy),
        .app_wdf_data(app_wdf_data), .app_wdf_end(app_wdf_end), .app_wdf_mask(app_wdf_mask),
        .app_wdf_wren(app_wdf_wren), .app_wdf_rdy(app_wdf_rdy), .app_rd_data(app_rd_data),
        .app_rd_data_valid(app_rd_data_valid)
    );

    // ---- Lo que debería haber en la DDR3, byte por byte
    byte unsigned imagen [int];
    function automatic byte unsigned hay(int k); return imagen.exists(k) ? imagen[k] : 8'd0; endfunction

    task automatic escribir_palabra(int p, bit [31:0] d, bit [3:0] b);
        @(negedge clk);
        escribir = 1; palabra = p; dato = d; bytes = b;
        while (lleno) @(negedge clk);
        @(posedge clk);
        #1 escribir = 0;
        for (int k = 0; k < 4; k++) if (b[k]) imagen[4 * p + k] = d[8 * k +: 8];
    endtask

    int esperas = 0;                        // Ciclos con la cola de órdenes llena
    task automatic mandar(bit [3:0] c, bit [31:0] d);
        @(negedge clk);
        g_escribir = 1; cual = c; dato = d;
        while (llena) begin esperas++; @(negedge clk); end
        @(posedge clk);
        #1 g_escribir = 0;
    endtask
    task automatic terminar;
        @(negedge clk);
        for (int k = 0; ocupada && k < 300000; k++) @(negedge clk);
        revisar(!ocupada && libres == 64, $sformatf("no terminó: ocupada %b, libres %0d", ocupada, libres));
    endtask

    localparam int M = 4194304;             // Bytes entre imágenes
    task automatic llenar(int d, int an, int al, byte unsigned c);
        mandar(1, d); mandar(3, al << 16 | an); mandar(4, c);
        for (int j = 0; j < al; j++) for (int i = 0; i < an; i++) imagen[d + 2048 * j + i] = c;
    endtask
    task automatic copiar(int o, int d, int an, int al, bit [15:0] op);
        int e = op[15:12] == 0 ? 1 : op[15:12];
        mandar(2, o); mandar(1, d); mandar(3, al << 16 | an); mandar(5, op);
        for (int j = 0; j < al * e; j++) for (int i = 0; i < an * e; i++) begin
            int ox = op[9] ? an - 1 - i / e : i / e, oy = op[10] ? al - 1 - j / e : j / e;
            byte unsigned c = hay(o + 2048 * oy + ox);
            if (!(op[8] && c == op[7:0])) imagen[d + 2048 * j + i] = c;
        end
    endtask
    byte unsigned interna [16384];          // Las texturas y la tabla de luz
    task automatic meter(int o, int m, int an, int al);
        mandar(2, o); mandar(3, al << 16 | an); mandar(7, m);
        for (int j = 0; j < al; j++) for (int i = 0; i < an; i++) interna[m++] = hay(o + 2048 * j + i);
    endtask
    task automatic tramo(int d, int n, int u, int v, int du, int dv, int dl, bit [31:0] op);
        int lado = 16 << op[18:17], base = 256 * (op[16:12] & ~((1 << 2 * op[18:17]) - 1));
        mandar(1, d); mandar(3, n); mandar(8, u); mandar(9, v); mandar(10, du); mandar(11, dv); mandar(12, dl); mandar(13, op);
        for (int k = 0; k < n; k++) begin
            int e = op[11] ? op[31:23] - k : op[31:23] + k;
            longint f = !op[10] ? k : e < 2 ? 65535 : 65536 / e;
            int x = int'((longint'(u) + f * du) >>> 16) & (lado - 1), y = int'((longint'(v) + f * dv) >>> 16) & (lado - 1);
            longint l = longint'($signed(op[22:19])) + (f * dl >>> 16);
            byte unsigned c = interna[base + lado * y + x];
            if (l < 0) l = 0; else if (l > 7) l = 7;
            if (!(op[8] && c == op[7:0])) imagen[d + (op[9] ? 2048 : 1) * k] = interna[8192 + 256 * l + c];
        end
    endtask
    task automatic comparar(int d, int an, int al, string que);
        terminar();
        for (int j = 0; j < al; j++) for (int i = 0; i < an; i++) begin
            int k = d + 2048 * j + i;
            logic [127:0] w = u_ddr3.mem.exists(k >> 4) ? u_ddr3.mem[k >> 4] : '0;
            if (w[8 * (k % 16) +: 8] !== hay(k)) revisar(0, $sformatf("%s: byte %h: %h en vez de %h", que, k, w[8 * (k % 16) +: 8], hay(k)));
        end
    endtask

    // ---- HDMI1, siempre: color es el del punto de hace dos ciclos, de la imagen 2 con RGB 3-3-2
    int vistos = 0;
    bit [11:0] x1, x2;
    bit [10:0] y1, y2;
    bit        video = 0;
    always @(posedge clk_pixel) begin
        if (video && x2 < 1920 && y2 < 1080) begin
            automatic byte unsigned c = hay(2 * M + 2048 * y2 + x2);
            automatic bit [23:0] rgb = {8'((c >> 5) * 255 / 7), 8'(((c >> 2) & 7) * 255 / 7), 8'((c & 3) * 85)};
            if (color !== rgb) revisar(0, $sformatf("HDMI1 (%0d, %0d): %h en vez de %h", x2, y2, color, rgb));
            vistos++;
        end
        x2 = x1; y2 = y1; x1 = x; y1 = y;
        if (u_grafico.e == 1 && u_grafico.ver == 2 && y == 0) video = 1;
    end

    task automatic aviso(string que);       // Manda uno y espera su interrupción
        mandar(6, 0);
        for (int k = 0; !irq && k < 200000; k++) @(negedge clk);
        revisar(irq, {que, ": no llegó el aviso"});
        repeat (20) @(negedge clk);
        revisar(irq, {que, ": el aviso se bajó solo"});
        ack = 1; @(negedge clk); ack = 0; @(negedge clk);
        revisar(!irq, {que, ": el aviso no bajó con ack"});
    endtask

    initial begin #12ms; $display("RESULTADO: FALLA (no terminó)"); $finish; end
    initial begin
        automatic int copias = 0;
        repeat (4) @(negedge clk);
        rst_n = 1; rst_pixel_n = 1; sys_rst = 1;
        revisar(!ocupada && libres == 64 && !irq, "al empezar no está libre");
        // Antes de calibrar también se le puede mandar: espera
        llenar(3 * M + 5, 40, 3, 8'h77);
        @(negedge clk);
        revisar(ocupada && libres < 64, "no se ve ocupada después de una orden");
        wait (lista);
        // La imagen que se ve: 60 renglones con datos al azar, y la gpu llena los demás
        for (int j = 0; j < 60; j++) for (int w = 0; w < 480; w += 7) escribir_palabra((2 * M + 2048 * j) / 4 + w, $urandom, 4'hF);
        llenar(2 * M + 60 * 2048, 1920, 20, 8'hA5);
        @(negedge clk); dato = 1; poner_escala = 1; @(negedge clk); poner_escala = 0; dato = 2; poner_pagina = 1; @(negedge clk); poner_pagina = 0;
        comparar(3 * M, 64, 6, "llenar antes de calibrar");
        fondo = 1;

        // ---- Los bordes de llenar: cada principio y cada fin dentro de una palabra de 16 bytes
        for (int a = 0; a < 16; a++) llenar(3 * M + 2048 * (10 + 2 * a) + a, 1 + (a * 5) % 33, 1, 8'h10 + a);
        llenar(3 * M + 100, 0, 5, 8'hFF);  llenar(3 * M + 100, 5, 0, 8'hFF);     // Nada
        comparar(3 * M, 80, 44, "bordes");

        // ---- El dibujo del que se copia, y copiarlo sin esperar a que se escriba
        for (int j = 0; j < 32; j++) for (int w = 0; w < 16; w++) escribir_palabra((4 * M + 2048 * j) / 4 + w, $urandom & 32'h07070707, 4'hF);
        copiar(4 * M, 5 * M + 3, 64, 32, 16'h0000);
        comparar(5 * M, 80, 34, "copiar lo recién escrito");
        // Cambiado el dibujo, la segunda copia no lleva lo que quedó leído de la primera
        copiar(4 * M, 5 * M + 100, 8, 1, 0);
        terminar();
        escribir_palabra(M, 32'h01020304, 4'hF);
        copiar(4 * M, 5 * M + 120, 8, 1, 0);
        comparar(5 * M, 140, 34, "copiar lo que cambió");
        $display("%0t: bordes y copia bien", $time);

        // ---- Al azar, mientras HDMI1 lee y el núcleo escribe en otra imagen
        while (!video) @(negedge clk);
        for (int n = 0; n < 250; n++) begin
            automatic int d = 6 * M + 2048 * ($urandom % 40) + $urandom % 200;
            if ($urandom % 3 == 0) llenar(d, 1 + $urandom % 60, 1 + $urandom % 12, $urandom);
            else begin
                automatic int e = $urandom % 4, an = 1 + $urandom % (e > 1 ? 20 : 50), al = 1 + $urandom % 10;
                copiar(4 * M + 2048 * ($urandom % 20) + $urandom % 14, d, an, al, {4'(e), 1'b0, 3'($urandom), 8'($urandom % 8)});
                copias++;
            end
            if (n % 25 == 24) begin          // El núcleo escribe encima, ya que terminó
                terminar();
                for (int k = 0; k < 40; k++) escribir_palabra((6 * M + 2048 * ($urandom % 60)) / 4 + $urandom % 64, $urandom, 1 + $urandom % 15);
            end
            for (int k = 0; k < 6; k++) escribir_palabra((10 * M + 2048 * (n % 40)) / 4 + $urandom % 32, $urandom, 1 + $urandom % 15);
            if (n % 60 == 59) aviso($sformatf("orden %0d", n));
        end
        copiar(4 * M, 7 * M, 6, 3, 16'hF000);                                     // Escala 15
        comparar(6 * M, 320, 90, "al azar");
        comparar(7 * M, 100, 50, "escala 15");
        comparar(10 * M, 128, 40, "lo que escribió el núcleo");
        $display("%0t: al azar bien", $time);

        // ---- Tramos: 8 KiB de texturas, la tabla de luz, y paredes, pisos y techos al azar
        for (int k = 0; k < 8192 / 4; k++) escribir_palabra((12 * M + 2048 * (k / 32)) / 4 + k % 32, $urandom & 32'h3F3F3F3F, 4'hF);
        for (int k = 0; k < 2048 / 4; k++) escribir_palabra((13 * M + 2048 * (k / 64)) / 4 + k % 64, $urandom, 4'hF);
        meter(12 * M, 0, 128, 64);  meter(13 * M, 8192, 256, 8);
        for (int n = 0; n < 300; n++) begin
            automatic bit [31:0] op = $urandom;
            automatic int k = 1 + $urandom % 60, d = op[9] ? 14 * M + 2048 * ($urandom % 20) + $urandom % 300 : 14 * M + 2048 * ($urandom % 80) + $urandom % 240;
            op[7:6] = 0;
            op[18:17] = $urandom % 3;
            op[31:23] = op[11] ? k - 1 + $urandom % (n % 2 == 0 ? 10 : 512 - k) : $urandom % (n % 2 == 0 ? 10 : 512 - k);
            // En perspectiva du es de unos miles; en una pared, hasta 32 puntos de la textura por cada uno
            tramo(d, k, $urandom, $urandom, op[10] ? $urandom % 65536 - 32768 : $urandom % (1 << 22) - (1 << 21),
                  op[10] ? $urandom % 65536 - 32768 : $urandom % (1 << 18) - (1 << 17), $urandom % (op[10] ? 65536 : 8192), op);
            if (n == 150) meter(12 * M + 64 * 2048, 2048, 32, 32);                // Cambiar una textura a la mitad
        end
        tramo(14 * M + 2048 * 100, 0, 0, 0, 0, 0, 0, 0);                          // Nada
        comparar(14 * M, 320, 104, "tramos");
        $display("%0t: tramos bien", $time);

        // ---- El aviso llega cuando ya está todo escrito; dos seguidos no se anulan
        llenar(8 * M, 1920, 40, 8'h3C);
        mandar(6, 0); mandar(6, 0);
        @(negedge clk);
        revisar(!irq, "el aviso llegó antes de terminar");
        while (!irq) @(negedge clk);
        for (int k = 8 * M; k < 8 * M + 1920; k += 16)
            revisar(u_ddr3.mem.exists((k + 39 * 2048) >> 4) && u_ddr3.mem[(k + 39 * 2048) >> 4] === {16{8'h3C}}, "el aviso llegó sin el último renglón");
        repeat (40) @(negedge clk);
        ack = 1; @(negedge clk); ack = 0;

        // ---- La cola llena hace esperar
        for (int n = 0; n < 40; n++) llenar(9 * M + 2048 * n, 1000, 1, n);
        comparar(9 * M, 1010, 40, "con la cola llena");
        revisar(esperas > 0, "la cola nunca se llenó");
        while (!(video && y > 75)) @(negedge clk);
        revisar(vistos > 1920 * 70, $sformatf("solo se vieron %0d puntos de HDMI1", vistos));
        revisar(u_ddr3.faltas == 0, $sformatf("la MIG vio: %s", u_ddr3.falta));
        $display("%0d copias, %0d escrituras en la DDR3, %0d lecturas, %0d puntos de HDMI1; el núcleo esperó %0d ciclos", copias, u_ddr3.escrituras, u_ddr3.lecturas, vistos, esperas);
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
