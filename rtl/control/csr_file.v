`timescale 1ns / 1ps
`include "../common/instructions.v"
// -----------------------------------------------------------------------------
// csr_file: los registros de control (CSR) del modo máquina, los contadores y el
// estado de la FPU.
//
// Los que el estándar obliga a tener pero aquí no aplican (identificación, contadores
// de eventos) se leen como 0. Usar cualquier otra dirección es una instrucción ilegal.
//
// Hay un punto de paro, como lo pide el estándar de depuración (tdata1 de tipo 2, solo para ejecutar): cuando el PC llega a
// tdata2, la instrucción no se ejecuta y causa la misma trampa que ebreak. Con mstatus.MIE en 0 no actúa, para que el
// programa que atiende la trampa no caiga en otra.
// -----------------------------------------------------------------------------
module csr_file #(
    parameter FPU = 1
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        core_enable,
    input  wire        commit,         // La instrucción termina en este ciclo

    // Instrucción CSR
    input  wire [11:0] addr,
    input  wire [1:0]  op,             // 0 = ninguna, 1 = escribir, 2 = poner bits, 3 = quitar bits
    input  wire        write,
    input  wire [31:0] wdata,
    output reg  [31:0] rdata,
    output wire        illegal,

    // Trampas
    input  wire        trap,
    input  wire        trap_irq,       // Es una interrupción, no un error
    input  wire [4:0]  cause,
    input  wire [31:0] tval,
    input  wire [31:2] pc,
    input  wire        is_mret,
    output reg  [31:2] mtvec_base,
    output reg         mtvec_mode,     // 1: cada interrupción tiene su propia entrada
    output reg  [31:2] mepc,

    // Interrupciones
    input  wire [7:0]  irq_vect,
    output wire        irq_wake,       // Hay una pendiente y habilitada: despierta a WFI
    output wire        irq_take,       // Además, mstatus.MIE las permite
    output reg  [2:0]  irq_num,

    output wire        paro,           // El PC llegó al punto de paro

    // FPU
    input  wire        fp_valid,
    input  wire [4:0]  fp_flags,
    output reg  [2:0]  frm             // Redondeo que usan las instrucciones con rm = DYN
);
    reg        mie_bit, mpie_bit;      // mstatus.MIE y mstatus.MPIE
    reg  [7:0] mie;
    reg [31:0] mscratch, mtval;
    reg        cause_irq;
    reg  [4:0] cause_code;
    reg [63:0] mcycle, minstret;
    reg  [4:0] fflags;
    reg        para;                   // El punto de paro está puesto
    reg [31:2] punto;

    // Dos registros en serie, porque irq_vect puede ser asíncrona
    (* ASYNC_REG = "TRUE" *) reg [7:0] irq_meta, mip;

    // ---- Lectura
    reg exists;
    always @(*) begin
        exists = 1'b1;
        rdata  = 32'd0;
        casez (addr)
            `CSR_FFLAGS:    begin rdata = {27'd0, fflags};      exists = (FPU != 0); end
            `CSR_FRM:       begin rdata = {29'd0, frm};         exists = (FPU != 0); end
            `CSR_FCSR:      begin rdata = {24'd0, frm, fflags}; exists = (FPU != 0); end
            `CSR_MSTATUS:   rdata = {19'd0, 2'b11, 3'd0, mpie_bit, 3'd0, mie_bit, 3'd0};
            `CSR_MISA:      rdata = 32'h4000_1100;                // 32 bits, extensiones I y M
            `CSR_MIE:       rdata = {8'd0, mie, 16'd0};
            `CSR_MTVEC:     rdata = {mtvec_base, 1'b0, mtvec_mode};
            `CSR_MSCRATCH:  rdata = mscratch;
            `CSR_MEPC:      rdata = {mepc, 2'b00};
            `CSR_MCAUSE:    rdata = {cause_irq, 26'd0, cause_code};
            `CSR_MTVAL:     rdata = mtval;
            `CSR_MIP:       rdata = {8'd0, mip, 16'd0};
            `CSR_TSELECT:   ;                                     // Hay uno solo
            `CSR_TDATA1:    rdata = {4'd2, 21'd0, para, 3'd0, para, 2'd0};
            `CSR_TDATA2:    rdata = {punto, 2'b00};
            `CSR_MCYCLE:    rdata = mcycle[31:0];
            `CSR_MCYCLEH:   rdata = mcycle[63:32];
            `CSR_MINSTRET:  rdata = minstret[31:0];
            `CSR_MINSTRETH: rdata = minstret[63:32];
            12'h310: ;                                            // mstatush
            12'h320: ;                                            // mcountinhibit
            12'b0011_001?_????: exists = (addr[4:0] >= 5'd3);     // mhpmevent3 a 31
            12'b1011_?00?_????: exists = (addr[4:0] >= 5'd3);     // mhpmcounter3 a 31, y su parte alta
            12'hF11, 12'hF12, 12'hF13, 12'hF14, 12'hF15: ;        // Identificación
            default: exists = 1'b0;
        endcase
    end

    // Las direcciones que empiezan con 11 son de solo lectura
    assign illegal = (op != 2'd0) & (~exists | (write & (&addr[11:10])));

    // ---- Escritura
    wire [31:0] next = (op == 2'd1) ? wdata :
                       (op == 2'd2) ? (rdata | wdata) :
                       (rdata & ~wdata);
    wire we = commit & write;
    wire trap_now = core_enable & trap;

    always @(posedge clk) begin
        if (!rst_n) begin
            mie_bit    <= 1'b0;
            mpie_bit   <= 1'b0;
            mie        <= 8'd0;
            mtvec_base <= 30'd0;
            mtvec_mode <= 1'b0;
            mcycle     <= 64'd0;
            minstret   <= 64'd0;
            irq_meta   <= 8'd0;
            mip        <= 8'd0;
            frm        <= `RM_RNE;
            fflags     <= 5'd0;
            para       <= 1'b0;
        end else begin
            irq_meta <= irq_vect;
            mip      <= irq_meta;

            if (core_enable) mcycle   <= mcycle + 64'd1;
            if (commit)      minstret <= minstret + 64'd1;

            if (trap_now) begin                 // Entrar a la trampa
                mpie_bit <= mie_bit;
                mie_bit  <= 1'b0;
            end else if (commit & is_mret) begin
                mie_bit  <= mpie_bit;
                mpie_bit <= 1'b1;
            end

            if (commit & fp_valid) fflags <= fflags | fp_flags;

            if (we) case (addr)
                `CSR_FFLAGS:    if (FPU != 0) fflags <= next[4:0];
                `CSR_FRM:       if (FPU != 0) frm    <= next[2:0];
                `CSR_FCSR:      if (FPU != 0) {frm, fflags} <= next[7:0];
                `CSR_MSTATUS:   {mpie_bit, mie_bit} <= {next[7], next[3]};
                `CSR_MIE:       mie <= next[23:16];
                `CSR_MTVEC: begin
                    // Con una entrada por interrupción, la base es múltiplo de 128
                    mtvec_base <= next[0] ? {next[31:7], 5'd0} : next[31:2];
                    mtvec_mode <= next[0];
                end
                `CSR_TDATA1:    para <= next[6] & next[2];        // En modo máquina, al ejecutar
                `CSR_MCYCLE:    mcycle   <= {mcycle[63:32], next};
                `CSR_MCYCLEH:   mcycle   <= {next, mcycle[31:0]};
                `CSR_MINSTRET:  minstret <= {minstret[63:32], next};
                `CSR_MINSTRETH: minstret <= {next, minstret[31:0]};
                default: ;
            endcase
        end
    end

    // Estos no necesitan reset: nadie los lee antes de una trampa o de escribirlos
    always @(posedge clk) begin
        if (trap_now) begin
            mepc       <= pc;
            cause_irq  <= trap_irq;
            cause_code <= cause;
            mtval      <= tval;
        end else if (we) case (addr)
            `CSR_MSCRATCH: mscratch <= next;
            `CSR_MEPC:     mepc     <= next[31:2];
            `CSR_MCAUSE:   {cause_irq, cause_code} <= {next[31], next[4:0]};
            `CSR_MTVAL:    mtval    <= next;
            `CSR_TDATA2:   punto    <= next[31:2];
            default: ;
        endcase
    end

    assign paro = para & mie_bit & (pc == punto);

    // ---- Interrupciones: gana la de número más bajo
    wire [7:0] pending = mip & mie;
    assign irq_wake = |pending;
    assign irq_take = irq_wake & mie_bit;
    integer k;
    always @(*) begin
        irq_num = 3'd0;
        for (k = 7; k >= 0; k = k - 1)
            if (pending[k]) irq_num = k[2:0];
    end
endmodule
