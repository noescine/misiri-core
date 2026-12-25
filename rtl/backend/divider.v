`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// divider: DIV, DIVU, REM, REMU y el cociente de FDIV.S. Siempre tarda lo mismo.
//
// Ciclo 0: toma los operandos sin signo y calcula el triple del divisor.
// Ciclos 1 a 4: saca 8 bits del cociente en cada uno. Es la división a mano, en binario, pero
//   cuando el divisor no cabe no se deshace la resta: el residuo queda negativo y el paso
//   siguiente suma en vez de restar, que da lo mismo.
// Ciclo 5: si el residuo quedó negativo le devuelve el divisor, y pone el signo.
//
// Dividir entre 0 da lo que pide RISC-V sin ningún caso aparte: el 0 siempre cabe, así que
// el cociente son puros unos y el residuo es el dividendo.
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

    reg [32:0] rem;                    // Con signo: nunca llega al divisor, ni positivo ni negativo
    reg [31:0] quo;                    // Entrega los bits del dividendo y recibe los del cociente
    reg [32:0] div1, div3;

    wire [31:0] div_in = fp ? {8'd0, fp_b} : abs_b;

    // ---- Cuatro etapas iguales, de dos pasos cada una. El segundo suma o resta según lo que deje el
    //      primero: se calculan los dos casos a la vez y se escoge. Sin keep, la síntesis los junta
    //      en un solo sumador que espera al primero
    wire [32:0] r [0:4];
    wire [31:0] q [0:4];
    assign r[0] = rem;
    assign q[0] = quo;
    genvar i;
    generate
        for (i = 0; i < 4; i = i + 1) begin : g_stage
            wire        resta = ~r[i][32];
            wire [32:0] x     = {r[i][30:0], q[i][31:30]};
            wire [32:0] uno   = {r[i][31:0], q[i][31]} + (resta ? ~div1 : div1) + {32'd0, resta};
            (* keep = "true" *) wire [32:0] cupo  = x + (resta ? ~div3 : div1) + {32'd0, resta};      // -2 - 1 o +2 - 1
            (* keep = "true" *) wire [32:0] falto = x + (resta ? ~div1 : div3) + {32'd0, resta};      // -2 + 1 o +2 + 1
            assign r[i+1] = uno[32] ? falto : cupo;
            assign q[i+1] = {q[i][29:0], ~uno[32], ~r[i+1][32]};
        end
    endgenerate

    always @(posedge clk) if (core_enable) begin
        if (step == 3'd0) begin
            rem  <= fp ? {10'd0, fp_a[23:1]} : 33'd0;
            quo  <= fp ? {fp_a[0], 31'd0}    : abs_a;
            div1 <= {1'b0, div_in};
            div3 <= {1'b0, div_in} + {div_in, 1'b0};
        end else begin
            rem  <= r[4];
            quo  <= q[4];
        end
    end

    wire neg_q = (neg_a ^ neg_b) & (b != 32'd0);
    wire [31:0] rest  = rem[31:0] + (div1[31:0] & {32{rem[32]}});
    wire [31:0] magnitude = op[1] ? rest : quo;
    assign result = (op[1] ? neg_a : neg_q) ? -magnitude : magnitude;

    assign fp_quotient = q[4];
    assign fp_inexact  = |rest;
endmodule
