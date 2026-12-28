"""Corre la prueba de cada laboratorio y dice si está aprobado o en qué caso falla.

  python3 probar.py                         todos, con lo que hay en laboratorios/
  python3 probar.py 3                       solo el 3, con lo que imprime
  python3 probar.py --solucion [3]          lo mismo, con las piezas ya hechas de solucion/ (el proyecto final no la tiene)
  python3 probar.py calculadora "12+34="    aprieta esas teclas en tu calculadora y dibuja el display

Necesita Icarus Verilog (iverilog y vvp), que viene en OSS CAD Suite.
"""
import pathlib
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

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


def correr(piezas, numero, *mas):
    """Devuelve lo que imprimió la prueba."""
    _, _, prueba, archivos = LABORATORIOS[numero - 1]
    antes = ""
    armado = AQUI / "build" / piezas.name
    fuentes = [AQUI / "pruebas" / f"{prueba}.v", *(piezas / f"{a}.v" for a in archivos)]
    if "calculadora" in archivos:     # Su programa se traduce y se vuelve un circuito más
        programa = armado / "programa.v"
        r = subprocess.run([sys.executable, AQUI / "ensamblador.py", piezas / "calculadora.asm", programa, "ESPERA=15"],
                           capture_output=True, text=True, encoding="utf-8")
        if r.returncode:
            return r.stdout + r.stderr
        antes = r.stdout
        fuentes.append(programa)
    for f in fuentes:
        if not f.exists():
            return f"No existe {f.relative_to(AQUI)}"
    salida = armado / f"{numero}.vvp"
    r = subprocess.run(["iverilog", "-g2012", "-Wall", "-Wno-timescale", *["-DPROYECTO"][:numero == 10], "-I", AQUI / "pruebas",
                        "-o", salida, *fuentes], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode:
        return r.stderr.replace(str(AQUI), "").strip() + "\nNo compila"
    r = subprocess.run(["vvp", "-n", salida, *mas], capture_output=True, text=True, encoding="utf-8", errors="replace")
    return antes + (r.stdout + r.stderr).rstrip()


def main(que):
    sys.stdout.reconfigure(encoding="utf-8")
    if not shutil.which("iverilog"):
        sys.exit("No encuentro iverilog. Abre la consola con start.bat de OSS CAD Suite, o corre antes su environment")
    piezas = AQUI / ("solucion" if "--solucion" in que else "laboratorios")
    (AQUI / "build" / piezas.name).mkdir(parents=True, exist_ok=True)
    que = [q for q in que if q != "--solucion"]
    if que[:1] == ["calculadora"]:
        print(correr(piezas, 9, "+teclas=" + que[1]))
        return
    lista = [l for l in LABORATORIOS if str(l[0]) in que or not que and (l[0] < 10 or piezas.name != "solucion")]
    with ThreadPoolExecutor() as a_la_vez:
        salidas = list(a_la_vez.map(lambda l: correr(piezas, l[0]), lista))
    bien = 0
    for (n, nombre, _, _), s in zip(lista, salidas):
        ultima = s.splitlines()[-1] if s else "No imprimió nada"
        bien += ultima.startswith("APROBADO")
        if que:
            print(f"--- {n}. {nombre}\n{s}")
        else:
            print(f"{n:2}. {nombre:30} {ultima}")
    if not que:
        print(f"\n{bien} de {len(lista)} aprobados")
    sys.exit(bien != len(lista))


if __name__ == "__main__":
    main(sys.argv[1:])
