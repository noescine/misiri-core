"""Lee rtl/ para el documento: puertos de cada modulo y con quien se conecta cada uno.

No es un compilador de Verilog: entiende el estilo de este repositorio (un modulo por archivo,
puertos en la cabecera e instancias con .puerto(expresion)).
"""
import pathlib
import re

RAIZ = pathlib.Path(__file__).resolve().parents[2]
ID = re.compile(r"(?<![\w`'$.])[A-Za-z_]\w*")
RESERVADAS = set("wire reg signed input output assign always if else begin end case casez endcase default for "
                 "posedge negedge or generate endgenerate genvar integer localparam parameter initial".split())


def sin_comentarios(ruta):
    return re.sub(r"//.*", "", ruta.read_text(encoding="utf-8"))


def ids(expresion):
    """Los nombres de senales de una expresion, sin constantes ni macros."""
    return {n for n in ID.findall(re.sub(r"\d*'[sS]?[bdhBDH][0-9a-fA-FxXzZ_?]+", " ", expresion)) if n not in RESERVADAS}


def clog2(n):
    return max(n - 1, 0).bit_length()


class Modulo:
    def __init__(self, ruta):
        self.archivo = ruta.relative_to(RAIZ).as_posix()
        texto = sin_comentarios(ruta)
        m = re.search(r"\bmodule\s+(\w+)\s*(?:#\s*\((.*?)\)\s*)?\((.*?)\)\s*;(.*)\bendmodule", texto, re.S)
        self.nombre, parametros, cabecera, self.cuerpo = m.groups()
        valores = {n: int(v) for n, v in re.findall(r"parameter\s+(?:\[[^\]]*\]\s*)?(\w+)\s*=\s*(\d+)\s*(?:,|$|\s)", parametros or "")}

        def valor(e):
            return int(eval(e.replace("$clog2", "clog2"), {"__builtins__": {}, "clog2": clog2}, valores))
        self.puertos = [(d, (valor(a), valor(b)) if a else None, n) for d, a, b, n in re.findall(
            r"\b(input|output)\s+(?:wire|reg)?\s*(?:signed\s*)?(?:\[([^\]:]+):([^\]]+)\])?\s*(\w+)", cabecera)]
        self.direccion = {n: d for d, _, n in self.puertos}
        self.instancias, self.locales = [], {}

    def analiza(self, modulos):
        """Instancias y, para cada senal propia, de que otras depende."""
        resto = self.cuerpo
        for nombre, m in modulos.items():
            for inst in re.finditer(rf"\b{nombre}\s+(?:#\s*\((?:[^()]|\([^()]*\))*\)\s*)?(\w+)\s*\((\s*\..*?)\)\s*;", resto, re.S):
                self.instancias.append((m, self.conexiones_de(inst.group(2))))
            resto = re.sub(rf"\b{nombre}\s+(?:#\s*\((?:[^()]|\([^()]*\))*\)\s*)?\w+\s*\(\s*\..*?\)\s*;", " ", resto, flags=re.S)

        def depende(izquierda, derecha):
            for n in ids(re.sub(r"\[[^\]]*\]", "", izquierda)):
                self.locales.setdefault(n, set()).update(ids(derecha) | ids(" ".join(re.findall(r"\[([^\]]*)\]", izquierda))))
        for bloque in re.findall(r"\balways\b.*?(?=\balways\b|\bassign\b|\bwire\b|\bgenerate\b|\bgenvar\b|\Z)", resto, re.S):
            destinos = re.findall(r"(?:^|;|\bbegin\b|:|\)|\belse\b)\s*(\{[^{}]*\}|\w+(?:\[[^\]]*\])*)\s*<?=(?!=)", bloque)
            for d in destinos:
                depende(d, bloque)
        for izq, der in re.findall(r"\bassign\s+(\{[^}]*\}|\w+(?:\s*\[[^\]]*\])*)\s*=(.*?);", resto, re.S):
            depende(izq, der)
        for izq, der in re.findall(r"\bwire\s+(?:signed\s+)?(?:\[[^\]]*\]\s*)?(\w+)\s*=(.*?);", resto, re.S):
            depende(izq, der)

    @staticmethod
    def conexiones_de(texto):
        """{puerto: expresion} de '.a(x), .b(f(y))'."""
        salida, i = {}, 0
        while True:
            m = re.compile(r"\.(\w+)\s*\(").search(texto, i)
            if not m:
                return salida
            nivel, j = 1, m.end()
            while nivel:
                nivel += {"(": 1, ")": -1}.get(texto[j], 0)
                j += 1
            salida[m.group(1)], i = texto[m.end():j - 1], j


def leer():
    """{nombre: Modulo} de todo rtl/."""
    modulos = {}
    for ruta in sorted((RAIZ / "rtl").rglob("*.v")):
        if "CORE" not in ruta.parts and re.search(r"^\s*module\b", sin_comentarios(ruta), re.M):
            m = Modulo(ruta)
            modulos[m.nombre] = m
    for m in modulos.values():
        m.analiza(modulos)
    return modulos


def vecinos(modulos, nombre):
    """{puerto: modulos con los que se conecta}, siguiendo la logica que haya en medio."""
    yo, salida = modulos[nombre], {}
    for padre in modulos.values():
        for m, conexiones in padre.instancias:
            if m is not yo:
                continue
            for puerto, expresion in conexiones.items():
                hallados, vistos = set(), set()

                def origen(n):
                    if n in vistos:
                        return
                    vistos.add(n)
                    if padre.direccion.get(n) == "input":
                        hallados.add(padre.nombre)
                    for otro, con in padre.instancias:
                        if con is not conexiones and any(otro.direccion[p] == "output" and n in ids(e) for p, e in con.items()):
                            hallados.add(otro.nombre)
                    for k in padre.locales.get(n, ()):
                        origen(k)

                def destino(n):
                    if n in vistos:
                        return
                    vistos.add(n)
                    if padre.direccion.get(n) == "output":
                        hallados.add(padre.nombre)
                    for otro, con in padre.instancias:
                        if con is not conexiones and any(otro.direccion[p] == "input" and n in ids(e) for p, e in con.items()):
                            hallados.add(otro.nombre)
                    for k, usa in padre.locales.items():
                        if n in usa:
                            destino(k)
                for n in ids(expresion):
                    (origen if yo.direccion[puerto] == "input" else destino)(n)
                salida.setdefault(puerto, set()).update(hallados or {padre.nombre})
    return salida


if __name__ == "__main__":
    todos = leer()
    for nombre in todos:
        print(nombre)
        con = vecinos(todos, nombre)
        for d, rango, p in todos[nombre].puertos:
            print(f"    {d:6s} {p:14s} {rango or ''!s:10s} {', '.join(sorted(con.get(p, ()))) or '-'}")
