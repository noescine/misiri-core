"""Corre la prueba de cada laboratorio y dice si está aprobado o en qué caso falla.

  python3 probar.py                         todos, con lo que hay en laboratorios/
  python3 probar.py 3                       solo el 3, con lo que imprime y lo que Verilator ve raro
  python3 probar.py --solucion [3]          lo mismo, con las piezas ya hechas de solucion/ (el proyecto final no la tiene)
  python3 probar.py 3 --ondas               guarda además todas las señales de la prueba, para verlas con gtkwave
  python3 probar.py calculadora "12+34="    aprieta esas teclas en tu calculadora y dibuja el display
  python3 probar.py corre suma.asm          corre un programa tuyo en el Chapulín ya resuelto y dice qué hizo cada instrucción
  python3 probar.py misiri ../sw/hex/basico.hex    lo mismo en MISIRI, con el Verilog de rtl/, y cuántos ciclos tardó cada una

Necesita Icarus Verilog (iverilog y vvp), que viene en OSS CAD Suite.
"""
import os
import pathlib
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

import ensamblador

AQUI = pathlib.Path(__file__).resolve().parent
PROCESADOR = ["chapulin", "decode", "pc", "regfile", "alu", "sumador"]
LABORATORIOS = [                      # Número, nombre, prueba y archivos que usa
    (1, "Compuertas con transistores", "tb_compuertas", ["compuertas"]),
    (2, "Siete segmentos", "tb_siete", ["siete"]),
    (3, "Sumador y ALU", "tb_alu", ["sumador", "alu"]),
    (4, "Registros", "tb_regfile", ["regfile"]),
    (5, "Cerradura", "tb_cerradura", ["cerradura"]),
    (6, "Contador de programa", "tb_pc", ["pc"]),
    (7, "Control", "tb_decode", ["decode"]),
    (8, "El procesador", "tb_chapulin", PROCESADOR),
    (9, "La calculadora", "tb_calculadora", ["calculadora", "siete", *PROCESADOR]),
    (10, "Proyecto final", "tb_chapulin", PROCESADOR),    # La misma prueba del 8, con PROYECTO definido
]


