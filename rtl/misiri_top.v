`timescale 1ns / 1ps
`include "common/instructions.v"
// -----------------------------------------------------------------------------
// misiri_top: el núcleo. RV32IM con CSR, interrupciones y punto flotante (Zfinx).
//
// Cada instrucción tarda siempre lo mismo: un ciclo, salvo las de punto flotante que
// redondean (2) y las que dividen o sacan raíz (6). A eso se suma lo que tarde en contestar la
// memoria que use: mientras i_ready o d_ready valen 0, la instrucción espera.
// -----------------------------------------------------------------------------
module misiri_top #(
    parameter [31:0] RESET_VECTOR = 32'h0000_0000,
    parameter        FPU          = 1      // 0: sin punto flotante
)(
    input  wire        clk,
    input  wire        rst_n,              // Actúa en el flanco de subida
    input  wire        core_enable,        // 0: congela el núcleo

    // Bus de instrucciones: la memoria toma i_addr en el flanco de subida
    output wire [31:2] i_addr,             // Dirección de la siguiente instrucción
    output wire        i_req,              // 0: conservar la instrucción actual
    input  wire [31:0] i_rdata,            // Instrucción en curso
    input  wire        i_err,
    input  wire        i_ready,            // 0: i_rdata e i_err todavía no valen

    // Bus de datos: la petición se sostiene hasta que d_ready vale 1; en ese ciclo se lee o se
    // escribe. Si baja antes, por una interrupción, el acceso no ocurrió
    output wire [31:2] d_addr,
    output wire [31:0] d_wdata,
    output wire [3:0]  d_we,
    output wire        d_req,
    input  wire [31:0] d_rdata,
    input  wire        d_err,              // 0 mientras d_req vale 0
    input  wire        d_ready,            // Solo cuenta mientras d_req vale 1
    input  wire        d_firme,            // 1: a la petición en curso ya no la puede cortar una interrupción

    // Interrupciones
    input  wire [7:0]  irq_vect,
    output wire [7:0]  irq_ack             // Un pulso en la línea que se acaba de atender
);
    // ---------------------------------------------------------------- Control del ciclo
    wire       trap, irq_now, last, valid;
    wire       waiting = valid & ~irq_now & (~i_ready | (d_req & ~d_ready));
    wire       done    = last & ~trap & ~waiting;          // La instrucción termina bien
    wire       commit  = core_enable & valid & done;       // ... y deja su resultado
    wire       advance = core_enable & (last | trap) & ~waiting;   // Pasar a la siguiente

    // ---------------------------------------------------------------- PC
    wire [31:2] pc, pc_next, pc_plus4, trap_vector, mepc;
    wire [31:0] pc_plus_imm;
    wire [31:1] target;
    wire        target_mal, branch_taken;

    pc_reg #(.RESET_VECTOR(RESET_VECTOR)) u_pc_reg (
        .clk     (clk),
        .rst_n   (rst_n),
        .pc_en   (advance),
        .pc_next (pc_next),
        .pc      (pc),
        .valid   (valid)
    );

    assign i_addr = pc_next;
    assign i_req  = advance;

    // ---------------------------------------------------------------- Decodificación
    wire [4:0]  rs1, rs2, rs3, rd;
    wire [31:0] imm;
    wire [11:0] offset;
    wire [5:0]  fp_op;
    wire [2:0]  extra, fp_rm, wb_sel, branch_type, frm;
    wire [3:0]  alu_op;
    wire [1:0]  muldiv_op, fp_fn, mem_size, csr_op;
    wire [11:0] csr_addr;
    wire        alu_src, fp_valid, reg_write, mem_read, mem_write, mem_signed;
    wire        is_branch, is_jal, is_jalr, csr_write, csr_imm;
    wire        is_ecall, is_ebreak, is_mret, is_wfi, decode_illegal, paro;

    decode #(.FPU(FPU)) u_decode (
        .instr       (i_rdata),
        .valid       (valid & i_ready & ~i_err & ~paro),
        .frm         (frm),
        .rs1         (rs1),
        .rs2         (rs2),
        .rs3         (rs3),
        .rd          (rd),
        .imm         (imm),
        .extra       (extra),
        .alu_op      (alu_op),
        .alu_src     (alu_src),
        .offset      (offset),
        .muldiv_op   (muldiv_op),
        .fp_op       (fp_op),
        .fp_fn       (fp_fn),
        .fp_rm       (fp_rm),
        .fp_valid    (fp_valid),
        .reg_write   (reg_write),
        .wb_sel      (wb_sel),
        .mem_read    (mem_read),
        .mem_write   (mem_write),
        .mem_size    (mem_size),
        .mem_signed  (mem_signed),
        .is_branch   (is_branch),
        .branch_type (branch_type),
        .is_jal      (is_jal),
        .is_jalr     (is_jalr),
        .csr_addr    (csr_addr),
        .csr_op      (csr_op),
        .csr_write   (csr_write),
        .csr_imm     (csr_imm),
        .is_ecall    (is_ecall),
        .is_ebreak   (is_ebreak),
        .is_mret     (is_mret),
        .is_wfi      (is_wfi),
        .illegal     (decode_illegal)
    );

    wire       irq_wake;
    wire [2:0] step;
    sequencer u_sequencer (
        .clk         (clk),
        .rst_n       (rst_n),
        .core_enable (core_enable),
        .extra       (extra),
        .hold        (is_wfi & ~irq_wake),
        .abort       (trap),
        .step        (step),
        .last        (last)
    );

    // ---------------------------------------------------------------- Registros
    wire [31:0] rs1_data, rs2_data, rs3_data, rd_data;

    regfile_32x32 u_regfile (
        .clk      (clk),
        .rs1      (rs1),
        .rs2      (rs2),
        .rs3      (rs3),
        .rs1_data (rs1_data),
        .rs2_data (rs2_data),
        .rs3_data (rs3_data),
        .write_en (commit & reg_write),
        .rd       (rd),
        .rd_data  (rd_data)
    );

    // ---------------------------------------------------------------- Operaciones
    wire [31:0] alu_result, mul_result, div_result;
    wire        eq, lt, ltu;

    alu u_alu (
        .a      (rs1_data),
        .b      (alu_src ? imm : rs2_data),
        .alu_op (alu_op),
        .result (alu_result),
        .eq     (eq),
        .lt     (lt),
        .ltu    (ltu)
    );

    multiplier u_multiplier (
        .a      (rs1_data),
        .b      (rs2_data),
        .op     (muldiv_op),
        .result (mul_result)
    );

    wire [23:0] fp_div_a, fp_div_b;
    wire [31:0] fp_quotient, fp_result;
    wire        fp_inexact;
    wire [4:0]  fp_flags;

    divider u_divider (
        .clk         (clk),
        .core_enable (core_enable),
        .step        (step),
        .a           (rs1_data),
        .b           (rs2_data),
        .op          (muldiv_op),
        .result      (div_result),
        .fp          (fp_valid),
        .fp_a        (fp_div_a),
        .fp_b        (fp_div_b),
        .fp_quotient (fp_quotient),
        .fp_inexact  (fp_inexact)
    );

    generate
        if (FPU != 0) begin : g_fpu
            fpu u_fpu (
                .clk          (clk),
                .core_enable  (core_enable),
                .step         (step),
                .a            (rs1_data),
                .b            (rs2_data),
                .c            (rs3_data),
                .op           (fp_op),
                .fn           (fp_fn),
                .rm           (fp_rm),
                .result       (fp_result),
                .flags        (fp_flags),
                .div_a        (fp_div_a),
                .div_b        (fp_div_b),
                .div_quotient (fp_quotient),
                .div_inexact  (fp_inexact)
            );
        end else begin : g_no_fpu
            assign fp_result = 32'd0;
            assign fp_flags  = 5'd0;
            assign fp_div_a  = 24'd0;
            assign fp_div_b  = 24'd0;
        end
    endgenerate

    // ---------------------------------------------------------------- Memoria de datos
    wire [31:0] addr, load_data;
    wire        misaligned;

    agu u_agu (
        .base   (rs1_data),
        .offset (offset),
        .addr   (addr)
    );

    lsu u_lsu (
        .mem_read   (mem_read),
        .mem_write  (mem_write),
        .mem_size   (mem_size),
        .mem_signed (mem_signed),
        .enable     (core_enable & ~irq_now),
        .addr       (addr),
        .store_data (rs2_data),
        .load_data  (load_data),
        .misaligned (misaligned),
        .d_addr     (d_addr),
        .d_wdata    (d_wdata),
        .d_we       (d_we),
        .d_req      (d_req),
        .d_rdata    (d_rdata)
    );

    // ---------------------------------------------------------------- CSR y trampas
    wire [31:0] csr_rdata, tval;
    wire [31:2] mtvec_base;
    wire [4:0]  cause;
    wire        csr_illegal, irq_take, mtvec_mode;
    wire [2:0]  irq_num;

    csr_file #(.FPU(FPU)) u_csr_file (
        .clk         (clk),
        .rst_n       (rst_n),
        .core_enable (core_enable),
        .commit      (commit),
        .addr        (csr_addr),
        .op          (csr_op),
        .write       (csr_write),
        .wdata       (csr_imm ? imm : rs1_data),
        .rdata       (csr_rdata),
        .illegal     (csr_illegal),
        .trap        (trap & ~waiting),
        .trap_irq    (irq_now),
        .cause       (cause),
        .tval        (tval),
        .pc          (pc),
        .is_mret     (is_mret),
        .mtvec_base  (mtvec_base),
        .mtvec_mode  (mtvec_mode),
        .mepc        (mepc),
        .irq_vect    (irq_vect),
        .irq_wake    (irq_wake),
        .irq_take    (irq_take),
        .irq_num     (irq_num),
        .paro        (paro),
        .fp_valid    (fp_valid),
        .fp_flags    (fp_flags),
        .frm         (frm)
    );

    trap_unit u_trap_unit (
        .valid       (valid),
        .paro        (paro),
        .i_err       (i_err),
        .illegal     (decode_illegal | csr_illegal),
        .is_ecall    (is_ecall),
        .is_ebreak   (is_ebreak),
        .is_wfi      (is_wfi),
        .target_mal  (target_mal),
        .misaligned  (misaligned),
        .mem_write   (mem_write),
        .d_err       (d_err),
        .irq_take    (irq_take & ~d_firme),
        .irq_num     (irq_num),
        .pc          (pc),
        .instr       (i_rdata),
        .target      (target),
        .d_addr      (addr),
        .mtvec_base  (mtvec_base),
        .mtvec_mode  (mtvec_mode),
        .irq_now     (irq_now),
        .trap        (trap),
        .cause       (cause),
        .tval        (tval),
        .trap_vector (trap_vector)
    );

    assign irq_ack = {7'd0, irq_now & core_enable} << irq_num;

    // ---------------------------------------------------------------- Siguiente PC
    branch_unit u_branch_unit (
        .is_branch    (is_branch),
        .branch_type  (branch_type),
        .eq           (eq),
        .lt           (lt),
        .ltu          (ltu),
        .branch_taken (branch_taken)
    );

    pc_mux u_pc_mux (
        .pc           (pc),
        .valid        (valid),
        .imm          (imm),
        .addr         (addr[31:1]),
        .branch_taken (branch_taken),
        .is_jal       (is_jal),
        .is_jalr      (is_jalr),
        .is_mret      (is_mret),
        .trap         (trap),
        .trap_vector  (trap_vector),
        .mepc         (mepc),
        .pc_plus4     (pc_plus4),
        .pc_plus_imm  (pc_plus_imm),
        .target       (target),
        .target_mal   (target_mal),
        .pc_next      (pc_next)
    );

    // ---------------------------------------------------------------- Qué se escribe en rd
    // Lo de la memoria y lo de la FPU llegan al final del ciclo: solo les falta un OR, y keep evita
    // que la síntesis lo mezcle con lo demás
    (* keep = "true" *) reg  [31:0] early;
    (* keep = "true" *) wire [31:0] fp_out = fp_result & {32{wb_sel == `WB_FPU}};
    always @(*) begin
        case (wb_sel)
            `WB_MEM, `WB_FPU: early = 32'd0;
            `WB_PC4:   early = {pc_plus4, 2'b00};
            `WB_PCIMM: early = pc_plus_imm;
            `WB_CSR:   early = csr_rdata;
            `WB_MUL:   early = mul_result;
            `WB_DIV:   early = div_result;
            default:   early = alu_result;
        endcase
    end
    assign rd_data = early | fp_out | load_data;
endmodule
