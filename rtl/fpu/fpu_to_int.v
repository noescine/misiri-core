`timescale 1ns / 1ps
`include "../common/instructions.v"
// -----------------------------------------------------------------------------
// fpu_to_int: FCVT.W.S y FCVT.WU.S. Si el valor no cabe en 32 bits, entrega el entero
// más cercano que sí cabe y marca la operación como inválida.
// -----------------------------------------------------------------------------
module fpu_to_int (
    input  wire [31:0] a,
    input  wire        is_unsigned,
    input  wire [2:0]  rm,
    output wire [31:0] result,
    output wire        nv,
    output wire        nx
);
    wire        sign   = a[31];
    wire [7:0]  exp    = a[30:23];
    wire [23:0] man    = {|exp, a[22:0]};
    wire        is_nan = (&exp) & (|a[22:0]);

    // La mantisa arranca con su primer bit valiendo 2^31 (exponente 158) y baja a su lugar.
    // Con 33 lugares ya solo importa si era distinta de 0
    wire        too_big = (exp > 8'd158);
    wire [7:0]  places  = 8'd158 - exp;
    wire [5:0]  shift   = (places > 8'd33) ? 6'd33 : places[5:0];
    wire [64:0] fixed   = {man, 41'd0} >> shift;

    wire g = fixed[32];
    wire s = |fixed[31:0];
    reg  up;
    always @(*) begin
        case (rm)
            `RM_RTZ: up = 1'b0;
            `RM_RDN: up = sign & (g | s);
            `RM_RUP: up = ~sign & (g | s);
            `RM_RMM: up = g;
            default: up = g & (s | fixed[33]);
        endcase
    end
    wire negative = sign & ~is_nan;    // NaN se trata como un positivo enorme

    // Al negativo se le voltean los bits y se le suma 1, junto con el del redondeo
    wire [31:0] value = (fixed[64:33] ^ {32{negative}}) + {31'd0, up ^ negative};

    // Un número con fracción es menor que 2^24: redondearlo no lo saca de rango, salvo de -0.5 a -1
    // cuando se pide sin signo
    wire overflow = is_unsigned ? negative & ((exp >= 8'd127) | up)
                                : (exp == 8'd158) & ~(negative & ~|a[22:0]);
    assign nv = too_big | overflow;
    assign nx = ~nv & (g | s);

    wire [31:0] limit = is_unsigned ? (negative ? 32'd0 : 32'hFFFF_FFFF)
                                    : (negative ? 32'h8000_0000 : 32'h7FFF_FFFF);
    assign result = nv ? limit : value;
endmodule
