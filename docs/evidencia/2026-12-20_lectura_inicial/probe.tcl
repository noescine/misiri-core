read_verilog [glob <copia de sources_1 con 05_correcciones_probadas.diff>/*/*.v] 
read_verilog {<copia de sources_1 con 05_correcciones_probadas.diff>/misiri_top.v fpga_probe.v}
remove_files [get_files {Control_Unit.v memory_controller.v}]
synth_design -top fpga_probe -part xc7a35tfgg484-2
create_clock -period 20.000 -name clk [get_ports clk]
opt_design; place_design; route_design
set p [get_timing_paths -setup -max_paths 1]
puts "PROBE WNS=[get_property SLACK $p] ns con T=20 ns; niveles=[get_property LOGIC_LEVELS $p]; de [get_property STARTPOINT_PIN $p] a [get_property ENDPOINT_PIN $p]"
puts "PROBE WHS=[get_property SLACK [get_timing_paths -hold -max_paths 1]]"
report_utilization -file probe_util.rpt
