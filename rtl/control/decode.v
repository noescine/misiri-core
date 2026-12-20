`timescale 1ns / 1ps
`include "../common/instructions.v"
`include "../common/imm_types.v"
// -----------------------------------------------------------------------------
// decode: convierte la instrucción en las señales que obedecen los demás módulos.
// Ninguno de ellos vuelve a mirar el opcode.
//
// Todo lo que no esté escrito aquí es una instrucción ilegal. También sale de aquí
// cuánto tarda cada una (extra): es una constante, no depende de los datos.
// -----------------------------------------------------------------------------
module decode #(
    parameter FPU = 1                  // 0: las instrucciones de punto flotante son ilegales
)(
    input  wire [31:0] instr,
    input  wire        valid,          // 0: en este ciclo no hay instrucción
    input  wire [2:0]  frm,            // Redondeo que usan las instrucciones con rm = DYN

    output wire [4:0]  rs1,
    output wire [4:0]  rs2,
    output wire [4:0]  rs3,
    output wire [4:0]  rd,
    output wire [31:0] imm,
    output reg  [2:0]  extra,

    output reg  [3:0]  alu_op,
    output reg         alu_src,        // Operando B: 0 = rs2, 1 = inmediato
    output wire [11:0] offset,         // Desplazamiento de las direcciones
    output wire [1:0]  muldiv_op,
    output wire [5:0]  fp_op,
    output wire [1:0]  fp_fn,          // Variante de fp_op
    output wire [2:0]  fp_rm,
    output reg         fp_valid,

    output reg         reg_write,
    output reg  [2:0]  wb_sel,

    output reg         mem_read,
    output reg         mem_write,
    output wire [1:0]  mem_size,       // 0 = byte, 1 = media palabra, 2 = palabra
    output wire        mem_signed,

    output reg         is_branch,
    output wire [2:0]  branch_type,
    output reg         is_jal,
    output reg         is_jalr,

    output wire [11:0] csr_addr,
    output reg  [1:0]  csr_op,         // 0 = ninguna, 1 = escribir, 2 = poner bits, 3 = quitar bits
    output reg         csr_write,
    output wire        csr_imm,        // El operando es el inmediato, no rs1

    output reg         is_ecall,
    output reg         is_ebreak,
    output reg         is_mret,
    output reg         is_wfi,
    output wire        illegal
);
    wire [6:0] opcode = instr[6:0];
    wire [2:0] funct3 = instr[14:12];
    wire [6:0] funct7 = instr[31:25];

    // Campos que ocupan siempre el mismo lugar
    assign rs1         = instr[19:15];
    assign rs2         = instr[24:20];
    assign rs3         = instr[31:27];
    assign rd          = instr[11:7];
    assign csr_addr    = instr[31:20];
    assign csr_imm     = funct3[2];
    assign branch_type = funct3;
    assign mem_size    = funct3[1:0];
    assign mem_signed  = ~funct3[2];
    assign muldiv_op   = funct3[1:0];

    // Los almacenamientos traen los 5 bits bajos en el lugar de rd
    assign offset = {instr[31:25], (opcode[6:5] == 2'b01) ? instr[11:7] : instr[24:20]};

    assign fp_op = opcode[4] ? {1'b1, funct7[6:2]} : {4'b0000, opcode[3:2]};
    assign fp_fn = (funct7[6:5] == 2'b11) ? {1'b0, rs2[0]} : funct3[1:0];
    assign fp_rm = (funct3 == `RM_DYN) ? frm : funct3;
    wire   rm_ok = (fp_rm <= `RM_RMM);

    reg       legal;
    reg [2:0] imm_type;
    assign illegal = valid & ~legal;

    always @(*) begin
        legal     = 1'b0;
        imm_type  = `IMM_I;
        extra     = `EXTRA_0;
        alu_op    = `ALU_ADD;
        alu_src   = 1'b1;
        fp_valid  = 1'b0;
        reg_write = 1'b0;
        wb_sel    = `WB_ALU;
        mem_read  = 1'b0;
        mem_write = 1'b0;
        is_branch = 1'b0;
        is_jal    = 1'b0;
        is_jalr   = 1'b0;
        csr_op    = 2'd0;
        csr_write = 1'b0;
        is_ecall  = 1'b0;
        is_ebreak = 1'b0;
        is_mret   = 1'b0;
        is_wfi    = 1'b0;

        if (valid) case (opcode)

            `OPCODE_RTYPE: begin
                alu_src = 1'b0;
                case (funct7)
                    7'b0000000: legal = 1'b1;
                    7'b0100000: legal = (funct3 == 3'b000) | (funct3 == 3'b101);   // SUB, SRA
                    7'b0000001: begin                                              // Extensión M
                        legal  = 1'b1;
                        wb_sel = funct3[2] ? `WB_DIV : `WB_MUL;
                        extra  = funct3[2] ? `EXTRA_DIV : `EXTRA_0;
                    end
                    default: ;
                endcase
                alu_op    = {funct7[5], funct3};
                reg_write = legal;
            end

            `OPCODE_ITYPE: begin
                case (funct3)
                    3'b001:  legal = (funct7 == 7'b0000000);                               // SLLI
                    3'b101:  legal = (funct7 == 7'b0000000) | (funct7 == 7'b0100000);      // SRLI, SRAI
                    default: legal = 1'b1;
                endcase
                alu_op    = {(funct3 == 3'b101) & funct7[5], funct3};
                reg_write = legal;
            end

            `OPCODE_LOAD: begin
                legal     = (funct3 != 3'b011) & (funct3 != 3'b110) & (funct3 != 3'b111);
                mem_read  = legal;
                reg_write = legal;
                wb_sel    = `WB_MEM;
            end

            `OPCODE_STORE: begin
                legal     = (funct3 == 3'b000) | (funct3 == 3'b001) | (funct3 == 3'b010);
                mem_write = legal;
            end

            `OPCODE_BRANCH: begin
                legal     = (funct3 != 3'b010) & (funct3 != 3'b011);
                is_branch = legal;
                imm_type  = `IMM_B;
                alu_op    = `ALU_SUB;
                alu_src   = 1'b0;
            end

            `OPCODE_JAL: begin
                legal     = 1'b1;
                is_jal    = 1'b1;
                imm_type  = `IMM_J;
                reg_write = 1'b1;
                wb_sel    = `WB_PC4;
            end

            `OPCODE_JALR: begin
                legal     = (funct3 == 3'b000);
                is_jalr   = legal;
                reg_write = legal;
                wb_sel    = `WB_PC4;
            end

            `OPCODE_LUI: begin
                legal     = 1'b1;
                imm_type  = `IMM_U;
                alu_op    = `ALU_COPY_B;
                reg_write = 1'b1;
            end

            `OPCODE_AUIPC: begin
                legal     = 1'b1;
                imm_type  = `IMM_U;
                reg_write = 1'b1;
                wb_sel    = `WB_PCIMM;
            end

            // Cada acceso a memoria termina en su propio ciclo: cuando llega FENCE, todos los
            // anteriores ya se completaron y el orden que pide está garantizado.
            `OPCODE_FENCE: legal = (funct3 == 3'b000);

            `OPCODE_SYSTEM: begin
                if (funct3 == 3'b000) begin
                    is_ecall  = (instr[31:7] == 25'h0000000);
                    is_ebreak = (instr[31:7] == 25'h0002000);
                    is_wfi    = (instr[31:7] == 25'h020A000);
                    is_mret   = (instr[31:7] == 25'h0604000);
                    legal     = is_ecall | is_ebreak | is_wfi | is_mret;
                end else begin
                    legal     = (funct3 != 3'b100);
                    csr_op    = funct3[1:0];
                    csr_write = (funct3[1:0] == 2'b01) | (rs1 != 5'd0);   // CSRRS x0 solo lee
                    imm_type  = `IMM_Z;
                    reg_write = legal;
                    wb_sel    = `WB_CSR;
                end
            end

            `OPCODE_FMADD, `OPCODE_FMSUB, `OPCODE_FNMSUB, `OPCODE_FNMADD: begin
                legal     = (FPU != 0) & (funct7[1:0] == 2'b00) & rm_ok;
                extra     = `EXTRA_FP;
                fp_valid  = legal;
                reg_write = legal;
                wb_sel    = `WB_FPU;
            end

            `OPCODE_FP: begin
                case (fp_op)
                    `FP_ADD, `FP_SUB, `FP_MUL: begin legal = rm_ok;          extra = `EXTRA_FP;  end
                    `FP_DIV:      begin legal = rm_ok;                       extra = `EXTRA_DIV; end
                    `FP_SQRT:     begin legal = rm_ok & (rs2 == 5'd0);       extra = `EXTRA_DIV; end
                    `FP_FROM_INT: begin legal = rm_ok & (rs2[4:1] == 4'd0);  extra = `EXTRA_FP;  end
                    `FP_TO_INT:         legal = rm_ok & (rs2[4:1] == 4'd0);
                    `FP_SGNJ, `FP_CMP:  legal = (funct3 <= 3'd2);
                    `FP_MINMAX:         legal = (funct3 <= 3'd1);
                    `FP_CLASS:          legal = (funct3 == 3'd1) & (rs2 == 5'd0);
                    default: ;
                endcase
                if (FPU == 0 || funct7[1:0] != 2'b00) legal = 1'b0;       // Solo hay de 32 bits
                fp_valid  = legal;
                reg_write = legal;
                wb_sel    = `WB_FPU;
            end

            default: ;
        endcase
    end

    imm_gen u_imm_gen (
        .instr    (instr[31:7]),
        .imm_type (imm_type),
        .imm      (imm)
    );
endmodule
