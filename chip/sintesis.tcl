# -----------------------------------------------------------------------------
# sintesis.tcl: del Verilog a las compuertas de IHP con Yosys, en chip/red.v. Se corre desde la raíz del repo, con
# PDK_ROOT puesto: yosys -c chip/sintesis.tcl. LibreLane sigue desde ahí.
#
# - Las recetas de LibreLane tratan todo el circuito como un solo bloque: apuran el camino más largo, que tiene
#   40 ns, y a lo demás le quitan velocidad para ahorrar área. Aquí cada grupo se apura por su cuenta: lo que va de
#   la instrucción a la memoria de datos o a una constante, que tiene medio ciclo; lo del reloj de la imagen, y el
#   resto. Aparte, lo que junta cada pareja de memorias de datos, para que quede entero y junto a ellas, y lo último
#   antes de la memoria del programa, que le da la dirección de cada mitad del ciclo: ahí se apoya chip.sdc.
# - Sin el abc general de synth, que convierte los sumadores en cadenas de acarreo.
# - Sin amplificadores: los pone OpenROAD, cuando ya sabe a qué distancia está cada cosa.
# -----------------------------------------------------------------------------
yosys -import
set pdk $::env(PDK_ROOT)/ihp-sg13g2
set bib $pdk/libs.ref/sg13g2_stdcell/lib/sg13g2_stdcell_slow_1p08V_125C.lib
set receta "+strash;ifraig;scorr;&get,-n;&if,-g,-K,6;&dch,-f;&if,-g,-K,6;&dch,-f;&nf;&put;topo;upsize;dnsize;stime,-p"

# Los archivos y las memorias son los de config.yaml
set f [open chip/config.yaml]; set config [read $f]; close $f
foreach {- v} [regexp -all -inline -line {^- dir::(\S+\.v)} $config] { foreach w [glob chip/$v] { read_verilog -sv $w } }
foreach {- v} [regexp -all -inline {vh: \[pdk_dir::(\S+)\]} $config] { read_verilog -sv -lib -D FUNCTIONAL $pdk/$v }
read_verilog -sv -lib $pdk/libs.ref/sg13g2_io/verilog/sg13g2_io.v
read_liberty -lib -ignore_miss_func $bib

hierarchy -check -top misiri_chip
setattr -unset keep w:*                          ;# Son para Vivado
setattr -set hierconn 1 misiri_chip/w:*.clk_2    ;# misiri_chip se lo da a imem por su nombre
synth -top misiri_chip -flatten -booth -noabc -extra-map +/choices/sklansky.v
techmap -map $pdk/libs.tech/librelane/sg13g2_stdcell/latch_map.v
dfflibmap -liberty $bib
opt_clean -purge
check -assert                                    ;# Antes de setundef, que a lo suelto le pone 0
select -set parejas w:*.u_dmem.pareja* %cie* {t:$_*} %i
select -set turno t:RM_IHPSG13_1P_8192x32* {%ci1:+[A_ADDR]} %ci1 {t:$_*} %i
select -set medio t:RM_IHPSG13_1P_2048x64* t:RM_IHPSG13_1P_8192x32* %u %ci1 %cie* {t:$_*} %i @parejas %d @turno %d
select -set video w:u_completo.clk_pixel %co1 %ci1 %cie* {t:$_*} %i @medio %d @parejas %d @turno %d
select -set resto {t:$_*} @medio %d @video %d @parejas %d @turno %d
foreach {g n} {parejas 500 turno 13 medio 1000 video 1000 resto 1000} { select -assert-min $n @$g; abc -liberty $bib -script $receta @$g }

setundef -zero
hilomap -hicell sg13g2_tiehi L_HI -locell sg13g2_tielo L_LO
splitnets
opt_clean -purge
check -mapped -assert
stat -liberty $bib
write_verilog -noattr -noexpr -nohex -nodec -defparam chip/red.v
