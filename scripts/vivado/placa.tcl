# -----------------------------------------------------------------------------
# placa.tcl - Pone un bitstream en la placa AX7035B por JTAG. Lo usan build.tcl (modos cargar y grabar)
# y MISIRI.exe, que lo lleva adentro y llama a una de estas dos funciones con la ruta del .bit:
#   placa_cargar bit        en la FPGA; se pierde al apagar
#   placa_grabar bit mcs    en la flash (borra solo los sectores que ocupa) y arranca desde ella
# -----------------------------------------------------------------------------

proc placa_abrir {} {
    open_hw_manager
    connect_hw_server -allow_non_jtag
    if {[catch {open_hw_target}]} { error "no se ve la placa por JTAG: revisa el cable, que esté encendida y que el Hardware Manager de Vivado no tenga el cable" }
    set fpga [lindex [get_hw_devices xc7a35t*] 0]
    if {$fpga eq ""} { error "el cable contesta pero no hay una xc7a35t" }
    current_hw_device $fpga
    return $fpga
}

proc placa_cargar {bit} {
    set fpga [placa_abrir]
    set_property PROGRAM.FILE $bit $fpga
    program_hw_devices $fpga
    puts "== Cargado: $bit"
}

# La flash de la placa es una N25Q128; Vivado la conoce por su sucesora, la MT25QL128 (mismo id y órdenes)
proc placa_grabar {bit mcs} {
    write_cfgmem -force -format mcs -size 16 -interface SPIx4 -loadbit "up 0x0 $bit" -file $mcs
    set fpga [placa_abrir]
    set flash [create_hw_cfgmem -hw_device $fpga [lindex [get_cfgmem_parts {mt25ql128-spi-x1_x2_x4}] 0]]
    set_property PROGRAM.FILES [list $mcs] $flash
    set_property PROGRAM.ADDRESS_RANGE {use_file} $flash
    set_property PROGRAM.UNUSED_PIN_TERMINATION {pull-none} $flash
    set_property PROGRAM.BLANK_CHECK 0 $flash
    set_property PROGRAM.ERASE 1 $flash
    set_property PROGRAM.CFG_PROGRAM 1 $flash
    set_property PROGRAM.VERIFY 1 $flash
    set_property PROGRAM.CHECKSUM 0 $flash
    # Para llegar a la flash, la FPGA se configura antes con un circuito puente de Vivado
    create_hw_bitstream -hw_device $fpga [get_property PROGRAM.HW_CFGMEM_BITFILE $fpga]
    program_hw_devices $fpga
    refresh_hw_device $fpga
    program_hw_cfgmem -hw_cfgmem $flash
    # Arranca desde la flash, como al encender
    boot_hw_device $fpga
    puts "== Grabado en la flash y arrancado desde ella: $bit"
}
