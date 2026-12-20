"""Genera docs/arquitectura/arquitectura.pdf a partir de arquitectura.html, y los SVG del README.

Uso, desde la raiz del repo:   python scripts/docs/generar_pdf.py

El texto se edita en el HTML. Este script rellena la version (version.txt) y la fecha, y
dibuja los diagramas donde el HTML los pide:

  <datapath ...>      el camino de datos, completo o con lo que usa una instruccion
  <puertos archivo>   los puertos de un modulo, leidos de su .v, con su descripcion
  <macros archivo>    las constantes de un archivo de `define, leidas de su .v
  <campos ...>        una instruccion dividida en campos
  <tabla>             una tabla, con columnas separadas por |
  <capas>, <ciclo>, <hilos>, <ruta>   figuras fijas

Se detiene si el documento y el RTL no coinciden: un archivo de rtl/ sin seccion, o un
puerto sin describir o que ya no existe. Necesita Chrome o Edge; nada que instalar.
"""
import datetime
import html
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

RAIZ = pathlib.Path(__file__).resolve().parents[2]
DOC = RAIZ / "docs" / "arquitectura"
MESES = ("enero febrero marzo abril mayo junio julio agosto septiembre octubre "
         "noviembre diciembre").split()


def error(mensaje):
    sys.exit("ERROR: " + mensaje)


# ------------------------------------------------------------------ lectura del RTL
def leer(archivo):
    ruta = RAIZ / archivo
    if not ruta.exists():
        error(f"el documento describe {archivo}, que no existe")
    return re.sub(r"//.*", "", ruta.read_text(encoding="utf-8"))


def puertos(archivo):
    """[(direccion, ancho, nombre)] del modulo de un archivo."""
    texto = leer(archivo)
    cabecera = re.search(r"module\s+\w+\s*(?:#\s*\(.*?\)\s*)?\((.*?)\)\s*;", texto, re.S)
    if not cabecera:
        error(f"no se encontro el modulo de {archivo}")
    lista = []
    patron = r"(input|output)\s+(?:wire|reg)?\s*(?:\[\s*(\d+)\s*:\s*(\d+)\s*\])?\s*(\w+)"
    for direccion, alto, bajo, nombre in re.findall(patron, cabecera.group(1)):
        ancho = int(alto) - int(bajo) + 1 if alto else 1
        lista.append((direccion, ancho, nombre))
    return lista


# ------------------------------------------------------------------------ SVG basico
def svg(ancho, alto, cuerpo, clase="", titulo=""):
    etiqueta = f' role="img" aria-label="{html.escape(titulo)}"' if titulo else ""
    return (f'<svg class="{clase}" viewBox="0 0 {ancho} {alto}" '
            f'xmlns="http://www.w3.org/2000/svg"{etiqueta}>{cuerpo}</svg>')


def texto(x, y, s, clase="", ancla="middle"):
    return f'<text x="{x}" y="{y}" text-anchor="{ancla}" class="{clase}">{html.escape(str(s))}</text>'


def caja(x, y, w, h, clase="", r=4):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" class="{clase}"/>'


def flecha(x, y, hacia, clase):
    """Punta de flecha en (x, y) que apunta a 'der', 'izq', 'arr' o 'aba'."""
    d = {"der": "-9,-5 -9,5", "izq": "9,-5 9,5", "arr": "-5,9 5,9", "aba": "-5,-9 5,-9"}[hacia]
    (ax, ay), (bx, by) = [map(int, p.split(",")) for p in d.split()]
    return f'<path d="M{x} {y}L{x+ax} {y+ay}L{x+bx} {y+by}Z" class="{clase}"/>'


