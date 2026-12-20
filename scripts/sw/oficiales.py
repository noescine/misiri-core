"""Ensambla riscv-tests, las pruebas que publica la organización de RISC-V.

Uso:  git clone --recursive https://github.com/riscv-software-src/riscv-tests <carpeta>
      python scripts/sw/oficiales.py <carpeta>

Deja en build/oficiales lo que carga tb/tb_oficiales.sv. Desde entonces, el modo sim de
build.tcl las corre junto con las demás. El código de las pruebas no se modifica: solo cambian
las direcciones (sw/oficiales/enlace.ld) y los registros de las flotantes (sw/oficiales/zfinx.h).
"""
import re
import sys
from pathlib import Path

from compilar import RAIZ, SW, buscar_gcc, correr, escribir_hex, herramienta

SALIDA = RAIZ / "build" / "oficiales"
GRUPOS = ("rv32ui", "rv32um", "rv32uf", "rv32mi")
NO_APLICAN = {                                           # Prueban algo que MISIRI no tiene
    "rv32ui-fence_i": "programas que se reescriben mientras corren",
    "rv32ui-ma_data": "accesos mal alineados sin trampa",
    "rv32mi-breakpoint": "puntos de parada en el circuito",
    "rv32mi-pmpaddr": "protección de memoria",
    "rv32mi-zicntr": "contadores para el modo usuario",
}


def ensamblar(gcc, pruebas, grupo, nombre):
    """Devuelve el renglón de lista.txt: grupo, prueba y dirección donde escribe su resultado."""
    base = SALIDA / f"{grupo}-{nombre}"
    elf = base.with_suffix(".elf")
    correr(gcc, "-march=rv32im_zicsr_zfinx", "-mabi=ilp32", "-mcmodel=medany", "-nostdlib", "-nostartfiles",
           "-Wl,--no-warn-rwx-segments", *(["-include", SW / "oficiales" / "zfinx.h"] if grupo == "rv32uf" else []),
           f"-I{pruebas / 'env' / 'p'}", f"-I{pruebas / 'isa' / 'macros' / 'scalar'}",
           f"-T{SW / 'oficiales' / 'enlace.ld'}", pruebas / "isa" / grupo / f"{nombre}.S", "-o", elf)
    for memoria, secciones in (("imem", (".text.init", ".text")), ("dmem", (".tohost", ".data"))):
        binario = base.with_suffix(".bin")
        correr(herramienta(gcc, "objcopy"), "-O", "binary", *(x for s in secciones for x in ("-j", s)), elf, binario)
        escribir_hex(binario.read_bytes(), base.with_suffix(f".{memoria}.hex"))
    simbolos = correr(herramienta(gcc, "nm"), elf).decode()
    tohost = re.search(r"^(\w+) \w tohost\b", simbolos, re.M).group(1)
    return f"{grupo} {nombre} {tohost}\n"


def main():
    if len(sys.argv) != 2 or not (Path(sys.argv[1]) / "env" / "p" / "riscv_test.h").exists():
        sys.exit(__doc__)
    pruebas, gcc, lista = Path(sys.argv[1]).resolve(), buscar_gcc(), ""
    SALIDA.mkdir(parents=True, exist_ok=True)
    for grupo in GRUPOS:
        fuente = (pruebas / "isa" / grupo / "Makefrag").read_text()
        for nombre in re.search(rf"{grupo}_sc_tests\s*=((?:.*\\\n)*.*)", fuente).group(1).replace("\\", " ").split():
            motivo = NO_APLICAN.get(f"{grupo}-{nombre}")
            if motivo:
                print(f"{grupo}-{nombre} no aplica: {motivo}")
            else:
                lista += ensamblar(gcc, pruebas, grupo, nombre)
    (SALIDA / "lista.txt").write_text(lista, encoding="ascii", newline="\n")
    print(f"{lista.count(chr(10))} pruebas en {SALIDA.relative_to(RAIZ)}")


if __name__ == "__main__":
    main()
