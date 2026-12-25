`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// perifericos: los pines de propósito general, dos temporizadores con PWM, el sonido y el I2C, en 16 palabras
// del bus externo de la placa (0x2000_0040 a 0x2000_007C). Contesta en el mismo ciclo; solo hace esperar a
// quien escribe en la cola de sonido llena.
//
//   0  salida      Lo que sale por cada pin: el puerto A en 15:0 y el B en 31:16. Con sw, sh o sb
//   1  dirección   1: el pin es de salida. Con sw, sh o sb
//   2  entrada     Lo que hay en cada pin, sea de entrada o de salida, dos ciclos después
//   3  función     Bits 3:0: el pin A0 saca el PWM 1; A1, el PWM 2; A2 y A3, el sonido izquierdo y derecho
//   4 a 7, 8 a 11  Los temporizadores 1 y 2: preescala, periodo, compara y cuenta (ver pwm)
//  12  sonido      Escribir mete una muestra; leer da cuántas caben (ver sonido)
//  14  i2c         Escribir da una orden; leer da ocupado (bit 9), que nadie contestó (bit 8) y el byte (ver i2c)
//  15  modo        Bits 1:0, qué líneas; bit 2, rápido
// Menos los tres primeros, se escriben con sw. irq: 0 y 1, los temporizadores; 2, el sonido.
// -----------------------------------------------------------------------------
module perifericos #(
    parameter FRECUENCIA = 60000000    // La de clk, en Hz
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        pedir,
    input  wire [3:0]  indice,
    input  wire [3:0]  bytes,          // 0: es una lectura
    input  wire [31:0] dato,
    output reg  [31:0] leido,
    output wire        espera,
    output wire [2:0]  irq,
    input  wire [2:0]  ack,

    input  wire [31:0] pines,
    output wire [31:0] salen,
    output wire [31:0] son_salida,
    output wire [31:0] muestra,        // La que suena, para HDMI (ver sonido)
    output wire        cambia,
    input  wire [2:0]  scl,
    input  wire [2:0]  sda,
    output wire [2:0]  baja_scl,
    output wire [2:0]  baja_sda
);
    wire        escribir = pedir & (&bytes);
    reg  [31:0] salida, direccion;
    reg  [3:0]  funcion;
    (* ASYNC_REG = "TRUE" *) reg [31:0] entrada_1, entrada;
    integer j;
    always @(posedge clk) begin
        entrada_1 <= pines;
        entrada   <= entrada_1;
        if (!rst_n) begin
            salida    <= 32'd0;
            direccion <= 32'd0;
            funcion   <= 4'd0;
        end else begin
            for (j = 0; j < 4; j = j + 1) begin
                if (pedir & bytes[j] & (indice == 4'd0)) salida[8*j +: 8]    <= dato[8*j +: 8];
                if (pedir & bytes[j] & (indice == 4'd1)) direccion[8*j +: 8] <= dato[8*j +: 8];
            end
            if (escribir & (indice == 4'd3)) funcion <= dato[3:0];
        end
    end

    wire        pwm_1, pwm_2, izquierda, derecha;
    wire [15:0] leido_1, leido_2;
    pwm u_pwm_1 (
        .clk (clk), .rst_n (rst_n), .escribir (escribir & (indice[3:2] == 2'd1)), .cual (indice[1:0]), .dato (dato[15:0]),
        .leido (leido_1), .salida (pwm_1), .irq (irq[0]), .ack (ack[0])
    );
    pwm u_pwm_2 (
        .clk (clk), .rst_n (rst_n), .escribir (escribir & (indice[3:2] == 2'd2)), .cual (indice[1:0]), .dato (dato[15:0]),
        .leido (leido_2), .salida (pwm_2), .irq (irq[1]), .ack (ack[1])
    );

    wire        llena;
    wire [8:0]  libres;
    wire        a_sonido = escribir & (indice == 4'd12);
    assign espera = a_sonido & llena;
    sonido #(.PASO(FRECUENCIA / 48000)) u_sonido (
        .clk (clk), .rst_n (rst_n), .escribir (a_sonido), .dato (dato), .llena (llena), .libres (libres),
        .izquierda (izquierda), .derecha (derecha), .muestra (muestra), .cambia (cambia), .irq (irq[2]), .ack (ack[2])
    );

    wire [2:0]  modo;
    wire        ocupado, sin_ack;
    wire [7:0]  recibido;
    i2c #(.LENTO((FRECUENCIA + 399999) / 400000), .RAPIDO((FRECUENCIA + 1499999) / 1500000)) u_i2c (
        .clk (clk), .rst_n (rst_n), .ordenar (escribir & (indice == 4'd14)), .orden (dato[11:0]),
        .poner_modo (escribir & (indice == 4'd15)), .modo_nuevo (dato[2:0]), .modo (modo),
        .ocupado (ocupado), .sin_ack (sin_ack), .recibido (recibido),
        .scl (scl), .sda (sda), .baja_scl (baja_scl), .baja_sda (baja_sda)
    );

    // Un pin con función es de salida, diga lo que diga su dirección
    assign salen      = {salida[31:4], (funcion & {derecha, izquierda, pwm_2, pwm_1}) | (~funcion & salida[3:0])};
    assign son_salida = {direccion[31:4], direccion[3:0] | funcion};

    always @(*) begin
        case (indice)
            4'd0:    leido = salida;
            4'd1:    leido = direccion;
            4'd2:    leido = entrada;
            4'd3:    leido = {28'd0, funcion};
            4'd4, 4'd5, 4'd6, 4'd7:   leido = {16'd0, leido_1};
            4'd8, 4'd9, 4'd10, 4'd11: leido = {16'd0, leido_2};
            4'd12:   leido = {23'd0, libres};
            4'd14:   leido = {22'd0, ocupado, sin_ack, recibido};
            4'd15:   leido = {29'd0, modo};
            default: leido = 32'd0;
        endcase
    end
endmodule
