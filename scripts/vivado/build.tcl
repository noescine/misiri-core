# -----------------------------------------------------------------------------
# build.tcl - Compila y simula MISIRI desde la línea de comandos
#
# Uso (desde la raíz del repo):
#   vivado -mode batch -nojournal -log build/vivado.log -notrace \
#          -source scripts/vivado/build.tcl -tclargs <modo>
#
# Modos sin proyecto (se pueden usar con la GUI abierta):
#   check    Elabora el RTL (rápido). Solo revisa errores.
#   sim      Simula todos los testbenches de tb/ con xsim, en build/sim.
#            Falla si alguno no termina con "RESULTADO: OK".
#
# Modos con proyecto (cerrar antes el proyecto en la GUI):
#   project  Pone al día rtl/CORE/CORE.xpr con los archivos del repo.
#   synth    project + synth_1 (los resultados se ven también en la GUI).
#   impl     project + impl_1 (y la síntesis antes, si hace falta).
#   bit      project + impl_1 hasta write_bitstream.
#
# El proyecto toma sus archivos de rtl/, constrs/ y tb/. Un archivo nuevo en esas
# carpetas entra solo la próxima vez que se corra uno de estos modos.
#
# Los WARNING/ERROR se imprimen en la consola con [archivo:línea] para que
# VS Code los muestre en el panel "Problemas".
# -----------------------------------------------------------------------------

set PART    xc7a35tfgg484-2   ;# la del proyecto; check la necesita aparte
set TOP     misiri_top
set TOP_SIM tb_isa

set mode [expr {[llength $argv] > 0 ? [lindex $argv 0] : "synth"}]
set repo [file normalize [file join [file dirname [info script]] .. ..]]
set xpr  [file join $repo rtl CORE CORE.xpr]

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
        set path [file normalize $f]
        if {$path in $files} { lappend current $path } else { remove_files -fileset $fileset $f }
    }
    foreach f $files {
        if {$f ni $current} { add_files -quiet -norecurse -fileset $fileset $f }
    }
}

# Abre el proyecto con los archivos que hay en el repo.
proc open_synced_project {} {
    open_project $::xpr
    set_property -name xsim.simulate.runtime -value -all -objects [get_filesets sim_1]
    sync_fileset sources_1 [rtl_files]
    sync_fileset constrs_1 [constr_files]
    sync_fileset sim_1     [tb_files]
    sync_fileset utils_1   {}
    set_property top $::TOP     [get_filesets sources_1]
    set_property top $::TOP_SIM [get_filesets sim_1]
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

# Imprime las filas principales de un reporte de utilización.
proc echo_utilization {run pattern} {
    set rpts [glob -nocomplain [file join [get_property DIRECTORY [get_runs $run]] $pattern]]
    if {[llength $rpts] == 0} { return }
    set rpt [lindex $rpts 0]
    puts "\n== Utilizacion ($run): $rpt"
    set fh [open $rpt r]
    while {[gets $fh line] >= 0} {
        if {[regexp {^\|\s+(Slice LUTs\*?|Slice Registers|Register as Latch|Block RAM Tile|DSPs|Bonded IOB)\s} $line]} {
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

proc simulate {} {
    set dir [file join $::repo build sim]
    file mkdir $dir
    cd $dir
    set failed {}
    # -debug typical: sin esta opcion, xsim 2026.1 puede dejar en X la salida de lsu_align
    # con todas sus entradas conocidas (docs/evidencia/2026-12-20_hilos).
    foreach tb [tb_files] {
        set name [file rootname [file tail $tb]]
        puts "\n== sim: $name"
        set out ""
        foreach step [list \
            [concat xvlog -nolog -sv [rtl_files] [list $tb]] \
            [list xelab -nolog -debug typical -timescale 1ns/1ps $name -s $name] \
            [list xsim -nolog $name -runall]] {
            set status [catch {exec {*}[auto_execok [lindex $step 0]] {*}[lrange $step 1 end] 2>@1} out]
            foreach line [split $out "\n"] {
                if {[regexp {^(ERROR|CRITICAL WARNING|WARNING):} $line]} { puts $line }
            }
            if {$status} { break }
        }
        # Lo que escribe el testbench va después de "run -all"
        puts [string trim [regsub {^.*?run -all\n} $out ""]]
        if {$status || ![regexp -line {^RESULTADO: OK\s*$} $out]} { lappend failed $name }
    }
    if {[llength $failed] > 0} { error "simulacion con fallos: $failed" }
    puts "\n== sim: todo OK"
}

proc main {mode} {
    switch -- $mode {
        check {
            read_verilog [rtl_files]
            read_xdc [constr_files]
            synth_design -rtl -name rtl_check -top $::TOP -part $::PART
            puts "\n== check: RTL elaborado sin errores"
        }
        sim { simulate }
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
            error "Modo desconocido '$mode'. Usa: check | sim | project | synth | impl | bit"
        }
    }
}

if {[catch {main $mode} err]} {
    puts "ERROR: $err"
    exit 1
}
exit 0
