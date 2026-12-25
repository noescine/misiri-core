`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// arranque: al encender, busca un programa guardado en la flash SPI externa (no la de
// configuración de la FPGA) y se lo da al cargador, como si llegara por la UART. Corre una sola vez: el botón
// de reset no lo repite, para no pisar lo que llegó después por F8.
//
// En la flash, desde la dirección 0, está la misma trama que manda la PC: la marca A5 5A C3 3C, el
// número de palabras, las palabras y su suma, cada número en 4 bytes del menos significativo al más.
// 1. Primera pasada: la lee completa sin dar nada. Si la marca no está, si el número de palabras no
//    cabe en imem o si la suma no cuadra, termina sin tocar imem, y corre el programa del .bit.
// 2. Segunda pasada: la lee otra vez y le da cada byte al cargador, que la escribe en imem.
// Al terminar deja la flash sin seleccionar y entonces sube listo: hasta ahí, el núcleo no corre.
// No empieza hasta que empieza vale 1: el reloj de la placa sale de un MMCM y antes de eso no es estable.
// Sin flash, miso se lee en 1 (pull-up en el XDC): la marca no está.
//
// SPI modo 0, con sck a la mitad de clk y una sola orden 03h desde la dirección 0 por pasada.
// Como en spi_flash, miso se toma al mandar bajar sck.
// -----------------------------------------------------------------------------
module arranque #(
    parameter WORDS = 8192                   // Palabras de imem
)(
    input  wire       clk,
    input  wire       empieza,               // 1: el reloj ya es estable
    output reg        listo,                 // Terminó: los pines de la flash y el núcleo, libres
    output reg        llego,                 // Un byte para el cargador
    output reg  [7:0] dato,
    output reg        sck,
    output reg        cs_n,
    output wire       mosi,
    input  wire       miso
);
    localparam [1:0]  PAUSA = 2'd0, LEE = 2'd1, FIN = 2'd2;
    localparam [31:0] MARCA = 32'hA55AC33C;
    localparam BYTES = 12 + 4 * WORDS;       // La trama más larga

    reg [1:0]  estado;
    reg [1:0]  pausa;                       // cs_n arriba unos ciclos antes de cada pasada
    reg        segunda;
    reg [31:0] sale;                        // La orden y la dirección, primero el bit de arriba
    reg [6:0]  entra;                       // Los bits del byte que va llegando
    reg [$clog2(8 * BYTES + 32):0] b;       // Bits leídos desde que se seleccionó la flash
    reg [$clog2(BYTES):0] total;            // Bytes de la trama, desde que llega cuántas palabras son
    reg [31:0] w, suma;                     // La palabra que va llegando y la suma de las de programa

    wire [7:0]  byte_in = {entra, miso};
    wire [31:0] palabra = {byte_in, w[31:8]};       // Con este byte, la palabra completa
    wire [$clog2(8 * BYTES + 32):0] j = (b >> 3) - 4;   // Número de byte de la trama
    assign mosi = sale[31];

    always @(posedge clk) if (!empieza) begin
        estado  <= PAUSA;
        pausa   <= 2'd0;
        segunda <= 1'b0;
        listo   <= 1'b0;
        llego   <= 1'b0;
        sck     <= 1'b0;
        cs_n    <= 1'b1;
    end else begin
        llego <= 1'b0;
        case (estado)
            PAUSA: begin
                pausa <= pausa + 2'd1;
                if (pausa == 2'd3) begin
                    cs_n   <= 1'b0;
                    sale   <= 32'h03000000;
                    b      <= 0;
                    suma   <= 32'd0;
                    estado <= LEE;
                end
            end
            LEE:
                if (!sck) sck <= 1'b1;
                else begin
                    sck   <= 1'b0;
                    sale  <= {sale[30:0], 1'b0};
                    entra <= byte_in[6:0];
                    b     <= b + 1'b1;
                    if (b >= 32 && b[2:0] == 3'd7) begin                    // Llegó el byte j
                        w <= palabra;
                        if (segunda) begin
                            llego <= 1'b1;
                            dato  <= byte_in;
                            if (j == total - 1) begin cs_n <= 1'b1; estado <= FIN; end
                        end else if (j < 4) begin
                            if (byte_in != MARCA[31 - 8 * j[1:0] -: 8]) begin cs_n <= 1'b1; estado <= FIN; end
                        end else if (j == 7) begin
                            if (palabra == 0 || palabra > WORDS) begin cs_n <= 1'b1; estado <= FIN; end
                            else total <= 12 + 4 * palabra[$clog2(WORDS):0];
                        end else if (j[1:0] == 2'd3) begin
                            if (j < total - 4) suma <= suma + palabra;
                            else begin                                           // La suma
                                cs_n <= 1'b1;
                                if (palabra == suma) begin segunda <= 1'b1; estado <= PAUSA; end
                                else estado <= FIN;
                            end
                        end
                    end
                end
            default: listo <= 1'b1;                                          // FIN: cs_n ya está arriba
        endcase
    end
endmodule
