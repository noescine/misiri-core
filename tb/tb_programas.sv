`timescale 1ns / 1ps
`include "modelo_nucleo.svh"
// -----------------------------------------------------------------------------
// tb_programas: programas completos en misiri_soc, con sus memorias de verdad.
//
// Cada programa corre al mismo tiempo en el modelo de referencia, que tiene sus propias
// memorias: en cada ciclo se comparan los buses, el PC, los registros y los CSR. Además, el
// programa revisa sus resultados y los ciclos deben ser la suma de lo que tarda cada
// instrucción, contada aparte.
//
// El banco hace de aparatos del bus externo: consola, fin del programa, líneas de
// interrupción (cada una baja cuando el núcleo la reconoce) y números al azar.
// -----------------------------------------------------------------------------
module tb_programas;
    import modelo_nucleo::*;
    localparam int LIMITE = 400000;                      // Ciclos
    string PROGRAMAS [] = '{"basico", "enteros", "memoria", "funciones", "flotantes", "mandelbrot",
                            "trampas", "interrupciones", "tiempos"};

    reg         clk = 0, rst_n = 0;
    reg  [7:0]  lineas = 0;
    reg  [31:0] azar = 0;
    wire [27:2] x_addr;
    wire [31:0] x_wdata;
    wire [3:0]  x_we;
    wire [7:0]  irq_ack;
    wire        x_req;
    always #10 clk = ~clk;

    // Lo que no se pidió llega como X
    wire [31:0] x_rdata = !x_req || x_we != 0 ? 'x : x_addr == 2 ? {24'd0, lineas} : x_addr == 3 ? azar : 0;

    misiri_soc dut (
        .clk(clk), .rst_n(rst_n), .core_enable(1'b1), .irq_vect(lineas), .irq_ack(irq_ack),
        .x_addr(x_addr), .x_wdata(x_wdata), .x_we(x_we), .x_req(x_req), .x_rdata(x_rdata)
    );

    nucleo     m = new();
    bit [31:0] rom [0:16383], ram [0:16383];             // Las memorias del modelo
    bit [31:0] instr;

    function automatic string contexto(); return $sformatf("pc=%08h instr=%08h", m.pc, instr); endfunction
    `define NUCLEO dut.u_core
    `include "comparar.svh"

    // La carpeta sw/hex, a partir de dónde está este archivo
    function automatic string hex(string nombre);
        string aqui = `__FILE__;
        return {aqui.substr(0, aqui.len() - 19), "sw/hex/", nombre, ".hex"};
    endfunction

    int ciclos, instrucciones, trampas, suma, dobles;
    bit termino;

    task automatic correr(string nombre);
        string     renglon = "";
        bit [31:0] dir, dato;
        bit        dato_mal;
        int        paso;
        // Lo que el programa no escriba tiene basura, como en un chip recién encendido
        foreach (rom[k]) begin rom[k] = $urandom(); ram[k] = $urandom(); end
        $readmemh(hex(nombre), rom);
        foreach (rom[k]) begin
            dut.u_memory_controller.u_imem.mem[k] = rom[k];
            dut.u_memory_controller.u_dmem.mem[k] = ram[k];
        end
        for (int j = 1; j < 32; j++) begin m.x[j] = $urandom(); dut.u_core.u_regfile.regs[j] = m.x[j]; end
        dut.u_core.u_csr_file.mscratch = 0; dut.u_core.u_csr_file.mepc = 0; dut.u_core.u_csr_file.mtval = 0;
        {dut.u_core.u_csr_file.cause_irq, dut.u_core.u_csr_file.cause_code} = 0;
        {m.mscratch, m.mepc, m.mtval, m.mcause} = 0;
        lineas = 0; rst_n = 0; m.reiniciar();
        ciclos = 0; instrucciones = 0; trampas = 0; suma = 1; dobles = 0; termino = 0;   // 1: leer la primera
        @(posedge clk) #1 rst_n = 1;

        while (!termino && ciclos < LIMITE && errores == 0) begin
            // 1 ns después del flanco
            instr = m.pc < 65536 ? rom[m.pc[15:2]] : 0;
            dir   = m.direccion(instr);
            @(negedge clk) #5;
            case (dir[31:28])
                0: begin dato = rom[dir[15:2]]; dato_mal = dir[27:16] != 0 || instr[6:0] == 7'h23; end
                1: begin dato = ram[dir[15:2]]; dato_mal = dir[27:16] != 0; end
                2: begin dato = x_rdata;        dato_mal = 0; end
                default: dato_mal = 1;
            endcase
            paso = m.paso;
            m.ciclo(1, instr, m.pc >= 65536, dato, dato_mal, lineas);
            comparar_pines();

            // Contar
            ciclos++;
            if (m.hecha >= 0) begin instrucciones++; suma += TABLA[m.hecha].ciclos; end
            else if (m.causa >= 0) begin trampas++; suma += paso + 1; end    // Lo que llevaba y la entrada
            else if (m.paso == 0 && ciclos > 1) suma++;                      // WFI, esperando
            if (m.d_we != 0 && m.i_req) dobles++;

            @(posedge clk);
            // Aparatos. Cambian después del flanco, igual que un registro
            #0.5;
            if (m.d_req && dir[31:28] == 2) case (dir[3:2])
                0: if (m.d_wdata[7:0] == "\n") begin $display("    | %s", renglon); renglon = ""; end
                   else renglon = {renglon, string'(m.d_wdata[7:0])};
                1: begin
                    termino = 1;
                    if (m.d_wdata != 0) begin
                        errores++; primero = $sformatf("el programa informa %0d (%08h)", m.d_wdata, m.d_wdata);
                    end
                end
                2: if (m.d_we != 0) lineas |= m.d_wdata[7:0];
                3: azar = $urandom();
            endcase
            lineas &= ~m.irq_ack;
            if (m.d_we != 0 && dir[31:28] == 1 && !dato_mal)
                for (int j = 0; j < 4; j++) if (m.d_we[j]) ram[dir[15:2]][8*j +: 8] = m.d_wdata[8*j +: 8];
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
            tabla = {tabla, $sformatf("%9d  %13d  %7d  %9d  %s  %s\n", ciclos, instrucciones, trampas, dobles,
                                      errores == 0 ? "ok   " : "FALLA", PROGRAMAS[k])};
            if (errores != 0) begin malos++; $display("    FALLA: %s", primero); end
            total_ciclos += ciclos; total_dobles += dobles;
        end
        $display("\n   ciclos  instrucciones  trampas  esc y lec");
        $write("%s", tabla);
        $display("esc y lec: flancos en los que se escribio un dato y a la vez se cargo la siguiente instruccion");
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d programas)", malos);
        $finish;
    end
endmodule
