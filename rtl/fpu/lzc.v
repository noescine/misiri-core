`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// lzc: cuenta los ceros a la izquierda. Lo hace en árbol, por grupos de 4 bits, de 16 y
// el total, para que tarde poco. x debe traer al menos un 1.
// -----------------------------------------------------------------------------
module lzc #(
    parameter GROUPS = 5                                   // Grupos de 16 bits
)(
    input  wire [16*GROUPS-1:0]       x,
    output reg  [$clog2(GROUPS)+3:0]  count
);
    wire [4*GROUPS-1:0] z4;                                // Grupo de 4 bits en 0
    wire [8*GROUPS-1:0] c4;
    wire [GROUPS-1:0]   z16;
    wire [4*GROUPS-1:0] c16;

    genvar i;
    generate                                               // El grupo 0 es el de más a la izquierda
        for (i = 0; i < 4*GROUPS; i = i + 1) begin : g_4
            wire [3:0] v = x[16*GROUPS-1 - 4*i -: 4];
            assign z4[i]        = ~|v;
            assign c4[2*i +: 2] = v[3] ? 2'd0 : v[2] ? 2'd1 : v[1] ? 2'd2 : 2'd3;
        end
        for (i = 0; i < GROUPS; i = i + 1) begin : g_16
            wire [3:0] z = z4[4*i +: 4];
            wire [1:0] s = ~z[0] ? 2'd0 : ~z[1] ? 2'd1 : ~z[2] ? 2'd2 : 2'd3;
            assign z16[i]        = &z;
            assign c16[4*i +: 4] = {s, c4[8*i + 2*s +: 2]};
        end
    endgenerate

    integer k;
    always @(*) begin
        count = 16*(GROUPS-1) + c16[4*(GROUPS-1) +: 4];
        for (k = GROUPS - 2; k >= 0; k = k - 1)
            if (!z16[k]) count = 16*k + c16[4*k +: 4];
    end
endmodule
