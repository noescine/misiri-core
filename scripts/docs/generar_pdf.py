"""Genera docs/arquitectura/arquitectura.pdf a partir de los capitulos, y los SVG del README.

Uso, desde la raiz del repo:   python scripts/docs/generar_pdf.py

El texto se edita en docs/arquitectura/capitulos/*.html, que se juntan en orden. Este script
rellena la version (version.txt) y la fecha, y cambia estas etiquetas por su dibujo o tabla:

  <camino>...</camino>           el camino de datos; con activo="..." resalta lo que se usa y
                                 con pasos="..." le pone numeros
  <esquema archivo="...">        como es un modulo por dentro (ver dibujo.py)
  <puertos archivo="...">        tabla de puertos: 'nombre: para que'; el ancho, la direccion y
                                 con quien se conecta cada uno salen del RTL
  <lugar archivo="...">          en que parte del camino de datos esta un modulo
  <macros archivo="...">         los `define de un archivo
  <campos def="..." valor="">    una palabra dividida en campos
  <ondas ciclos="...">           diagrama de tiempo
  <barras>                       grafica de barras
  <inmediatos>                   como se arma cada inmediato
  <tabla>                        tabla con columnas separadas por |

Se detiene si el documento y el RTL no coinciden: un archivo de rtl/ sin seccion, un puerto sin
describir, sin dibujar o que no se conecta con nada. Necesita Chrome o Edge; nada que instalar.
"""
import datetime
import html
import os
import pathlib
import re
import shutil
import subprocess
import tempfile

import dibujo
import rtl
from dibujo import error

RAIZ = rtl.RAIZ
DOC = RAIZ / "docs" / "arquitectura"
MESES = ("enero febrero marzo abril mayo junio julio agosto septiembre octubre "
         "noviembre diciembre").split()
MODULOS = rtl.leer()
POR_ARCHIVO = {m.archivo: m for m in MODULOS.values()}

# Bloque del camino de datos en el que vive cada modulo que no tiene uno con su nombre
DENTRO_DE = {"regfile_32x32": "regfile", "lzc": "fpu", "memory_controller": "reparto"}
CORTA = 10                                                   # renglones de una tabla que no se parte entre hojas


def atributos(s):
    return dict(re.findall(r'(\w+)="([^"]*)"', s))


def modulo_de(archivo):
    if archivo not in POR_ARCHIVO:
        error(f"el documento describe {archivo}, que no existe")
    return POR_ARCHIVO[archivo]


def grupo_de(modulo):
    return "memoria" if modulo.archivo.startswith("rtl/memory/") else "nucleo"


# ------------------------------------------------------------------ camino de datos
class Documento:
    camino = None                                            # definicion, del unico <camino> con contenido

    def un_camino(self, m):
        a, cuerpo = atributos(m.group(1)), m.group(2).strip()
        activos = a["activo"].split() if "activo" in a else None
        dib = dibujo.Camino(self.camino, [], "camino", activos=activos)
        for i, ref in enumerate(a.get("pasos", "").split(), 1):
            dib.paso(i, ref)
        return dib.svg(a.get("titulo", "Camino de datos"), "camino" + (" resaltado" if activos is not None else ""), fijo=False)

    def lugar(self, m):
        nombre = modulo_de(atributos(m.group(1))["archivo"]).nombre
        bloque = DENTRO_DE.get(nombre, "fpu" if nombre.startswith("fpu") else nombre)
        return dibujo.Camino(self.camino, [], "camino", activos=[bloque]).svg(f"Lugar de {nombre}", "camino mapa", fijo=False)


def un_esquema(m):
    a = atributos(m.group(1))
    if "archivo" not in a:
        return dibujo.Esquema(m.group(2), [], a.get("titulo", "figura"), a.get("grupo", "nucleo")).svg(a.get("titulo", ""))
    mod = modulo_de(a["archivo"])
    return dibujo.Esquema(m.group(2), mod.puertos, mod.nombre, grupo_de(mod)).svg(f"{mod.nombre} por dentro")


# ------------------------------------------------------------------ puertos de un modulo
def unos_puertos(m):
    mod = modulo_de(atributos(m.group(1))["archivo"])
    notas = dict(re.findall(r"^\s*(\w+)\s*:\s*(.+?)\s*$", m.group(2), re.M))
    nombres = {n for _, _, n in mod.puertos}
    if set(notas) != nombres:
        error(f"{mod.archivo}: puertos sin describir {sorted(nombres - set(notas))}, "
              f"descritos que no existen {sorted(set(notas) - nombres)}")
    con, filas = rtl.vecinos(MODULOS, mod.nombre), ""
    instanciado = any(mod is x for p in MODULOS.values() for x, _ in p.instancias)
    for d, rango, n in mod.puertos:
        if instanciado and not con.get(n):
            error(f"{mod.archivo}: {n} no se conecta con nada")
        bits = "1" if rango is None else str(rango[0] + 1) if rango[1] == 0 else f"{rango[0]}:{rango[1]}"
        hacia = ", ".join(f"<code>{v}</code>" for v in sorted(con.get(n, ()))) or "pin del sistema"
        filas += (f'<tr><td><code>{n}</code></td><td>{bits}</td><td>{"←" if d == "input" else "→"} {hacia}</td>'
                  f'<td>{notas[n]}</td></tr>')
    clase = "senales corta" if len(mod.puertos) <= CORTA else "senales"
    return (f'<table class="{clase}"><thead><tr><th>Señal</th><th>Bits</th><th>Viene de ← · va a →</th><th>Para qué</th></tr></thead>'
            f'<tbody>{filas}</tbody></table>')


