// -----------------------------------------------------------------------------
// instructions.v: códigos que comparten decode, la ALU, la FPU y los CSR.
// -----------------------------------------------------------------------------
`ifndef MISIRI_INSTRUCTIONS_V
`define MISIRI_INSTRUCTIONS_V

// Opcodes: instr[6:0]
`define OPCODE_RTYPE   7'b0110011   // ADD ... AND, MUL ... REMU
`define OPCODE_ITYPE   7'b0010011   // ADDI ... SRAI
`define OPCODE_LOAD    7'b0000011   // LB LH LW LBU LHU
`define OPCODE_STORE   7'b0100011   // SB SH SW
`define OPCODE_BRANCH  7'b1100011   // BEQ BNE BLT BGE BLTU BGEU
`define OPCODE_JAL     7'b1101111
`define OPCODE_JALR    7'b1100111
`define OPCODE_LUI     7'b0110111
`define OPCODE_AUIPC   7'b0010111
`define OPCODE_FENCE   7'b0001111
`define OPCODE_SYSTEM  7'b1110011   // ECALL EBREAK MRET WFI CSRxx
`define OPCODE_FP      7'b1010011   // Punto flotante con dos operandos o uno
`define OPCODE_FMADD   7'b1000011   // Punto flotante con tres operandos
`define OPCODE_FMSUB   7'b1000111
`define OPCODE_FNMSUB  7'b1001011
`define OPCODE_FNMADD  7'b1001111

// Operación de la ALU: {bit 30 de la instrucción, funct3}
`define ALU_ADD    4'b0000
`define ALU_SUB    4'b1000
`define ALU_SLL    4'b0001
`define ALU_SLT    4'b0010
`define ALU_SLTU   4'b0011
`define ALU_XOR    4'b0100
`define ALU_SRL    4'b0101
`define ALU_SRA    4'b1101
`define ALU_OR     4'b0110
`define ALU_AND    4'b0111
`define ALU_COPY_B 4'b1111          // LUI

// Qué se escribe en el registro destino (wb_sel)
`define WB_ALU     3'd0
`define WB_MEM     3'd1
`define WB_PC4     3'd2             // JAL, JALR
`define WB_PCIMM   3'd3             // AUIPC
`define WB_CSR     3'd4
`define WB_MUL     3'd5
`define WB_DIV     3'd6
`define WB_FPU     3'd7

// Ciclos que una instrucción ocupa además del primero (extra)
`define EXTRA_0    3'd0
`define EXTRA_FP   3'd1             // Sumar, multiplicar o convertir a flotante: 2 ciclos
`define EXTRA_DIV  3'd5             // Dividir o sacar raíz: 6 ciclos

// Operación de la FPU (fp_op). Las de tres operandos, {0000, opcode[3:2]}; las demás,
// {1, instr[31:27]}
`define FP_MADD     6'b0_00000      //  (a x b) + c
`define FP_MSUB     6'b0_00001      //  (a x b) - c
`define FP_NMSUB    6'b0_00010      // -(a x b) + c
`define FP_NMADD    6'b0_00011      // -(a x b) - c
`define FP_ADD      6'b1_00000
`define FP_SUB      6'b1_00001
`define FP_MUL      6'b1_00010
`define FP_DIV      6'b1_00011
`define FP_SQRT     6'b1_01011
`define FP_SGNJ     6'b1_00100      // fp_fn: 0 = FSGNJ, 1 = FSGNJN, 2 = FSGNJX
`define FP_MINMAX   6'b1_00101      // fp_fn: 0 = FMIN, 1 = FMAX
`define FP_CMP      6'b1_10100      // fp_fn: 0 = FLE, 1 = FLT, 2 = FEQ
`define FP_TO_INT   6'b1_11000      // fp_fn: 0 = con signo, 1 = sin signo
`define FP_FROM_INT 6'b1_11010      // fp_fn: 0 = con signo, 1 = sin signo
`define FP_CLASS    6'b1_11100

// Modo de redondeo (rm)
`define RM_RNE     3'd0             // Al más cercano; en empate, al par
`define RM_RTZ     3'd1             // Hacia cero
`define RM_RDN     3'd2             // Hacia abajo
`define RM_RUP     3'd3             // Hacia arriba
`define RM_RMM     3'd4             // Al más cercano; en empate, lejos de cero
`define RM_DYN     3'd7             // El que diga frm

// Direcciones de los CSR
`define CSR_FFLAGS     12'h001
`define CSR_FRM        12'h002
`define CSR_FCSR       12'h003
`define CSR_MSTATUS    12'h300
`define CSR_MISA       12'h301
`define CSR_MIE        12'h304
`define CSR_MTVEC      12'h305
`define CSR_MSCRATCH   12'h340
`define CSR_MEPC       12'h341
`define CSR_MCAUSE     12'h342
`define CSR_MTVAL      12'h343
`define CSR_MIP        12'h344
`define CSR_TSELECT    12'h7A0
`define CSR_TDATA1     12'h7A1
`define CSR_TDATA2     12'h7A2
`define CSR_MCYCLE     12'hB00
`define CSR_MINSTRET   12'hB02
`define CSR_MCYCLEH    12'hB80
`define CSR_MINSTRETH  12'hB82

// Causas de una trampa (mcause)
`define CAUSE_JUMP_ALIGN   5'd0     // Salto a una dirección que no es múltiplo de 4
`define CAUSE_FETCH        5'd1     // No hay memoria de programa en esa dirección
`define CAUSE_ILLEGAL      5'd2
`define CAUSE_EBREAK       5'd3
`define CAUSE_LOAD_ALIGN   5'd4
`define CAUSE_LOAD         5'd5     // No hay nada en esa dirección
`define CAUSE_STORE_ALIGN  5'd6
`define CAUSE_STORE        5'd7
`define CAUSE_ECALL        5'd11
`define CAUSE_IRQ0         5'd16    // irq_vect[0]; las demás siguen en orden

`endif
