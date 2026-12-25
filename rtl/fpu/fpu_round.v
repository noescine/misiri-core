`timescale 1ns / 1ps
`include "../common/instructions.v"
// -----------------------------------------------------------------------------
// fpu_round: última etapa de todo lo que redondea. Recorre el resultado hasta que su
// primer 1 queda arriba, lo recorta a 24 bits y lo empaca con su exponente.
//
// Si el exponente llega antes al mínimo, deja de recorrer: es un subnormal.
// -----------------------------------------------------------------------------
module fpu_round (
    input  wire        sign,
    input  wire        cancel,
    input  wire [9:0]  exp,            // Exponente que corresponde al bit 76; al menos 1
    input  wire [76:0] mag,
    input  wire        sticky,
    input  wire        is_nan,
    input  wire        is_inf,
    input  wire        nv,
    input  wire        dz,
    input  wire [2:0]  rm,
    output wire [31:0] result,
    output wire [4:0]  flags           // NV, DZ, OF, UF, NX
);
    // ---- Normalizar
    wire [6:0] zeros;
    lzc #(.GROUPS(5)) u_lzc (.x({mag, 3'b111}), .count(zeros));

    wire [9:0]  room  = exp - 10'd1;
    wire        tight = ({3'd0, zeros} > room);
    wire [6:0]  shift = tight ? room[6:0] : zeros;
    wire [76:0] m     = mag << {shift[6:4], 4'd0};     // De 16 en 16, y luego lo que falte
    wire [76:0] n     = m << shift[3:0];
    wire [9:0]  exp_n = n[76] ? exp - {3'd0, shift} : 10'd0;

    // ---- Redondear: g es el primer bit que se pierde, r el siguiente y s los demás
    wire g = n[52];
    wire r = n[51];
    wire s = (|n[50:36]) | (|m[35:0]) | sticky;        // Los de m no se salen de aquí al recorrerlos
    wire inexact = g | r | s;
    reg  up;                           // Sumar 1 al último bit que queda
    reg  up_next;                      // Lo mismo, si quedara un bit más
    always @(*) begin
        case (rm)
            `RM_RTZ: begin up = 1'b0;                up_next = 1'b0;            end
            `RM_RDN: begin up = sign & inexact;      up_next = sign & (r | s);  end
            `RM_RUP: begin up = ~sign & inexact;     up_next = ~sign & (r | s); end
            `RM_RMM: begin up = g;                   up_next = r;               end
            default: begin up = g & (r | s | n[53]); up_next = r;               end
        endcase
    end
    // La suma se hace antes de saber si toca. El acarreo pasa solo de la fracción al exponente, y si
    // con él ya no cabe queda justo el infinito
    wire [32:0] down = {exp_n, n[75:53]};
    wire [32:0] next = down + 33'd1;

    wire big      = (exp_n >= 10'd255);
    wire overflow = big | (up & (&next[30:23]));
    wire to_inf   = (rm == `RM_RNE) | (rm == `RM_RMM) | (rm == `RM_RDN & sign) | (rm == `RM_RUP & ~sign);
    // RISC-V decide si es subnormal después de redondear, como si el exponente no tuviera mínimo
    wire underflow = inexact & ~n[76] & ~((&n[75:52]) & up_next);

    wire exact_zero = ~(|mag) & ~sticky;
    wire zero_sign  = cancel ? (rm == `RM_RDN) : sign;

    wire        special = is_nan | is_inf | exact_zero | big;
    wire [31:0] fixed   = is_nan     ? 32'h7FC0_0000 :
                          is_inf     ? {sign, 8'hFF, 23'd0} :
                          exact_zero ? {zero_sign, 31'd0} :
                          to_inf     ? {sign, 8'hFF, 23'd0} :
                          {sign, 8'hFE, {23{1'b1}}};
    assign result = special ? fixed : {sign, up ? next[30:0] : down[30:0]};
    assign flags  = (is_nan | is_inf) ? {nv, dz, 3'b000} :
                    {2'b00, overflow, underflow, inexact | overflow};
endmodule
