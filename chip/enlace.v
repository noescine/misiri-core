`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// enlace: un extremo de la unión entre dos chips. Lleva mensajes en los dos sentidos, cada uno con sus propias líneas
// y su propio reloj; los dos extremos son iguales y no tienen que compartir nada más que el reset.
//
// - En cada sentido van LINEAS datos, s_vale (lleva algo) y s_clk; todo cambia en la bajada de s_clk y se toma en la
//   subida. Un mensaje son dos bits que dicen su tipo, y después sus datos, de LINEAS en LINEAS, sin huecos. El tipo
//   dice cuántos bits lleva: los de SALE y ENTRA, 8 bits por cada tipo.
// - El que recibe guarda hasta 2^COLA. Por cada uno que saca, regresa un ciclo de credito, y el que manda nunca
//   tiene más de esos en camino: por eso no hay una línea que diga "espera".
// - puede en 1: el mensaje que se ponga en este ciclo sale desde el siguiente.
// - rst_n es solo para encender y es el mismo para los dos chips: vale 0 hasta que los dos relojes son estables. Al
//   terminar, el que manda espera 63 ciclos, para que el otro ya esté oyendo aunque su reloj sea mucho más lento.
// -----------------------------------------------------------------------------
module enlace #(
    parameter        LINEAS  = 8,
    parameter        COLA    = 2,
    parameter [31:0] SALE    = 32'd0,         // Los bits de cada tipo: el 0 en 7:0, el 1 en 15:8...
    parameter [31:0] ENTRA   = 32'd0,
    parameter        ANCHO_S = 8,             // Los del más largo
    parameter        ANCHO_E = 8
)(
    input  wire               clk,
    input  wire               rst_n,

    input  wire               poner,          // Con puede en 0 no hace nada
    input  wire [1:0]         tipo_s,
    input  wire [ANCHO_S-1:0] dato_s,
    output wire               puede,

    output wire               hay,            // tipo_e y dato_e son los del mensaje más viejo; sacar lo quita
    output wire [1:0]         tipo_e,
    output wire [ANCHO_E-1:0] dato_e,
    input  wire               sacar,

    // Las líneas: las s_ de un chip van a las e_ del otro
    output wire               s_clk,
    output reg                s_vale,
    output reg  [LINEAS-1:0]  s_d,
    output reg                s_credito,
    input  wire               e_clk,
    input  wire               e_vale,
    input  wire [LINEAS-1:0]  e_d,
    input  wire               e_credito
);
    localparam GOLPES_S = (ANCHO_S + 1 + LINEAS) / LINEAS, GOLPES_E = (ANCHO_E + 1 + LINEAS) / LINEAS;

    // Cuántas veces cambian las líneas en un mensaje de cada tipo, menos una
    function [5:0] ultimo(input [31:0] bits, input [1:0] tipo);
        case (tipo)
            2'd0: ultimo = (bits[7:0]   + 9'd1) / LINEAS;
            2'd1: ultimo = (bits[15:8]  + 9'd1) / LINEAS;
            2'd2: ultimo = (bits[23:16] + 9'd1) / LINEAS;
            2'd3: ultimo = (bits[31:24] + 9'd1) / LINEAS;
        endcase
    endfunction

    // ---- Mandar
    assign s_clk = ~clk;
    reg  [5:0]                 faltan;        // Las que siguen a la que va en las líneas
    reg  [LINEAS*GOLPES_S-1:0] resto;
    reg  [COLA:0]              lugares;       // Los que le quedan al otro
    wire                       sin_credito;
    wire [LINEAS*GOLPES_S-1:0] mensaje = {dato_s, tipo_s};
    wire                       manda   = poner & puede;
    assign puede = faltan == 6'd0 && lugares != 0;
    always @(posedge clk) begin
        if (!rst_n) begin
            s_vale    <= 1'b0;
            s_credito <= 1'b0;
            faltan    <= 6'd63;
            lugares   <= 1 << COLA;
        end else begin
            s_vale    <= manda | (s_vale & faltan != 6'd0);
            s_credito <= sacar & hay;
            faltan    <= manda ? ultimo(SALE, tipo_s) : faltan - (faltan != 6'd0);
            lugares   <= lugares - manda + !sin_credito;
        end
        s_d   <= manda ? mensaje[LINEAS-1:0] : resto[LINEAS-1:0];
        resto <= (manda ? mensaje : resto) >> LINEAS;
    end

    // ---- Recibir, con el reloj que llega
    (* ASYNC_REG = "TRUE" *) reg [1:0] rst_e;
    reg                        vale, credito;
    reg  [LINEAS-1:0]          d;
    reg  [5:0]                 lleva;
    reg  [LINEAS*GOLPES_E-1:0] junto;
    reg  [LINEAS*GOLPES_E-1:0] completo;      // Con lo que acaba de llegar en su lugar
    integer k;
    always @(*) for (k = 0; k < GOLPES_E; k = k + 1) completo[LINEAS*k +: LINEAS] = (lleva == k) ? d : junto[LINEAS*k +: LINEAS];
    wire                       termina = vale && lleva == ultimo(ENTRA, completo[1:0]);
    always @(posedge e_clk) begin
        rst_e   <= {rst_e[0], rst_n};
        vale    <= e_vale & rst_e[1];
        credito <= e_credito & rst_e[1];
        d       <= e_d;
        lleva   <= (vale & ~termina) ? lleva + 6'd1 : 6'd0;
        if (vale) junto <= completo;
    end
    wire vacia;
    assign hay = ~vacia;
    cola #(.ANCHO(ANCHO_E + 2), .BITS(COLA)) u_llegan (
        .clk_a (e_clk), .rst_a_n (rst_e[1]), .poner (termina), .dato_a (completo[ANCHO_E+1:0]), .llena (),
        .clk_b (clk),   .rst_b_n (rst_n),    .sacar (sacar),   .dato_b ({dato_e, tipo_e}),      .vacia (vacia)
    );
    // Los créditos solo cambian de reloj
    cola #(.ANCHO(1), .BITS(COLA)) u_creditos (
        .clk_a (e_clk), .rst_a_n (rst_e[1]), .poner (credito), .dato_a (1'b0), .llena (),
        .clk_b (clk),   .rst_b_n (rst_n),    .sacar (1'b1),    .dato_b (),     .vacia (sin_credito)
    );
endmodule
