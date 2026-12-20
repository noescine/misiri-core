"""Compila los programas de sw/programas.

Uso:  python scripts/sw/compilar.py [programa ...]

Deja sw/hex/<programa>.hex, que es lo que cargan las pruebas, y en build/sw el .elf y un
listado con las instrucciones. Los .hex se versionan: para simular no hace falta compilador.

Los programas en C llevan sw/arranque.S y sw/misiri.c; los de ensamblador van solos.
El compilador se busca en la variable RISCV_GCC, en el PATH y donde lo instala ESP-IDF.
"""
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[2]
SW, OBJ, HEX = RAIZ / "sw", RAIZ / "build" / "sw", RAIZ / "sw" / "hex"
OPCIONES = ["-march=rv32im_zicsr_zfinx", "-mabi=ilp32", "-O2", "-ffreestanding", "-fno-math-errno",
            "-fno-tree-loop-distribute-patterns", "-nostdlib", "-Wall", "-Wextra", "-Werror",
            "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections,--no-warn-rwx-segments",
            f"-I{SW}", f"-T{SW / 'enlace.ld'}"]
NOMBRES = ["riscv32-esp-elf-gcc", "riscv32-unknown-elf-gcc", "riscv64-unknown-elf-gcc", "riscv-none-elf-gcc"]


def buscar_gcc():
    candidatos = [os.environ.get("RISCV_GCC")] + [shutil.which(n) for n in NOMBRES]
    esp = Path(os.environ.get("IDF_TOOLS_PATH", "C:/Espressif")) / "tools" / "riscv32-esp-elf"
    for exe in ("riscv32-esp-elf-gcc.exe", "riscv32-esp-elf-gcc"):
        candidatos += sorted(esp.glob(f"*/riscv32-esp-elf/bin/{exe}"), reverse=True)
    for c in candidatos:
        if c and Path(c).exists():
            return str(c)
    sys.exit("No encontré un compilador de RISC-V. Pon su ruta en la variable RISCV_GCC.")


def herramienta(gcc, nombre):
    """objcopy y objdump están junto a gcc, con el mismo prefijo."""
    g = Path(gcc)
    return str(g.with_name(g.name.replace("gcc", nombre)))


def correr(*orden):
    r = subprocess.run([str(x) for x in orden], stdout=subprocess.PIPE)
    if r.returncode:
        sys.exit(r.returncode)                           # El error ya salió en pantalla
    return r.stdout


def escribir_hex(datos, salida):
    """Una palabra de 32 bits por renglón."""
    datos += bytes(-len(datos) % 4)
    palabras = struct.unpack(f"<{len(datos) // 4}I", datos)
    salida.write_text("".join(f"{p:08x}\n" for p in palabras), encoding="ascii", newline="\n")


def compilar(gcc, fuente):
    nombre = fuente.stem
    elf, binario = OBJ / f"{nombre}.elf", OBJ / f"{nombre}.bin"
    fuentes = [fuente] if fuente.suffix == ".S" else [SW / "arranque.S", SW / "misiri.c", fuente]
    correr(gcc, *OPCIONES, *fuentes, "-o", elf)
    correr(herramienta(gcc, "objcopy"), "-O", "binary", elf, binario)
    (OBJ / f"{nombre}.lst").write_bytes(correr(herramienta(gcc, "objdump"), "-d", elf))

    escribir_hex(binario.read_bytes(), HEX / f"{nombre}.hex")
    print(f"{nombre:16s} {binario.stat().st_size:6d} bytes")


def main():
    gcc = buscar_gcc()
    OBJ.mkdir(parents=True, exist_ok=True)
    HEX.mkdir(parents=True, exist_ok=True)
    fuentes = sorted([*(SW / "programas").glob("*.c"), *(SW / "programas").glob("*.S")], key=lambda f: f.stem)
    pedidos = sys.argv[1:]
    for f in fuentes:
        if not pedidos or f.stem in pedidos:
            compilar(gcc, f)


if __name__ == "__main__":
    main()
