`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// serializador: saca un símbolo de 10 bits por ciclo de clk_pixel por un par diferencial, bit 0
// primero. Dos OSERDESE2 encadenados (maestro y esclavo) dan 10 bits por ciclo en DDR con
// clk_serial, que es 5 veces clk_pixel y está en fase con él.
// -----------------------------------------------------------------------------
module serializador (
    input  wire       clk_pixel,
    input  wire       clk_serial,
    input  wire       rst_n,              // Síncrono con clk_pixel, como lo pide OSERDESE2
    input  wire [9:0] simbolo,
    output wire       p,
    output wire       n
);
    wire serie, s1, s2;
    wire sin_uso_m_ofb, sin_uso_m_tq, sin_uso_m_tfb, sin_uso_m_tbyte, sin_uso_m_s1, sin_uso_m_s2;
    wire sin_uso_e_oq, sin_uso_e_ofb, sin_uso_e_tq, sin_uso_e_tfb, sin_uso_e_tbyte;

    OSERDESE2 #(
        .DATA_RATE_OQ ("DDR"), .DATA_RATE_TQ ("SDR"), .DATA_WIDTH (10),
        .SERDES_MODE ("MASTER"), .TRISTATE_WIDTH (1)
    ) maestro (
        .CLK (clk_serial), .CLKDIV (clk_pixel), .RST (~rst_n), .OCE (1'b1), .TCE (1'b0),
        .D1 (simbolo[0]), .D2 (simbolo[1]), .D3 (simbolo[2]), .D4 (simbolo[3]),
        .D5 (simbolo[4]), .D6 (simbolo[5]), .D7 (simbolo[6]), .D8 (simbolo[7]),
        .SHIFTIN1 (s1), .SHIFTIN2 (s2),
        .T1 (1'b0), .T2 (1'b0), .T3 (1'b0), .T4 (1'b0), .TBYTEIN (1'b0),
        .OQ (serie), .OFB (sin_uso_m_ofb), .TQ (sin_uso_m_tq), .TFB (sin_uso_m_tfb),
        .TBYTEOUT (sin_uso_m_tbyte), .SHIFTOUT1 (sin_uso_m_s1), .SHIFTOUT2 (sin_uso_m_s2)
    );

    OSERDESE2 #(
        .DATA_RATE_OQ ("DDR"), .DATA_RATE_TQ ("SDR"), .DATA_WIDTH (10),
        .SERDES_MODE ("SLAVE"), .TRISTATE_WIDTH (1)
    ) esclavo (
        .CLK (clk_serial), .CLKDIV (clk_pixel), .RST (~rst_n), .OCE (1'b1), .TCE (1'b0),
        .D1 (1'b0), .D2 (1'b0), .D3 (simbolo[8]), .D4 (simbolo[9]),
        .D5 (1'b0), .D6 (1'b0), .D7 (1'b0), .D8 (1'b0),
        .SHIFTIN1 (1'b0), .SHIFTIN2 (1'b0),
        .T1 (1'b0), .T2 (1'b0), .T3 (1'b0), .T4 (1'b0), .TBYTEIN (1'b0),
        .OQ (sin_uso_e_oq), .OFB (sin_uso_e_ofb), .TQ (sin_uso_e_tq), .TFB (sin_uso_e_tfb),
        .TBYTEOUT (sin_uso_e_tbyte), .SHIFTOUT1 (s1), .SHIFTOUT2 (s2)
    );

    OBUFDS salida (.I (serie), .O (p), .OB (n));
endmodule
