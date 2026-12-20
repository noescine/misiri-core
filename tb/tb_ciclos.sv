`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// tb_ciclos: programas completos en misiri_top, contando los ciclos de reloj.
//
// Respalda lo que promete el README: una instruccion por ciclo, y un tiempo que se
// conoce contando instrucciones, sin importar los datos. Los ciclos esperados salen
// de contar a mano las instrucciones de cada programa, no del nucleo.
//
// Las memorias las hace el testbench y contestan en el mismo ciclo (contrato
// monociclo). Los programas estan compilados con GCC (-march=rv32i) y terminan en
// EBREAK.
// -----------------------------------------------------------------------------
module tb_ciclos;
    localparam [31:0] EBREAK = 32'h0010_0073;
    localparam        LIMITE = 10000;

    reg         clk = 0, rst_n = 0;
    wire [31:0] i_addr, d_addr, d_wdata, pc;
    wire [3:0]  d_we;
    wire        i_req, d_req, irq_ack;
    always #5 clk = ~clk;

    reg [31:0] rom [0:63];
    reg [31:0] ram [0:63];
    wire [31:0] instr = rom[i_addr[7:2]];
    wire [31:0] dato  = ram[d_addr[7:2]];
    always @(posedge clk)
        for (int b = 0; b < 4; b++) if (d_we[b]) ram[d_addr[7:2]][8*b +: 8] <= d_wdata[8*b +: 8];

    misiri_top dut (
        .clk(clk), .rst_n(rst_n), .core_enable(1'b1),
        .i_addr(i_addr), .i_req(i_req), .i_rdata(instr),
        .d_addr(d_addr), .d_wdata(d_wdata), .d_we(d_we), .d_req(d_req), .d_rdata(dato),
        .irq_vect(8'd0), .irq_ack(irq_ack), .dbg_pc(pc)
    );

    integer fallos = 0;
    task comprobar(input string que, input bit bien);
        if (!bien) fallos++;
        $display("%-66s %s", que, bien ? "ok" : "FALLA");
    endtask

    task cargar(input [31:0] programa []);
        for (int j = 0; j < 64; j++) rom[j] = (j < programa.size()) ? programa[j] : EBREAK;
    endtask

    // Corre desde el reset hasta el EBREAK y cuenta los flancos de reloj
    task correr(output integer ciclos);
        @(negedge clk) rst_n = 0;
        @(negedge clk) rst_n = 1;
        ciclos = 0;
        #1;
        while (instr !== EBREAK && ciclos < LIMITE) begin
            @(posedge clk) ciclos++;
            #1;
        end
    endtask

    function automatic [31:0] fib(input integer n);
        reg [31:0] a = 0, b = 1, t;
        repeat (n) begin t = a + b; a = b; b = t; end
        return a;
    endfunction

    integer      ciclos, distintos, sumas_mal, suma;
    reg signed [7:0] dato8;

    initial begin
        // El programa del README
        cargar('{32'h00500093,   // addi x1, x0, 5
                 32'h00a00113,   // addi x2, x0, 10
                 32'h002081b3,   // add  x3, x1, x2
                 32'hffd00213,   // addi x4, x0, -3
                 32'h001222b3,   // slt  x5, x4, x1
                 32'h0080006f,   // jal  x0, 8
                 32'h00100313,   // addi x6, x0, 1     (se salta)
                 32'h00200393,   // addi x7, x0, 2
                 32'h00730433}); // add  x8, x6, x7
        correr(ciclos);
        comprobar("README: x1=5 x2=10 x3=15 x4=-3 x5=1 x6=0 x7=2 x8=2",
            dut.u_regfile.regs[1] === 5  && dut.u_regfile.regs[2] === 10 && dut.u_regfile.regs[3] === 15 &&
            dut.u_regfile.regs[4] === -3 && dut.u_regfile.regs[5] === 1  && dut.u_regfile.regs[6] === 0  &&
            dut.u_regfile.regs[7] === 2  && dut.u_regfile.regs[8] === 2);
        comprobar($sformatf("README: 8 instrucciones, %0d ciclos", ciclos), ciclos == 8);

        // Fibonacci: lee n de la memoria y guarda fib(n) en la palabra siguiente
        cargar('{32'h000022b7,   //       lui  x5, 0x2
                 32'h0002a503,   //       lw   x10, 0(x5)
                 32'h00000593,   //       addi x11, x0, 0
                 32'h00100613,   //       addi x12, x0, 1
                 32'h00050c63,   // ciclo: beq x10, x0, fin
                 32'h00c586b3,   //       add  x13, x11, x12
                 32'h00060593,   //       addi x11, x12, 0
                 32'h00068613,   //       addi x12, x13, 0
                 32'hfff50513,   //       addi x10, x10, -1
                 32'hfedff06f,   //       jal  x0, ciclo
                 32'h00b2a223}); // fin:  sw   x11, 4(x5)
        foreach (ram[j]) ram[j] = 0;
        for (int n = 0; n <= 47; n++) begin
            ram[0] = n; ram[1] = 32'hffff_ffff;
            correr(ciclos);
            if (ram[1] !== fib(n) || ciclos != 6 + 6*n || n == 0 || n == 10 || n == 47)
                comprobar($sformatf("Fibonacci(%0d) = %0d: %0d instrucciones, %0d ciclos",
                                    n, ram[1], 6 + 6*n, ciclos), ram[1] === fib(n) && ciclos == 6 + 6*n);
        end

        // Suma ocho bytes con signo llamando a una funcion: cargas, llamadas y saltos
        cargar('{32'h000022b7,   //       lui  x5, 0x2
                 32'h00000513,   //       addi x10, x0, 0
                 32'h00800593,   //       addi x11, x0, 8
                 32'h00028603,   // otro: lb   x12, 0(x5)
                 32'h01c000ef,   //       jal  x1, sumar
                 32'h00128293,   //       addi x5, x5, 1
                 32'hfff58593,   //       addi x11, x11, -1
                 32'hfe0598e3,   //       bne  x11, x0, otro
                 32'h000022b7,   //       lui  x5, 0x2
                 32'h00a2a823,   //       sw   x10, 16(x5)
                 EBREAK,
                 32'h00c50533,   // sumar: add x10, x10, x12
                 32'h00008067}); //       jalr x0, 0(x1)
        distintos = 0; sumas_mal = 0;
        repeat (500) begin
            ram[0] = $urandom(); ram[1] = $urandom();
            suma = 0;
            for (int j = 0; j < 8; j++) begin dato8 = ram[j/4][8*(j%4) +: 8]; suma += dato8; end
            correr(ciclos);
            if (ciclos != 61)         distintos++;
            if (ram[4] !== suma)      sumas_mal++;
        end
        comprobar("Suma de 8 bytes, 500 juegos de datos al azar: resultado", sumas_mal == 0);
        comprobar("Suma de 8 bytes, 500 juegos: siempre 61 instrucciones, 61 ciclos", distintos == 0);

        if (fallos == 0) $display("RESULTADO: OK");
        else             $display("RESULTADO: FALLA (%0d pruebas)", fallos);
        $finish;
    end
endmodule
