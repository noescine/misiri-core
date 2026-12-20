"""Dibujos del documento de arquitectura, como SVG: esquemas, tiempos, campos y barras.

Los esquemas se describen en el HTML con un renglon por elemento:

  ent pc 110 40                       entrada del modulo; el pin queda en x = 110
  sal pc_next 640 40                  salida del modulo
  caja suma 200 20 90 40 "a + b"      logica combinacional; | separa renglones, ` es monoespaciado
  sub u 200 20 90 40 "alu"            otro modulo
  reg r 200 20 90 40 "pc"             registro (cambia en el flanco de reloj)
  mem m 200 20 90 60 "64 KiB"         memoria
  mux m 300 20 24 80 3 "0,1,2"        multiplexor de 3 entradas, con sus etiquetas
  op s 250 60 "+"                     operacion en un circulo
  grupo 190 10 120 70 "cada etapa"    recuadro punteado
  texto 200 90 "nota" [inicio|fin]
  punto 200 90                        marca que dos cables que se cruzan estan unidos
  cable pc suma                       de un pin a otro

Pines: id.l30 es el lado izquierdo a 30 del borde (l, r, t, b); en un mux, id.0, id.1... y
id.s (seleccion, abajo) o id.st (arriba); "120,45" es un punto de otro cable, y "120,45v" sale
en vertical. Opciones de un cable: x=, y= (donde dobla), via=x,y;x,y, t="nombre" en=x,y,
1 (un solo bit), c (control), reloj (gris, como el que sale de clk), doble (flecha en los dos
lados), id= (para resaltarlo).
El ultimo dato de un bloque puede ser su color: nucleo, memoria o alrededor.
"""
import html
import re
import shlex

ESCALA = 180 / 740                     # mm por unidad: 740 unidades son el ancho de la pagina


def error(mensaje):
    raise SystemExit("ERROR: " + mensaje)


# ------------------------------------------------------------------------ SVG basico
def svg(ancho, alto, cuerpo, clase="", titulo="", fijo=True):
    """fijo: el tamano impreso depende de las unidades, para que la letra mida siempre igual."""
    etiqueta = f' role="img" aria-label="{html.escape(titulo)}"' if titulo else ""
    medida = f' style="width:{ancho * ESCALA:.1f}mm"' if fijo else ""
    return (f'<svg class="{clase}" viewBox="0 0 {ancho} {alto}"{medida} '
            f'xmlns="http://www.w3.org/2000/svg"{etiqueta}>{cuerpo}</svg>')


def num(v):
    return f"{v:.1f}".rstrip("0").rstrip(".")


def texto(x, y, s, clase="", ancla="middle"):
    return f'<text x="{num(x)}" y="{num(y)}" text-anchor="{ancla}" class="{clase}">{html.escape(str(s))}</text>'


def caja(x, y, w, h, clase="", r=4):
    return f'<rect x="{num(x)}" y="{num(y)}" width="{num(w)}" height="{num(h)}" rx="{r}" class="{clase}"/>'


def linea(puntos, clase):
    return f'<polyline class="{clase}" points="{" ".join(f"{num(x)},{num(y)}" for x, y in puntos)}"/>'


def flecha(x, y, hacia, clase="punta", t=8):
    """Punta de flecha en (x, y) que apunta a 'der', 'izq', 'arr' o 'aba'."""
    a = t * .55
    (ax, ay), (bx, by) = {"der": ((-t, -a), (-t, a)), "izq": ((t, -a), (t, a)),
                          "arr": ((-a, t), (a, t)), "aba": ((-a, -t), (a, -t))}[hacia]
    return f'<path d="M{num(x)} {num(y)}L{num(x+ax)} {num(y+ay)}L{num(x+bx)} {num(y+by)}Z" class="{clase}"/>'


def rumbo(p, q):
    """Hacia donde apunta el tramo p-q."""
    return ("der" if q[0] > p[0] else "izq") if abs(q[0] - p[0]) > abs(q[1] - p[1]) else ("aba" if q[1] > p[1] else "arr")


