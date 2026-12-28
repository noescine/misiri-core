`timescale 1ns / 1ps
`include "../common/instructions.v"
// -----------------------------------------------------------------------------
// trap_unit: decide si la instrucción en curso se interrumpe, por qué, y a dónde va el PC.
//
// Cuando hay una trampa, la instrucción no deja ningún efecto: no escribe registros,
// CSR ni memoria. Los errores se excluyen entre sí, porque cada uno impide los demás.
// -----------------------------------------------------------------------------
module trap_unit (
    input  wire        valid,
    input  wire        paro,           // Hay un punto de paro en esta instrucción
    input  wire        i_err,          // No hay memoria de programa en esa dirección
    input  wire        illegal,
    input  wire        is_ecall,
    input  wire        is_ebreak,
    input  wire        is_wfi,
    input  wire        target_mal,
    input  wire        misaligned,
    input  wire        mem_write,
    input  wire        d_err,          // No hay nada en esa dirección de datos
    input  wire        irq_take,
    input  wire [2:0]  irq_num,

    input  wire [31:2] pc,
    input  wire [31:0] instr,
    input  wire [31:1] target,
    input  wire [31:0] d_addr,
    input  wire [31:2] mtvec_base,
    input  wire        mtvec_mode,

    output wire        irq_now,        // Entra una interrupción en lugar de la instrucción
    output wire        trap,
    output reg  [4:0]  cause,
    output reg  [31:0] tval,           // El dato que ayuda a entender el error
    output wire [31:2] trap_vector
);
    // WFI termina antes de atender la interrupción que esperaba
    assign irq_now = valid & irq_take & ~is_wfi;
    assign trap    = irq_now | (valid & (paro | i_err | illegal | is_ecall | is_ebreak |
                                         target_mal | misaligned | d_err));

    always @(*) begin
        tval = 32'd0;
        if (irq_now)         begin cause = `CAUSE_IRQ0 + {2'd0, irq_num};                          end
        else if (paro)       begin cause = `CAUSE_EBREAK;     tval = {pc, 2'b00};                  end
        else if (i_err)      begin cause = `CAUSE_FETCH;      tval = {pc, 2'b00};                  end
        else if (illegal)    begin cause = `CAUSE_ILLEGAL;    tval = instr;                        end
        else if (is_ebreak)  begin cause = `CAUSE_EBREAK;     tval = {pc, 2'b00};                  end
        else if (target_mal) begin cause = `CAUSE_JUMP_ALIGN; tval = {target, 1'b0};               end
        else if (misaligned) begin cause = mem_write ? `CAUSE_STORE_ALIGN : `CAUSE_LOAD_ALIGN;
                                   tval = d_addr;                                                  end
        else if (d_err)      begin cause = mem_write ? `CAUSE_STORE : `CAUSE_LOAD;
                                   tval = d_addr;                                                  end
        else                 begin cause = `CAUSE_ECALL;                                           end
    end

    // Con una entrada por interrupción, el vector es base + 4 x causa
    assign trap_vector = (mtvec_mode & irq_now) ? {mtvec_base[31:7], cause} : mtvec_base;
endmodule
