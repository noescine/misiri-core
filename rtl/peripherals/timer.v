`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// timer: avisa cada cierto número de ciclos con una interrupción.
//
// count va de 0 a period - 1 y vuelve a empezar; en cada vuelta sube irq, que baja cuando el
// núcleo la atiende. Cuenta sola, así que un manejador lento no atrasa los avisos siguientes.
// -----------------------------------------------------------------------------
module timer (
    input  wire        clk,
    input  wire        rst_n,
    input  wire        we,             // Escribir period empieza la cuenta desde 0
    input  wire [31:0] wdata,
    output reg  [31:0] period,         // 0: detenido
    output reg  [31:0] count,
    output reg         irq,
    input  wire        ack
);
    wire [31:0] next = count + 32'd1;
    wire        wrap = (next == period);

    always @(posedge clk) begin
        if (!rst_n || we) begin
            period <= rst_n ? wdata : 32'd0;
            count  <= 32'd0;
            irq    <= 1'b0;
        end else begin
            if (|period) count <= wrap ? 32'd0 : next;
            irq <= (wrap & |period) | (irq & ~ack);
        end
    end
endmodule
