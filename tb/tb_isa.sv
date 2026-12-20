`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// tb_isa: cada instruccion RV32I de misiri_top contra un modelo de referencia.
//
// Cada vector arranca de un reset, carga registros al azar, ejecuta UNA instruccion
// y compara los 32 registros, el PC y el bus de datos. Las memorias las hace el
// testbench y contestan en el mismo ciclo (contrato monociclo).
// Uno de cada cuatro vectores con inmediato opera 0 + 0: un resultado en 0 ya
// escondio un error del PC.
//
// Termina con "RESULTADO: OK" o "RESULTADO: FALLA"; scripts/vivado/build.tcl lo busca.
// -----------------------------------------------------------------------------
module tb_isa;
    localparam        VECTORES = 500;
    localparam [31:0] BOOT     = 32'h0000_0100;

    // Indices de las instrucciones, en el orden de nombre[]
    localparam LUI=0, AUIPC=1, JAL=2, JALR=3, BEQ=4, BGEU=9, LB=10, LH=11, LW=12, LBU=13, LHU=14,
               SB=15, SH=16, SW=17, ADDI=18, ANDI=23, FENCE=37, ECALL=38, EBREAK=39, ILEGAL_R=40,
               TOTAL=41;
    string nombre [0:TOTAL-1] = '{
        "LUI","AUIPC","JAL","JALR","BEQ","BNE","BLT","BGE","BLTU","BGEU",
        "LB","LH","LW","LBU","LHU","SB","SH","SW","ADDI","SLTI","SLTIU","XORI","ORI","ANDI",
        "SLLI","SRLI","SRAI","ADD","SUB","SLL","SLT","SLTU","XOR","SRL","SRA","OR","AND",
        "FENCE","ECALL","EBREAK","R ilegal"};

    reg         clk = 0, rst_n = 0, en = 1;
    reg  [31:0] instr = 32'h0000_0013, mem_word = 0;
    wire [31:0] i_addr, d_addr, d_wdata, pc;
    wire [3:0]  d_we;
    wire        i_req, d_req, irq_ack;

    always #5 clk = ~clk;

    misiri_top #(.RESET_VECTOR(BOOT)) dut (
        .clk(clk), .rst_n(rst_n), .core_enable(en),
        .i_addr(i_addr), .i_req(i_req), .i_rdata(instr),
        .d_addr(d_addr), .d_wdata(d_wdata), .d_we(d_we), .d_req(d_req), .d_rdata(mem_word),
        .irq_vect(8'd0), .irq_ack(irq_ack), .dbg_pc(pc)
    );

    // ------------------------------------------------------------------ estado
    reg  [31:0] x [0:31];
    integer     mal_rd, mal_pc, mal_mem, fallos_total = 0, instr_ok = 0;
    string      primer_fallo;

    // Valores de borde la mitad de las veces
    function automatic [31:0] al_azar();
        case ($urandom_range(0, 9))
            0: return 32'h0000_0000;
            1: return 32'h8000_0000;
            2: return 32'h7fff_ffff;
            3: return 32'hffff_ffff;
            4: return $urandom_range(0, 8);
            default: return $urandom();
        endcase
    endfunction

    task reiniciar();
        @(negedge clk) rst_n = 0;
        @(negedge clk) rst_n = 1;
    endtask

    // ---------------------------------------- un vector de la instruccion k
    task automatic probar(input integer k);
        reg [4:0]  rs1, rs2, rd, sh;
        reg [11:0] i12; reg [12:0] b13; reg [20:0] j21; reg [19:0] u20; reg [6:0] f7;
        reg [31:0] a, b, imm, dir, dato, rd_ok, pc_ok, wdata_ok, mascara;
        reg [3:0]  we_ok;
        reg        escribe, salta, es_load, es_store;
        begin
            rs1 = $urandom(); rs2 = $urandom(); rd = $urandom(); sh = $urandom();
            i12 = $urandom(); u20 = $urandom(); mem_word = $urandom();
            b13 = $urandom(); b13[1:0] = 0;
            j21 = $urandom(); j21[1:0] = 0;
            for (int j = 0; j < 32; j++) x[j] = al_azar();
            if ($urandom_range(0, 3) == 0) x[rs2] = x[rs1];
            x[0] = 0;

            es_load  = (k >= LB && k <= LHU);
            es_store = (k >= SB && k <= SW);
            // Accesos alineados
            if (k == LH || k == LHU || k == SH) i12[0]   = x[rs1][0];
            if (k == LW || k == SW)             i12[1:0] = -x[rs1][1:0];
            // Caso 0 + 0
            if ((k == JALR || (k >= LB && k <= ANDI)) && $urandom_range(0, 3) == 0) begin
                x[rs1] = 0; i12 = 0;
            end

            a = x[rs1]; b = x[rs2];
            imm  = {{20{i12[11]}}, i12};
            dir  = a + imm;
            dato = mem_word >> {dir[1:0], 3'b000};
            escribe = 1; salta = 0; rd_ok = 0; pc_ok = BOOT + 4; we_ok = 0; wdata_ok = 0;

            case (nombre[k])
                "LUI":   begin instr = {u20, rd, 7'h37}; rd_ok = {u20, 12'd0}; end
                "AUIPC": begin instr = {u20, rd, 7'h17}; rd_ok = BOOT + {u20, 12'd0}; end
                "JAL":   begin instr = {j21[20], j21[10:1], j21[11], j21[19:12], rd, 7'h6f};
                               rd_ok = BOOT + 4; pc_ok = BOOT + {{11{j21[20]}}, j21}; end
                "JALR":  begin instr = {i12, rs1, 3'd0, rd, 7'h67};
                               rd_ok = BOOT + 4; pc_ok = dir & ~32'd1; end

                "BEQ":   begin instr[14:12] = 3'd0; salta = (a == b); end
                "BNE":   begin instr[14:12] = 3'd1; salta = (a != b); end
                "BLT":   begin instr[14:12] = 3'd4; salta = ($signed(a) <  $signed(b)); end
                "BGE":   begin instr[14:12] = 3'd5; salta = ($signed(a) >= $signed(b)); end
                "BLTU":  begin instr[14:12] = 3'd6; salta = (a <  b); end
                "BGEU":  begin instr[14:12] = 3'd7; salta = (a >= b); end

                "LB":    begin instr = {i12, rs1, 3'd0, rd, 7'h03}; rd_ok = {{24{dato[7]}},  dato[7:0]};  end
                "LH":    begin instr = {i12, rs1, 3'd1, rd, 7'h03}; rd_ok = {{16{dato[15]}}, dato[15:0]}; end
                "LW":    begin instr = {i12, rs1, 3'd2, rd, 7'h03}; rd_ok = mem_word; end
                "LBU":   begin instr = {i12, rs1, 3'd4, rd, 7'h03}; rd_ok = {24'd0, dato[7:0]};  end
                "LHU":   begin instr = {i12, rs1, 3'd5, rd, 7'h03}; rd_ok = {16'd0, dato[15:0]}; end

                "SB":    begin instr[14:12] = 3'd0; we_ok = 4'b0001 << dir[1:0]; end
                "SH":    begin instr[14:12] = 3'd1; we_ok = 4'b0011 << dir[1:0]; end
                "SW":    begin instr[14:12] = 3'd2; we_ok = 4'b1111; end

                "ADDI":  begin instr = {i12, rs1, 3'd0, rd, 7'h13}; rd_ok = a + imm; end
                "SLTI":  begin instr = {i12, rs1, 3'd2, rd, 7'h13}; rd_ok = ($signed(a) < $signed(imm)); end
                "SLTIU": begin instr = {i12, rs1, 3'd3, rd, 7'h13}; rd_ok = (a < imm); end
                "XORI":  begin instr = {i12, rs1, 3'd4, rd, 7'h13}; rd_ok = a ^ imm; end
                "ORI":   begin instr = {i12, rs1, 3'd6, rd, 7'h13}; rd_ok = a | imm; end
                "ANDI":  begin instr = {i12, rs1, 3'd7, rd, 7'h13}; rd_ok = a & imm; end
                "SLLI":  begin instr = {7'h00, sh, rs1, 3'd1, rd, 7'h13}; rd_ok = a << sh; end
                "SRLI":  begin instr = {7'h00, sh, rs1, 3'd5, rd, 7'h13}; rd_ok = a >> sh; end
                "SRAI":  begin instr = {7'h20, sh, rs1, 3'd5, rd, 7'h13}; rd_ok = $signed(a) >>> sh; end

                "ADD":   begin instr = {7'h00, rs2, rs1, 3'd0, rd, 7'h33}; rd_ok = a + b; end
                "SUB":   begin instr = {7'h20, rs2, rs1, 3'd0, rd, 7'h33}; rd_ok = a - b; end
                "SLL":   begin instr = {7'h00, rs2, rs1, 3'd1, rd, 7'h33}; rd_ok = a << b[4:0]; end
                "SLT":   begin instr = {7'h00, rs2, rs1, 3'd2, rd, 7'h33}; rd_ok = ($signed(a) < $signed(b)); end
                "SLTU":  begin instr = {7'h00, rs2, rs1, 3'd3, rd, 7'h33}; rd_ok = (a < b); end
                "XOR":   begin instr = {7'h00, rs2, rs1, 3'd4, rd, 7'h33}; rd_ok = a ^ b; end
                "SRL":   begin instr = {7'h00, rs2, rs1, 3'd5, rd, 7'h33}; rd_ok = a >> b[4:0]; end
                "SRA":   begin instr = {7'h20, rs2, rs1, 3'd5, rd, 7'h33}; rd_ok = $signed(a) >>> b[4:0]; end
                "OR":    begin instr = {7'h00, rs2, rs1, 3'd6, rd, 7'h33}; rd_ok = a | b; end
                "AND":   begin instr = {7'h00, rs2, rs1, 3'd7, rd, 7'h33}; rd_ok = a & b; end

                // Sin efecto: solo avanza el PC (MCW, decisiones)
                "FENCE":    begin instr = 32'h0ff0_000f; escribe = 0; end
                "ECALL":    begin instr = 32'h0000_0073; escribe = 0; end
                "EBREAK":   begin instr = 32'h0010_0073; escribe = 0; end
                // funct7 que RV32I no define (01 es la extension M)
                "R ilegal": begin f7 = $urandom(); if (f7 == 7'h00 || f7 == 7'h20) f7 = 7'h01;
                                  instr = {f7, rs2, rs1, sh[2:0], rd, 7'h33}; escribe = 0; end
            endcase
            if (k >= BEQ && k <= BGEU) begin
                instr   = {b13[12], b13[10:5], rs2, rs1, instr[14:12], b13[4:1], b13[11], 7'h63};
                escribe = 0;
                if (salta) pc_ok = BOOT + {{19{b13[12]}}, b13};
            end
            if (es_store) begin
                instr    = {i12[11:5], rs2, rs1, instr[14:12], i12[4:0], 7'h23};
                escribe  = 0;
                wdata_ok = b << {dir[1:0], 3'b000};
            end

            reiniciar();
            for (int j = 1; j < 32; j++) dut.u_regfile.regs[j] = x[j];
            #4; // antes del flanco: lo combinacional ya esta listo
            mascara = {{8{we_ok[3]}}, {8{we_ok[2]}}, {8{we_ok[1]}}, {8{we_ok[0]}}};
            if (d_req !== (es_load | es_store) || d_we !== we_ok ||
                ((es_load | es_store) && d_addr !== dir) || ((d_wdata ^ wdata_ok) & mascara) !== 0) begin
                mal_mem++;
                if (primer_fallo == "") primer_fallo = $sformatf(
                    "instr=%08h: bus d_req=%b d_we=%b d_addr=%08h d_wdata=%08h", instr, d_req, d_we, d_addr, d_wdata);
            end

            @(posedge clk) #1;
            if (escribe && rd != 0) x[rd] = rd_ok;
            for (int j = 0; j < 32; j++) if (dut.u_regfile.regs[j] !== x[j]) begin
                mal_rd++;
                if (primer_fallo == "") primer_fallo = $sformatf(
                    "instr=%08h a=%08h b=%08h: x%0d=%08h, debe ser %08h", instr, a, b, j, dut.u_regfile.regs[j], x[j]);
                break;
            end
            if (pc !== pc_ok) begin
                mal_pc++;
                if (primer_fallo == "") primer_fallo = $sformatf(
                    "instr=%08h a=%08h b=%08h: pc=%08h, debe ser %08h", instr, a, b, pc, pc_ok);
            end
        end
    endtask

    task comprobar(input string que, input bit bien);
        begin
            $display("%-58s %s", que, bien ? "ok" : "FALLA");
            if (!bien) fallos_total++;
        end
    endtask

    // ----------------------------------------------------------------- pruebas
    initial begin
        $display("instruccion  vectores  mal_reg   mal_pc  mal_bus  primer fallo");
        for (int k = 0; k < TOTAL; k++) begin
            mal_rd = 0; mal_pc = 0; mal_mem = 0; primer_fallo = "";
            repeat (VECTORES) probar(k);
            if (mal_rd + mal_pc + mal_mem == 0) instr_ok++;
            else fallos_total++;
            $display("%-11s  %8d  %7d  %7d  %7d  %s", nombre[k], VECTORES, mal_rd, mal_pc, mal_mem, primer_fallo);
        end
        $display("Sin fallos: %0d de %0d", instr_ok, TOTAL);

        // core_enable = 0 congela todo el estado
        reiniciar(); en = 0;
        dut.u_regfile.regs[1] = 32'd10;
        instr = 32'h0010_8093;                       // ADDI x1, x1, 1
        repeat (3) @(posedge clk); #1;
        comprobar("core_enable=0: el PC no avanza",             pc === BOOT);
        comprobar("core_enable=0: no se escriben registros",    dut.u_regfile.regs[1] === 32'd10);
        instr = 32'h0010_a023; #1;                   // SW x1, 0(x1)
        comprobar("core_enable=0: no se escribe en memoria",    d_req === 1'b0 && d_we === 4'b0000);
        comprobar("core_enable=0: no se piden instrucciones",   i_req === 1'b0);
        en = 1; #1;
        comprobar("core_enable=1: el mismo SW si llega al bus", d_req === 1'b1 && d_we === 4'b1111);

        // Reset asincrono: sin esperar un flanco de reloj
        instr = 32'h0000_0013;
        reiniciar(); @(posedge clk); #1;
        dut.u_regfile.regs[5] = 32'hdead_beef;
        rst_n = 0; #1;
        comprobar("rst_n=0 sin flanco: el PC vuelve al arranque", pc === BOOT);
        comprobar("rst_n=0 sin flanco: los registros quedan en 0", dut.u_regfile.regs[5] === 32'd0);

        if (fallos_total == 0) $display("RESULTADO: OK");
        else                   $display("RESULTADO: FALLA (%0d pruebas)", fallos_total);
        $finish;
    end
endmodule
