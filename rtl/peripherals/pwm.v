`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// pwm: un temporizador de 16 bits que además saca un pulso de ancho variable.
//
// La cuenta sube uno cada preescala + 1 ciclos, de 0 a periodo - 1, y vuelve a empezar; en cada vuelta sube
// irq, que baja con ack. salida vale 1 mientras la cuenta es menor que compara: 0 la deja siempre en 0, y
// periodo o más, siempre en 1.
// - Un compara nuevo entra con el periodo siguiente: ningún pulso sale a medias.
// - Escribir preescala o periodo empieza la cuenta desde 0, ya con el compara nuevo. Periodo 0: detenido.
// -----------------------------------------------------------------------------
module pwm (
    input  wire        clk,
    input  wire        rst_n,
    input  wire        escribir,
    input  wire [1:0]  cual,           // 0: preescala; 1: periodo; 2: compara; 3: la cuenta, que solo se lee
    input  wire [15:0] dato,
    output wire [15:0] leido,
    output reg         salida,
    output reg         irq,
    input  wire        ack
);
    reg  [15:0] preescala, periodo, compara, cuenta;
    reg  [15:0] activa;                // El compara de este periodo
    reg  [15:0] divide;                // Ciclos que lleva este paso
    wire        anda    = |periodo;
    wire        paso    = divide == preescala;
    wire [15:0] sigue   = cuenta + 16'd1;
    wire        vuelta  = anda & paso & (sigue == periodo);
    wire        empieza = escribir & ~cual[1];

    assign leido = cual[1] ? (cual[0] ? cuenta : compara) : (cual[0] ? periodo : preescala);

    always @(posedge clk) begin
        if (!rst_n) begin
            preescala <= 16'd0;
            periodo   <= 16'd0;
            compara   <= 16'd0;
            activa    <= 16'd0;
            cuenta    <= 16'd0;
            divide    <= 16'd0;
            salida    <= 1'b0;
            irq       <= 1'b0;
        end else begin
            if (escribir & (cual == 2'd0)) preescala <= dato;
            if (escribir & (cual == 2'd1)) periodo   <= dato;
            if (escribir & (cual == 2'd2)) compara   <= dato;
            if (empieza | (anda & paso)) divide <= 16'd0;
            else if (anda)               divide <= divide + 16'd1;
            if (empieza | vuelta)  cuenta <= 16'd0;
            else if (anda & paso)  cuenta <= sigue;
            if (empieza | vuelta)  activa <= compara;
            salida <= anda & (cuenta < activa);
            irq    <= ~empieza & (vuelta | (irq & ~ack));
        end
    end
endmodule