# ------------------------------------------------------------------ camino de datos
# bloque: (x, y, ancho, alto, nombre, grupo)
BLOQUES = {
    "pc_mux":      (40, 110, 110, 64, "pc_mux", "nucleo"),
    "pc_reg":      (40, 260, 110, 56, "pc_reg", "nucleo"),
    "decode":      (250, 100, 160, 104, "decode", "nucleo"),
    "imm_gen":     (300, 160, 96, 32, "imm_gen", "nucleo"),
    "regfile":     (250, 275, 150, 130, "regfile_32x32", "nucleo"),
    "mux_a":       (470, 290, 28, 48, "A", "nucleo"),
    "mux_b":       (470, 360, 28, 48, "B", "nucleo"),
    "alu":         (545, 285, 85, 126, "alu", "nucleo"),
    "branch_unit": (540, 110, 120, 50, "branch_unit", "nucleo"),
    "lsu_bus_if":  (705, 290, 115, 56, "lsu_bus_if", "nucleo"),
    "lsu_align":   (705, 395, 115, 60, "lsu_align", "nucleo"),
    "mux_wb":      (890, 330, 32, 120, "WB", "nucleo"),
    "imem":        (40, 585, 190, 64, "imem", "memoria"),
    "dmem":        (700, 585, 190, 64, "dmem", "memoria"),
}
# cable: (puntos, punta, etiqueta, (x, y, ancla), es de control)
CABLES = {
    "pc_next":  ([(70, 174), (70, 260)], "aba", "pc_next", (64, 222, "end"), 0),
    "pc":       ([(120, 260), (120, 174)], "arr", "pc", (127, 222, "start"), 0),
    "i_addr":   ([(95, 316), (95, 585)], "aba", "i_addr = pc", (102, 568, "start"), 0),
    "instr":    ([(180, 585), (180, 130), (250, 130)], "der", "i_rdata", (187, 548, "start"), 0),
    "indices":  ([(290, 204), (290, 275)], "aba", "rs1, rs2, rd", (283, 232, "end"), 0),
    "control":  ([(410, 170), (588, 170), (588, 295)], "aba", "control", (434, 186, "start"), 1),
    "control2": ([(484, 170), (484, 290)], "aba", "", None, 1),
    "ctrl_br":  ([(410, 125), (540, 125)], "der", "branch_type…", (475, 118, "middle"), 1),
    "imm":      ([(375, 204), (375, 226), (446, 226), (446, 396), (470, 396)], "der",
                 "imm_I", (369, 222, "end"), 0),
    "imm_pc":   ([(320, 100), (320, 80), (95, 80), (95, 110)], "aba",
                 "imm_B, imm_J, imm_I", (300, 94, "end"), 0),
    "rs1":      ([(400, 302), (470, 302)], "der", "rs1", (405, 296, "start"), 0),
    "rs1_pc":   ([(428, 302), (428, 40), (55, 40), (55, 110)], "aba",
                 "rs1_data (JALR)", (230, 34, "middle"), 0),
    "rs2":      ([(400, 378), (470, 378)], "der", "rs2", (405, 372, "start"), 0),
    "rs2_mem":  ([(420, 378), (420, 440), (705, 440)], "der", "rs2_data", (560, 434, "middle"), 0),
    "pc_alu":   ([(150, 288), (212, 288), (212, 246), (458, 246), (458, 326), (470, 326)], "der",
                 "pc (AUIPC)", (340, 240, "middle"), 0),
    "pc4":      ([(212, 288), (212, 490), (862, 490), (862, 432), (890, 432)], "der",
                 "pc + 4 (JAL, JALR)", (560, 484, "middle"), 0),
    "a":        ([(498, 314), (550, 314)], "der", "", None, 0),
    "b":        ([(498, 384), (550, 384)], "der", "", None, 0),
    "alu_y":    ([(630, 330), (668, 330)], "", "alu_result", (667, 348, "middle"), 0),
    "alu_bus":  ([(668, 330), (705, 330)], "der", "", None, 0),
    "alu_wb":   ([(668, 330), (668, 262), (862, 262), (862, 352), (890, 352)], "der", "", None, 0),
    "flags":    ([(615, 300), (615, 160)], "arr", "flags", (622, 215, "start"), 1),
    "taken":    ([(600, 110), (600, 60), (130, 60), (130, 110)], "aba",
                 "branch_taken", (480, 54, "middle"), 1),
    "store":    ([(760, 395), (760, 346)], "arr", "store_data", (753, 375, "end"), 0),
    "d_bus":    ([(820, 318), (842, 318), (842, 585)], "aba",
                 "d_addr, d_wdata, d_we", (850, 548, "start"), 0),
    "d_rdata":  ([(735, 585), (735, 455)], "arr", "d_rdata", (728, 548, "end"), 0),
    "load":     ([(820, 412), (890, 412)], "der", "", None, 0),
    "wb":       ([(922, 390), (958, 390), (958, 515), (232, 515), (232, 390), (250, 390)], "der",
                 "rd_data", (560, 509, "middle"), 0),
}


