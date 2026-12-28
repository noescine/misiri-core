# empacar.py: junta en un solo archivo lo que el explorador enseña, desde lo que dejan LibreLane y chip.yml:
#   python empacar.py chip.gds.gz chip.def chip.spef celdas.lib salida.dat techo.lef celdas.lef patas.lef memoria.lef...
# Necesita klayout (pip install klayout). Todo va en nanómetros. Tarda unos cinco minutos.
import sys, re, zlib, struct, array, collections, time
import klayout.db as db
from partes import partes_del_chip, secciones_del_nucleo
gds, dfe, spef, lib, salida = sys.argv[1:6]; lefs = sys.argv[6:]; T0 = time.time()
def dice(*a): print('%5.0f s ' % (time.time() - T0), *a, flush=True)
partes_dat = []
def numeros(nombre, v):                                  # Diferencias, en zigzag y por planos de bytes: así se comprimen mejor
    p = 0; z = array.array('I', bytes(4 * len(v)))
    for i, x in enumerate(v): d = x - p; p = x; z[i] = ((d << 1) ^ (d >> 31)) & 0xFFFFFFFF
    b = z.tobytes(); partes_dat.append((nombre, 0, len(v), b''.join(b[k::4] for k in range(4))))
def chicos(nombre, v): partes_dat.append((nombre, 1, len(v), bytes(v)))
def textos(nombre, v): t = '\n'.join(v).encode(); partes_dat.append((nombre, 2, len(t), t))

# ---- Las capas, de abajo a arriba: dónde están en el GDS
CAPAS = [('pozo', 31), ('activ', 1), ('activ_p', None), ('poly', 5), ('cont', 6), ('m1', 8), ('v1', 19), ('m2', 10), ('v2', 29), ('m3', 30), ('v3', 49), ('m4', 50), ('v4', 66), ('m5', 67), ('tv1', 125), ('tm1', 126), ('tv2', 133), ('tm2', 134)]
CI = {n: i for i, (n, _) in enumerate(CAPAS)}; METAL = {'Metal%d' % i: CI['m%d' % i] for i in range(1, 6)}; METAL.update(TopMetal1=CI['tm1'], TopMetal2=CI['tm2'])

# ---- Tamaños y anchos, del LEF
tam = {}; ancho = {}; alto = {}
for f in lefs:
    s = open(f, errors='replace').read()
    for m in re.finditer(r'MACRO (\S+)\s.*?SIZE\s+([\d.]+)\s+BY\s+([\d.]+)', s, re.S): tam[m[1]] = (round(float(m[2]) * 1000), round(float(m[3]) * 1000))
    for m in re.finditer(r'^LAYER (\S+)(.*?)^END \1', s, re.S | re.M):
        if m[1] in METAL:
            w = re.search(r'^\s*WIDTH\s+([\d.]+)\s*;', m[2], re.M); h = re.search(r'HEIGHT\s+([\d.]+)', m[2]); g = re.search(r'THICKNESS\s+([\d.]+)', m[2])
            if w and h: ancho[m[1]] = round(float(w[1]) * 1000); alto[m[1]] = (round(float(h[1]) * 1000), round(float(g[1]) * 1000))
dice(len(tam), 'tamaños', ancho, alto)

# ---- El DEF: compuertas, redes, cables y corriente
ORI = {'N': 0, 'W': 1, 'S': 2, 'E': 3, 'FN': 4, 'FE': 5, 'FS': 6, 'FW': 7}      # Los de 4 en adelante, en espejo sobre el eje vertical antes de girar
def origen(t, x, y, o):                                  # Dónde cae el (0, 0) de la celda
    W, H = tam[t]; return {'N': (x, y), 'S': (x + W, y + H), 'FN': (x + W, y), 'FS': (x, y + H), 'W': (x + H, y), 'E': (x, y + W), 'FW': (x, y), 'FE': (x + H, y + W)}[o]
celdas = []; k = {}; redes = []; cable = []; parche = []; via = []; tira = []; sube = []; donde = ''; buf = []; limpio = lambda s: s.replace('\\', '')
def puntos(l):                                           # Las coordenadas de un renglón, con el * resuelto
    r = []; x = y = 0
    for a, b, e in re.findall(r'\(\s*(-?\d+|\*)\s+(-?\d+|\*)\s*(-?\d+)?\s*\)', l): x = x if a == '*' else int(a); y = y if b == '*' else int(b); r.append((x, y, int(e) if e else None))
    return r
