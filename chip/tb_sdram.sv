`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// tb_sdram: el controlador de la SDRAM contra sus dos memorias, que revisan sus tiempos. Órdenes al azar de varias
// imágenes a la vez, como las de la imagen, el dibujo y la Z de la gpu; todo lo leído se compara con lo escrito.
// Después mide cuántos ciclos cuesta cada orden en los casos que importan.
// -----------------------------------------------------------------------------
module tb_sdram;
    localparam real T = 13.468;
    reg          clk = 0, rst_n = 0;
    always #(T / 2) clk = ~clk;
    wire         clk_lee;
    assign #2 clk_lee = ~clk;

    reg          pide = 0, pide_leer = 0;
    reg  [25:3]  pide_dir = 0;
    reg  [127:0] pide_dato = 0;
    reg  [15:0]  pide_tapa = 0;
    wire         lista, puede, llego;
    wire [127:0] leido;
    wire [12:0]  a;
    wire [1:0]   ba;
    wire [3:0]   dqm;
    wire         ras_n, cas_n, we_n, dq_maneja;
    wire [31:0]  dq_sale, dq = dq_maneja ? dq_sale : 32'bz;
    sdram dut (.*, .dq_entra(dq));
    memoria_sdram m0 (.clk(~clk), .cke(1'b1), .cs_n(1'b0), .dqm(dqm[1:0]), .dq(dq[15:0]),  .*);
    memoria_sdram m1 (.clk(~clk), .cke(1'b1), .cs_n(1'b0), .dqm(dqm[3:2]), .dq(dq[31:16]), .*);

    int errores = 0;
    logic [127:0] mem [int], esperado [$];
    function automatic void mal(string que);
        errores++;
        if (errores < 10) $display("%s en %0t", que, $realtime);
    endfunction

    int lecturas = 0;
    always @(posedge clk) if (llego) begin
        lecturas++;
        if (esperado.size() == 0) mal("llegó sin pedirse");
        else begin
            automatic logic [127:0] e = esperado.pop_front();
            if (leido !== e) mal($sformatf("leyó %h y era %h", leido, e));
        end
    end

    // Una orden: la pone tras la subida y espera a que entre. pide se queda en 1: la que sigue entra enseguida, o quien hace
    // una pausa lo baja. Bajarlo aquí y subirlo en el mismo instante, Verilator 5.054 no lo entiende
    task automatic orden(input bit leer, input [25:3] dir, input [127:0] dato, input [15:0] tapa);
        logic [127:0] v = mem.exists(dir) ? mem[dir] : '0;
        pide <= 1; pide_leer <= leer; pide_dir <= dir; pide_dato <= dato; pide_tapa <= tapa;
        @(posedge clk);
        while (!puede) @(posedge clk);
        if (leer) esperado.push_back(v);
        else begin
            for (int b = 0; b < 16; b++) if (!tapa[b]) v[8 * b +: 8] = dato[8 * b +: 8];
            mem[dir] = v;
        end
    endtask
    task automatic vaciar; pide <= 0; @(posedge clk); while (esperado.size() > 0) @(posedge clk); repeat (30) @(posedge clk); endtask

    // Mide n órdenes de un caso, en ciclos por orden
    function automatic [25:3] punto(input int imagen, input int renglon, input int col); return {imagen[4:0], renglon[10:0], col[6:0]}; endfunction
    longint c0;
    longint ciclo = 0;
    always @(posedge clk) ciclo++;
    task automatic medir(input string que, input int caso, input real maximo);
        real r;
        vaciar();
        c0 = ciclo;
        for (int i = 0; i < 4000; i++) case (caso)
            0: orden(1, punto(1, i / 80, i % 80), 0, 0);                                                // La imagen, renglón por renglón
            1: orden(0, punto(2, i / 8, i % 8), {4{$urandom}}, 0);                                      // Un cuadro de 128 puntos de ancho
            2: orden(i % 2 == 0, punto(3 + i % 2, i / 40, (i / 2) % 20), {4{$urandom}}, 0);             // Copiar de una imagen a otra, de una en una
            3: orden(i % 16 < 8, punto(i % 16 < 8 ? 3 : 4, i / 64, (i % 8) + 8 * ((i / 16) % 4)), {4{$urandom}}, 0);   // De ocho en ocho
            default: orden($urandom, punto($urandom % 32, $urandom, $urandom), {4{$urandom}}, 0);       // Todo al azar
        endcase
        vaciar();
        r = real'(ciclo - c0 - 30) / 4000;
        $display("tb_sdram: %s, %.2f ciclos por orden, %.0f MB/s", que, r, 16 / (r * T) * 1000);
        if (r > maximo) mal({que, ": lento"});
    endtask

    initial begin
        static int imagen [6], renglon [6], col [6];
        repeat (5) @(posedge clk);
        rst_n <= 1;
        // Al azar: seis lugares que avanzan, brincan de renglón o de imagen, con pausas
        foreach (imagen[i]) begin imagen[i] = $urandom % 32; renglon[i] = $urandom % 2048; col[i] = $urandom % 128; end
        while (!lista) @(posedge clk);
        for (int n = 0; n < 60000; n++) begin
            automatic int i = $urandom % 6;
            if ($urandom % 4 == 0) i = 0;
            orden($urandom % 2, punto(imagen[i], renglon[i], col[i]), {$urandom, $urandom, $urandom, $urandom}, $urandom % 3 == 0 ? $urandom : 0);
            case ($urandom % 16)
                0: imagen[i]  = $urandom % 32;
                1: renglon[i] = $urandom % 8;
                2: col[i]     = $urandom % 4;
                3: begin col[i] = $urandom % 4; renglon[i]++; end
                4, 5: ;                                      // Otra vez ahí mismo
                default: col[i] = (col[i] + 1) % 128;
            endcase
            if ($urandom % 40 == 0) begin pide <= 0; repeat (1 + $urandom % 60) @(posedge clk); end
        end
        vaciar();
        $display("tb_sdram: %0d lecturas, %0d refrescos", lecturas, m0.refrescos);
        medir("leer la imagen", 0, 4.2);
        medir("llenar un cuadro", 1, 4.3);
        medir("copiar de una en una", 2, 5.8);
        medir("copiar de ocho en ocho", 3, 4.4);
        medir("todo al azar", 4, 6.5);
        if (m0.faltas + m1.faltas > 0) mal("la memoria se quejó");
        if (!m0.fresca() || !m1.fresca()) mal("faltaron refrescos");
        if (errores == 0) $display("RESULTADO: OK"); else $display("RESULTADO: FALLA (%0d errores)", errores);
        $finish;
    end
    initial begin #40_000_000 $display("RESULTADO: FALLA (se atoró)"); $finish; end
endmodule