# ------------------------------------------------------------------------- esquemas
class Esquema:
    LETRA = 6.6                        # ancho de una letra de los puertos
    agranda = 1                        # de las puntas de flecha

    def __init__(self, definicion, puertos, nombre, grupo="nucleo", activos=None):
        """activos: si se da, resalta esos bloques y cables y atenua lo demas."""
        self.puertos = {n: (d, rango) for d, rango, n in puertos}
        self.nombre, self.grupo, self.activos = nombre, grupo, activos
        self.elem, self.usados, self.nombrados = {}, set(), set()
        self.atras, self.hilos, self.encima, self.bloques, self.letras = [], [], [], [], []
        self.cajas = []
        ordenes = {"ent": self.puerto, "sal": self.puerto, "caja": self.bloque, "sub": self.bloque,
                   "reg": self.bloque, "mem": self.bloque, "mux": self.mux, "op": self.op,
                   "grupo": self.recuadro, "texto": self.nota, "punto": self.punto, "cable": self.cable}
        renglones = [r for r in definicion.strip().splitlines() if r.strip() and not r.lstrip().startswith("#")]
        for renglon in sorted(renglones, key=lambda r: r.split()[0] == "cable"):        # los cables, al final
            try:
                que, *resto = shlex.split(renglon)
                ordenes[que](que, *resto)
            except (ValueError, KeyError, TypeError, IndexError) as e:
                error(f"esquema de {nombre}: no se entiende «{renglon.strip()}» ({e!r})")
        puestos = {n for n, e in self.elem.items() if e["tipo"] in ("ent", "sal")}
        for que, lista in (("no muestra los puertos", set(self.puertos) - puestos),
                           ("deja sin conectar", puestos - self.usados)):
            if lista:
                error(f"esquema de {nombre}: {que} {sorted(lista)}")
        perdidos = set(activos or ()) - set(self.elem) - self.nombrados
        if perdidos:
            error(f"esquema de {nombre}: no existen {sorted(perdidos)}")

    def estado(self, n):
        return "" if self.activos is None else " activo" if n in self.activos else " apagado"

    def puerto(self, que, n, x, y):
        x, y = float(x), float(y)
        if n not in self.puertos or (que == "ent") != (self.puertos[n][0] == "input"):
            raise ValueError(f"{n} no es {'una entrada' if que == 'ent' else 'una salida'} del modulo")
        rango = self.puertos[n][1]
        bits = "" if rango is None else str(rango[0] + 1) if rango[1] == 0 else f"{rango[0]}:{rango[1]}"
        w = len(n) * self.LETRA + (len(bits) * 5.2 + 5 if bits else 0) + 18
        x0 = x - w if que == "ent" else x
        self.elem[n] = dict(tipo=que, x=x0, y=y - 9, w=w, h=18, uno=rango is None)
        punta = 7
        if que == "ent":
            d = f"M{num(x0)} {num(y-9)}H{num(x-punta)}L{num(x)} {num(y)}L{num(x-punta)} {num(y+9)}H{num(x0)}Z"
            xt = x0 + 5
        else:
            d = f"M{num(x)} {num(y)}L{num(x+punta)} {num(y-9)}H{num(x+w)}V{num(y+9)}H{num(x+punta)}Z"
            xt = x + punta + 4
        self.bloques.append(f'<path d="{d}" class="pin"/>')
        self.letras.append(texto(xt, y + 4, n, "puerto", "start"))
        if bits:
            self.letras.append(texto(xt + len(n) * self.LETRA + 5, y + 4, bits, "ancho", "start"))
        self.cajas.append((x0, y - 9, w, 18))

    def bloque(self, que, n, x, y, w, h, t="", extra=""):
        x, y, w, h = map(float, (x, y, w, h))
        self.elem[n] = dict(tipo=que, x=x, y=y, w=w, h=h)
        self.cajas.append((x, y, w, h))
        color, e = extra or self.grupo, self.estado(n)
        self.bloques.append(caja(x, y, w, h, f"bloque {color} {que}{e}", 3 if que in ("reg", "mem") else 5))
        if que == "reg":
            self.bloques.append(f'<path d="M{num(x+6)} {num(y+h)}l5 -7l5 7" class="triangulo {color}{e}"/>')
        if que == "mem":
            for k in range(1, 4):
                self.bloques.append(linea([(x, y + h * k / 4), (x + 9, y + h * k / 4)], f"celda {color}{e}"))
            self.bloques.append(linea([(x + 9, y), (x + 9, y + h)], f"celda {color}{e}"))
        self.rotulo(x + w / 2 + (4 if que == "mem" else 0), y + h / 2, t, ("modulo" if que == "sub" else "") + e)

    def rotulo(self, x, y, t, primero=""):
        renglones = t.split("|")
        y += 4.5 - (len(renglones) - 1) * 7.5
        for i, r in enumerate(renglones):
            clase = " mono" if r.startswith("`") else ""
            self.letras.append(texto(x, y + i * 15, r.lstrip("`"), f"dentro{clase} {primero if i == 0 else ''}"))

    def mux(self, que, n, x, y, w, h, entradas, etiquetas=""):
        x, y, w, h = map(float, (x, y, w, h))
        d = min(10, h * .14)
        self.elem[n] = dict(tipo=que, x=x, y=y, w=w, h=h, n=int(entradas), d=d)
        self.cajas.append((x, y, w, h))
        self.bloques.append(f'<path d="M{num(x)} {num(y)}L{num(x+w)} {num(y+d)}V{num(y+h-d)}L{num(x)} {num(y+h)}Z" '
                            f'class="bloque {self.grupo} mux{self.estado(n)}"/>')
        for i, e in enumerate(etiquetas.split(",") if etiquetas else []):
            self.letras.append(texto(x + 4, y + h * (i + .5) / int(entradas) + 4, e, "entrada", "start"))

    def op(self, que, n, x, y, t):
        x, y = float(x), float(y)
        r = 11
        self.elem[n] = dict(tipo=que, x=x - r, y=y - r, w=2 * r, h=2 * r)
        self.cajas.append((x - r, y - r, 2 * r, 2 * r))
        self.bloques.append(f'<circle cx="{num(x)}" cy="{num(y)}" r="{r}" class="bloque {self.grupo} op"/>')
        self.letras.append(texto(x, y + 5, t, "signo-op"))

    def recuadro(self, que, x, y, w, h, t="", color=""):
        x, y, w, h = map(float, (x, y, w, h))
        self.cajas.append((x, y, w, h))
        self.atras.append(caja(x, y, w, h, f"recuadro {color or self.grupo}", 6))
        if t:
            self.letras.append(texto(x + 7, y + 14, t, "nota", "start"))

    def nota(self, que, x, y, t, ancla="medio"):
        for i, r in enumerate(t.split("|") if self.activos is None else []):
            self.letras.append(texto(float(x), float(y) + 14 * i, r.lstrip("`"), "nota" + (" mono" if r.startswith("`") else ""),
                                     {"medio": "middle", "inicio": "start", "fin": "end"}[ancla]))
            w = len(r.lstrip("`")) * 5.7
            self.cajas.append((float(x) - {"medio": w / 2, "inicio": 0, "fin": w}[ancla], float(y) + 14 * i, w, 3))

    def punto(self, que, x, y):
        self.hilos.append(f'<circle cx="{x}" cy="{y}" r="2.6" class="punta"/>')

    def pin(self, ref, destino):
        m = re.fullmatch(r"(-?[\d.]+),(-?[\d.]+)(v?)", ref)
        if m:
            return float(m[1]), float(m[2]), "b" if m[3] else "r", None
        n, _, s = ref.partition(".")
        if n not in self.elem:
            raise KeyError(n)
        e = self.elem[n]
        x, y, w, h = e["x"], e["y"], e["w"], e["h"]
        if e["tipo"] in ("ent", "sal"):
            self.usados.add(n)
            return (x + w, y + 9, "r", e) if e["tipo"] == "ent" else (x, y + 9, "l", e)
        if e["tipo"] == "mux" and s.isdigit():
            return x, y + h * (int(s) + .5) / e["n"], "l", e
        if e["tipo"] == "mux" and s in ("s", "st"):
            return (x + w / 2, y + h - e["d"] / 2, "b", e) if s == "s" else (x + w / 2, y + e["d"] / 2, "t", e)
        if s == "clk":
            return x + 11, y + h, "b", e
        m = re.fullmatch(r"([lrtb])(\d+)?", s or ("l" if destino else "r"))
        lado, corre = m[1], m[2]
        if lado in "lr":
            return (x if lado == "l" else x + w), y + (float(corre) if corre else h / 2), lado, e
        return x + (float(corre) if corre else w / 2), (y if lado == "t" else y + h), lado, e

    def cable(self, que, a, b, *opciones):
        op = dict(o.split("=", 1) if "=" in o else (o, True) for o in opciones)
        x1, y1, l1, e1 = self.pin(a, False)
        x2, y2, l2, e2 = self.pin(b, True)
        h1, h2 = l1 in "lr", l2 in "lr"
        if "via" in op:
            puntos = [(x1, y1)] + [tuple(map(float, p.split(","))) for p in op["via"].split(";")] + [(x2, y2)]
        elif h1 and h2:
            xm = float(op.get("x", (x1 + x2) / 2))
            puntos = [(x1, y1), (x2, y2)] if y1 == y2 else [(x1, y1), (xm, y1), (xm, y2), (x2, y2)]
        elif h1:
            puntos = [(x1, y1), (x2, y1), (x2, y2)]
        elif h2:
            puntos = [(x1, y1), (x1, y2), (x2, y2)]
        else:
            ym = float(op.get("y", (y1 + y2) / 2))
            puntos = [(x1, y1), (x2, y2)] if x1 == x2 else [(x1, y1), (x1, ym), (x2, ym), (x2, y2)]
        for p, q in zip(puntos, puntos[1:]):
            if p[0] != q[0] and p[1] != q[1]:
                raise ValueError(f"el tramo {p}-{q} no es recto")
        uno = "1" in op or (e1 or {}).get("uno") or (e2 or {}).get("uno")
        reloj = a == "clk" or "reloj" in op
        nombre = op.get("id", "")
        self.nombrados.add(nombre)
        e = self.estado(nombre)
        capa = self.encima if e == " activo" else self.hilos
        clase = "cable" + (" uno" if uno else "") + (" control" if "c" in op else "") + (" reloj" if reloj else "") + e
        capa.append(linea(puntos, clase))
        if e1 is None and not reloj and "doble" not in op:
            capa.append(f'<circle cx="{num(x1)}" cy="{num(y1)}" r="2.6" class="punta{e}"/>')
        if e2 is not None and not reloj:
            p, q = next((p, q) for p, q in zip(puntos[-2::-1], puntos[:0:-1]) if p != q)
            capa.append(flecha(q[0], q[1], rumbo(p, q), "punta" + e, (6.5 if uno else 8) * self.agranda))
        if "doble" in op:
            capa.append(flecha(x1, y1, rumbo(puntos[1], puntos[0]), "punta" + e, 8 * self.agranda))
        if "t" in op and self.activos is None:
            if "en" in op:
                (xt, yt), ancla = map(float, op["en"].split(",")[:2]), (op["en"].split(",") + ["start"])[2]
            else:
                tramos = [(p, q) for p, q in zip(puntos, puntos[1:]) if p[1] == q[1]]
                p, q = max(tramos, key=lambda t: abs(t[0][0] - t[1][0])) if tramos else (puntos[0], puntos[0])
                xt, yt, ancla = (p[0] + q[0]) / 2, p[1] - 4, "middle"
            self.letras.append(texto(xt, yt, op["t"], "cablenom", ancla))
        self.cajas += [(x, y, 0, 0) for x, y in puntos]

    def paso(self, i, ref):
        """Un numero en un circulo, sobre un pin o un punto."""
        x, y, _, _ = self.pin(ref, True)
        self.letras.append(f'<circle cx="{num(x)}" cy="{num(y)}" r="15" class="paso"/>' + texto(x, y + 6, i, "pasonum"))

    def svg(self, titulo, clase="esquema", fijo=True):
        x0 = min(x for x, _, _, _ in self.cajas) - 4
        y0 = min(y for _, y, _, _ in self.cajas) - 4
        ancho = max(x + w for x, _, w, _ in self.cajas) + 4 - x0
        alto = max(y + h for _, y, _, h in self.cajas) + 4 - y0
        if fijo and ancho > 746:
            error(f"esquema de {self.nombre}: mide {ancho:.0f} de ancho; el maximo es 746")
        cuerpo = "".join(self.atras + self.hilos + self.encima + self.bloques + self.letras)
        return svg(round(ancho), round(alto), f'<g transform="translate({num(-x0)} {num(-y0)})">{cuerpo}</g>', clase, titulo, fijo)


