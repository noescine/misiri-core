`timescale 1ns / 1ps
`include "modelo_nucleo.svh"
`include "w25q.svh"
// -----------------------------------------------------------------------------
// tb_programas: programas completos en misiri_soc, con sus memorias de verdad y una flash W25Q.
//
// Cada programa corre al mismo tiempo en el modelo de referencia, que tiene sus propias
// memorias y su temporizador, y sabe en qué ciclo debe contestar cada quien: en cada ciclo se comparan los buses, el PC, los registros y los CSR. Además, el
// programa revisa sus resultados y los ciclos deben ser la suma de lo que tarda cada
// instrucción y de lo que espera a la memoria, contados aparte.
//
// El banco hace de aparatos del bus externo: consola, fin del programa, líneas de
// interrupción (cada una baja cuando el núcleo la reconoce) y números al azar, que se tardan.
// -----------------------------------------------------------------------------
module tb_programas;
    import modelo_nucleo::*;
    localparam int LIMITE = 400000;                      // Ciclos
    localparam int ESPERA_D = 133, ESPERA_I = 135;       // Ciclos que tarda de más lo que está en la flash
    string PROGRAMAS [] = '{"basico", "enteros", "memoria", "funciones", "flotantes", "mandelbrot",
                            "trampas", "interrupciones", "tiempos", "temporizador", "flash", "sha256",
                            "raros", "ensamblador"};

    reg         clk = 0, rst_n = 0;
    reg  [7:1]  lineas = 0;
    reg  [31:0] azar = 0;
    wire [27:2] x_addr;
    wire [31:0] x_wdata;
    wire [3:0]  x_we;
    wire [7:1]  irq_ack;
    wire        x_req, sck, cs_n, mosi, miso;
    reg         x_ready = 1;
    always #10 clk = ~clk;

    // Lo que no se pidió llega como X
    wire [31:0] x_rdata = !x_req || !x_ready || x_we != 0 ? 'x : x_addr == 2 ? {24'd0, lineas, 1'b0} : x_addr == 3 ? azar : 0;

    misiri_soc dut (
        .clk(clk), .rst_n(rst_n), .core_enable(1'b1), .carga_we(1'b0), .carga_indice('0), .carga_dato(32'd0),
        .irq_vect(lineas), .irq_ack(irq_ack),
        .x_addr(x_addr), .x_wdata(x_wdata), .x_we(x_we), .x_req(x_req), .x_rdata(x_rdata),
        .x_ready(x_ready), .x_firme(1'b0), .flash_sck(sck), .flash_cs_n(cs_n), .flash_mosi(mosi), .flash_miso(miso)
    );
    pullup (miso);                                       // Nadie contesta: se lee 1
    w25q chip (.sck(sck), .cs_n(cs_n), .mosi(mosi), .miso(miso));

    nucleo     m = new();
    bit [31:0] rom [0:8191], ram [0:32767];             // Las memorias del modelo
    bit [31:0] instr;

    function automatic string contexto(); return $sformatf("pc=%08h instr=%08h", m.pc, instr); endfunction
    `define NUCLEO dut.u_core
    `include "comparar.svh"

    // La carpeta sw/hex, a partir de dónde está este archivo
    function automatic string hex(string nombre);
        string aqui = `__FILE__;
        return {aqui.substr(0, aqui.len() - 19), "sw/hex/", nombre, ".hex"};
    endfunction

    // Lo que hay grabado en la flash
    function automatic bit [31:0] en_chip(bit [31:0] dir);
        for (int j = 0; j < 4; j++) en_chip[8*j +: 8] = chip.mem[{dir[15:2], 2'(j)}];
    endfunction

    int ciclos, instrucciones, trampas, suma, dobles, esperas;
    bit termino;

    task automatic correr(string nombre);
        string     renglon = "";
        bit [31:0] dir, dato;
        bit        dato_mal;
        int        paso, i_lleva = 0, d_lleva = 0, i_tarda = 0, libre = 0;
        bit        i_listo, d_listo, en_flash, i_mal = 0, elegido = 0, t_irq = 0;
        bit [31:0] periodo = 0, cuenta = 0;              // El temporizador del modelo
        // El reset tarda dos ciclos en llegar al núcleo; en el tercero ya no escribe nada
        rst_n = 0; lineas = 0;
        repeat (3) @(posedge clk);
        #1;
        // Lo que el programa no escriba tiene basura, como en un chip recién encendido
        foreach (rom[k]) rom[k] = $urandom();
        foreach (ram[k]) ram[k] = $urandom();
        foreach (chip.mem[k]) chip.mem[k] = $urandom();
        $readmemh(hex(nombre), rom);
        foreach (ram[k]) dut.u_memory_controller.u_dmem.mem[k] = ram[k];
        foreach (rom[k]) dut.u_memory_controller.u_imem.mem[k] = rom[k];
        for (int j = 1; j < 32; j++) begin m.x[j] = $urandom(); dut.u_core.u_regfile.regs[j] = m.x[j]; end
        dut.u_core.u_csr_file.mscratch = 0; dut.u_core.u_csr_file.mepc = 0; dut.u_core.u_csr_file.mtval = 0;
        {dut.u_core.u_csr_file.cause_irq, dut.u_core.u_csr_file.cause_code} = 0;
        {m.mscratch, m.mepc, m.mtval, m.mcause} = 0;
        m.reiniciar();
        ciclos = 0; instrucciones = 0; trampas = 0; suma = 1; dobles = 0; esperas = 0; termino = 0;   // 1: leer la primera
        @(posedge clk) #1 rst_n = 1;
        repeat (2) @(posedge clk);
        #1;

        while (!termino && ciclos < LIMITE && errores == 0) begin
            // 1 ns después del flanco
            en_flash = m.pc[31:24] == 8'h30;
            if (i_lleva == 0) begin
                i_mal   = en_flash && elegido;
                i_tarda = !en_flash ? 0 : elegido ? 2 : ESPERA_I + (libre > ciclos + 1 ? libre - ciclos - 1 : 0);
            end
            i_listo = i_lleva >= i_tarda;
            instr = en_flash ? en_chip(m.pc) : m.pc < 32768 ? rom[m.pc[14:2]] : 0;
            dir   = m.direccion(instr);
            x_ready = dir[3:2] != 3 || $urandom_range(0, 2) == 0;
            @(negedge clk) #5;
            d_listo = 1;
            case (dir[31:28])
                0: begin dato = rom[dir[14:2]]; dato_mal = dir[27:15] != 0 || instr[6:0] == 7'h23; end
                1: begin dato = ram[dir[16:2]]; dato_mal = dir[27:17] != 0; end
                2: begin dato = x_rdata;        dato_mal = dir[27] ? instr[6:0] != 7'h23 : dir[26:13] != 0; d_listo = x_ready | dato_mal; end
                3: begin
                    dato = en_chip(dir); dato_mal = dir[27:24] != 0 || instr[6:0] == 7'h23 || elegido;
                    d_listo = dato_mal || d_lleva >= ESPERA_D + (libre > ciclos - d_lleva ? libre - ciclos + d_lleva : 0);
                end
                4: begin
                    case (dir[3:2]) 0: dato = periodo; 1: dato = cuenta; 2: dato = dut.d_rdata; 3: dato = elegido; endcase
                    dato_mal = dir[27:4] != 0 || (instr[6:0] == 7'h23 && (instr[14:12] != 2 || dir[3:2] == 1));
                    d_listo  = dir[27:4] != 0 || !dir[3] || ciclos >= libre;
                end
                default: dato_mal = 1;
            endcase
            paso = m.paso;
            m.ciclo(1, instr, (m.pc >= 32768 && !en_flash) || i_mal, dato, dato_mal, {lineas, t_irq}, i_listo, d_listo);
            comparar_pines();

            // Lo que cambia en el flanco: las esperas, el SPI y el temporizador
            if (en_flash && !i_mal && !i_listo && i_lleva > 0 && m.i_req && libre < ciclos + 2) libre = ciclos + 2;
            i_lleva = m.i_req ? 0 : i_lleva + 1;
            d_lleva = m.d_req && m.espera ? d_lleva + 1 : 0;
            if (periodo != 0) begin cuenta++; t_irq = (cuenta == periodo) | (t_irq & ~m.irq_ack[0]); end
            else t_irq &= ~m.irq_ack[0];
            if (cuenta == periodo) cuenta = 0;
            if (m.d_we != 0 && !m.espera && !dato_mal && dir[31:28] == 4) case (dir[3:2])
                0: begin periodo = m.d_wdata; cuenta = 0; t_irq = 0; end
                2: libre = ciclos + 17;                  // Ocho bits, a dos ciclos por bit
                3: begin elegido = m.d_wdata[0]; if (elegido) libre = ciclos + 4; end
            endcase

            // Contar
            ciclos++;
            if (m.hecha >= 0) begin instrucciones++; suma += TABLA[m.hecha].ciclos; end
            else if (m.causa >= 0) begin trampas++; suma += paso + 1; end    // Lo que llevaba y la entrada
            else if (m.espera) begin esperas++; suma++; end
            else if (m.paso == 0 && ciclos > 1) suma++;                      // WFI, esperando
            if (m.d_we != 0 && m.i_req) dobles++;

            @(posedge clk);
            // Aparatos. Cambian después del flanco, igual que un registro
            #0.5;
            // Los cuatro primeros; los LEDs, el display y la UART de la placa no hacen nada aquí
            if (m.d_req && !m.espera && dir[31:28] == 2 && dir[27:4] == 0) case (dir[3:2])
                0: if (m.d_wdata[7:0] == "\n") begin $display("    | %s", renglon); renglon = ""; end
                   else renglon = {renglon, string'(m.d_wdata[7:0])};
                1: begin
                    termino = 1;
                    if (m.d_wdata != 0) begin
                        errores++; primero = $sformatf("el programa informa %0d (%08h)", m.d_wdata, m.d_wdata);
                    end
                end
                2: if (m.d_we != 0) lineas |= m.d_wdata[7:1];
                3: azar = $urandom();
            endcase
            lineas &= ~m.irq_ack[7:1];
            if (m.d_we != 0 && dir[31:28] == 1 && !dato_mal)
                for (int j = 0; j < 4; j++) if (m.d_we[j]) ram[dir[16:2]][8*j +: 8] = m.d_wdata[8*j +: 8];
            #0.5 comparar_estado();
        end
        if (!termino && errores == 0) begin errores++; primero = "no termino"; end
        if (errores == 0 && ciclos != suma) begin
            errores++; primero = $sformatf("%0d ciclos, pero las instrucciones suman %0d", ciclos, suma);
        end
    endtask

    int    malos = 0, total_ciclos = 0, total_dobles = 0;
    string tabla = "";
    initial begin
        foreach (PROGRAMAS[k]) begin
            $display("%s", PROGRAMAS[k]);
            errores = 0; primero = "";
            azar = $urandom();
            correr(PROGRAMAS[k]);
            tabla = {tabla, $sformatf("%9d  %13d  %7d  %7d  %9d  %s  %s\n", ciclos, instrucciones, trampas, esperas, dobles,
                                      errores == 0 ? "ok   " : "FALLA", PROGRAMAS[k])};
            if (errores != 0) begin malos++; $display("    FALLA: %s", primero); end
            total_ciclos += ciclos; total_dobles += dobles;
        end
        $display("\n   ciclos  instrucciones  trampas  esperas  esc y lec");
        $write("%s", tabla);
        $display("esc y lec: flancos en los que se escribio un dato y a la vez se cargo la siguiente instruccion");
        if (chip.faltas != 0) begin malos++; $display("La flash se queja: %s (%0d veces)", chip.falta, chip.faltas); end
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d programas)", malos);
        $finish;
    end
endmodule
