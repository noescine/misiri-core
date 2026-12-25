`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// Las piezas de Xilinx que usa la placa, para simularla con Verilator. Vivado trae las suyas y no usa
// este archivo.
// - El MMCM y el PLL no dan reloj: tb_placa y tb_arranque los dejan en reset y ponen los relojes ellos.
// - OSERDESE2 saca los 10 bits de cada ciclo de CLKDIV, D1 primero, dos por ciclo de CLK. El esclavo solo
//   le pasa al maestro sus D3 y D4, que son los bits 9 y 10.
// -----------------------------------------------------------------------------
module MMCME2_BASE #(
    parameter real CLKIN1_PERIOD = 0, CLKFBOUT_MULT_F = 0, CLKOUT0_DIVIDE_F = 0, CLKOUT0_DUTY_CYCLE = 0.5,
    parameter      DIVCLK_DIVIDE = 1, CLKOUT1_DIVIDE = 1
)(
    input  wire CLKIN1, CLKFBIN, RST, PWRDWN,
    output wire CLKFBOUT, CLKFBOUTB, LOCKED, CLKOUT0, CLKOUT0B, CLKOUT1, CLKOUT1B, CLKOUT2, CLKOUT2B,
    output wire CLKOUT3, CLKOUT3B, CLKOUT4, CLKOUT5, CLKOUT6
);
    assign {CLKFBOUT, CLKFBOUTB, LOCKED, CLKOUT0, CLKOUT0B, CLKOUT1, CLKOUT1B, CLKOUT2, CLKOUT2B} = 0;
    assign {CLKOUT3, CLKOUT3B, CLKOUT4, CLKOUT5, CLKOUT6} = 0;
endmodule

module PLLE2_BASE #(
    parameter real CLKIN1_PERIOD = 0,
    parameter      CLKFBOUT_MULT = 1, DIVCLK_DIVIDE = 1, CLKOUT0_DIVIDE = 1
)(
    input  wire CLKIN1, CLKFBIN, RST, PWRDWN,
    output wire CLKFBOUT, LOCKED, CLKOUT0, CLKOUT1, CLKOUT2, CLKOUT3, CLKOUT4, CLKOUT5
);
    assign {CLKFBOUT, LOCKED, CLKOUT0, CLKOUT1, CLKOUT2, CLKOUT3, CLKOUT4, CLKOUT5} = 0;
endmodule

module BUFG (input wire I, output wire O);
    assign O = I;
endmodule

module OBUFDS (input wire I, output wire O, OB);
    assign O = I, OB = ~I;
endmodule

module OSERDESE2 #(
    parameter DATA_RATE_OQ = "DDR", DATA_RATE_TQ = "SDR", DATA_WIDTH = 10, SERDES_MODE = "MASTER", TRISTATE_WIDTH = 1
)(
    input  wire CLK, CLKDIV, RST, OCE, TCE, D1, D2, D3, D4, D5, D6, D7, D8, SHIFTIN1, SHIFTIN2,
    input  wire T1, T2, T3, T4, TBYTEIN,
    output wire OQ, OFB, TQ, TFB, TBYTEOUT, SHIFTOUT1, SHIFTOUT2
);
    reg [9:0] cargado = 0, sale = 0;
    reg       div = 0, toca = 0;
    always @(posedge CLKDIV) cargado <= RST ? 10'd0 : {SHIFTIN2, SHIFTIN1, D8, D7, D6, D5, D4, D3, D2, D1};
    always @(negedge CLK) begin div <= CLKDIV; toca <= CLKDIV & ~div; end    // CLKDIV acaba de subir
    always @(posedge CLK) sale <= toca ? cargado : sale >> 2;
    assign OQ = CLK ? sale[0] : sale[1];
    assign SHIFTOUT1 = D3, SHIFTOUT2 = D4;
    assign {OFB, TQ, TFB, TBYTEOUT} = 0;
endmodule
