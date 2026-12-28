`timescale 1ns / 1ps
// Prueba 5: la cerradura abre con 1, 9, 7, 1 seguidos, y con nada más. Primero a mano y luego 3,000 teclas al azar
module tb_cerradura;
    reg        clk = 0, rst_n = 0, hay = 0;
    reg  [3:0] tecla = 0;
    wire       abierta;
    cerradura u (.clk(clk), .rst_n(rst_n), .hay(hay), .tecla(tecla), .abierta(abierta));
    always #5 clk = ~clk;

    reg [15:0] ultimas = 16'hFFFF;         // las últimas cuatro teclas
    integer k, errores = 0, veces = 0;
    task pulsa(input [3:0] t);
        begin
            @(negedge clk) tecla = t; hay = 1; ultimas = {ultimas[11:0], t};
            @(negedge clk) hay = 0; tecla = $random;
            repeat ($random & 1) @(negedge clk);      // Sin tecla no debe pasar nada
            if (ultimas == 16'h1971) veces = veces + 1;
            if (abierta !== (ultimas == 16'h1971)) begin
                errores = errores + 1;
                if (errores <= 6) $display("después de %h %h %h %h: abierta = %b, y debe ser %b", ultimas[15:12], ultimas[11:8],
                                           ultimas[7:4], ultimas[3:0], abierta, ultimas == 16'h1971);
            end
        end
    endtask

    initial begin
        repeat (3) @(negedge clk); rst_n = 1;
        pulsa(1); pulsa(9); pulsa(7); pulsa(1);                       // abre
        pulsa(9); pulsa(7); pulsa(1);                                 // el 1 de antes también vale: abre otra vez
        pulsa(1); pulsa(1); pulsa(9); pulsa(1); pulsa(9); pulsa(7); pulsa(1);
        for (k = 0; k < 3000; k = k + 1) case ($random & 3)
            0: pulsa(1);  1: pulsa(9);  2: pulsa(7);  3: pulsa($random);
        endcase
        if (errores == 0) $display("APROBADO: abrió %0d veces", veces); else $display("FALTA: %0d teclas mal", errores);
        $finish(0);
    end
endmodule