def datapath(activos=None, pasos=None, etiquetas=True, clase="datapath", titulo="Camino de datos"):
    """activos=None dibuja todo igual; con una lista, atenua lo demas."""
    def estado(nombre):
        return "" if activos is None else (" activo" if nombre in activos else " apagado")

    desconocidos = set(activos or ()) - set(BLOQUES) - set(CABLES)
    if desconocidos:
        error(f"datapath: no existen {sorted(desconocidos)}")
    s = caja(14, 14, 972, 512, "borde", 10)
    if etiquetas:
        s += texto(972, 36, "núcleo: misiri_top", "rotulo", "end")
        s += texto(470, 640, "fuera del núcleo", "rotulo")
    orden = sorted(CABLES, key=lambda c: activos is not None and c in activos)
    for nombre in orden:
        puntos, punta, etiqueta, lugar, control = CABLES[nombre]
        k = "cable" + (" control" if control else "") + estado(nombre)
        s += f'<polyline class="{k}" points="{" ".join(f"{x},{y}" for x, y in puntos)}"/>'
        if punta:
            s += flecha(*puntos[-1], punta, "punta" + estado(nombre))
        if etiquetas and etiqueta:
            s += texto(lugar[0], lugar[1], etiqueta, "cablenom", lugar[2])
    for nombre, (x, y, w, h, rotulo, grupo) in BLOQUES.items():
        k = f"bloque {grupo}{estado(nombre)}"
        if nombre == "alu":
            s += (f'<path class="{k}" d="M{x} {y}L{x+w} {y+28}L{x+w} {y+h-28}L{x} {y+h}'
                  f'L{x} {y+h/2+14}L{x+14} {y+h/2}L{x} {y+h/2-14}Z"/>')
        else:
            s += caja(x, y, w, h, k, 14 if nombre.startswith("mux") else 4)
        if clase != "mapa":
            dy = 24 if nombre == "decode" else h / 2 + 5
            s += texto(x + w / 2 + (6 if nombre == "alu" else 0), y + dy, rotulo, "bloquenom" + estado(nombre))
    for i, (x, y) in enumerate(pasos or (), 1):
        s += f'<circle cx="{x}" cy="{y}" r="13" class="paso"/>' + texto(x, y + 5, i, "pasonum")
    return svg(1000, 664, s, clase, titulo)


# Donde se pone cada numero de paso
LUGARES = {
    "fetch": (95, 440), "decode": (250, 100), "regs": (400, 275), "alu": (594, 404),
    "wb": (906, 470), "fin": (232, 455), "pc": (70, 215), "bus": (842, 366), "dmem": (735, 520),
    "align": (820, 452), "store": (705, 398), "flags": (615, 230), "branch": (660, 110), "pcmux": (150, 110),
}