def ruta(l, red, especial):
    m = re.search(r'(?:ROUTED|NEW) (\S+) (?:TAPER )?(\d+)?', l); c = m[1]; ini = l.index('(', m.end(1)); w = int(m[2]) if especial else ancho[c]
    r = re.search(r'RECT \(\s*(-?\d+) (-?\d+) (-?\d+) (-?\d+)', l); q = puntos(l[ini:r.start()] if r else l[ini:])
    if r: a, b, d, e = map(int, r.groups()); x, y, _ = q[0]; parche.append((red, METAL[c], x + a, y + b, x + d, y + e))
    v = re.search(r'\)\s+([A-Za-z]\w+)\s*;?\s*$', l)
    if len(q) == 2:
        (x, y, e), (X, Y, E) = q
        if especial: h = w // 2; tira.append((red, METAL[c]) + ((min(x, X), y - h, max(x, X), y + h) if y == Y else (x - h, min(y, Y), x + h, max(y, Y))))
        else:
            h = w // 2; s = (X > x) - (X < x), (Y > y) - (Y < y); e = h if e is None else e; E = h if E is None else E
            cable.append((red, METAL[c], x - s[0] * e, y - s[1] * e, X + s[0] * E, Y + s[1] * E))
    if v and v[1] != 'RECT': (sube if especial else via).append((red, v[1], q[-1][0], q[-1][1]))
for l in open(dfe, errors='replace'):
    if l[0] != ' ':
        p = l.split()
        if p and p[0] == 'DIEAREA': dado = int(p[6]), int(p[7])
        donde = p[0] if p and p[0] in ('COMPONENTS', 'NETS', 'SPECIALNETS') else '' if p and p[0] == 'END' else donde; continue
    if donde == 'COMPONENTS':
        m = re.match(r'\s*-\s+(\S+)\s+(\S+).*?(?:PLACED|FIXED)\s*\(\s*(-?\d+)\s+(-?\d+)\s*\)\s*(\w+)', l)
        if m: n = limpio(m[1]); celdas.append((n, m[2]) + origen(m[2], int(m[3]), int(m[4]), m[5]) + (ORI[m[5]],)); k[n] = (m[2], [])
        else: assert l.strip().startswith('+') or not l.strip(), l
    elif donde in ('NETS', 'SPECIALNETS'):
        esp = donde == 'SPECIALNETS'; m = re.match(r'\s*-\s+(\S+)', l)
        if m:
            red = limpio(m[1])
            if not esp: redes.append(red)
        if 'ROUTED' in l or ' NEW ' in l: ruta(l, red, esp)
        elif not esp and '(' in l:
            for i, p in re.findall(r'\(\s*(\S+)\s+(\S+)\s*\)', l.split('+')[0]):
                if limpio(i) in k: k[limpio(i)][1].append((limpio(p), red))
dice('DEF:', len(celdas), 'celdas', len(redes), 'redes', len(cable), 'cables', len(parche), 'parches', len(via), 'vías;', len(tira), 'tiras y', len(sube), 'vías de corriente; dado', dado)

# ---- De qué parte del chip es cada compuerta y, en el núcleo, de qué sección
parte, NP = partes_del_chip(k); secc, NS = secciones_del_nucleo(k); dice('partes', collections.Counter(NP[v] for v in parte.values()), collections.Counter(NS[v] for v in secc.values()))

