# -----------------------------------------------------------------------------
# chip.sdc: los relojes de misiri_chip y los tiempos de sus patas, en ns y pF.
#
# - clk_2 y clk_video entran por sus patas; clk, el del núcleo, es clk_2 a la mitad; m_clk y clk_rgb son clk_video al
#   revés, ya en la suya. abre vale 1 en la primera mitad de clk.
# - La SDRAM (una de 133 MHz o más) y la imagen (un transmisor de DVI como el TFP410) se revisan contra el reloj que
#   sale junto con ellas. Lo demás es lento: sale antes de 15 ns y llega antes de 27, de los 36 de clk.
# -----------------------------------------------------------------------------
current_design $::env(DESIGN_NAME)
set_units -time ns
set_max_fanout $::env(MAX_FANOUT_CONSTRAINT) [current_design]

proc maneja {red} { foreach p [get_pins -of_objects [get_nets $red]] { if {[get_property $p direction] eq "output"} { return $p } }; error "nadie maneja $red" }
create_clock -name clk_2     -period 18.084 [get_pins p_clk/p2c]
create_clock -name clk_video -period 13.468 [get_pins p_clk_video/p2c]
create_generated_clock -name clk     -source [get_pins p_clk/p2c] -divide_by 2 [maneja c]
create_generated_clock -name m_clk   -source [get_pins p_clk_video/p2c] -divide_by 1 -invert [get_ports m_clk]
create_generated_clock -name clk_rgb -source [get_pins p_clk_video/p2c] -divide_by 1 -invert [get_ports clk_rgb]

# Al latch de la instrucción lo abre la red abre. Al acomodar y cablear, OpenROAD lo ve siempre abierto, como un
# amplificador (chip.yml le quita lo de latch a la celda: si no, cuenta en 0 las compuertas que le siguen): así tarda la
# quinta parte en sacar los tiempos. La excepción le dice que por ahí no pasa la constante de la segunda mitad, solo la
# instrucción de la primera. OpenSTA, que es quien los revisa al final, sí lo ve como es
set adentro {clk_2 clk clk_video}
if {[namespace exists ord]} {
    set_case_analysis 1 [get_pins */GATE]
    set latch [get_cells -of_objects [get_pins */GATE]]
    set_multicycle_path 2 -setup -start -through $latch -rise_to [get_clocks clk]
    set_multicycle_path 1 -hold  -start -through $latch -rise_to [get_clocks clk]
} else {
    create_generated_clock -name abre -source [maneja c] -edges {1 2 3} [maneja *u_imem.abre]
    lappend adentro abre
}

# La memoria del programa toma una dirección en cada subida de clk_2: a medio ciclo, la de una constante, y al final, la
# de la instrucción que sigue o la de lo que se escribe, que tienen el ciclo completo
set al_final [get_nets {*u_imem.sigue* *u_imem.w_en}]
if {[llength $al_final] != 14} { error "lo que la memoria del programa toma al final son [llength $al_final] cables" }
set_multicycle_path 2 -setup -end -through $al_final -to [get_clocks clk_2]
set_multicycle_path 1 -hold  -end -through $al_final -to [get_clocks clk_2]

# Entre clk y clk_video todo pasa por dos registros. Lo que se cuida es que los bits de una cuenta en código Gray no
# lleguen separados por más de un ciclo
set_max_delay -ignore_clock_latency 13 -from [get_clocks clk] -to [get_clocks clk_video]
set_max_delay -ignore_clock_latency 13 -from [get_clocks clk_video] -to [get_clocks clk]
set_false_path -hold -from [get_clocks clk] -to [get_clocks clk_video]
set_false_path -hold -from [get_clocks clk_video] -to [get_clocks clk]

set memoria [get_ports {m_ras_n m_cas_n m_we_n m_ba[*] m_a[*] m_dqm[*] m_dq[*]}]
set_output_delay -clock m_clk -max 1.5  $memoria
set_output_delay -clock m_clk -min -1.0 $memoria
set_input_delay  -clock m_clk -max 6.5  [get_ports {m_dq[*]}]
set_input_delay  -clock m_clk -min 2.5  [get_ports {m_dq[*]}]
# Lo que el chip escribe también entra por su propia pata, y nadie lo mira
set_false_path -from [get_clocks clk_video] -through [get_pins {p_m_dq[*]/p2c}]

set imagen [get_ports {rgb[*] de hsync vsync}]
set_output_delay -clock clk_rgb -max 1.2  $imagen
set_output_delay -clock clk_rgb -min -1.3 $imagen

set lento [get_ports {uart_tx usb_d[*] usb_rd_n usb_wr_n usb_siwu_n flash_cs_n flash_sck flash_mosi gpio[*] scl sda}]
set_output_delay -clock clk -max 21 $lento
set_output_delay -clock clk -min 0  $lento
set_input_delay  -clock clk -max 27 [get_ports {usb_d[*] flash_miso}]
set_input_delay  -clock clk -min 3  [get_ports {usb_d[*] flash_miso}]
set_false_path -from [get_ports {rst_n uart_rx usb_rxf_n usb_txe_n gpio[*] scl sda}]

set_load 10 [all_outputs]                ;# La pata de enfrente, unos 6, y 4 cm de pista
set_input_transition 1 [all_inputs]
# En la retención, un registro suelta y otro toma en el mismo flanco: lo que varíe el oscilador no cuenta
set_clock_uncertainty -setup $::env(CLOCK_UNCERTAINTY_CONSTRAINT) [all_clocks]
set_clock_uncertainty -hold 0.1 [all_clocks]
set_clock_transition $::env(CLOCK_TRANSITION_CONSTRAINT) [get_clocks $adentro]
set_timing_derate -early [expr 1 - $::env(TIME_DERATING_CONSTRAINT) / 100.0]
set_timing_derate -late  [expr 1 + $::env(TIME_DERATING_CONSTRAINT) / 100.0]
# Mientras no hay árbol, los relojes de adentro son ideales: quien acomoda las celdas no tiene cables que medir
set_propagated_clock [get_clocks {m_clk clk_rgb}]
if { [llength [get_cells -quiet clkbuf_*]] } { set_propagated_clock [get_clocks $adentro] }

# La corrección que mira la esquina rápida (chip.yml) no ve la lenta, donde los datos tardan 2.4 veces más. Aquí cuentan
# eso, y el ciclo pierde lo que en la lenta tardan los relojes: así no pone un retardo donde a la lenta le falta tiempo
if {[namespace exists ord] && [info exists ::env(PNR_CORNERS)] && [string match *fast* $::env(PNR_CORNERS)]} {
    set_timing_derate -late -data 2.5
    set_clock_uncertainty -setup 1.5 [get_clocks $adentro]
}