def correr(piezas, numero, *mas, ondas=False):
    """Devuelve lo que imprimió la prueba."""
    _, _, prueba, archivos = LABORATORIOS[numero - 1]
    antes = ""
    armado = AQUI / "build" / piezas.name
    fuentes = [AQUI / "pruebas" / f"{prueba}.v", *(piezas / f"{a}.v" for a in archivos)]
    if "calculadora" in archivos:     # Su programa se traduce y se vuelve un circuito más
        programa = armado / "programa.v"
        try:
            palabras = ensamblador.ensamblar((piezas / "calculadora.asm").read_text(encoding="utf-8"), ["ESPERA=15"])
        except (ensamblador.Error, OSError) as e:
            return f"calculadora.asm: {e}"
        programa.write_text(ensamblador.en_verilog(palabras, "calculadora.asm"), encoding="utf-8", newline="\n")
        antes = f"calculadora.asm: {len(palabras)} de 256 instrucciones\n"
        fuentes.append(programa)
    if ondas:                         # Un módulo más, que guarda todo lo que se mueve en la prueba
        guarda = armado / "ondas.v"
        guarda.write_text(f'module ondas; initial begin $dumpfile("build/{piezas.name}/{numero}.fst"); $dumpvars(0, {prueba}); end endmodule\n')
        fuentes.append(guarda)
    for f in fuentes:
        if not f.exists():
            return f"No existe {f.relative_to(AQUI)}"
    salida = armado / f"{numero}.vvp"
    r = subprocess.run(["iverilog", "-g2012", "-Wall", "-Wno-timescale", *["-DPROYECTO"][:numero == 10], "-I", AQUI / "pruebas",
                        "-o", salida, *fuentes], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode:
        return r.stderr.replace(str(AQUI), "").strip() + "\nNo compila"
    r = subprocess.run(["vvp", "-n", salida, *["-fst"][:ondas], *mas], cwd=AQUI, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return antes + re.sub(r"^FST info.*\n", "", r.stdout + r.stderr, flags=re.M).rstrip()


def avisos(piezas, numero):
    """Lo que Verilator ve raro en las piezas, aunque la prueba pase. No reclama lo que está sin usar: puede ser lo que falta."""
    verilator = shutil.which("verilator_bin")
    if not verilator:
        return []
    r = subprocess.run([verilator, "--lint-only", "-Wall", "-Wno-UNUSED", "-Wno-UNDRIVEN", "-Wno-DECLFILENAME", "-Wno-MULTITOP", "-Wno-VARHIDDEN",
                        f"-I{AQUI / 'pruebas'}", *(piezas / f"{a}.v" for a in LABORATORIOS[numero - 1][3] if a != "calculadora")],
                       env={**os.environ, "VERILATOR_ROOT": str(pathlib.Path(verilator).parents[1] / "share" / "verilator")},
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
    return [f"aviso: {pathlib.Path(archivo).name}, línea {linea}: {que}" for archivo, linea, que in
            re.findall(r"^%Warning-\w+: (.+?):(\d+):\d+: (.+)", r.stderr, re.M)]


def corre(programa):
    """Enseña un renglón por instrucción que se ejecuta: dónde estaba, qué decía y qué cambió."""
    armado = AQUI / "build"
    try:
        palabras = ensamblador.ensamblar(programa.read_text(encoding="utf-8"))
    except (ensamblador.Error, OSError) as e:
        sys.exit(f"{programa.name}: {e}")
    (armado / "programa.v").write_text(ensamblador.en_verilog(palabras, programa.name), encoding="utf-8", newline="\n")
    fuentes = [AQUI / "pruebas" / "tb_corre.v", armado / "programa.v", *(AQUI / "solucion" / f"{a}.v" for a in PROCESADOR)]
    subprocess.run(["iverilog", "-g2012", "-I", AQUI / "pruebas", "-o", armado / "corre.vvp", *fuentes], check=True)
    pasos = subprocess.run(["vvp", "-n", armado / "corre.vvp"], capture_output=True, text=True, check=True).stdout.splitlines()
    print("pc  código  instrucción         qué pasó")
    for paso in pasos:
        aqui, codigo, sale, rd, c, z, sigue = paso.upper().split()
        op, d, n = codigo
        if op in "01234" or codigo[0::2] in ("50", "51") or op == "8":
            hizo = f"R{int(d, 16)} = {rd}   Z = {z}" + (f"   C = {c}" if op in "2345" else "")
        elif op == "5" and n in "23":
            hizo = f"C = {c}"
        elif op == "9":
            hizo = f"sale {sale} por la salida {int(d, 16)}"
        elif op in "67":
            hizo = "nada: esa instrucción no existe"
        elif sigue == aqui:
            hizo = "se queda aquí"
        elif int(sigue, 16) == int(aqui, 16) + 1:
            hizo = "no brinca"
        else:
            hizo = f"brinca a {sigue}"
        print(f"{aqui}   {codigo}   {palabras[int(aqui, 16)][1] if int(aqui, 16) < len(palabras) else '(nada)':20}{hizo}")
    print(f"{len(pasos)} instrucciones" + (", y sigue" if len(pasos) == 300 else ""))


def misiri(programa):
    """Lo mismo en MISIRI. Cada módulo está en un archivo con su nombre: iverilog los encuentra solo."""
    if not programa.exists():
        sys.exit(f"No existe {programa}")
    rtl, salida = AQUI.parent / "rtl", AQUI / "build" / "misiri.vvp"
    if subprocess.run(["iverilog", "-g2012", "-grelative-include", "-I", rtl, "-y", rtl, *(f"-y{d}" for d in rtl.glob("*/")),
                       "-o", salida, AQUI / "pruebas" / "tb_misiri.v"]).returncode:
        sys.exit("No compila")
    r = subprocess.run(["vvp", "-n", salida, f"+programa={programa.name}"], cwd=programa.parent, capture_output=True, text=True, encoding="utf-8")
    print(re.sub(r"^WARNING.*\n", "", r.stdout, flags=re.M), end="")     # Avisa que el programa no llena la memoria


def main(que):
    for salida in sys.stdout, sys.stderr:
        salida.reconfigure(encoding="utf-8")
    if not shutil.which("iverilog"):
        sys.exit("No encuentro iverilog. Abre la consola con start.bat de OSS CAD Suite, o corre antes su environment")
    piezas = AQUI / ("solucion" if "--solucion" in que else "laboratorios")
    (AQUI / "build" / piezas.name).mkdir(parents=True, exist_ok=True)
    ondas = "--ondas" in que
    que = [q for q in que if q not in ("--solucion", "--ondas")]
    if que[:1] == ["corre"]:
        corre(pathlib.Path(que[1]))
        return
    if que[:1] == ["misiri"]:
        misiri(pathlib.Path(que[1]))
        return
    if que[:1] == ["calculadora"]:
        print(correr(piezas, 9, "+teclas=" + que[1], ondas=ondas))
        return
    lista = [l for l in LABORATORIOS if str(l[0]) in que or not que and (l[0] < 10 or piezas.name != "solucion")]
    with ThreadPoolExecutor() as a_la_vez:
        salidas = list(a_la_vez.map(lambda l: correr(piezas, l[0], ondas=ondas), lista))
    bien = 0
    for (n, nombre, _, _), s in zip(lista, salidas):
        ultima = s.splitlines()[-1] if s else "No imprimió nada"
        bien += ultima.startswith("APROBADO")
        if que:
            print(f"--- {n}. {nombre}", *avisos(piezas, n), s, sep="\n")
        else:
            print(f"{n:2}. {nombre:30} {ultima}")
    if ondas:
        print("Para ver las señales:", *(f"gtkwave build/{piezas.name}/{l[0]}.fst" for l in lista), sep="\n  ")
    if not que:
        print(f"\n{bien} de {len(lista)} aprobados")
    sys.exit(bien != len(lista))


if __name__ == "__main__":
    main(sys.argv[1:])
