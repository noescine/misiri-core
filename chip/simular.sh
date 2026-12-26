#!/usr/bin/env bash
# Los programas de sw/ en el chip, sobre su RTL y sobre su red de compuertas: los ciclos, lo que imprimen y la huella de
# todas las patas deben ser iguales. Después, la red otra vez, encendiendo con basura: ahí las patas empiezan distinto,
# pero los programas deben imprimir lo mismo. Al final deja en build/chip/*.saif cuánto cambia cada cable al calcular
# (mandelbrot) y al dibujar (cuadro, que aquí copia una imagen de ruido), para consumo.tcl.
#
#   PDK_ROOT=... bash chip/simular.sh red.v
#
# Con Verilator 5 y Yosys. Cada celda sale de su función en la biblioteca de IHP; las memorias y las patas, de sus modelos.
set -e
red=$(realpath "$1"); cd "$(dirname "$0")"
programas=basico,enteros,funciones,flotantes,trampas,tiempos,temporizador,flash,raros,ensamblador,mandelbrot,sha256
ihp=$PDK_ROOT/ihp-sg13g2/libs.ref; d=$PWD/../build/chip; mkdir -p "$d"

yosys -q -p "read_liberty -ignore_miss_func $ihp/sg13g2_stdcell/lib/sg13g2_stdcell_typ_1p20V_25C.lib; opt_clean; write_verilog -noattr $d/celdas.v"
echo 'module bondpad_70x70_novias (input wire pad); endmodule' >> "$d/celdas.v"      # La soldadura, que trae la red final
# Los archivos y las memorias son los de config.yaml
rtl=$(sed -n 's/^- dir:://p' config.yaml)
memorias=$(sed -n "s#^ *vh: \[pdk_dir::libs.ref\(.*\)\].*#$ihp\1#p" config.yaml)
# La del programa da lo suyo 3 ns después de su reloj, no en el mismo instante: ahí el núcleo todavía guarda lo anterior
sed 's/dr_r *<= */dr_r <= #3 /' $ihp/sg13g2_sram/verilog/RM_IHPSG13_1P_core_behavioral.v > "$d/programa.v"
modelos="$d/programa.v $(ls $ihp/sg13g2_sram/verilog/RM_IHPSG13_{1P_core_behavioral_bm_bist,2P_core_behavioral_bm_bist_ideal}.v)"
armar() {
    verilator --binary --timing -j 0 -Wno-fatal -Wno-lint --relative-includes -I../tb --x-initial unique +define+FUNCTIONAL --top-module tb_chip \
        -Mdir "$d/$1" "${@:2}" tb_chip.sv memoria_sdram.sv $memorias $modelos $ihp/sg13g2_io/verilog/sg13g2_io.v > "$d/$1.txt" 2>&1 || { tail -n 30 "$d/$1.txt"; exit 1; }
}
correr() { "$d/$1/Vtb_chip" +hex=../sw/hex/ +huellas="$d/huellas.txt" "${@:3}" | grep -v "^- " > "$d/$2.txt" || true; }
armar rtl $rtl "$d/celdas.v"             # misiri_chip lleva unas celdas puestas a mano
armar red --trace-saif --trace-underscore +define+COMPUERTAS --output-split 4000 --output-split-cfuncs 400 "$red" "$d/celdas.v"

correr rtl sobre_rtl +programas=$programas
correr red con_ceros +verilator+rand+reset+0
correr red con_basura +verilator+rand+reset+2 +verilator+seed+${SEMILLA:-1}
cat "$d/sobre_rtl.txt"
grep -q "tb_chip: OK" "$d/sobre_rtl.txt"
diff "$d/sobre_rtl.txt" "$d/con_ceros.txt"
diff <(grep -vE "huella|tb_chip:" "$d/sobre_rtl.txt") <(grep -vE "huella|tb_chip:" "$d/con_basura.txt")
echo "== Las compuertas y el RTL hacen lo mismo"

for p in "mandelbrot 40000" "cuadro 1400000"; do          # cuadro espera dos cuadros antes de dibujar
    echo "$p 0" > "$d/huellas.txt"
    correr red "${p% *}" +saif="$d/${p% *}.saif" +verilator+rand+reset+2
    # Verilator pone como duración todo lo simulado, y lo medido son 10,000 ciclos de 36.168 ns
    sed -i 's/(DURATION [0-9]*)/(DURATION 361680000)/' "$d/${p% *}.saif"
done
