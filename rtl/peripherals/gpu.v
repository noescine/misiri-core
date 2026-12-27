`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// gpu: dibuja en la imagen de la DDR3 mientras el núcleo hace otra cosa: llena rectángulos, copia
// dibujos de un lugar de la imagen a otro y pinta, con textura y luz, tramos (las columnas de una
// pared, un piso o un techo en perspectiva) y triángulos, que además pueden taparse por su Z. Va
// entre grafico y la MIG, y grafico pasa siempre primero: antes HDMI1, luego lo que escribe el
// núcleo y al final esto.
// - Núcleo (clk): cada escritura entra a una cola de 64, y si está llena, llena le pide esperar.
//   Los registros (cual) son: 1 el destino, 2 el origen, 3 el tamaño (ancho en 11:0, alto en
//   27:16), 4 llenar con el color 7:0, 5 copiar, 6 avisar, 7 cargar, 8 a 12 u, v, du, dv y dl, 13
//   pintar un tramo, 14 a 25 l, dly, xi, dxi, xd, dxd, duy, dvy, z, dz, dzy y la imagen de la Z, y
//   26 pintar medio triángulo. El destino y el origen son bytes de la imagen: el punto (x, y) de la
//   imagen p está en p × 4 MiB + y × 2048 + x.
// - Escribir en el 0 deja en 0 todos los registros. Esa orden entra sola cada vez que el núcleo sale
//   del reset: un programa nunca hereda lo que dejó el anterior.
// - Copiar: 7:0 es el color transparente, si el bit 8 está en 1; el bit 9 lo voltea de izquierda a
//   derecha y el 10, de arriba a abajo; 15:12 es la escala, de 1 a 15 (0 es 1). El tamaño es el del
//   origen. Si el origen y el destino se enciman, el resultado no está definido.
// - Cargar: copia un rectángulo, desde el origen y de renglón en renglón, a la memoria de gpu, a partir
//   del byte 13:0: del 0 al 8191 son texturas y del 8192 al 10239 la tabla de luz, 8 niveles de 256.
// - Tramo: pinta tantos puntos como el ancho, hacia la derecha o, con el bit 9, hacia abajo. El punto k
//   tiene un factor f, que es k o, con el bit 10 (perspectiva), 65536 / d, con d de 1 a 511: empieza en
//   31:23 y sube de uno en uno, o baja con el bit 11. Su punto de la textura es (u + f × du, v + f × dv),
//   en 16.16 y dando la vuelta en cada orilla, y su nivel de luz, l + f × dl, en 8.16 con signo y
//   recortado de 0 a 7; l empieza en el entero con signo 22:19. Se pinta tabla[nivel][color]. La
//   textura es la 16:12, contando de 16 × 16 en 16 × 16; 18:17 es su lado: 0, 16; 1, 32; 2, 64
//   puntos. 8:0, el transparente, como en copiar, y se compara antes de la luz.
// - Medio triángulo: tantos renglones como el alto, desde el destino hacia abajo. Cada uno va del punto
//   xi al anterior a xd (12.16, desde el destino, nunca negativos), y el punto k tiene f = k. De un
//   renglón al siguiente se suman dxi, dxd, duy, dvy, dly y dzy, y ahí se quedan: para la otra mitad
//   solo cambia un lado. 18:12 y 8:0 son como en un tramo. Con el bit 19, un punto solo se pinta si su
//   Z, z + f × dz (16.16; de dz cuentan los bits 31:7), es menor que la guardada, y la reemplaza. La Z
//   guardada tiene 16 bits por punto: la de (x, y) está en el (2x, y) de la imagen de la Z, así que x
//   no pasa de 1023. Se borra llenando.
// - Una orden no sale de la cola hasta que la MIG aceptó todo lo suyo. ocupada baja cuando ya no
//   queda ninguna. avisar sube irq, que baja con ack.
// - DDR3 (ui_clk, 100 MHz): lo que el núcleo escribió en la imagen antes de una orden va antes. Entró
//   a la cola de grafico al menos un ciclo de clk antes que la orden a esta, y una orden tarda 4 en
//   pedir algo: para entonces grafico ya lo está pidiendo, y pasa primero hasta vaciar su cola. Al
//   revés no: para escribir encima de lo que dibuja esto, el programa espera a que ocupada baje.
// - Una escritura pide la orden y el dato en el mismo ciclo, y solo si la MIG acepta los dos: nunca
//   queda una a medias cuando grafico quiere pasar. Las lecturas de un renglón se piden seguidas, hasta
//   8 por adelantado, y solo si grafico no espera ninguna: la MIG contesta en orden, y las primeras
//   respuestas son las de quien pidió antes.
// -----------------------------------------------------------------------------
module gpu (
    input  wire         clk,
    input  wire         encendido,          // 0 solo al encender: la cola y las cuentas empiezan en 0
    input  wire         rst_n,
    input  wire         escribir,
    input  wire [4:0]   cual,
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
    output wire [15:0]  app_wdf_mask,
    output wire         app_wdf_wren,
    input  wire         app_wdf_rdy,
    input  wire [127:0] app_rd_data,
    input  wire         app_rd_data_valid
);
    localparam [4:0] CERO = 5'd0, DESTINO = 5'd1, ORIGEN = 5'd2, TAMANO = 5'd3, LLENAR = 5'd4, COPIAR = 5'd5, AVISAR = 5'd6,
                     CARGAR = 5'd7, U = 5'd8, V = 5'd9, DU = 5'd10, DV = 5'd11, DL = 5'd12, TRAMO = 5'd13,
                     L = 5'd14, DLY = 5'd15, XI = 5'd16, DXI = 5'd17, XD = 5'd18, DXD = 5'd19, DUY = 5'd20,
                     DVY = 5'd21, Z = 5'd22, DZ = 5'd23, DZY = 5'd24, IMAGEN_Z = 5'd25, TRIANGULO = 5'd26;

    // =========================================================== Núcleo (clk)
    wire        vacia;
    wire [36:0] orden;
    wire        sacar, sin_lugar;
    // Al salir el núcleo del reset, antes de sus órdenes entra la 0. rst_n viene de un botón, y un
    // cambio en pleno flanco desordenaría los punteros de la cola: pasa por dos registros
    (* ASYNC_REG = "TRUE" *) reg [1:0] corre;
    reg         nuevo;
    wire        poner = corre[1] & (escribir | nuevo);
    assign      llena = sin_lugar | nuevo;
    always @(posedge clk) begin
        corre <= {corre[0], rst_n};
        nuevo <= ~corre[1] | (nuevo & sin_lugar);
    end
    cola #(.ANCHO(37), .BITS(6), .MEMORIA("distributed")) u_cola (
        .clk_a (clk),    .rst_a_n (encendido), .poner (poner), .dato_a ({nuevo ? CERO : cual, dato}), .llena (sin_lugar),
        .clk_b (ui_clk), .rst_b_n (ui_rst_n),  .sacar (sacar), .dato_b (orden),                       .vacia (vacia)
    );

    // Cuántas entraron y cuántas se terminaron, que cruza en código Gray. Como los punteros de la
    // cola, empiezan en 0 al encender y el reset del programa no los toca
    reg  [6:0] entraron, hechas, hechas_g;
    (* ASYNC_REG = "TRUE" *) reg [6:0] hechas_1, hechas_2;
    wire [6:0] hechas_n;                    // hechas_2, en binario
    genvar i;
    generate for (i = 0; i < 7; i = i + 1) begin : binario
        assign hechas_n[i] = ^hechas_2[6:i];
    end endgenerate
    reg  [6:0] faltan;
    assign ocupada = faltan != 7'd0;
    assign libres  = 7'd64 - faltan;
    wire       entra = poner & ~sin_lugar;
    always @(posedge clk) begin
        if (!encendido) entraron <= 7'd0;
        else if (entra) entraron <= entraron + 7'd1;
        faltan   <= entraron + {6'd0, entra} - hechas_n;
        hechas_1 <= hechas_g;
        hechas_2 <= hechas_1;
    end

    reg avisos;                             // Cambia con cada aviso
    (* ASYNC_REG = "TRUE" *) reg [2:0] avisos_n;
    always @(posedge clk) begin
        avisos_n <= {avisos_n[1:0], avisos};
        irq      <= rst_n & ((avisos_n[2] ^ avisos_n[1]) | (irq & ~ack));
    end

    // =========================================================== Árbitro (ui_clk)
    // El motor pide con w_hay (escribir w_*) y con l_hay (leer l_dir); la escritura, que es de antes, va primero
    reg          w_hay, l_hay;              // l_hay: faltan palabras del renglón por pedir
    reg  [3:0]   l_lee;                     // Lecturas propias que no han llegado
    reg  [22:0]  w_dir;                     // Palabras de 16 bytes
    wire [22:0]  l_dir;
    reg  [127:0] adelantadas [0:7];         // Lo leído que el motor todavía no usa
    reg  [3:0]   a_pide, a_pone, a_saca;    // Cuántas se pidieron, llegaron y se usaron
    reg  [127:0] w_dato;
    reg  [15:0]  w_bytes;
    reg  [7:0]   g_lee;                     // Lecturas de grafico que no han llegado
    wire         g_pide  = g_en | g_wdf_wren;
    wire         w_pasa  = w_hay & ~g_pide & app_rdy & app_wdf_rdy;
    wire         l_pide  = l_hay & a_pide - a_saca != 4'd8 & ~w_hay & ~g_pide & g_lee == 8'd0;
    wire         l_pasa  = l_pide & app_rdy;
    wire         l_llega = l_lee != 4'd0 & app_rd_data_valid;
    assign app_en       = g_en | w_pasa | l_pide;
    assign app_cmd      = g_pide ? g_cmd : {2'b00, ~w_hay};
    assign app_addr     = g_pide ? g_addr : {2'b00, w_hay ? w_dir : l_dir, 3'b000};
    assign app_wdf_wren = g_wdf_wren | w_pasa;
    assign app_wdf_data = g_pide ? g_wdf_data : w_dato;
    assign app_wdf_mask = g_pide ? g_wdf_mask : ~w_bytes;
    assign g_rdy        = app_rdy;
    assign g_wdf_rdy    = app_wdf_rdy;
    assign g_rd_data_valid = app_rd_data_valid & l_lee == 4'd0;
    always @(posedge ui_clk) if (l_llega) adelantadas[a_pone[2:0]] <= app_rd_data;
    always @(posedge ui_clk)
        if (!ui_rst_n) g_lee <= 8'd0;
        else           g_lee <= g_lee + {7'd0, g_en & g_cmd[0] & app_rdy} - {7'd0, g_rd_data_valid};

    // =========================================================== Motor (ui_clk)
    localparam [2:0] LIBRE = 3'd0, PREPARA = 3'd1, LLENA = 3'd2, COPIA = 3'd3, RENGLON = 3'd4, VACIA = 3'd5;
    reg  [2:0]   estado;
    reg  [26:0]  destino, origen, d_fila, o_fila;
    reg  [11:0]  ancho, alto, filas;        // filas: las que faltan, contando esta
    reg  [31:0]  op;                        // Las opciones de la orden; en llenar, op[7:0] es el color
    reg          llenando, cargando, tramo, triangulo;  // Si no es ninguna, copiar; en triangulo, tramo también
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
    reg  [27:0]  xi, dxi, xd, dxd;          // Los lados de un triángulo, en 12.16
    wire [26:0]  d_inicio = triangulo ? d_fila + {15'd0, xi[27:16]} : d_fila;
    wire [26:0]  d_final = d_fila + {15'd0, triangulo ? xd[27:16] : ancho} - 27'd1;
    wire [26:0]  o_final = op[9] ? o_fila - {15'd0, ancho} + 27'd1 : o_fila + {15'd0, ancho} - 27'd1;
    wire         esta   = c_vale & c_dir == o[26:4];
    wire [7:0]   punto  = c_dato[8 * o[3:0] +: 8];
    reg  [8:1]   t_vale;                    // El tramo sale de su tubería, abajo
    reg  [7:0]   t_punto;
    reg          t_pinta;
    // La Z: la palabra de 8 que se tiene es la misma c_* que usa copiar
    reg  [4:0]   imagen_z;
    reg  [15:0]  t_z, z_sucia;              // z_sucia: los bytes que cambiaron y faltan de escribir
    wire         con_z  = triangulo & op[19];
    wire [22:0]  z_dir  = {imagen_z, d[21:11], d[9:3]};
    wire         z_esta = c_vale & c_dir == z_dir;
    // Lo que se lee por adelantado, contado en grupos de 8 bytes: uno por cada palabra de la Z, dos por cada una del origen
    reg  [23:0]  l_pos, l_ult;
    wire [23:0]  l_paso = tramo ? 24'd1 : op[9] ? -24'd2 : 24'd2;
    wire         a_hay  = a_pone != a_saca;
    // Agrandado, el renglón que cabe en una palabra ya está en c_dato al repetirse
    wire         repite = rep_fila != escala & o_fila[26:4] == o_final[26:4];
    assign       l_dir  = tramo ? {imagen_z, l_pos[18:8], l_pos[6:0]} : l_pos[23:1];
    wire         tapado = con_z & ~(t_z < c_dato[16 * d[2:0] +: 16]);
    wire [7:0]   color  = tramo ? t_punto : punto;
    wire         pinta  = tramo ? t_pinta & ~tapado : ~cargando & ~(op[8] & punto == op[7:0]);
    wire         cambia = b_bytes != 16'd0 & b_dir != d[26:4];    // Hay que escribir la anterior
    wire         cabe   = ~cambia | w_libre;
    wire         avanza = estado == COPIA & (tramo ? t_vale[8] & (~con_z | z_esta) : esta) & cabe;
    wire         ult_punto = rep == 4'd1 & puntos == 12'd1;
    wire [15:0]  desde  = primera ? 16'hFFFF << d_fila[3:0] : 16'hFFFF;
    wire [15:0]  hasta  = palabra == ultima ? 16'hFFFF >> (4'd15 - fin) : 16'hFFFF;

    // Los registros salen de la cola en un ciclo; llenar y copiar, al terminar. Entre dos avisos
    // pasan 8 ciclos, para que clk vea cada cambio
    reg  [2:0]   pausa;
    wire         dibuja = orden[36:32] == LLENAR | orden[36:32] == COPIAR | orden[36:32] == CARGAR
                        | orden[36:32] == TRAMO | orden[36:32] == TRIANGULO;
    wire         espera = orden[36:32] == AVISAR & pausa != 3'd0;
    assign sacar = ui_rst_n & (dibuja ? estado == VACIA & b_bytes == 16'd0 & z_sucia == 16'd0 & w_libre : ~vacia & estado == LIBRE & ~espera);

    // =========================================================== Tramos (ui_clk)
    // Una tubería de 8 pasos, que avanza entera cuando su salida está vacía o cabe en la DDR3
    reg  [21:0]  u0, v0, du, dv;            // 6.16: lo de arriba no cambia el punto de la textura
    reg  signed [23:0] l0, dl, dly;         // 8.16
    reg  [21:0]  duy, dvy;
    reg  [31:0]  z0, dz, dzy;               // 16.16
    reg  [13:0]  m_dir;                     // Lugar de la memoria de gpu que se carga
    reg  [11:0]  t_k, t_faltan;
    reg  [8:0]   t_d;
    reg  [15:0]  t_f, t_f2;
    reg  signed [38:0] mu, mv;
    reg  signed [40:0] ml, pl;
    reg  signed [41:0] mz;
    reg  [31:0]  pz;
    reg  [15:0]  z_5, z_6, z_7;
    reg  [21:0]  pu, pv;
    reg  [2:0]   nivel, nivel_2;
    reg  [7:0]   tex_r;
    wire [7:0]   tex_q, luz_q;
    reg          pinta_7;
    wire         t_ce = tramo & estado == COPIA & (~t_vale[8] | avanza);
    wire         nada = xd[27:16] <= xi[27:16];                        // El renglón del triángulo no tiene puntos
    wire         sigue = triangulo & (estado == RENGLON ? nada : avanza & ult_punto);

    (* rom_style = "distributed" *) reg [15:0] inverso [0:511];
    integer n;
    initial for (n = 0; n < 512; n = n + 1) inverso[n] = n < 2 ? 16'hFFFF : 65536 / n;

    // La textura de 64 × 64 empieza en un múltiplo de 16 de las de 16 × 16, y la de 32 × 32, de 4
    wire [12:0]  t_dir = op[18] ? {op[16], pv[21:16], pu[21:16]}
                       : op[17] ? {op[16:14], pv[20:16], pu[20:16]} : {op[16:12], pv[19:16], pu[19:16]};
    wire         m_pone = avanza & cargando;
    ram #(.ANCHO(8), .BITS(13), .MEMORIA("block")) u_texturas (
        .clk_a (ui_clk), .pone (m_pone & ~m_dir[13]), .dir_a (m_dir[12:0]),       .dato_a (punto),
        .clk_b (ui_clk), .lee  (t_ce),                .dir_b (t_dir),             .dato_b (tex_q)       // 5
    );
    ram #(.ANCHO(8), .BITS(11), .MEMORIA("distributed")) u_luces (
        .clk_a (ui_clk), .pone (m_pone & m_dir[13]),  .dir_a (m_dir[10:0]),       .dato_a (punto),
        .clk_b (ui_clk), .lee  (t_ce),                .dir_b ({nivel_2, tex_r}),  .dato_b (luz_q)       // 7
    );
    always @(posedge ui_clk) begin
        if (t_ce) begin
            t_f     <= op[10] ? inverso[t_d] : {4'd0, t_k};                         // 1
            t_f2    <= t_f;                                                         // 2
            mu      <= $signed(du) * $signed({1'b0, t_f2});                         // 3
            mv      <= $signed(dv) * $signed({1'b0, t_f2});
            ml      <= dl * $signed({1'b0, t_f2});
            mz      <= $signed(dz[31:7]) * $signed({1'b0, t_f2});
            pu      <= mu[21:0] + u0;                                               // 4
            pv      <= mv[21:0] + v0;
            pl      <= ml + l0;
            pz      <= {mz[24:0], 7'd0} + z0;
            nivel   <= pl[40] ? 3'd0 : (pl[39:19] != 21'd0) ? 3'd7 : pl[18:16];     // 5
            z_5     <= pz[31:16];
            tex_r   <= tex_q;                                                       // 6
            nivel_2 <= nivel;
            z_6     <= z_5;
            pinta_7 <= ~(op[8] & tex_r == op[7:0]);                                 // 7
            z_7     <= z_6;
            t_punto <= luz_q;                                                       // 8
            t_pinta <= pinta_7;
            t_z     <= z_7;
        end
    end

    always @(posedge ui_clk) begin
        if (sacar) begin
            hechas   <= hechas + 7'd1;
            hechas_g <= (hechas + 7'd1) ^ ((hechas + 7'd1) >> 1);
        end
        if (!ui_rst_n) begin
            hechas   <= 7'd0;
            hechas_g <= 7'd0;
            avisos   <= 1'b0;
            estado   <= LIBRE;
            w_hay    <= 1'b0;
            l_hay    <= 1'b0;
            l_lee    <= 4'd0;
            a_pide   <= 4'd0;
            a_pone   <= 4'd0;
            a_saca   <= 4'd0;
            c_vale   <= 1'b0;
            b_bytes  <= 16'd0;
            pausa    <= 3'd0;
            z_sucia  <= 16'd0;
        end else begin
            if (pausa != 3'd0) pausa <= pausa - 3'd1;
            if (w_pasa) w_hay <= 1'b0;
            l_lee <= l_lee + {3'd0, l_pasa} - {3'd0, l_llega};
            if (l_llega) a_pone <= a_pone + 4'd1;
            if (l_pasa) begin
                a_pide <= a_pide + 4'd1;
                l_pos  <= l_pos + l_paso;
                l_hay  <= l_pos != l_ult;
            end

            if (sigue) begin
                xi <= xi + dxi;
                xd <= xd + dxd;
                u0 <= u0 + duy;
                v0 <= v0 + dvy;
                l0 <= l0 + dly;
                z0 <= z0 + dzy;
            end

            case (estado)
                LIBRE: if (!vacia) case (orden[36:32])
                    CERO: begin
                        {destino, origen, alto, ancho, imagen_z} <= 83'd0;
                        {u0, v0, du, dv, duy, dvy} <= 132'd0;
                        {l0, dl, dly} <= 72'd0;
                        {xi, dxi, xd, dxd} <= 112'd0;
                        {z0, dz, dzy} <= 96'd0;
                    end
                    DESTINO: destino <= orden[26:0];
                    ORIGEN:  origen  <= orden[26:0];
                    TAMANO:  {alto, ancho} <= {orden[27:16], orden[11:0]};
                    U:       u0 <= orden[21:0];
                    V:       v0 <= orden[21:0];
                    DU:      du <= orden[21:0];
                    DV:      dv <= orden[21:0];
                    DL:      dl <= orden[23:0];
                    L:       l0 <= orden[23:0];
                    DLY:     dly <= orden[23:0];
                    XI:      xi <= orden[27:0];
                    DXI:     dxi <= orden[27:0];
                    XD:      xd <= orden[27:0];
                    DXD:     dxd <= orden[27:0];
                    DUY:     duy <= orden[21:0];
                    DVY:     dvy <= orden[21:0];
                    Z:       z0 <= orden[31:0];
                    DZ:      dz <= orden[31:0];
                    DZY:     dzy <= orden[31:0];
                    IMAGEN_Z: imagen_z <= orden[4:0];
                    LLENAR, COPIAR, CARGAR, TRAMO, TRIANGULO: begin
                        op       <= orden[36:32] == CARGAR ? 32'd0 : orden[31:0];
                        m_dir    <= orden[13:0];
                        llenando <= orden[36:32] == LLENAR;
                        cargando <= orden[36:32] == CARGAR;
                        tramo    <= orden[36:32] == TRAMO | orden[36:32] == TRIANGULO;
                        triangulo <= orden[36:32] == TRIANGULO;
                        if (orden[36:32] == TRAMO) l0 <= {{4{orden[22]}}, orden[22:19], 16'd0};
                        d_fila   <= destino;
                        filas    <= orden[36:32] == TRAMO ? 12'd1 : alto;
                        c_vale   <= 1'b0;
                        estado   <= ((ancho == 12'd0 && orden[36:32] != TRIANGULO) || (alto == 12'd0 && orden[36:32] != TRAMO)) ? VACIA : PREPARA;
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
                    d       <= d_inicio;
                    c_vale  <= repite;
                    l_pos   <= tramo ? d_inicio[26:3] : {o_fila[26:4], 1'b0};
                    l_ult   <= tramo ? d_final[26:3] : {o_final[26:4], 1'b0};
                    l_hay   <= tramo ? con_z & ~nada : ~llenando & ~repite;
                    puntos  <= triangulo ? xd[27:16] - xi[27:16] : ancho;
                    rep     <= escala;
                    t_vale  <= 8'd0;
                    t_k     <= triangulo ? xi[27:16] : 12'd0;
                    t_d     <= op[31:23];
                    t_faltan <= triangulo ? xd[27:16] - xi[27:16] : ancho;
                    if (triangulo & nada) begin
                        d_fila <= d_fila + 27'd2048;
                        filas  <= filas - 12'd1;
                        if (filas == 12'd1) estado <= VACIA;
                    end else begin
                        estado <= llenando ? LLENA : COPIA;
                    end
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
                    if (!tramo && !esta && a_hay) begin
                        c_vale <= 1'b1;
                        c_dir  <= o[26:4];
                        c_dato <= adelantadas[a_saca[2:0]];
                        a_saca <= a_saca + 4'd1;
                    end
                    // Otra palabra de la Z: primero se guarda la que se tiene, si cambió
                    if (con_z && t_vale[8] && !z_esta) begin
                        if (z_sucia != 16'd0) begin
                            if (w_libre) begin
                                w_hay   <= 1'b1;
                                w_dir   <= c_dir;
                                w_dato  <= c_dato;
                                w_bytes <= z_sucia;
                                z_sucia <= 16'd0;
                            end
                        end else if (a_hay) begin
                            c_vale <= 1'b1;
                            c_dir  <= z_dir;
                            c_dato <= adelantadas[a_saca[2:0]];
                            a_saca <= a_saca + 4'd1;
                        end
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
                            if (con_z) begin
                                c_dato[16 * d[2:0] +: 16] <= t_z;
                                z_sucia[2 * d[2:0] +: 2]  <= 2'b11;
                            end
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
                    end else if (z_sucia != 16'd0) begin
                        w_hay   <= 1'b1;
                        w_dir   <= c_dir;
                        w_dato  <= c_dato;
                        w_bytes <= z_sucia;
                        z_sucia <= 16'd0;
                    end else begin
                        estado <= LIBRE;
                    end
                end

                default: estado <= LIBRE;
            endcase
        end
    end
endmodule
