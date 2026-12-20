`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// divider: DIV, DIVU, REM, REMU y el cociente de FDIV.S. Siempre tarda lo mismo.
//
// Ciclo 0: toma los operandos sin signo y calcula el triple del divisor.
// Ciclos 1 a 4: saca 8 bits del cociente en cada uno, de dos en dos. En cada pareja
//   resta 1, 2 y 3 veces el divisor al mismo tiempo y se queda con la mayor que cabe.
// Ciclo 5: devuelve el signo.
//
// Dividir entre 0 da lo que pide RISC-V sin ningún caso aparte: "caben" 3 siempre, así
// que el cociente son puros unos y el residuo es el dividendo.
// -----------------------------------------------------------------------------
module divider (
    input  wire        clk,
    input  wire        core_enable,
    input  wire [2:0]  step,

    // Enteros
    input  wire [31:0] a,
    input  wire [31:0] b,
    input  wire [1:0]  op,             // Bit 0: sin signo. Bit 1: residuo en vez de cociente
    output wire [31:0] result,

    // Mantisas de la FPU, entre 1 y 2: el cociente sale con 1 bit entero y 31 de fracción
    input  wire        fp,
    input  wire [23:0] fp_a,
    input  wire [23:0] fp_b,
    output wire [31:0] fp_quotient,    // Listo al terminar el ciclo 4
    output wire        fp_inexact      // Durante el ciclo 5: sobró residuo
);
    wire neg_a = ~op[0] & a[31];
    wire neg_b = ~op[0] & b[31];
    wire [31:0] abs_a = neg_a ? -a : a;
    wire [31:0] abs_b = neg_b ? -b : b;

    reg [31:0] rem, quo;               // quo entrega los bits del dividendo y recibe los del cociente
    reg [31:0] div1;
    reg [33:0] div3;

    wire [31:0] div_in = fp ? {8'd0, fp_b} : abs_b;

    // ---- Cuatro etapas iguales, dos bits del cociente en cada una
    wire [31:0] r [0:4];
    wire [31:0] q [0:4];
    assign r[0] = rem;
    assign q[0] = quo;
    genvar i;
    generate
        for (i = 0; i < 4; i = i + 1) begin : g_stage
            wire [33:0] x  = {r[i], q[i][31:30]};
            wire [34:0] t1 = {1'b0, x} - {3'd0, div1};
            wire [34:0] t2 = {1'b0, x} - {2'd0, div1, 1'b0};
            wire [34:0] t3 = {1'b0, x} - {1'b0, div3};
            wire [1:0]  digit = ~t3[34] ? 2'd3 : ~t2[34] ? 2'd2 : ~t1[34] ? 2'd1 : 2'd0;
            assign r[i+1] = ~t3[34] ? t3[31:0] : ~t2[34] ? t2[31:0] : ~t1[34] ? t1[31:0] : x[31:0];
            assign q[i+1] = {q[i][29:0], digit};
        end
    endgenerate

    always @(posedge clk) if (core_enable) begin
        if (step == 3'd0) begin
            rem  <= fp ? {9'd0, fp_a[23:1]}  : 32'd0;
            quo  <= fp ? {fp_a[0], 31'd0}    : abs_a;
            div1 <= div_in;
            div3 <= {2'd0, div_in} + {1'b0, div_in, 1'b0};
        end else begin
            rem  <= r[4];
            quo  <= q[4];
        end
    end

    wire neg_q = (neg_a ^ neg_b) & (b != 32'd0);
    wire [31:0] magnitude = op[1] ? rem : quo;
    assign result = (op[1] ? neg_a : neg_q) ? -magnitude : magnitude;

    assign fp_quotient = q[4];
    assign fp_inexact  = |rem;
endmodule
