`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// red: Ethernet a 100 Mb/s por el JL2121 de la placa (RGMII). Mueve tramas y su CRC; lo demás (ARP, IP) es del
// programa. Cuatro palabras del bus externo, de 0x2000_0080 a 0x2000_008C, que contestan en el mismo ciclo:
//
//   0  estado   Leer: bit 31, hay una trama; bit 30, enviando; bits 10:0, los bytes de la trama, sin su CRC.
//               Escribir suelta la trama leída: mientras no se suelta, las que lleguen se pierden
//   1  dato     Leer da la palabra que sigue de la trama; escribir mete la que sigue de la que se va a enviar
//   2  envia    Escribir los bytes (de 60 a 1514) manda la trama, con su preámbulo y su CRC
//   3  chip     Bit 0, MDC; 1, MDIO; 2, manda en MDIO; 3, saca al chip del reset; 4, activa el envío y la llegada.
//               Leer da en el bit 1 lo que hay en MDIO
//
// Solo a 100 Mb y en los dos sentidos: el programa quita las demás ofertas por MDIO antes de activar. Lo que llega va
// con el reloj del chip, que sube con el dato o 2 ns después, según sus resistencias: aquí se toma al bajar, a la mitad.
// Lo que sale va con los 100 MHz de la DDR3: txc sube y baja a 10 ns de los cambios del dato, lo atrase el chip o no.
// -----------------------------------------------------------------------------
module red (
    input  wire        clk,
    input  wire        rst_n,
    input  wire        pedir,
    input  wire [1:0]  indice,
    input  wire [3:0]  bytes,          // 0: es una lectura
    input  wire [31:0] dato,
    output reg  [31:0] leido,

    input  wire        ui_clk,         // 100 MHz
    input  wire        rxc,            // 25 MHz del chip
    input  wire [3:0]  rxd,
    input  wire        rx_dv,
    (* IOB = "TRUE" *) output reg       txc,
    (* IOB = "TRUE" *) output reg [3:0] txd,
    (* IOB = "TRUE" *) output reg       tx_en,
    output wire        mdc,
    output wire        mdio_sale,
    output wire        mdio_manda,
    input  wire        mdio_entra,
    output wire        phy_rst_n
);
    // El CRC-32 de Ethernet, medio byte por paso, primero el bit bajo
    function [31:0] crc4(input [31:0] c, input [3:0] d);
        integer k;
        begin
            crc4 = c ^ {28'd0, d};
            for (k = 0; k < 4; k = k + 1) crc4 = {1'b0, crc4[31:1]} ^ (crc4[0] ? 32'hEDB8_8320 : 32'd0);
        end
    endfunction

    wire escribir = pedir & (&bytes);
    wire leer     = pedir & (bytes == 4'd0);

    // ---- Lado del núcleo. Cada aviso entre dos relojes es un bit que cambia; apagado, todos quedan en 0
    reg  [4:0]  chip;
    reg         suelta_t, envia_t;
    reg  [10:0] envia_n;
    reg  [8:0]  lee_p, mete_p;
    reg         llego_t = 1'b0, hecho_t = 1'b0;
    reg  [10:0] llego_n = 11'd0;
    (* ASYNC_REG = "TRUE" *) reg [1:0] llego_s, hecho_s;
    wire        hay      = chip[4] & (llego_s[1] ^ suelta_t);
    wire        enviando = chip[4] & (hecho_s[1] ^ envia_t);

    reg [31:0] llega_mem [0:511];
    (* ram_style = "distributed" *) reg [31:0] sale_mem [0:383];
    reg [31:0] llega_dato;
    wire [8:0] lee_sig = (escribir & (indice == 2'd0)) ? 9'd0 : lee_p + {8'd0, leer & (indice == 2'd1)};
    always @(posedge clk) begin
        llega_dato <= llega_mem[lee_sig];
        if (escribir & (indice == 2'd1)) sale_mem[mete_p] <= dato;
        llego_s <= {llego_s[0], llego_t};
        hecho_s <= {hecho_s[0], hecho_t};
        if (!rst_n) begin
            chip     <= 5'd0;
            suelta_t <= 1'b0;
            envia_t  <= 1'b0;
            envia_n  <= 11'd0;
            lee_p    <= 9'd0;
            mete_p   <= 9'd0;
        end else begin
            lee_p <= lee_sig;
            if (escribir) case (indice)
                2'd0: suelta_t <= suelta_t ^ hay;
                2'd1: mete_p <= mete_p + 9'd1;
                2'd2: begin
                    if (!enviando) begin
                        envia_n <= dato[10:0];
                        envia_t <= ~envia_t;
                    end
                    mete_p <= 9'd0;
                end
                default: chip <= dato[4:0];
            endcase
            if (!chip[4]) begin
                suelta_t <= 1'b0;
                envia_t  <= 1'b0;
            end
        end
    end
    assign {phy_rst_n, mdio_manda, mdio_sale, mdc} = chip[3:0];
    always @(*) begin
        case (indice)
            2'd0:    leido = {hay, enviando, 19'd0, llego_n};
            2'd1:    leido = llega_dato;
            2'd3:    leido = {30'd0, mdio_entra, 1'b0};
            default: leido = 32'd0;
        endcase
    end

    // ---- Lo que llega, medio byte por ciclo: tras el preámbulo (5) y su fin (D), los bytes, el medio bajo primero
    (* ASYNC_REG = "TRUE" *) reg [1:0] recibe_s = 2'b00, suelta_s = 2'b00;
    reg  [3:0]  rd;
    reg         dv, dentro, tira;          // tira: la trama anterior no se ha soltado, o esta es muy larga
    reg  [11:0] medios;
    reg  [27:0] junta;
    reg  [31:0] rcrc;
    always @(negedge rxc) begin
        recibe_s <= {recibe_s[0], chip[4]};
        suelta_s <= {suelta_s[0], suelta_t};
        rd <= rxd;
        dv <= rx_dv;
        if (dentro & dv & ~tira & (&medios[2:0])) llega_mem[medios[11:3]] <= {rd, junta};
        if (!recibe_s[1]) begin
            dentro  <= 1'b0;
            tira    <= 1'b0;
            llego_t <= 1'b0;
        end else if (!dv) begin
            dentro <= 1'b0;
            tira   <= llego_t ^ suelta_s[1];
            // El residuo de una trama con su CRC bien es siempre este
            if (dentro & ~tira & ~medios[0] & (rcrc == 32'hDEBB_20E3)) begin
                llego_n <= medios[11:1] - 11'd4;
                llego_t <= ~llego_t;
                tira    <= 1'b1;
            end
        end else if (!dentro) begin
            medios <= 12'd0;
            rcrc   <= 32'hFFFF_FFFF;
            if (rd == 4'hD) dentro <= 1'b1;
            else if (rd != 4'h5) tira <= 1'b1;
        end else begin
            junta  <= {rd, junta[27:4]};
            rcrc   <= crc4(rcrc, rd);
            medios <= medios + 12'd1;
            if (&medios) tira <= 1'b1;
        end
    end

    // ---- Lo que sale: 16 medios de preámbulo, los datos, 8 de CRC y 24 de silencio, cada uno de cuatro ciclos
    (* ASYNC_REG = "TRUE" *) reg [1:0] manda_s = 2'b00, envia_s = 2'b00;
    reg  [1:0]  fase = 2'd0, paso;
    reg  [11:0] va;
    reg  [31:0] tcrc;
    reg  [3:0]  medio;
    wire [31:0] palabra = sale_mem[va[11:3]];
    always @(posedge ui_clk) begin
        manda_s <= {manda_s[0], chip[4]};
        envia_s <= {envia_s[0], envia_t};
        fase    <= fase + 2'd1;
        txc     <= ~fase[1];
        medio   <= palabra[4*va[2:0] +: 4];
        if (!manda_s[1]) begin
            paso    <= 2'd0;
            va      <= 12'd0;
            hecho_t <= 1'b0;
            tx_en   <= 1'b0;
            txd     <= 4'd0;
        end else if (&fase) begin
            tx_en <= 1'b0;
            txd   <= 4'd0;
            va    <= va + 12'd1;
            case (paso)
                2'd0: begin
                    tcrc <= 32'hFFFF_FFFF;
                    if (envia_s[1] ^ hecho_t) begin
                        tx_en <= 1'b1;
                        txd   <= (va == 12'd15) ? 4'hD : 4'h5;
                        if (va == 12'd15) begin paso <= 2'd1; va <= 12'd0; end
                    end else va <= 12'd0;
                end
                2'd1: begin
                    tx_en <= 1'b1;
                    txd   <= medio;
                    tcrc  <= crc4(tcrc, medio);
                    if (va == {envia_n, 1'b0} - 12'd1) begin paso <= 2'd2; va <= 12'd0; end
                end
                2'd2: begin
                    tx_en <= 1'b1;
                    txd   <= ~tcrc[3:0];
                    tcrc  <= {4'd0, tcrc[31:4]};
                    if (va == 12'd7) begin paso <= 2'd3; va <= 12'd0; end
                end
                default: if (va == 12'd23) begin
                    paso    <= 2'd0;
                    va      <= 12'd0;
                    hecho_t <= ~hecho_t;
                end
            endcase
        end
    end
endmodule
