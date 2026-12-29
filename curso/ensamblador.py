"""Traduce un programa de Chapulín a sus instrucciones de 12 bits.

  python3 ensamblador.py programa.asm programa.v [NOMBRE=valor ...]

Escribe el programa como un circuito: una tabla que recibe el pc y entrega la instrucción. Cada renglón lleva al lado
lo que decía el programa. Si algo está mal escrito, dice en qué renglón y no escribe nada. Un NOMBRE=valor le gana al
que esté en el programa.

Un programa es un renglón por instrucción; lo que va después de ; es comentario:

  X0 = R0                nombre para un registro o un número
  otra:  ADI X0, 1       etiqueta: nombre para esta dirección
         JNZ otra
"""
import pathlib
import re
import sys

# Mnemónico: primera letra en hexadecimal y qué lleva después. r es un registro, n un número de 0 a 15, d una dirección
# y lo que ya es una letra en hexadecimal va tal cual
INSTRUCCIONES = {
    "MOV": ("0", "r", "r"), "LDI": ("1", "r", "n"), "ADD": ("2", "r", "r"), "SUB": ("3", "r", "r"), "ADI": ("4", "r", "n"),
    "DAA": ("5", "r", "0"), "DAS": ("5", "r", "1"), "CLC": ("5", "0", "2"), "STC": ("5", "0", "3"), "RET": ("5", "0", "4"),
    "IN": ("8", "r", "n"), "OUT": ("9", "n", "r"),
    "JMP": ("A", "d"), "JZ": ("B", "d"), "JNZ": ("C", "d"), "JC": ("D", "d"), "JNC": ("E", "d"), "CALL": ("F", "d"),
}


class Error(Exception):
    pass


def valor(texto, tipo, nombres):
    """Lo que vale un operando, en hexadecimal."""
    texto = nombres.get(texto, texto)
    if tipo == "r":
        m = re.fullmatch(r"R(\d+)", texto)
        if not m or int(m[1]) > 15:
            raise Error(f"{texto} no es un registro")
        return f"{int(m[1]):X}"
    tope = 15 if tipo == "n" else 255
    try:
        v = int(texto, 0)
    except ValueError:
        raise Error(f"no existe {texto}") from None
    if not 0 <= v <= tope:
        raise Error(f"{texto} no cabe: va de 0 a {tope}")
    return f"{v:0{1 if tipo == 'n' else 2}X}"


def ensamblar(texto, fijos=()):
    """Lista de (instrucción en hexadecimal, lo que decía el renglón)."""
    nombres, lineas = {}, []
    fijos = dict(f.split("=") for f in fijos)
    for n, renglon in enumerate(texto.splitlines(), 1):    # Primera pasada: nombres y direcciones
        codigo = renglon.split(";")[0].strip()
        m = re.fullmatch(r"(\w+)\s*=\s*(\w+)", codigo)
        if m:
            nombres[m[1]] = fijos.get(m[1], nombres.get(m[2], m[2]))
            continue
        while m := re.match(r"(\w+):\s*", codigo):
            nombres[m[1]] = str(len(lineas))
            codigo = codigo[m.end():]
        if codigo:
            lineas.append((n, codigo))
    if len(lineas) > 256:
        raise Error(f"son {len(lineas)} instrucciones y caben 256")
    palabras = []
    for n, codigo in lineas:                               # Segunda: cada instrucción
        try:
            nombre, *resto = codigo.split(None, 1)
            if nombre.upper() not in INSTRUCCIONES:
                raise Error(f"no hay instrucción {nombre}")
            forma = INSTRUCCIONES[nombre.upper()]
            datos = [d.strip() for d in resto[0].split(",")] if resto else []
            if len(datos) != sum(t in "rnd" for t in forma[1:]):
                raise Error(f"{nombre} lleva {sum(t in 'rnd' for t in forma[1:])} datos")
            datos = iter(datos)
            palabras.append((forma[0] + "".join(valor(next(datos), t, nombres) if t in "rnd" else t for t in forma[1:]), codigo))
        except Error as e:
            raise Error(f"renglón {n}: {e}") from None
    return palabras


def en_verilog(palabras, origen):
    filas = "\n".join(f"        8'h{i:02X}: instr = 12'h{p};      // {codigo}" for i, (p, codigo) in enumerate(palabras))
    return f"""`timescale 1ns / 1ps
// programa: {origen}, traducido por ensamblador.py. No se edita a mano
module programa (
    input  wire [7:0]  pc,
    output reg  [11:0] instr
);
    always @(*) case (pc)
{filas}
        default: instr = 12'h000;
    endcase
endmodule
"""


if __name__ == "__main__":
    for salida in sys.stdout, sys.stderr:
        salida.reconfigure(encoding="utf-8")
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    entra, sale = map(pathlib.Path, sys.argv[1:3])
    try:
        palabras = ensamblar(entra.read_text(encoding="utf-8"), sys.argv[3:])
    except Error as e:
        sys.exit(f"{entra.name}: {e}")
    sale.write_text(en_verilog(palabras, entra.name), encoding="utf-8", newline="\n")
    print(f"{entra.name}: {len(palabras)} de 256 instrucciones")
