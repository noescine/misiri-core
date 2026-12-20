# -----------------------------------------------------------------------------
# build.tcl - Compila el proyecto Vivado de MISIRI desde la línea de comandos
#
# Uso (desde la raíz del repo):
#   vivado -mode batch -nojournal -log build/vivado.log -notrace \
#          -source scripts/vivado/build.tcl -tclargs <modo>
#
# Modos:
#   check  Elabora el RTL (rápido). Solo revisa errores; no toca el proyecto.
#   sim    Simula todos los testbenches de tb/ con xsim, en build/sim. No usa el
#          proyecto. Falla si alguno no termina con "RESULTADO: OK".
#   synth  Corre synth_1 del proyecto (los resultados se ven también en la GUI).
#   impl   Corre impl_1 (y la síntesis antes, si hace falta).
#   bit    Corre impl_1 hasta write_bitstream.
#
# Los WARNING/ERROR se imprimen en la consola con [archivo:línea] para que
# VS Code los muestre en el panel "Problemas".
# -----------------------------------------------------------------------------

set mode [expr {[llength $argv] > 0 ? [lindex $argv 0] : "synth"}]
set repo [file normalize [file join [file dirname [info script]] .. ..]]
set xpr  [file join $repo rtl CORE CORE.xpr]

proc jobs {} {
    if {[info exists ::env(NUMBER_OF_PROCESSORS)]} { return $::env(NUMBER_OF_PROCESSORS) }
    return 4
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

# Imprime las filas principales de un reporte de utilización.
proc echo_utilization {run pattern} {
    set rpts [glob -nocomplain [file join [get_property DIRECTORY [get_runs $run]] $pattern]]
    if {[llength $rpts] == 0} { return }
    set rpt [lindex $rpts 0]
    puts "\n== Utilizacion ($run): $rpt"
    set fh [open $rpt r]
    while {[gets $fh line] >= 0} {
        if {[regexp {^\|\s+(Slice LUTs\*?|Slice Registers|Block RAM Tile|DSPs|Bonded IOB)\s} $line]} {
            puts $line
        }
    }
    close $fh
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

# Archivos .v de una carpeta y sus subcarpetas.
proc find_verilog {dir} {
    set files [glob -nocomplain -directory $dir *.v]
    foreach sub [glob -nocomplain -directory $dir -types d *] {
        set files [concat $files [find_verilog $sub]]
    }
    return $files
}

proc simulate {repo} {
    set rtl [concat [find_verilog [file join $repo rtl CORE CORE.srcs sources_1]] \
                    [find_verilog [file join $repo rtl lib]]]
    set dir [file join $repo build sim]
    file mkdir $dir
    cd $dir
    set failed {}
    foreach tb [lsort [glob -directory [file join $repo tb] *.sv]] {
        set name [file rootname [file tail $tb]]
        puts "\n== sim: $name"
        set out ""
        foreach step [list \
            [concat xvlog -nolog -sv $rtl [list $tb]] \
            [list xelab -nolog -timescale 1ns/1ps $name -s $name] \
            [list xsim -nolog $name -runall]] {
            set status [catch {exec {*}[auto_execok [lindex $step 0]] {*}[lrange $step 1 end] 2>@1} out]
            foreach line [split $out "\n"] {
                if {[regexp {^(ERROR|CRITICAL WARNING|WARNING):} $line]} { puts $line }
            }
            if {$status} { break }
        }
        # Lo que escribe el testbench va despues de "run -all"
        puts [string trim [regsub {^.*?run -all\n} $out ""]]
        if {$status || ![regexp -line {^RESULTADO: OK\s*$} $out]} { lappend failed $name }
    }
    if {[llength $failed] > 0} { error "simulacion con fallos: $failed" }
    puts "\n== sim: todo OK"
}

proc main {mode xpr repo} {
    switch -- $mode {
        sim { simulate $repo }
        check {
            # Solo lectura para poder usarlo aunque la GUI tenga el proyecto abierto.
            if {[catch {open_project -read_only $xpr}]} { open_project $xpr }
            synth_design -rtl -name rtl_check
            puts "\n== check: RTL elaborado sin errores"
        }
        synth {
            open_project $xpr
            run_and_check synth_1
            echo_utilization synth_1 "*_utilization_synth.rpt"
        }
        impl - bit {
            open_project $xpr
            set synth [get_runs synth_1]
            if {[get_property NEEDS_REFRESH $synth] || [get_property PROGRESS $synth] ne "100%"} {
                run_and_check synth_1
            }
            if {$mode eq "bit"} {
                run_and_check impl_1 -to_step write_bitstream
            } else {
                run_and_check impl_1
            }
            echo_utilization impl_1 "*_utilization_placed.rpt"
            set impl [get_runs impl_1]
            puts "\n== Timing: WNS = [get_property STATS.WNS $impl] ns, TNS = [get_property STATS.TNS $impl] ns, WHS = [get_property STATS.WHS $impl] ns"
            if {$mode eq "bit"} {
                foreach f [glob -nocomplain [file join [get_property DIRECTORY $impl] *.bit]] {
                    puts "== Bitstream: $f"
                }
            }
        }
        default {
            error "Modo desconocido '$mode'. Usa: check | sim | synth | impl | bit"
        }
    }
}

if {[catch {main $mode $xpr $repo} err]} {
    puts "ERROR: $err"
    exit 1
}
exit 0
