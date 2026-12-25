`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// paquetes: lo que HDMI manda entre renglón y renglón: el sonido y lo que el monitor necesita para tocarlo.
// Cada paquete son 32 ciclos: una cabeza de 32 bits, uno por ciclo, y cuatro grupos de 64, dos por ciclo; los
// últimos 8 bits de cada uno revisan los demás. Aquí solo el primer grupo lleva algo; los otros tres van en 0
// o son iguales a él (copiar).
// - Un ciclo antes de cada paquete, elige: una muestra, si hay; si no, lo que falte de estos tres; o uno vacío.
// - Una muestra son sus dos canales de 16 bits, en los 16 altos de los 24 que caben. Van en bloques de 192, que
//   dicen además, de un bit por muestra, que la copia es libre, los 48 kHz y los 16 bits (IEC 60958).
// - El reloj: cada 48 muestras, los ciclos que pasaron (CTS). Con eso y N, 6144, el monitor saca
//   128 × 48,000 = píxel × N / CTS: toca justo tan rápido como la cola de sonido, sin saber de dónde salen los relojes.
// - Una vez por cuadro, qué imagen es (RGB de 0 a 255 y 16:9) y qué sonido (dos canales).
// - La muestra llega de otro reloj: cambia se voltea con cada una, y ahí se queda quieta 1,125 de sus ciclos.
// -----------------------------------------------------------------------------
module paquetes (
    input  wire        clk,               // El de píxel
    input  wire        rst_n,
    input  wire [31:0] muestra,           // {derecho, izquierdo}
    input  wire        cambia,
    input  wire        cuadro,            // Un ciclo por cuadro
    input  wire        elige,             // El ciclo que sigue es el primero de un paquete
    output wire        cabeza,
    output wire [1:0]  cuerpo,
    output reg         copiar
);
    // Llegan 1.4 por renglón, y en cada uno caben dos paquetes: nunca esperan más de tres
    (* ASYNC_REG = "TRUE" *) reg [1:0] visto;
    reg         antes;
    wire        llega = visto[1] != antes;
    reg  [31:0] cola [0:3];
    reg  [1:0]  pone, saca;
    wire        hay = pone != saca;
    wire [31:0] m = cola[saca];
    reg  [7:0]  lugar;                    // Del bloque de 192
    wire        estado = lugar == 8'd2 || lugar == 8'd25 || lugar == 8'd33;

    reg  [5:0]  cuantas;                  // De 48
    wire        toca = llega & (cuantas == 6'd47);
    reg  [16:0] ciclos, cts;
    reg         medido;                   // ciclos ya cuenta desde una muestra, y no desde el reset
    reg  [2:0]  falta;                    // {el sonido, la imagen, el reloj}
    wire [2:0]  va = hay ? 3'b000 : falta[0] ? 3'b001 : falta[1] ? 3'b010 : falta & 3'b100;

    // Lo que sale, el bit 0 primero, y la revisión de lo que ya salió (BCH, x^8 + x^7 + x^6 + 1), que sale al final
    function [7:0] paso(input [7:0] r, input d);
        paso = {1'b0, r[7:1]} ^ ((r[0] ^ d) ? 8'h83 : 8'h00);
    endfunction
    reg  [4:0]  bit_;
    reg  [23:0] cab;
    reg  [55:0] cue;
    reg  [7:0]  rev_a, rev_b;
    wire [7:0]  medio = paso(rev_b, cuerpo[0]);
    assign cabeza    = &bit_[4:3] ? rev_a[0] : cab[0];
    assign cuerpo[0] = &bit_[4:2] ? rev_b[0] : cue[0];
    assign cuerpo[1] = &bit_[4:2] ? medio[0] : cue[1];

    always @(posedge clk) begin
        visto <= {visto[0], cambia};
        antes <= visto[1];
        if (llega) cola[pone] <= muestra;
        ciclos <= toca ? 17'd1 : ciclos + 17'd1;
        if (toca) cts <= ciclos;
        if (!rst_n) begin
            pone    <= 2'd0;
            saca    <= 2'd0;
            lugar   <= 8'd0;
            cuantas <= 6'd47;
            medido  <= 1'b0;
            falta   <= 3'd0;
        end else begin
            if (llega) begin
                pone    <= pone + 2'd1;
                cuantas <= toca ? 6'd0 : cuantas + 6'd1;
            end
            if (elige & hay) begin
                saca  <= saca + 2'd1;
                lugar <= lugar == 8'd191 ? 8'd0 : lugar + 8'd1;
            end
            medido <= medido | toca;
            falta  <= (elige ? falta & ~va : falta) | {cuadro, cuadro, toca & medido};
        end

        bit_  <= bit_ + 5'd1;
        cab   <= cab >> 1;
        cue   <= cue >> 2;
        rev_a <= paso(rev_a, cabeza);
        rev_b <= paso(medio, cuerpo[1]);
        if (elige) begin
            bit_   <= 5'd0;
            rev_a  <= 8'd0;
            rev_b  <= 8'd0;
            copiar <= va[0];
            cab <= hay ? {3'd0, lugar == 8'd0, 20'h00102} : va[0] ? 24'h000001 : va[1] ? 24'h0D0282 : va[2] ? 24'h0A0184 : 24'd0;
            cue <= hay   ? {^m[31:16] ^ estado, estado, 2'b00, ^m[15:0] ^ estado, estado, 2'b00, m[31:16], 8'd0, m[15:0], 8'd0}
                 : va[0] ? {24'h001800, cts[7:0], cts[15:8], 7'd0, cts[16], 8'd0}
                 : va[1] ? 56'h0000_0088_2812_AD
                 : va[2] ? 56'h0000_0000_0001_70 : 56'd0;
        end
    end
endmodule
