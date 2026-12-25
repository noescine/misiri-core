`timescale 1ns / 1ps
`include "../common/instructions.v"
// -----------------------------------------------------------------------------
// fpu: punto flotante de 32 bits (IEEE 754, extensión Zfinx). Usa los mismos registros
// que los enteros.
//
// Lo que no redondea sale en el mismo ciclo. Lo demás pasa por dos partes separadas por
// un registro: primero el valor exacto en una casilla de 77 bits, y en el último ciclo
// fpu_round. La división y la raíz son iguales, solo que su valor exacto tarda 5 ciclos.
// -----------------------------------------------------------------------------
module fpu (
    input  wire        clk,
    input  wire        core_enable,
    input  wire [2:0]  step,
    input  wire [31:0] a,
    input  wire [31:0] b,
    input  wire [31:0] c,
    input  wire [5:0]  op,
    input  wire [1:0]  fn,
    input  wire [2:0]  rm,
    output reg  [31:0] result,
    output reg  [4:0]  flags,          // NV, DZ, OF, UF, NX

    // División de mantisas, en divider
    output wire [23:0] div_a,
    output wire [23:0] div_b,
    input  wire [31:0] div_quotient,
    input  wire        div_inexact
);
    // ---- Multiplicar y sumar. Para sumar, b = 1; para multiplicar, c = 0 con el signo del producto.
    //      Bastan tres bits de op: las demás operaciones no usan este resultado
    wire is_add = op[5] & ~op[1];
    wire is_mul = op[5] & op[1];
    wire [31:0] ma_b = is_add ? 32'h3F80_0000 : b;
    wire [31:0] ma_c = is_add ? b : is_mul ? {a[31] ^ b[31], 31'd0} : c;
    wire neg_prod = ~op[5] & op[1];
    wire neg_c    = op[0];

    wire        ma_sign, ma_cancel, ma_sticky, ma_nan, ma_inf, ma_nv, ma_borrow;
    wire [9:0]  ma_exp;
    wire [76:0] ma_mag, ma_mag_c;
    fpu_muladd u_muladd (
        .a(a), .b(ma_b), .c(ma_c), .neg_prod(neg_prod), .neg_c(neg_c),
        .sign(ma_sign), .cancel(ma_cancel), .exp(ma_exp), .mag(ma_mag), .mag_c(ma_mag_c),
        .borrow(ma_borrow), .sticky(ma_sticky), .is_nan(ma_nan), .is_inf(ma_inf), .nv(ma_nv)
    );

    // ---- División
    wire        dv_sign, dv_sticky, dv_nan, dv_inf, dv_nv, dv_dz;
    wire [9:0]  dv_exp;
    wire [50:19] dv_mag;
    fpu_div u_div (
        .a(a), .b(b), .man_a(div_a), .man_b(div_b), .quotient(div_quotient), .inexact(div_inexact),
        .sign(dv_sign), .exp(dv_exp), .mag(dv_mag), .sticky(dv_sticky),
        .is_nan(dv_nan), .is_inf(dv_inf), .nv(dv_nv), .dz(dv_dz)
    );

    // ---- Raíz
    wire        sq_sign, sq_sticky, sq_nan, sq_inf, sq_nv;
    wire [9:0]  sq_exp;
    wire [50:26] sq_mag;
    fpu_sqrt u_sqrt (
        .clk(clk), .core_enable(core_enable), .step(step), .a(a),
        .sign(sq_sign), .exp(sq_exp), .mag(sq_mag), .sticky(sq_sticky),
        .is_nan(sq_nan), .is_inf(sq_inf), .nv(sq_nv)
    );

    // ---- Entero a flotante: el entero sin signo entra en el mismo lugar que el producto
    wire        in_neg = ~fn[0] & a[31];
    wire [31:0] in_abs = in_neg ? -a : a;

    // ---- Registro entre el valor exacto y el redondeo
    reg         sign, cancel, ma_rest, is_nan, is_inf, nv, dz, borrow;
    reg  [9:0]  exp;
    reg  [76:0] mag, mag_c;
    always @(posedge clk) if (core_enable) begin
        mag_c  <= ma_mag_c;
        borrow <= ma_borrow;
        case (op)
            `FP_DIV: begin
                {sign, cancel, ma_rest, is_nan, is_inf, nv, dz} <=
                    {dv_sign, 2'b00, dv_nan, dv_inf, dv_nv, dv_dz};
                exp <= dv_exp;
                mag <= {26'd0, dv_mag, 19'd0};
            end
            `FP_SQRT: begin
                {sign, cancel, ma_rest, is_nan, is_inf, nv, dz} <=
                    {sq_sign, 2'b00, sq_nan, sq_inf, sq_nv, 1'b0};
                exp <= sq_exp;
                mag <= {26'd0, sq_mag, 26'd0};
            end
            `FP_FROM_INT: begin
                {sign, cancel, ma_rest, is_nan, is_inf, nv, dz} <= {in_neg, 6'd0};
                exp <= 10'd184;                            // 158 (2^31) + 26 lugares
                mag <= {26'd0, in_abs, 19'd0};
            end
            default: begin
                {sign, cancel, ma_rest, is_nan, is_inf, nv, dz} <=
                    {ma_sign, ma_cancel, ma_sticky, ma_nan, ma_inf, ma_nv, 1'b0};
                exp <= ma_exp;
                mag <= ma_mag;
            end
        endcase
    end

    // El residuo de la división y el de la raíz ya están en sus propios registros
    wire sticky = ma_rest | ((op == `FP_DIV) & dv_sticky) | ((op == `FP_SQRT) & sq_sticky);

    wire [31:0] rnd_result;
    wire [4:0]  rnd_flags;
    fpu_round u_round (
        .sign(sign ^ (borrow & ~is_inf)), .cancel(cancel), .exp(exp), .mag(borrow ? mag_c : mag), .sticky(sticky),
        .is_nan(is_nan), .is_inf(is_inf), .nv(nv), .dz(dz), .rm(rm),
        .result(rnd_result), .flags(rnd_flags)
    );

    // ---- Lo que sale en un ciclo
    wire [31:0] cmp_result, int_result;
    wire        cmp_nv, int_nv, int_nx;
    fpu_compare u_compare (.a(a), .b(b), .op(op), .fn(fn), .result(cmp_result), .nv(cmp_nv));
    fpu_to_int  u_to_int  (.a(a), .is_unsigned(fn[0]), .rm(rm),
                           .result(int_result), .nv(int_nv), .nx(int_nx));

    always @(*) begin
        case (op)
            `FP_TO_INT: begin
                result = int_result;
                flags  = {int_nv, 3'b000, int_nx};
            end
            `FP_SGNJ, `FP_MINMAX, `FP_CMP, `FP_CLASS: begin
                result = cmp_result;
                flags  = {cmp_nv, 4'b0000};
            end
            default: begin
                result = rnd_result;
                flags  = rnd_flags;
            end
        endcase
    end
endmodule