# ------------------------------------------------------------------ puertos de un modulo
def describir(archivo, cuerpo):
    notas = dict(re.findall(r"^\s*(\w+)\s*:\s*(.+?)\s*$", cuerpo, re.M))
    lista = puertos(archivo)
    faltan = [n for _, _, n in lista if n not in notas]
    sobran = set(notas) - {n for _, _, n in lista}
    if faltan or sobran:
        error(f"{archivo}: puertos sin describir {faltan}, descritos que no existen {sorted(sobran)}")
    modulo = pathlib.Path(archivo).stem
    entradas = [p for p in lista if p[0] == "input"]
    salidas = [p for p in lista if p[0] == "output"]
    n = max(len(entradas), len(salidas))
    alto, paso, x0, w = n * 19 + 34, 19, 120, 132
    grupo = "memoria" if modulo in ("imem", "dmem", "memory_controller") else "nucleo"
    s = caja(x0, 4, w, alto - 8, f"bloque {grupo}", 5) + texto(x0 + w / 2, 21, modulo, "bloquenom")
    for lado, grupo_p in (("e", entradas), ("s", salidas)):
        for i, (_, ancho, nombre) in enumerate(grupo_p):
            y = 40 + i * paso
            grueso = "bus" if ancho > 1 else "hilo"
            if lado == "e":
                s += f'<line x1="{x0-32}" y1="{y}" x2="{x0-7}" y2="{y}" class="{grueso}"/>'
                s += flecha(x0, y, "der", "punta") + texto(x0 - 37, y + 4, nombre, "puerto", "end")
                s += texto(x0 + 6, y + 4, ancho if ancho > 1 else "", "ancho", "start")
            else:
                x = x0 + w
                s += f'<line x1="{x}" y1="{y}" x2="{x+25}" y2="{y}" class="{grueso}"/>'
                s += flecha(x + 32, y, "der", "punta") + texto(x + 37, y + 4, nombre, "puerto", "start")
                s += texto(x - 6, y + 4, ancho if ancho > 1 else "", "ancho", "end")
    dibujo = svg(370, alto, s, "puertos", f"Puertos de {modulo}")
    activo = {"regfile_32x32": "regfile"}.get(modulo, modulo)
    lugar = (set(BLOQUES) - {"imem", "dmem"}) if modulo == "misiri_top" else \
            {"imem", "dmem"} if modulo == "memory_controller" else \
            {activo}
    mapa = datapath(lugar, etiquetas=False, clase="mapa", titulo=f"Lugar de {modulo}")
    filas = "".join(
        f'<tr><td><code>{n}</code></td><td>{"entra" if d == "input" else "sale"}</td><td>{a}</td><td>{notas[n]}</td></tr>'
        for d, a, n in lista)
    return (f'<div class="modulo"><div class="figs">{dibujo}{mapa}</div></div>'
            f'<table class="senales"><thead><tr><th>Señal</th><th></th><th>Bits</th><th>Para qué</th></tr></thead>'
            f'<tbody>{filas}</tbody></table>')


def macros(archivo):
    filas = re.findall(r"^`define[ \t]+(\w+)[ \t]+(\S+)", leer(archivo), re.M)
    celdas = "".join(f"<div><code>{n}</code> <span>{v}</span></div>" for n, v in filas)
    return f'<div class="macros">{celdas}</div>'


# -------------------------------------------------------------- formatos de instruccion
def campos(definicion, valor=None):
    """definicion: 'nombre:bits:tipo ...' de izquierda (bit 31) a derecha (bit 0)."""
    s, alto_bit, x, W = "", 31, 0, 31.25
    binario = f"{int(valor, 16):032b}" if valor else None
    for campo in definicion.split():
        nombre, bits, tipo = campo.rsplit(":", 2)
        bits = int(bits)
        w, bajo = bits * W, alto_bit - bits + 1
        s += caja(x + 1, 18, w - 2, 34, f"campo {tipo}", 3)
        s += texto(x + w / 2, 40, nombre.replace("_", " "), "camponom")
        s += texto(x + 3, 13, alto_bit, "bit", "start") if bits > 1 else texto(x + w / 2, 13, bajo, "bit")
        if bits > 1:
            s += texto(x + w - 3, 13, bajo, "bit", "end")
        if binario:
            s += texto(x + w / 2, 70, binario[31 - alto_bit:32 - bajo], "binario")
        x, alto_bit = x + w, bajo - 1
    if alto_bit != -1:
        error(f"el formato '{definicion}' no suma 32 bits")
    return svg(1000, 78 if valor else 56, s, "campos", "Campos de la instrucción")


INMEDIATOS = {  # que bit de la instruccion va a cada bit del inmediato, del 31 al 0
    "I": [31] * 21 + list(range(30, 19, -1)),
    "S": [31] * 21 + list(range(30, 24, -1)) + list(range(11, 6, -1)),
    "B": [31] * 20 + [7] + list(range(30, 24, -1)) + list(range(11, 7, -1)) + ["0"],
    "U": list(range(31, 11, -1)) + ["0"] * 12,
    "J": [31] * 12 + list(range(19, 11, -1)) + [20] + list(range(30, 20, -1)) + ["0"],
}


