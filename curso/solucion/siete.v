`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// siete: de un número a los siete segmentos que lo dibujan.
//
//        a          seg[0] = a   seg[4] = e
//      f   b        seg[1] = b   seg[5] = f
//        g          seg[2] = c   seg[6] = g
//      e   c        seg[3] = d
//        d
// -----------------------------------------------------------------------------
module siete (
    input  wire [3:0] n,
    output reg  [6:0] seg
);
    always @(*) begin
        case (n)
            4'd0:    seg = 7'b0111111;
            4'd1:    seg = 7'b0000110;
            4'd2:    seg = 7'b1011011;
            4'd3:    seg = 7'b1001111;
            4'd4:    seg = 7'b1100110;
            4'd5:    seg = 7'b1101101;
            4'd6:    seg = 7'b1111101;
            4'd7:    seg = 7'b0000111;
            4'd8:    seg = 7'b1111111;
            4'd9:    seg = 7'b1101111;
            4'd14:   seg = 7'b1111001;     // E, de error
            default: seg = 7'b0000000;
        endcase
    end
endmodule
