"""Entrena el modelo de sw/programas/modelo.c con otro texto.

Uso:  python sw/modelo/entrenar.py mi_texto.txt mi_modelo.c [segundos]

Necesita un gcc para la PC (el de Vivado sirve: tps/mingw/.../bin) en el PATH o en la variable CC. El texto va en UTF-8, y
con 100 mil letras ya sale algo; con 200 segundos aprende y con 600 mejora. Deja un programa listo para compilar en MISIRI.exe.
"""
import os
import re
import subprocess
import sys
import tempfile
import unicodedata
from pathlib import Path

AQUI = Path(__file__).resolve().parent


def limpiar(t):
    """A las 30 letras que conoce la red: de la a a la z, espacio, punto, coma y renglón"""
    t = "".join(c for c in unicodedata.normalize("NFD", t.lower()) if unicodedata.category(c) != "Mn")
    parrafos = []
    for p in t.split("\n"):
        p = re.sub(r"[^a-z., ]", " ", re.sub(r"[;:()]", ",", p))
        p = re.sub(r"([.,])[.,]+", r"\1", re.sub(r" ([.,])", r"\1", re.sub(r" +", " ", p))).strip(" ,")
        if len(p) > 40:
            parrafos.append(p)
    return parrafos


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    parrafos = limpiar(Path(sys.argv[1]).read_text(encoding="utf-8"))
    if sum(map(len, parrafos)) < 20000:
        sys.exit("El texto es muy corto: hacen falta al menos 20 mil letras, en párrafos de más de 40.")
    segundos = sys.argv[3] if len(sys.argv) > 3 else "200"
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        # Un párrafo de cada 20 dice cuándo parar, y otro, qué tan bien quedó: la red nunca aprende de ellos
        for nombre, son in (("aprende", lambda k: k not in (7, 17)), ("escoge", lambda k: k == 7), ("prueba", lambda k: k == 17)):
            (d / nombre).write_text("\n".join(p for i, p in enumerate(parrafos) if son(i % 20)), encoding="ascii", newline="\n")
        subprocess.run([os.environ.get("CC", "gcc"), "-O3", "-march=native", "-ffast-math", "-fopenmp", "-w", "-o", d / "red.exe", AQUI / "red.c"], check=True)
        subprocess.run([d / "red.exe", d / "aprende", d / "escoge", d / "prueba", d / "pesos.h", segundos, str(max(1, (os.cpu_count() or 2) - 2)), "0.4"], check=True)
        escalas, tablas = (d / "pesos.h").read_text(encoding="utf-8").split("static const", 1)
    programa = (AQUI.parent / "programas" / "modelo.c").read_text(encoding="utf-8").split("\n// Lo que aprendió\n")[0]
    for linea in escalas.splitlines():                      # #define EW 0.0123f
        programa = re.sub(rf"(?m)^{' '.join(linea.split()[:2])} .*$", linea, programa)
    Path(sys.argv[2]).write_text(programa + "\n// Lo que aprendió\nstatic const" + tablas, encoding="utf-8", newline="\r\n")
    print("Listo:", sys.argv[2])


if __name__ == "__main__":
    main()
