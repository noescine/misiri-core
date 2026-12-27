`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// sdram: la memoria de la imagen del chip, en lugar de la DDR3 de la placa: dos SDRAM comunes de 3.3 V, de 64 MB
// (32M × 16), una al lado de la otra: reciben las mismas órdenes y cada una da la mitad de los 32 bits. Por dentro
// habla como la MIG de Xilinx: órdenes de 16 bytes, que se contestan en orden; aquí el dato de una escritura entra
// junto con su orden.
//
// - Cada orden es una ráfaga de 4. Una fila de las memorias guarda dos renglones de la imagen, de 2048 bytes, y se
//   queda abierta: seguir en ellos cuesta solo los 4 ciclos de cada ráfaga. Mientras una pasa, la orden que sigue ya
//   cierra y abre la fila de su banco.
// - Los dos renglones que siguen van en otro banco, y los mismos de otra imagen, también: así la gpu copia de una a
//   otra, o usa su Z, sin cerrar filas.
// - Ciclos, a 74.25 MHz y con latencia de 2: de abrir a leer, 2; de cerrar a abrir, 2; entre leer y escribir, 3 más
//   que la ráfaga. Un refresco cada 7.7 us, cuando se vacían las órdenes.
// - Su reloj es clk volteado: todo lo que sale cambia medio ciclo antes de que suba, y lo que llega, a más tardar
//   6 ns después de su flanco anterior, se toma en la subida de clk_lee.
// - clk_lee es el reloj de la SDRAM un poco después: tarda en salir por su pata, y el dato en volver.
// -----------------------------------------------------------------------------
module sdram #(
    parameter PAUSA    = 15000,             // Ciclos antes de la primera orden al encender: 200 us
    parameter REFRESCO = 572                // Entre refrescos: son 8,192 cada 64 ms
)(
    input  wire         clk,
    input  wire         clk_lee,
    input  wire         rst_n,
    output reg          lista,              // Ya se puede usar

    input  wire         pide,               // Una orden; entra si puede está en 1
    input  wire         pide_leer,
    input  wire [25:3]  pide_dir,           // En palabras de 16 bits: imagen, renglón y 16 bytes de los 2048
    input  wire [127:0] pide_dato,
    input  wire [15:0]  pide_tapa,          // 1: ese byte no se escribe
    output wire         puede,
    output reg  [127:0] leido,
    output reg          llego,

    output reg  [12:0]  a,                  // A las dos memorias; su CS# va fijo a tierra
    output reg  [1:0]   ba,
    output reg          ras_n,
    output reg          cas_n,
    output reg          we_n,
    output reg  [3:0]   dqm,
    output reg  [31:0]  dq_sale,
    output reg          dq_maneja,
    input  wire [31:0]  dq_entra
);
    localparam [2:0] NADA = 3'b111, ABRE = 3'b011, LEE = 3'b101, ESCRIBE = 3'b100, CIERRA = 3'b010, REFRESCA = 3'b001, MODO = 3'b000;

    // ---- La orden que va y la que sigue
    reg          hay, hay_s, leer, leer_s;
    reg          va;                        // La primera ya salió: su ráfaga está pasando
    reg  [1:0]   faltan;
    reg  [25:3]  dir, dir_s;
    reg  [127:0] dato, dato_s;
    reg  [15:0]  tapa, tapa_s;
    reg          toca;                      // Toca un refresco: no entran más
    assign       puede = lista & ~hay_s & ~toca;
    wire         acaba = va & (faltan == 2'd1);

    // El banco: el renglón, cruzado con la imagen
    wire [1:0]   b   = dir[12:11]   ^ dir[22:21];
    wire [1:0]   b_s = dir_s[12:11] ^ dir_s[22:21];

    // ---- Las filas abiertas
    reg  [3:0]   abierta;
    reg  [12:0]  fila [0:3];
    reg          abriendo;                  // La que se abrió en el ciclo anterior todavía no se puede usar
    reg  [1:0]   abriendo_b;
    wire         esta   = abierta[b]   & (fila[b]   == dir[25:13]);
    wire         esta_s = abierta[b_s] & (fila[b_s] == dir_s[25:13]);

    // ---- Qué sale en este ciclo
    reg  [2:0]   espera;                    // Ciclos antes de poder abrir o cerrar
    reg  [2:0]   gira;                      // Ciclos antes de que el bus, después de una lectura, quede libre para escribir
    wire         dale   = lista & hay & ~va & esta & (leer | (gira == 3'd0));
    wire         falta  = hay & ~va & ~esta;
    wire         falta_s = hay_s & ~esta_s & (b_s != b);      // El banco de la primera no se toca hasta que acabe
    wire [1:0]   bf     = falta ? b : b_s;
    wire         mueve  = lista & ~dale & (espera == 3'd0) & (falta | falta_s);

    // ---- Encender y refrescar: cerrar todo, refrescar (8 veces al encender) y, la primera vez, poner el modo
    reg  [13:0]  reloj;
    reg          cierra_todo;
    reg  [3:0]   refrescos;                 // Los que faltan
    reg          modo;
    wire         libre  = ~hay & ~hay_s & (espera == 3'd0);

    always @(posedge clk) begin
        {ras_n, cas_n, we_n} <= NADA;
        a          <= {3'd0, dir[10:3], 2'd0};                // La columna; A10 en 0: la fila se queda abierta
        ba         <= b;
        dq_sale    <= dato[31:0];
        dqm        <= tapa[3:0] & {4{(dale | va) & ~leer}};
        dq_maneja  <= (dale | va) & ~leer;
        abriendo   <= 1'b0;
        abriendo_b <= bf;
        if (abriendo) abierta[abriendo_b] <= 1'b1;
        if (espera != 3'd0) espera <= espera - 3'd1;
        if (gira != 3'd0) gira <= gira - 3'd1;
        reloj <= reloj + 14'd1;

        if (!hay | acaba) begin                               // La que sigue pasa a ser la primera
            {hay, leer, dir, dato, tapa} <= {hay_s, leer_s, dir_s, dato_s, tapa_s};
            hay_s <= 1'b0;
            va    <= 1'b0;
        end else if (dale | va) begin
            va     <= 1'b1;
            faltan <= va ? faltan - 2'd1 : 2'd3;
            dato   <= dato >> 32;
            tapa   <= tapa >> 4;
        end
        if (acaba & ~leer) espera <= 3'd1;                    // Lo último que se escribió pide dos ciclos antes de cerrar
        if (pide & puede) {hay_s, leer_s, dir_s, dato_s, tapa_s} <= {1'b1, pide_leer, pide_dir, pide_dato, pide_tapa};

        if (dale) begin
            {ras_n, cas_n, we_n} <= leer ? LEE : ESCRIBE;
            if (leer) gira <= 3'd6;
        end else if (mueve) begin
            {ras_n, cas_n, we_n} <= abierta[bf] ? CIERRA : ABRE;
            ba     <= bf;
            a      <= abierta[bf] ? 13'd0 : falta ? dir[25:13] : dir_s[25:13];
            espera <= 3'd1;
            abierta[bf] <= 1'b0;
            if (!abierta[bf]) begin
                fila[bf] <= falta ? dir[25:13] : dir_s[25:13];
                abriendo <= 1'b1;
            end
        end

        if (reloj == (lista ? REFRESCO - 1 : PAUSA - 1)) begin
            reloj <= 14'd0;
            toca  <= 1'b1;
            if (!lista & ~toca) {cierra_todo, refrescos, modo} <= {1'b1, 4'd8, 1'b1};
        end
        if (lista & toca & libre & ~cierra_todo & (refrescos == 4'd0)) {cierra_todo, refrescos} <= {1'b1, 4'd1};
        if (libre & (cierra_todo | (refrescos != 4'd0) | modo)) begin
            if (cierra_todo) begin
                {ras_n, cas_n, we_n} <= CIERRA;
                a           <= 13'h0400;
                abierta     <= 4'd0;
                cierra_todo <= 1'b0;
                espera      <= 3'd1;
            end else if (refrescos != 4'd0) begin
                {ras_n, cas_n, we_n} <= REFRESCA;
                refrescos   <= refrescos - 4'd1;
                espera      <= 3'd5;
                if (refrescos == 4'd1 & ~modo) toca <= 1'b0;
            end else begin
                {ras_n, cas_n, we_n} <= MODO;
                a           <= 13'h0022;                      // Ráfagas de 4 en orden, con latencia de 2
                ba          <= 2'd0;
                modo        <= 1'b0;
                espera      <= 3'd2;
                lista       <= 1'b1;
                toca        <= 1'b0;
            end
        end

        if (!rst_n) begin
            {hay, hay_s, va, toca, lista, abriendo, cierra_todo, modo, dq_maneja} <= 9'd0;
            refrescos <= 4'd0;
            reloj     <= 14'd0;
            espera    <= 3'd0;
            gira      <= 3'd0;
            abierta   <= 4'd0;
        end
    end

    // ---- Lo que se lee: cada dato pasa por la subida de clk_lee y se junta con los otros tres
    reg  [31:0] dq_baja;
    reg  [5:0]  van;                        // Desde que salió cada lectura
    always @(posedge clk_lee) dq_baja <= dq_entra;
    always @(posedge clk) begin
        van   <= {van[4:0], dale & leer};
        llego <= van[5];
        if (van[5:2] != 4'd0) leido <= {dq_baja, leido[127:32]};
        if (!rst_n) {van, llego} <= 7'd0;
    end
endmodule
