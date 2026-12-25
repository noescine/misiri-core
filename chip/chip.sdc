# -----------------------------------------------------------------------------
# chip.sdc: los relojes de misiri_chip y los tiempos de sus patas, en ns y pF.
#
# - clk y clk_video entran por sus patas; m_clk y clk_rgb son clk_video al revés, ya en la suya.
# - La SDRAM (una de 133 MHz o más) y la imagen (un transmisor de DVI como el TFP410) se revisan contra el reloj que
#   sale junto con ellas. Lo demás es lento: sale antes de 15 ns y llega antes de 31, de los 40 de clk.
# -----------------------------------------------------------------------------
current_design $::env(DESIGN_NAME)
set_units -time ns
set_max_fanout $::env(MAX_FANOUT_CONSTRAINT) [current_design]

create_clock -name clk       -period 40     [get_pins p_clk/p2c]
create_clock -name clk_video -period 13.468 [get_pins p_clk_video/p2c]
create_generated_clock -name m_clk   -source [get_pins p_clk_video/p2c] -divide_by 1 -invert [get_ports m_clk]
create_generated_clock -name clk_rgb -source [get_pins p_clk_video/p2c] -divide_by 1 -invert [get_ports clk_rgb]

# Entre los dos relojes todo pasa por dos registros. Lo que se cuida es que los bits de una cuenta en código Gray no
# lleguen separados por más de un ciclo
set_max_delay -ignore_clock_latency 13 -from [get_clocks clk] -to [get_clocks clk_video]
set_max_delay -ignore_clock_latency 13 -from [get_clocks clk_video] -to [get_clocks clk]
set_false_path -hold -from [get_clocks clk] -to [get_clocks clk_video]
set_false_path -hold -from [get_clocks clk_video] -to [get_clocks clk]

set memoria [get_ports {m_cs_n[*] m_ras_n m_cas_n m_we_n m_ba[*] m_a[*] m_dqm[*] m_dq[*]}]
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
set_output_delay -clock clk -max 25 $lento
set_output_delay -clock clk -min 0  $lento
set_input_delay  -clock clk -max 31 [get_ports {usb_d[*] flash_miso}]
set_input_delay  -clock clk -min 3  [get_ports {usb_d[*] flash_miso}]
set_false_path -from [get_ports {rst_n uart_rx usb_rxf_n usb_txe_n gpio[*] scl sda}]

set_load 12 [all_outputs]
set_input_transition 1 [all_inputs]
# En la retención, un registro suelta y otro toma en el mismo flanco: lo que varíe el oscilador no cuenta
set_clock_uncertainty -setup $::env(CLOCK_UNCERTAINTY_CONSTRAINT) [all_clocks]
set_clock_uncertainty -hold 0.1 [all_clocks]
set_clock_transition $::env(CLOCK_TRANSITION_CONSTRAINT) [get_clocks {clk clk_video}]
set_timing_derate -early [expr 1 - $::env(TIME_DERATING_CONSTRAINT) / 100.0]
set_timing_derate -late  [expr 1 + $::env(TIME_DERATING_CONSTRAINT) / 100.0]
# Mientras no hay árbol, clk y clk_video son ideales: quien acomoda las celdas no tiene cables de reloj que medir
set_propagated_clock [get_clocks {m_clk clk_rgb}]
if { [llength [get_cells -quiet clkbuf_*]] } { set_propagated_clock [get_clocks {clk clk_video}] }
