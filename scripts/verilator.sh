#!/usr/bin/env bash
# Corre las pruebas de tb/, y las de la SDRAM y el puente del chip, con Verilator 5, sin Vivado: todas, o solo las que se nombren.
#
#   bash scripts/verilator.sh [prueba...]
#
# Casi todas prueban al azar, así que cada una se repite con otra semilla hasta completar 20 segundos.
# SEMILLA es la primera (1 si no se dice): con la misma, la prueba se repite igual. Lo que imprime cada
# una queda en build/verilator_<prueba>/sal.txt. Termina con error si alguna falla.
cd "$(dirname "$0")/.." || exit 1
mkdir -p build
[ $# -gt 0 ] || set -- $(basename -s .sv tb/tb_*.sv chip/tb_{sdram,puente}.sv)
malas=0
for t; do
    d=build/verilator_$t
    if ! verilator --binary --timing --relative-includes -j 0 -Wno-fatal -Wno-lint -y tb -y rtl $(printf -- '-y %s ' rtl/*/) -y chip \
        --top-module "$t" -Mdir "$d" "$PWD"/*/"$t.sv" tb/xilinx.v > "$d.txt" 2>&1; then
        echo "$t: FALLA, no compila"; tail -n 30 "$d.txt"; malas=$((malas + 1)); continue
    fi
    n=0; fin=$((SECONDS + 20))
    while :; do
        s=$((${SEMILLA:-1} + n)); n=$((n + 1))
        (cd "$d" && "./V$t" "+verilator+seed+$s" > sal.txt 2>&1)
        if ! grep -q "RESULTADO: OK" "$d/sal.txt"; then
            echo "$t: FALLA con la semilla $s"; tail -n 30 "$d/sal.txt"; malas=$((malas + 1)); break
        fi
        if ((SECONDS >= fin)); then echo "$t: bien, con $n semillas"; break; fi
    done
done
exit $((malas > 0))
