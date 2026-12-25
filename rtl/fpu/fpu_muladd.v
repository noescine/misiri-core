`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// fpu_muladd: (a x b) + c exacto, sin redondear. De aquí salen sumas, restas,
// multiplicaciones y las cuatro instrucciones de multiplicar y sumar.
//
// Trabaja en una casilla de 77 bits donde caben las dos partes completas:
//
//   bit 76       53 52 51 50                      3 2   0
//       [ c (24)   ][ 0 0 ][    a x b (48)         ][ 000 ]
//
// El producto no se mueve; c empieza arriba y se recorre a la derecha lo que digan los
// exponentes. Lo que se sale por la derecha se resume en un bit, sticky.
// -----------------------------------------------------------------------------
module fpu_muladd (
    input  wire [31:0] a,
    input  wire [31:0] b,
    input  wire [31:0] c,
    input  wire        neg_prod,       // Cambiar el signo del producto
    input  wire        neg_c,          // Cambiar el signo de c

    output wire        sign,           // El del producto; si el resultado es mag_c, es el contrario
    output wire        cancel,         // Los signos son opuestos: un 0 exacto depende del redondeo
    output wire [9:0]  exp,            // Exponente que corresponde al bit 76
    output wire [76:0] mag,            // a x b + c, o lo que le sobra a a x b si se restan
    output wire [76:0] mag_c,          // Lo que le sobra a c
    output wire        borrow,         // Se restan y c es mayor: el resultado es mag_c
    output wire        sticky,
    output wire        is_nan,
    output wire        is_inf,
    output wire        nv              // Operación inválida
);
    wire        sa, sb, sc0, ia, ib, ic, na, nb, nc, xa, xb, xc;
    wire [7:0]  ea, eb, ec;
    wire [23:0] ma, mb, mc;
    fpu_unpack u_a (.x(a), .sign(sa),  .exp(ea), .man(ma), .is_inf(ia), .is_nan(na), .is_snan(xa));
    fpu_unpack u_b (.x(b), .sign(sb),  .exp(eb), .man(mb), .is_inf(ib), .is_nan(nb), .is_snan(xb));
    fpu_unpack u_c (.x(c), .sign(sc0), .exp(ec), .man(mc), .is_inf(ic), .is_nan(nc), .is_snan(xc));

    wire za = ~|ma;
    wire zb = ~|mb;

    wire sp = sa ^ sb ^ neg_prod;
    wire sc = sc0 ^ neg_c;
    assign cancel = sp ^ sc;

    // ---- Cuánto recorrer c. Si el producto es 0 o mucho menor que c, c se queda arriba y
    //      manda su exponente
    wire signed [10:0] exp_prod = $signed({3'd0, ea}) + $signed({3'd0, eb}) - 11'sd100;
    wire signed [10:0] distance = $signed({3'd0, ea}) + $signed({3'd0, eb}) - $signed({3'd0, ec}) - 11'sd100;
    wire        c_leads = distance[10] | za | zb;
    wire [6:0]  shift   = c_leads ? 7'd0 : (distance > 11'sd77) ? 7'd77 : distance[6:0];
    assign exp = c_leads ? {2'd0, ec} : exp_prod[9:0];

    wire [100:0] c_wide = {mc, 77'd0} >> shift;
    wire [76:0]  c_box  = c_wide[100:24];
    assign sticky = |c_wide[23:0];

    // ---- Producto y suma. Al restar se calculan p - c y c - p a la vez: la positiva es la buena.
    //      sticky entra como un bit más abajo: lo que falta de c también se resta
    wire [47:0] product = ma * mb;
    wire [76:0] p_box   = {26'd0, product, 3'd0};
    wire [78:0] p_c = {1'b0, p_box, 1'b0} + ({1'b0, c_box, sticky} ^ {79{cancel}}) + {78'd0, cancel};
    assign mag    = p_c[77:1];
    assign mag_c  = c_box - p_box;
    assign borrow = p_c[78];

    // ---- Casos especiales
    wire inf_x_0 = (ia & zb) | (za & ib);
    wire p_inf   = (ia | ib) & ~na & ~nb & ~inf_x_0;
    assign nv     = xa | xb | xc | inf_x_0 | (p_inf & ic & cancel);
    assign is_nan = nv | na | nb | nc;
    assign is_inf = p_inf | ic;
    assign sign   = (is_inf & ~p_inf) ? sc : sp;
endmodule