def inmediatos():
    s, W, x0 = "", 29.6, 50
    for i in range(32):
        s += texto(x0 + i * W + W / 2, 14, 31 - i, "bit")
    for fila, (tipo, bits) in enumerate(INMEDIATOS.items()):
        assert len(bits) == 32
        y = 22 + fila * 32
        s += texto(22, y + 19, tipo, "bloquenom")
        for i, b in enumerate(bits):
            signo = b == 31 and i + 1 < 32 and bits[i + 1] == 31
            k = "relleno" if b == "0" else "signo" if signo else "dato"
            s += caja(round(x0 + i * W + 1, 1), y, W - 2, 28, f"campo {k}", 2)
            s += texto(round(x0 + i * W + W / 2, 1), y + 19, b, "bitnum")
    return svg(1000, 184, s, "campos", "Cómo se arma cada inmediato")


# ------------------------------------------------------------------------ figuras fijas
def capas():
    s = caja(6, 6, 988, 438, "zona alrededor", 12) + texto(24, 32, "ALREDEDOR: no se sintetiza, o todavía no existe", "zonanom", "start")
    for i, (a, b) in enumerate((("tb/", "pruebas"), ("constrs/", "pines y reloj"), ("scripts/", "Vivado y este PDF"),
                                ("rtl/CORE/", "proyecto de Vivado"), ("rtl/board/", "top de la placa (fase 3)"))):
        x = 24 + i * 193
        s += caja(x, 372, 180, 56, "bloque alrededor" + (" futuro" if i == 4 else "")) + texto(x + 90, 396, a, "bloquenom") + texto(x + 90, 416, b, "nota")
    s += caja(24, 46, 952, 306, "zona memoria", 12) + texto(42, 72, "MEMORIAS Y SU CONTROLADOR: al otro lado de los buses", "zonanom", "start")
    for x, n, t in ((42, "imem", "programa"), (372, "memory_controller", "reparte direcciones"), (702, "dmem", "datos")):
        s += caja(x, 280, 256, 56, "bloque memoria") + texto(x + 128, 304, n, "bloquenom") + texto(x + 128, 324, t, "nota")
    s += caja(42, 86, 916, 146, "zona nucleo", 12) + texto(60, 112, "NÚCLEO: misiri_top y lo que instancia", "zonanom", "start")
    grupos = (("frontend/", "pc_reg  pc_mux", "branch_unit"), ("control/", "decode", "imm_gen"),
              ("backend/", "alu", "regfile_32x32"), ("memory/", "lsu_align", "lsu_bus_if"), ("common/", "instructions.v", "imm_types.v"))
    for i, (g, a, b) in enumerate(grupos):
        x = 60 + i * 178
        s += caja(x, 126, 168, 92, "bloque nucleo") + texto(x + 84, 148, g, "bloquenom") + texto(x + 84, 176, a, "nota") + texto(x + 84, 198, b, "nota")
    for x, t in ((170, "bus de instrucciones: i_addr, i_rdata"), (830, "bus de datos: d_addr, d_wdata, d_we, d_rdata")):
        s += f'<line x1="{x}" y1="240" x2="{x}" y2="272" class="bus"/>' + flecha(x, 280, "aba", "punta") + flecha(x, 232, "arr", "punta")
        s += texto(x + 12 if x < 500 else x - 12, 260, t, "nota", "start" if x < 500 else "end")
    return svg(1000, 450, s, "capas", "Qué es el núcleo y qué no")


def ciclo(definicion):
    """Barras de los tramos del camino mas lento. definicion: lineas 'tramo | ns'."""
    tramos = [(a.strip(), float(b)) for a, b in (l.split("|") for l in definicion.strip().splitlines())]
    total = sum(t for _, t in tramos)
    x0, ancho, esc = 330, 560, 560 / (int(total) + 1)
    alto = len(tramos) * 30 + 34
    s, t0 = "", 0
    for t in range(0, int(total) + 2, 2):
        x = x0 + t * esc
        s += f'<line x1="{x:.1f}" y1="4" x2="{x:.1f}" y2="{alto-24}" class="reja"/>' + texto(f"{x:.1f}", alto - 6, t, "eje")
    for i, (nombre, t) in enumerate(tramos):
        y = 10 + i * 30
        s += texto(x0 - 12, y + 14, nombre, "tramo", "end")
        s += caja(round(x0 + t0 * esc + 1, 1), y, round(t * esc - 2, 1), 18, "barra", 3)
        s += texto(round(x0 + (t0 + t) * esc + 8, 1), y + 14, f"{t:.1f}", "tramo", "start")
        t0 += t
    s += texto(x0 + ancho + 24, alto - 6, "ns", "eje", "start")
    return svg(1000, alto, s, "ciclo", "Tiempo de cada tramo del camino más lento")