def unas_macros(m):
    archivo = atributos(m.group(1))["archivo"]
    if not (RAIZ / archivo).exists():
        error(f"el documento describe {archivo}, que no existe")
    filas = re.findall(r"^`define[ \t]+(\w+)[ \t]+(\S+)", (RAIZ / archivo).read_text(encoding="utf-8"), re.M)
    return '<div class="macros">' + "".join(f"<div><code>{n}</code> <span>{v}</span></div>" for n, v in filas) + "</div>"


def una_tabla(m):
    """Filas con columnas separadas por '|'; la primera es el encabezado. **texto** es negrita."""
    clase = atributos(m.group(1)).get("clase", "")
    filas = [[c.strip() for c in l.split("|")] for l in m.group(2).strip().splitlines() if l.strip()]
    if len({len(f) for f in filas}) != 1:
        error(f"tabla con filas de distinto largo: {filas[0]}")

    filas = [[re.sub(r"[*]{2}(.+?)[*]{2}", r"<strong>\1</strong>", c) for c in f] for f in filas]
    if len(filas) - 1 <= CORTA and clase != "isa":
        clase += " corta"

    def fila(celdas, e):
        return "<tr>" + "".join(f"<{e}>{c}</{e}>" for c in celdas) + "</tr>"
    return (f'<table class="{clase}"><thead>{fila(filas[0], "th")}</thead>'
            f'<tbody>{"".join(fila(f, "td") for f in filas[1:])}</tbody></table>')


def en_una_hoja(m):
    """El titulo de un modulo, su explicacion y su dibujo no se separan entre hojas."""
    cabeza, figura, resto = m.group(2).partition("</figure>")
    return m.group(1) + (f'<div class="junto">{cabeza}{figura}</div>{resto}' if figura else cabeza) + "</section>"


# --------------------------------------------------------------------------- armado
def armar():
    capitulos = sorted((DOC / "capitulos").glob("*.html"))
    fuente = "\n".join(c.read_text(encoding="utf-8") for c in capitulos)
    fuente = re.sub(r"<!--.*?-->", "", fuente, flags=re.S)

    existentes = {p.relative_to(RAIZ).as_posix() for p in (RAIZ / "rtl").rglob("*.v") if "CORE" not in p.parts}
    for etiqueta, deben in (("puertos|macros", existentes), ("esquema", set(POR_ARCHIVO))):
        faltan = deben - set(re.findall(rf'<(?:{etiqueta})\s+archivo="([^"]+)"', fuente))
        if faltan:
            error(f"archivos de rtl/ sin <{etiqueta}> en el documento: {sorted(faltan)}")

    doc = Documento()
    definiciones = [c for _, c in re.findall(r"<camino\b([^>]*)>(.*?)</camino>", fuente, re.S) if c.strip()]
    if len(definiciones) != 1:
        error(f"debe haber un solo <camino> con contenido y hay {len(definiciones)}")
    doc.camino = definiciones[0]

    hoy = datetime.date.today()
    version = (RAIZ / "version.txt").read_text(encoding="utf-8").strip()
    for etiqueta, f in (
        ("camino", doc.un_camino), ("lugar", doc.lugar), ("esquema", un_esquema),
        ("puertos", unos_puertos), ("macros", unas_macros),
        ("ondas", lambda m: dibujo.ondas(atributos(m.group(1)), m.group(2))),
        ("barras", lambda m: dibujo.barras(atributos(m.group(1)), m.group(2))),
        ("campos", lambda m: dibujo.campos(atributos(m.group(1)))),
        ("inmediatos", lambda m: dibujo.inmediatos()),
        ("tabla", una_tabla),
    ):
        fuente = re.sub(rf"<{etiqueta}\b([^>]*)>(.*?)</{etiqueta}>", f, fuente, flags=re.S)
    fuente = re.sub(r'(<section class="modulo[^>]*>)(.*?)</section>', en_una_hoja, fuente, flags=re.S)
    # Que "senal = valor" no se parta al final de un renglon
    fuente = re.sub(r"</code> = (?=\S)", "</code>&nbsp;=&nbsp;", fuente)
    estilo = (DOC / "estilo.css").read_text(encoding="utf-8")
    pagina = f'<!DOCTYPE html><html lang="es"><head><meta charset="utf-8"><title>MISIRI Core: arquitectura</title><style>{estilo}</style></head><body>{fuente}</body></html>'
    return pagina.replace("{{version}}", version).replace("{{fecha}}", f"{hoy.day} de {MESES[hoy.month - 1]} de {hoy.year}"), doc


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


def exportar_svg(pagina):
    """Las figuras que muestra el README, como archivos sueltos: las que llevan id en el documento."""
    estilo = (DOC / "estilo.css").read_text(encoding="utf-8")
    raiz = re.search(r":root \{.*?\}", estilo, re.S).group(0)
    reglas = re.sub(r"/\*.*?\*/", "", estilo.split("/* diagramas */")[1], flags=re.S)
    for nombre in ("camino_de_datos", "capas"):
        m = re.search(rf'<figure id="{nombre}">\s*(<svg .*?</svg>)', pagina, re.S)
        if not m:
            error(f"el documento no tiene <figure id={nombre}>")
        fondo = f'<style>{raiz}{reglas}</style><rect width="100%" height="100%" fill="#fff"/>'
        suelto = re.sub(r"(<svg [^>]*>)", lambda x: re.sub(r' style="[^"]*"', "", x.group(1)) + fondo, m.group(1), count=1)
        (DOC / f"{nombre}.svg").write_text(suelto + "\n", encoding="utf-8", newline="\n")


def main():
    pagina, _ = armar()
    exportar_svg(pagina)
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
