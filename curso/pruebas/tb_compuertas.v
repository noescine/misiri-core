`timescale 1ns / 1ps
// Prueba 1: la tabla de verdad de cada compuerta, con las cuatro combinaciones
module tb_compuertas;
    reg  a, b;
    wire [3:0] y;
    nand2 u_nand (y[0], a, b);
    nor2  u_nor  (y[1], a, b);
    xor2  u_xor  (y[2], a, b);
    mux2  u_mux  (y[3], a, b, a ^ b);      // elige con a ^ b: con entradas iguales, a; con distintas, b

    integer k, errores = 0;
    task revisa(input [39:0] nombre, input sale, input debe);
        if (sale !== debe) begin
            errores = errores + 1;
            if (sale === 1'bz)      $display("%0s con a=%b b=%b: la salida flota, ningún transistor la conecta; debe dar %b", nombre, a, b, debe);
            else if (sale === 1'bx) $display("%0s con a=%b b=%b: hay un corto entre vdd y gnd, o algo sin conectar; debe dar %b", nombre, a, b, debe);
            else                    $display("%0s con a=%b b=%b: da %b, y debe dar %b", nombre, a, b, sale, debe);
        end
    endtask

    initial begin
        for (k = 0; k < 4; k = k + 1) begin
            {a, b} = k[1:0]; #10;
            revisa("nand2", y[0], ~(a & b));
            revisa("nor2",  y[1], ~(a | b));
            revisa("xor2",  y[2], a ^ b);
            revisa("mux2",  y[3], (a ^ b) ? b : a);
        end
        if (errores == 0) $display("APROBADO"); else $display("FALTA: %0d casos mal de 16", errores);
        $finish(0);
    end
endmodule