class Camino(Esquema):
    """El camino de datos completo: es mas ancho que la pagina y se imprime reducido."""
    agranda = 1.6


# ------------------------------------------------------------------ diagramas de tiempo
def ondas(atributos, cuerpo):
    """Renglones: 'clk', 'senal | valor @inicio | ...', 'marca t "texto"' y 'num n senal t'.

    El tiempo va en ciclos; los flancos de subida son los enteros. Un valor 0 o 1 en todo el
    renglon lo hace una linea; '-' es que no importa. *senal la pinta de las memorias; un valor
    con ! resalta."""
    ciclos, izq, alto_f = float(atributos["ciclos"]), float(atributos.get("nombres", 150)), 27
    W = (736 - izq) / ciclos
    X = lambda t: izq + t * W
    renglones = [r.strip() for r in cuerpo.strip().splitlines() if r.strip()]
    senales = [r for r in renglones if not r.startswith(("marca ", "num "))]
    marcas = [shlex.split(r) for r in renglones if r.startswith("marca ")]
    numeros = [shlex.split(r) for r in renglones if r.startswith("num ")]
    arriba = 8 + 14 * max((m[2].count("|") + 1 for m in marcas), default=0)
    Y = {}
    s = ""
    for k in range(int(ciclos * 2) + 1):
        s += linea([(X(k / 2), arriba), (X(k / 2), arriba + len(senales) * alto_f)], "reja" + (" media" if k % 2 else ""))
    for m in marcas:
        x = X(float(m[1]))
        s += linea([(x, arriba - 3), (x, arriba + len(senales) * alto_f)], "marca")
        ancla = m[3] if len(m) > 3 else "middle"
        for i, r in enumerate(m[2].split("|")):
            s += texto(x + {"start": 3, "end": -3}.get(ancla, 0), 11 + 14 * i, r, "marcanom", ancla)
    for i, r in enumerate(senales):
        nombre, *valores = [v.strip() for v in r.split("|")]
        y, h = arriba + i * alto_f + 4, 19
        memoria = nombre.startswith("*")
        nombre = nombre.lstrip("*")
        Y[nombre] = y + h / 2
        s += texto(izq - 8, y + 14, nombre, "puerto", "end")
        if nombre == "clk":
            puntos = [(X(0), y + h)]
            for c in range(int(ciclos + .5)):
                puntos += [(X(c), y), (X(c + .5), y), (X(c + .5), y + h), (X(c + 1), y + h)]
            s += linea([p for p in puntos if p[0] <= X(ciclos) + .1], "onda")
            continue
        tramos = []
        for v in valores:
            valor, _, t = v.rpartition("@")
            tramos.append((valor.strip(), float(t)))
        fines = [t for _, t in tramos[1:]] + [ciclos]
        if {v.lstrip("!") for v, _ in tramos} <= {"0", "1"}:
            puntos = []
            for (v, t), fin in zip(tramos, fines):
                yv = y + 1 if v.lstrip("!") == "1" else y + h - 1
                puntos += [(X(t), yv), (X(fin), yv)]
            s += linea(puntos, "onda")
            for (v, t), fin in zip(tramos, fines):
                if v == "!1":
                    s += caja(X(t), y + 1, X(fin) - X(t), h - 2, "activa", 0)
            continue
        for (v, t), fin in zip(tramos, fines):
            a, b, q = X(t), X(fin), 4
            clase = "nada" if v == "-" else "resalta" if v.startswith("!") else "de-memoria" if memoria else "de-nucleo"
            s += (f'<path d="M{num(a)} {num(y+h/2)}L{num(a+q)} {num(y)}H{num(b-q)}L{num(b)} {num(y+h/2)}L{num(b-q)} {num(y+h)}'
                  f'H{num(a+q)}Z" class="valor {clase}"/>')
            if v != "-":
                s += texto((a + b) / 2, y + 13.5, v.lstrip("!"), "valornom")
    for _, n, senal, t in numeros:
        s += f'<circle cx="{num(X(float(t)))}" cy="{num(Y[senal])}" r="8.5" class="paso"/>'
        s += texto(X(float(t)), Y[senal] + 4, n, "pasonum")
    return svg(740, arriba + len(senales) * alto_f + 6, s, "ondas", atributos.get("titulo", "Diagrama de tiempo"))


