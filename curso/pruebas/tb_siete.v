`timescale 1ns / 1ps
// Prueba 2: dibuja los diez dígitos y la E como se verían en el display, y dice cuáles no son
module tb_siete;
    reg  [3:0] n;
    wire [6:0] seg;                        // {g, f, e, d, c, b, a}
    siete u (.n(n), .seg(seg));

    reg [6:0] debe [0:15];
    integer k, linea, errores = 0;
    reg [6:0] s;

    initial begin
        debe[0] = 7'b0111111; debe[1] = 7'b0000110; debe[2] = 7'b1011011; debe[3]  = 7'b1001111;
        debe[4] = 7'b1100110; debe[5] = 7'b1101101; debe[6] = 7'b1111101; debe[7]  = 7'b0000111;
        debe[8] = 7'b1111111; debe[9] = 7'b1101111; debe[14] = 7'b1111001; debe[10] = 7'b0000000;
        for (linea = 0; linea < 3; linea = linea + 1) begin
            for (k = 0; k < 11; k = k + 1) begin
                n = (k == 10) ? 14 : k; #10; s = seg;
                case (linea)
                    0: $write("  %s ",   s[0] === 1 ? "_" : " ");
                    1: $write(" %s%s%s", s[5] === 1 ? "|" : " ", s[6] === 1 ? "_" : " ", s[1] === 1 ? "|" : " ");
                    2: $write(" %s%s%s", s[4] === 1 ? "|" : " ", s[3] === 1 ? "_" : " ", s[2] === 1 ? "|" : " ");
                endcase
            end
            $display("");
        end
        for (k = 0; k < 15; k = k + 1) if (k <= 10 || k == 14) begin
            n = k; #10;
            if (seg !== debe[k]) begin
                errores = errores + 1;
                $display("n = %0d: gfedcba = %b, y debe ser %b", k, seg, debe[k]);
            end
        end
        if (errores == 0) $display("APROBADO"); else $display("FALTA: %0d de 12 mal", errores);
        $finish(0);
    end
endmodule
