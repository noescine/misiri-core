// -----------------------------------------------------------------------------
// modelo_nucleo: lo que debe hacer misiri_top en cada ciclo, escrito a partir del manual
// de RISC-V y no del RTL.
//
// Reconoce las instrucciones con las máscaras oficiales (bits fijos de cada una), no
// campo por campo como decode. Lo que no está en la tabla es ilegal.
// -----------------------------------------------------------------------------
`ifndef MODELO_NUCLEO_SVH
`define MODELO_NUCLEO_SVH
`include "modelo_fp.svh"
package modelo_nucleo;
    import modelo_fp::*;

    localparam int TOTAL = 78, PRIMERA_FP = 56;
    localparam bit [31:0] R = 32'hfe00707f, I = 32'h0000707f, U = 32'h0000007f, EXACTA = 32'hffffffff,
                          F2 = 32'hfe00007f, F1 = 32'hfff0007f, F4 = 32'h0600007f;
    typedef struct { string nombre; bit [31:0] fija; bit [31:0] mascara; int ciclos; } instr_t;
    const instr_t TABLA [0:TOTAL-1] = '{
        '{"LUI",    32'h00000037, U, 1}, '{"AUIPC",  32'h00000017, U, 1}, '{"JAL",    32'h0000006f, U, 1},
        '{"JALR",   32'h00000067, I, 1}, '{"BEQ",    32'h00000063, I, 1}, '{"BNE",    32'h00001063, I, 1},
        '{"BLT",    32'h00004063, I, 1}, '{"BGE",    32'h00005063, I, 1}, '{"BLTU",   32'h00006063, I, 1},
        '{"BGEU",   32'h00007063, I, 1}, '{"LB",     32'h00000003, I, 1}, '{"LH",     32'h00001003, I, 1},
        '{"LW",     32'h00002003, I, 1}, '{"LBU",    32'h00004003, I, 1}, '{"LHU",    32'h00005003, I, 1},
        '{"SB",     32'h00000023, I, 1}, '{"SH",     32'h00001023, I, 1}, '{"SW",     32'h00002023, I, 1},
        '{"ADDI",   32'h00000013, I, 1}, '{"SLTI",   32'h00002013, I, 1}, '{"SLTIU",  32'h00003013, I, 1},
        '{"XORI",   32'h00004013, I, 1}, '{"ORI",    32'h00006013, I, 1}, '{"ANDI",   32'h00007013, I, 1},
        '{"SLLI",   32'h00001013, R, 1}, '{"SRLI",   32'h00005013, R, 1}, '{"SRAI",   32'h40005013, R, 1},
        '{"ADD",    32'h00000033, R, 1}, '{"SUB",    32'h40000033, R, 1}, '{"SLL",    32'h00001033, R, 1},
        '{"SLT",    32'h00002033, R, 1}, '{"SLTU",   32'h00003033, R, 1}, '{"XOR",    32'h00004033, R, 1},
        '{"SRL",    32'h00005033, R, 1}, '{"SRA",    32'h40005033, R, 1}, '{"OR",     32'h00006033, R, 1},
        '{"AND",    32'h00007033, R, 1}, '{"FENCE",  32'h0000000f, I, 1}, '{"ECALL",  32'h00000073, EXACTA, 1},
        '{"EBREAK", 32'h00100073, EXACTA, 1}, '{"MRET", 32'h30200073, EXACTA, 1}, '{"WFI", 32'h10500073, EXACTA, 1},
        '{"CSRRW",  32'h00001073, I, 1}, '{"CSRRS",  32'h00002073, I, 1}, '{"CSRRC",  32'h00003073, I, 1},
        '{"CSRRWI", 32'h00005073, I, 1}, '{"CSRRSI", 32'h00006073, I, 1}, '{"CSRRCI", 32'h00007073, I, 1},
        '{"MUL",    32'h02000033, R, 1}, '{"MULH",   32'h02001033, R, 1}, '{"MULHSU", 32'h02002033, R, 1},
        '{"MULHU",  32'h02003033, R, 1}, '{"DIV",    32'h02004033, R, 6}, '{"DIVU",   32'h02005033, R, 6},
        '{"REM",    32'h02006033, R, 6}, '{"REMU",   32'h02007033, R, 6},
        '{"FMADD.S",   32'h00000043, F4, 2}, '{"FMSUB.S",   32'h00000047, F4, 2}, '{"FNMSUB.S",  32'h0000004b, F4, 2},
        '{"FNMADD.S",  32'h0000004f, F4, 2}, '{"FADD.S",    32'h00000053, F2, 2}, '{"FSUB.S",    32'h08000053, F2, 2},
        '{"FMUL.S",    32'h10000053, F2, 2}, '{"FDIV.S",    32'h18000053, F2, 6}, '{"FSQRT.S",   32'h58000053, F1, 6},
        '{"FCVT.S.W",  32'hd0000053, F1, 2}, '{"FCVT.S.WU", 32'hd0100053, F1, 2}, '{"FCVT.W.S",  32'hc0000053, F1, 1},
        '{"FCVT.WU.S", 32'hc0100053, F1, 1}, '{"FSGNJ.S",   32'h20000053, R, 1},  '{"FSGNJN.S",  32'h20001053, R, 1},
        '{"FSGNJX.S",  32'h20002053, R, 1},  '{"FMIN.S",    32'h28000053, R, 1},  '{"FMAX.S",    32'h28001053, R, 1},
        '{"FEQ.S",     32'ha0002053, R, 1},  '{"FLT.S",     32'ha0001053, R, 1},  '{"FLE.S",     32'ha0000053, R, 1},
        '{"FCLASS.S",  32'he0001053, 32'hfff0707f, 1} };

    class nucleo;
        bit        con_fpu = 1;
        bit [31:0] arranque = 0;
        // ---- Estado que ve el programa
        bit [31:0] x [0:31];
        bit [31:0] pc, mtvec, mscratch, mepc, mcause, mtval;
        bit        valido, mie_g, mpie_g;       // mstatus.MIE y MPIE
        bit [7:0]  mie, mip, irq_antes;
        bit [2:0]  frm;
        bit [4:0]  fflags;
        bit        para;                        // El punto de paro está puesto
        bit [31:0] punto;
        bit [63:0] mcycle, minstret;
        int        paso;                        // Ciclos que lleva la instrucción en curso
        // ---- Lo que debe verse en los pines en el ciclo que se acaba de calcular
        bit        i_req, d_req;
        bit [31:0] i_addr, d_addr, d_wdata;
        bit [3:0]  d_we;
        bit [7:0]  irq_ack;
        // ---- Qué pasó, para contar
        int        hecha, causa;                // Instrucción terminada y causa de la trampa, o -1
        bit        tomado;                      // El salto condicional se tomó
        bit        espera;                      // La memoria todavía no contesta
        bit        paro;                        // Llegó al punto de paro

        function void reiniciar();
            pc = arranque; valido = 0; mie_g = 0; mpie_g = 0; mie = 0; mip = 0; irq_antes = 0; mtvec = 0;
            frm = 0; fflags = 0; mcycle = 0; minstret = 0; paso = 0; para = 0;
        endfunction

        function int buscar(bit [31:0] instr);
            for (int k = 0; k < (con_fpu ? TOTAL : PRIMERA_FP); k++)
                if ((instr & TABLA[k].mascara) == TABLA[k].fija) begin
                    // Con los bits 14:12 libres, son el redondeo: 5 y 6 no existen, 7 es el de frm
                    if (k >= PRIMERA_FP && TABLA[k].mascara[14:12] == 0)
                        if (redondeo(instr) > 4) return -1;
                    return k;
                end
            return -1;
        endfunction
        function bit [2:0] redondeo(bit [31:0] instr);
            return instr[14:12] == 7 ? frm : instr[14:12];
        endfunction

        // Dirección que calcula instr, si es una carga o un almacenamiento
        function bit [31:0] direccion(bit [31:0] instr);
            int desp = instr[5] ? $signed({instr[31:25], instr[11:7]}) : $signed(instr[31:20]);
            return x[instr[19:15]] + desp;
        endfunction

        function bit [31:0] mstatus(); return 32'h1800 | (mpie_g << 7) | (mie_g << 3); endfunction

        function bit leer_csr(bit [11:0] n, output bit [31:0] v);
            v = 0;
            case (n)
                12'h001: begin v = fflags;        return con_fpu; end
                12'h002: begin v = frm;           return con_fpu; end
                12'h003: begin v = {frm, fflags}; return con_fpu; end
                12'h300: v = mstatus();
                12'h301: v = 32'h40001100;
                12'h304: v = mie << 16;
                12'h305: v = mtvec;
                12'h340: v = mscratch;
                12'h341: v = mepc;
                12'h342: v = mcause;
                12'h343: v = mtval;
                12'h344: v = mip << 16;
                12'h7a0: v = 0;                         // Hay un solo punto de paro
                12'h7a1: v = 32'h2000_0000 | (para ? 32'h44 : 0);
                12'h7a2: v = punto;
                12'hb00: v = mcycle[31:0];
                12'hb80: v = mcycle[63:32];
                12'hb02: v = minstret[31:0];
                12'hb82: v = minstret[63:32];
                12'h310, 12'h320, 12'hf11, 12'hf12, 12'hf13, 12'hf14, 12'hf15: ;
                default: return (n >= 12'hb03 && n <= 12'hb1f) || (n >= 12'hb83 && n <= 12'hb9f) ||
                                (n >= 12'h323 && n <= 12'h33f);
            endcase
            return 1;
        endfunction

        function void trampa(bit es_irq, int cual, bit [31:0] dato);
            mepc = pc; mcause = {es_irq, 31'(cual)}; mtval = dato;
            mpie_g = mie_g; mie_g = 0;
            pc = (mtvec & ~32'd3) + ((es_irq && mtvec[0]) ? 4 * cual : 0);
            paso = 0; causa = es_irq ? 32 + cual : cual;
            i_req = 1; i_addr = pc;
        endfunction

        // Avanza un ciclo. dato es lo que contesta el bus; dato_mal, que la dirección no existe.
        // i_listo y d_listo dicen si cada memoria ya contestó; si no, la instrucción espera
        function void ciclo(bit en, bit [31:0] instr, bit i_err, bit [31:0] dato, bit dato_mal, bit [7:0] irq,
                            bit i_listo = 1, bit d_listo = 1);
            int k = -1;
            bit [63:0] siguiente = mcycle + 1;
            i_req = 0; d_req = 0; d_we = 0; irq_ack = 0; hecha = -1; causa = -1; espera = 0; paro = 0;
            if (en && !valido) begin
                i_req = 1; i_addr = pc; valido = 1; mcycle = siguiente;
            end else if (en) begin
                paro = para && mie_g && pc == punto;     // Con las interrupciones apagadas no actúa
                if (i_listo && !i_err && !paro) k = buscar(instr);
                if (mie_g && (mip & mie) != 0 && !(k >= 0 && TABLA[k].nombre == "WFI")) begin
                    int n = 0;
                    while (!(mip[n] && mie[n])) n++;
                    irq_ack = 1 << n;
                    trampa(1, 16 + n, 0); paro = 0;
                end
                else if (!i_listo) begin espera = 1; paro = 0; end
                else if (paro) trampa(0, 3, pc);
                else if (i_err) trampa(0, 1, pc);
                else if (k < 0) trampa(0, 2, instr);
                else if (TABLA[k].nombre == "WFI" && (mip & mie) == 0) ;       // Sigue esperando
                else if (paso < TABLA[k].ciclos - 1) paso++;
                else ejecutar(k, instr, dato, dato_mal, d_listo, siguiente);
                mcycle = siguiente;
            end
            mip = irq_antes; irq_antes = irq;
        endfunction

        function void ejecutar(int k, bit [31:0] ins, bit [31:0] dato, bit dato_mal, bit d_listo,
                               ref bit [63:0] ciclos_sig);
            string     n = TABLA[k].nombre;
            bit [4:0]  rd = ins[11:7], rs1 = ins[19:15], rs2 = ins[24:20];
            bit [31:0] a = x[rs1], b = x[rs2], c = x[ins[31:27]], v = 0, sig = pc + 4, dir, viejo;
            int        imm_i = $signed(ins[31:20]), imm_s = $signed({ins[31:25], ins[11:7]});
            int        imm_b = $signed({ins[31], ins[7], ins[30:25], ins[11:8], 1'b0});
            int        imm_j = $signed({ins[31], ins[19:12], ins[20], ins[30:21], 1'b0});
            int        sa = a, sb = b, tam = 1;
            longint    la = sa, lb = sb;
            bit        escribe = 1, salta = 0, contar = 1;
            bit [2:0]  rm = redondeo(ins);
            fp_t       fp = 0;
            bit [31:0] na = a ^ 32'h8000_0000, nb = b ^ 32'h8000_0000, nc = c ^ 32'h8000_0000;
            case (n)
                "LUI":    v = ins & 32'hfffff000;
                "AUIPC":  v = pc + (ins & 32'hfffff000);
                "JAL":    begin v = pc + 4; sig = pc + imm_j; salta = 1; end
                "JALR":   begin v = pc + 4; sig = (a + imm_i) & ~32'd1; salta = 1; end
                "BEQ":    begin escribe = 0; salta = a == b;   end
                "BNE":    begin escribe = 0; salta = a != b;   end
                "BLT":    begin escribe = 0; salta = sa < sb;  end
                "BGE":    begin escribe = 0; salta = sa >= sb; end
                "BLTU":   begin escribe = 0; salta = a < b;    end
                "BGEU":   begin escribe = 0; salta = a >= b;   end
                "LB", "LH", "LW", "LBU", "LHU", "SB", "SH", "SW": begin
                    escribe = n[0] == "L";
                    dir = a + (escribe ? imm_i : imm_s);
                    tam = n[1] == "B" ? 1 : n[1] == "H" ? 2 : 4;
                    if (dir % tam != 0) begin trampa(0, escribe ? 4 : 6, dir); return; end
                    d_req = 1; d_addr = dir & ~32'd3;
                    if (!escribe) for (int j = 0; j < tam; j++) begin
                        d_we[dir[1:0] + j] = 1;
                        d_wdata[8*(dir[1:0] + j) +: 8] = b[8*j +: 8];
                    end
                    if (!d_listo) begin espera = 1; return; end
                    if (dato_mal) begin trampa(0, escribe ? 5 : 7, dir); return; end
                    for (int j = 0; j < tam; j++) v[8*j +: 8] = dato[8*(dir[1:0] + j) +: 8];
                    if (n == "LB") v = $signed(v[7:0]);
                    if (n == "LH") v = $signed(v[15:0]);
                end
                "ADDI":   v = a + imm_i;
                "SLTI":   v = sa < imm_i;
                "SLTIU":  v = a < $unsigned(imm_i);
                "XORI":   v = a ^ imm_i;
                "ORI":    v = a | imm_i;
                "ANDI":   v = a & imm_i;
                "SLLI":   v = a << rs2;
                "SRLI":   v = a >> rs2;
                "SRAI":   v = sa >>> rs2;
                "ADD":    v = a + b;
                "SUB":    v = a - b;
                "SLL":    v = a << (b % 32);
                "SLT":    v = sa < sb;
                "SLTU":   v = a < b;
                "XOR":    v = a ^ b;
                "SRL":    v = a >> (b % 32);
                "SRA":    v = sa >>> (b % 32);
                "OR":     v = a | b;
                "AND":    v = a & b;
                "FENCE", "WFI": escribe = 0;
                "ECALL":  begin trampa(0, 11, 0);  return; end
                "EBREAK": begin trampa(0, 3, pc);  return; end
                "MRET":   begin escribe = 0; sig = mepc; mie_g = mpie_g; mpie_g = 1; end
                "CSRRW", "CSRRS", "CSRRC", "CSRRWI", "CSRRSI", "CSRRCI": begin
                    bit con_imm  = n.len() == 6;
                    bit [31:0] op = con_imm ? rs1 : a;
                    bit modifica = n[4] == "W" || rs1 != 0;
                    if (!leer_csr(ins[31:20], viejo) || (modifica && ins[31:30] == 3)) begin
                        trampa(0, 2, ins); return;
                    end
                    v = viejo;
                    if (modifica) begin
                        bit [31:0] w = n[4] == "W" ? op : n[4] == "S" ? viejo | op : viejo & ~op;
                        case (ins[31:20])
                            12'h001: fflags = w;
                            12'h002: frm = w;
                            12'h003: {frm, fflags} = w[7:0];
                            12'h300: begin mie_g = w[3]; mpie_g = w[7]; end
                            12'h304: mie = w >> 16;
                            12'h305: mtvec = w[0] ? (w & ~32'h7f) | 1 : w & ~32'd3;
                            12'h340: mscratch = w;
                            12'h341: mepc = w & ~32'd3;
                            12'h342: mcause = w & 32'h8000_001f;
                            12'h343: mtval = w;
                            12'h7a1: para = w[2] && w[6];
                            12'h7a2: punto = w & ~32'd3;
                            // Escribir un contador sustituye su incremento de ese ciclo
                            12'hb00: ciclos_sig = {mcycle[63:32], w};
                            12'hb80: ciclos_sig = {w, mcycle[31:0]};
                            12'hb02: begin minstret[31:0]  = w; contar = 0; end
                            12'hb82: begin minstret[63:32] = w; contar = 0; end
                        endcase
                    end
                end
                "MUL":    v = a * b;
                "MULH":   v = (la * lb) >>> 32;
                "MULHSU": v = (la * longint'({32'd0, b})) >>> 32;
                "MULHU":  v = ({32'd0, a} * {32'd0, b}) >> 32;
                // Con if y no con ?: porque mezclar un operando sin signo quita el signo a todos
                "DIV":    if (b == 0) v = -1; else if (sb == -1) v = -a; else v = sa / sb;
                "REM":    if (b == 0) v = a;  else if (sb == -1) v = 0;  else v = sa % sb;
                "DIVU":   if (b == 0) v = -1; else v = a / b;
                "REMU":   if (b == 0) v = a;  else v = a % b;
                "FMADD.S":   fp = mul_sumar(a, b, c, rm);
                "FMSUB.S":   fp = mul_sumar(a, b, nc, rm);
                "FNMSUB.S":  fp = mul_sumar(na, b, c, rm);
                "FNMADD.S":  fp = mul_sumar(na, b, nc, rm);
                "FADD.S":    fp = mul_sumar(a, 32'h3f80_0000, b, rm);
                "FSUB.S":    fp = mul_sumar(a, 32'h3f80_0000, nb, rm);
                "FMUL.S":    fp = multiplicar(a, b, rm);
                "FDIV.S":    fp = dividir(a, b, rm);
                "FSQRT.S":   fp = raiz(a, rm);
                "FCVT.S.W":  fp = de_entero(a, 1, rm);
                "FCVT.S.WU": fp = de_entero(a, 0, rm);
                "FCVT.W.S":  fp = a_entero(a, 1, rm);
                "FCVT.WU.S": fp = a_entero(a, 0, rm);
                "FSGNJ.S":   fp.valor = {b[31], a[30:0]};
                "FSGNJN.S":  fp.valor = {~b[31], a[30:0]};
                "FSGNJX.S":  fp.valor = {a[31] ^ b[31], a[30:0]};
                "FMIN.S":    fp = extremo(a, b, 0);
                "FMAX.S":    fp = extremo(a, b, 1);
                "FCLASS.S":  fp.valor = clase(a);
                default:     fp = comparar(a, b, n);          // FEQ.S, FLT.S, FLE.S
            endcase
            tomado = salta;
            if (n[0] == "B" && salta) sig = pc + imm_b;
            if (salta && sig % 4 != 0) begin trampa(0, 0, sig); return; end
            if (k >= PRIMERA_FP) begin v = fp.valor; fflags |= fp.flags; end
            if (escribe && rd != 0) x[rd] = v;
            if (contar) minstret++;
            pc = sig; paso = 0; hecha = k;
            i_req = 1; i_addr = pc;
        endfunction
    endclass
endpackage
`endif
