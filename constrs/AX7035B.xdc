## Pines de ax7035b_top en la placa Alinx AX7035B (xc7a35tfgg484-2).
## Los números vienen del esquemático de la placa.

set_property CFGBVS VCCO [current_design]
set_property CONFIG_VOLTAGE 3.3 [current_design]

## La FPGA lee su configuración comprimida y por cuatro líneas: arranca antes
set_property BITSTREAM.GENERAL.COMPRESS TRUE [current_design]
set_property BITSTREAM.CONFIG.SPI_BUSWIDTH 4 [current_design]
set_property BITSTREAM.CONFIG.CONFIGRATE 33 [current_design]

## Oscilador de 50 MHz. El núcleo va a 54 MHz, de u_reloj; la herramienta deriva ese reloj sola
set_property -dict {PACKAGE_PIN Y18 IOSTANDARD LVCMOS33} [get_ports clk_50m]
create_clock -name clk -period 20.000 [get_ports clk_50m]
set nucleo [get_clocks -of_objects [get_pins u_reloj/CLKOUT0]]
## Margen: la herramienta deja de mejorar en cuanto cumple, así que se le pide un poco de más. Si cumple,
## a 54 MHz sobra eso más el WNS que reporte
set_clock_uncertainty -setup 0.200 $nucleo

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

## UART por el chip USB CP2102 de la placa: uart_rx es lo que manda la PC. La línea cambia cada 59
## ciclos y el receptor la pasa por dos registros
set_property -dict {PACKAGE_PIN G15 IOSTANDARD LVCMOS33} [get_ports uart_rx]
set_property -dict {PACKAGE_PIN G16 IOSTANDARD LVCMOS33} [get_ports uart_tx]
set_false_path -from [get_ports uart_rx]
set_false_path -to [get_ports uart_tx]

## USB 2.0: el FT232H (U9) en FIFO 245 asíncrono, en el banco 15. RD#, WR# y SIWU# duran 3 ciclos, el dato
## se sostiene un ciclo antes y uno después, y RXF# y TXE# pasan por dos registros: no hay tiempos que
## restringir. Sin el cable, los pull-up dejan RXF# y TXE# en 1: no hay qué leer ni dónde escribir
set_property -dict {PACKAGE_PIN K22 IOSTANDARD LVCMOS33} [get_ports {usb_d[0]}]
set_property -dict {PACKAGE_PIN K21 IOSTANDARD LVCMOS33} [get_ports {usb_d[1]}]
set_property -dict {PACKAGE_PIN J22 IOSTANDARD LVCMOS33} [get_ports {usb_d[2]}]
set_property -dict {PACKAGE_PIN H18 IOSTANDARD LVCMOS33} [get_ports {usb_d[3]}]
set_property -dict {PACKAGE_PIN H22 IOSTANDARD LVCMOS33} [get_ports {usb_d[4]}]
set_property -dict {PACKAGE_PIN J15 IOSTANDARD LVCMOS33} [get_ports {usb_d[5]}]
set_property -dict {PACKAGE_PIN H20 IOSTANDARD LVCMOS33} [get_ports {usb_d[6]}]
set_property -dict {PACKAGE_PIN G20 IOSTANDARD LVCMOS33} [get_ports {usb_d[7]}]
set_property -dict {PACKAGE_PIN H19 IOSTANDARD LVCMOS33 PULLUP true} [get_ports usb_rxf_n]
set_property -dict {PACKAGE_PIN H15 IOSTANDARD LVCMOS33 PULLUP true} [get_ports usb_txe_n]
set_property -dict {PACKAGE_PIN L21 IOSTANDARD LVCMOS33} [get_ports usb_rd_n]
set_property -dict {PACKAGE_PIN G17 IOSTANDARD LVCMOS33} [get_ports usb_wr_n]
set_property -dict {PACKAGE_PIN H17 IOSTANDARD LVCMOS33} [get_ports usb_siwu_n]
set_property -dict {PACKAGE_PIN G18 IOSTANDARD LVCMOS33} [get_ports usb_oe_n]
set_false_path -from [get_ports {usb_d[*] usb_rxf_n usb_txe_n}]
set_false_path -to [get_ports {usb_d[*] usb_rd_n usb_wr_n usb_siwu_n usb_oe_n}]

## Flash de configuración N25Q128: solo del .bit. El diseño la deja sin seleccionar
set_property -dict {PACKAGE_PIN T19 IOSTANDARD LVCMOS33} [get_ports qspi_cs_n]
set_false_path -to [get_ports qspi_cs_n]

## Flash SPI externa del programa (W25Q de 3.3 V) en J10: CS pin 27, CLK 28, DI 29, DO 30.
## Sin flash, miso queda en 1 por el pull-up: el arranque no encuentra la marca
set_property -dict {PACKAGE_PIN AB18 IOSTANDARD LVCMOS33} [get_ports flash_cs_n]
set_property -dict {PACKAGE_PIN AA18 IOSTANDARD LVCMOS33} [get_ports flash_sck]
set_property -dict {PACKAGE_PIN V19  IOSTANDARD LVCMOS33} [get_ports flash_mosi]
set_property -dict {PACKAGE_PIN V18  IOSTANDARD LVCMOS33 PULLUP true} [get_ports flash_miso]
## shortcut: sck va a la mitad del núcleo (27 MHz) y miso se toma medio periodo de sck tarde, lo que cubre unos
## 18 ns de cables y flash; si sck sube o los cables pasan de 10 cm, hay que medir y restringir.
set_false_path -to [get_ports {flash_cs_n flash_sck flash_mosi}]
set_false_path -from [get_ports flash_miso]

## HDMI1, en el banco 35 (3.3 V): reloj y canales 0 (azul), 1 (verde) y 2 (rojo) de TMDS. Los relojes
## de 74.22 y 371.09 MHz los deriva la herramienta del MMCM. De clk al píxel cruzan arriba, el
## formato y el lugar de pantalla, que cambian pocas veces (si se leen a medio cambio, se ve mal
## un cuadro), y la escala y la página de grafico, que se toman entre cuadros
set_max_delay -datapath_only -from $nucleo -to [get_clocks -of_objects [get_pins u_mmcm/CLKOUT1]] 13.0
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

## DDR3 (banco 34, 1.5 V): sus pines y tiempos los pone la MIG, desde scripts/vivado/ddr3.prj.
## grafico cruza el núcleo (clk), la MIG (ui_clk, 100 MHz) y el píxel con colas de punteros Gray y
## con registros que cambian a lo más una vez por renglón: basta que lleguen en un periodo del
## reloj que los recibe
set ui    [get_clocks -of_objects [get_pins u_ddr3/ui_clk]]
set pixel [get_clocks -of_objects [get_pins u_mmcm/CLKOUT1]]
set_max_delay -datapath_only -from $nucleo -to $ui 10.0
set_max_delay -datapath_only -from $ui -to $nucleo 18.0
set_max_delay -datapath_only -from $pixel -to $ui 10.0
set_max_delay -datapath_only -from $pixel -to $nucleo 18.0