# ---- El GDS: las figuras de cada celda, una vez, y dónde va cada pedazo de las memorias
g = db.Layout(); g.read(gds); top = g.top_cell(); indice = {n: g.find_layer(c, 0) for n, c in CAPAS if c}; PSD = g.find_layer(14, 0)
def cubre(p):                                            # Un polígono, en rectángulos encimados, los menos que se pueda: entre dos vecinos no queda raya
    if p.is_box(): b = p.bbox(); return [(b.left, b.bottom, b.right, b.top)]
    if not p.is_rectilinear():                           # Lo inclinado, en escalones
        b = p.bbox(); n = max(1, min(64, b.height() // 500)); R = []
        for j in range(n): R += [(q.left, q.bottom, q.right, q.top) for q in (t.bbox() for t in (db.Region(p) & db.Region(db.Box(b.left, b.bottom + b.height() * j // n, b.right, b.bottom + b.height() * (j + 1) // n))).each())]
        return R
    R = [(b.left, b.bottom, b.right, b.top) for b in (q.bbox() for q in p.decompose_trapezoids(db.Polygon.TD_htrapezoids))]
    xs = sorted({v for q in R for v in (q[0], q[2])}); ys = sorted({v for q in R for v in (q[1], q[3])}); n, m = len(xs) - 1, len(ys) - 1
    if n * m > 1500: return R
    px = {v: i for i, v in enumerate(xs)}; py = {v: i for i, v in enumerate(ys)}; lleno = [[False] * n for _ in range(m)]; grande = []
    for a, b, c, d in R:
        for j in range(py[b], py[d]):
            for i in range(px[a], px[c]): lleno[j][i] = True
    for i in range(n):
        va = [True] * m
        for q in range(i, n):                            # Los que ya no pueden crecer
            va = [va[j] and lleno[j][q] for j in range(m)]; j = 0
            if not any(va): break
            while j < m:
                if not va[j]: j += 1; continue
                e = j
                while e < m and va[e]: e += 1
                if not (i and all(lleno[t][i - 1] for t in range(j, e))) and not (q + 1 < n and all(lleno[t][q + 1] for t in range(j, e))): grande.append((i, j, q, e - 1))
                j = e
    def tiene(q): i, j, u, e = q; return {(a, b, 0) for a in range(i, u + 1) for b in range(j, e + 1)} | {(a, b, 1) for a in range(i, u) for b in range(j, e + 1)} | {(a, b, 2) for a in range(i, u + 1) for b in range(j, e)}
    S = {q: tiene(q) for q in grande}; falta = set().union(*S.values()); r = []
    while falta: q = max(S, key=lambda t: (len(S[t] & falta), t)); r.append(q); falta -= S[q]
    return [(xs[i], ys[j], xs[u + 1], ys[e + 1]) for i, j, u, e in r]
uni = {}; unidades = []; figuras = []
def unidad(nombre, saca):                                # saca(índice de capa): la región
    if nombre in uni: return uni[nombre]
    f = []; psd = saca(PSD); 
    for n, c in CAPAS:
        R = saca(indice['activ' if n == 'activ_p' else n])
        if n == 'activ': R = R - psd
        if n == 'activ_p': R = R & psd
        for p in R.merged().each(): f += [(CI[n],) + q for q in sorted(set(cubre(p)))]
    uni[nombre] = len(unidades) if f else -1
    if f: unidades.append(nombre); figuras.append(f)
    return uni[nombre]
def completa(c): return lambda i: db.Region(c.begin_shapes_rec(i))
capas = list(indice.values()); planas = {}
def cuantas(c):
    i = c.cell_index()
    if i not in planas: planas[i] = sum(c.shapes(q).size() for q in capas) + sum(cuantas(h.cell) * max(1, h.na) * max(1, h.nb) for h in c.each_inst())
    return planas[i]
def orienta(t): return ((t.angle if not t.is_mirror() else (6 + t.angle) % 4 + 4), t.disp.x, t.disp.y)      # Espejo de klayout: sobre el eje horizontal
pedazos = []
def repite(h):
    for a in range(max(1, h.na)):
        for b in range(max(1, h.nb)): yield db.Trans(h.a * a + h.b * b) * h.trans
def visita(c, t, m):
    chicas = [h for h in c.each_inst() if cuantas(h.cell) < 60]
    def propias(i):
        R = db.Region(c.shapes(i))
        for h in chicas:
            for s in repite(h): R += db.Region(h.cell.begin_shapes_rec(i), db.ICplxTrans(s))
        return R
    u = unidad(c.name + ' suelto', propias)
    if u >= 0: pedazos.append((m, u) + orienta(t))
    for h in c.each_inst():
        n = cuantas(h.cell)
        if n < 60: continue
        for s in repite(h):
            if n > 6000: visita(h.cell, t * s, m)
            else:
                u = unidad(h.cell.name, completa(h.cell))
                if u >= 0: pedazos.append((m, u) + orienta(t * s))
hijas = {i.cell.name: i.cell for i in top.each_inst()}; de_gds = collections.Counter((i.cell.name,) + orienta(i.trans) for i in top.each_inst()); lugar = collections.defaultdict(list)
for i in top.each_inst():
    if i.cell.name.startswith('RM_'): lugar[i.cell.name].append(i)
    if i.cell.name == 'sealring': celdas.append(('sello', 'sealring', i.trans.disp.x, i.trans.disp.y, 0)); k['sello'] = ('sealring', []); tam['sealring'] = dado; parte['sello'] = NP.index('patas')
for t in sorted({c[1] for c in celdas}):
    if t.startswith('RM_'): continue
    if t in hijas: unidad(t, completa(hijas[t]))
dice('unidades de las celdas', len(unidades)); mal = 0
for j, (n, t, x, y, o) in enumerate(celdas):
    if not t.startswith('RM_'): mal += t in hijas and not de_gds[t, o, x, y]; continue
    i = min(lugar[t], key=lambda i: abs(orienta(i.trans)[1] - x) + abs(orienta(i.trans)[2] - y)); r = orienta(i.trans); assert r == (o, x, y), (n, r, o, x, y); visita(i.cell, i.trans, j)
dice(len(pedazos), 'pedazos de memoria;', mal, 'celdas que no están igual en el GDS'); assert not mal
vias = sorted({v[1] for v in via} | {v[1] for v in sube})
for v in vias: assert unidad(v, completa(next(c for n, c in hijas.items() if n in (v, 'VIA_' + v)))) >= 0
dice(len(unidades), 'unidades', sum(map(len, figuras)), 'figuras')

# ---- ¿Es lo mismo que el GDS? En tres cuadros de 120 micras, capa por capa, lo que sobra y lo que falta
def giro(o, x, y): return db.Trans(o, False, x, y) if o < 4 else db.Trans((o - 6) % 4, True, x, y)
def compara(x0, y0):
    B = db.Box(x0, y0, x0 + 120000, y0 + 120000); mio = collections.defaultdict(db.Region); cerca = db.Box(x0 - 900000, y0 - 900000, x0 + 1020000, y0 + 1020000)
    def pon(u, t):
        for q in figuras[u]:
            b = db.Box(*q[1:]).transformed(t)
            if b.touches(B): mio[q[0]].insert(b)
    for n, t, x, y, o in celdas:
        if uni.get(t, -1) >= 0 and (t == 'sealring' or db.Box(x - 90000, y - 90000, x + 90000, y + 90000).touches(B)): pon(uni[t], giro(o, x, y))
    for c, u, o, x, y in pedazos:
        if cerca.contains(db.Point(x, y)): pon(u, giro(o, x, y))
    for q in via + sube:
        if B.enlarged(20000, 20000).contains(db.Point(q[2], q[3])): pon(uni[q[1]], db.Trans(q[2], q[3]))
    for q in cable:
        a, b, c, d = min(q[2], q[4]), min(q[3], q[5]), max(q[2], q[4]), max(q[3], q[5]); h = medio[q[1]]; mio[q[1]].insert(db.Box(a - (h if a == c else 0), b - (h if b == d else 0), c + (h if a == c else 0), d + (h if b == d else 0)))
    for q in parche + tira: mio[q[1]].insert(db.Box(*q[2:]))
    for n, i in indice.items():
        otro = db.Region(top.begin_shapes_rec_touching(i, B)) & db.Region(B); m = mio[CI[n]] + (mio[CI['activ_p']] if n == 'activ' else db.Region()); m = m & db.Region(B); d = (otro ^ m).area() / 1e6; a = otro.area() / 1e6
        if d > max(0.5, a / 1000): dice('en', x0, y0, n, 'el GDS tiene %.1f um2 y son distintas %.2f' % (a, d), [str(q.bbox()) for q in (otro ^ m).each()][:4])
medio = {METAL[c]: ancho[c] // 2 for c in ancho}
for x0, y0 in ((2000000, 1800000), (900000, 2600000), (20000, 1500000)): compara(x0, y0)
dice('comparado con el GDS')

# ---- Lo que tarda cada compuerta (tablas de la .lib) y cada cable (Elmore, con las resistencias del SPEF)
L = open(lib).read(); celda = {}; plant = {}
def bloque(s, i):                                        # Hasta la llave que cierra
    n = 0
    for m in re.finditer(r'[{}]', s[i:]):
        n += 1 if m[0] == '{' else -1
        if not n: return s[i:i + m.end()]
def lista(s): return [float(v) for v in re.findall(r'-?[\d.]+(?:e-?\d+)?', s)]
for m in re.finditer(r'lu_table_template\s*\((\w+)\)', L): b = bloque(L, m.end()); plant[m[1]] = [lista(q) for q in re.findall(r'index_\d\s*\("([^"]*)"\)', b)]
def tabla(b, n):
    m = re.search(n + r'\s*\((\w+)\)\s*{', b)
    if not m: return None
    q = bloque(b, m.end() - 1); ix = [lista(v) for v in re.findall(r'index_\d\s*\("([^"]*)"\)', q)] or plant[m[1]]; v = lista(re.search(r'values\s*\((.*?)\);', q, re.S)[1].replace('\\', ' ')); return ix, v
for m in re.finditer(r'\n  cell\s*\((\w+)\)', L):
    b = bloque(L, m.end()); e = {'pin': {}, 'tipo': 'nada', 'ff': {}}
    q = re.search(r'\n    (ff|latch)\s*\([^)]*\)\s*{(.*?)}', b, re.S)
    if q: e['tipo'] = q[1]; e['ff'] = dict(re.findall(r'(\w+)\s*:\s*"([^"]*)"', q[2]))
    for p in re.finditer(r'\n    pin\s*\((\w+)\)', b):
        c = bloque(b, p.end()); f = re.search(r'\bfunction\s*:\s*"([^"]*)"', c); cap = re.search(r'\bcapacitance\s*:\s*([\d.]+)', c)
        arcos = [t for t in ({n: tabla(bloque(c, a.end()), n) for n in ('cell_rise', 'cell_fall', 'rise_transition', 'fall_transition')} for a in re.finditer(r'timing\s*\(\s*\)', c)) if t['cell_rise'] or t['cell_fall']]
        e['pin'][p[1]] = {'sale': bool(re.search(r'direction\s*:\s*"?output', c)), 'f': f[1] if f else '', 'cap': float(cap[1]) if cap else 0, 'arcos': arcos}
    celda[m[1]] = e
uc = float(re.search(r'capacitive_load_unit\s*\(\s*([\d.]+)', L)[1]) * (1e-3 if re.search(r'capacitive_load_unit\s*\([^)]*ff', L, re.I) else 1); dice(len(celda), 'celdas en la .lib; unidad de carga, pF', uc)
def mide(t, x, y):                                       # Una tabla: entre los cuatro valores que rodean al punto
    (a, b), v = t
    def cerca(e, q):
        i = 0
        while i < len(e) - 2 and q > e[i + 1]: i += 1
        return i, max(0, min(1.5, (q - e[i]) / (e[i + 1] - e[i])))
    i, p = cerca(a, x); j, q = cerca(b, y); n = len(b); f = lambda r, s: v[r * n + s]
    return (f(i, j) * (1 - q) + f(i, j + 1) * q) * (1 - p) + (f(i + 1, j) * (1 - q) + f(i + 1, j + 1) * q) * p
de_red = {}; mapa = {}; res = []; cap = collections.defaultdict(float); modo = ''; total = {}; retraso = {}; entrada_cap = {}
SALE = {'X', 'Y', 'Q', 'Q_N', 'L_HI', 'L_LO', 'p2c'}
def carga_pin(p):
    i, _, q = p.rpartition(':'); c = k.get(i); return celda[c[0]]['pin'][q]['cap'] * uc if c and c[0] in celda and q in celda[c[0]]['pin'] else 0.02 if not c or 'IOPad' in c[0] else 0.005
def nodo(s): a, _, b = s.partition(':'); return mapa.get(a, a) + ':' + b if b else 'PIN:' + mapa.get(a, a)
def cierra(red, con, res, cap):
    if not con: return
    vec = collections.defaultdict(list)
    for a, b, r in res: vec[a].append((b, r)); vec[b].append((a, r))
    ini = next((p for p, d in con if d == 'O' or (d == 'B' and p.endswith(':p2c'))), None) or next((p for p, d in con if p.startswith('PIN:')), con[0][0])
    C = dict(cap)
    for p, d in con:
        if p != ini: C[p] = C.get(p, 0) + carga_pin(p)
    total[red] = sum(C.values()); orden = [(ini, None, 0)]; visto = {ini}
    for n, _, _ in orden:
        for m, r in vec[n]:
            if m not in visto: visto.add(m); orden.append((m, n, r))
    abajo = {n: C.get(n, 0) for n in visto}
    for n, p, _ in reversed(orden):
        if p: abajo[p] += abajo[n]
    t = {ini: 0}
    for n, p, r in orden[1:]: t[n] = t[p] + r * abajo[n]
    for p, d in con: retraso[p] = t.get(p, 0)
red = None; con = []
for l in open(spef, errors='replace'):
    if l[0] == '*':
        if l.startswith('*D_NET'): red = nodo(l.split()[1])[4:]; con = []; res = []; cap = collections.defaultdict(float); continue
        if l.startswith(('*CONN', '*CAP', '*RES', '*NAME_MAP')): modo = l.split()[0]; continue
        if l.startswith('*END'): cierra(red, con, res, cap); red = None; continue
        p = l.split()
        if modo == '*NAME_MAP' and len(p) == 2: mapa[p[0]] = limpio(p[1])
        elif modo == '*CONN': con.append((nodo(p[1]), p[2]))
    elif red:
        p = l.split()
        if modo == '*CAP':
            if len(p) == 3: cap[nodo(p[1])] += float(p[2])
            elif len(p) == 4: cap[nodo(p[1])] += float(p[3])
        elif modo == '*RES' and len(p) == 4: res.append((nodo(p[1]), nodo(p[2]), float(p[3])))
dice('SPEF:', len(total), 'redes con carga', len(retraso), 'puntas')

# ---- La red: de cada compuerta, qué red lleva cada pin
tipos = sorted({c[1] for c in celdas}); ti = {t: i for i, t in enumerate(tipos)}; ri = {r: i for i, r in enumerate(redes)}; EXTRA = {}
orden_pin = {}
for n, (t, p) in k.items():
    q = orden_pin.setdefault(t, {})
    for a, _ in p: q.setdefault(a, len(q))
pin_red = []; pin_t = []; sube_ps = []; baja_ps = []; da = {}
for n, (t, p) in k.items():
    for a, r in p:
        if a in SALE: da[r] = n
def pasa(n, t, r, s0):                                   # Lo que tarda en subir y en bajar, y qué tan inclinada sale
    sal = []
    for a in celda.get(t, {'pin': {}})['pin'].get(r[0], {'arcos': []})['arcos']:
        c = total.get(r[1], 0.005) / uc; v = [mide(a[n], s0, c) if a[n] and len(a[n][0]) == 2 else None for n in ('cell_rise', 'cell_fall', 'rise_transition', 'fall_transition')]
        if v[0] is not None and v[1] is not None: sal.append(v)
    return [sum(v[i] for v in sal if v[i] is not None) / len(sal) for i in range(4)] if sal else None
inclina = {}
for vuelta in range(2):
    tarda = {}
    for n, (t, p) in k.items():
        if t not in celda: continue
        e = [inclina.get(r, 0.08) for a, r in p if a not in SALE]; s0 = sum(e) / len(e) if e else 0.08
        for a, r in p:
            if a in SALE:
                v = pasa(n, t, (a, r), s0)
                if v: tarda[n, a] = v
    inclina = {r: (tarda[n, a][2] + tarda[n, a][3]) / 2 for n, (t, p) in k.items() for a, r in p if (n, a) in tarda}
for n, t, *_ in celdas:
    p = dict(k[n][1])
    for a in orden_pin.get(t, ()):
        pin_red.append(ri.get(p.get(a), -1)); v = tarda.get((n, a))
        if v: pin_t.append(round(v[0] * 1000)); baja_ps.append(round(v[1] * 1000))
        else: pin_t.append(round(retraso.get(n + ':' + a, 0))); baja_ps.append(0)
dice(len(pin_red), 'pines; una compuerta tarda, en promedio, %.0f ps' % (sum((v[0] + v[1]) * 500 for v in tarda.values()) / len(tarda)))

# ---- A escribir
textos('capas', [n for n, _ in CAPAS]); textos('metales', ['%d %d %d %d' % (METAL[c], ancho[c], *alto[c]) for c in ancho]); numeros('dado', dado)
textos('tipos', ['%s|%d|%d|%d|%s|%s' % (t, *tam[t], uni.get(t, -1), ','.join(orden_pin.get(t, ())), ';'.join([celda[t]['tipo'], *('%s=%s' % (a, b['f']) for a, b in celda[t]['pin'].items() if b['sale']), *('.%s=%s' % x for x in celda[t]['ff'].items())]) if t in celda else '') for t in tipos])
textos('partes', NP); textos('secciones', NS)
textos('c_nombre', [c[0] if not re.search('fill|decap|Filler', c[1]) else '' for c in celdas])
numeros('c_tipo', [ti[c[1]] for c in celdas]); numeros('c_x', [c[2] for c in celdas]); numeros('c_y', [c[3] for c in celdas]); chicos('c_ori', [c[4] for c in celdas])
chicos('c_parte', [parte.get(c[0], 255) for c in celdas]); chicos('c_secc', [secc.get(c[0], 255) for c in celdas])
numeros('p_red', pin_red); numeros('p_sube', pin_t); numeros('p_baja', baja_ps)
textos('r_nombre', redes)
textos('unidades', ['%s|%d' % (n, (db.Region([db.Box(*q[1:]) for q in f if q[0] in (CI['activ'], CI['activ_p'])]) & db.Region([db.Box(*q[1:]) for q in f if q[0] == CI['poly']])).merged().count()) for n, f in zip(unidades, figuras)])      # Y cuántos transistores: donde el polisilicio cruza la zona activa
numeros('u_cuantas', [len(f) for f in figuras]); chicos('f_capa', [q[0] for f in figuras for q in f])
for i, n in enumerate(('f_x', 'f_y', 'f_w', 'f_h')): numeros(n, [q[1 + i] - (q[i - 1] if i > 1 else 0) for f in figuras for q in f])
for i, n in enumerate(('m_celda', 'm_uni', 'm_ori', 'm_x', 'm_y')): numeros(n, [q[i] for q in pedazos])
cable.sort(key=lambda q: ri[q[0]]); via.sort(key=lambda q: ri[q[0]]); parche.sort(key=lambda q: ri.get(q[0], -1))
numeros('w_red', [ri[q[0]] for q in cable]); chicos('w_capa', [q[1] for q in cable])
for i, n in enumerate(('w_x', 'w_y', 'w_dx', 'w_dy')): numeros(n, [q[2 + i] - (q[i] if i > 1 else 0) for q in cable])
numeros('v_red', [ri[q[0]] for q in via]); numeros('v_uni', [uni[q[1]] for q in via]); numeros('v_x', [q[2] for q in via]); numeros('v_y', [q[3] for q in via])
for a, l in (('q', parche), ('t', tira)):
    numeros(a + '_red', [ri.get(q[0], -1 - ('VSS' in q[0])) for q in l]); chicos(a + '_capa', [q[1] for q in l])
    for i, n in enumerate(('_x', '_y', '_w', '_h')): numeros(a + n, [q[2 + i] - (q[i] if i > 1 else 0) for q in l])
numeros('s_red', [-1 - ('VSS' in q[0]) for q in sube]); numeros('s_uni', [uni[q[1]] for q in sube]); numeros('s_x', [q[2] for q in sube]); numeros('s_y', [q[3] for q in sube])
crudo = b''.join(struct.pack('<B', len(n)) + n.encode() + struct.pack('<BII', q, c, len(d)) + d for n, q, c, d in partes_dat)
o = zlib.compressobj(9, zlib.DEFLATED, -15); z = o.compress(crudo) + o.flush(); open(salida, 'wb').write(z)
for n, q, c, d in partes_dat: print('  %-10s %9d %9d KB comprimido' % (n, c, len(zlib.compress(d, 9)) // 1024))
dice(len(crudo) // 1024, 'KB ->', len(z) // 1024, 'KB')
