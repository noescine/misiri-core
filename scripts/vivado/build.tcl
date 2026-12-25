# -----------------------------------------------------------------------------
# build.tcl - Compila y simula MISIRI desde la línea de comandos
#
# Uso (desde la raíz del repo):
#   vivado -mode batch -nojournal -log build/vivado.log -notrace \
#          -source scripts/vivado/build.tcl -tclargs <modo> [programa.hex]
#
# Modos sin proyecto (se pueden usar con la GUI abierta):
#   check    Elabora el RTL (medio minuto), con la placa y sin ella. Falla si hay algún aviso, un
#            puerto que sobre o un registro con reset asíncrono.
#   sim      Simula todos los testbenches de tb/ con xsim, en build/sim.
#            Falla si alguno no termina con "RESULTADO: OK".
#   measure  Rutea el sistema fuera de la placa y dice su reloj máximo y su tamaño, con FPU
#            y sin ella (diez minutos). Los reportes quedan en build/measure.
#   cargar   Programa la FPGA por JTAG con el último bitstream de bit (se pierde al apagar).
#            Con el Hardware Manager de la GUI conectado, el cable está ocupado.
#   grabar   Graba ese bitstream en la flash de la placa, para que arranque solo al encenderla.
#            Borra solo los sectores que ocupa: lo que hay después se queda.
#
# Modos con proyecto (cerrar antes el proyecto en la GUI):
#   project  Pone al día rtl/CORE/CORE.xpr con los archivos del repo.
#   synth    project + synth_1 (los resultados se ven también en la GUI).
#   impl     project + impl_1 (y la síntesis antes, si hace falta).
#   bit      project + impl_1 hasta write_bitstream.
#   El segundo argumento es el programa que lleva dentro el circuito. Sin él, sw/hex/placa.hex,
#   que muestra el texto que se le mande y ejecuta C y ensamblador.
#
# El proyecto toma sus archivos de rtl/, constrs/ y tb/. Un archivo nuevo en esas
# carpetas entra solo la próxima vez que se corra uno de estos modos.
#
# Los WARNING/ERROR se imprimen en la consola con [archivo:línea] para que
# VS Code los muestre en el panel "Problemas".
# -----------------------------------------------------------------------------

set PART    xc7a35tfgg484-2   ;# la del proyecto; check la necesita aparte
set TOP     misiri_soc     ;# check y measure: el sistema, sin la placa
set TOP_PLACA ax7035b_top  ;# el proyecto: el sistema en la placa
set TOP_SIM tb_isa

set mode [expr {[llength $argv] > 0 ? [lindex $argv 0] : "synth"}]
set repo [file normalize [file join [file dirname [info script]] .. ..]]
set xpr  [file join $repo rtl CORE CORE.xpr]
# Lo que lleva la memoria de programa: sin programa, la síntesis borraría el núcleo completo.
# La ruta se cuenta desde rtl/memory/imem.v, que es quien lo lee
set PROGRAMA ../../sw/hex/placa.hex
set propio   [expr {[llength $argv] > 1}]
if {$propio} {
    # Una copia en build/: así la ruta no lleva espacios ni carpetas de esta PC
    set hex [file join $repo [lindex $argv 1]]
    if {![file exists $hex]} { puts "ERROR: no existe $hex"; exit 1 }
    file mkdir [file join $repo build]
    file copy -force $hex [file join $repo build programa.hex]
    set PROGRAMA ../../build/programa.hex
}

proc jobs {} {
    if {[info exists ::env(NUMBER_OF_PROCESSORS)]} { return $::env(NUMBER_OF_PROCESSORS) }
    return 4
}

# Archivos de una carpeta y sus subcarpetas que cumplen el patrón. Se salta rtl/CORE,
# donde Vivado guarda sus propios .v generados.
proc find_files {dir pattern} {
    set files [glob -nocomplain -directory $dir $pattern]
    foreach sub [glob -nocomplain -directory $dir -types d *] {
        if {[file tail $sub] eq "CORE"} { continue }
        set files [concat $files [find_files $sub $pattern]]
    }
    return [lsort $files]
}
proc rtl_files    {} { return [find_files [file join $::repo rtl] *.v] }
proc constr_files {} { return [find_files [file join $::repo constrs] *.xdc] }
proc tb_files     {} { return [find_files [file join $::repo tb] *.sv] }

