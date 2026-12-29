# Las patas de la calculadora en la placa Alinx AX7035B (Artix-7, xc7a35tfgg484-2), para Vivado.
# Para otra placa con Artix-7, copia este archivo y cambia cada PACKAGE_PIN por el que diga su manual.

set_property CFGBVS VCCO [current_design]
set_property CONFIG_VOLTAGE 3.3 [current_design]
# Lo que no se usa queda en 1: así se apagan los otros dos dígitos, el punto y los LEDs
set_property BITSTREAM.CONFIG.UNUSEDPIN PULLUP [current_design]

# El reloj, de 50 MHz, y el de la calculadora, que sale de él
set_property -dict {PACKAGE_PIN Y18 IOSTANDARD LVCMOS33} [get_ports clk]
create_clock -name clk -period 20.000 [get_ports clk]
create_generated_clock -name lento -source [get_ports clk] -divide_by 64 [get_pins {cuenta_reg[5]/Q}]

# El botón RESET
set_property -dict {PACKAGE_PIN F20 IOSTANDARD LVCMOS33} [get_ports rst_n]

# El display: segmentos, de a a g, y dígitos, de derecha a izquierda
set_property -dict {PACKAGE_PIN J5 IOSTANDARD LVCMOS33} [get_ports {segmentos[0]}]
set_property -dict {PACKAGE_PIN M3 IOSTANDARD LVCMOS33} [get_ports {segmentos[1]}]
set_property -dict {PACKAGE_PIN J6 IOSTANDARD LVCMOS33} [get_ports {segmentos[2]}]
set_property -dict {PACKAGE_PIN H5 IOSTANDARD LVCMOS33} [get_ports {segmentos[3]}]
set_property -dict {PACKAGE_PIN G4 IOSTANDARD LVCMOS33} [get_ports {segmentos[4]}]
set_property -dict {PACKAGE_PIN K6 IOSTANDARD LVCMOS33} [get_ports {segmentos[5]}]
set_property -dict {PACKAGE_PIN K3 IOSTANDARD LVCMOS33} [get_ports {segmentos[6]}]
set_property -dict {PACKAGE_PIN M2 IOSTANDARD LVCMOS33} [get_ports {digitos[0]}]
set_property -dict {PACKAGE_PIN N4 IOSTANDARD LVCMOS33} [get_ports {digitos[1]}]
set_property -dict {PACKAGE_PIN L5 IOSTANDARD LVCMOS33} [get_ports {digitos[2]}]
set_property -dict {PACKAGE_PIN L4 IOSTANDARD LVCMOS33} [get_ports {digitos[3]}]

# El teclado, enchufado en J9 del lado de los nones, del pin 3 al 17: cuatro renglones y cuatro columnas
set_property -dict {PACKAGE_PIN D16 IOSTANDARD LVCMOS33 PULLUP true} [get_ports {renglones[0]}]
set_property -dict {PACKAGE_PIN F14 IOSTANDARD LVCMOS33 PULLUP true} [get_ports {renglones[1]}]
set_property -dict {PACKAGE_PIN E14 IOSTANDARD LVCMOS33 PULLUP true} [get_ports {renglones[2]}]
set_property -dict {PACKAGE_PIN D15 IOSTANDARD LVCMOS33 PULLUP true} [get_ports {renglones[3]}]
set_property -dict {PACKAGE_PIN B13 IOSTANDARD LVCMOS33} [get_ports {columnas[0]}]
set_property -dict {PACKAGE_PIN A14 IOSTANDARD LVCMOS33} [get_ports {columnas[1]}]
set_property -dict {PACKAGE_PIN C15 IOSTANDARD LVCMOS33} [get_ports {columnas[2]}]
set_property -dict {PACKAGE_PIN A16 IOSTANDARD LVCMOS33} [get_ports {columnas[3]}]

# Las teclas, el botón y el display son para una persona: no hay prisa
set_false_path -from [get_ports {rst_n renglones[*]}]
set_false_path -to [get_ports {columnas[*] digitos[*] segmentos[*]}]
