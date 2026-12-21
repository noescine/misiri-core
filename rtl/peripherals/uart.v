`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// uart: un byte a la vez, 8 bits, sin paridad y un bit de parada (8N1). Viene del boceto
// UART_Controller: el receptor sincroniza la entrada con dos registros y toma cada bit a su mitad.
//
// - Mandar: con `enviar` en 1 y la UART libre, sale `dato_tx`. Si está `ocupada`, el byte se pierde:
//   quien escribe pregunta antes.
// - Recibir: cada byte completo entra a una cola de 16. `recibido` dice que la cola tiene algo,
//   `dato_rx` es el más viejo y `leido` lo saca. Con la cola llena, el byte que llega se descarta.
//   Además `llego` dura un ciclo por cada byte, con el byte en `ultimo`, se lea o no: es para el cargador.
// - Un inicio que no dura medio bit, o un byte sin bit de parada, se descartan.
// -----------------------------------------------------------------------------
module uart #(
    parameter CICLOS_BIT = 54                // 50 MHz / 921600 baudios: 925,926, lo más que da el CP2102 de la placa
)(
    input  wire       clk,
    input  wire       rst_n,
    input  wire       rx,
    output wire       tx,
    input  wire       enviar,
    input  wire [7:0] dato_tx,
    output wire       ocupada,
    input  wire       leido,
    output wire [7:0] dato_rx,
    output wire       recibido,
    output reg        llego,
    output reg  [7:0] ultimo
);
    localparam W = $clog2(CICLOS_BIT);

    // ---- Transmisor: inicio, ocho bits del menos significativo al más y parada
    reg [9:0]   salida;                      // Lo que falta por salir; el bit 0 es el que está en la línea
    reg [3:0]   faltan;                      // Bits que faltan, contando el actual
    reg [W-1:0] t_tx;

    assign tx      = salida[0];
    assign ocupada = faltan != 4'd0;

    always @(posedge clk) begin
        if (!rst_n) begin
            salida <= 10'h3FF;
            faltan <= 4'd0;
            t_tx   <= 0;
        end else if (!ocupada) begin
            if (enviar) begin
                salida <= {1'b1, dato_tx, 1'b0};
                faltan <= 4'd10;
                t_tx   <= 0;
            end
        end else if (t_tx == CICLOS_BIT - 1) begin
            salida <= {1'b1, salida[9:1]};
            faltan <= faltan - 4'd1;
            t_tx   <= 0;
        end else begin
            t_tx <= t_tx + 1'b1;
        end
    end

    // ---- Receptor
    reg [1:0]   sinc;                        // Dos registros contra la metaestabilidad
    reg [3:0]   bit_rx;                      // 0: reposo; 1: inicio; 2..9: datos; 10: parada
    reg [W-1:0] t_rx;
    reg [7:0]   entrada;
    wire        linea = sinc[1];
    wire        completo = rst_n && bit_rx == 4'd10 && t_rx == CICLOS_BIT - 1 && linea;

    // ---- La cola. Los índices llevan un bit de más: iguales es vacía; distintos solo en ese bit, llena
    reg [7:0] cola [0:15];
    reg [4:0] pone, saca;
    wire      vacia = pone == saca;
    wire      llena = pone == {~saca[4], saca[3:0]};
    assign recibido = !vacia;
    assign dato_rx  = cola[saca[3:0]];
    always @(posedge clk) if (completo && !llena) cola[pone[3:0]] <= entrada;

    always @(posedge clk) begin
        if (!rst_n) begin
            sinc     <= 2'b11;
            bit_rx   <= 4'd0;
            t_rx     <= 0;
            entrada  <= 8'd0;
            ultimo   <= 8'd0;
            llego    <= 1'b0;
            pone     <= 5'd0;
            saca     <= 5'd0;
        end else begin
            sinc  <= {sinc[0], rx};
            llego <= 1'b0;
            if (completo && !llena) pone <= pone + 5'd1;
            if (leido && !vacia) saca <= saca + 5'd1;
            if (bit_rx == 4'd0) begin
                if (!linea) begin
                    bit_rx <= 4'd1;
                    t_rx   <= 0;
                end
            end else if (bit_rx == 4'd1 ? t_rx == CICLOS_BIT / 2 - 1 : t_rx == CICLOS_BIT - 1) begin
                t_rx <= 0;
                if (bit_rx == 4'd1) begin
                    bit_rx <= linea ? 4'd0 : 4'd2;          // A la mitad del inicio sigue en 0, o era ruido
                end else if (bit_rx == 4'd10) begin
                    bit_rx <= 4'd0;
                    if (linea) begin
                        ultimo <= entrada;
                        llego  <= 1'b1;
                    end
                end else begin
                    entrada <= {linea, entrada[7:1]};
                    bit_rx  <= bit_rx + 4'd1;
                end
            end else begin
                t_rx <= t_rx + 1'b1;
            end
        end
    end
endmodule