# Deja el fileset con exactamente los archivos de la lista.
proc sync_fileset {fileset files} {
    set current {}
    foreach f [get_files -quiet -of_objects [get_filesets $fileset]] {
        if {[file extension $f] eq ".xci"} { continue }   ;# Los IP los pone ip_ddr3
        set path [file normalize $f]
        if {$path in $files} { lappend current $path } else { remove_files -fileset $fileset $f }
    }
    foreach f $files {
        if {$f ni $current} { add_files -quiet -norecurse -fileset $fileset $f }
    }
}

# La MIG (el IP ddr3), generada desde scripts/vivado/ddr3.prj. Si el .prj cambió, se genera otra vez.
proc ip_ddr3 {} {
    set prj [file join $::repo scripts vivado ddr3.prj]
    set fh [open $prj r]; set nuevo [read $fh]; close $fh
    set ip [get_ips -quiet ddr3]
    if {[llength $ip] > 0} {
        set copia [file join [get_property IP_DIR $ip] origen.prj]
        set viejo ""
        if {[file exists $copia]} { set fh [open $copia r]; set viejo [read $fh]; close $fh }
        if {$viejo eq $nuevo} { return }
        set dir [get_property IP_DIR $ip]
        # La MIG vive en su propio fileset, ddr3; si su .xci ya no está, se quita el fileset
        set xci [get_files -quiet -all *ddr3.xci]
        if {[llength $xci] > 0} { remove_files $xci } else { delete_fileset [get_filesets ddr3] }
        file delete -force $dir [string map {CORE.srcs CORE.gen} $dir]    ;# Lo que genera va aparte
    }
    create_ip -name mig_7series -vendor xilinx.com -library ip -module_name ddr3
    set ip [get_ips ddr3]
    # La MIG reescribe ddr3.prj a su modo: para saber si cambió se guarda también como llegó
    file copy -force $prj [file join [get_property IP_DIR $ip] ddr3.prj]
    file copy -force $prj [file join [get_property IP_DIR $ip] origen.prj]
    set_property -dict [list CONFIG.XML_INPUT_FILE ddr3.prj CONFIG.RESET_BOARD_INTERFACE Custom \
                             CONFIG.MIG_DONT_TOUCH_PARAM Custom CONFIG.BOARD_MIG_PARAM Custom] $ip
    generate_target {instantiation_template synthesis} $ip
}

