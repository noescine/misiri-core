// -----------------------------------------------------------------------------
// instrucciones.v: los códigos de Chapulín. Los usan decode, la ALU y las pruebas.
// -----------------------------------------------------------------------------
`ifndef INSTRUCCIONES_V
`define INSTRUCCIONES_V

// Qué hacer: instr[11:8]. Rd es instr[7:4]; Rs, o el número n, instr[3:0]; en los saltos, instr[7:0] es la dirección
`define OP_MOV    4'h0      // MOV Rd, Rs    Rd = Rs
`define OP_LDI    4'h1      // LDI Rd, n     Rd = n
`define OP_ADD    4'h2      // ADD Rd, Rs    Rd = Rd + Rs + C
`define OP_SUB    4'h3      // SUB Rd, Rs    Rd = Rd - Rs, y 1 menos si C = 0
`define OP_ADI    4'h4      // ADI Rd, n     Rd = Rd + n
`define OP_ESP    4'h5      // Las especiales: instr[3:0] dice cuál
                            // 4'h6 y 4'h7 están libres: son para tu proyecto final
`define OP_IN     4'h8      // IN  Rd, p     Rd = lo que hay en la entrada p
`define OP_OUT    4'h9      // OUT p, Rs     saca Rs por la salida p
`define OP_JMP    4'hA      // JMP a         sigue en a
`define OP_JZ     4'hB      // JZ  a         ... si Z = 1
`define OP_JNZ    4'hC      // JNZ a         ... si Z = 0
`define OP_JC     4'hD      // JC  a         ... si C = 1
`define OP_JNC    4'hE      // JNC a         ... si C = 0
`define OP_CALL   4'hF      // CALL a        sigue en a y apunta a dónde regresar

// Las especiales: instr[3:0]
`define ESP_DAA   4'h0      // DAA Rd        ajusta Rd a decimal después de sumar
`define ESP_DAS   4'h1      // DAS Rd        ajusta Rd a decimal después de restar
`define ESP_CLC   4'h2      // CLC           C = 0
`define ESP_STC   4'h3      // STC           C = 1
`define ESP_RET   4'h4      // RET           regresa del último CALL

// Qué hace la ALU (alu_op)
`define ALU_COPIA 3'd0      // result = b
`define ALU_ADD   3'd1      // a + b + c
`define ALU_SUB   3'd2      // a - b, y 1 menos si c = 0
`define ALU_ADI   3'd3      // a + b
`define ALU_DAA   3'd4
`define ALU_DAS   3'd5
`define ALU_CLC   3'd6      // el acarreo queda en 0
`define ALU_STC   3'd7      // el acarreo queda en 1

`endif
