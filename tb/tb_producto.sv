`timescale 1ns / 1ps

// -----------------------------------------------------------------------------
// tb_producto: la unidad de productos contra la misma cuenta hecha aquí, peso por peso. Renglones de 16 a 256 valores al
// azar y en los extremos, seguidos o con pausas, como los escribe el núcleo: la señal de escoger sale en la bajada del
// reloj y el dato, en la segunda mitad. Comprueba también que la suma ya está un ciclo después del último peso, que se
// queda ahí hasta que empieza otro renglón, que leer no la cambia, que escribir menos de una palabra no cuenta y que un
// reset a la mitad no deja nada.
// -----------------------------------------------------------------------------
module tb_producto;
    reg         clk = 0, rst_n = 0, pedir = 0;
    reg  [1:0]  indice = 0;
    reg  [3:0]  bytes = 0;
    reg  [31:0] dato = 0;
    wire [31:0] leido;
    int         malos = 0, renglones = 0;
    always #8 clk = ~clk;

    producto dut (.*);

    task automatic revisar(bit bien, string que);
        if (!bien) begin malos++; if (malos < 10) $display("FALLA: %s en %0t", que, $time); end
    endtask
    // Un ciclo del núcleo que escribe, y uno que lee
    task automatic escribe(input [1:0] donde, input [31:0] v, input [3:0] cuales = 4'hF);
        @(negedge clk); pedir <= 1; indice <= donde; bytes <= cuales; #1 dato = v;
        @(posedge clk); #1 bytes = 0; dato = $urandom;
    endtask
    task automatic lee(output int v);
        @(negedge clk); pedir <= 1; indice <= 2'd2; bytes <= 0; #7 v = leido;
        @(posedge clk);
    endtask
    task automatic pausa(input int n); if (n > 0) begin @(negedge clk); pedir <= 0; repeat (n) @(posedge clk); end endtask

    byte x [256];
    task automatic renglon(input int grupos, input int modo);
        int suma = 0, visto, w;
        logic [31:0] v;
        for (int g = 0; g < grupos; g++) begin
            for (int i = 0; i < 16; i++) begin
                w = modo == 1 ? 3 : modo == 2 ? 0 : modo == 3 ? (x[16 * g + i] < 0 ? 0 : 3) : $urandom % 4;
                v[2 * i +: 2] = w;
                suma += (2 * w - 3) * x[16 * g + i];
            end
            escribe(1, v);
            if (modo == 4) pausa($urandom % 3);
            if (modo == 5) escribe($urandom, $urandom, 1 << $urandom % 5);     // Uno o ningún byte: no cuenta
        end
        pausa(1);
        lee(visto);
        revisar(visto == suma, $sformatf("%0d grupos, modo %0d: %0d y era %0d", grupos, modo, visto, suma));
        if (modo == 4) begin pausa($urandom % 4); lee(visto); revisar(visto == suma, "la suma cambió sola"); end
        renglones++;
    endtask

    initial begin
        int v;
        repeat (3) @(posedge clk);
        rst_n <= 1;
        for (int n = 0; n < 400; n++) begin
            automatic int grupos = n < 16 ? n + 1 : 1 + $urandom % 16;
            for (int i = 0; i < 256; i++) x[i] = n % 5 == 0 ? -128 : n % 5 == 1 ? 127 : $urandom;
            escribe(3, grupos);
            for (int i = 0; i < 4 * grupos; i++) escribe(0, {x[4 * i + 3], x[4 * i + 2], x[4 * i + 1], x[4 * i]});
            for (int k = 0; k < 6; k++) renglon(grupos, k);
            if (n % 50 == 49) begin                                 // Un reset con un renglón a medias
                escribe(1, $urandom);
                @(negedge clk); pedir <= 0; rst_n <= 0; @(posedge clk); @(posedge clk); rst_n <= 1;
                lee(v); revisar(v == 0, "el reset deja la suma");
            end
        end
        pausa(1);
        revisar(leido == 0, "contesta sin que le pidan");
        $display("tb_producto: %0d renglones", renglones);
        if (malos == 0) $display("RESULTADO: OK"); else $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
