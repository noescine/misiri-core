`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// tb_puente: el puente entre dos chips, puente_nucleo de un lado y puente_aparatos del otro, unidos solo por sus líneas.
//
// - azar: sin núcleo. Un lado pide como él, con peticiones que una interrupción corta y se repiten después, y el otro
//   contesta como los aparatos. Cada escritura debe llegar una vez y en orden, y una lectura que saca algo de una cola
//   no puede perder ni repetir nada. Con 4, 8 y 16 líneas, y con relojes iguales y muy distintos.
// - Después, misiri_soc de un lado y los aparatos de tb_programas del otro: el programa entra por el puente, corre y
//   revisa sus resultados. El último, CORTES, lee la cola mientras lo interrumpen. Al final, cuántos ciclos cuesta una
//   lectura.
// -----------------------------------------------------------------------------
module azar #(parameter LINEAS = 8, parameter real A = 16, parameter real B = 16) (output bit listo, output int errores);
    reg clk_a = 0, clk_b = 0, encendido = 0;
    always #(A / 2) clk_a = ~clk_a;
    initial begin #($urandom_range(1, 15)); forever #(B / 2) clk_b = ~clk_b; end

    // ---- Los dos lados
    wire              ab_clk, ab_vale, ab_credito, ba_clk, ba_vale, ba_credito;
    wire [LINEAS-1:0] ab_d, ba_d;
    reg  [27:2]       a_addr = 0;
    reg  [31:0]       a_wdata = 0;
    reg  [3:0]        a_we = 0;
    reg               a_req = 0;
    wire [31:0]       a_rdata;
    wire              a_ready, a_firme, corre, c_we;
    wire [7:1]        a_irq;
    reg  [7:1]        a_ack = 0;
    wire [12:0]       c_indice;
    wire [31:0]       c_dato;
    puente_nucleo #(.LINEAS(LINEAS)) a (
        .clk(clk_a), .encendido(encendido), .rst_programa_n(corre),
        .x_addr(a_addr), .x_wdata(a_wdata), .x_we(a_we), .x_req(a_req), .x_rdata(a_rdata), .x_ready(a_ready), .x_firme(a_firme), .irq_vect(a_irq), .irq_ack(a_ack),
        .carga_we(c_we), .carga_indice(c_indice), .carga_dato(c_dato),
        .s_clk(ab_clk), .s_vale(ab_vale), .s_d(ab_d), .s_credito(ab_credito), .e_clk(ba_clk), .e_vale(ba_vale), .e_d(ba_d), .e_credito(ba_credito));

    wire [27:2]       b_addr;
    wire [31:0]       b_wdata;
    wire [3:0]        b_we;
    wire              b_req;
    reg  [31:0]       b_rdata;
    reg               b_ready = 1, b_corre = 0, b_carga = 0;
    reg  [7:1]        b_irq = 0;
    wire [7:1]        b_ack;
    reg  [12:0]       b_indice = 0;
    reg  [31:0]       b_dato = 0;
    puente_aparatos #(.LINEAS(LINEAS)) b (
        .clk(clk_b), .encendido(encendido), .rst_programa_n(b_corre),
        .x_addr(b_addr), .x_wdata(b_wdata), .x_we(b_we), .x_req(b_req), .x_rdata(b_rdata), .x_ready(b_ready), .irq_vect(b_irq), .irq_ack(b_ack),
        .carga_we(b_carga), .carga_indice(b_indice), .carga_dato(b_dato),
        .s_clk(ba_clk), .s_vale(ba_vale), .s_d(ba_d), .s_credito(ba_credito), .e_clk(ab_clk), .e_vale(ab_vale), .e_d(ab_d), .e_credito(ab_credito));

    function automatic void mal(string que);
        errores++;
        if (errores < 6) $display("  %0d lineas, %0.1f y %0.1f ns: %s en %0t", LINEAS, A, B, que, $realtime);
    endfunction

    // ---- Los aparatos: 16 registros y, en la dirección 16, una cola de la que cada lectura saca el número que sigue
    logic [31:0] regs [16];
    bit          fin = 1;
    logic [61:0] manda [$], carga [$];
    int          sacados = 0, avisos [8], tomados [8];
    always @(posedge clk_b) #0.2 b_ready = $urandom_range(0, 3) != 0;
    always_comb b_rdata = !b_req || b_we != 0 || !b_ready ? 'x : b_addr == 16 ? sacados : regs[b_addr[5:2]];
    always @(posedge clk_b) begin
        if (b_req && b_ready) begin
            if (b_we != 0) begin
                if (manda.size() == 0) mal("llegó una escritura de más");
                else begin
                    automatic logic [61:0] e = manda.pop_front();
                    if (e !== {b_we, b_wdata, b_addr}) mal($sformatf("llegó %h y era %h", {b_we, b_wdata, b_addr}, e));
                    #0.1;
                    for (int k = 0; k < 4; k++) if (e[58 + k]) regs[e[3:0]][8*k +: 8] = e[26 + 8*k +: 8];
                end
            end else if (b_addr == 16) #0.1 sacados++;
        end else if (b_req === 'x) mal("x_req sin valor");
    end
    // Las interrupciones: cada línea vuelve a subir solo si ya se atendió, así que las cuentas deben ser iguales
    always @(posedge clk_b) begin
        automatic logic [7:1] ack = b_ack;
        automatic int         k = $urandom_range(1, 200);
        #0.2 b_irq &= ~ack;
        if (b_corre && k < 8 && avisos[k] == tomados[k] && !fin) begin b_irq[k] = 1; avisos[k]++; end
    end
    always @(posedge clk_a) begin
        automatic logic [7:1] hay = a_irq;
        #0.2 a_ack = 0;
        for (int k = 1; k < 8; k++) if (hay[k] && $urandom_range(0, 9) == 0 && a_ack == 0) begin a_ack[k] = 1; tomados[k]++; end
        @(negedge clk_a);
        if (a_ack != 0) begin @(posedge clk_a) #0.2 a_ack = 0; @(posedge clk_a); end
    end
    always @(posedge clk_a) if (c_we) begin
        automatic logic [44:0] e = carga.size() == 0 ? 'x : carga.pop_front();
        if (corre) mal("una carga con el nucleo corriendo");
        if (e !== {c_indice, c_dato}) mal($sformatf("la carga trajo %h y era %h", {c_indice, c_dato}, e));
    end

    // ---- El núcleo
    logic [31:0] modelo [16];
    int          leidos = 0;
    // Una petición: si la cortan, atiende la interrupción, que hace otras peticiones, y la repite
    task automatic pedir(input bit escribe, input int dir, input bit cortable);
        logic [31:0] dato = $urandom();
        logic [3:0]  we = escribe ? $urandom_range(1, 15) : 0;
        int          aguanta = cortable && $urandom_range(0, 2) == 0 ? $urandom_range(0, 40) : 1000000;
        while (1) begin
            a_req = 1; a_addr = dir; a_we = we; a_wdata = escribe ? dato : 'x;
            @(posedge clk_a);
            if (a_ready === 1) break;
            if (a_ready === 1'bx) mal("x_ready sin valor");
            #0.2;
            if (aguanta <= 0 && !a_firme) begin
                a_req = 0; a_we = 0; a_addr = 'x;
                repeat ($urandom_range(0, 30)) @(posedge clk_a);
                #0.2;
                repeat ($urandom_range(0, 4)) begin
                    automatic int d = $urandom_range(0, 1) == 0 ? dir : $urandom_range(0, 16);
                    pedir(d < 16 && $urandom_range(0, 1) == 0, d, 0);
                end
                aguanta = 1000000;
            end else aguanta--;
        end
        if (escribe) begin
            manda.push_back({we, dato, 26'(dir)});
            for (int k = 0; k < 4; k++) if (we[k]) modelo[dir][8*k +: 8] = dato[8*k +: 8];
        end else if (dir == 16) begin
            if (a_rdata !== leidos) mal($sformatf("de la cola salió %0d y seguía %0d", a_rdata, leidos));
            leidos = a_rdata + 1;
        end else if (a_rdata !== modelo[dir]) mal($sformatf("leyó %h de %0d y era %h", a_rdata, dir, modelo[dir]));
        #0.2 a_req = 0; a_we = 0; a_addr = 'x;
    endtask

    task automatic cargar(input int n);
        @(posedge clk_b) #0.2 b_corre = 0;
        repeat (200) @(posedge clk_b);
        for (int k = 0; k < n; k++) begin
            repeat (39 + int'(40 * A / B)) @(posedge clk_b);
            #0.2 b_carga = 1; b_indice = $urandom(); b_dato = $urandom(); carga.push_back({b_indice, b_dato});
            @(posedge clk_b) #0.2 b_carga = 0;
        end
        repeat (40) @(posedge clk_b);
        #0.2 b_corre = 1;
    endtask

    initial begin
        foreach (regs[k]) begin regs[k] = $urandom(); modelo[k] = regs[k]; end
        #300 encendido = 1;
        repeat (3) begin
            cargar(30);
            wait (corre);
            fin = 0;                             // Lo que se avise antes de reiniciar no llega
            if (carga.size() != 0) mal("faltan palabras de la carga");
            @(posedge clk_a) #0.2;
            repeat (1000) begin
                automatic int d = $urandom_range(0, 22);
                if ($urandom_range(0, 3) == 0) begin repeat ($urandom_range(1, 20)) @(posedge clk_a); #0.2; end
                pedir(d < 16 && $urandom_range(0, 1) == 0, d > 16 ? 16 : d, 1);
            end
            fin = 1;
            repeat (2000) @(posedge clk_a);
            if (manda.size() != 0) mal("faltan escrituras");
            if (leidos != sacados) mal($sformatf("sacó %0d de la cola y leyó %0d", sacados, leidos));
            for (int k = 1; k < 8; k++) if (avisos[k] != tomados[k] || avisos[k] < 3) mal($sformatf("interrupcion %0d: %0d avisos y %0d atendidos", k, avisos[k], tomados[k]));
        end
        listo = 1;
    end
endmodule

module tb_puente;
    localparam int CASOS = 5;
    bit listos [CASOS];
    int malos [CASOS];
    azar #(8, 16.667, 16.667) a0 (listos[0], malos[0]);
    azar #(4, 16.667, 13.468) a1 (listos[1], malos[1]);
    azar #(16, 36.168, 13.468) a2 (listos[2], malos[2]);
    azar #(8, 10.0, 40.0)     a3 (listos[3], malos[3]);
    azar #(8, 40.0, 10.0)     a4 (listos[4], malos[4]);

    // ---- MISIRI en dos: misiri_soc aquí, y del otro lado del puente, los aparatos
    reg         clk = 0, clk_b = 0, encendido = 0, corre_b = 0;
    always #8.333 clk = ~clk;
    initial begin #5; forever #8.333 clk_b = ~clk_b; end
    wire        sale_clk, sale_vale, sale_credito, entra_clk, entra_vale, entra_credito, corre;
    wire [7:0]  sale_d, entra_d;
    wire [27:2] x_addr, y_addr;
    wire [31:0] x_wdata, x_rdata, y_wdata, carga_dato;
    wire [3:0]  x_we, y_we;
    wire        x_req, x_ready, x_firme, y_req, carga_we, cs_n, sck, mosi, miso;
    wire [7:1]  irq_vect, irq_ack, y_ack;
    wire [12:0] carga_indice;
    reg  [7:1]  lineas = 0;
    reg  [31:0] azaroso = 0, c_dato = 0;
    bit         cortes = 0;                                 // Corre CORTES
    int         sacado = 0, suyo = 0;                       // La cola de CORTES, y su registro: cuántas veces entró al manejador
    reg  [12:0] c_indice = 0;
    reg         c_we = 0, y_ready = 1;
    misiri_soc soc (
        .clk(clk), .rst_n(corre), .core_enable(1'b1), .carga_we(carga_we), .carga_indice(carga_indice), .carga_dato(carga_dato),
        .irq_vect(irq_vect), .irq_ack(irq_ack), .x_addr(x_addr), .x_wdata(x_wdata), .x_we(x_we), .x_req(x_req), .x_rdata(x_rdata), .x_ready(x_ready), .x_firme(x_firme),
        .flash_sck(sck), .flash_cs_n(cs_n), .flash_mosi(mosi), .flash_miso(miso));
    pullup (miso);
    w25q chip (.sck(sck), .cs_n(cs_n), .mosi(mosi), .miso(miso));
    puente_nucleo p_n (
        .clk(clk), .encendido(encendido), .rst_programa_n(corre),
        .x_addr(x_addr), .x_wdata(x_wdata), .x_we(x_we), .x_req(x_req), .x_rdata(x_rdata), .x_ready(x_ready), .x_firme(x_firme), .irq_vect(irq_vect), .irq_ack(irq_ack),
        .carga_we(carga_we), .carga_indice(carga_indice), .carga_dato(carga_dato),
        .s_clk(sale_clk), .s_vale(sale_vale), .s_d(sale_d), .s_credito(sale_credito),
        .e_clk(entra_clk), .e_vale(entra_vale), .e_d(entra_d), .e_credito(entra_credito));
    puente_aparatos p_a (
        .clk(clk_b), .encendido(encendido), .rst_programa_n(corre_b),
        .x_addr(y_addr), .x_wdata(y_wdata), .x_we(y_we), .x_req(y_req), .x_ready(y_ready), .irq_vect(lineas), .irq_ack(y_ack),
        .x_rdata(!y_req || !y_ready || y_we != 0 ? 'x : y_addr == 2 ? {24'd0, lineas, 1'b0} : y_addr == 3 ? azaroso : y_addr == 16 ? sacado : y_addr == 17 ? suyo : 0),
        .carga_we(c_we), .carga_indice(c_indice), .carga_dato(c_dato),
        .s_clk(entra_clk), .s_vale(entra_vale), .s_d(entra_d), .s_credito(entra_credito),
        .e_clk(sale_clk), .e_vale(sale_vale), .e_d(sale_d), .e_credito(sale_credito));

    // CORTES: cada lectura de 0x2000_0040 da el número que sigue, y debe dar los primeros 8,192 sin perder ninguno. A cada
    // rato lo interrumpe un manejador que escribe en 0x2000_0044 y lee ahí lo que acaba de escribir:
    //          lui s0, 0x20000; la t0, man; csrw mtvec, t0; lui t0, 0xFE0; csrw mie, t0; csrsi mstatus, 8
    //          li s1, 0; li s3, 0; lui s2, 2; li a0, 0
    //      1:  lw t1, 64(s0); bne t1, s1, 2f; addi s1, s1, 1; bne s1, s2, 1b; j 3f
    //      2:  li a0, 1
    //      3:  csrci mstatus, 8; sw a0, 4(s0)
    //      4:  j 4b
    //      man: addi s3, s3, 1; sw s3, 68(s0); lw t2, 68(s0); beq t2, s3, 5f; li t2, 2; sw t2, 4(s0)
    //      5:  mret
    localparam int PALABRAS = 27;
    localparam bit [31:0] CORTES [PALABRAS] = '{
        32'h20000437, 32'h00000297, 32'h04c28293, 32'h30529073, 32'h00fe02b7, 32'h30429073, 32'h30046073, 32'h00000493, 32'h00000993, 32'h00002937,
        32'h00000513, 32'h04042303, 32'h00931863, 32'h00148493, 32'hff249ae3, 32'h0080006f, 32'h00100513, 32'h30047073, 32'h00a42223, 32'h0000006f,
        32'h00198993, 32'h05342223, 32'h04442383, 32'h01338663, 32'h00200393, 32'h00742223, 32'h30200073};
    string       renglon = "";
    bit          termino = 0;
    int          resultado = 0;
    always @(posedge clk_b) begin
        automatic logic [7:1] ack = y_ack;
        automatic bit         hizo = y_req && y_ready && y_we != 0;
        automatic bit         saco = y_req && y_ready && y_we == 0 && y_addr == 16;
        automatic logic [31:0] w = y_wdata, dir = y_addr;
        #0.2 lineas &= ~ack;
        if (saco) sacado++;
        if (cortes && $urandom_range(0, 199) == 0) lineas[$urandom_range(1, 7)] = 1;
        if (hizo) case (dir)
            0: if (w[7:0] == "\n") begin $display("    | %s", renglon); renglon = ""; end else renglon = {renglon, string'(w[7:0])};
            1: begin termino = 1; resultado = w; end
            2: lineas |= w[7:1];
            17: suyo = w;
            default: ;
        endcase
        azaroso = $urandom();
        y_ready = $urandom_range(0, 2) != 0;
    end

    // La carpeta sw/hex, a partir de dónde está este archivo
    function automatic string hex(string nombre);
        string aqui = `__FILE__;
        return {aqui.substr(0, aqui.len() - 18), "sw/hex/", nombre, ".hex"};
    endfunction

    // Lo que tarda cada lectura, vista desde el núcleo
    int espera = 0, lecturas = 0, total = 0, mejor = 1000000, errores = 0;
    always @(posedge clk) if (x_req && x_we == 0) begin
        espera++;
        if (x_ready) begin lecturas++; total += espera; if (espera < mejor) mejor = espera; espera = 0; end
    end else espera = 0;

    string PROGRAMAS [] = '{"basico", "funciones", "flotantes", "trampas", "ensamblador", "CORTES"};
    bit [31:0] programa [8192], w;
    int        palabras, f;
    initial begin
        #300 encendido = 1;
        foreach (PROGRAMAS[k]) begin
            @(posedge clk_b) #0.2 corre_b = 0;
            repeat (200) @(posedge clk_b);
            palabras = 0;
            if (PROGRAMAS[k] == "CORTES") for (int j = 0; j < PALABRAS; j++) begin programa[j] = CORTES[j]; palabras++; end
            else begin
                f = $fopen(hex(PROGRAMAS[k]), "r");
                while (f != 0 && $fscanf(f, "%h", w) == 1) begin programa[palabras] = w; palabras++; end
            end
            for (int j = 0; j < palabras; j++) begin
                #0.2 c_we = 1; c_indice = j; c_dato = programa[j];
                @(posedge clk_b) #0.2 c_we = 0;
                repeat (39) @(posedge clk_b);
            end
            termino = 0; lineas = 0; renglon = "";
            #0.2 corre_b = 1;
            cortes = PROGRAMAS[k] == "CORTES";
            for (int j = 0; j < 400000 && !termino; j++) @(posedge clk_b);
            if (!termino || resultado != 0) begin errores++; $display("%s: FALLA (%0d, %0d)", PROGRAMAS[k], termino, resultado); end
            else $display("%s: bien", PROGRAMAS[k]);
        end
        if (sacado != 8192 || suyo < 500) begin errores++; $display("CORTES: %0d lecturas, y %0d veces en el manejador", sacado, suyo); end
        $display("una lectura tarda %0d ciclos, y %0.1f en promedio con aparatos que se tardan (%0d lecturas)", mejor, real'(total) / lecturas, lecturas);
        foreach (listos[k]) begin wait (listos[k]); errores += malos[k]; end
        if (errores == 0) $display("RESULTADO: OK"); else $display("RESULTADO: FALLA (%0d errores)", errores);
        $finish;
    end
    initial begin #40000000; $display("RESULTADO: FALLA, no termina"); $finish; end
endmodule
`include "../tb/w25q.svh"
