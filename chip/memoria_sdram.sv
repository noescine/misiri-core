`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// memoria_sdram: una SDRAM de 64 MB (32M x 16) para simular, con los peores tiempos de las comunes de 143 MHz
// (IS42S16320F-7, AS4C32M16SB-7). Contesta con latencia de 2 y ráfagas de 8, y apunta en faltas cada regla de su
// hoja que no se le respete, menos en el primer microsegundo, antes del reset. Mientras sus datos no valen, saca
// basura.
// -----------------------------------------------------------------------------
module memoria_sdram (
    input  wire        clk, cke, cs_n, ras_n, cas_n, we_n,
    input  wire [1:0]  ba, dqm,
    input  wire [12:0] a,
    inout  wire [15:0] dq
);
    localparam real tRCD = 20, tRP = 20, tRAS = 45, tRC = 67.5, tRFC = 70, tRRD = 15, tWR = 15, tMRD = 15, tAC = 6, tOH = 2.5,
                    tIS = 1.5, tIH = 1, PAUSA = 200_000, REFRESCO = 7812.5;

    reg [15:0] mem [0:33554431];
    integer    faltas = 0, refrescos = 0, encendido = 0;     // encendido: 1, cerradas todas; 2, ya tiene modo
    function automatic void mal(input [8*40-1:0] que);
        if ($realtime > 1000) faltas = faltas + 1;
        if (faltas > 0 && faltas < 10) $display("memoria_sdram: %0s en %0t", que, $realtime);
    endfunction

    // ---- Que todo llegue a tiempo y no se mueva con el flanco
    wire [21:0] ordenes = {cke, cs_n, ras_n, cas_n, we_n, ba, dqm, a};
    realtime    sube = -1000, cambio = 0, cambio_dq = 0;
    reg         escribe = 0;
    always @(ordenes) begin cambio = $realtime; if (cambio - sube < tIH) mal("orden sin sostener"); end
    always @(dq) begin cambio_dq = $realtime; if (escribe && cambio_dq - sube < tIH) mal("dato sin sostener"); end

    // ---- Las reglas y lo guardado
    reg  [3:0]  abierta = 0;
    reg  [12:0] fila [0:3];
    realtime    abre_t [0:3], cierra_t [0:3], dato_t [0:3], ultima_abre = -1000, refresca_t = -1000, modo_t = -1000, primer_refresco = 0;
    integer     lee_n = 0, esc_n = 0;                        // Cuántas palabras faltan de cada ráfaga
    reg  [24:0] dir;
    reg  [1:0]  tapa_antes = 0, b_lee, b_esc;
    reg         saca = 0;
    reg  [15:0] saca_dato, saca_que;
    integer     k;
    initial for (k = 0; k < 4; k = k + 1) begin abre_t[k] = -1000; cierra_t[k] = -1000; dato_t[k] = -1000; end

    always @(posedge clk) begin
        sube = $realtime;
        if (sube > 0 && cke !== 1'b1 && encendido != 0) mal("cke abajo");
        if (sube - cambio < tIS) mal("orden sin preparar");
        // Lo que sale tras este flanco vale en el que sigue
        saca = lee_n > 0;
        if (saca) begin
            saca_dato = mem[dir];
            saca_que  = {{8{tapa_antes[1]}}, {8{tapa_antes[0]}}};
            dir       = {dir[24:3], dir[2:0] + 3'd1};
            lee_n     = lee_n - 1;
        end
        tapa_antes = dqm;
        if (!cs_n && sube > 1000) case ({ras_n, cas_n, we_n})
            3'b011: begin                                    // Abrir
                if (encendido != 2) mal("abrir sin encender");
                if (abierta[ba]) mal("abrir lo abierto");
                if (sube - cierra_t[ba] < tRP) mal("tRP");
                if (sube - abre_t[ba] < tRC) mal("tRC");
                if (sube - ultima_abre < tRRD) mal("tRRD");
                if (sube - refresca_t < tRFC) mal("tRFC al abrir");
                if (sube - modo_t < tMRD) mal("tMRD");
                abierta[ba] = 1; fila[ba] = a; abre_t[ba] = sube; ultima_abre = sube;
            end
            3'b101, 3'b100: begin                            // Leer o escribir
                if (!abierta[ba]) mal("usar un banco cerrado");
                if (sube - abre_t[ba] < tRCD) mal("tRCD");
                if (a[10] || a[2:0] != 0) mal("columna");
                if (lee_n > 0 || esc_n > 0) mal("ráfaga cortada");
                if (!we_n && saca) mal("escribir encima de lo que se lee");
                dir = {fila[ba], ba, a[9:0]};
                if (we_n) begin lee_n = 8; b_lee = ba; end else begin esc_n = 8; b_esc = ba; end
            end
            3'b010: begin                                    // Cerrar
                if (a[10] ? abierta != 0 && (sube - ultima_abre < tRAS) : sube - abre_t[ba] < tRAS) mal("tRAS");
                for (k = 0; k < 4; k = k + 1) if (a[10] || k == ba) begin
                    if (sube - dato_t[k] < tWR || (esc_n > 0 && b_esc == k)) mal("tWR");
                    if (lee_n > 0 && b_lee == k) mal("cerrar lo que se lee");
                    if (abierta[k] || a[10]) cierra_t[k] = sube;
                    abierta[k] = 0;
                end
                if (a[10] && encendido == 0) begin
                    encendido = 1;
                    if (sube < PAUSA) mal("encender sin esperar");
                end
            end
            3'b001: begin                                    // Refrescar
                if (abierta != 0 || encendido == 0) mal("refrescar con algo abierto");
                for (k = 0; k < 4; k = k + 1) if (sube - cierra_t[k] < tRP) mal("tRP al refrescar");
                if (sube - refresca_t < tRFC) mal("tRFC");
                if (refrescos > 8 && sube - refresca_t > 2 * REFRESCO) mal("refresco tarde");
                refrescos = refrescos + 1; refresca_t = sube;
                if (refrescos == 8) primer_refresco = sube;
            end
            3'b000: begin                                    // El modo
                if (abierta != 0 || refrescos < 8) mal("modo antes de tiempo");
                if (sube - refresca_t < tRFC) mal("tRFC al poner el modo");
                if (a != 13'h023 || ba != 0) mal("modo");
                encendido = 2; modo_t = sube;
            end
            3'b110: mal("orden de cortar");
            default: ;
        endcase
        escribe = esc_n > 0;
        if (escribe) begin
            if (sube - cambio_dq < tIS) mal("dato sin preparar");
            if (^dq === 1'bx) mal("dato sin valor");
            if (!dqm[0]) mem[dir][7:0]  = dq[7:0];
            if (!dqm[1]) mem[dir][15:8] = dq[15:8];
            dir = {dir[24:3], dir[2:0] + 3'd1};
            dato_t[b_esc] = sube;
            esc_n = esc_n - 1;
        end
    end

    // Si alcanzaron los refrescos: a lo más 7.8 us cada uno, en promedio
    function automatic bit fresca();
        fresca = (refrescos - 8) >= ($realtime - primer_refresco) / REFRESCO - 2;
    endfunction

    // ---- La salida: basura desde tOH después del flanco y hasta tAC
    reg         maneja = 0;
    reg  [15:0] sale = 0, tapado = 0;
    assign dq[7:0]  = maneja & ~tapado[0] ? sale[7:0]  : 8'bz;
    assign dq[15:8] = maneja & ~tapado[8] ? sale[15:8] : 8'bz;
    always @(posedge clk) begin
        #(tOH);
        if (maneja) sale = $urandom;
        #(tAC - tOH);
        maneja = saca;
        tapado = saca_que;
        sale   = saca_dato;
    end
endmodule