# La MIG se genera en CORE.srcs, que no se versiona: en una copia nueva del repo, CORE.xpr la nombra
# pero su .xci no existe, y Vivado no abre el proyecto. Se quita del .xpr y ip_ddr3 la vuelve a crear.
proc sin_mig_perdida {} {
    if {[file exists [file join [file dirname $::xpr] CORE.srcs sources_1 ip ddr3 ddr3.xci]]} { return }
    set fh [open $::xpr r]; set lineas [split [read $fh] "\n"]; close $fh
    set quedan {}
    set fuera 0
    foreach l $lineas {
        if {[regexp {<FileSet Name="ddr3"|<Run Id="ddr3_} $l]} { set fuera 1 }
        if {!$fuera} { lappend quedan $l }
        if {$fuera && [regexp {</FileSet>|</Run>} $l]} { set fuera 0 }
    }
    set fh [open $::xpr w]; puts -nonewline $fh [join $quedan "\n"]; close $fh
}

# Abre el proyecto con los archivos que hay en el repo.
proc open_synced_project {} {
    sin_mig_perdida
    open_project $::xpr
    set_property -name xsim.simulate.runtime -value -all -objects [get_filesets sim_1]
    sync_fileset sources_1 [rtl_files]
    sync_fileset constrs_1 [constr_files]
    sync_fileset sim_1     [tb_files]
    sync_fileset utils_1   {}
    ip_ddr3
    set_property top $::TOP_PLACA [get_filesets sources_1]
    set_property top $::TOP_SIM [get_filesets sim_1]
    set_property generic "IMEM_FILE=$::PROGRAMA" [get_filesets sources_1]
    # Con la estrategia por omisión, el camino de ciclo completo imem → regfile cumplía o no según
    # cómo cayera la colocación (WNS +0.104 sin video, −0.194 con él)
    set_property strategy Performance_Explore [get_runs impl_1]
    # Y al terminar el ruteo se retoca el camino que falte: de −0.353 pasa a +0.038
    set_property STEPS.POST_ROUTE_PHYS_OPT_DESIGN.IS_ENABLED true [get_runs impl_1]
    set_property STEPS.POST_ROUTE_PHYS_OPT_DESIGN.ARGS.DIRECTIVE AggressiveExplore [get_runs impl_1]
    update_compile_order -fileset sources_1
    update_compile_order -fileset sim_1
}

# Repite en la consola los mensajes WARNING/ERROR del log de un run.
proc echo_run_messages {run} {
    set log [file join [get_property DIRECTORY [get_runs $run]] runme.log]
    if {![file exists $log]} { return }
    set fh [open $log r]
    while {[gets $fh line] >= 0} {
        if {[regexp {^(ERROR|CRITICAL WARNING|WARNING):} $line]} { puts $line }
    }
    close $fh
}

# Imprime las filas principales de un reporte de utilización, cada una una sola vez.
proc echo_report {rpt} {
    set seen {}
    set fh [open $rpt r]
    while {[gets $fh line] >= 0} {
        if {[regexp {^\|\s+(Slice LUTs\*?|LUT as Memory|Slice Registers|Register as Latch|Block RAM Tile|DSPs|Bonded IOB)\s} $line -> name] && $name ni $seen} {
            puts $line
            lappend seen $name
        }
    }
    close $fh
}
proc echo_utilization {run pattern} {
    set rpts [glob -nocomplain [file join [get_property DIRECTORY [get_runs $run]] $pattern]]
    if {[llength $rpts] == 0} { return }
    puts "\n== Utilizacion ($run): [lindex $rpts 0]"
    echo_report [lindex $rpts 0]
}

proc run_and_check {run args} {
    reset_run $run
    launch_runs $run -jobs [jobs] {*}$args
    # wait_on_run lanza error si el run falla; primero mostramos su log.
    catch {wait_on_run $run}
    echo_run_messages $run
    set status   [get_property STATUS   [get_runs $run]]
    set progress [get_property PROGRESS [get_runs $run]]
    puts "\n== $run: $status"
    if {$progress ne "100%" || [string match -nocase "*error*" $status]} {
        error "$run no termino correctamente: $status"
    }
}

# Corre un programa, repite sus WARNING/ERROR en la consola y devuelve todo lo que escribió.
proc run_tool {args} {
    set status [catch {exec {*}[auto_execok [lindex $args 0]] {*}[lrange $args 1 end] 2>@1} out]
    foreach line [split $out "\n"] {
        if {[regexp {^(ERROR|CRITICAL WARNING|WARNING):} $line]} { puts $line }
    }
    if {$status} { error $out }
    return $out
}

proc simulate {} {
    set dir [file join $::repo build sim]
    file mkdir $dir
    cd $dir
    # glbl.v y las bibliotecas unisims_ver y secureip: los modelos del MMCM y de OSERDESE2 de la placa
    set glbl [file join $::env(XILINX_VIVADO) data verilog src glbl.v]
    if {[catch {run_tool xvlog -nolog -sv {*}[rtl_files] {*}[tb_files] $glbl}]} { error "no compila" }
    set failed {}
    foreach tb [tb_files] {
        set name [file rootname [file tail $tb]]
        puts "\n== sim: $name"
        if {$name eq "tb_oficiales" && ![file exists [file join $::repo build oficiales lista.txt]]} {
            puts "no se corre: faltan las pruebas; las prepara scripts/sw/oficiales.py"
            continue
        }
        set ok [expr {![catch {
            # Sin -debug typical, xsim 2026.1 puede dejar en X una señal con todas sus entradas conocidas
            # En Windows el antivirus puede tener abierto un archivo que xelab quiere borrar al final: se repite
            for {set try 1} {[catch {run_tool xelab -nolog -debug typical -timescale 1ns/1ps -L unisims_ver -L secureip $name glbl -s $name} msg]} {incr try} {
                if {$try == 3 || ![string match "*Could not remove*" $msg]} { error $msg }
                after 2000
            }
            run_tool xsim -nolog $name -runall
        } out]}]
        # Lo que escribe el testbench va después de "run -all"
        set text [regsub {^.*?run -all\n} $out ""]
        puts [string trim [regsub -all -line {^(exit|INFO:.*|\$finish .*)$} $text ""]]
        if {!$ok || ![regexp -line {^RESULTADO: OK\s*$} $out]} { lappend failed $name }
    }
    if {[llength $failed] > 0} { error "simulacion con fallos: $failed" }
    puts "\n== sim: todo OK"
}

# Elabora el RTL y falla si la herramienta avisa de algo o si sobra un bit de algún puerto: una
# entrada que el módulo no usa (lo dice un aviso), una salida que nadie lee o una que no cambia.
# Tampoco acepta un reset asíncrono: si llega en pleno flanco, puede dañar lo que guarda una memoria.
proc check {} {
    # La MIG, solo con sus puertos: su RTL es de Xilinx y no tiene por qué pasar estas reglas
    read_verilog [concat [rtl_files] [list [file join $::repo scripts vivado ddr3_caja.v]]]
    # Primero el top de la placa, que falla con cualquier aviso menos este, que es a propósito:
    # qspi_cs_n deja siempre sin seleccionar la flash de configuración y hdmi_out_en siempre da los 5 V
    set_msg_config -id {Synth 8-3917} -string {qspi_cs_n} -new_severity INFO
    set_msg_config -id {Synth 8-3917} -string {hdmi_out_en} -new_severity INFO
    # usb_oe_n deja en 1 el OE# del FT232H, que solo sirve en su modo síncrono
    set_msg_config -id {Synth 8-3917} -string {usb_oe_n} -new_severity INFO
    synth_design -rtl -name rtl_placa -top $::TOP_PLACA -part $::PART -generic IMEM_FILE=$::PROGRAMA
    set placa [expr {[get_msg_config -severity WARNING -count] + [get_msg_config -severity {CRITICAL WARNING} -count]}]
    puts "== check: avisos de la placa: $placa"
    if {$placa > 0} { error "$placa avisos en $::TOP_PLACA" }
    close_design
    synth_design -rtl -name rtl_check -top $::TOP -part $::PART -generic IMEM_FILE=$::PROGRAMA
    set pins [get_pins -of_objects [get_cells -hierarchical -filter {IS_PRIMITIVE == 0}]]
    set loose [filter $pins {IS_CONNECTED == 0 || (IS_TIED == 1 && DIRECTION == OUT)}]
    foreach p $loose { puts "ERROR: puerto que nadie usa o que nunca cambia: $p" }
    set async {}
    foreach r [get_cells -quiet -hierarchical -filter {REF_NAME =~ RTL_REG_ASYNC*}] {
        lappend async [regsub {\[\d+\]$} $r {}]
    }
    set async [lsort -unique $async]
    foreach r $async { puts "ERROR: registro con reset asíncrono: $r" }
    set warnings [expr {[get_msg_config -severity WARNING -count] +
                        [get_msg_config -severity {CRITICAL WARNING} -count]}]
    if {$warnings + [llength $loose] + [llength $async] > 0} {
        error "$warnings avisos, [llength $loose] puertos que sobran y [llength $async] registros con reset asíncrono"
    }
    puts "\n== check: sin avisos; los [llength $pins] bits de los puertos se usan"
}

# Mide el reloj máximo y el tamaño. Son las cifras del README y de la sección 11 del PDF.
proc measure {} {
    set dir [file join $::repo build measure]
    file mkdir $dir
    cd $dir
    # Un programa que llena la memoria: con uno corto, la herramienta podría recortar el circuito
    set hex [file join $dir lleno.hex]
    set fh [open $hex w]
    for {set i 1} {$i <= 8192} {incr i} { puts $fh [format %08x [expr {$i * 2654435769 & 0xffffffff}]] }
    close $fh
    # Un periodo que no se alcanza: la herramienta deja de mejorar en cuanto cumple
    set T 16.0
    set fh [open [file join $dir reloj.xdc] w]
    # Baja al 55 % del ciclo, como en la placa
    puts $fh "create_clock -period $T -waveform {0 [expr {0.55 * $T}]} \[get_ports clk\]"
    close $fh
    read_verilog [rtl_files]
    read_xdc -mode out_of_context [file join $dir reloj.xdc]
    set synth [list synth_design -top $::TOP -part $::PART -mode out_of_context -generic IMEM_FILE=$hex]

    # Sin mezclar módulos, para saber cuánto ocupa cada uno
    {*}$synth -flatten_hierarchy none
    report_utilization -hierarchical -hierarchical_depth 6 -file [file join $dir modulos.rpt]
    close_design

    set result {}
    foreach fpu {1 0} {
        {*}$synth -generic FPU=$fpu
        opt_design
        place_design
        phys_opt_design
        route_design
        phys_opt_design
        set rpt [file join $dir fpu$fpu.rpt]
        report_utilization -file $rpt
        # Hay recorridos de medio ciclo (los de dmem) y de ciclo completo: manda el que pida más
        set period 0
        foreach {from to} {rise rise  rise fall  fall rise} {
            set path [get_timing_paths -setup -${from}_from [get_clocks clk] -${to}_to [get_clocks clk]]
            report_timing -of_objects $path -file [file join $dir fpu$fpu.$from.$to.rpt]
            set p [expr {$T * (1 - [get_property SLACK $path] / [get_property REQUIREMENT $path])}]
            if {$p > $period} { set period $p }
        }
        lappend result $fpu $rpt $period
        close_design
    }
    foreach {fpu rpt period} $result {
        puts "\n== measure, FPU = $fpu: [format %.1f [expr {1000 / $period}]] MHz ([format %.2f $period] ns)"
        echo_report $rpt
    }
}

source [file join [file dirname [info script]] placa.tcl]

proc bitstream {} {
    set bit [file join $::repo rtl CORE CORE.runs impl_1 $::TOP_PLACA.bit]
    if {![file exists $bit]} { error "no hay bitstream: corre antes el modo bit" }
    return $bit
}

proc main {mode} {
    switch -- $mode {
        check   { check }
        sim     { simulate }
        measure { measure }
        cargar  { placa_cargar [bitstream] }
        grabar  { placa_grabar [bitstream] [file join $::repo build $::TOP_PLACA.mcs] }
        project {
            open_synced_project
            puts "\n== project: $::xpr"
        }
        synth {
            open_synced_project
            run_and_check synth_1
            echo_utilization synth_1 "*_utilization_synth.rpt"
        }
        impl - bit {
            open_synced_project
            set synth [get_runs synth_1]
            # Vivado no nota que un .hex cambió por dentro
            set dcp [file join [get_property DIRECTORY $synth] $::TOP_PLACA.dcp]
            if {$::propio || [get_property NEEDS_REFRESH $synth] || [get_property PROGRESS $synth] ne "100%"
                || ![file exists $dcp] || [file mtime $dcp] < [file mtime [file join $::repo sw hex placa.hex]]} {
                run_and_check synth_1
            }
            if {$mode eq "bit"} {
                run_and_check impl_1 -to_step write_bitstream
            } else {
                run_and_check impl_1
            }
            echo_utilization impl_1 "*_utilization_placed.rpt"
            set impl [get_runs impl_1]
            # STATS.WNS del run puede quedarse con la corrida anterior: se lee el último reporte
            set rpt [file join [get_property DIRECTORY $impl] ${::TOP_PLACA}_timing_summary_postroute_physopted.rpt]
            set fh [open $rpt r]
            set texto [read $fh]
            close $fh
            regexp {WNS\(ns\)[^\n]*\n[ -]+\n +(\S+) +(\S+) +\S+ +\S+ +(\S+)} $texto -> wns tns whs
            puts "\n== Timing: WNS = $wns ns, TNS = $tns ns, WHS = $whs ns"
            if {$wns < 0 || $whs < 0} { error "no cumple los tiempos: WNS = $wns ns, WHS = $whs ns" }
            if {$mode eq "bit"} {
                foreach f [glob -nocomplain [file join [get_property DIRECTORY $impl] *.bit]] {
                    puts "== Bitstream: $f"
                }
            }
        }
        default {
            error "Modo desconocido '$mode'. Usa: check | sim | measure | cargar | grabar | project | synth | impl | bit"
        }
    }
}

if {[catch {main $mode} err]} {
    puts "ERROR: $err"
    exit 1
}
exit 0
