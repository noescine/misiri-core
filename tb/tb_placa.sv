`timescale 1ns / 1ps
`include "w25q.svh"

// -----------------------------------------------------------------------------
// tb_placa: ax7035b_top con sw/hex/placa.hex y una flash W25Q. Comprueba el arranque (la flash
// sin seleccionar mientras pasan los flancos que se come STARTUPE2), que el programa identifica
// la flash y prende el primer LED, y que el botón de reset los apaga.
// -----------------------------------------------------------------------------

// Lo que hace STARTUPE2 con el reloj de la flash: los tres primeros flancos no salen por CCLK
module STARTUPE2 #(parameter PROG_USR = "FALSE", parameter real SIM_CCLK_FREQ = 0.0) (
    output CFGCLK, output CFGMCLK, output EOS, output PREQ,
    input CLK, input GSR, input GTS, input KEYCLEARB, input PACK,
    input USRCCLKO, input USRCCLKTS, input USRDONEO, input USRDONETS
);
    int  flancos = 0;
    always @(posedge USRCCLKO) flancos++;
    wire cclk = USRCCLKO & (flancos >= 4);
endmodule

module tb_placa;
    reg        clk = 0, rst_n = 1;
    wire [3:0] led_n;
    wire       cs_n, mosi, miso, wp_n, hold_n;
    int        malos = 0;
    always #10 clk = ~clk;

    ax7035b_top #(.IMEM_FILE("../../sw/hex/placa.hex")) dut (
        .clk_50m(clk), .rst_n(rst_n), .led_n(led_n), .flash_cs_n(cs_n), .flash_mosi(mosi),
        .flash_miso(miso), .flash_wp_n(wp_n), .flash_hold_n(hold_n)
    );
    pullup (miso);
    w25q chip (.sck(dut.u_startup.cclk), .cs_n(cs_n), .mosi(mosi), .miso(miso));

    task automatic revisar(bit bien, string que);
        if (!bien) begin malos++; $display("FALLA: %s", que); end
    endtask

    // Hasta que el top suelta el reset, la flash no está seleccionada
    always @(posedge clk) if (!dut.listo) revisar(cs_n === 1, "flash seleccionada durante el arranque");

    task automatic esperar_leds(bit [3:0] leds, int ciclos, string que);
        int k = 0;
        while (led_n !== ~leds && k < ciclos) begin @(posedge clk); k++; end
        revisar(led_n === ~leds, $sformatf("%s: led_n = %b", que, led_n));
    endtask

    initial begin
        esperar_leds(4'b0001, 2000, "al arrancar no se prendió el primer LED");
        revisar(dut.u_startup.flancos >= 4, "STARTUPE2 no recibió los cuatro pulsos");
        revisar(wp_n === 1 && hold_n === 1, "WP# o HOLD# de la flash no están en 1");
        rst_n = 0;
        repeat (5) @(posedge clk);
        revisar(led_n === 4'b1111, "el botón de reset no apagó los LEDs");
        rst_n = 1;
        esperar_leds(4'b0001, 2000, "después del reset no se prendió el primer LED");
        revisar(chip.faltas == 0, $sformatf("la flash vio %0d faltas; la primera: %s", chip.faltas, chip.falta));
        $display("Ordenes 9F a la flash: %0d", chip.ordenes[8'h9F]);
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
