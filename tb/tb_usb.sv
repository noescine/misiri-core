`timescale 1ns / 1ps
`include "ft232h.svh"

// -----------------------------------------------------------------------------
// tb_usb: usb contra el modelo del FT232H (ft232h.svh), que revisa los tiempos de RD#, WR# y SIWU#.
// Comprueba además que el bus nunca lo manejan los dos y que SIWU# baja después de cada \n.
// Lo que manda la placa llega en orden, a 10 ciclos o menos por byte; lo que manda la PC, también, con
// `llego` por cada uno. Con la cola de 16 llena, los demás esperan en el chip, y si nadie lee en ESPERA
// ciclos se descartan. Si la PC no lee, después de ESPERA ciclos lo que se manda se descarta sin
// esperar, y cuando vuelve a leer sigue como antes.
// -----------------------------------------------------------------------------
module tb_usb;
    localparam ESPERA = 300, ESPACIO = 8;     // ESPACIO: los bytes que caben en el chip hacia la PC
    reg        clk = 0, rst_n = 0, enviar = 0, leido = 0;
    reg  [7:0] dato_tx = 0;
    wire [7:0] dato_rx, ultimo;
    wire       ocupada, recibido, llego;
    wire [7:0] d, d_sale;
    wire       maneja, rd_n, wr_n, siwu_n;
    wire       rxf_n, txe_n;
    int        malos = 0, llegadas = 0;
    always #8.3333 clk = ~clk;                // 60 MHz
    always @(posedge clk) if (llego) llegadas++;

    usb #(.ESPERA(ESPERA)) dut (
        .clk(clk), .rst_n(rst_n), .enviar(enviar), .dato_tx(dato_tx), .ocupada(ocupada),
        .leido(leido), .dato_rx(dato_rx), .recibido(recibido), .llego(llego), .ultimo(ultimo),
        .d_entra(d), .d_sale(d_sale), .maneja(maneja), .rxf_n(rxf_n), .txe_n(txe_n), .rd_n(rd_n), .wr_n(wr_n), .siwu_n(siwu_n)
    );
    assign d = maneja ? d_sale : 8'bz;        // Como la placa

    task automatic revisar(bit bien, string que);
        if (!bien) begin malos++; $display("FALLA (%0t): %s", $time, que); end
    endtask

    ft232h #(.ESPACIO(ESPACIO)) chip (.d(d), .rxf_n(rxf_n), .txe_n(txe_n), .rd_n(rd_n), .wr_n(wr_n), .siwu_n(siwu_n));
    always @(posedge clk) if (chip.maneja && maneja) revisar(0, "el chip y la FPGA manejan el bus a la vez");

    // ---- Lado del núcleo
    task automatic mandar(byte b);            // Como imprimir_car: espera a que no esté ocupada
        int k = 0;
        while (ocupada && k < 10 * ESPERA) begin @(negedge clk); k++; end
        dato_tx = b; enviar = 1;
        @(negedge clk); enviar = 0;
    endtask

    task automatic mandar_texto(string s);
        foreach (s[i]) mandar(s[i]);
    endtask

    task automatic esperar_pc(string que, int ciclos);
        string hay;
        for (int k = 0; k < ciclos; k++) begin
            hay = "";
            hay = chip.recibido();
            if (hay == que) break;
            @(negedge clk);
        end
        revisar(hay == que, $sformatf("la PC recibió \"%s\", no \"%s\"", hay, que));
    endtask

    task automatic leer(byte b, string que);
        int k = 0;
        while (!recibido && k < 1000) begin @(negedge clk); k++; end
        revisar(recibido && dato_rx == b, $sformatf("%s: recibido = %b, dato_rx = %h", que, recibido, dato_rx));
        leido = 1; @(negedge clk); leido = 0;
    endtask

    initial begin
        longint inicio;
        automatic string letras = "abcde";
        repeat (3) @(negedge clk);
        revisar(rd_n === 1 && wr_n === 1 && siwu_n === 1 && d === 8'bz, "en reset no suelta el chip");
        rst_n = 1;
        repeat (3) @(negedge clk);
        revisar(!ocupada && !recibido, "después del reset está ocupada o con algo recibido");

        // Hacia la PC, con un \n
        mandar_texto("hola\n");
        esperar_pc("hola\n", 5000);
        repeat (20) @(negedge clk);
        revisar(chip.saltos == 1, $sformatf("SIWU# bajó %0d veces con un \\n", chip.saltos));

        // A 10 ciclos por byte o menos (6 MB/s), con lugar en el chip
        chip.a_pc.delete();
        inicio = $time;
        for (int i = 0; i < ESPACIO - 1; i++) mandar(8'h30 + i);
        while (ocupada) @(negedge clk);
        revisar(($time - inicio) / 16.6666 <= 10 * (ESPACIO - 1),
                $sformatf("%0d bytes tardaron %0d ciclos", ESPACIO - 1, ($time - inicio) / 16.6666));
        esperar_pc("0123456", 5000);

        // Desde la PC: en orden, con llego por cada uno
        foreach (letras[i]) chip.de_pc.push_back(letras[i]);
        foreach (letras[i]) leer(letras[i], $sformatf("de la PC, %0d", i));
        revisar(llegadas == 5 && ultimo == "e", $sformatf("llego subió %0d veces; ultimo = %h", llegadas, ultimo));
        // 20 sin leer: 16 entran a la cola, los demás esperan en el chip, y al leer salen todos
        for (int i = 0; i < 20; i++) chip.de_pc.push_back(8'h40 + i);
        repeat (ESPERA) @(negedge clk);       // Los 16 tardan unos 160 ciclos: aún no se cumple la espera
        revisar(chip.de_pc.size() == 4 && llegadas == 21, $sformatf("con la cola llena quedaron %0d en el chip y llego subió %0d veces", chip.de_pc.size(), llegadas));
        for (int i = 0; i < 20; i++) leer(8'h40 + i, $sformatf("lugar %0d de 20", i));
        // Nadie lee: después de ESPERA ciclos se descartan los que no cupieron, con su llego
        for (int i = 0; i < 20; i++) chip.de_pc.push_back(8'h60 + i);
        repeat (2 * ESPERA) @(negedge clk);
        revisar(chip.de_pc.size() == 0 && llegadas == 45, $sformatf("sin leer quedaron %0d en el chip y llego subió %0d veces", chip.de_pc.size(), llegadas));
        for (int i = 0; i < 16; i++) leer(8'h60 + i, $sformatf("lugar %0d de la cola", i));
        revisar(!recibido, "la cola guardó más de 16");

        // Los dos sentidos a la vez
        chip.a_pc.delete();
        for (int i = 0; i < 30; i++) chip.de_pc.push_back(8'h60 + i);
        fork
            mandar_texto("en los dos sentidos a la vez\n");
            for (int i = 0; i < 30; i++) leer(8'h60 + i, $sformatf("a la vez, %0d", i));
        join
        esperar_pc("en los dos sentidos a la vez\n", 20000);

        // La PC no lee: se llena, espera ESPERA ciclos y luego descarta sin esperar
        chip.a_pc.delete();
        chip.pc_lee = 0;
        mandar_texto("12345678");
        wait (chip.en_chip.size() == ESPACIO);
        @(negedge clk);
        inicio = $time;
        mandar("9");
        mandar("X");                          // Espera los ESPERA ciclos y se descarta
        revisar(($time - inicio) / 16.6666 >= ESPERA, $sformatf("con el chip lleno esperó solo %0d ciclos", ($time - inicio) / 16.6666));
        inicio = $time;
        mandar_texto("se pierde");
        revisar(($time - inicio) / 16.6666 <= 2 * 9 + 2, $sformatf("descartando tardó %0d ciclos", ($time - inicio) / 16.6666));
        chip.pc_lee = 1;
        esperar_pc("12345678", 20000);
        repeat (50) @(negedge clk);
        mandar_texto("ya\n");
        esperar_pc("12345678ya\n", 20000);

        revisar(chip.faltas == 0, $sformatf("el FT232H vio %0d faltas; la primera: %s", chip.faltas, chip.falta));
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
