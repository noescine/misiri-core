`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// calculadora: Chapulín con su programa, un teclado de 4 x 4 y un display de cuatro dígitos.
//
// El programa enciende un dígito a la vez, y con la misma línea alimenta una columna del teclado; si hay una tecla apretada en
// esa columna, su renglón regresa en 1. Lo hace tan rápido que los cuatro dígitos se ven encendidos.
// -----------------------------------------------------------------------------
module calculadora (
    input  wire       clk,
    input  wire       rst_n,
    input  wire [3:0] renglones,       // Del teclado
    output wire [3:0] digitos,         // Uno a la vez en 1
    output wire [6:0] segmentos
);
    // ---- Lo que viene de afuera cambia cuando quiere: dos registros antes de usarlo
    reg [3:0] ren_1, ren_2;
    reg       rst_1, rst_2;
    always @(posedge clk) begin
        {ren_2, ren_1} <= {ren_1, renglones};
        {rst_2, rst_1} <= {rst_1, rst_n};
    end

    // ---- El procesador y su programa
    wire [7:0]  pc;
    wire [11:0] instr;
    wire [3:0]  port, out_data;
    wire        out_en;
    programa u_programa (.pc(pc), .instr(instr));
    chapulin u_chapulin (
        .clk(clk), .rst_n(rst_2), .pc(pc), .instr(instr),
        .port(port), .in_data(ren_2), .out_data(out_data), .out_en(out_en)
    );

    // ---- Las salidas: 0, el número que se dibuja; 1, qué dígito se enciende (1 a 4, o 0 para ninguno)
    reg [3:0] numero;
    reg [2:0] cual;
    always @(posedge clk) begin
        if (!rst_2) cual <= 3'd0;
        else if (out_en & (port == 4'd1)) cual <= out_data[2:0];
        if (out_en & (port == 4'd0)) numero <= out_data;
    end
    siete u_siete (.n(numero), .seg(segmentos));
    assign digitos = {cual == 3'd4, cual == 3'd3, cual == 3'd2, cual == 3'd1};
endmodule