# -------------------------------------------------------------- campos de una palabra
def campos(atributos):
    """def='nombre:bits:tipo ...' de izquierda a derecha; valor en hexadecimal, opcional.
    min: ancho minimo de un campo, en bits, para que quepa su nombre."""
    piezas = [c.rsplit(":", 2) for c in atributos["def"].split()]
    total = sum(int(b) for _, b, _ in piezas)
    valor = atributos.get("valor")
    if total != int(atributos.get("bits", 32)):
        error(f"los campos '{atributos['def']}' suman {total} bits")
    binario = f"{int(valor, 16):0{total}b}" if valor else None
    minimo = float(atributos.get("min", 0))
    W = 736 / sum(max(int(b), minimo) for _, b, _ in piezas)
    s, x, alto_bit = "", 2, total - 1
    for nombre, bits, tipo in piezas:
        bits = int(bits)
        w, bajo = max(bits, minimo) * W, alto_bit - bits + 1
        s += caja(x + .7, 15, w - 1.4, 27, f"campo {tipo}", 3)
        s += texto(x + w / 2, 33, nombre.replace("_", " "), "camponom")
        if bits > 1:
            s += texto(x + 2, 11, alto_bit, "bit", "start") + texto(x + w - 2, 11, bajo, "bit", "end")
        else:
            s += texto(x + w / 2, 11, bajo, "bit")
        if binario:
            s += texto(x + w / 2, 57, binario[total - 1 - alto_bit:total - bajo], "binario")
        x, alto_bit = x + w, bajo - 1
    return svg(740, 63 if valor else 45, s, "campos", "Campos de la palabra")


