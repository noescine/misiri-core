`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Laboratorio 2. De un número a los siete segmentos que lo dibujan (capítulo 4)
//
//        a          seg[0] = a   seg[4] = e
//      f   b        seg[1] = b   seg[5] = f
//        g          seg[2] = c   seg[6] = g
//      e   c        seg[3] = d
//        d
//
// Del 0 al 9, su dígito; con 14, una E de error; con 10, apagado. Los demás no se usan. Prueba: python3 probar.py 2
// -----------------------------------------------------------------------------
module siete (
    input  wire [3:0] n,
    output reg  [6:0] seg
);
    always @(*) begin
        case (n)
            4'd0:    seg = 7'b0111111;     // Todos menos g
            // AQUÍ VAN LOS DEMÁS
            default: seg = 7'b0000000;
        endcase
    end
endmodule
