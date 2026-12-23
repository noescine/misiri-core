`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// cola: una cola de 2^BITS datos entre dos relojes sin relación. Se escribe con clk_a y se lee con
// clk_b; los punteros cruzan en código Gray, por dos registros.
// - dato_b es siempre el más viejo, sin pedirlo: vale mientras vacia está en 0. sacar lo quita.
// - llena y vacia llegan tarde del otro lado (dos o tres ciclos): llena puede seguir en 1 un poco
//   después de que hubo lugar, y vacia en 1 después de que llegó algo. Nunca al revés.
// - Sin reset: sus punteros empiezan en 0 al configurarse la FPGA. Un reset de un solo lado los
//   desordenaría, y cada lado se reinicia por su cuenta.
// -----------------------------------------------------------------------------
module cola #(
    parameter ANCHO = 8,
    parameter BITS  = 4,
    parameter MEMORIA = "auto"               // Como ram_style: en qué memoria de la FPGA va
)(
    input  wire             clk_a,
    input  wire             poner,              // Con llena en 1 no hace nada
    input  wire [ANCHO-1:0] dato_a,
    output wire             llena,
    input  wire             clk_b,
    input  wire             sacar,              // Con vacia en 1 no hace nada
    output reg  [ANCHO-1:0] dato_b,
    output wire             vacia
);
    (* ram_style = MEMORIA *) reg [ANCHO-1:0] datos [0:(1 << BITS) - 1];
    reg [BITS:0]    pa = 0, ga = 0, pb = 0, gb = 0;   // Punteros de cada lado, en binario y en Gray

    // ---- Lado a: escribe
    (* ASYNC_REG = "TRUE" *) reg [BITS:0] gb_1 = 0, gb_2 = 0;
    wire          pone = poner & ~llena;
    wire [BITS:0] pa_sig = pa + 1'b1;
    assign llena = ga == {~gb_2[BITS:BITS-1], gb_2[BITS-2:0]};
    always @(posedge clk_a) begin
        if (pone) begin
            datos[pa[BITS-1:0]] <= dato_a;
            pa <= pa_sig;
            ga <= pa_sig ^ (pa_sig >> 1);
        end
        gb_1 <= gb;
        gb_2 <= gb_1;
    end

    // ---- Lado b: lee
    (* ASYNC_REG = "TRUE" *) reg [BITS:0] ga_1 = 0, ga_2 = 0;
    wire          saca = sacar & ~vacia;
    wire [BITS:0] pb_sig = pb + 1'b1;
    assign vacia = gb == ga_2;
    always @(posedge clk_b) begin
        dato_b <= datos[saca ? pb_sig[BITS-1:0] : pb[BITS-1:0]];
        if (saca) begin
            pb <= pb_sig;
            gb <= pb_sig ^ (pb_sig >> 1);
        end
        ga_1 <= ga;
        ga_2 <= ga_1;
    end
endmodule
