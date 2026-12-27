"""Compila CoreMark para MISIRI, sin copiarlo aquí ni cambiarle nada.

Uso:  git clone https://github.com/eembc/coremark build/coremark
      python scripts/sw/coremark.py build/coremark
      build\\MISIRI.exe --cargar COM3 build\\sw\\coremark.hex

Lo único propio es lo que CoreMark deja a cada quien, los tres huecos de su carpeta barebones: el reloj es mcycle, las
letras salen con imprimir_car y no hay nada que encender. coremark.hex es la corrida que se reporta y
coremark_valida.hex la segunda que piden sus reglas; tardan 11 segundos cada una en la placa.
"""
import re
import sys
from pathlib import Path

from compilar import OBJ, OPCIONES, SW, biblioteca, buscar_gcc, correr, escribir_hex, herramienta

BANDERAS = "-O2 -funroll-all-loops -mbranch-cost=1"
VUELTAS = 2500                                           # Las reglas piden 10 segundos o más


def llenar(fuente, *huecos):
    """Cambia cada #error de un archivo de barebones, con sus renglones de texto, por lo de MISIRI."""
    texto = fuente.read_text(encoding="utf-8")
    for hueco in huecos:
        texto, n = re.subn(r"#error\b(?:.*\\\r?\n)*.*", hueco, texto, count=1)
        if not n:
            sys.exit(f"{fuente} no es el que conozco: le falta un #error.")
    (OBJ / fuente.name).write_text('#include "misiri.h"\n' + texto, encoding="utf-8", newline="\n")
    return OBJ / fuente.name


def main():
    if len(sys.argv) != 2 or not Path(sys.argv[1], "core_main.c").exists():
        sys.exit(__doc__)
    cm = Path(sys.argv[1]).resolve()
    OBJ.mkdir(parents=True, exist_ok=True)
    propios = [llenar(cm / "barebones" / "core_portme.c", "return leer_csr(mcycle);", ""),
               llenar(cm / "barebones" / "ee_printf.c", "imprimir_car(c);")]
    suyos = [cm / f"core_{x}.c" for x in ("list_join", "main", "matrix", "state", "util")]
    gcc = buscar_gcc()
    for nombre, corrida in ("coremark", "PERFORMANCE_RUN"), ("coremark_valida", "VALIDATION_RUN"):
        elf, binario = OBJ / f"{nombre}.elf", OBJ / f"{nombre}.bin"
        correr(gcc, *[x for x in OPCIONES if not x.startswith("-W") or "gc-sections" in x], *BANDERAS.split(),
               f"-I{cm}", f"-I{cm / 'barebones'}", f"-D{corrida}=1", f"-DITERATIONS={VUELTAS}",
               "-DTOTAL_DATA_SIZE=2000", "-DHAS_FLOAT=0", "-DHAS_TIME_H=0", "-DUSE_CLOCK=0", "-DMAIN_HAS_NOARGC=1",
               "-DCLOCKS_PER_SEC=FRECUENCIA", f'-DFLAGS_STR="{BANDERAS}"',
               SW / "arranque.S", SW / "misiri.c", *suyos, *propios, biblioteca(gcc), "-o", elf)
        correr(herramienta(gcc, "objcopy"), "-O", "binary", elf, binario)
        escribir_hex(binario.read_bytes(), OBJ / f"{nombre}.hex")
        print(f"{OBJ / nombre}.hex")


if __name__ == "__main__":
    main()
