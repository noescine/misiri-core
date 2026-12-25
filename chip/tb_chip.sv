`timescale 1ns / 1ps
`include "ft232h.svh"
`include "w25q.svh"
// -----------------------------------------------------------------------------
// tb_chip: el chip desde sus patas, con dos SDRAM que revisan sus tiempos, un FT232H y una flash vacía. Carga cada
// programa por el USB, enseña lo que imprime y saca la huella de todas sus salidas, punto por punto del video.
//
//   +programas=a,b,c    los .hex que corre, de +hex=carpeta/
//   +ciclos=N           para uno que no termina: se detiene en N
//   +huellas=archivo    sobre el RTL, ahí deja de cada uno sus ciclos y su huella; con COMPUERTAS, que no puede ver
//                       adentro cuándo termina un programa, corre esos ciclos y la huella debe ser la misma
//   +cuadro=archivo     al final guarda un cuadro del video, en PPM
//   +saif=archivo       con un solo programa, cuántas veces cambió cada cable del chip en los últimos 10,000 ciclos,
//                       para consumo.tcl
// -----------------------------------------------------------------------------
module tb_chip;
    reg          clk = 0, clk_video = 0, rst_n = 0;
    always #20    clk = ~clk;                // 25 MHz
    always #6.734 clk_video = ~clk_video;    // 74.25 MHz

    wire        uart_rx = 1, uart_tx, usb_rxf_n, usb_txe_n, usb_rd_n, usb_wr_n, usb_siwu_n, flash_cs_n, flash_sck, flash_mosi, flash_miso;
    wire [7:0]  usb_d;
    wire        clk_rgb, de, hsync, vsync, m_clk, m_ras_n, m_cas_n, m_we_n, scl, sda;
    wire [23:0] rgb;
    wire [1:0]  m_cs_n, m_ba, m_dqm;
    wire [12:0] m_a;
    wire [15:0] m_dq, gpio;
    misiri_chip dut (.*);

    ft232h ft (.d(usb_d), .rxf_n(usb_rxf_n), .txe_n(usb_txe_n), .rd_n(usb_rd_n), .wr_n(usb_wr_n), .siwu_n(usb_siwu_n));
    w25q   w25 (.sck(flash_sck), .cs_n(flash_cs_n), .mosi(flash_mosi), .miso(flash_miso));
    memoria_sdram m0 (.clk(m_clk), .cke(1'b1), .cs_n(m_cs_n[0]), .ras_n(m_ras_n), .cas_n(m_cas_n), .we_n(m_we_n), .ba(m_ba), .dqm(m_dqm), .a(m_a), .dq(m_dq));
    memoria_sdram m1 (.clk(m_clk), .cke(1'b1), .cs_n(m_cs_n[1]), .ras_n(m_ras_n), .cas_n(m_cas_n), .we_n(m_we_n), .ba(m_ba), .dqm(m_dqm), .a(m_a), .dq(m_dq));
    pullup (flash_miso);
    pullup (scl);
    pullup (sda);

    // ---- La huella: FNV de lo que sale por las patas, en cada punto del video
    reg  [31:0] huella = 0;
    wire [95:0] salidas = {3'd0, uart_tx, usb_rd_n, usb_wr_n, usb_siwu_n, usb_d, flash_cs_n, flash_sck, flash_mosi, rgb, de, hsync, vsync,
                           m_cs_n, m_ras_n, m_cas_n, m_we_n, m_ba, m_a, m_dqm, m_dq, scl, sda};
    always @(negedge clk_video) begin
        #1.001;                              // Nunca en el mismo instante que un flanco de clk
        huella = (huella ^ salidas[31:0])  * 32'h01000193;
        huella = (huella ^ salidas[63:32]) * 32'h01000193;
        huella = (huella ^ salidas[95:64]) * 32'h01000193;
    end

    int    errores = 0;
    string carpeta = "sw/hex/", lista = "basico", archivo, nombre, cuadro;
    function automatic void mal(string que); errores++; $display("FALLA: %s, en %0t", que, $time); endfunction

    // ---- Una carga, como la hace la PC
    task automatic esperar_usb(string que);
        for (int k = 0; k < 20000 && ft.a_pc.size() < que.len(); k++) @(posedge clk);
        if (ft.recibido() != que) mal($sformatf("esperaba \"%s\" y llegó \"%s\"", que, ft.recibido()));
        ft.a_pc.delete();
    endtask
    task automatic mandar(bit [31:0] w); for (int j = 0; j < 4; j++) ft.de_pc.push_back(w[8*j +: 8]); endtask
    bit [31:0] programa [0:8191];
    task automatic cargar(string archivo);
        bit [31:0] suma = 0;
        int        n = 0, f = $fopen(archivo, "r");
        bit [31:0] w;
        if (f == 0) begin mal({"no está ", archivo}); return; end
        while ($fscanf(f, "%h", w) == 1) begin programa[n] = w; n++; end
        $fclose(f);
        ft.de_pc.delete();
        mandar(32'h3CC35AA5);
        // Antes de STRT puede llegar algo del programa anterior
        for (int k = 0; k < 20000; k++) begin
            @(posedge clk);
            if (ft.a_pc.size() >= 6 && ft.a_pc[$] == 8'h0A && ft.a_pc[ft.a_pc.size() - 6] == "S") break;
        end
        ft.a_pc.delete();
        mandar(n);
        for (int k = 0; k < n; k++) begin mandar(programa[k]); suma += programa[k]; end
        mandar(suma);
        while (ft.de_pc.size() > 0) @(posedge clk);
        esperar_usb("RDY\r\n");
    endtask

    // ---- Un programa: hasta que escribe en FIN, o los ciclos que ya se saben
    longint limite;
    bit     fin = 0;
    bit [31:0] resultado;
`ifndef COMPUERTAS
    always @(posedge clk) if (dut.u_completo.x_req && dut.u_completo.x_we == 4'hF && dut.u_completo.x_addr == 1 && !fin) begin
        fin       = 1;
        resultado = dut.u_completo.x_wdata;
    end
    // Lo que las memorias de un puerto dan por hecho
    always @(posedge clk) if (rst_n && dut.u_completo.u_soc.u_memory_controller.u_imem.w_en && dut.u_completo.u_soc.u_memory_controller.u_imem.d_en)
        mal("se escribe imem mientras se lee una constante");
    always @(posedge clk_video) if (rst_n && dut.pide && dut.puede && dut.u_completo.app_wdf_wren == dut.orden[0]) mal("una orden sin su dato");
`endif
    task automatic correr(string nombre, longint ciclos, output longint tardo);
        string s;
        cargar({carpeta, nombre, ".hex"});
        huella = 0; fin = 0; tardo = 0;
        while (tardo < ciclos && !fin) begin
            if (tardo == ciclos - 10000 && $value$plusargs("saif=%s", s)) begin $dumpfile(s); $dumpvars(0, dut); end
            @(posedge clk); tardo++;
        end
        if (fin) begin repeat (3000) @(posedge clk); tardo += 3000; end
        s = ft.recibido();
        $write("%s", s);
        if (fin && resultado != 0) mal($sformatf("%s informa %0d (%h)", nombre, resultado, resultado));
        if (!fin && limite == 0) mal({nombre, " no terminó"});
        $display("== %s: %0d ciclos, huella %h", nombre, tardo, huella);
    endtask

    // ---- Un cuadro, de una vsync a la otra
    task automatic guardar_cuadro(string archivo);
        int        f = $fopen(archivo, "w"), ancho = 0;
        bit [23:0] p[$];
        @(posedge vsync);
        while (vsync) @(posedge clk_rgb);
        while (!vsync) begin
            @(posedge clk_rgb);
            if (de) p.push_back(rgb);
            else if (ancho == 0) ancho = p.size();
        end
        $fwrite(f, "P3\n%0d %0d\n255\n", ancho, p.size() / ancho);
        foreach (p[i]) $fwrite(f, "%0d %0d %0d\n", p[i][23:16], p[i][15:8], p[i][7:0]);
        $fclose(f);
        $display("== cuadro de %0d x %0d", ancho, p.size() / ancho);
    endtask

    initial begin
        longint ciclos, tardo;
        int     f, k, n;
        bit [31:0] h;
        void'($value$plusargs("hex=%s", carpeta));
        void'($value$plusargs("programas=%s", lista));
        if (!$value$plusargs("ciclos=%d", limite)) limite = 0;
        if (!$value$plusargs("huellas=%s", archivo)) archivo = "";
        #1000;
        w25.faltas = 0; w25.falta = ""; ft.faltas = 0; ft.falta = "";    // Antes del reset, las patas valen cualquier cosa
        rst_n = 1;
        #300000;                             // La flash no tiene programa, y la SDRAM ya está lista
`ifdef COMPUERTAS
        f = $fopen(archivo, "r");
        while ($fscanf(f, "%s %d %h", nombre, ciclos, h) == 3) begin
            limite = ciclos;
            correr(nombre, ciclos, tardo);
            if (huella != h) mal($sformatf("la huella de %s debía ser %h", nombre, h));
        end
`else
        f = archivo == "" ? 0 : $fopen(archivo, "w");
        for (k = 0; k < lista.len(); k = n + 1) begin
            for (n = k; n < lista.len() && lista[n] != ","; n++) ;
            nombre = lista.substr(k, n - 1);
            correr(nombre, limite == 0 ? 8000000 : limite, tardo);
            if (f != 0) $fdisplay(f, "%s %0d %h", nombre, tardo, huella);
        end
`endif
        if (f != 0) $fclose(f);
        if ($value$plusargs("cuadro=%s", cuadro)) guardar_cuadro(cuadro);
        if (m0.faltas + m1.faltas > 0) mal("las SDRAM se quejaron");
        if (!m0.fresca() || !m1.fresca()) mal("faltaron refrescos");
        if (ft.faltas > 0) mal({"el FT232H se quejó: ", ft.falta});
        if (w25.faltas > 0) mal({"la flash se quejó: ", w25.falta});
        if (errores == 0) $display("tb_chip: OK"); else $display("tb_chip: FALLA, %0d", errores);
        $finish;
    end
endmodule
