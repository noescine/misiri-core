## Pines de ax7035b_top en la placa Alinx AX7035B (xc7a35tfgg484-2).
## Los números vienen del esquemático de la placa.

set_property CFGBVS VCCO [current_design]
set_property CONFIG_VOLTAGE 3.3 [current_design]

## La FPGA lee su configuración comprimida y por cuatro líneas: arranca antes
set_property BITSTREAM.GENERAL.COMPRESS TRUE [current_design]
set_property BITSTREAM.CONFIG.SPI_BUSWIDTH 4 [current_design]
set_property BITSTREAM.CONFIG.CONFIGRATE 33 [current_design]

## Reloj de 50 MHz
set_property -dict {PACKAGE_PIN Y18 IOSTANDARD LVCMOS33} [get_ports clk_50m]
create_clock -name clk -period 20.000 [get_ports clk_50m]
## Margen: la herramienta deja de mejorar en cuanto cumple. Con 1.2 ns de más apunta a 18.8 ns: si cumple,
## a 50 MHz sobran 1.2 ns más el WNS que reporte
set_clock_uncertainty -setup 1.200 [get_clocks clk]

## Botón RESET (0 apretado) y LEDs 1 a 4 (0 prende)
set_property -dict {PACKAGE_PIN F20 IOSTANDARD LVCMOS33} [get_ports rst_n]
set_property -dict {PACKAGE_PIN F19 IOSTANDARD LVCMOS33} [get_ports {led_n[0]}]
set_property -dict {PACKAGE_PIN E21 IOSTANDARD LVCMOS33} [get_ports {led_n[1]}]
set_property -dict {PACKAGE_PIN D20 IOSTANDARD LVCMOS33} [get_ports {led_n[2]}]
set_property -dict {PACKAGE_PIN C20 IOSTANDARD LVCMOS33} [get_ports {led_n[3]}]
## misiri_soc sincroniza el reset al entrar; los LEDs los ve una persona
set_false_path -from [get_ports rst_n]
set_false_path -to [get_ports {led_n[*]}]

## Display de seis dígitos de ánodo común: segmentos A..G y punto (0 prende) y dígitos, sel_n[0] el de
## la derecha (0 lo prende). Lo ve una persona
set_property -dict {PACKAGE_PIN J5 IOSTANDARD LVCMOS33} [get_ports {seg_n[0]}]
set_property -dict {PACKAGE_PIN M3 IOSTANDARD LVCMOS33} [get_ports {seg_n[1]}]
set_property -dict {PACKAGE_PIN J6 IOSTANDARD LVCMOS33} [get_ports {seg_n[2]}]
set_property -dict {PACKAGE_PIN H5 IOSTANDARD LVCMOS33} [get_ports {seg_n[3]}]
set_property -dict {PACKAGE_PIN G4 IOSTANDARD LVCMOS33} [get_ports {seg_n[4]}]
set_property -dict {PACKAGE_PIN K6 IOSTANDARD LVCMOS33} [get_ports {seg_n[5]}]
set_property -dict {PACKAGE_PIN K3 IOSTANDARD LVCMOS33} [get_ports {seg_n[6]}]
set_property -dict {PACKAGE_PIN H4 IOSTANDARD LVCMOS33} [get_ports {seg_n[7]}]
set_property -dict {PACKAGE_PIN M2  IOSTANDARD LVCMOS33} [get_ports {sel_n[0]}]
set_property -dict {PACKAGE_PIN N4  IOSTANDARD LVCMOS33} [get_ports {sel_n[1]}]
set_property -dict {PACKAGE_PIN L5  IOSTANDARD LVCMOS33} [get_ports {sel_n[2]}]
set_property -dict {PACKAGE_PIN L4  IOSTANDARD LVCMOS33} [get_ports {sel_n[3]}]
set_property -dict {PACKAGE_PIN M16 IOSTANDARD LVCMOS33} [get_ports {sel_n[4]}]
set_property -dict {PACKAGE_PIN M17 IOSTANDARD LVCMOS33} [get_ports {sel_n[5]}]
set_false_path -to [get_ports {seg_n[*] sel_n[*]}]

## UART por el chip USB CP2102 de la placa: uart_rx es lo que manda la PC. La línea cambia cada 434
## ciclos y el receptor la pasa por dos registros
set_property -dict {PACKAGE_PIN G15 IOSTANDARD LVCMOS33} [get_ports uart_rx]
set_property -dict {PACKAGE_PIN G16 IOSTANDARD LVCMOS33} [get_ports uart_tx]
set_false_path -from [get_ports uart_rx]
set_false_path -to [get_ports uart_tx]

## Flash N25Q128. Su reloj sale por CCLK (L12) a través de STARTUPE2, sin pin aquí
set_property -dict {PACKAGE_PIN T19 IOSTANDARD LVCMOS33} [get_ports flash_cs_n]
set_property -dict {PACKAGE_PIN P22 IOSTANDARD LVCMOS33} [get_ports flash_mosi]
set_property -dict {PACKAGE_PIN R22 IOSTANDARD LVCMOS33} [get_ports flash_miso]
set_property -dict {PACKAGE_PIN P21 IOSTANDARD LVCMOS33} [get_ports flash_wp_n]
set_property -dict {PACKAGE_PIN R21 IOSTANDARD LVCMOS33} [get_ports flash_hold_n]
## shortcut: sin set_input_delay/set_output_delay. Cada bit dura dos ciclos y miso se toma medio
## periodo de sck después del modo 0: sobran unos 20 ns frente al retraso de STARTUPE2 y la flash.
## Si sck llega a subir a clk/1 o se cambia de flash, hay que medir y restringir estos pines.
set_false_path -to [get_ports {flash_cs_n flash_mosi flash_wp_n flash_hold_n}]
set_false_path -from [get_ports flash_miso]
