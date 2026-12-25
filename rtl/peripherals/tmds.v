`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// tmds: codifica un canal de HDMI (DVI 1.0, 3.2.2): un byte por ciclo cuando de está en 1, uno
// de los cuatro símbolos de control, o el que le den ya hecho. El símbolo sale un ciclo después; su
// bit 0 se transmite primero.
// - Primero el byte se vuelve 9 bits con XOR o XNOR encadenados, lo que deje menos cambios; el bit
//   8 dice cuál fue.
// - Después se invierten o no los ocho bits bajos (el bit 9 lo dice) para que la cuenta de unos
//   menos ceros de lo transmitido, `cuenta`, vuelva hacia 0. Nunca pasa de ±8. Lo que no es dato la
//   pone en 0.
// -----------------------------------------------------------------------------
module tmds (
    input  wire       clk,
    input  wire       rst_n,
    input  wire       de,                // 1: dato; 0: control
    input  wire [7:0] dato,
    input  wire [1:0] control,           // En el canal 0, {vsync, hsync}
    input  wire       especial,          // Con de en 0: en vez de control, el símbolo otro
    input  wire [9:0] otro,
    output reg  [9:0] simbolo
);
    wire [3:0] unos = dato[0] + dato[1] + dato[2] + dato[3] + dato[4] + dato[5] + dato[6] + dato[7];
    wire       con_xnor = unos > 4'd4 || (unos == 4'd4 && !dato[0]);

    wire [8:0] q;
    assign q[0] = dato[0];
    genvar i;
    generate
        for (i = 1; i < 8; i = i + 1) begin : cadena
            assign q[i] = con_xnor ? ~(q[i - 1] ^ dato[i]) : q[i - 1] ^ dato[i];
        end
    endgenerate
    assign q[8] = ~con_xnor;

    wire [3:0]        unos_q = q[0] + q[1] + q[2] + q[3] + q[4] + q[5] + q[6] + q[7];
    wire signed [5:0] dif = {1'b0, unos_q, 1'b0} - 6'd8;      // Unos menos ceros de q[7:0]
    reg  signed [5:0] cuenta;
    wire              invertir = (cuenta == 0 || dif == 0) ? ~q[8] : (cuenta > 0) == (dif > 0);

    always @(posedge clk) begin
        if (!rst_n || !de) begin
            cuenta <= 6'd0;
            case (control)
                2'b00:   simbolo <= 10'b1101010100;
                2'b01:   simbolo <= 10'b0010101011;
                2'b10:   simbolo <= 10'b0101010100;
                default: simbolo <= 10'b1010101011;
            endcase
            if (especial) simbolo <= otro;
        end else begin
            simbolo <= {invertir, q[8], invertir ? ~q[7:0] : q[7:0]};
            cuenta  <= invertir ? cuenta - dif + {q[8], 1'b0} : cuenta + dif - {~q[8], 1'b0};
        end
    end
endmodule
