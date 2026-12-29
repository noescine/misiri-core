`timescale 1ns / 1ps
// Prueba 1: la tabla de verdad de cada compuerta, completa
module tb_compuertas;
    reg  a, b, s;
    wire [3:0] y;
    nand2 u_nand (y[0], a, b);
    nor2  u_nor  (y[1], a, b);
    xor2  u_xor  (y[2], a, b);
    mux2  u_mux  (y[3], a, b, s);

    integer k, errores = 0;
    task revisa(input [39:0] nombre, input sale, input debe);
        if (sale !== debe) begin
            errores = errores + 1;
            $write("%0s con a=%b b=%b", nombre, a, b);
            if (nombre == "mux2") $write(" s=%b", s);
            if (sale === 1'bz)      $display(": la salida flota, ningún transistor la conecta; debe dar %b", debe);
            else if (sale === 1'bx) $display(": hay un corto entre vdd y gnd, o algo sin conectar; debe dar %b", debe);
            else                    $display(": da %b, y debe dar %b", sale, debe);
        end
    endtask

    initial begin
        for (k = 0; k < 8; k = k + 1) begin
            {s, a, b} = k[2:0]; #10;
            if (!s) begin              // Solo el mux2 tiene s
                revisa("nand2", y[0], ~(a & b));
                revisa("nor2",  y[1], ~(a | b));
                revisa("xor2",  y[2], a ^ b);
            end
            revisa("mux2",  y[3], s ? b : a);
        end
        if (errores == 0) $display("APROBADO"); else $display("FALTA: %0d casos mal de 20", errores);
        $finish(0);
    end
endmodule
