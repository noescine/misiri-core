`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// fpu_div: prepara la división y recoge el resultado. Las mantisas las divide el mismo
// divider de los enteros.
// -----------------------------------------------------------------------------
module fpu_div (
    input  wire [31:0] a,
    input  wire [31:0] b,

    // Hacia y desde divider
    output wire [23:0] man_a,
    output wire [23:0] man_b,
    input  wire [31:0] quotient,       // 1 bit entero y 31 de fracción
    input  wire        inexact,        // Llega un ciclo después que el cociente

    output wire        sign,
    output wire [9:0]  exp,
    output wire [50:19] mag,           // Lugar del cociente en la casilla; lo demás es 0
    output wire        sticky,
    output wire        is_nan,
    output wire        is_inf,
    output wire        nv,
    output wire        dz              // Finito entre cero
);
    wire        sa, sb, ia, ib, na, nb, xa, xb;
    wire [7:0]  ea, eb;
    wire [23:0] ma, mb;
    wire signed [9:0] ea_n, eb_n;
    fpu_unpack u_a (.x(a), .sign(sa), .exp(ea), .man(ma), .is_inf(ia), .is_nan(na), .is_snan(xa));
    fpu_unpack u_b (.x(b), .sign(sb), .exp(eb), .man(mb), .is_inf(ib), .is_nan(nb), .is_snan(xb));
    wire za = ~|ma;
    wire zb = ~|mb;
    fpu_normalize u_norm_a (.exp(ea), .man(ma), .exp_n(ea_n), .man_n(man_a));
    fpu_normalize u_norm_b (.exp(eb), .man(mb), .exp_n(eb_n), .man_n(man_b));

    // El bit 76 de la casilla está 26 lugares arriba del bit entero del cociente. Por debajo
    // de 1 el resultado ya es menor que cualquier subnormal y solo cuenta para redondear
    wire signed [10:0] exp_q = ea_n - eb_n + 11'sd153;
    assign exp    = (exp_q < 11'sd1) ? 10'd1 : exp_q[9:0];
    assign mag    = quotient & {32{~ib}};                      // Entre infinito da 0
    assign sticky = inexact & ~ib;

    assign sign   = sa ^ sb;
    assign nv     = xa | xb | (za & zb) | (ia & ib);
    assign is_nan = nv | na | nb;
    assign is_inf = ia | zb;
    assign dz     = zb & ~za & ~ia & ~na;
endmodule
