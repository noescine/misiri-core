`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// i2c: maestro de I2C, un byte por orden, a 100 o a 375 kHz, en uno de tres pares de líneas.
//
// - Una orden manda o lee un byte con su contestación. Si se le pide, antes hace un inicio y después un
//   final. Entre una orden y otra sin final, SCL se queda abajo.
// - orden: 7:0, el byte; 8, inicio antes; 9, final después; 10, leer en vez de mandar; 11, es el último que se
//   lee: no se contesta. ocupado vale 1 hasta que termina; una orden que llega antes se pierde.
// - Si nadie contesta lo que se mandó, sin_ack queda en 1 y el final sale solo.
// - Espera a quien estire el reloj sosteniendo SCL abajo. Si no lo suelta, se queda ocupado: escribir el modo lo
//   deja libre, con las dos líneas sueltas.
// - Leer el último con final, sin inicio, da nueve pulsos con SDA suelta: sirve para sacar del paso a quien se
//   quedó a media lectura por un reset.
// - Las líneas solo se bajan; las suben sus resistencias.
// -----------------------------------------------------------------------------
module i2c #(
    parameter LENTO  = 135,            // Ciclos de un cuarto de bit: 100 kHz a 54 MHz
    parameter RAPIDO = 36              // SCL abajo 1.33 us: el modo de 400 kHz pide 1.3
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        ordenar,
    input  wire [11:0] orden,
    input  wire        poner_modo,
    input  wire [2:0]  modo_nuevo,
    output reg  [2:0]  modo,           // 1:0, qué líneas (0, 1, o 2); 2, rápido
    output wire        ocupado,
    output reg         sin_ack,
    output wire [7:0]  recibido,
    input  wire [2:0]  scl,
    input  wire [2:0]  sda,
    output wire [2:0]  baja_scl,
    output wire [2:0]  baja_sda
);
    localparam LIBRE = 2'd0, INICIO = 2'd1, BIT = 2'd2, FINAL = 2'd3;
    reg  [1:0] estado;
    reg  [2:0] fase;                   // Lo que se hace al empezar cada cuarto de bit
    reg  [7:0] t;                      // Lo que falta de este cuarto
    reg  [3:0] van;                    // Bits que ya pasaron
    reg  [8:0] manda, llega;           // El byte y su contestación
    reg        lee, termina, scl_abajo, sda_abajo;
    assign ocupado  = estado != LIBRE;
    assign recibido = llega[8:1];

    wire [2:0] cual = {modo[1], modo[1:0] == 2'd1, modo[1:0] == 2'd0};
    assign baja_scl = cual & {3{scl_abajo}};
    assign baja_sda = cual & {3{sda_abajo}};
    (* ASYNC_REG = "TRUE" *) reg [1:0] scl_v, sda_v;
    always @(posedge clk) begin
        scl_v <= {scl_v[0], |(scl & cual)};
        sda_v <= {sda_v[0], |(sda & cual)};
    end

    always @(posedge clk) begin
        if (!rst_n | poner_modo) begin
            estado    <= LIBRE;
            scl_abajo <= 1'b0;
            sda_abajo <= 1'b0;
            modo      <= rst_n ? modo_nuevo : 3'd0;
            sin_ack   <= 1'b0;
            fase      <= 3'd0;
            t         <= 8'd0;
            van       <= 4'd0;
            manda     <= 9'd0;
            llega     <= 9'd0;
            lee       <= 1'b0;
            termina   <= 1'b0;
        end else if (estado == LIBRE) begin
            if (ordenar) begin
                manda   <= orden[10] ? {8'hFF, orden[11]} : {orden[7:0], 1'b1};
                lee     <= orden[10];
                termina <= orden[9];
                sin_ack <= 1'b0;
                fase    <= 3'd0;
                t       <= 8'd0;
                van     <= 4'd0;
                estado  <= orden[8] ? INICIO : BIT;
            end
        end else if (scl_abajo | scl_v[1]) begin                 // Suelta y todavía abajo: alguien la estira
            t <= t - 8'd1;
            if (t == 8'd0) begin
                t    <= (modo[2] ? RAPIDO : LENTO) - 1;
                fase <= fase + 3'd1;
                case (estado)
                    INICIO: case (fase)
                        3'd0: sda_abajo <= 1'b0;
                        3'd2: scl_abajo <= 1'b0;
                        3'd4: sda_abajo <= 1'b1;
                        3'd6: begin scl_abajo <= 1'b1; estado <= BIT; fase <= 3'd1; end
                        default: ;
                    endcase
                    BIT: case (fase)
                        3'd0: begin
                            scl_abajo <= 1'b1;
                            if (van == 4'd9) begin
                                if (termina | sin_ack) estado <= FINAL;
                                else                   estado <= LIBRE;
                            end
                        end
                        3'd1: sda_abajo <= ~manda[8];
                        3'd2: scl_abajo <= 1'b0;
                        default: begin
                            llega <= {llega[7:0], sda_v[1]};
                            manda <= {manda[7:0], 1'b1};
                            van   <= van + 4'd1;
                            if (van == 4'd8) sin_ack <= sda_v[1] & ~lee;
                            fase  <= 3'd0;
                        end
                    endcase
                    default: case (fase)                         // FINAL
                        3'd1: sda_abajo <= 1'b1;
                        3'd2: scl_abajo <= 1'b0;
                        3'd4: sda_abajo <= 1'b0;
                        3'd6: estado    <= LIBRE;
                        default: ;
                    endcase
                endcase
            end
        end
    end
endmodule
