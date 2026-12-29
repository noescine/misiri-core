"""Convierte tus piezas en compuertas de verdad y dice cuántas son, cuánto ocupan y cuál es el camino más largo.

  python3 sintesis.py                       la calculadora completa, con lo que hay en laboratorios/
  python3 sintesis.py alu                   una pieza, con las que lleva adentro
  python3 sintesis.py alu --solucion        lo mismo, con la pieza ya hecha

Usa Yosys, que viene en OSS CAD Suite, y las celdas de 130 nm de IHP (licencia Apache 2.0): su lista se baja sola la primera vez.
"""
import json
import pathlib
import re
import shutil
import subprocess
import sys

AQUI = pathlib.Path(__file__).resolve().parent
CELDAS = "build/sg13g2_stdcell_typ_1p20V_25C.lib"
DE_DONDE = "https://raw.githubusercontent.com/IHP-GmbH/IHP-Open-PDK/main/ihp-sg13g2/libs.ref/sg13g2_stdcell/lib/" + CELDAS[6:]
# Cómo busca ABC las compuertas: simplifica, las escoge, les da tamaño y mide el camino más largo
RECETA = "strash;ifraig;scorr;dc2;dch,-f;map,-B,0.9;topo;buffer,-c;upsize,-c;dnsize,-c;stime,-p"


def yosys(piezas, arriba, junto):
    """Regresa la cuenta de compuertas por módulo y lo que imprimió; con junto, deshace los módulos y todo queda en uno."""
    fuentes = [f"{piezas}/{f.name}" for f in sorted((AQUI / piezas).glob("*.v"))]
    if arriba == "calculadora":
        fuentes.append("build/programa.v")
    r = subprocess.run(["yosys", "-p", f"""
        read_verilog -Ipruebas {" ".join(fuentes)}
        synth -nordff {"-flatten" if junto else ""} -top {arriba}
        dfflibmap -liberty {CELDAS}
        abc -liberty {CELDAS} -script +{RECETA}
        opt_clean
        tee -q -o build/cuenta.json stat -json -liberty {CELDAS}
    """], cwd=AQUI, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode:
        sys.exit("\n".join(l for l in (r.stdout + r.stderr).splitlines() if "ERROR" in l) or r.stderr)
    return json.loads((AQUI / "build" / "cuenta.json").read_text(encoding="utf-8"))["modules"], r.stdout


def cifras(modulos, nombre):
    """Compuertas, registros y área de un módulo, sin contar los que lleva adentro."""
    tipos = modulos[nombre].get("num_cells_by_type", {})
    celdas = {c: n for c, n in tipos.items() if c.startswith("sg13g2_")}
    adentro = sum(n * modulos["\\" + c]["area"] for c, n in tipos.items() if "\\" + c in modulos)
    return sum(celdas.values()), sum(n for c, n in celdas.items() if "_df" in c), modulos[nombre].get("area", 0) - adentro


def main(que):
    for salida in sys.stdout, sys.stderr:
        salida.reconfigure(encoding="utf-8")
    if not shutil.which("yosys"):
        sys.exit("No encuentro yosys. Abre la consola con start.bat de OSS CAD Suite, o corre antes su environment")
    piezas = "solucion" if "--solucion" in que else "laboratorios"
    arriba = ([q for q in que if q != "--solucion"] or ["calculadora"])[0]
    (AQUI / "build").mkdir(exist_ok=True)
    if not (AQUI / CELDAS).exists():
        print("Bajando la lista de celdas de IHP")
        subprocess.run(["curl", "-fsSL", "-o", AQUI / CELDAS, DE_DONDE], check=True)    # curl: el Python de la suite no trae https
    if arriba == "calculadora":
        subprocess.run([sys.executable, "ensamblador.py", f"{piezas}/calculadora.asm", "build/programa.v"], cwd=AQUI, check=True)

    print(f"{'Pieza':14}{'Compuertas':>11}{'Registros':>11}{'Área (µm²)':>12}")
    por_pieza, _ = yosys(piezas, arriba, False)
    for nombre in sorted(por_pieza, key=lambda m: -cifras(por_pieza, m)[2]):
        n, ff, area = cifras(por_pieza, nombre)
        if n:
            print(f"{nombre.lstrip(chr(92)):14}{n:11,}{ff:11,}{area:12,.0f}")

    junta, dicho = yosys(piezas, arriba, True)
    n, ff, area = cifras(junta, "\\" + arriba)
    print(f"{'Todo junto':14}{n:11,}{ff:11,}{area:12,.0f}")
    camino = re.findall(r"ABC: Path\s+\d+ --.*?(sg13g2_\w+).*?Df =\s*([\d.]+)", dicho)
    if not camino:
        print("\nTodavía no hay compuertas que medir: la pieza está vacía")
        return
    puntas = re.findall(r"(?:Start|End)-point = \w+ \(\\?(.*?)\)\.", dicho)[-2:]
    de, a = ("un registro" if p[0] == "$" else re.sub(r" |\bu_", "", p) for p in puntas)
    print(f"\nCamino más largo: {float(camino[-1][1]) / 1000:.2f} ns y {len(camino)} compuertas, de {de} a {a}")
    print("Faltan los cables, que todavía no existen, y lo que tardan los propios registros")


if __name__ == "__main__":
    main(sys.argv[1:])