INMEDIATOS = {  # que bit de la instruccion va a cada bit del inmediato, del 31 al 0
    "I": [31] * 21 + list(range(30, 19, -1)),
    "S": [31] * 21 + list(range(30, 24, -1)) + list(range(11, 6, -1)),
    "B": [31] * 20 + [7] + list(range(30, 24, -1)) + list(range(11, 7, -1)) + ["0"],
    "U": list(range(31, 11, -1)) + ["0"] * 12,
    "J": [31] * 12 + list(range(19, 11, -1)) + [20] + list(range(30, 20, -1)) + ["0"],
    "Z": ["0"] * 27 + list(range(19, 14, -1)),
}


def inmediatos():
    s, W, x0 = "", 22, 32
    for i in range(32):
        s += texto(x0 + i * W + W / 2, 10, 31 - i, "bit")
    for fila, (tipo, bits) in enumerate(INMEDIATOS.items()):
        assert len(bits) == 32
        y = 15 + fila * 25
        s += texto(14, y + 16, tipo, "dentro modulo")
        for i, b in enumerate(bits):
            signo = b == 31 and i + 1 < 32 and bits[i + 1] == 31
            s += caja(x0 + i * W + .7, y, W - 1.4, 22, f"campo {'relleno' if b == '0' else 'signo' if signo else 'inm'}", 2)
            s += texto(x0 + i * W + W / 2, y + 15.5, b, "bitnum")
    return svg(740, 15 + 25 * len(INMEDIATOS), s, "campos", "De que bit de la instruccion sale cada bit del inmediato")


