`timescale 1ns / 1ps

// -----------------------------------------------------------------------------
// tb_uart: la UART con su salida conectada a su entrada. Comprueba la duración de cada bit, que
// los bytes vuelven iguales, el aviso de "llegó un byte" y que lo baja la lectura, y que descarta
// un pulso corto en la entrada y un byte sin bit de parada. `llego` dura un ciclo por byte.
// -----------------------------------------------------------------------------
module tb_uart;
    localparam BIT = 54;                      // 921600 baudios a 50 MHz
    reg        clk = 0, rst_n = 0;
    reg        enviar = 0, leido = 0, a_mano = 0, rx_mano = 1;
    reg  [7:0] dato_tx = 0;
    wire       tx, ocupada, recibido, llego;
    int        llegadas = 0;
    wire [7:0] dato_rx;
    int        malos = 0;
    byte       lista[] = '{8'h00, 8'hFF, 8'hA5, 8'h0A};
    always #10 clk = ~clk;
    always @(posedge clk) if (llego) llegadas++;

    uart #(.CICLOS_BIT(BIT)) dut (
        .clk(clk), .rst_n(rst_n), .rx(a_mano ? rx_mano : tx), .tx(tx),
        .enviar(enviar), .dato_tx(dato_tx), .ocupada(ocupada),
        .leido(leido), .dato_rx(dato_rx), .recibido(recibido), .llego(llego)
    );

    task automatic revisar(bit bien, string que);
        if (!bien) begin malos++; $display("FALLA: %s", que); end
    endtask

    // Espera a que termine el byte anterior: la recepción avisa a la mitad del bit de parada
    task automatic mandar(byte b);
        int k = 0;
        while (ocupada && k < BIT) begin @(negedge clk); k++; end
        revisar(!ocupada, "sigue ocupada medio bit después de recibir el byte anterior");
        dato_tx = b; enviar = 1;
        @(negedge clk); enviar = 0;
    endtask

    task automatic esperar_byte(byte b, string que);
        int k = 0;
        while (!recibido && k < 12 * BIT) begin @(negedge clk); k++; end
        revisar(recibido && dato_rx == b, $sformatf("%s: recibido = %b, dato_rx = %h", que, recibido, dato_rx));
        leido = 1; @(negedge clk); leido = 0;
        revisar(!recibido, "leer no bajó el aviso");
    endtask

    // Un byte por la entrada, a mano; parada = 0 lo deja sin bit de parada
    task automatic a_mano_byte(byte b, bit parada);
        bit [9:0] bits = {parada, b, 1'b0};
        foreach (bits[i]) begin rx_mano = bits[9 - i]; repeat (BIT) @(negedge clk); end
        rx_mano = 1; repeat (BIT) @(negedge clk);
    endtask

    initial begin
        repeat (3) @(negedge clk);
        rst_n = 1;
        @(negedge clk);
        revisar(tx === 1 && !ocupada && !recibido, "después del reset la línea no está en reposo");

        // Duración del bit de inicio
        mandar(8'h55);
        revisar(ocupada, "no se marca ocupada al mandar");
        begin
            int k = 0;
            while (tx !== 0) @(negedge clk);
            while (tx === 0) begin @(negedge clk); k++; end
            revisar(k == BIT, $sformatf("el bit de inicio dura %0d ciclos, no %0d", k, BIT));
        end
        esperar_byte(8'h55, "0x55");

        foreach (lista[i]) begin
            mandar(lista[i]);
            esperar_byte(lista[i], $sformatf("0x%h", lista[i]));
        end

        // A mano: un pulso de un cuarto de bit no es un byte; uno sin parada se descarta
        a_mano = 1;
        rx_mano = 0; repeat (BIT / 4) @(negedge clk); rx_mano = 1;
        repeat (12 * BIT) @(negedge clk);
        revisar(!recibido, "un pulso corto se tomó como byte");
        a_mano_byte(8'h3C, 0);
        repeat (2 * BIT) @(negedge clk);
        revisar(!recibido, "se aceptó un byte sin bit de parada");
        a_mano_byte(8'hC3, 1);
        esperar_byte(8'hC3, "a mano 0xC3 después del byte malo");

        revisar(llegadas == 6, $sformatf("llego subió %0d veces, no 6", llegadas));
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
