`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// producto: multiplica un renglón de pesos por un vector y suma, 16 de una vez. Es la cuenta que más se repite en una red
// de neuronas: al núcleo le cuesta 4 ciclos por peso; con esto, 16 pesos cuestan un lw y un sw. Cada peso va en 2 bits y vale
// -3, -1, 1 o 3; cada valor del vector, en 8 con signo.
//
// Cuatro palabras del bus externo, de 0x2000_0090 a 0x2000_009C:
//   0: VECTOR  escribir mete los cuatro valores que siguen
//   1: PESOS   escribir multiplica los 16 que siguen por los 16 valores que les tocan. Al acabar el renglón, el siguiente
//              peso empieza otro
//   2: SUMA    leer da la del último renglón. Está lista un ciclo después de su último peso
//   3: LARGO   escribir dice de cuántos grupos de 16 es el vector, de 1 a 16, y empieza uno nuevo
//
// El peso se guarda al final del ciclo que lo escribe; en el que sigue se multiplica y se suma. El núcleo no espera nunca.
// -----------------------------------------------------------------------------
module producto (
    input  wire        clk,
    input  wire        rst_n,
    input  wire        pedir,          // En este ciclo le hablan
    input  wire [1:0]  indice,
    input  wire [3:0]  bytes,
    input  wire [31:0] dato,
    output wire [31:0] leido
);
    wire escribe = pedir & (bytes == 4'b1111);

    // ---- El vector, en cuatro memorias de 32 bits: se escriben de una en una y se leen las cuatro
    reg  [3:0]   ultimo;               // El último grupo
    reg  [5:0]   pone;                 // Dónde va la palabra que sigue
    reg  [3:0]   grupo;                // Y qué valores les tocan a los pesos que siguen
    wire [127:0] valores;
    genvar k;
    generate
        for (k = 0; k < 4; k = k + 1) begin : banco
            (* ram_style = "distributed" *) reg [31:0] mem [0:15];
            always @(posedge clk) if (escribe & (indice == 2'd0) & (pone[1:0] == k)) mem[pone[5:2]] <= dato;
            assign valores[32 * k +: 32] = mem[grupo];
        end
    endgenerate

    // ---- Los 16 productos: el valor o su triple, y a los negativos se les voltean los bits; el 1 que les falta se suma al final
    reg  [31:0] pesos;
    reg         hay;
    wire [10:0] parte [0:15];
    wire [15:0] resta;
    generate
        for (k = 0; k < 16; k = k + 1) begin : por
            wire signed [7:0]  v = valores[8 * k +: 8];
            wire signed [10:0] m = (pesos[2 * k + 1] == pesos[2 * k]) ? {{3{v[7]}}, v} + {{2{v[7]}}, v, 1'b0} : {{3{v[7]}}, v};
            assign resta[k] = ~pesos[2 * k + 1];
            assign parte[k] = m ^ {11{resta[k]}};
        end
    endgenerate
    reg signed [13:0] total;           // 16 × 3 × 128, a lo más
    integer i;
    always @* begin
        total = 14'sd0;
        for (i = 0; i < 16; i = i + 1) total = total + $signed(parte[i]) + $signed({1'b0, resta[i]});
    end

    reg signed [17:0] suma;            // 256 × 3 × 128
    reg               primero;         // El que sigue empieza un renglón
    always @(posedge clk) begin
        hay   <= escribe & (indice == 2'd1);
        pesos <= dato;
        if (hay) begin
            suma    <= (primero ? 18'sd0 : suma) + total;
            primero <= (grupo == ultimo);
            grupo   <= (grupo == ultimo) ? 4'd0 : grupo + 4'd1;
        end
        if (escribe & (indice == 2'd0)) pone <= pone + 6'd1;
        if (escribe & (indice == 2'd3)) begin
            ultimo  <= dato[3:0] - 4'd1;
            pone    <= 6'd0;
            grupo   <= 4'd0;
            primero <= 1'b1;
        end
        if (!rst_n) begin
            {hay, pone, grupo} <= 11'd0;
            ultimo  <= 4'd15;
            primero <= 1'b1;
            suma    <= 18'sd0;
        end
    end
    assign leido = {32{pedir & (indice == 2'd2)}} & {{14{suma[17]}}, suma};
endmodule