# ------------------------------------------------------------------------------ barras
def barras(atributos, cuerpo):
    """Barras horizontales. Renglones 'nombre | valor'. en_serie="1": cada una empieza donde
    acabo la anterior."""
    filas = [[c.strip() for c in r.split("|")] for r in cuerpo.strip().splitlines()]
    serie = "en_serie" in atributos
    izq, paso = float(atributos.get("nombres", 200)), 22
    valores = [float(f[1]) for f in filas]
    tope = sum(valores) if serie else max(valores)
    esc = (736 - izq - 60) / tope
    s, t0 = "", 0.0
    for i, (f, v) in enumerate(zip(filas, valores)):
        y = i * paso + 3
        s += texto(izq - 10, y + 12, f[0], "tramo", "end")
        a = izq + t0 * esc
        w = max(v * esc - (1.5 if serie else 0), 1)
        r = min(3, w / 2)
        s += (f'<path d="M{num(a)} {y}H{num(a+w-r)}q{num(r)} 0 {num(r)} {num(r)}V{num(y+15-r)}q0 {num(r)} {num(-r)} {num(r)}'
              f'H{num(a)}Z" class="barra"/>')
        s += texto(a + w + 6, y + 12, f[2] if len(f) > 2 else f[1], "tramo", "start")
        if serie:
            t0 += v
    s += linea([(izq, 0), (izq, len(filas) * paso)], "eje-l")
    return svg(740, len(filas) * paso + 2, s, "barras", atributos.get("titulo", "Grafica de barras"))
