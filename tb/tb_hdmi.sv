`timescale 1ns / 1ps

// -----------------------------------------------------------------------------
// tb_hdmi: la salida HDMI de 640×480 a 60 Hz.
// - tmds solo, con bytes, sincronías y huecos al azar: cada símbolo se decodifica y da lo que
//   entró, y la disparidad de lo transmitido (unos menos ceros) nunca pasa de 8.
// - hdmi: desde que empieza una sincronía vertical se decodifica un cuadro completo, símbolo por
//   símbolo: 800×525, sincronías negativas en su lugar, solo control fuera de la imagen y el
//   patrón (borde blanco y ocho barras) dentro.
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
    reg        clk_pixel = 0, clk_serial = 0, rst_video = 0, serie = 0;
    wire [9:0] azul, verde, rojo;
    always #20 clk_pixel = ~clk_pixel;
    // 5 veces clk_pixel, en fase. Solo corre en la prueba del serializador: los modelos de
    // OSERDESE2 son lentos
    always #4  clk_serial = serie & ~clk_serial;
    hdmi u_hdmi (.clk_pixel(clk_pixel), .rst_n(rst_video), .azul(azul), .verde(verde), .rojo(rojo));

    function automatic bit [23:0] patron(int x, int y);
        bit [23:0] barras[8] = '{24'hFFFFFF, 24'hFFFF00, 24'h00FFFF, 24'h00FF00,
                                 24'hFF00FF, 24'hFF0000, 24'h0000FF, 24'h000000};
        if (x == 0 || x == 639 || y == 0 || y == 479) return 24'hFFFFFF;
        return barras[x / 80];
    endfunction

    task automatic probar_hdmi;
        bit       de[3], hs_n, vs_n, antes_vs_n = 1;
        bit [1:0] c[3];
        bit [7:0] d[3];
        bit [9:0] canal[3];
        repeat (5) @(negedge clk_pixel);
        rst_video = 1;
        // Hasta que empiece una sincronía vertical: es la línea 490, columna 0
        for (int k = 0; ; k++) begin
            @(negedge clk_pixel);
            decodificar(azul, de[0], c[0], d[0]);
            vs_n = de[0] | c[0][1];
            if (antes_vs_n && !vs_n) break;
            antes_vs_n = vs_n;
            if (k > 600000) begin revisar(0, "no hay sincronía vertical"); return; end
        end
        for (int n = 0; n < 800 * 525; n++) begin
            int x = n % 800, y = (n / 800 + 490) % 525;
            bit e_de = x < 640 && y < 480;
            if (n > 0) @(negedge clk_pixel);
            canal = '{azul, verde, rojo};
            for (int i = 0; i < 3; i++) decodificar(canal[i], de[i], c[i], d[i]);
            revisar(de[0] == e_de && de[1] == e_de && de[2] == e_de,
                    $sformatf("(%0d, %0d): datos en %b%b%b", x, y, de[2], de[1], de[0]));
            if (e_de) begin
                revisar({d[2], d[1], d[0]} == patron(x, y),
                        $sformatf("(%0d, %0d): %h en vez de %h", x, y, {d[2], d[1], d[0]}, patron(x, y)));
            end else begin
                hs_n = c[0][0]; vs_n = c[0][1];
                revisar(hs_n == !(x >= 656 && x < 752), $sformatf("(%0d, %0d): hsync en %b", x, y, !hs_n));
                revisar(vs_n == !(y >= 490 && y < 492), $sformatf("(%0d, %0d): vsync en %b", x, y, !vs_n));
                revisar(c[1] == 0 && c[2] == 0, $sformatf("(%0d, %0d): control de verde y rojo en %b %b", x, y, c[1], c[2]));
            end
        end
        $display("hdmi: un cuadro de 800×525 revisado");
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
        probar_serializador();
        probar_hdmi();
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
