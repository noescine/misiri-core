`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// siete_segmentos: seis dígitos de ánodo común que comparten sus ocho segmentos. Prende uno a la
// vez, CICLOS ciclos cada uno, y el ojo ve los seis. Muestra `valor` en hexadecimal: los bits
// 3:0 en el dígito de la derecha, y el bit 24+k prende el punto del dígito k (contando desde la
// derecha). Hasta la primera escritura después del reset muestra guiones: así se ve que la FPGA
// está configurada y el reloj corre aunque el programa no haya llegado a escribir.
// Segmentos y dígitos se prenden con 0: seg_n[0] es A ... seg_n[6] es G y seg_n[7] el punto.
// -----------------------------------------------------------------------------
module siete_segmentos #(
    parameter CICLOS = 50000                  // 1 ms por dígito a 50 MHz: el display completo, a 167 Hz
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        escribir,
    input  wire [29:0] dato,
    output reg  [29:0] valor,
    output reg  [7:0]  seg_n,
    output reg  [5:0]  sel_n
);
    localparam [7:0] GUION = 8'b1011_1111;    // Solo G

    // La tabla del boceto Vizual_32b: {a, b, c, d, e, f, g}, con 0 prende
    function [6:0] abcdefg;
        input [3:0] h;
        case (h)
            4'h0: abcdefg = 7'b0000001;  4'h1: abcdefg = 7'b1001111;
            4'h2: abcdefg = 7'b0010010;  4'h3: abcdefg = 7'b0000110;
            4'h4: abcdefg = 7'b1001100;  4'h5: abcdefg = 7'b0100100;
            4'h6: abcdefg = 7'b0100000;  4'h7: abcdefg = 7'b0001111;
            4'h8: abcdefg = 7'b0000000;  4'h9: abcdefg = 7'b0000100;
            4'hA: abcdefg = 7'b0001000;  4'hB: abcdefg = 7'b1100000;
            4'hC: abcdefg = 7'b0110001;  4'hD: abcdefg = 7'b1000010;
            4'hE: abcdefg = 7'b0110000;  default: abcdefg = 7'b0111000;
        endcase
    endfunction

    reg  [$clog2(CICLOS)-1:0] cuenta;
    reg  [2:0]                digito;
    reg                       escrito;
    wire [6:0]                t = abcdefg(valor[digito*4 +: 4]);

    always @(posedge clk) begin
        if (!rst_n) begin
            valor   <= 30'd0;
            escrito <= 1'b0;
            cuenta  <= 0;
            digito  <= 3'd0;
            seg_n   <= GUION;
            sel_n   <= 6'b111110;
        end else begin
            if (escribir) begin
                valor   <= dato;
                escrito <= 1'b1;
            end
            if (cuenta == CICLOS - 1) begin
                cuenta <= 0;
                digito <= (digito == 3'd5) ? 3'd0 : digito + 3'd1;
            end else begin
                cuenta <= cuenta + 1'b1;
            end
            sel_n <= ~(6'd1 << digito);
            seg_n <= escrito ? {~valor[24 + digito], t[0], t[1], t[2], t[3], t[4], t[5], t[6]} : GUION;
        end
    end
endmodule
