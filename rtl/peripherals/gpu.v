`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// gpu: dibuja en la imagen de la DDR3 mientras el núcleo hace otra cosa: llena rectángulos y copia
// dibujos de un lugar de la imagen a otro. Va entre grafico y la MIG, y grafico pasa siempre
// primero: antes HDMI1, luego lo que escribe el núcleo y al final esto.
// - Núcleo (clk): cada escritura entra a una cola de 64, y si está llena, llena le pide esperar.
//   Los registros (cual) son: 1 el destino, 2 el origen, 3 el tamaño (ancho en 11:0, alto en
//   27:16), 4 llenar con el color 7:0, 5 copiar, 6 avisar. El destino y el origen son bytes de la
//   imagen: el punto (x, y) de la imagen p está en p × 4 MiB + y × 2048 + x.
// - Copiar: 7:0 es el color transparente, si el bit 8 está en 1; el bit 9 lo voltea de izquierda a
//   derecha y el 10, de arriba a abajo; 15:12 es la escala, de 1 a 15 (0 es 1). El tamaño es el del
//   origen. Si el origen y el destino se enciman, el resultado no está definido.
// - Una orden no sale de la cola hasta que la MIG aceptó todo lo suyo. ocupada baja cuando ya no
//   queda ninguna. avisar sube irq, que baja con ack.
// - DDR3 (ui_clk, 100 MHz): lo que el núcleo escribió en la imagen antes de una orden va antes. Entró
//   a la cola de grafico al menos un ciclo de clk antes que la orden a esta, y una orden tarda 4 en
//   pedir algo: para entonces grafico ya lo está pidiendo, y pasa primero hasta vaciar su cola. Al
//   revés no: para escribir encima de lo que dibuja esto, el programa espera a que ocupada baje.
// - Una escritura pide la orden y el dato en el mismo ciclo, y solo si la MIG acepta los dos: nunca
//   queda una a medias cuando grafico quiere pasar. Las lecturas van de una en una, y solo si
//   grafico no espera ninguna: la MIG contesta en orden, y la primera respuesta es la de quien pidió antes.
//   shortcut: una lectura a la vez son unos 45 ciclos por cada 16 puntos copiados; si copiar llega a
//   mandar en el tiempo de un programa, pedir la siguiente palabra por adelantado.
// -----------------------------------------------------------------------------
module gpu (
    input  wire         clk,
    input  wire         rst_n,
    input  wire         escribir,
    input  wire [2:0]   cual,
    input  wire [31:0]  dato,
    output wire         llena,
    output wire         ocupada,            // Queda algo por hacer
    output wire [6:0]   libres,             // Lugares en la cola, de 0 a 64
    output reg          irq,
    input  wire         ack,

    input  wire         ui_clk,
    input  wire         ui_rst_n,
    // De grafico, como si esto fuera la MIG
    input  wire [27:0]  g_addr,
    input  wire [2:0]   g_cmd,
    input  wire         g_en,
    output wire         g_rdy,
    input  wire [127:0] g_wdf_data,
    input  wire [15:0]  g_wdf_mask,
    input  wire         g_wdf_wren,
    output wire         g_wdf_rdy,
    output wire         g_rd_data_valid,    // El dato va directo de la MIG a los dos
    // A la MIG
    output wire [27:0]  app_addr,
    output wire [2:0]   app_cmd,
    output wire         app_en,
    input  wire         app_rdy,
    output wire [127:0] app_wdf_data,
    output wire         app_wdf_end,
    output wire [15:0]  app_wdf_mask,
    output wire         app_wdf_wren,
    input  wire         app_wdf_rdy,
    input  wire [127:0] app_rd_data,
    input  wire         app_rd_data_valid
);
    localparam [2:0] DESTINO = 3'd1, ORIGEN = 3'd2, TAMANO = 3'd3, LLENAR = 3'd4, COPIAR = 3'd5, AVISAR = 3'd6;

    // =========================================================== Núcleo (clk)
    wire        vacia;
    wire [34:0] orden;
    wire        sacar;
    cola #(.ANCHO(35), .BITS(6)) u_cola (
        .clk_a (clk),    .poner (escribir), .dato_a ({cual, dato}), .llena (llena),
        .clk_b (ui_clk), .sacar (sacar),    .dato_b (orden),        .vacia (vacia)
    );

    // Cuántas entraron y cuántas se terminaron, que cruza en código Gray. Como los punteros de la
    // cola, empiezan en 0 al configurarse la FPGA y no tienen reset
    reg  [6:0] entraron = 7'd0, hechas = 7'd0, hechas_g = 7'd0;
    (* ASYNC_REG = "TRUE" *) reg [6:0] hechas_1 = 7'd0, hechas_2 = 7'd0;
    wire [6:0] hechas_n;                    // hechas_2, en binario
    genvar i;
    generate for (i = 0; i < 7; i = i + 1) begin : binario
        assign hechas_n[i] = ^hechas_2[6:i];
    end endgenerate
    reg  [6:0] faltan = 7'd0;
    assign ocupada = faltan != 7'd0;
    assign libres  = 7'd64 - faltan;
    wire       entra = escribir & ~llena;
    always @(posedge clk) begin
        if (entra) entraron <= entraron + 7'd1;
        faltan   <= entraron + {6'd0, entra} - hechas_n;
        hechas_1 <= hechas_g;
        hechas_2 <= hechas_1;
    end

    reg avisos = 1'b0;                      // Cambia con cada aviso
    (* ASYNC_REG = "TRUE" *) reg [2:0] avisos_n = 3'b000;
    always @(posedge clk) begin
        avisos_n <= {avisos_n[1:0], avisos};
        irq      <= rst_n & ((avisos_n[2] ^ avisos_n[1]) | (irq & ~ack));
    end

    // =========================================================== Árbitro (ui_clk)
    // El motor pide con w_hay (escribir w_*) y con l_hay (leer l_dir); la escritura, que es de antes, va primero
    reg          w_hay, l_hay, l_espera;    // l_espera: la lectura ya se aceptó y no ha llegado
    reg  [22:0]  w_dir, l_dir;              // Palabras de 16 bytes
    reg  [127:0] w_dato;
    reg  [15:0]  w_bytes;
    reg  [7:0]   g_lee;                     // Lecturas de grafico que no han llegado
    wire         g_pide  = g_en | g_wdf_wren;
    wire         w_pasa  = w_hay & ~g_pide & app_rdy & app_wdf_rdy;
    wire         l_pide  = l_hay & ~w_hay & ~g_pide & g_lee == 8'd0;
    wire         l_pasa  = l_pide & app_rdy;
    wire         l_llega = l_espera & app_rd_data_valid;
    assign app_en       = g_en | w_pasa | l_pide;
    assign app_cmd      = g_pide ? g_cmd : {2'b00, ~w_hay};
    assign app_addr     = g_pide ? g_addr : {2'b00, w_hay ? w_dir : l_dir, 3'b000};
    assign app_wdf_wren = g_wdf_wren | w_pasa;
    assign app_wdf_end  = app_wdf_wren;
    assign app_wdf_data = g_pide ? g_wdf_data : w_dato;
    assign app_wdf_mask = g_pide ? g_wdf_mask : ~w_bytes;
    assign g_rdy        = app_rdy;
    assign g_wdf_rdy    = app_wdf_rdy;
    assign g_rd_data_valid = app_rd_data_valid & ~l_espera;
    always @(posedge ui_clk)
        if (!ui_rst_n) g_lee <= 8'd0;
        else           g_lee <= g_lee + {7'd0, g_en & g_cmd[0] & app_rdy} - {7'd0, g_rd_data_valid};

    // =========================================================== Motor (ui_clk)
    localparam [2:0] LIBRE = 3'd0, PREPARA = 3'd1, LLENA = 3'd2, COPIA = 3'd3, RENGLON = 3'd4, VACIA = 3'd5;
    reg  [2:0]   estado;
    reg  [26:0]  destino, origen, d_fila, o_fila;
    reg  [11:0]  ancho, alto, filas;        // filas: las que faltan, contando esta
    reg  [15:0]  op;                        // Las opciones de copiar; en llenar, op[7:0] es el color
    reg          copiando;
    // Llenar
    reg  [22:0]  palabra, ultima;
    reg  [3:0]   fin;                       // Último byte de la última palabra
    reg          primera;
    // Copiar: punto por punto
    reg  [26:0]  o, d;
    reg  [11:0]  puntos;                    // Del origen, los que faltan en el renglón
    reg  [3:0]   rep, rep_fila;             // Veces que falta repetir este punto y este renglón
    reg          c_vale;                    // La palabra de 16 bytes del origen que se tiene
    reg  [22:0]  c_dir;
    reg  [127:0] c_dato;
    reg  [15:0]  b_bytes;                   // La del destino, que se junta antes de escribirla
    reg  [22:0]  b_dir;
    reg  [127:0] b_dato;

    wire [3:0]   escala = op[15:12] == 4'd0 ? 4'd1 : op[15:12];
    wire         w_libre = ~w_hay | w_pasa;
    wire [26:0]  d_final = d_fila + {15'd0, ancho} - 27'd1;
    wire         esta   = c_vale & c_dir == o[26:4];
    wire [7:0]   punto  = c_dato[8 * o[3:0] +: 8];
    wire         pinta  = ~(op[8] & punto == op[7:0]);
    wire         cambia = b_bytes != 16'd0 & b_dir != d[26:4];    // Hay que escribir la anterior
    wire         avanza = estado == COPIA & esta & (~cambia | w_libre);
    wire         ult_punto = rep == 4'd1 & puntos == 12'd1;
    wire [15:0]  desde  = primera ? 16'hFFFF << d_fila[3:0] : 16'hFFFF;
    wire [15:0]  hasta  = palabra == ultima ? 16'hFFFF >> (4'd15 - fin) : 16'hFFFF;

    // Los registros salen de la cola en un ciclo; llenar y copiar, al terminar. Entre dos avisos
    // pasan 8 ciclos, para que clk vea cada cambio
    reg  [2:0]   pausa;
    wire         dibuja = orden[34:32] == LLENAR | orden[34:32] == COPIAR;
    wire         espera = orden[34:32] == AVISAR & pausa != 3'd0;
    assign sacar = ui_rst_n & (dibuja ? estado == VACIA & b_bytes == 16'd0 & w_libre : ~vacia & estado == LIBRE & ~espera);

    always @(posedge ui_clk) begin
        if (sacar) begin
            hechas   <= hechas + 7'd1;
            hechas_g <= (hechas + 7'd1) ^ ((hechas + 7'd1) >> 1);
        end
        if (!ui_rst_n) begin
            estado   <= LIBRE;
            w_hay    <= 1'b0;
            l_hay    <= 1'b0;
            l_espera <= 1'b0;
            c_vale   <= 1'b0;
            b_bytes  <= 16'd0;
            pausa    <= 3'd0;
        end else begin
            if (pausa != 3'd0) pausa <= pausa - 3'd1;
            if (w_pasa) w_hay <= 1'b0;
            if (l_pasa) begin
                l_hay    <= 1'b0;
                l_espera <= 1'b1;
            end
            if (l_llega) begin
                l_espera <= 1'b0;
                c_vale   <= 1'b1;
                c_dir    <= l_dir;
                c_dato   <= app_rd_data;
            end

            case (estado)
                LIBRE: if (!vacia) case (orden[34:32])
                    DESTINO: destino <= orden[26:0];
                    ORIGEN:  origen  <= orden[26:0];
                    TAMANO:  {alto, ancho} <= {orden[27:16], orden[11:0]};
                    LLENAR, COPIAR: begin
                        op       <= orden[15:0];
                        copiando <= orden[34:32] == COPIAR;
                        d_fila   <= destino;
                        filas    <= alto;
                        c_vale   <= 1'b0;
                        estado   <= (ancho == 12'd0 || alto == 12'd0) ? VACIA : PREPARA;
                    end
                    AVISAR:  if (!espera) begin
                        avisos <= ~avisos;
                        pausa  <= 3'd7;
                    end
                    default: ;
                endcase

                PREPARA: begin              // Volteado, empieza por el último punto o el último renglón
                    o_fila   <= origen + (op[10] ? {4'd0, alto - 12'd1, 11'd0} : 27'd0) + (op[9] ? {15'd0, ancho - 12'd1} : 27'd0);
                    rep_fila <= escala;
                    estado   <= RENGLON;
                end

                RENGLON: begin
                    palabra <= d_fila[26:4];
                    ultima  <= d_final[26:4];
                    fin     <= d_final[3:0];
                    primera <= 1'b1;
                    o       <= o_fila;
                    d       <= d_fila;
                    puntos  <= ancho;
                    rep     <= escala;
                    estado  <= copiando ? COPIA : LLENA;
                end

                LLENA: if (w_libre) begin
                    w_hay   <= 1'b1;
                    w_dir   <= palabra;
                    w_dato  <= {16{op[7:0]}};
                    w_bytes <= desde & hasta;
                    primera <= 1'b0;
                    palabra <= palabra + 23'd1;
                    if (palabra == ultima) begin
                        d_fila <= d_fila + 27'd2048;
                        filas  <= filas - 12'd1;
                        estado <= filas == 12'd1 ? VACIA : RENGLON;
                    end
                end

                COPIA: begin
                    if (!esta && !l_hay && !l_espera) begin
                        l_hay <= 1'b1;
                        l_dir <= o[26:4];
                    end
                    if (avanza) begin
                        if (cambia) begin
                            w_hay   <= 1'b1;
                            w_dir   <= b_dir;
                            w_dato  <= b_dato;
                            w_bytes <= b_bytes;
                            b_bytes <= 16'd0;
                        end
                        if (pinta) begin
                            b_bytes[d[3:0]] <= 1'b1;
                            b_dato[8 * d[3:0] +: 8] <= punto;
                            b_dir <= d[26:4];
                        end
                        d <= d + 27'd1;
                        if (rep == 4'd1) begin
                            rep    <= escala;
                            puntos <= puntos - 12'd1;
                            o      <= op[9] ? o - 27'd1 : o + 27'd1;
                        end else begin
                            rep <= rep - 4'd1;
                        end
                        if (ult_punto) begin
                            d_fila   <= d_fila + 27'd2048;
                            rep_fila <= rep_fila - 4'd1;
                            if (rep_fila == 4'd1) begin
                                rep_fila <= escala;
                                o_fila   <= op[10] ? o_fila - 27'd2048 : o_fila + 27'd2048;
                                filas    <= filas - 12'd1;
                            end
                            estado <= (rep_fila == 4'd1 && filas == 12'd1) ? VACIA : RENGLON;
                        end
                    end
                end

                VACIA: if (w_libre) begin   // Lo que quedó junto, y esperar a que la MIG acepte lo último
                    if (b_bytes != 16'd0) begin
                        w_hay   <= 1'b1;
                        w_dir   <= b_dir;
                        w_dato  <= b_dato;
                        w_bytes <= b_bytes;
                        b_bytes <= 16'd0;
                    end else begin
                        estado <= LIBRE;
                    end
                end

                default: estado <= LIBRE;
            endcase
        end
    end
endmodule
