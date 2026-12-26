# -----------------------------------------------------------------------------
# consumo.tcl: lo que gasta el chip al calcular y al dibujar, a 1.2 V y 25 °C, con lo que simular.sh vio cambiar en cada
# cable. Desde la raíz:
#
#   RED=red.v [CABLES=red.spef] PDK_ROOT=... sta -no_splash -exit chip/consumo.tcl
# -----------------------------------------------------------------------------
set ihp $::env(PDK_ROOT)/ihp-sg13g2/libs.ref
foreach l [glob $ihp/sg13g2_stdcell/lib/*_typ_1p20V_25C.lib $ihp/sg13g2_io/lib/*_typ_1p2V_3p3V_25C.lib $ihp/sg13g2_sram/lib/*_typ_1p20V_25C.lib] { read_liberty $l }
read_verilog $::env(RED)
link_design misiri_chip
create_clock -name clk_2     -period 20     [get_pins p_clk/p2c]
foreach p [get_pins -of_objects [get_nets c]] { if {[get_property $p direction] eq "output"} { create_generated_clock -name clk -source [get_pins p_clk/p2c] -divide_by 2 $p } }
create_clock -name clk_video -period 13.468 [get_pins p_clk_video/p2c]
set_propagated_clock [all_clocks]
set_load 12 [all_outputs]
set_input_transition 1 [all_inputs]
if { [info exists ::env(CABLES)] } { read_spef $::env(CABLES) }
foreach p {mandelbrot cuadro} {
    puts "== $p"
    read_saif -scope tb_chip/dut build/chip/$p.saif
    report_activity_annotation
    report_power
}
