`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 9. La calculadora: Chapulín con su programa, un teclado de 4 x 4 y un display de cuatro dígitos (capítulo 12)
//
// El programa enciende un dígito a la vez, y con la misma línea alimenta una columna del teclado; si hay una tecla apretada en
// esa columna, su renglón regresa en 1. Lo hace tan rápido que los cuatro dígitos se ven encendidos.
//
// Falta armarla, y la multiplicación en calculadora.asm. Prueba: python3 probar.py 9
// -----------------------------------------------------------------------------
module calculadora (
    input  wire       clk,
    input  wire       rst_n,
    input  wire [3:0] renglones,       // Del teclado
    output wire [3:0] digitos,         // Uno a la vez en 1
    output wire [6:0] segmentos
);
    // AQUÍ VA TU CIRCUITO:
    //   renglones y rst_n vienen de afuera y cambian cuando quieren: dos registros antes de usarlos (capítulo 7)
    //   chapulin, con programa (.pc, .instr), que sale de calculadora.asm
    //   la salida 0 de Chapulín es el número que se dibuja; pasa por siete
    //   la salida 1, cuál de los cuatro dígitos se enciende: de 1 a 4, o 0 para ninguno

    assign digitos   = 4'd0;
    assign segmentos = 7'd0;
endmodule
