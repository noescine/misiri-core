`timescale 1ns / 1ps

// -----------------------------------------------------------------------------
// tb_uart: la UART con su salida conectada a su entrada. Comprueba la duración de cada bit, que
// los bytes vuelven iguales, que la lectura los saca en orden, y que descarta
// un pulso corto en la entrada y un byte sin bit de parada. `llego` dura un ciclo por byte, con el
// byte en `ultimo`. La cola guarda 16 bytes en orden y descarta los que lleguen con ella llena.
// -----------------------------------------------------------------------------
module tb_uart;
    localparam BIT = 65;                      // 921600 baudios a 60 MHz
    reg        clk = 0, rst_n = 0;
    reg        enviar = 0, leido = 0, a_mano = 0, rx_mano = 1;
    reg  [7:0] dato_tx = 0;
    wire       tx, ocupada, recibido, llego;
    int        llegadas = 0;
    wire [7:0] dato_rx, ultimo;
    byte       ultimos[$];                    // Lo que dio `ultimo` en cada `llego`
    int        malos = 0;
    byte       lista[] = '{8'h00, 8'hFF, 8'hA5, 8'h0A};
    always #10 clk = ~clk;
    always @(posedge clk) if (llego) begin llegadas++; ultimos.push_back(ultimo); end

    uart #(.CICLOS_BIT(BIT)) dut (
        .clk(clk), .rst_n(rst_n), .rx(a_mano ? rx_mano : tx), .tx(tx),
        .enviar(enviar), .dato_tx(dato_tx), .ocupada(ocupada),
        .leido(leido), .dato_rx(dato_rx), .recibido(recibido), .llego(llego), .ultimo(ultimo)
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
            automatic int k = 0;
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

        // La cola: 20 bytes seguidos sin leer. Quedan los primeros 16, en orden
        a_mano = 0;
        for (int i = 0; i < 20; i++) begin
            while (ocupada) @(negedge clk);
            dato_tx = 8'h40 + i; enviar = 1;
            @(negedge clk); enviar = 0;
        end
        while (ocupada) @(negedge clk);
        repeat (BIT) @(negedge clk);              // Que termine de llegar el último
        for (int i = 0; i < 16; i++) begin
            revisar(recibido && dato_rx == 8'h40 + i,
                    $sformatf("lugar %0d de la cola: recibido = %b, dato_rx = %h", i, recibido, dato_rx));
            leido = 1; @(negedge clk); leido = 0;
        end
        revisar(!recibido, "la cola guardó más de 16 bytes");
        leido = 1; @(negedge clk); leido = 0;     // Leer con la cola vacía no la descompone
        mandar(8'h99);
        esperar_byte(8'h99, "un byte después de vaciar la cola");

        revisar(llegadas == 27, $sformatf("llego subió %0d veces, no 27", llegadas));
        for (int i = 0; i < 20; i++)
            revisar(ultimos[6 + i] == 8'h40 + i, $sformatf("con el byte %0d, ultimo = %h", i, ultimos[6 + i]));
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
