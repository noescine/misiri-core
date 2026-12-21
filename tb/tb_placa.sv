`timescale 1ns / 1ps
`include "w25q.svh"

// -----------------------------------------------------------------------------
// tb_placa: ax7035b_top con sw/hex/placa.hex y una flash W25Q. Comprueba el arranque (la flash
// sin seleccionar mientras pasan los flancos que se come STARTUPE2), que el programa identifica
// la flash, la muestra en el display y la escribe por la UART, prende el primer LED, devuelve por la
// UART lo que le llega, y que el botón de reset apaga los LEDs. Al final carga otro programa por la
// UART (cargador): con la suma bien corre, con la suma mal contesta ERR y deja el núcleo detenido.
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
    localparam BIT = 434;                     // 115200 baudios a 50 MHz
    reg        clk = 0, rst_n = 1, uart_rx = 1;
    wire       uart_tx;
    string     texto = "";                    // Lo que ha salido por la UART
    wire [3:0] led_n;
    wire [7:0] seg_n;
    wire [5:0] sel_n;
    wire       cs_n, mosi, miso, wp_n, hold_n;
    int        malos = 0;
    always #10 clk = ~clk;

    ax7035b_top #(.IMEM_FILE("../../sw/hex/placa.hex"), .SILENCIO(100 * BIT)) dut (
        .clk_50m(clk), .rst_n(rst_n), .led_n(led_n), .seg_n(seg_n), .sel_n(sel_n),
        .uart_rx(uart_rx), .uart_tx(uart_tx), .flash_cs_n(cs_n), .flash_mosi(mosi),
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

    task automatic cargar(bit [31:0] suma);
        foreach (nuevo[i]) suma += nuevo[i];
        mandar_palabra(32'h3CC35AA5);             // La marca: A5 5A C3 3C
        esperar_final("STRT\015\n", 80 * BIT);   // La PC espera la respuesta antes de seguir
        mandar_palabra(nuevo.size());
        foreach (nuevo[i]) mandar_palabra(nuevo[i]);
        mandar_palabra(suma);
    endtask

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
        wait (dut.listo);
        repeat (3) @(negedge clk);
        revisar(seg_n === segmentos("-") && $countones(~sel_n) == 1,
                $sformatf("antes de que escriba el programa no hay guiones: seg_n = %b, sel_n = %b", seg_n, sel_n));
        esperar_leds(4'b0001, 2000, "al arrancar no se prendió el primer LED");
        revisar(dut.u_startup.flancos >= 4, "STARTUPE2 no recibió los cuatro pulsos");
        revisar(wp_n === 1 && hold_n === 1, "WP# o HOLD# de la flash no están en 1");
        revisar_display("EF4018", "el display no muestra la identificación de la flash");
        esperar_texto("MISIRI 00ef4018\015\n", 0);
        mandar_uart("z");
        esperar_texto("MISIRI 00ef4018\015\nz", 12 * BIT);
        rst_n = 0;
        repeat (5) @(negedge clk);
        revisar(led_n === 4'b1111, "el botón de reset no apagó los LEDs");
        revisar(seg_n === segmentos("-"), "el botón de reset no regresó los guiones");
        rst_n = 1;
        esperar_leds(4'b0001, 2000, "después del reset no se prendió el primer LED");
        revisar(chip.faltas == 0, $sformatf("la flash vio %0d faltas; la primera: %s", chip.faltas, chip.falta));

        // Cargador: un programa nuevo por la UART
        repeat (200 * BIT) @(negedge clk);       // Que termine el saludo del arranque después del reset
        texto = "";
        cargar(0);
        esperar_final("STRT\015\nRDY\015\n", 80 * BIT);
        revisar_display("123456", "el programa cargado no escribió en el display");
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
        $display("Ordenes 9F a la flash: %0d", chip.ordenes[8'h9F]);
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
