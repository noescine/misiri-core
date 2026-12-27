// -----------------------------------------------------------------------------
// comparar.svh: compara un misiri_top con su modelo, ciclo a ciclo.
//
// Se incluye dentro de un testbench que ya tiene: la macro NUCLEO con la ruta al
// misiri_top, el modelo m y la función contexto(), que describe qué se estaba ejecutando.
// -----------------------------------------------------------------------------
int    errores = 0;
string primero;                                      // El primer fallo, con su contexto

task automatic igual(string que, logic [63:0] real_, bit [63:0] bien);
    if (real_ !== bien) begin
        errores++;
        if (primero == "") primero = $sformatf("%s: %s = %0h, debe ser %0h", contexto(), que, real_, bien);
    end
endtask

// Lo que sale por los buses, antes del flanco
task automatic comparar_pines();
    bit [31:0] mascara = {{8{m.d_we[3]}}, {8{m.d_we[2]}}, {8{m.d_we[1]}}, {8{m.d_we[0]}}};
    igual("i_req", `NUCLEO.i_req, m.i_req);
    if (m.i_req) igual("i_addr", {`NUCLEO.i_addr, 2'b00}, m.i_addr);
    igual("d_req", `NUCLEO.d_req, m.d_req);
    igual("d_we", `NUCLEO.d_we, m.d_we);
    if (m.d_req) igual("d_addr", {`NUCLEO.d_addr, 2'b00}, m.d_addr);
    if (m.d_we != 0) igual("d_wdata", `NUCLEO.d_wdata & mascara, m.d_wdata & mascara);
    igual("irq_ack", `NUCLEO.irq_ack, m.irq_ack);
endtask

// PC, registros y CSR, después del flanco. Si algo difiere, el modelo sigue desde ahí
task automatic comparar_estado();
    int antes = errores;
    igual("pc", {`NUCLEO.u_pc_reg.pc, 2'b00}, m.pc);
    igual("valid", `NUCLEO.u_pc_reg.valid, m.valido);
    for (int j = 1; j < 32; j++) if (`NUCLEO.u_regfile.regs[j] !== m.x[j])
        igual($sformatf("x%0d", j), `NUCLEO.u_regfile.regs[j], m.x[j]);
    igual("mstatus", {`NUCLEO.u_csr_file.mpie_bit, `NUCLEO.u_csr_file.mie_bit}, {m.mpie_g, m.mie_g});
    igual("mie",      `NUCLEO.u_csr_file.mie,      m.mie);
    igual("mip",      `NUCLEO.u_csr_file.mip,      m.mip);
    igual("mtvec",   {`NUCLEO.u_csr_file.mtvec_base, 1'b0, `NUCLEO.u_csr_file.mtvec_mode}, m.mtvec);
    igual("mscratch", `NUCLEO.u_csr_file.mscratch, m.mscratch);
    igual("mepc",    {`NUCLEO.u_csr_file.mepc, 2'b00}, m.mepc);
    igual("mcause",  {`NUCLEO.u_csr_file.cause_irq, 26'd0, `NUCLEO.u_csr_file.cause_code}, m.mcause);
    igual("mtval",    `NUCLEO.u_csr_file.mtval,    m.mtval);
    igual("tdata1",   `NUCLEO.u_csr_file.para,     m.para);
    if (m.para) igual("tdata2", {`NUCLEO.u_csr_file.punto, 2'b00}, m.punto);
    igual("mcycle",   `NUCLEO.u_csr_file.mcycle,   m.mcycle);
    igual("minstret", `NUCLEO.u_csr_file.minstret, m.minstret);
    igual("fcsr",    {`NUCLEO.u_csr_file.frm, `NUCLEO.u_csr_file.fflags}, {m.frm, m.fflags});
    if (errores != antes) begin
        m.pc = {`NUCLEO.u_pc_reg.pc, 2'b00};
        m.valido = `NUCLEO.u_pc_reg.valid;        m.paso = `NUCLEO.u_sequencer.step;
        for (int j = 1; j < 32; j++) m.x[j] = `NUCLEO.u_regfile.regs[j];
        {m.mpie_g, m.mie_g} = {`NUCLEO.u_csr_file.mpie_bit, `NUCLEO.u_csr_file.mie_bit};
        m.mie = `NUCLEO.u_csr_file.mie;           m.mip = `NUCLEO.u_csr_file.mip;
        m.mtvec = {`NUCLEO.u_csr_file.mtvec_base, 1'b0, `NUCLEO.u_csr_file.mtvec_mode};
        m.mepc = {`NUCLEO.u_csr_file.mepc, 2'b00};
        m.mscratch = `NUCLEO.u_csr_file.mscratch; m.mtval = `NUCLEO.u_csr_file.mtval;
        m.mcause = {`NUCLEO.u_csr_file.cause_irq, 26'd0, `NUCLEO.u_csr_file.cause_code};
        m.para = `NUCLEO.u_csr_file.para;         m.punto = {`NUCLEO.u_csr_file.punto, 2'b00};
        m.mcycle = `NUCLEO.u_csr_file.mcycle;     m.minstret = `NUCLEO.u_csr_file.minstret;
        m.frm = `NUCLEO.u_csr_file.frm;           m.fflags = `NUCLEO.u_csr_file.fflags;
    end
endtask

task automatic comprobar(string que, bit bien);
    $display("%s  %s", bien ? "ok   " : "FALLA", que);
    if (!bien) errores++;
endtask
`undef NUCLEO
