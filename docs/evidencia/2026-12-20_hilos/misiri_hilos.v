`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// misiri_hilos: PRUEBA DE CONCEPTO, no es parte del nucleo.
//
// El mismo camino de datos de misiri_top, cortado en HILOS etapas y con un hilo
// distinto en cada una (C-slow / procesador "barrel"). Usa sin cambios decode, alu,
// branch_unit, pc_mux, lsu_align y lsu_bus_if; solo se replican el PC y los registros.
//
// Un hilo no vuelve a entrar hasta que su instruccion anterior termino: no hay
// riesgos, forwarding ni esperas. Cada hilo ejecuta una instruccion cada HILOS ciclos.
//
//   HILOS = 2:  F (leer instruccion) | X (todo lo demas)
//   HILOS = 3:  F                    | X (decodificar, ALU, direccion) | M (dato y escritura)
//
// La IMEM es de lectura registrada (BRAM): su registro de salida es el corte F|X. Con
// 3 hilos la DMEM tambien puede serlo: es el corte X|M.
// -----------------------------------------------------------------------------
`include "../common/instructions.v"

module misiri_hilos #(
    parameter        HILOS        = 2,
    parameter        REG_LUTRAM   = 1,
    parameter [31:0] RESET_VECTOR = 32'h0000_0000
)(
    input  wire        clk,
    input  wire        rst_n,

    output wire [31:0] i_addr,
    output wire [1:0]  i_hilo,
    input  wire [31:0] i_rdata,     // instruccion de i_addr, un ciclo despues

    output wire [31:0] d_addr,
    output wire [1:0]  d_hilo,
    output wire [31:0] d_wdata,
    output wire [3:0]  d_we,
    output wire        d_req,
    input  wire [31:0] d_rdata,     // HILOS=2: mismo ciclo. HILOS=3: un ciclo despues

    output wire        fin_valido,  // una instruccion termina en este flanco...
    output wire [1:0]  fin_hilo     // ...y es de este hilo
);
    // ------------------------------------------------------------ F: leer instruccion
    reg  [31:0] pc_f;
    reg  [1:0]  hilo_f;
    wire [31:0] pc_vuelve;          // siguiente PC del hilo que termina
    always @(posedge clk or negedge rst_n)
        if (!rst_n) begin
            pc_f   <= RESET_VECTOR;
            hilo_f <= 2'd0;
        end else begin
            pc_f   <= fin_valido ? pc_vuelve : RESET_VECTOR;
            hilo_f <= (hilo_f == HILOS - 1) ? 2'd0 : hilo_f + 2'd1;
        end
    assign i_addr = pc_f;
    assign i_hilo = hilo_f;

    // ------------------------------------------------- X: decodificar, operar, direccion
    reg  [31:0] pc_x;
    reg  [1:0]  hilo_x;
    reg         valido_x;
    always @(posedge clk or negedge rst_n)
        if (!rst_n) begin pc_x <= 32'd0; hilo_x <= 2'd0; valido_x <= 1'b0; end
        else        begin pc_x <= pc_f;  hilo_x <= hilo_f; valido_x <= 1'b1; end

    wire [4:0]  rs1, rs2, rd;
    wire [3:0]  alu_fn;
    wire [1:0]  alu_a_sel, lsu_size, wb_sel;
    wire [2:0]  branch_type;
    wire        alu_src, reg_write, is_load, is_store, mem_signed, is_jal, is_jalr, is_branch;
    wire [31:0] imm_I, imm_B, imm_J, a_reg, b_reg, alu_y, pc_next, dato_st;
    wire        fz, fn, fc, fv, salta;

    decode u_decode (.instr(i_rdata), .valid(1'b1), .rs1(rs1), .rs2(rs2), .rd(rd), .alu_fn(alu_fn),
        .alu_src(alu_src), .alu_a_sel(alu_a_sel), .reg_write(reg_write), .is_load(is_load),
        .is_store(is_store), .lsu_size(lsu_size), .mem_signed(mem_signed), .lsu_we(), .wb_sel(wb_sel),
        .branch_type(branch_type), .imm_I(imm_I), .imm_B(imm_B), .imm_J(imm_J), .is_jal(is_jal),
        .is_jalr(is_jalr), .is_alu(), .is_branch(is_branch));
    alu u_alu (.a(alu_a_sel == `ALU_A_PC ? pc_x : alu_a_sel == `ALU_A_ZERO ? 32'd0 : a_reg),
        .b(alu_src ? imm_I : b_reg), .alu_op(alu_fn), .result(alu_y),
        .flag_carry(fc), .flag_zero(fz), .flag_neg(fn), .flag_ovf(fv));
    branch_unit u_branch (.is_branch(is_branch), .branch_type(branch_type), .flag_zero(fz), .flag_neg(fn),
        .flag_carry(fc), .flag_ovf(fv), .branch_taken(salta));
    pc_mux u_pc_mux (.pc_curr(pc_x), .imm_B(imm_B), .imm_J(imm_J), .imm_I(imm_I), .rs1_val(a_reg),
        .branch_taken(salta), .is_jal(is_jal), .is_jalr(is_jalr), .pc_next(pc_next));
    lsu_align u_store (.mem_word(32'd0), .rs2_data(b_reg), .addr_lsb(alu_y[1:0]), .mem_size(lsu_size),
        .mem_signed(1'b0), .is_load(1'b0), .is_store(is_store), .load_data(), .store_data(dato_st));
    lsu_bus_if u_bus (.addr_base(alu_y), .store_data(dato_st), .mem_read(is_load & valido_x),
        .mem_write(is_store & valido_x), .mem_size(lsu_size), .addr_lsb(alu_y[1:0]),
        .d_addr(d_addr), .d_wdata(d_wdata), .d_we(d_we), .d_req(d_req));
    assign d_hilo = hilo_x;

    wire [31:0] alu_o_enlace = (wb_sel == 2'b10) ? pc_x + 32'd4 : alu_y;

    // -------------------------------------------------------- escritura (X o M)
    wire        w_en, w_load, w_signed;
    wire [1:0]  w_size, w_lsb;
    wire [4:0]  w_rd;
    wire [31:0] w_alu, w_carga;
    generate if (HILOS == 3) begin : etapa_m
        reg        valido_m, en_m, load_m, signed_m;
        reg [1:0]  hilo_m, size_m, lsb_m;
        reg [4:0]  rd_m;
        reg [31:0] alu_m, pcn_m;
        always @(posedge clk or negedge rst_n)
            if (!rst_n) valido_m <= 1'b0; else valido_m <= valido_x;
        always @(posedge clk) begin
            en_m <= reg_write; load_m <= is_load; signed_m <= mem_signed; hilo_m <= hilo_x;
            size_m <= lsu_size; lsb_m <= alu_y[1:0]; rd_m <= rd; alu_m <= alu_o_enlace; pcn_m <= pc_next;
        end
        assign {w_en, w_load, w_signed, w_size, w_lsb, w_rd, w_alu} =
               {en_m, load_m, signed_m, size_m, lsb_m, rd_m, alu_m};
        assign {fin_valido, fin_hilo, pc_vuelve} = {valido_m, hilo_m, pcn_m};
    end else begin : sin_etapa_m
        assign {w_en, w_load, w_signed, w_size, w_lsb, w_rd, w_alu} =
               {reg_write, is_load, mem_signed, lsu_size, alu_y[1:0], rd, alu_o_enlace};
        assign {fin_valido, fin_hilo, pc_vuelve} = {valido_x, hilo_x, pc_next};
    end endgenerate

    lsu_align u_load (.mem_word(d_rdata), .rs2_data(32'd0), .addr_lsb(w_lsb), .mem_size(w_size),
        .mem_signed(w_signed), .is_load(w_load), .is_store(1'b0), .load_data(w_carga), .store_data());

    // --------------------------------------------- un banco de 32 registros por hilo
    regs_hilos #(.HILOS(HILOS), .LUTRAM(REG_LUTRAM)) u_regs (.clk(clk), .rst_n(rst_n),
        .ra({hilo_x, rs1}), .rb({hilo_x, rs2}), .a(a_reg), .b(b_reg),
        .we(w_en & fin_valido), .rw({fin_hilo, w_rd}), .d(w_load ? w_carga : w_alu));
endmodule

module regs_hilos #(parameter HILOS = 2, parameter LUTRAM = 1)(
    input  wire        clk, rst_n, we,
    input  wire [6:0]  ra, rb, rw,
    input  wire [31:0] d,
    output wire [31:0] a, b
);
    generate if (LUTRAM) begin : g
        // Sin reset: un programa no debe leer un registro que no escribio
        (* ram_style = "distributed" *) reg [31:0] regs [0:32*HILOS-1];
        integer i;
        initial for (i = 0; i < 32*HILOS; i = i + 1) regs[i] = 32'd0;
        always @(posedge clk) if (we && rw[4:0] != 5'd0) regs[rw] <= d;
        assign a = (ra[4:0] == 5'd0) ? 32'd0 : regs[ra];
        assign b = (rb[4:0] == 5'd0) ? 32'd0 : regs[rb];
    end else begin : g
        reg [31:0] regs [0:32*HILOS-1];
        integer i;
        always @(posedge clk or negedge rst_n)
            if (!rst_n) for (i = 0; i < 32*HILOS; i = i + 1) regs[i] <= 32'd0;
            else if (we && rw[4:0] != 5'd0) regs[rw] <= d;
        assign a = (ra[4:0] == 5'd0) ? 32'd0 : regs[ra];
        assign b = (rb[4:0] == 5'd0) ? 32'd0 : regs[rb];
    end endgenerate
endmodule
