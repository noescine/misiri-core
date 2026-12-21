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
## Margen: la herramienta deja de mejorar en cuanto cumple. Con 0.8 ns de más apunta a 19.2 ns: si cumple,
## a 50 MHz sobran 0.8 ns más el WNS que reporte. Con 1.2, el camino de medio ciclo hacia dmem cumplía o no
## según cómo cayera la colocación
set_clock_uncertainty -setup 0.800 [get_clocks clk]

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

## UART por el chip USB CP2102 de la placa: uart_rx es lo que manda la PC. La línea cambia cada 54
## ciclos y el receptor la pasa por dos registros
set_property -dict {PACKAGE_PIN G15 IOSTANDARD LVCMOS33} [get_ports uart_rx]
set_property -dict {PACKAGE_PIN G16 IOSTANDARD LVCMOS33} [get_ports uart_tx]
set_false_path -from [get_ports uart_rx]
set_false_path -to [get_ports uart_tx]

## Flash de configuración N25Q128: solo del .bit. El diseño la deja sin seleccionar
set_property -dict {PACKAGE_PIN T19 IOSTANDARD LVCMOS33} [get_ports qspi_cs_n]
set_false_path -to [get_ports qspi_cs_n]

## Flash SPI externa del programa (W25Q de 3.3 V) en J10: CS pin 27, CLK 28, DI 29, DO 30.
## Sin flash, miso queda en 1 por el pull-up: el arranque no encuentra la marca
set_property -dict {PACKAGE_PIN AB18 IOSTANDARD LVCMOS33} [get_ports flash_cs_n]
set_property -dict {PACKAGE_PIN AA18 IOSTANDARD LVCMOS33} [get_ports flash_sck]
set_property -dict {PACKAGE_PIN V19  IOSTANDARD LVCMOS33} [get_ports flash_mosi]
set_property -dict {PACKAGE_PIN V18  IOSTANDARD LVCMOS33 PULLUP true} [get_ports flash_miso]
## shortcut: sck va a clk/2 (25 MHz) y miso se toma medio periodo de sck tarde, lo que cubre unos
## 20 ns de cables y flash; si sck sube o los cables pasan de 10 cm, hay que medir y restringir.
set_false_path -to [get_ports {flash_cs_n flash_sck flash_mosi}]
set_false_path -from [get_ports flash_miso]

## HDMI1, en el banco 35 (3.3 V): reloj y canales 0 (azul), 1 (verde) y 2 (rojo) de TMDS. Los relojes
## de 25 y 125 MHz los deriva la herramienta del MMCM
set_property -dict {PACKAGE_PIN E1 IOSTANDARD TMDS_33} [get_ports tmds_clk_p]
set_property -dict {PACKAGE_PIN D1 IOSTANDARD TMDS_33} [get_ports tmds_clk_n]
set_property -dict {PACKAGE_PIN G1 IOSTANDARD TMDS_33} [get_ports {tmds_p[0]}]
set_property -dict {PACKAGE_PIN F1 IOSTANDARD TMDS_33} [get_ports {tmds_n[0]}]
set_property -dict {PACKAGE_PIN H2 IOSTANDARD TMDS_33} [get_ports {tmds_p[1]}]
set_property -dict {PACKAGE_PIN G2 IOSTANDARD TMDS_33} [get_ports {tmds_n[1]}]
set_property -dict {PACKAGE_PIN K1 IOSTANDARD TMDS_33} [get_ports {tmds_p[2]}]
set_property -dict {PACKAGE_PIN J1 IOSTANDARD TMDS_33} [get_ports {tmds_n[2]}]
## Siempre en 1: los 5 V del conector para el monitor
set_property -dict {PACKAGE_PIN M6 IOSTANDARD LVCMOS33} [get_ports hdmi_out_en]
set_false_path -to [get_ports hdmi_out_en]
