# partes.py: de qué parte del chip es cada compuerta y, si es del núcleo, de qué sección.
# Las que manejan una señal con nombre, por ese nombre; las que la síntesis dejó sin nombre, por lo que leen y a quién alimentan.
import sys, re, collections, threading
SALE = {'X', 'Y', 'Q', 'Z', 'L_HI', 'L_LO', 'p2c', 'Q_N'}; NUCLEO = 'u_completo.u_soc.u_core.'
PARTES = [('flotante', ('u_completo.u_soc.u_core.g_fpu', 'u_completo.u_soc.u_core.u_fpu')), ('nucleo', ('u_completo.u_soc',)), ('gpu', ('u_completo.con_gpu',)), ('imagen', ('u_completo.u_grafico', 'u_completo.u_video', 'imagen', 'tono')),
          ('terminal', ('u_completo.u_pantalla',)), ('sdram', ('u_sdram',)), ('perifericos', ('u_completo.u_perifericos',)), ('consola', ('u_completo.u_uart', 'u_completo.u_usb', 'u_completo.u_cargador', 'u_completo.u_arranque')), ('reloj', ('clkbuf', 'clkload', 'delaybuf')), ('patas', ('?',))]
SECCIONES = [('pc', ('pc[', 'pc_plus', 'target', 'u_pc_', 'u_branch', 'pc_next')), ('decodificador', ('u_decode', 'imm[', 'u_sequencer', 'alu_op', 'fp_op', 'fp_rm', 'csr_op', 'last')), ('registros', ('u_regfile', 'g_fpu.u_fpu.a[', 'g_fpu.u_fpu.b[', 'early', 'fp_out')),
             ('sumadora', ('u_alu', 'lt', 'ltu', 'eq')), ('multiplicador', ('u_multiplier',)), ('divisor', ('u_divider', 'fp_quotient')), ('flotante', ('g_fpu',)), ('memoria', ('addr[', 'u_agu', 'u_lsu', 'mem_', 'misaligned')), ('control', ('',))]
def quien(tabla, n): return next((p for p, l in tabla if n.startswith(l)), None)
def sale(p): return p in SALE or 'DOUT' in p
def por_vecinos(de, falta, lee, vueltas):                # A las que faltan, lo que son la mayoría de las que alimentan
    for _ in range(vueltas):
        queda = []
        for n, s in falta:
            v = collections.Counter(de[m] for m in lee[s] if m in de)
            if v: de[n] = v.most_common(1)[0][0]
            else: queda.append((n, s))
        if len(queda) == len(falta): break
        falta = queda
def partes_del_chip(k):
    NP = [p for p, _ in PARTES]; de = {}; lee = collections.defaultdict(list); falta = []
    for n, (t, pines) in k.items():
        s = next((s for p, s in pines if p in SALE), None); q = 'patas' if 'IOPad' in t or 'Corner' in t or 'Filler' in t else quien(PARTES, n if t.startswith('RM_') or n.startswith(('clkbuf', 'clkload', 'delaybuf')) else s or '-')
        for p, x in pines:
            if not sale(p): lee[x].append(n)
        if q: de[n] = q
        elif s: falta.append((n, s))
    por_vecinos(de, falta, lee, 60); return {n: NP.index(q) for n, q in de.items()}, NP
def por_nombre(s):
    if s.startswith(NUCLEO): return quien(SECCIONES, s[len(NUCLEO):])
    if s.startswith('u_completo.u_soc.i_'): return 'memoria'
    if s.startswith('u_completo.u_soc.'): return 'memoria' if '.d_' in s or 'u_memory' in s else 'control'
    return None if re.match(r'_\d+_$|net\d+$|clknet|_', s) else 'otras'
def secciones(k):
    da = {}; lee = collections.defaultdict(list); entra = {}
    for n, (t, pines) in k.items():
        entra[n] = [s for p, s in pines if not sale(p)]
        for p, s in pines:
            if sale(p): da[s] = n
            else: lee[s].append(n)
    ff = {n for n, (t, _) in k.items() if '_df' in t or '_dlh' in t or t.startswith('RM_')}
    corto = lambda s: ('alu.' if 'u_alu.' in s else '') + re.sub(r'\[?\d+\]?', '', s.split('.')[-1]); memo = {}; alla = {}
    def fuente(s):                                       # De qué bits de los registros depende una red, y de qué señales con nombre
        if s in memo: return memo[s]
        memo[s] = (0, frozenset()); n = da.get(s); m = re.search(r'u_regfile\.regs\[\d+\]\[(\d+)\]$', s)
        if m: r = (1 << int(m[1]), frozenset())
        elif n is None: r = (0, frozenset(['?']))
        elif 'u_soc.i_rdata' in s: r = (0, frozenset(['I']))
        elif n in ff: r = (0, frozenset(['f:' + corto(s)]))
        else:
            b = 0; q = set()
            for e in entra[n]: x, y = fuente(e); b |= x; q |= y
            r = (b, frozenset([corto(s)] if '.' in s else q))
        memo[s] = r; return r
    def llega(s):                                        # Y a dónde llega: la primera señal con nombre o el primer registro
        if s in alla: return alla[s]
        alla[s] = frozenset(); r = set()
        for m in lee[s]:
            o = next((x for p, x in k[m][1] if sale(p)), None)
            if m in ff: r.add('regs' if o and 'u_regfile.regs' in o else 'ff')
            elif o is None: r.add('pata')
            elif '.' in o: r.add(corto(o))
            else: r |= llega(o)
        alla[s] = frozenset(r); return alla[s]
    OPERANDOS = {'a', 'b', 'dato', 'a_signed', 'b_signed', 'I', '?'}; de = {}; falta = []
    for n, (t, pines) in k.items():
        s = next((s for p, s in pines if sale(p)), None)
        if s is None or 'fill' in t or 'decap' in t: continue
        q = por_nombre(n if t.startswith('RM_') or 'IOPad' in t else s)
        if 'a_signed' in s or 'b_signed' in s: q = 'multiplicador'
        b, y = fuente(s); d = llega(s); u = bin(b).count('1')
        if q is None and not u and 'I' in y and y <= {'I', '?'}: q = 'decodificador'
        if q is None and u == 1 and y <= {'I', '?'}: q = 'registros'                              # Un mismo bit de muchos registros: escoge cuál se lee
        if q is None and u > 1 and y <= OPERANDOS and d <= {'regs', 'a_signed', 'b_signed'}: q = 'multiplicador'
        if q is None and d == {'regs'} and any(e.startswith('alu') for e in y) and len(y) < 16: q = 'sumadora'
        if q is None and d == {'regs'}: q = 'registros'                                           # Lo último antes de guardar: escoge cuál resultado
        if q: de[n] = q
        else: falta.append((n, s))
    por_vecinos(de, falta, lee, 80)
    for _ in range(6):                                   # Las líneas que nada más escogen registro son de los registros
        for n in [n for n, q in de.items() if q == 'decodificador']:
            v = [de.get(m) for m in lee.get(next((s for p, s in k[n][1] if p in SALE), None), ())]
            if v and v.count('registros') == len(v): de[n] = 'registros'
    return de
def secciones_del_nucleo(k):
    NS = [p for p, _ in SECCIONES] + ['otras']; r = []; sys.setrecursionlimit(200000); threading.stack_size(200 << 20)
    h = threading.Thread(target=lambda: r.append(secciones(k))); h.start(); h.join(); return {n: NS.index(q) for n, q in r[0].items()}, NS