def hilos():
    s, W, x0 = "", 62, 320
    casos = (("1 hilo (hoy)", ["todo"], 1), ("2 hilos", ["F  leer", "X  todo lo demás"], 2),
             ("3 hilos", ["F  leer", "X  decodificar y operar", "M  dato y escribir"], 3))
    y = 34
    for i in range(10):
        s += texto(x0 + i * W + W / 2, 16, f"ciclo {i+1}" if i == 0 else i + 1, "eje")
    for nombre, etapas, n in casos:
        s += texto(0, y + 17, nombre, "bloquenom", "start")
        for e, etapa in enumerate(etapas):
            s += texto(x0 - 10, y + e * 30 + 17, etapa, "nota", "end")
            for c in range(10):
                if c < e:
                    continue
                h, vuelta = (c - e) % n, (c - e) // n + 1
                s += caja(x0 + c * W + 1, y + e * 30, W - 2, 26, f"hilo{h}", 3)
                s += texto(x0 + c * W + W / 2, y + e * 30 + 18, f"{'ABC'[h]}{vuelta}", "hilonom")
        y += len(etapas) * 30 + 18
    return svg(960, y - 8, s, "hilos", "Qué hilo ocupa cada etapa en cada ciclo")


def ruta():
    pasos = (("Monociclo", "1 hilo", "verificado", "hecho"), ("Hilos intercalados", "2 o 3 en un núcleo", "prototipo medido", "probado"),
             ("Varios núcleos", "red con turnos fijos", "propuesta", "idea"), ("Chiplets", "mensajes con plazo fijo", "propuesta", "idea"))
    s = ""
    for i, (a, b, c, k) in enumerate(pasos):
        x = 4 + i * 252
        s += caja(x, 6, 220, 84, f"etapa {k}", 8) + texto(x + 110, 32, a, "bloquenom") + texto(x + 110, 54, b, "nota") + texto(x + 110, 76, c, "estado")
        if i < 3:
            s += f'<line x1="{x+222}" y1="48" x2="{x+242}" y2="48" class="bus"/>' + flecha(x + 250, 48, "der", "punta")
    return svg(1000, 96, s, "ruta", "Ruta de escalamiento")


# --------------------------------------------------------------------------- armado
def tabla(m):
    """Filas con columnas separadas por '|'; la primera es el encabezado. **texto** es negrita."""
    clase = atributos(m.group(1)).get("clase", "")
    filas = [[c.strip() for c in l.split("|")] for l in m.group(2).strip().splitlines()]
    if len({len(f) for f in filas}) != 1:
        error(f"tabla con filas de distinto largo: {filas[0]}")
    # Que "senal = valor" no se parta al final de un renglon
    filas = [[re.sub(r"</code> = (?=\S)", "</code>&nbsp;=&nbsp;", c) for c in f] for f in filas]

    def fila(celdas, e):
        return "<tr>" + "".join(f"<{e}>{re.sub(r'[*]{2}(.+?)[*]{2}', r'<strong>\1</strong>', c)}</{e}>" for c in celdas) + "</tr>"
    return (f'<table class="{clase}"><thead>{fila(filas[0], "th")}</thead>'
            f'<tbody>{"".join(fila(f, "td") for f in filas[1:])}</tbody></table>')


def atributos(s):
    return dict(re.findall(r'(\w+)="([^"]*)"', s))


