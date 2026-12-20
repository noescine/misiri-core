`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// pc_mux: elige la dirección de la siguiente instrucción.
// -----------------------------------------------------------------------------
module pc_mux (
    input  wire [31:2] pc,
    input  wire        valid,
    input  wire [31:0] imm,
    input  wire [31:1] addr,           // rs1 + desplazamiento, para JALR, que ignora el bit 0

    input  wire        branch_taken,
    input  wire        is_jal,
    input  wire        is_jalr,
    input  wire        is_mret,
    input  wire        trap,
    input  wire [31:2] trap_vector,
    input  wire [31:2] mepc,

    output wire [31:2] pc_plus4,
    output wire [31:0] pc_plus_imm,
    output wire [31:1] target,         // Destino si la instrucción salta; siempre es par
    output wire        target_mal,     // Salta a una dirección que no es múltiplo de 4
    output wire [31:2] pc_next
);
    wire jump = branch_taken | is_jal | is_jalr;

    assign pc_plus4    = pc + 30'd1;
    assign pc_plus_imm = {pc, 2'b00} + imm;
    assign target      = is_jalr ? addr : pc_plus_imm[31:1];
    assign target_mal  = jump & target[1];

    assign pc_next = trap    ? trap_vector  :
                     is_mret ? mepc         :
                     jump    ? target[31:2] :
                     valid   ? pc_plus4     :
                     pc;                       // Primer ciclo: leer la primera instrucción
endmodule
