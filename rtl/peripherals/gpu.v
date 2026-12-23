`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// gpu: dibuja en la imagen de la DDR3 mientras el núcleo hace otra cosa: llena rectángulos, copia
// dibujos de un lugar de la imagen a otro y pinta tramos con textura y luz: las columnas de una
// pared, un piso o un techo en perspectiva. Va entre grafico y la MIG, y grafico pasa siempre
// primero: antes HDMI1, luego lo que escribe el núcleo y al final esto.
// - Núcleo (clk): cada escritura entra a una cola de 64, y si está llena, llena le pide esperar.
//   Los registros (cual) son: 1 el destino, 2 el origen, 3 el tamaño (ancho en 11:0, alto en
//   27:16), 4 llenar con el color 7:0, 5 copiar, 6 avisar, 7 cargar, 8 a 12 u, v, du, dv y dl y 13
//   pintar un tramo. El destino y el origen son bytes de la
//   imagen: el punto (x, y) de la imagen p está en p × 4 MiB + y × 2048 + x.
// - Copiar: 7:0 es el color transparente, si el bit 8 está en 1; el bit 9 lo voltea de izquierda a
//   derecha y el 10, de arriba a abajo; 15:12 es la escala, de 1 a 15 (0 es 1). El tamaño es el del
//   origen. Si el origen y el destino se enciman, el resultado no está definido.
// - Cargar: copia un rectángulo, desde el origen y de renglón en renglón, a la memoria de gpu, a partir
//   del byte 13:0: del 0 al 8191 son texturas y del 8192 al 10239 la tabla de luz, 8 niveles de 256.
// - Tramo: pinta tantos puntos como el ancho, hacia la derecha o, con el bit 9, hacia abajo. El punto k
//   tiene un factor f, que es k o, con el bit 10 (perspectiva), 65536 / d, con d de 1 a 511: empieza en
//   31:23 y sube de uno en uno, o baja con el bit 11. Su punto de la textura es (u + f × du, v + f × dv),
//   en 16.16 y dando la vuelta en cada orilla, y su nivel de luz, el entero con signo 22:19 más
//   f × dl / 65536, recortado de 0 a 7. Se pinta tabla[nivel][color]. La textura es la 16:12, contando
//   de 16 × 16 en 16 × 16; 18:17 es su lado: 0, 16; 1, 32; 2, 64 puntos. 8:0, el transparente, como en
//   copiar, y se compara antes de la luz.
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
    input  wire [3:0]   cual,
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
    localparam [3:0] DESTINO = 4'd1, ORIGEN = 4'd2, TAMANO = 4'd3, LLENAR = 4'd4, COPIAR = 4'd5, AVISAR = 4'd6,
                     CARGAR = 4'd7, U = 4'd8, V = 4'd9, DU = 4'd10, DV = 4'd11, DL = 4'd12, TRAMO = 4'd13;

    // =========================================================== Núcleo (clk)
    wire        vacia;
    wire [35:0] orden;
    wire        sacar;
    cola #(.ANCHO(36), .BITS(6), .MEMORIA("distributed")) u_cola (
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
    reg  [31:0]  op;                        // Las opciones de la orden; en llenar, op[7:0] es el color
    reg          llenando, cargando, tramo; // Si no es ninguna, copiar
    // Llenar
    reg  [22:0]  palabra, ultima;
    reg  [3:0]   fin;                       // Último byte de la última palabra
    reg          primera;
    // Copiar, cargar y los tramos: punto por punto
    reg  [26:0]  o, d;
    reg  [11:0]  puntos;                    // Del origen, los que faltan en el renglón
    reg  [3:0]   rep, rep_fila;             // Veces que falta repetir este punto y este renglón
    reg          c_vale;                    // La palabra de 16 bytes del origen que se tiene
    reg  [22:0]  c_dir;
    reg  [127:0] c_dato;
    reg  [15:0]  b_bytes;                   // La del destino, que se junta antes de escribirla
    reg  [22:0]  b_dir;
    reg  [127:0] b_dato;

    wire [3:0]   escala = (tramo | op[15:12] == 4'd0) ? 4'd1 : op[15:12];
    wire         w_libre = ~w_hay | w_pasa;
    wire [26:0]  d_final = d_fila + {15'd0, ancho} - 27'd1;
    wire         esta   = c_vale & c_dir == o[26:4];
    wire [7:0]   punto  = c_dato[8 * o[3:0] +: 8];
    reg  [8:1]   t_vale;                    // El tramo sale de su tubería, abajo
    reg  [7:0]   t_punto;
    reg          t_pinta;
    wire [7:0]   color  = tramo ? t_punto : punto;
    wire         pinta  = tramo ? t_pinta : ~cargando & ~(op[8] & punto == op[7:0]);
    wire         cambia = b_bytes != 16'd0 & b_dir != d[26:4];    // Hay que escribir la anterior
    wire         cabe   = ~cambia | w_libre;
    wire         avanza = estado == COPIA & (tramo ? t_vale[8] : esta) & cabe;
    wire         ult_punto = rep == 4'd1 & puntos == 12'd1;
    wire [15:0]  desde  = primera ? 16'hFFFF << d_fila[3:0] : 16'hFFFF;
    wire [15:0]  hasta  = palabra == ultima ? 16'hFFFF >> (4'd15 - fin) : 16'hFFFF;

    // Los registros salen de la cola en un ciclo; llenar y copiar, al terminar. Entre dos avisos
    // pasan 8 ciclos, para que clk vea cada cambio
    reg  [2:0]   pausa;
    wire         dibuja = orden[35:32] == LLENAR | orden[35:32] == COPIAR | orden[35:32] == CARGAR | orden[35:32] == TRAMO;
    wire         espera = orden[35:32] == AVISAR & pausa != 3'd0;
    assign sacar = ui_rst_n & (dibuja ? estado == VACIA & b_bytes == 16'd0 & w_libre : ~vacia & estado == LIBRE & ~espera);

    // =========================================================== Tramos (ui_clk)
    // Una tubería de 8 pasos, que avanza entera cuando su salida está vacía o cabe en la DDR3
    reg  [21:0]  u0, v0, du, dv;            // 6.16: lo de arriba no cambia el punto de la textura
    reg  [15:0]  dl;
    reg  [13:0]  m_dir;                     // Lugar de la memoria de gpu que se carga
    reg  [11:0]  t_k, t_faltan;
    reg  [8:0]   t_d;
    reg  [15:0]  t_f, t_f2;
    reg  signed [38:0] mu, mv;
    reg  signed [33:0] ml, pl;
    reg  [21:0]  pu, pv;
    reg  [2:0]   nivel, nivel_2;
    reg  [7:0]   tex_q, tex_r, luz_q;
    reg          pinta_7;
    wire         t_ce = tramo & estado == COPIA & (~t_vale[8] | cabe);

    (* rom_style = "distributed" *) reg [15:0] inverso [0:511];
    (* ram_style = "block" *) reg [7:0] texturas [0:8191];
    (* ram_style = "distributed" *) reg [7:0] luces [0:2047];
    integer n;
    initial for (n = 0; n < 512; n = n + 1) inverso[n] = n < 2 ? 16'hFFFF : 65536 / n;

    // La textura de 64 × 64 empieza en un múltiplo de 16 de las de 16 × 16, y la de 32 × 32, de 4
    wire [12:0]  t_dir = op[18] ? {op[16], pv[21:16], pu[21:16]}
                       : op[17] ? {op[16:14], pv[20:16], pu[20:16]} : {op[16:12], pv[19:16], pu[19:16]};
    wire         m_pone = avanza & cargando;
    always @(posedge ui_clk) if (m_pone & ~m_dir[13]) texturas[m_dir[12:0]] <= punto;
    always @(posedge ui_clk) if (m_pone & m_dir[13])  luces[m_dir[10:0]] <= punto;
    always @(posedge ui_clk) begin
        if (t_ce) begin
            t_f     <= op[10] ? inverso[t_d] : {4'd0, t_k};                         // 1
            t_f2    <= t_f;                                                         // 2
            mu      <= $signed(du) * $signed({1'b0, t_f2});                         // 3
            mv      <= $signed(dv) * $signed({1'b0, t_f2});
            ml      <= $signed({1'b0, dl}) * $signed({1'b0, t_f2});
            pu      <= mu[21:0] + u0;                                               // 4
            pv      <= mv[21:0] + v0;
            pl      <= ml + $signed({op[22:19], 16'd0});
            tex_q   <= texturas[t_dir];                                             // 5
            nivel   <= pl[33] ? 3'd0 : (pl[32:19] != 14'd0) ? 3'd7 : pl[18:16];
            tex_r   <= tex_q;                                                       // 6
            nivel_2 <= nivel;
            luz_q   <= luces[{nivel_2, tex_r}];                                     // 7
            pinta_7 <= ~(op[8] & tex_r == op[7:0]);
            t_punto <= luz_q;                                                       // 8
            t_pinta <= pinta_7;
        end
    end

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
            tramo    <= 1'b0;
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
                LIBRE: if (!vacia) case (orden[35:32])
                    DESTINO: destino <= orden[26:0];
                    ORIGEN:  origen  <= orden[26:0];
                    TAMANO:  {alto, ancho} <= {orden[27:16], orden[11:0]};
                    U:       u0 <= orden[21:0];
                    V:       v0 <= orden[21:0];
                    DU:      du <= orden[21:0];
                    DV:      dv <= orden[21:0];
                    DL:      dl <= orden[15:0];
                    LLENAR, COPIAR, CARGAR, TRAMO: begin
                        op       <= orden[35:32] == CARGAR ? 32'd0 : orden[31:0];
                        m_dir    <= orden[13:0];
                        llenando <= orden[35:32] == LLENAR;
                        cargando <= orden[35:32] == CARGAR;
                        tramo    <= orden[35:32] == TRAMO;
                        d_fila   <= destino;
                        filas    <= orden[35:32] == TRAMO ? 12'd1 : alto;
                        c_vale   <= 1'b0;
                        estado   <= (ancho == 12'd0 || (alto == 12'd0 && orden[35:32] != TRAMO)) ? VACIA : PREPARA;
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
                    t_vale  <= 8'd0;
                    t_k     <= 12'd0;
                    t_d     <= op[31:23];
                    t_faltan <= ancho;
                    estado  <= llenando ? LLENA : COPIA;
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
                    if (t_ce) begin
                        t_vale <= {t_vale[7:1], t_faltan != 12'd0};
                        if (t_faltan != 12'd0) t_faltan <= t_faltan - 12'd1;
                        t_k    <= t_k + 12'd1;
                        t_d    <= op[11] ? t_d - 9'd1 : t_d + 9'd1;
                    end
                    if (!tramo && !esta && !l_hay && !l_espera) begin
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
                            b_dato[8 * d[3:0] +: 8] <= color;
                            b_dir <= d[26:4];
                        end
                        d     <= d + (tramo & op[9] ? 27'd2048 : 27'd1);
                        m_dir <= m_dir + 14'd1;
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
