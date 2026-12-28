`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// puente_nucleo: el lado del núcleo cuando MISIRI va en dos chips. Hace de aparatos para misiri_soc, y lo que pide su
// bus externo lo lleva por enlace hasta puente_aparatos, que está en el otro. Lo que el núcleo tiene adentro (sus dos
// memorias, el temporizador y la flash) no pasa por aquí: tarda lo mismo que siempre.
//
// - Una escritura sale y el núcleo sigue; espera solo si la anterior todavía va en las líneas. Una lectura espera a que
//   conteste el otro chip. Todo llega en el orden en que se pidió.
// - Una lectura que ya se pidió no se puede cortar (x_firme): del otro lado, leer pudo sacar algo de una cola. Una
//   interrupción espera a que conteste.
// - Cada interrupción de los aparatos llega como un mensaje y queda pendiente hasta que el núcleo la atiende.
// - El otro chip también carga el programa y dice cuándo corre (rst_programa_n).
// -----------------------------------------------------------------------------
module puente_nucleo #(
    parameter LINEAS = 8
)(
    input  wire              clk,
    input  wire              encendido,       // 0 solo al encender
    output reg               rst_programa_n,

    input  wire [27:2]       x_addr,          // Como en misiri_soc
    input  wire [31:0]       x_wdata,
    input  wire [3:0]        x_we,
    input  wire              x_req,
    output wire [31:0]       x_rdata,
    output wire              x_ready,
    output reg               x_firme,
    output reg  [7:1]        irq_vect,
    input  wire [7:1]        irq_ack,
    output wire              carga_we,
    output wire [12:0]       carga_indice,
    output wire [31:0]       carga_dato,

    output wire              s_clk,           // Al otro chip (ver enlace)
    output wire              s_vale,
    output wire [LINEAS-1:0] s_d,
    output wire              s_credito,
    input  wire              e_clk,
    input  wire              e_vale,
    input  wire [LINEAS-1:0] e_d,
    input  wire              e_credito
);
    localparam [1:0] DATO = 2'd0, AVISO = 2'd1, CARGA = 2'd2, CORRE = 2'd3;   // Lo que llega; sale: 0 escribir, 1 leer
    wire        puede, hay;
    wire [1:0]  tipo;
    wire [44:0] llega;
    wire        lee = x_req & (x_we == 4'd0);
    wire        dato = hay & (tipo == DATO);
    wire [7:0]  aviso = {7'd0, hay & (tipo == AVISO)} << llega[2:0];
    assign x_rdata = llega[31:0];
    assign x_ready = (x_we != 4'd0) ? puede : dato;

    always @(posedge clk) begin
        x_firme <= encendido & ~dato & (x_firme | (lee & puede));
        if (!encendido) rst_programa_n <= 1'b0;
        else if (hay & (tipo == CORRE)) rst_programa_n <= llega[0];
        irq_vect <= {7{rst_programa_n}} & ((irq_vect & ~irq_ack) | aviso[7:1]);
    end
    assign carga_we = hay & (tipo == CARGA);
    assign {carga_indice, carga_dato} = llega;

    enlace #(.LINEAS(LINEAS), .SALE({16'd0, 8'd26, 8'd62}), .ENTRA({8'd1, 8'd45, 8'd3, 8'd32}), .ANCHO_S(62), .ANCHO_E(45)) u_enlace (
        .clk       (clk),
        .rst_n     (encendido),
        .poner     (x_req & ~x_firme),
        .tipo_s    ({1'b0, lee}),
        .dato_s    ({x_we, x_wdata, x_addr}),
        .puede     (puede),
        .hay       (hay),
        .tipo_e    (tipo),
        .dato_e    (llega),
        .sacar     (1'b1),
        .s_clk     (s_clk),
        .s_vale    (s_vale),
        .s_d       (s_d),
        .s_credito (s_credito),
        .e_clk     (e_clk),
        .e_vale    (e_vale),
        .e_d       (e_d),
        .e_credito (e_credito)
    );
endmodule
