`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// spi_flash: habla por SPI con una memoria flash W25Q de Winbond o compatible.
//
// Se usa de dos maneras:
// - Lectura directa: con req, manda la orden 03h y la dirección, recibe 32 bits y contesta
//   con ready. Siempre tarda lo mismo. Si req baja antes, la lectura se abandona.
// - Byte por byte: cada escritura de byte_we manda 8 bits y recibe otros 8. Así el programa
//   borra, graba y lee el estado. Mientras tiene el chip seleccionado no hay lectura directa.
//
// Modo SPI 0, con sck a la mitad de clk: mosi cambia cuando sck baja. miso se toma al mandar bajar
// sck, medio periodo después que en el modo 0 de libro: así cabe el retraso del reloj hasta la flash
// (en la placa, los cables hasta J10) más lo que ella tarda en contestar.
// -----------------------------------------------------------------------------
module spi_flash (
    input  wire        clk,
    input  wire        rst_n,

    // Lectura directa
    input  wire        req,
    input  wire [23:2] addr,
    output wire [31:0] rdata,
    output wire        ready,
    output wire        err,            // El programa tiene seleccionado el chip

    // Byte por byte
    input  wire        byte_we,        // Solo con busy = 0
    input  wire        select_we,
    input  wire [7:0]  wdata,
    output wire [7:0]  byte_in,        // Lo que se recibió
    output reg         selected,
    output wire        busy,

    // Al chip
    output reg         sck,
    output reg         cs_n,
    output wire        mosi,
    input  wire        miso
);
    reg [31:0] shift;                  // Sale por arriba y entra por abajo
    reg [6:0]  bits;                   // Cuántos faltan
    reg [2:0]  lead;                   // Pausa al empezar: cs_n está al menos 3 ciclos arriba
    reg        direct;                 // La transferencia es una lectura directa
    reg        done;

    wire sending = |bits;

    always @(posedge clk) begin
        if (!rst_n) begin
            sck      <= 1'b0;
            cs_n     <= 1'b1;
            bits     <= 7'd0;
            lead     <= 3'd0;
            direct   <= 1'b0;
            done     <= 1'b0;
            selected <= 1'b0;
        end else if (direct & (done | ~req)) begin          // Entregada o abandonada
            sck    <= 1'b0;
            cs_n   <= 1'b1;
            bits   <= 7'd0;
            lead   <= 3'd0;
            direct <= 1'b0;
            done   <= 1'b0;
        end else if (|lead) begin
            lead <= lead - 3'd1;
            if (lead == 3'd2) cs_n <= 1'b0;
        end else if (sending) begin
            if (~sck) begin
                sck    <= 1'b1;
            end else begin
                sck    <= 1'b0;
                shift  <= {shift[30:0], miso};
                bits   <= bits - 7'd1;
                done   <= direct & (bits == 7'd1);
            end
        end else if (select_we) begin
            selected <= wdata[0];
            if (wdata[0]) lead <= 3'd3;
            else          cs_n <= 1'b1;
        end else if (byte_we) begin
            shift <= {wdata, 24'd0};
            bits  <= 7'd8;
        end else if (req & ~selected) begin
            shift  <= {8'h03, addr, 2'b00};
            bits   <= 7'd64;
            lead   <= 3'd4;
            direct <= 1'b1;
        end
    end

    assign mosi    = shift[31];
    assign rdata   = {shift[7:0], shift[15:8], shift[23:16], shift[31:24]};
    assign ready   = done | selected;
    assign err     = selected;
    assign byte_in = shift[7:0];
    assign busy    = sending | (|lead) | direct;   // direct: también el ciclo en que suelta el chip
endmodule
