`timescale 1ns / 1ps

// -----------------------------------------------------------------------------
// tb_pantalla: la terminal de texto contra un modelo que guarda sus letras en un arreglo y, para
// subir el texto, copia los renglones.
// - Cada ciclo, ocupada, el cursor, el formato y el lugar deben ser los del modelo: así se revisa
//   cuánto dura cada borrado y que lo que llega mientras tanto se pierda.
// - Primero casos escogidos con 80 × 25: al reiniciar, una línea justa seguida de \n, subir desde
//   abajo con \n y con una letra, \b, \f y los recuadros de 0x7F en adelante.
// - Después, bytes, cursores y formatos al azar (de 1 a 240 columnas y de 1 a 67 renglones, y
//   fuera de eso). Cada tanto, la terminal completa se lee por el puerto del video, con
//   clk_pixel a 74.25 MHz, y se compara con la del modelo.
// - Todo, con la terminal de la placa, de 16,384 letras, y con la del chip, de 2,048, donde los
//   formatos que no caben no cambian ni las columnas ni los renglones.
// -----------------------------------------------------------------------------
module tb_pantalla;
    wire [1:0] lista;
    int        malos_14, malos_11;
    prueba_pantalla #(14, 120, 33) de_la_placa (lista[0], malos_14);
    prueba_pantalla #(11, 80, 25)  del_chip    (lista[1], malos_11);
    initial begin
        wait (&lista);
        if (malos_14 + malos_11 == 0) $display("RESULTADO: OK");
        else                          $display("RESULTADO: FALLA (%0d y %0d)", malos_14, malos_11);
        $finish;
    end
endmodule

module prueba_pantalla #(parameter BITS, C0, R0) (output bit lista, output int malos);
    task automatic revisar(bit bien, string que);
        if (!bien) begin
            malos++;
            if (malos <= 10) $display("FALLA con %0d letras: %s", 1 << BITS, que);
        end
    endtask

    reg         clk = 0, clk_pixel = 0, rst_n = 0, escribir = 0, poner_cursor = 0, poner_formato = 0, poner_lugar = 0;
    reg  [31:0] dato = 0;
    reg  [6:0]  renglon = 0;
    reg  [7:0]  columna = 0;
    wire        ocupada;
    wire [15:0] cursor;
    wire [31:0] formato, lugar;
    wire [6:0]  letra;
    always #10 clk = ~clk;                 // 50 MHz
    always #6.734 clk_pixel = ~clk_pixel;  // 74.25 MHz

    pantalla #(.BITS(BITS)) dut (
        .clk           (clk),
        .rst_n         (rst_n),
        .escribir      (escribir),
        .poner_cursor  (poner_cursor),
        .poner_formato (poner_formato),
        .poner_lugar   (poner_lugar),
        .dato          (dato[26:0]),
        .ocupada       (ocupada),
        .cursor        (cursor),
        .formato       (formato),
        .lugar         (lugar),
        .clk_pixel     (clk_pixel),
        .renglon       (renglon),
        .columna       (columna),
        .letra         (letra)
    );

    // ---- El modelo
    bit [6:0] m[67][240];
    int       R = R0, C = C0, T = 1, opaca = 0, x0 = 0, y0 = 12;
    int       f, c, quedan;                // Fila, columna y ciclos que falta de estar ocupada
    bit       pendiente;                   // Se escribió en la última columna

    function automatic void subir();
        for (int i = 0; i < R - 1; i++) m[i] = m[i + 1];
        for (int k = 0; k < C; k++) m[R - 1][k] = 7'h20;
    endfunction

    function automatic void borrar_todo();
        foreach (m[i, k]) m[i][k] = 7'h20;
        f = 0; c = 0; pendiente = 0; quedan = R * C;
    endfunction

    function automatic void modelo_byte(bit [7:0] b);
        if (b >= 8'h20) begin
            if (pendiente) begin
                pendiente = 0; c = 0;
                if (f < R - 1) f++;
                else begin subir(); quedan = C - 1; end
            end
            m[f][c] = b >= 8'h7F ? 7'h7F : b[6:0];
            if (c == C - 1) pendiente = 1; else c++;
        end else case (b)
            8'h0D: begin c = 0; pendiente = 0; end
            8'h0A: begin
                c = 0; pendiente = 0;
                if (f < R - 1) f++;
                else begin subir(); quedan = C; end
            end
            8'h08: if (pendiente) pendiente = 0; else if (c > 0) c--;
            8'h0C: borrar_todo();
        endcase
    endfunction

    // Un ciclo de clk: que es 0 (nada), 1 (escribir un byte), 2 (poner el cursor), 3 (el formato)
    // o 4 (el lugar). Empieza y acaba en la bajada de clk, donde se revisa lo de afuera
    task automatic ciclo(int que, bit [31:0] v = 0);
        bit libre = quedan == 0;
        int cp, rp;
        escribir = que == 1; poner_cursor = que == 2; poner_formato = que == 3; poner_lugar = que == 4; dato = v;
        if (quedan > 0) quedan--;          // Ocupada: el byte se pierde
        if (que == 3) begin
            cp = v[7:0] == 0 ? 1 : v[7:0] > 240 ? 240 : v[7:0];
            rp = v[14:8] == 0 ? 1 : v[14:8] > 67 ? 67 : v[14:8];
            if (cp * rp < 1 << BITS) begin C = cp; R = rp; end
            T = v[17] ? 2 : v[17:16];
            opaca = v[20];
            borrar_todo();
        end else if (que == 4) begin
            x0 = v[10:0]; y0 = v[26:16];
        end else if (que == 2) begin
            f = v[15:8] >= R ? R - 1 : v[15:8];
            c = v[7:0] >= C ? C - 1 : v[7:0];
            pendiente = 0;
        end else if (que == 1 && libre) modelo_byte(v[7:0]);
        @(negedge clk);
        escribir = 0; poner_cursor = 0; poner_formato = 0; poner_lugar = 0;
        revisar(ocupada == (quedan > 0), $sformatf("ocupada en %b y debía faltar %0d", ocupada, quedan));
        revisar(cursor == 16'(f << 8 | c), $sformatf("cursor en %h y debía ser fila %0d, columna %0d", cursor, f, c));
        revisar(formato == {11'd0, 1'(opaca), 2'd0, 2'(T), 1'b0, 7'(R), 8'(C)} && lugar == {5'd0, 11'(y0), 5'd0, 11'(x0)},
                $sformatf("formato %h y lugar %h", formato, lugar));
    endtask

    // Solo letras: SystemVerilog no conoce \r ni \b en una cadena, y los de control van como bytes
    localparam bit [7:0] BS = 8'h08, LF = 8'h0A, FF = 8'h0C, CR = 8'h0D;
    task automatic letras(string s);
        foreach (s[i]) ciclo(1, s[i]);
    endtask

    // Cuántos ciclos sigue ocupada
    task automatic contar(int esperado, string que);
        int n = 0;
        while (ocupada && n < 5000) begin ciclo(0); n++; end
        revisar(n == esperado, $sformatf("%s: ocupada %0d ciclos en vez de %0d", que, n, esperado));
    endtask

    // La terminal completa por el puerto del video: la letra llega dos ciclos de clk_pixel después
    task automatic leer_pantalla(string cuando);
        int distintas = 0;
        while (quedan > 0) ciclo(0);
        for (int n = 0; n <= R * C + 1; n++) begin
            @(negedge clk_pixel);
            if (n > 1 && letra !== m[(n - 2) / C][(n - 2) % C]) begin
                distintas++;
                if (distintas <= 3)
                    revisar(0, $sformatf("%s (%0d × %0d): en (%0d, %0d) está %h y debía estar %h", cuando, C, R,
                                         (n - 2) / C, (n - 2) % C, letra, m[(n - 2) / C][(n - 2) % C]));
            end
            renglon = n / C; columna = n % C;
        end
        revisar(distintas == 0, $sformatf("%s: %0d letras distintas", cuando, distintas));
        @(negedge clk);
    endtask

    task automatic reiniciar();
        rst_n = 0;
        repeat (3) @(negedge clk);
        R = R0; C = C0; T = 1; opaca = 0; x0 = 0; y0 = 12;
        borrar_todo();
        rst_n = 1;
    endtask

    initial begin
        automatic int lineas = 0, subidas = 0, perdidas = 0;
        @(negedge clk);
        reiniciar();
        contar(C0 * R0, "al reiniciar");
        leer_pantalla("al reiniciar");
        ciclo(3, 32'h0001_1950);                  // 80 × 25, letras de 16×32
        contar(2000, "al poner 80 × 25");
        ciclo(4, {5'd0, 11'd60, 5'd0, 11'd320});

        // Una línea justa: el \n que sigue baja un solo renglón
        for (int i = 0; i < 80; i++) ciclo(1, "a" + i % 26);
        ciclo(1, LF);
        letras("segunda");
        revisar(cursor == 16'h0107, "una línea de 80 letras y \\n no bajó un solo renglón");
        // \r y \b, también justo después de la columna 79
        ciclo(1, CR); letras("S"); ciclo(1, BS); ciclo(1, BS); letras("X");
        ciclo(2, {8'd5, 8'd70});
        for (int i = 0; i < 10; i++) ciclo(1, "0" + i);
        ciclo(1, BS); letras("Y Z"); ciclo(1, BS); ciclo(1, BS); ciclo(1, BS);
        // Recuadros, y lo que no hace nada
        ciclo(2, {8'd200, 8'd200});
        ciclo(1, 8'h7F); ciclo(1, 8'h80); ciclo(1, 8'hFF); ciclo(1, 8'h09); ciclo(1, 8'h1B); ciclo(1, 8'h00);
        leer_pantalla("casos escogidos");

        // Subir desde abajo: con \n, 80 ciclos; con una letra después de la columna 79, 79
        ciclo(2, {8'd24, 8'd3});
        letras("abajo"); ciclo(1, LF);
        contar(80, "subir con \\n");
        ciclo(2, {8'd24, 8'd0});
        for (int i = 0; i < 80; i++) ciclo(1, "A" + i % 26);
        ciclo(1, "!");
        contar(79, "subir con una letra");
        leer_pantalla("al subir");
        // Lo que llega mientras borra se pierde
        ciclo(1, LF); letras("perdido");
        contar(73, "subir con \\n y siete letras perdidas");
        leer_pantalla("lo que llega mientras borra");
        ciclo(1, FF);
        contar(2000, "borrar con \\f");
        leer_pantalla("después de \\f");

        // Con una sola columna, cada letra cae en la última
        ciclo(3, 32'h0000_0301);
        contar(3, "al poner 1 × 3");
        letras("abcd"); ciclo(1, LF); letras("e"); ciclo(1, BS); letras("fg");
        leer_pantalla("una columna");

        // Al azar: sobre todo letras y \n, para que suba seguido. Casi siempre espera a que no
        // esté ocupada, como imprimir; si no, el byte se pierde. A veces cambia el formato
        for (int k = 0; k < 40000; k++) begin
            automatic int r = $urandom % 1000;
            automatic bit [7:0] b = r < 700 ? 8'h20 + $urandom % 95
                        : r < 800 ? LF
                        : r < 830 ? CR
                        : r < 860 ? BS
                        : r < 862 ? FF
                        : r < 900 ? $urandom % 32
                        : 8'h7F + $urandom % 129;
            if ($urandom % 8 != 0) while (quedan > 0) ciclo(0);
            if (k % 5000 == 4999) begin
                ciclo(3, $urandom % 4 == 0 ? $urandom : {11'd0, 1'($urandom), 2'd0, 2'($urandom), 1'b0, 7'($urandom % 12), 8'($urandom % 30)});
                ciclo(4, $urandom);
            end else if (r >= 980) ciclo(2, {8'($urandom % (R + 5)), 8'($urandom % (C + 5))});
            else if (r >= 940) ciclo(0);
            else begin
                if (quedan > 0) perdidas++;
                else if (b == LF) begin
                    lineas++;
                    if (f == R - 1) subidas++;
                end
                ciclo(1, b);
            end
            if (k % 2000 == 1999) leer_pantalla($sformatf("al azar, %0d", k + 1));
        end
        $display("pantalla: 40000 al azar, %0d bajadas con \\n (%0d subieron), %0d bytes perdidos por ocupada",
                 lineas, subidas, perdidas);

        // Al reiniciar se borra todo
        reiniciar();
        contar(C0 * R0, "al reiniciar otra vez");
        leer_pantalla("al reiniciar otra vez");
        lista = 1;
    end
endmodule
