`timescale 1ns / 1ps
`include "modelo_nucleo.svh"
// -----------------------------------------------------------------------------
// tb_isa: misiri_top contra el modelo de referencia, con instrucciones al azar.
//
// No hay programa: cada vez que el núcleo pide una instrucción recibe otra al azar, sin
// importar la dirección. En cada ciclo se comparan los pines, el PC, los 32 registros y los
// CSR. También al azar llegan interrupciones, errores de los buses, instrucciones con un bit
// cambiado, core_enable = 0 y resets a media instrucción, y las dos memorias se tardan en contestar.
//
// Los buses dan X mientras no están listos, y el de datos también hasta medio ciclo y cuando no
// se le pidió nada: si el núcleo usara algo antes de tiempo o sin pedirlo, se notaría.
// -----------------------------------------------------------------------------
module tb_isa #(parameter FPU = 1);
    import modelo_fp::*;
    import modelo_nucleo::*;
    localparam            INSTRUCCIONES = 120000;
    localparam            MINIMO        = 300;          // Veces que debe terminar cada instrucción
    localparam bit [31:0] BOOT          = 32'h0000_0100;

    reg         clk = 0, rst_n = 0, en = 1, i_err = 0, i_ready = 1, d_ready = 'x;
    reg  [31:0] instr = 'x, d_rdata = 'x;
    // Lo que entrega una memoria antes de estar lista, o una que no existe, no vale nada: se
    // simula con basura y no con X, porque un if (X) de Verilog no se ejecuta y ocultaría el error
    reg  [31:0] basura = 0;
    reg         basura_err = 0;
    reg  [7:0]  irq = 0;
    wire [31:2] i_addr, d_addr;
    wire [31:0] d_wdata;
    wire [3:0]  d_we;
    wire [7:0]  irq_ack;
    wire        i_req, d_req;
    always #10 clk = ~clk;

    // Una de cada ocho regiones de datos no existe
    function automatic bit no_existe(bit [31:2] dir); return dir[31:29] == 3'b101; endfunction
    wire d_err = !d_req ? 1'b0 : d_ready ? no_existe(d_addr) : basura_err;   // Sin petición, el controlador da 0

    misiri_top #(.RESET_VECTOR(BOOT), .FPU(FPU)) dut (
        .clk(clk), .rst_n(rst_n), .core_enable(en),
        .i_addr(i_addr), .i_req(i_req), .i_rdata(i_ready ? instr : basura), .i_err(i_ready ? i_err : basura_err),
        .i_ready(i_ready),
        .d_addr(d_addr), .d_wdata(d_wdata), .d_we(d_we), .d_req(d_req), .d_rdata(d_rdata), .d_err(d_err),
        .d_ready(d_ready), .d_firme(1'b0),
        .irq_vect(irq), .irq_ack(irq_ack)
    );

    localparam ULTIMA = FPU ? TOTAL : PRIMERA_FP;        // Cuántas instrucciones de la tabla hay
    nucleo m = new();
    int    total = 0, congelados = 0, resets = 0, esperas = 0, vectorizadas = 0;
    int    esperas_i = 0, esperas_d = 0, cortadas = 0;   // Ciclos de espera e interrupciones que la cortaron
    int    paros = 0;
    bit    esperaba = 0;
    int    veces [0:TOTAL-1], tomados [0:TOTAL-1], causas [0:63];
    int    k_actual = -1;                                // TOTAL: con algún bit cambiado
    bit [31:0] op_a, op_b, op_c;                         // Operandos, para describir un fallo

    // ------------------------------------------------------------------ azar
    function automatic bit [31:0] valor_al_azar();
        case ($urandom_range(0, 9))
            0: return 0;
            1: return 32'h8000_0000;
            2: return 32'h7fff_ffff;
            3: return 32'hffff_ffff;
            4: return $urandom_range(0, 40);
            5, 6, 7: return fp_al_azar();
            default: return $urandom();
        endcase
    endfunction

    function automatic bit [11:0] csr_al_azar();
        bit [11:0] conocidos [0:23] = '{12'h001, 12'h002, 12'h003, 12'h300, 12'h300, 12'h301, 12'h304, 12'h304, 12'h305,
            12'h340, 12'h341, 12'h342, 12'h343, 12'h344, 12'hb00, 12'hb02, 12'hb80, 12'hb82, 12'hf14, 12'h323,
            12'h7a0, 12'h7a1, 12'h7a1, 12'h7a2};
        return ($urandom_range(0, 15) == 0) ? $urandom() : conocidos[$urandom_range(0, 23)];
    endfunction

    // Escoge la siguiente instrucción conociendo el estado, para que la mayoría no termine en trampa
    task automatic elegir();
        bit [31:0] w, fijos;
        bit [1:0]  base;                                 // Dos bits bajos del registro base
        string     n;
        int        k, bit_malo;
        // Valores nuevos en uno o dos registros, en el núcleo y en el modelo
        repeat ($urandom_range(0, 2)) begin
            int j = $urandom_range(1, 8);
            m.x[j] = valor_al_azar();
            dut.u_regfile.regs[j] = m.x[j];
        end
        i_err = $urandom_range(0, 149) == 0;
        k = $urandom_range(0, TOTAL - 1);               // Sin FPU, las de punto flotante son ilegales
        n = TABLA[k].nombre; fijos = TABLA[k].mascara;
        w = TABLA[k].fija | ($urandom() & ~fijos);
        // Casi siempre, registros del 0 al 8: así unas usan el resultado de otras
        if (fijos[11:7]  == 0 && n[0] != "B" && $urandom_range(0, 7)) w[11:7] = $urandom_range(0, 8);
        if (fijos[19:15] == 0 && $urandom_range(0, 7)) w[19:15] = $urandom_range(0, 8);
        if (fijos[24:20] == 0 && n != "JAL" && n != "JALR" && n.substr(n.len()-1, n.len()-1) != "I" && $urandom_range(0, 7))
            w[24:20] = $urandom_range(0, 8);
        // Redondeo: casi siempre uno que existe
        if (k >= PRIMERA_FP && fijos[14:12] == 0 && $urandom_range(0, 15)) begin
            w[14:12] = $urandom_range(0, 5); if (w[14:12] == 5) w[14:12] = 7;
        end
        base = m.x[w[19:15]];
        if ($urandom_range(0, 7)) case (n)               // Destinos y direcciones alineados
            "JAL":                                        w[21] = 0;
            "BEQ", "BNE", "BLT", "BGE", "BLTU", "BGEU":   w[8]  = 0;
            "JALR", "LW":                                 w[21:20] = -base;
            "LH", "LHU":                                  w[20] = base[0];
            "SW":                                         w[8:7] = -base;
            "SH":                                         w[7] = base[0];
            default: ;
        endcase
        if (n.substr(0, 2) == "CSR") w[31:20] = csr_al_azar();
        k_actual = k;
        // Una de cada siete lleva un bit cambiado: queda justo al lado de una válida y casi siempre
        // es ilegal. Los bits que más importan son funct3 (12 a 14) y del 20 al 31
        if ($urandom_range(0, 6) == 0) begin
            bit_malo = $urandom_range(17, 31);
            if (bit_malo < 20) bit_malo -= 5;
            if ($urandom_range(0, 3) == 0) bit_malo = $urandom_range(0, 31);
            w[bit_malo] = ~w[bit_malo]; k_actual = TOTAL;
        end
        instr = w;
        op_a = m.x[w[19:15]]; op_b = m.x[w[24:20]]; op_c = m.x[w[31:27]];
    endtask

    function automatic string contexto();
        return $sformatf("%s %08h con rs1=%08h rs2=%08h rs3=%08h", k_actual < 0 ? "reset" :
            k_actual == TOTAL ? "con un bit cambiado," : TABLA[k_actual].nombre, instr, op_a, op_b, op_c);
    endfunction
    `define NUCLEO dut
    `include "comparar.svh"

    // ------------------------------------------------------------------ prueba
    int esperando = 0, peor;
    initial begin
        m.arranque = BOOT; m.con_fpu = FPU;
        for (int j = 1; j < 32; j++) begin m.x[j] = valor_al_azar(); dut.u_regfile.regs[j] = m.x[j]; end
        dut.u_csr_file.mscratch = 0; dut.u_csr_file.mepc = 0; dut.u_csr_file.mtval = 0;
        dut.u_csr_file.punto = 0;
        {dut.u_csr_file.cause_irq, dut.u_csr_file.cause_code} = 0;
        m.reiniciar();
        @(posedge clk) #1 rst_n = 1;

        while (total < INSTRUCCIONES && errores < 50) begin
            // 1 ns después del flanco: empieza un ciclo
            comparar_estado();
            basura = $urandom(); basura_err = $urandom_range(0, 1);
            d_rdata = $urandom(); d_ready = $urandom_range(0, 1);
            if (m.i_req || !rst_n) i_ready = $urandom_range(0, 7) != 0;       // Recién pedida
            else if (!i_ready)     i_ready = $urandom_range(0, 3) == 0;
            if (!m.valido) k_actual = -1;
            else if (m.hecha >= 0 || m.causa >= 0 || k_actual == -1) elegir();
            en = $urandom_range(0, 15) != 0;
            if ($urandom_range(0, 11) == 0)
                irq = $urandom_range(0, 2) ? 0 : (1 << $urandom_range(0, 7)) | (1 << $urandom_range(0, 7));
            if ($urandom_range(0, 49) == 0) begin        // Permitir interrupciones más seguido
                m.mie_g = 1;         dut.u_csr_file.mie_bit = 1;
                m.mie = $urandom();  dut.u_csr_file.mie = m.mie;
            end
            if ($urandom_range(0, 49) == 0) begin        // Un punto de paro en la que sigue
                m.para = 1;          dut.u_csr_file.para = 1;
                m.punto = m.pc + 4;  dut.u_csr_file.punto = m.punto >> 2;
            end
            if (esperando > 30) begin                    // Un WFI sin nada que lo despierte
                m.mie = 8'hff; dut.u_csr_file.mie = 8'hff; irq = 8'h10; esperando = 0;
            end

            // A medio ciclo contesta el bus de datos
            @(negedge clk) #1;
            if (d_req) d_ready = $urandom_range(0, 3) != 0;
            if (d_req && d_ready && d_we == 0 && !no_existe(d_addr)) d_rdata = valor_al_azar();
            #5;
            // Un reset a media instrucción no debe mover ningún bus hasta la subida del reloj: una
            // memoria podría tomar la dirección a medias y dañar su contenido
            if ($urandom_range(0, 4999) == 0) begin resets++; rst_n = 0; #1; end
            m.ciclo(en, instr, i_err, d_rdata, no_existe(m.direccion(instr) >> 2), irq,
                    i_ready, d_ready === 1);
            comparar_pines();
            if (!en) congelados++;
            if (m.espera) begin if (i_ready) esperas_d++; else esperas_i++; end
            if (esperaba && m.causa >= 32) cortadas++;
            if (en) begin esperaba = m.espera; paros += m.paro; end
            if (m.hecha >= 0) begin veces[m.hecha]++; tomados[m.hecha] += m.tomado; total++; end
            if (m.causa >= 0) begin causas[m.causa]++; total++; if (m.causa >= 32 && m.mtvec[0]) vectorizadas++; end
            if (m.i_req) esperando = 0;
            else if (en && m.paso == 0 && !m.espera) begin esperando++; esperas++; end       // Solo WFI se queda sin avanzar
            @(posedge clk) #1;
            if (!rst_n) begin
                m.reiniciar(); m.hecha = -1; m.causa = -1; k_actual = -1;
                rst_n = $urandom_range(0, 1);                                    // Dura uno o más ciclos
            end
        end

        // ------------------------------------------------------------------ resumen
        $display("ciclos  terminadas  instruccion");
        for (int k = 0; k < ULTIMA; k++) $display("%6d  %10d  %s", TABLA[k].ciclos, veces[k], TABLA[k].nombre);
        $display("");
        $display("Trampas: salto desalineado %0d, sin programa %0d, ilegal %0d, EBREAK %0d, ECALL %0d",
                 causas[0], causas[1], causas[2], causas[3], causas[11]);
        $display("         carga desalineada %0d, sin memoria %0d; almacenamiento desalineado %0d, sin memoria %0d",
                 causas[4], causas[5], causas[6], causas[7]);
        $write("Interrupciones por linea:");
        for (int j = 0; j < 8; j++) $write(" %0d", causas[48 + j]);
        $display("; %0d con entrada propia", vectorizadas);
        $display("Ciclos congelados %0d, ciclos en WFI %0d, resets %0d", congelados, esperas, resets);
        $display("Ciclos esperando la instruccion %0d, el dato %0d; interrupciones que cortaron una espera %0d",
                 esperas_i, esperas_d, cortadas);
        $display("Paros %0d", paros);
        $display("");

        if (primero != "") $display("Primer fallo: %s", primero);
        comprobar($sformatf("%0d instrucciones sin diferencias con el modelo", total), errores == 0);
        peor = INSTRUCCIONES;
        for (int k = 0; k < ULTIMA; k++)
            if (TABLA[k].nombre != "ECALL" && TABLA[k].nombre != "EBREAK" && veces[k] < peor) peor = veces[k];
        comprobar($sformatf("cada instruccion termino al menos %0d veces (%0d)", MINIMO, peor), peor >= MINIMO);
        peor = INSTRUCCIONES;
        for (int k = 0; k < ULTIMA; k++) if (TABLA[k].fija[6:0] == 7'h63) begin
            if (tomados[k] < peor) peor = tomados[k];
            if (veces[k] - tomados[k] < peor) peor = veces[k] - tomados[k];
        end
        comprobar($sformatf("cada salto condicional se tomo y no se tomo al menos 50 veces (%0d)", peor), peor >= 50);
        peor = INSTRUCCIONES;
        foreach (causas[j]) if (j < 8 || j == 11 || (j >= 48 && j < 56)) if (causas[j] < peor) peor = causas[j];
        comprobar($sformatf("cada causa de trampa ocurrio al menos 50 veces (%0d)", peor), peor >= 50);
        comprobar("hubo congelamientos, esperas, resets, paros y entradas propias",
                  congelados > 100 && paros > 100 && esperas > 100 && resets > 10 && vectorizadas > 100 &&
                  esperas_i > 1000 && esperas_d > 1000 && cortadas > 100);

        if (errores == 0) $display("RESULTADO: OK");
        else              $display("RESULTADO: FALLA (%0d diferencias)", errores);
        $finish;
    end
endmodule
