# vivado -mode batch -source sonda.tcl -tclargs <HILOS> <REG_LUTRAM> <periodo ns> <carpeta rtl>
lassign $argv h l t r
set aqui [file dirname [file normalize [info script]]]
set_param general.maxThreads 2
foreach f [concat [glob $r/{common,frontend,control,backend}/*.v] $r/memory/lsu_align.v $r/memory/lsu_bus_if.v $r/misiri_top.v] {
  # Variante de 1 hilo con los registros en LUTRAM: el mismo archivo sin el reset
  if {$h == 1 && $l == 1 && [string match *regfile_32x32.v $f]} {
    set fh [open $f]; set s [read $fh]; close $fh
    set n [string map {" or negedge rst_n" "" "if (!rst_n) begin" "if (1'b0) begin" "reg \[31:0\] regs" "(* ram_style = \"distributed\" *) reg \[31:0\] regs"} $s]
    set fh [open regfile_lutram.v w]; puts $fh $n; close $fh
    set f regfile_lutram.v
  }
  read_verilog $f
}
file mkdir common; file copy -force $r/common/instructions.v common/
read_verilog [list $aqui/misiri_hilos.v $aqui/sonda.v]
synth_design -top sonda -part xc7a35tfgg484-2 -include_dirs [list $r $r/common $r/control] -generic HILOS=$h -generic REG_LUTRAM=$l
create_clock -period $t -name clk [get_ports clk]
opt_design; place_design; phys_opt_design; route_design
set p  [get_timing_paths -setup -max_paths 1]
set ws [get_property SLACK $p]
set wh [get_property SLACK [get_timing_paths -hold -max_paths 1]]
proc n {f} { return [llength [get_cells -hier -quiet -filter $f]] }
set u [report_utilization -return_string]
regexp {Slice LUTs\s*\|\s*(\d+)} $u -> lut
regexp {LUT as Memory\s*\|\s*(\d+)} $u -> lutm
regexp {Slice Registers\s*\|\s*(\d+)} $u -> ff
regexp {Block RAM Tile\s*\|\s*([\d.]+)} $u -> br
puts "SONDA hilos=$h regs_lutram=$l T=$t WNS=$ws WHS=$wh fmax=[format %.1f [expr {1000.0/($t-$ws)}]] LUT=$lut LUTmem=$lutm FF=$ff BRAM=$br latches=[llength [all_latches]]"
puts "SONDA   peor camino: [get_property STARTPOINT_PIN $p] -> [get_property ENDPOINT_PIN $p], [get_property DATAPATH_DELAY $p] ns, [get_property LOGIC_LEVELS $p] niveles, ruteo [get_property DATAPATH_NET_DELAY $p] ns"
report_timing -max_paths 1 -file ruta.rpt
