`timescale 1ns / 1ps

// -----------------------------------------------------------------------------
// tb_hdmi: la salida HDMI, de 1920×1080 a 30 Hz o de 1280×720 a 60 Hz, con sonido o solo con la imagen.
// - tmds solo, con bytes, sincronías, símbolos ya hechos y huecos al azar: cada símbolo se decodifica y da
//   lo que entró, y la disparidad de lo transmitido (unos menos ceros) nunca pasa de 8.
// - video y hdmi, con una pantalla de prueba que tiene todas las letras: desde que empieza una sincronía
//   vertical se decodifica un cuadro completo, símbolo por símbolo: 2200×1125, sincronías positivas
//   en su lugar y, dentro de la imagen, cada punto blanco o negro según el
//   renglón de su letra en la fuente. Donde no hay punto de letra se ve el fondo, que aquí es un
//   color distinto en cada punto, o negro si la terminal es opaca. Dos cuadros, con formatos y
//   lugares distintos: letras de 8×16 y opaca, y de 32×64, saliéndose de la imagen. De la fuente se revisan la A, el espacio y el recuadro.
//   Después, en el modo 1, dos cuadros de 1650×750 con su imagen de 1280×720 y sus sincronías, y otra
//   vez uno del modo 0. El modo pedido se pide a media línea, y solo cambia entre cuadros. Un cuadro de
//   cada modo va solo con la imagen: fuera de ella no hay más que control, como en DVI.
// - El sonido: fuera de la imagen, un monitor (oir) sigue la señal sin saber qué va dónde, con las reglas de
//   HDMI 1.3: cada tramo se anuncia 8 ciclos, después de 12 de control o más, y lleva sus guardas; las
//   sincronías siguen dentro de los paquetes, y la revisión de cada grupo cuadra. En un cuadro deben llegar
//   todas las muestras, en orden, en bloques de 192 con su estado de canal y su paridad; el reloj (N y CTS)
//   cada 48, y una vez la descripción de la imagen y la del sonido.
// - serializador, leyendo las líneas como un monitor: el reloj de TMDS sale 1111100000, el bit 0
//   de cada símbolo primero, y llega lo que entró. Los modelos de OSERDESE2 son lentos: por eso
//   el cuadro se revisa antes de serializar, y aquí bastan 2,000 símbolos.
// -----------------------------------------------------------------------------
module tb_hdmi;
    int malos = 0;
    task automatic revisar(bit bien, string que);
        if (!bien) begin
            malos++;
            if (malos <= 10) $display("FALLA: %s", que);
        end
    endtask

    // Lo que hace un monitor con un símbolo de 10 bits; el bit 0 llega primero
    function automatic void decodificar(input bit [9:0] s, output bit de, output bit [1:0] c,
                                        output bit [7:0] d);
        bit [7:0] t;
        de = 0; d = 0;
        case (s)
            10'b1101010100: c = 2'b00;
            10'b0010101011: c = 2'b01;
            10'b0101010100: c = 2'b10;
            10'b1010101011: c = 2'b11;
            default: begin
                de = 1; c = 0;
                t = s[9] ? ~s[7:0] : s[7:0];
                d[0] = t[0];
                for (int i = 1; i < 8; i++) d[i] = s[8] ? t[i] ^ t[i - 1] : ~(t[i] ^ t[i - 1]);
            end
        endcase
    endfunction

    function automatic int disparidad(bit [9:0] s);
        return 2 * $countones(s) - 10;
    endfunction

    // ---- tmds solo
    reg        clk = 0, rst_n = 0, de = 0;
    reg  [7:0] dato = 0;
    reg  [1:0] control = 0;
    reg        especial = 0;
    reg  [9:0] otro = 0;
    wire [9:0] simbolo;
    always #20 clk = ~clk;
    tmds u_tmds (.clk(clk), .rst_n(rst_n), .de(de), .dato(dato), .control(control), .especial(especial), .otro(otro), .simbolo(simbolo));

    task automatic probar_tmds;
        bit       e_de, s_de;
        bit [1:0] e_c, s_c;
        bit [7:0] e_d, s_d;
        int       suma = 0, mayor = 0;
        repeat (3) @(negedge clk);
        rst_n = 1;
        for (int k = 0; k < 20000; k++) begin
            // Tramos de datos de largo al azar entre controles, como líneas de una imagen
            de = ($urandom % 64) != 0;
            dato = (k < 512) ? k[8:1] : $urandom;    // Primero todos los bytes, dos veces cada uno
            control = $urandom;
            especial = !de && $urandom % 2; otro = $urandom;
            e_de = de; e_d = dato; e_c = control;
            @(negedge clk);
            if (especial) begin
                revisar(simbolo == otro, $sformatf("tmds: el símbolo %b salió como %b", otro, simbolo));
                suma = 0;
                continue;
            end
            decodificar(simbolo, s_de, s_c, s_d);
            revisar(s_de == e_de, $sformatf("tmds: el símbolo %b no es %s", simbolo, e_de ? "de datos" : "de control"));
            if (e_de) begin
                revisar(s_d == e_d, $sformatf("tmds: %h salió como %h", e_d, s_d));
                suma += disparidad(simbolo);
                if (suma > mayor) mayor = suma;
                if (-suma > mayor) mayor = -suma;
            end else begin
                revisar(s_c == e_c, $sformatf("tmds: control %b salió como %b", e_c, s_c));
                suma = 0;
            end
        end
        revisar(mayor <= 8, $sformatf("tmds: la disparidad llegó a %0d", mayor));
        $display("tmds: 20000 símbolos, disparidad máxima %0d", mayor);
    endtask

    // ---- video y hdmi: un símbolo por canal y por ciclo de píxel
    reg        clk_pixel = 0, clk_serial = 0, rst_video = 0, serie = 0;
    reg  [1:0] modo_pedido = 0;
    wire [1:0] modo;
    wire [9:0] azul, verde, rojo;
    always #20 clk_pixel = ~clk_pixel;
    // 5 veces clk_pixel, en fase. Solo corre en la prueba del serializador: los modelos de
    // OSERDESE2 son lentos
    always #4  clk_serial = serie & ~clk_serial;

    // La terminal de prueba, como la da pantalla: la letra llega dos ciclos después de pedirla
    function automatic bit [6:0] texto(int r, int k);
        return 7'h20 + (r * 7 + k * 3) % 96;           // De 0x20 a 0x7F
    endfunction
    reg  [7:0]  columnas = 0;
    reg  [6:0]  renglones = 0;
    reg  [1:0]  tamano = 0;
    reg         opaca = 0;
    reg  [10:0] x0 = 0, y0 = 0;
    wire [6:0]  renglon;
    wire [7:0]  columna;
    reg  [6:0]  letra_1 = 0, letra = 0;
    always @(posedge clk_pixel) begin letra_1 <= texto(renglon, columna); letra <= letra_1; end
    // El fondo, como lo da grafico: dos ciclos después de cada punto
    function automatic bit [23:0] color_de(int x, int y);
        return {8'(x * 5 + y), 8'(y * 3), 8'(x ^ y)};
    endfunction
    wire [11:0] px;
    wire [10:0] py;
    reg  [23:0] fondo_1 = 0, fondo = 0;
    always @(posedge clk_pixel) begin fondo_1 <= color_de(px, py); fondo <= fondo_1; end
    // El sonido, como lo da sonido: 48,000 muestras por segundo, sin relación con el reloj de píxel. Aquí ese
    // reloj es de 40 ns y no de 13.474, y todo va así de lento: una muestra cada 1,546.22 ciclos
    localparam real CADA = 1546.223958;
    function automatic bit [31:0] muestra_de(int k);
        return {16'(k * 40503), 16'(k * 30011 + 5)};
    endfunction
    reg  [31:0] muestra = 0;
    reg         cambia = 0;
    int         tocadas = 0;
    always begin
        #(40.0 * CADA);
        muestra = muestra_de(tocadas); tocadas++; cambia = ~cambia;
    end
    wire [23:0] tono;
    wire        punto, vsync, hsync;
    video u_video (.clk_pixel(clk_pixel), .rst_n(rst_video), .modo_pedido(modo_pedido), .modo(modo),
                   .columnas(columnas), .renglones(renglones),
                   .tamano(tamano), .opaca(opaca), .x0(x0), .y0(y0), .renglon(renglon), .columna(columna),
                   .letra(letra), .x(px), .y(py), .fondo(fondo), .tono(tono), .de(punto), .vsync(vsync), .hsync(hsync));
    hdmi u_hdmi (.clk_pixel(clk_pixel), .rst_n(rst_video), .modo(modo), .x(px), .y(py), .tono(tono), .de(punto),
                 .vsync(vsync), .hsync(hsync), .muestra(muestra), .cambia(cambia), .azul(azul), .verde(verde), .rojo(rojo));

    function automatic bit [23:0] patron(int x, int y);
        int tx = (x - x0) >> tamano, ty = (y - y0) >> tamano;
        bit [7:0] puntos;
        if (x < x0 || y < y0 || tx >= 8 * columnas || ty >= 16 * renglones) return color_de(x, y);
        puntos = u_video.fuente[{texto(ty / 16, tx / 8), 4'(ty % 16)}];
        return puntos[7 - tx % 8] ? 24'hFFFFFF : opaca ? 24'h000000 : color_de(x, y);
    endfunction

    task automatic probar_fuente;
        bit [127:0] a = 128'h0000183C6666667E6666666666000000, recuadro = 128'h00007E7E66666666666666667E7E0000;
        for (int k = 0; k < 16; k++) begin
            revisar(u_video.fuente[{7'h41, 4'(k)}] == a[127 - 8 * k -: 8], $sformatf("fuente: el renglón %0d de la A", k));
            revisar(u_video.fuente[{7'h20, 4'(k)}] == 0, $sformatf("fuente: el renglón %0d del espacio", k));
            revisar(u_video.fuente[{7'h7F, 4'(k)}] == recuadro[127 - 8 * k -: 8], $sformatf("fuente: el renglón %0d del recuadro", k));
        end
    endtask

    // ---- El monitor: un ciclo fuera de la imagen. Da las sincronías, que también van dentro de los paquetes
    localparam bit [9:0] GUARDA = 10'b0100110011;      // En los canales verde y rojo; ante la imagen, solo el verde
    localparam bit [9:0] TERC4[16] = '{10'b1010011100, 10'b1001100011, 10'b1011100100, 10'b1011100010,
                                       10'b0101110001, 10'b0100011110, 10'b0110001110, 10'b0100111100,
                                       10'b1011001100, 10'b0100111001, 10'b0110011100, 10'b1011000110,
                                       10'b1010001110, 10'b1001110001, 10'b0101100011, 10'b1011000011};
    typedef enum {CONTROL, ANTES, PAQUETES, DESPUES, ANTE_IMAGEN, IMAGEN} tramo_t;
    tramo_t    tramo;
    int        van, iguales;                           // Ciclos en este tramo, y con el mismo control en verde y rojo
    bit [3:0]  ultimo;                                 // Ese control
    bit [31:0] cabeza;
    bit [63:0] grupo[4];
    int        muestras, relojes_oidos, imagenes, sonidos, suma_cts, sigue, en_bloque;
    task automatic en_control;
        tramo = CONTROL; van = 0; iguales = 0; ultimo = 0;
    endtask
    task automatic oir(bit [9:0] s[3], output bit hs, output bit vs);
        bit       de[3];
        bit [1:0] c[3];
        bit [7:0] d;
        int       n[3] = '{-1, -1, -1}, b = van % 32;
        for (int i = 0; i < 3; i++) begin
            decodificar(s[i], de[i], c[i], d);
            for (int k = 0; k < 16; k++) if (s[i] == TERC4[k]) n[i] = k;
        end
        {vs, hs} = c[0];
        if (tramo == CONTROL && (de[0] || de[1] || de[2])) begin
            revisar(van >= 12 && iguales == 8 && ultimo != 0, $sformatf("algo empieza tras %0d ciclos de control y %0d de aviso %b", van, iguales, ultimo));
            tramo = ultimo == 4'b0101 ? ANTES : ANTE_IMAGEN;
            van = 0;
        end
        if (tramo == PAQUETES && van > 0 && b == 0 && s[1] == GUARDA) begin tramo = DESPUES; van = 0; end
        case (tramo)
            CONTROL: begin
                if ({c[2], c[1]} == ultimo) iguales++;
                else begin
                    revisar(ultimo == 0, $sformatf("el aviso %b no anunció nada", ultimo));
                    iguales = 1; ultimo = {c[2], c[1]};
                    revisar(ultimo inside {4'b0000, 4'b0001, 4'b0101}, $sformatf("control de rojo y verde en %b", ultimo));
                end
                van++;
            end
            ANTES, DESPUES: begin
                if (s[1] != GUARDA || s[2] != GUARDA || n[0] < 12) revisar(0, $sformatf("la guarda de los paquetes es %b %b %b", s[2], s[1], s[0]));
                {vs, hs} = n[0][1:0];
                if (++van == 2) begin if (tramo == DESPUES) en_control(); else begin tramo = PAQUETES; van = 0; end end
            end
            PAQUETES: begin
                if (n[0] < 0 || n[1] < 0 || n[2] < 0) revisar(0, $sformatf("en un paquete, %b %b %b", s[2], s[1], s[0]));
                revisar(n[0][3] == (van != 0), "el bit 3 de azul está en 0 solo al empezar los paquetes");
                {vs, hs} = n[0][1:0];
                cabeza[b] = n[0][2];
                for (int j = 0; j < 4; j++) begin grupo[j][2 * b] = n[1][j]; grupo[j][2 * b + 1] = n[2][j]; end
                van++;
                if (b == 31) paquete();
            end
            ANTE_IMAGEN: begin
                revisar(s[0] == TERC4[8] && s[1] == GUARDA && s[2] == TERC4[8], $sformatf("la guarda de la imagen es %b %b %b", s[2], s[1], s[0]));
                {vs, hs} = 2'b00;
                if (++van == 2) tramo = IMAGEN;
            end
            default: revisar(0, "la imagen no empezó después de su guarda");
        endcase
    endtask

    // La revisión de un grupo (BCH), por bytes y no por bits como el circuito, con los valores de una
    // implementación que ya suena en monitores (pico_lib, de shuichitakano)
    function automatic bit [7:0] bch(bit [55:0] d, int bytes);
        bit [7:0] de_bit[8] = '{8'hD9, 8'hB5, 8'h6D, 8'hDA, 8'hB3, 8'h61, 8'hC2, 8'h83}, v = 0, x;
        for (int k = 0; k < bytes; k++) begin
            x = d[8 * k +: 8] ^ v; v = 0;
            for (int i = 0; i < 8; i++) if (x[i]) v ^= de_bit[i];
        end
        return v;
    endfunction

    task automatic paquete;
        bit [7:0]  suma = cabeza[7:0] + cabeza[15:8] + cabeza[23:16];
        bit [55:0] g = grupo[0][55:0];
        bit        vacios = grupo[1] == 0 && grupo[2] == 0 && grupo[3] == 0;
        revisar(cabeza[31:24] == bch(cabeza[23:0], 3), $sformatf("la revisión de la cabeza %h", cabeza));
        for (int j = 0; j < 4; j++) begin
            revisar(grupo[j][63:56] == bch(grupo[j][55:0], 7), $sformatf("la revisión del grupo %0d, %h", j, grupo[j]));
            for (int k = 0; k < 7; k++) suma += grupo[j][8 * k +: 8];
        end
        case (cabeza[7:0])
            8'h00: revisar(cabeza == 0 && g == 0 && vacios, "el paquete vacío lleva algo");
            8'h01: begin                               // El reloj del sonido: 128 × 48,000 = píxel × N / CTS
                revisar(cabeza[23:8] == 0 && grupo[1] == grupo[0] && grupo[2] == grupo[0] && grupo[3] == grupo[0], "el reloj del sonido");
                revisar({g[39:32], g[47:40], g[55:48]} == 6144, $sformatf("N es %0d", {g[39:32], g[47:40], g[55:48]}));
                revisar(g[7:0] == 0 && {g[15:8], g[23:16], g[31:24]} inside {[74217 : 74220]}, $sformatf("CTS es %0d", {g[15:8], g[23:16], g[31:24]}));
                suma_cts += {g[15:8], g[23:16], g[31:24]};
                relojes_oidos++;
            end
            8'h02: begin                               // Una muestra: 24 bits por canal, izquierdo primero, y {P, C, U, V} de cada uno
                revisar(cabeza[15:8] == 8'h01 && cabeza[23:21] == 0 && cabeza[19:16] == 0 && vacios, $sformatf("la cabeza de una muestra, %h", cabeza));
                revisar(g[7:0] == 0 && g[31:24] == 0 && g[49:48] == 0 && g[53:52] == 0, "los bits bajos, V o U de una muestra");
                revisar(^{g[23:0], g[51:48]} == 0 && ^{g[47:24], g[55:52]} == 0, "la paridad de una muestra");
                if (sigue < 0) for (int j = 1; j <= 4; j++) if ({g[47:32], g[23:8]} == muestra_de(tocadas - j)) sigue = tocadas - j;
                revisar({g[47:32], g[23:8]} == muestra_de(sigue), $sformatf("la muestra %0d es %h", sigue, {g[47:32], g[23:8]}));
                sigue++; muestras++;
                if (cabeza[20]) begin revisar(en_bloque < 0 || en_bloque == 192, $sformatf("un bloque de %0d muestras", en_bloque)); en_bloque = 0; end
                // El estado: copia libre (bit 2), 48 kHz (25) y 16 bits (33)
                if (en_bloque >= 0) begin
                    revisar(g[50] == (en_bloque inside {2, 25, 33}) && g[54] == g[50], $sformatf("el bit %0d del estado es %b %b", en_bloque, g[54], g[50]));
                    en_bloque++;
                end
            end
            8'h82: begin                               // La imagen: RGB, 16:9, de 0 a 255
                revisar(cabeza[23:8] == 16'h0D02 && suma == 0 && g[55:8] == 48'h0000_0088_2812 && vacios, $sformatf("la descripción de la imagen, %h %h", cabeza, g));
                imagenes++;
            end
            8'h84: begin                               // El sonido: dos canales
                revisar(cabeza[23:8] == 16'h0A01 && suma == 0 && g[55:8] == 48'h01 && vacios, $sformatf("la descripción del sonido, %h %h", cabeza, g));
                sonidos++;
            end
            default: revisar(0, $sformatf("un paquete %h", cabeza));
        endcase
    endtask

    // El modo cambia solo al empezar un cuadro
    reg [1:0] modo_antes = 0;
    always @(posedge clk_pixel) begin
        if (rst_video && modo !== modo_antes) revisar(px == 0 && py == 0, $sformatf("el modo cambió en (%0d, %0d)", px, py));
        modo_antes <= modo;
    end

    // modo: bit 0, 1280×720; bit 1, solo la imagen
    task automatic probar_hdmi(int cols, int rens, int t, bit opa, int x, int y, bit [1:0] modo_nuevo);
        bit       m = modo_nuevo[0], dvi = modo_nuevo[1];
        bit       de[3], hs, vs, antes_vs = 1;        // Hasta que suba: puede empezar a media sincronía
        bit [1:0] c[3];
        bit [7:0] d[3];
        bit [9:0] canal[3];
        // 1920×1080 en 2200×1125 o 1280×720 en 1650×750; sincronías desde 2008 y 1084 o 1390 y 725
        int ancho = m ? 1280 : 1920, alto = m ? 720 : 1080, total_x = m ? 1650 : 2200, total_y = m ? 750 : 1125;
        int hs0 = m ? 1390 : 2008, hs1 = m ? 1430 : 2052, vs0 = m ? 725 : 1084, vs1 = m ? 730 : 1089;
        real veces = total_x * total_y / CADA;         // Muestras en un cuadro
        columnas = cols; renglones = rens; tamano = t; opaca = opa; x0 = x; y0 = y;
        repeat (3) @(negedge clk_pixel);
        rst_video = 1;
        repeat (1000) @(negedge clk_pixel);            // A media línea
        modo_pedido = modo_nuevo;
        repeat (10) @(negedge clk_pixel);
        // Sin esperar lo que falta del cuadro, a su último renglón; y ya en el nuevo, cerca de la sincronía
        u_video.y = modo[0] ? 748 : 1123;
        do @(negedge clk_pixel); while (py != 0);
        revisar(modo === modo_nuevo, $sformatf("el modo es %b", modo));
        repeat (20 * total_x) @(negedge clk_pixel);
        u_video.y = vs0 - 2;
        // Hasta que empiece una sincronía vertical: es la línea vs0, columna 0
        for (int k = 0; ; k++) begin
            @(negedge clk_pixel);
            decodificar(azul, de[0], c[0], d[0]);
            vs = !de[0] & c[0][1];
            if (!antes_vs && vs) break;
            antes_vs = vs;
            if (k > 3 * total_x) begin revisar(0, "no hay sincronía vertical"); return; end
        end
        en_control(); van = 12;
        muestras = 0; relojes_oidos = 0; imagenes = 0; sonidos = 0; suma_cts = 0; sigue = -1; en_bloque = -1;
        for (int n = 0; n < total_x * total_y; n++) begin
            int x = n % total_x, y = (n / total_x + vs0) % total_y;
            bit e_de = x < ancho && y < alto;
            if (n > 0) @(negedge clk_pixel);
            canal = '{azul, verde, rojo};
            for (int i = 0; i < 3; i++) decodificar(canal[i], de[i], c[i], d[i]);
            // El texto de cada falla se arma solo si la hay: son dos millones de ciclos
            if (e_de) begin
                if (x == 0) begin revisar(dvi || tramo == IMAGEN, $sformatf("la línea %0d no tiene su guarda", y)); en_control(); end
                if (!(de[0] && de[1] && de[2])) revisar(0, $sformatf("(%0d, %0d): datos en %b%b%b", x, y, de[2], de[1], de[0]));
                if ({d[2], d[1], d[0]} != patron(x, y))
                    revisar(0, $sformatf("(%0d, %0d): %h en vez de %h", x, y, {d[2], d[1], d[0]}, patron(x, y)));
            end else begin
                if (dvi) begin
                    {vs, hs} = c[0];
                    if (de[0] || de[1] || de[2] || c[1] != 0 || c[2] != 0) revisar(0, $sformatf("(%0d, %0d): %b %b %b sin sonido", x, y, rojo, verde, azul));
                end else oir(canal, hs, vs);
                if (hs != (x >= hs0 && x < hs1)) revisar(0, $sformatf("(%0d, %0d): hsync en %b", x, y, hs));
                if (vs != (y >= vs0 && y < vs1)) revisar(0, $sformatf("(%0d, %0d): vsync en %b", x, y, vs));
            end
        end
        if (!dvi) begin
            revisar(muestras > veces - 2 && muestras < veces + 2 && sigue > tocadas - 4, $sformatf("llegaron %0d muestras; la que sigue es la %0d de %0d", muestras, sigue, tocadas));
            revisar(relojes_oidos > veces / 48 - 2 && relojes_oidos < veces / 48 + 2, $sformatf("llegaron %0d relojes del sonido", relojes_oidos));
            revisar(suma_cts > (48 * CADA - 0.2) * relojes_oidos && suma_cts < (48 * CADA + 0.2) * relojes_oidos, $sformatf("CTS suma %0d en %0d", suma_cts, relojes_oidos));
            revisar(imagenes == 1 && sonidos == 1, $sformatf("en un cuadro, %0d descripciones de la imagen y %0d del sonido", imagenes, sonidos));
        end
        $display("hdmi: un cuadro de %0d×%0d revisado, con %0d × %0d letras de %0d×%0d desde (%0d, %0d)%s; %0d muestras",
                 total_x, total_y, cols, rens, 8 << t, 16 << t, x, y, opa ? ", opaca" : "", muestras);
    endtask

    // ---- serializador: dos, como en la placa, uno con el reloj de TMDS y otro con símbolos al
    // azar. Se leen las líneas como un monitor: un símbolo empieza cuando el reloj sube; cada bit
    // dura 4 ns y se toma a la mitad. Lo que llega debe ser lo que entró, unos ciclos después
    reg        rst_serie = 0;
    reg  [9:0] mandado = 0;
    wire       reloj_p, reloj_n, dato_p, dato_n;
    serializador s_reloj (.clk_pixel(clk_pixel), .clk_serial(clk_serial), .rst_n(rst_serie),
                          .simbolo(10'b0000011111), .p(reloj_p), .n(reloj_n));
    serializador s_dato  (.clk_pixel(clk_pixel), .clk_serial(clk_serial), .rst_n(rst_serie),
                          .simbolo(mandado), .p(dato_p), .n(dato_n));
    bit [9:0] mandados[$], llegados[$], relojes[$];
    always @(posedge reloj_p) if (rst_serie) begin
        bit [9:0] r, d;
        #2;
        for (int b = 0; b < 10; b++) begin
            r[b] = reloj_p; d[b] = dato_p;
            revisar(reloj_n == !reloj_p && dato_n == !dato_p, "la línea negativa no es el complemento");
            if (b < 9) #4;
        end
        relojes.push_back(r); llegados.push_back(d);
    end

    task automatic probar_serializador;
        int retraso = -1;
        serie = 1;
        repeat (3) @(negedge clk_pixel);
        rst_serie = 1;
        for (int k = 0; k < 2000; k++) begin
            mandado = $urandom; mandados.push_back(mandado);
            @(negedge clk_pixel);
        end
        repeat (10) @(negedge clk_pixel);
        foreach (relojes[i]) revisar(relojes[i] == 10'b0000011111, $sformatf("el reloj de TMDS es %b", relojes[i]));
        for (int l = 0; l < 8 && retraso < 0; l++) begin
            bit igual = 1;
            for (int i = 20; i < 1900; i++) if (llegados[i] != mandados[i - l]) igual = 0;
            if (igual) retraso = l;
        end
        revisar(retraso >= 0, "lo que sale no es lo que entró, con ningún retraso de 0 a 7 símbolos");
        rst_serie = 0; serie = 0;
        $display("serializador: %0d símbolos llegaron iguales", llegados.size());
    endtask

    initial begin
        automatic int solo;                             // Con +solo1 a +solo5, nada más ese cuadro; con +solo6, lo demás
        if (!$value$plusargs("solo%d", solo)) solo = 0;
        if (solo inside {0, 6}) begin
            probar_tmds();
            probar_fuente();
            probar_serializador();
        end
        if (solo inside {0, 1}) probar_hdmi(100, 40, 0, 1, 333, 101, 0);
        if (solo inside {0, 2}) probar_hdmi(50, 15, 2, 0, 1700, 900, 2);        // Se sale por la derecha y por abajo
        if (solo inside {0, 3}) probar_hdmi(80, 2, 1, 0, 0, 656, 1);            // 720p60, con la terminal de dos renglones abajo
        if (solo inside {0, 4}) probar_hdmi(40, 10, 1, 1, 1200, 600, 3);        // Se sale de los 1280×720
        if (solo inside {0, 5}) probar_hdmi(100, 40, 0, 1, 333, 101, 0);        // Y de vuelta a 1080p30
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
