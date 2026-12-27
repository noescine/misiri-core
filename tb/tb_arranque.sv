`timescale 1ns / 1ps
`include "w25q.svh"
`include "ddr3.svh"

// -----------------------------------------------------------------------------
// tb_arranque: lo que hace ax7035b_top al encender con la flash externa del programa (D10).
// Cuatro placas, cada una con su flash:
// - con un programa bien guardado: el cargador lo recibe, sin contestar por la UART, y corre en
//   lugar de placa.hex;
// - con la suma mal, con un tamaño que no cabe y vacía: imem no se toca y corre placa.hex.
// En las cuatro, el núcleo sigue detenido hasta que la flash queda sin seleccionar, y el botón de
// reset no repite el arranque. El MMCM del núcleo tarda 200 ciclos en dar su reloj estable: antes,
// ni el arranque toca la flash ni el núcleo corre.
// -----------------------------------------------------------------------------

// Una placa con su flash, y lo que sale por su UART
module banco #(parameter int CASO = 0);
    localparam BIT = 65;
    reg        clk = 0, rst_n = 1;
    wire       uart_tx, cs_n, sck, mosi, miso, qspi_cs_n;
    wire [3:0] led_n;
    wire [7:0] seg_n;
    wire [5:0] sel_n;
    wire [15:0] dq;                               // La DDR3 no se usa aquí: sus pines quedan sueltos
    wire [1:0] dqs_n, dqs_p;
    string     texto = "";
    always #8.3333 clk = ~clk;               // 60 MHz

    ax7035b_top #(.IMEM_FILE("../../sw/hex/placa.hex")) dut (
        .clk_50m(clk), .rst_n(rst_n), .led_n(led_n), .seg_n(seg_n), .sel_n(sel_n),
        .uart_rx(1'b1), .uart_tx(uart_tx), .flash_cs_n(cs_n), .flash_sck(sck), .flash_mosi(mosi),
        .flash_miso(miso), .qspi_cs_n(qspi_cs_n),
        .usb_d(), .usb_rxf_n(1'b1), .usb_txe_n(1'b1), .usb_rd_n(), .usb_wr_n(), .usb_siwu_n(), .usb_oe_n(),
        .tmds_clk_p(), .tmds_clk_n(), .tmds_p(), .tmds_n(), .hdmi_out_en(),
        .ddr3_dq(dq), .ddr3_dqs_n(dqs_n), .ddr3_dqs_p(dqs_p), .ddr3_addr(), .ddr3_ba(), .ddr3_ras_n(),
        .ddr3_cas_n(), .ddr3_we_n(), .ddr3_reset_n(), .ddr3_ck_p(), .ddr3_ck_n(), .ddr3_cke(), .ddr3_cs_n(),
        .ddr3_dm(), .ddr3_odt(), .gpio(), .i2c_scl(), .i2c_sda(),
        .red_rxc(1'b0), .red_rxd(4'd0), .red_rx_dv(1'b0), .red_txc(), .red_txd(), .red_tx_en(), .red_mdc(),
        .red_mdio(), .red_rst_n()
    );
    initial force dut.u_mmcm.RST = 1'b1;          // Sin video, como en tb_placa
    initial begin                                  // y con el reloj del núcleo del testbench
        force dut.u_reloj.RST = 1'b1;
        force dut.clk = clk;
        force dut.reloj_listo = 1'b0;
        repeat (200) @(posedge clk);
        force dut.reloj_listo = 1'b1;
    end
    int antes = 0, van = 0;                        // Ciclos en que algo corrió sin el reloj estable: desde el tercero,
    always @(posedge clk) begin                    // porque los dos primeros ponen los registros en su lugar
        if (van < 2) van++;
        else if (!dut.encendido && (cs_n !== 1 || dut.u_completo.u_soc.rst_n)) antes++;
    end
    pullup (miso);                                // Como en el XDC: sin flash se lee 0xFF
    w25q chip (.sck(sck), .cs_n(cs_n), .mosi(mosi), .miso(miso));

    // El programa de tb_placa: escribe 0x123456 en el display y se queda en un bucle
    bit [31:0] nuevo[] = '{32'h200002B7, 32'h00123337, 32'h45630313, 32'h0062AA23, 32'h0000006F};

    // La misma trama que manda F8, byte por byte desde la dirección 0
    initial begin : guardar
        automatic bit [31:0] suma = 0;
        bit [31:0] trama[$];
        #1;
        if (CASO == 3) disable guardar;           // Vacía
        foreach (nuevo[i]) suma += nuevo[i];
        trama = {32'h3CC35AA5, CASO == 2 ? 32'd8193 : nuevo.size()};
        foreach (nuevo[i]) trama.push_back(nuevo[i]);
        trama.push_back(CASO == 1 ? suma + 1 : suma);
        foreach (trama[i]) for (int b = 0; b < 4; b++) chip.mem[4 * i + b] = trama[i][8 * b +: 8];
    end

    initial forever begin
        byte b;
        @(negedge uart_tx);
        repeat (BIT / 2) @(posedge clk);
        if (uart_tx !== 0) continue;
        for (int i = 0; i < 8; i++) begin repeat (BIT) @(posedge clk); b[i] = uart_tx; end
        repeat (BIT) @(posedge clk);
        texto = {texto, string'(b)};
    end

    // Regla del operador: la flash queda sin seleccionar antes de soltar el núcleo
    int malos = 0;
    always @(posedge clk) if (dut.u_completo.u_soc.rst_n && !dut.u_completo.listo) malos++;
    always @(posedge dut.u_completo.listo) if (cs_n !== 1) malos++;
    always @(posedge clk) if (qspi_cs_n !== 1) malos++;
endmodule

module tb_arranque;
    banco #(0) bien ();
    banco #(1) suma_mal ();
    banco #(2) grande ();
    banco #(3) vacia ();
    int malos = 0;

    task automatic revisar(bit ok, string que);
        if (!ok) begin malos++; $display("FALLA: %s", que); end
    endtask

    localparam ID = 30'hEF4018;                    // Lo primero que hace placa.hex: decir en el display quién es la flash

    initial begin
        repeat (120000) @(posedge bien.clk);
        revisar(bien.texto == "", $sformatf("bien: por la UART salió \"%s\"; al encender no dice nada", bien.texto));
        revisar(bien.dut.display == 30'h123456, "bien: no corrió el programa guardado");
        revisar(bien.chip.ordenes[8'h03] == 2, $sformatf("bien: %0d lecturas, no 2", bien.chip.ordenes[8'h03]));
        revisar(suma_mal.dut.display == ID, $sformatf("suma mal: el display dice %h; debía correr placa.hex", suma_mal.dut.display));
        revisar(grande.dut.display == ID, $sformatf("tamaño que no cabe: el display dice %h", grande.dut.display));
        revisar(vacia.dut.display == ID, $sformatf("vacía: el display dice %h", vacia.dut.display));
        revisar(suma_mal.chip.ordenes[8'h03] == 1 && grande.chip.ordenes[8'h03] == 1 && vacia.chip.ordenes[8'h03] == 1,
                "con la trama mala se leyó la flash más de una vez");

        // El botón de reset vuelve a correr lo que hay en imem, sin leer otra vez la flash
        bien.rst_n = 0;
        repeat (5) @(posedge bien.clk);
        bien.rst_n = 1;
        repeat (100) @(posedge bien.clk);
        revisar(bien.chip.ordenes[8'h03] == 2, "el botón de reset repitió el arranque");
        revisar(bien.dut.display == 30'h123456, "después del reset no corre el programa guardado");

        revisar(bien.malos + suma_mal.malos + grande.malos + vacia.malos == 0,
                "el núcleo corrió con la flash seleccionada, o se tocó la QSPI de configuración");
        revisar(bien.antes + suma_mal.antes + grande.antes + vacia.antes == 0,
                "el arranque o el núcleo corrieron antes de que el reloj fuera estable");
        revisar(bien.chip.faltas + vacia.chip.faltas == 0, $sformatf("la flash vio faltas: %s", bien.chip.falta));
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