def armar():
    fuente = (DOC / "arquitectura.html").read_text(encoding="utf-8")
    fuente = re.sub(r"<!--.*?-->", "", fuente, flags=re.S)
    estilo = (DOC / "estilo.css").read_text(encoding="utf-8")
    fuente = fuente.replace('<link rel="stylesheet" href="estilo.css">', f"<style>{estilo}</style>")
    descritos = set(re.findall(r'<(?:puertos|macros)\s+archivo="([^"]+)"', fuente))
    existentes = {p.relative_to(RAIZ).as_posix() for p in (RAIZ / "rtl").rglob("*.v")
                  if "CORE" not in p.relative_to(RAIZ / "rtl").parts}
    if existentes - descritos:
        error(f"archivos de rtl/ sin seccion en el documento: {sorted(existentes - descritos)}")

    def un_datapath(m):
        a = atributos(m.group(1))
        activos = a["activo"].split() if "activo" in a else None
        pasos = [LUGARES[p] for p in a.get("pasos", "").split()]
        return datapath(activos, pasos, etiquetas=activos is None, titulo=a.get("titulo", "Camino de datos"))

    def unos_campos(m):
        a = atributos(m.group(1))
        return campos(a["def"], a.get("valor"))

    hoy = datetime.date.today()
    version = (RAIZ / "version.txt").read_text(encoding="utf-8").strip()
    for patron, f in (
        (r"<datapath\b([^>]*)></datapath>", un_datapath),
        (r'<puertos archivo="([^"]+)">(.*?)</puertos>', lambda m: describir(m.group(1), m.group(2))),
        (r'<macros archivo="([^"]+)"></macros>', lambda m: macros(m.group(1))),
        (r"<campos\b([^>]*)></campos>", unos_campos),
        (r"<tabla\b([^>]*)>(.*?)</tabla>", tabla),
        (r"<inmediatos></inmediatos>", lambda m: inmediatos()),
        (r"<capas></capas>", lambda m: capas()),
        (r"<ciclo>(.*?)</ciclo>", lambda m: ciclo(m.group(1))),
        (r"<hilos></hilos>", lambda m: hilos()),
        (r"<ruta></ruta>", lambda m: ruta()),
        (r"\{\{version\}\}", lambda m: version),
        (r"\{\{fecha\}\}", lambda m: f"{hoy.day} de {MESES[hoy.month - 1]} de {hoy.year}"),
    ):
        fuente = re.sub(patron, f, fuente, flags=re.S)
    return fuente


def navegador():
    candidatos = [os.environ.get("CHROME", "")]
    for base in ("PROGRAMFILES", "PROGRAMFILES(X86)", "LOCALAPPDATA"):
        raiz = os.environ.get(base, "")
        candidatos += [raiz + r"\Google\Chrome\Application\chrome.exe", raiz + r"\Microsoft\Edge\Application\msedge.exe"]
    candidatos += [shutil.which(n) or "" for n in ("google-chrome", "chromium", "chrome", "msedge")]
    for c in candidatos:
        if c and pathlib.Path(c).is_file():
            return c
    error("no se encontro Chrome ni Edge; su ruta se puede poner en la variable CHROME")


def exportar_svg():
    """Los dos diagramas que muestra el README, como archivos sueltos."""
    estilo = (DOC / "estilo.css").read_text(encoding="utf-8")
    raiz = re.search(r":root \{.*?\}", estilo, re.S).group(0)
    reglas = re.sub(r"/\*.*?\*/", "", estilo.split("/* diagramas */")[1], flags=re.S)
    for nombre, dibujo in (("camino_de_datos", datapath()), ("capas", capas())):
        fondo = f'<style>{raiz}{reglas}</style><rect width="100%" height="100%" fill="#fff"/>'
        suelto = re.sub(r"(<svg [^>]*>)", lambda m: m.group(1) + fondo, dibujo, count=1)
        (DOC / f"{nombre}.svg").write_text(suelto + "\n", encoding="utf-8", newline="\n")


def main():
    pagina = armar()
    exportar_svg()
    salida = DOC / "arquitectura.pdf"
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        armado, pdf = pathlib.Path(tmp) / "arquitectura.html", pathlib.Path(tmp) / "salida.pdf"
        armado.write_text(pagina, encoding="utf-8")
        r = subprocess.run(
            [navegador(), "--headless=new", "--disable-gpu", "--no-first-run", "--no-default-browser-check",
             f"--user-data-dir={tmp}/perfil", "--no-pdf-header-footer", f"--print-to-pdf={pdf}", armado.as_uri()],
            capture_output=True, text=True, timeout=180)
        if not pdf.exists():
            error("el navegador no genero el PDF\n" + r.stderr)
        try:
            shutil.copyfile(pdf, salida)
        except PermissionError:
            error(f"no se puede escribir {salida}: cierra el PDF si lo tienes abierto")
    print(f"{salida.relative_to(RAIZ)}: {salida.stat().st_size // 1024} KiB")


if __name__ == "__main__":
    main()
