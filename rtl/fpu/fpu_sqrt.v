`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// fpu_sqrt: raíz cuadrada. Siempre tarda lo mismo.
//
// Es la raíz a mano, en binario: se bajan dos bits del radicando y se resta (raíz, 01); si
// cabe, el siguiente bit de la raíz es 1. Si no cabe no se deshace la resta: el residuo queda
// negativo y el paso siguiente suma (raíz, 11), que da lo mismo.
// Ciclo 0: normaliza y saca el primer bit, que siempre es 1. Ciclos 1 a 4: 6 bits cada uno.
// -----------------------------------------------------------------------------
module fpu_sqrt (
    input  wire        clk,
    input  wire        core_enable,
    input  wire [2:0]  step,
    input  wire [31:0] a,

    output wire        sign,
    output wire [9:0]  exp,
    output wire [50:26] mag,           // Lugar de la raíz en la casilla. Listo al terminar el ciclo 4
    output wire        sticky,         // Durante el ciclo 5: sobró residuo
    output wire        is_nan,
    output wire        is_inf,
    output wire        nv
);
    wire        ia, na, xa;
    wire [7:0]  ea;
    wire [23:0] ma, man;
    wire signed [9:0] ea_n;
    fpu_unpack u_a (.x(a), .sign(sign), .exp(ea), .man(ma), .is_inf(ia), .is_nan(na), .is_snan(xa));
    wire za = ~|ma;
    fpu_normalize u_norm (.exp(ea), .man(ma), .exp_n(ea_n), .man_n(man));

    // Con exponente impar (ya sin el 127) el radicando se duplica para que la mitad sea entera
    wire        odd = ~ea_n[0];
    wire [25:0] radicand = odd ? {man, 2'b00} : {1'b0, man, 1'b0};

    reg [23:0] rad;                    // Bits del radicando que faltan por bajar
    reg [27:0] rem;                    // Con signo
    reg [24:0] root;

    wire [27:0] r [0:6];
    wire [24:0] q [0:6];
    wire [23:0] d [0:6];
    assign r[0] = rem;
    assign q[0] = root;
    assign d[0] = rad;
    genvar i;
    generate
        for (i = 0; i < 6; i = i + 1) begin : g_stage
            wire resta = ~r[i][27];
            assign r[i+1] = {r[i][25:0], d[i][23:22]} + {resta, q[i] ^ {25{resta}}, 2'b11};
            assign q[i+1] = {q[i][23:0], ~r[i+1][27]};
            assign d[i+1] = {d[i][21:0], 2'b00};
        end
    endgenerate

    always @(posedge clk) if (core_enable) begin
        if (step == 3'd0) begin
            rem  <= {26'd0, radicand[25:24]} - 28'd1;
            root <= 25'd1;
            rad  <= radicand[23:0];
        end else begin
            rem  <= r[6];
            root <= q[6];
            rad  <= d[6];
        end
    end

    // El bit entero de la raíz va en el bit 50 de la casilla, 26 lugares abajo del 76
    wire signed [10:0] exp_r = ((ea_n + 11'sd127) >>> 1) + 11'sd26;
    assign exp    = exp_r[9:0];
    assign mag    = q[6] & {25{~za}};
    wire [27:0] rest = rem + ({2'd0, root, 1'b1} & {28{rem[27]}});
    assign sticky = (|rest) & ~za;

    assign nv     = xa | (sign & ~za & ~na);
    assign is_nan = nv | na;
    assign is_inf = ia;
endmodule
