`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// placa: la calculadora en una placa de FPGA. Le acomoda tres cosas que en el simulador no hacían falta: un reloj que va
// demasiado rápido, un display que se enciende con 0 y un teclado de verdad.
//
// Es para una placa con reloj de 50 MHz. Con uno de 100, cuenta lleva un bit más y el reloj lento es cuenta[6].
// -----------------------------------------------------------------------------
module placa (
    input  wire       clk,             // El de la placa
    input  wire       rst_n,           // Un botón que da 0 al apretarlo. Si el tuyo da 1, ponle ~ donde se usa
    input  wire [3:0] renglones,       // Del teclado, de arriba a abajo. Cada uno con su resistencia a 3.3 V: suelto se lee 1
    output wire [3:0] columnas,        // Del teclado, de izquierda a derecha
    output wire [3:0] digitos,         // Del display, de derecha a izquierda
    output wire [6:0] segmentos        // De g a a
);
    // Un reloj 64 veces más lento, de 781 kHz: cada dígito dura 0.7 ms encendido, y una tecla tiene 40 para dejar de rebotar.
    // Una FPGA sabe con qué valor empieza cada registro; un chip, no
    reg [5:0] cuenta = 6'd0;
    always @(posedge clk) cuenta <= cuenta + 6'd1;

    wire [3:0] dig;
    wire [6:0] seg;
    calculadora u_calculadora (
        .clk(cuenta[5]), .rst_n(rst_n), .renglones(~renglones), .digitos(dig), .segmentos(seg)
    );

    // Casi todas las placas encienden el display con 0. Si la tuya lo hace con 1, quita las dos ~
    assign digitos   = ~dig;
    assign segmentos = ~seg;

    // La columna que se lee da 0; las demás se sueltan. Ninguna da 1, porque dos teclas del mismo renglón unen dos columnas,
    // y un 1 contra un 0 es un corto
    assign columnas[0] = dig[0] ? 1'b0 : 1'bz;
    assign columnas[1] = dig[1] ? 1'b0 : 1'bz;
    assign columnas[2] = dig[2] ? 1'b0 : 1'bz;
    assign columnas[3] = dig[3] ? 1'b0 : 1'bz;
endmodule
