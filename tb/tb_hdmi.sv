`timescale 1ns / 1ps

// -----------------------------------------------------------------------------
// tb_hdmi: la salida HDMI, de 1920×1080 a 30 Hz o de 1280×720 a 60 Hz.
// - tmds solo, con bytes, sincronías y huecos al azar: cada símbolo se decodifica y da lo que
//   entró, y la disparidad de lo transmitido (unos menos ceros) nunca pasa de 8.
// - hdmi, con una pantalla de prueba que tiene todas las letras: desde que empieza una sincronía
//   vertical se decodifica un cuadro completo, símbolo por símbolo: 2200×1125, sincronías positivas
//   en su lugar, solo control fuera de la imagen y, dentro, cada punto blanco o negro según el
//   renglón de su letra en la fuente. Donde no hay punto de letra se ve el fondo, que aquí es un
//   color distinto en cada punto, o negro si la terminal es opaca. Dos cuadros, con formatos y
//   lugares distintos: letras de 8×16 y opaca, y de 32×64, saliéndose de la imagen. De la fuente se revisan la A, el espacio y el recuadro.
//   Después, en el modo 1, un cuadro de 1650×750 con su imagen de 1280×720 y sus sincronías, y otra
//   vez uno del modo 0. El modo pedido se pide a media línea, y solo cambia entre cuadros.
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
    wire [9:0] simbolo;
    always #20 clk = ~clk;
    tmds u_tmds (.clk(clk), .rst_n(rst_n), .de(de), .dato(dato), .control(control), .simbolo(simbolo));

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
            e_de = de; e_d = dato; e_c = control;
            @(negedge clk);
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

    // ---- hdmi: un símbolo por canal y por ciclo de píxel
    reg        clk_pixel = 0, clk_serial = 0, rst_video = 0, serie = 0, modo_pedido = 0;
    wire       modo;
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
    hdmi u_hdmi (.clk_pixel(clk_pixel), .rst_n(rst_video), .modo_pedido(modo_pedido), .modo(modo),
                 .columnas(columnas), .renglones(renglones),
                 .tamano(tamano), .opaca(opaca), .x0(x0), .y0(y0), .renglon(renglon), .columna(columna),
                 .letra(letra), .x(px), .y(py), .fondo(fondo), .azul(azul), .verde(verde), .rojo(rojo));

    function automatic bit [23:0] patron(int x, int y);
        int tx = (x - x0) >> tamano, ty = (y - y0) >> tamano;
        bit [7:0] puntos;
        if (x < x0 || y < y0 || tx >= 8 * columnas || ty >= 16 * renglones) return color_de(x, y);
        puntos = u_hdmi.fuente[{texto(ty / 16, tx / 8), 4'(ty % 16)}];
        return puntos[7 - tx % 8] ? 24'hFFFFFF : opaca ? 24'h000000 : color_de(x, y);
    endfunction

    task automatic probar_fuente;
        bit [127:0] a = 128'h0000183C6666667E6666666666000000, recuadro = 128'h00007E7E66666666666666667E7E0000;
        for (int k = 0; k < 16; k++) begin
            revisar(u_hdmi.fuente[{7'h41, 4'(k)}] == a[127 - 8 * k -: 8], $sformatf("fuente: el renglón %0d de la A", k));
            revisar(u_hdmi.fuente[{7'h20, 4'(k)}] == 0, $sformatf("fuente: el renglón %0d del espacio", k));
            revisar(u_hdmi.fuente[{7'h7F, 4'(k)}] == recuadro[127 - 8 * k -: 8], $sformatf("fuente: el renglón %0d del recuadro", k));
        end
    endtask

    // El modo cambia solo al empezar un cuadro
    reg modo_antes = 0;
    always @(posedge clk_pixel) begin
        if (rst_video && modo !== modo_antes) revisar(px == 0 && py == 0, $sformatf("el modo cambió en (%0d, %0d)", px, py));
        modo_antes <= modo;
    end

    task automatic probar_hdmi(int cols, int rens, int t, bit opa, int x, int y, bit m = 0);
        bit       de[3], hs, vs, antes_vs = 1;        // Hasta que suba: puede empezar a media sincronía
        bit [1:0] c[3];
        bit [7:0] d[3];
        bit [9:0] canal[3];
        // 1920×1080 en 2200×1125 o 1280×720 en 1650×750; sincronías desde 2008 y 1084 o 1390 y 725
        int ancho = m ? 1280 : 1920, alto = m ? 720 : 1080, total_x = m ? 1650 : 2200, total_y = m ? 750 : 1125;
        int hs0 = m ? 1390 : 2008, hs1 = m ? 1430 : 2052, vs0 = m ? 725 : 1084, vs1 = m ? 730 : 1089;
        columnas = cols; renglones = rens; tamano = t; opaca = opa; x0 = x; y0 = y;
        repeat (1000) @(negedge clk_pixel);            // A media línea
        modo_pedido = m;
        rst_video = 1;
        while (modo !== m) @(negedge clk_pixel);
        // Hasta que empiece una sincronía vertical: es la línea vs0, columna 0
        for (int k = 0; ; k++) begin
            @(negedge clk_pixel);
            decodificar(azul, de[0], c[0], d[0]);
            vs = !de[0] & c[0][1];
            if (!antes_vs && vs) break;
            antes_vs = vs;
            if (k > 3000000) begin revisar(0, "no hay sincronía vertical"); return; end
        end
        for (int n = 0; n < total_x * total_y; n++) begin
            int x = n % total_x, y = (n / total_x + vs0) % total_y;
            bit e_de = x < ancho && y < alto;
            if (n > 0) @(negedge clk_pixel);
            canal = '{azul, verde, rojo};
            for (int i = 0; i < 3; i++) decodificar(canal[i], de[i], c[i], d[i]);
            revisar(de[0] == e_de && de[1] == e_de && de[2] == e_de,
                    $sformatf("(%0d, %0d): datos en %b%b%b", x, y, de[2], de[1], de[0]));
            if (e_de) begin
                revisar({d[2], d[1], d[0]} == patron(x, y),
                        $sformatf("(%0d, %0d): %h en vez de %h", x, y, {d[2], d[1], d[0]}, patron(x, y)));
            end else begin
                hs = c[0][0]; vs = c[0][1];
                revisar(hs == (x >= hs0 && x < hs1), $sformatf("(%0d, %0d): hsync en %b", x, y, hs));
                revisar(vs == (y >= vs0 && y < vs1), $sformatf("(%0d, %0d): vsync en %b", x, y, vs));
                revisar(c[1] == 0 && c[2] == 0, $sformatf("(%0d, %0d): control de verde y rojo en %b %b", x, y, c[1], c[2]));
            end
        end
        $display("hdmi: un cuadro de %0d×%0d revisado, con %0d × %0d letras de %0d×%0d desde (%0d, %0d)%s",
                 total_x, total_y, cols, rens, 8 << t, 16 << t, x, y, opa ? ", opaca" : "");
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
        probar_tmds();
        probar_fuente();
        probar_serializador();
        probar_hdmi(100, 40, 0, 1, 333, 101);
        probar_hdmi(50, 15, 2, 0, 1700, 900);           // Se sale por la derecha y por abajo
        probar_hdmi(80, 2, 1, 0, 0, 656, 1);            // 720p60, con la terminal de dos renglones abajo
        probar_hdmi(40, 10, 1, 1, 1200, 600, 1);        // Se sale de los 1280×720
        probar_hdmi(100, 40, 0, 1, 333, 101);           // Y de vuelta a 1080p30
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
