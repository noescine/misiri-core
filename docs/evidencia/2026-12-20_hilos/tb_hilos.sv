`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// tb_hilos: cada hilo de misiri_hilos contra su propio misiri_top, paso a paso.
//
// Cada hilo corre un programa distinto de instrucciones al azar. Su referencia es un
// misiri_top con el mismo programa, que avanza (core_enable) solo en el flanco en que
// el hilo termina una instruccion. Despues de cada flanco deben coincidir los PC y los
// 32 registros de todos los hilos; al final de cada programa, tambien las memorias.
//
// Simular con "xelab -debug typical": con la optimizacion por omision, xsim 2026.1 deja
// en X la salida de lsu_align en algunas cargas, con todas sus entradas conocidas.
// -----------------------------------------------------------------------------
module tb_hilos;
    parameter HILOS = 2, REG_LUTRAM = 1;
    localparam PROGRAMAS = 400, CICLOS = 150, NI = 1024, ND = 256;

    reg clk = 0, rst_n = 0;
    always #5 clk = ~clk;

    reg  [31:0] rom  [0:HILOS-1][0:NI-1];
    reg  [31:0] ram  [0:HILOS-1][0:ND-1];   // la de misiri_hilos, separada por hilo
    reg  [31:0] ramr [0:HILOS-1][0:ND-1];   // la de cada referencia
    wire [31:0] i_addr, d_addr, d_wdata;
    wire [1:0]  i_hilo, d_hilo, fin_hilo;
    wire [3:0]  d_we;
    wire        d_req, fin;
    reg  [31:0] i_rdata = 0, dq = 0;
    wire [31:0] d_rdata = (HILOS == 3) ? dq : ram[d_hilo][d_addr[9:2]];

    always @(posedge clk) begin
        i_rdata <= rom[i_hilo][i_addr[11:2]];
        dq      <= ram[d_hilo][d_addr[9:2]];
        for (int b = 0; b < 4; b++) if (d_we[b]) ram[d_hilo][d_addr[9:2]][8*b +: 8] <= d_wdata[8*b +: 8];
    end

    misiri_hilos #(.HILOS(HILOS), .REG_LUTRAM(REG_LUTRAM)) dut (.clk(clk), .rst_n(rst_n),
        .i_addr(i_addr), .i_hilo(i_hilo), .i_rdata(i_rdata), .d_addr(d_addr), .d_hilo(d_hilo),
        .d_wdata(d_wdata), .d_we(d_we), .d_req(d_req), .d_rdata(d_rdata), .fin_valido(fin), .fin_hilo(fin_hilo));

    wire [31:0] pc_ref [0:HILOS-1];
    reg  [31:0] x_ref  [0:HILOS-1][0:31];
    for (genvar h = 0; h < HILOS; h++) begin : r
        wire [31:0] ia, da, dw; wire [3:0] we;
        misiri_top n (.clk(clk), .rst_n(rst_n), .core_enable(fin && fin_hilo == h),
            .i_addr(ia), .i_req(), .i_rdata(rom[h][ia[11:2]]), .d_addr(da), .d_wdata(dw), .d_we(we),
            .d_req(), .d_rdata(ramr[h][da[9:2]]), .irq_vect(8'd0), .irq_ack(), .dbg_pc(pc_ref[h]));
        always @(posedge clk)
            for (int b = 0; b < 4; b++) if (we[b]) ramr[h][da[9:2]][8*b +: 8] <= dw[8*b +: 8];
        always_comb for (int j = 0; j < 32; j++) x_ref[h][j] = n.u_regfile.regs[j];
    end

    // Cualquier instruccion de RV32I, con registros e inmediatos al azar
    function automatic [31:0] instr_al_azar();
        reg [31:0] w = $urandom();
        case ($urandom_range(0, 9))
            0, 1: begin w[6:0] = 7'h33; w[31:25] = ($urandom_range(0, 2) == 0) ? 7'h20 : 7'h00; end
            2, 3: begin w[6:0] = 7'h13; if (w[13:12] == 2'b01) w[31:25] = w[30] ? 7'h20 : 7'h00; end
            4: w[6:0] = 7'h03;
            5: w[6:0] = 7'h23;
            6: w[6:0] = 7'h63;
            7: w[6:0] = $urandom_range(0, 1) ? 7'h6f : 7'h67;
            8: w[6:0] = 7'h37;
            9: w[6:0] = 7'h17;
        endcase
        return w;
    endfunction

    integer mal_pc = 0, mal_reg = 0, mal_ram = 0, mal_turno = 0, desconocidos = 0, menor, total = 0;
    integer hechas [0:2] = '{0, 0, 0}, opc [0:127];

    task programa();
        rst_n = 0; #1;   // antes de recargar: que no quede nada del programa anterior
        for (int h = 0; h < HILOS; h++) begin
            for (int j = 0; j < NI; j++) rom[h][j] = instr_al_azar();
            for (int j = 0; j < ND; j++) begin ram[h][j] = $urandom(); ramr[h][j] = ram[h][j]; end
        end
        if (REG_LUTRAM) for (int j = 0; j < 32*HILOS; j++) dut.u_regs.g.regs[j] = 0;
        @(negedge clk) rst_n = 1;
        for (int c = 1; c <= CICLOS; c++) begin
            // El hilo que termina lo dicta el numero de ciclo y nada mas
            if (c >= HILOS && !(fin === 1'b1 && fin_hilo === (c % HILOS))) mal_turno++;
            if (fin) hechas[fin_hilo]++;
            @(posedge clk) #1;
            total++;
            if (dut.valido_x) opc[i_rdata[6:0]]++;
            // Una X en los dos lados no es una coincidencia
            if (^{i_addr, i_rdata} === 1'bx) desconocidos++;
            if (i_addr !== pc_ref[i_hilo]) mal_pc++;
            for (int h = 0; h < HILOS; h++) for (int j = 1; j < 32; j++) begin
                if (^x_ref[h][j] === 1'bx) desconocidos++;
                if (dut.u_regs.g.regs[32*h + j] !== x_ref[h][j]) mal_reg++;
            end
            @(negedge clk);
        end
        // Con 3 hilos, el que esta en M ya escribio en la RAM y su referencia lo hara en
        // el flanco que sigue: ese no se compara.
        for (int h = 0; h < HILOS; h++) if (!(HILOS == 3 && fin_hilo == h))
            for (int j = 0; j < ND; j++) if (ram[h][j] !== ramr[h][j]) mal_ram++;
    endtask

    initial begin
        foreach (opc[j]) opc[j] = 0;
        repeat (PROGRAMAS) programa();
        $display("HILOS=%0d REG_LUTRAM=%0d: %0d programas al azar por hilo, %0d ciclos", HILOS, REG_LUTRAM, PROGRAMAS, total);
        for (int h = 0; h < HILOS; h++) $display("  hilo %0d: %0d instrucciones", h, hechas[h]);
        $display("  por opcode: R %0d, I %0d, carga %0d, almac. %0d, branch %0d, JAL %0d, JALR %0d, LUI %0d, AUIPC %0d",
            opc[7'h33], opc[7'h13], opc[7'h03], opc[7'h23], opc[7'h63], opc[7'h6f], opc[7'h67], opc[7'h37], opc[7'h17]);
        $display("  diferencias con misiri_top: PC %0d, registros %0d, memoria %0d; turnos fuera de orden %0d; valores X %0d",
            mal_pc, mal_reg, mal_ram, mal_turno, desconocidos);
        menor = total;
        foreach (opc[j]) if (opc[j] != 0 && opc[j] < menor) menor = opc[j];
        if (menor < 1000) $display("  cobertura insuficiente: un opcode solo corrio %0d veces", menor);
        if (mal_pc + mal_reg + mal_ram + mal_turno + desconocidos == 0 && menor >= 1000) $display("RESULTADO: OK");
        else $display("RESULTADO: FALLA");
        $finish;
    end
endmodule
