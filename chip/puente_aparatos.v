`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// puente_aparatos: el lado de los aparatos cuando MISIRI va en dos chips (ver puente_nucleo). Hace de misiri_soc para
// ellos: repite en x_* lo que el núcleo pidió, contesta sus lecturas y le avisa de sus interrupciones.
//
// - irq_ack sale cuando el aviso se va, no cuando el núcleo lo atiende: el que queda pendiente es el del otro lado. Un
//   aviso que ya salió llega aunque el programa apague después el aparato.
// - El cargador no puede esperar: entre dos palabras (carga_we) tiene que dejar los ciclos de un mensaje de 47 bits.
// - rst_programa_n en 0 detiene al núcleo. Tiene que durar más que lo que quede en camino: 100 ciclos bastan.
// -----------------------------------------------------------------------------
module puente_aparatos #(
    parameter LINEAS = 8
)(
    input  wire              clk,
    input  wire              encendido,       // 0 solo al encender
    input  wire              rst_programa_n,

    output wire [27:2]       x_addr,          // Como en misiri_soc
    output wire [31:0]       x_wdata,
    output wire [3:0]        x_we,
    output wire              x_req,
    input  wire [31:0]       x_rdata,
    input  wire              x_ready,
    input  wire [7:1]        irq_vect,        // Aquí, con clk
    output wire [7:1]        irq_ack,
    input  wire              carga_we,
    input  wire [12:0]       carga_indice,
    input  wire [31:0]       carga_dato,

    output wire              s_clk,           // Al otro chip (ver enlace)
    output wire              s_vale,
    output wire [LINEAS-1:0] s_d,
    output wire              s_credito,
    input  wire              e_clk,
    input  wire              e_vale,
    input  wire [LINEAS-1:0] e_d,
    input  wire              e_credito
);
    localparam [1:0] DATO = 2'd0, AVISO = 2'd1, CARGA = 2'd2, CORRE = 2'd3;
    wire        puede, hay;
    wire [1:0]  tipo;
    wire [61:0] llega;

    // Lo que no puede esperar va primero: si corre o no, y una palabra de la carga
    reg         corre, falta_carga;
    reg  [44:0] carga;
    wire        cambio = corre != rst_programa_n;
    wire        libre  = puede & ~cambio & ~falta_carga;

    // Una lectura se hace solo cuando ya hay por dónde contestarla
    wire        lee      = tipo[0];
    wire        contesta = x_req & lee & x_ready;
    assign x_req   = hay & (~lee | libre);
    assign x_we    = llega[61:58] & {4{hay & ~lee}};
    assign x_wdata = llega[57:26];
    assign x_addr  = llega[25:0];

    wire [7:1]  cual = irq_vect & (~irq_vect + 7'd1);        // La más baja
    wire        avisa = libre & ~contesta;
    wire [2:0]  numero = {|cual[7:4], |cual[7:6] | |cual[3:2], cual[7] | cual[5] | cual[3] | cual[1]};
    assign irq_ack = cual & {7{avisa}};

    always @(posedge clk) begin
        if (!encendido) begin
            corre       <= 1'b0;
            falta_carga <= 1'b0;
        end else begin
            if (puede) corre <= rst_programa_n;
            falta_carga <= carga_we | (falta_carga & ~(puede & ~cambio));
        end
        if (carga_we) carga <= {carga_indice, carga_dato};
    end

    enlace #(.LINEAS(LINEAS), .SALE({8'd1, 8'd45, 8'd3, 8'd32}), .ENTRA({16'd0, 8'd26, 8'd62}), .ANCHO_S(45), .ANCHO_E(62)) u_enlace (
        .clk       (clk),
        .rst_n     (encendido),
        .poner     (cambio | falta_carga | contesta | (avisa & (irq_vect != 7'd0))),
        .tipo_s    (cambio ? CORRE : falta_carga ? CARGA : contesta ? DATO : AVISO),
        .dato_s    (cambio ? {44'd0, rst_programa_n} : falta_carga ? carga : contesta ? {13'd0, x_rdata} : {42'd0, numero}),
        .puede     (puede),
        .hay       (hay),
        .tipo_e    (tipo),
        .dato_e    (llega),
        .sacar     (x_req & x_ready),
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
