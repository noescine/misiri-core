# El circuito

[Volver al inicio](../README.md) · Si vienes por los programas, [`sw/`](../sw/README.md); si vienes por la fabricación, [`chip/`](../chip/README.md)

Aquí está el Verilog de MISIRI: el núcleo, sus memorias y sus aparatos, un módulo por archivo y cada archivo con el nombre de su módulo. Esta página dice en qué orden leerlo, cómo se conecta y cómo se prueba. El porqué de cada decisión y el interior de cada módulo están en el [documento de arquitectura](../docs/arquitectura/arquitectura.pdf).

## En qué orden leerlo

Son unas 6,000 líneas, pero el núcleo son la tercera parte. Cada archivo empieza diciendo qué hace y qué supone.

| | Archivos | Qué buscar | En el documento |
|---|---|---|---|
| 1 | [`common/instructions.v`](common/instructions.v) | Los nombres de las instrucciones, de los registros de control y de las trampas. Todo lo demás los usa | Sección 5 |
| 2 | [`misiri_top.v`](misiri_top.v) | El núcleo completo, sin memoria: de aquí se ve quién le habla a quién | 2 y 3 |
| 3 | [`control/decode.v`](control/decode.v), [`control/sequencer.v`](control/sequencer.v) | De dónde sale la promesa del tiempo fijo: `decode` dice cuántos ciclos lleva cada instrucción, viendo solo la instrucción, y `sequencer` los cuenta | 3 y 4 |
| 4 | [`frontend/`](frontend), [`backend/`](backend) | Qué instrucción sigue, los 32 registros, la suma, la multiplicación, la división y las cargas. Son módulos cortos | 6 |
| 5 | [`control/trap_unit.v`](control/trap_unit.v), [`control/csr_file.v`](control/csr_file.v) | Qué pasa con un error o una interrupción | 7 |
| 6 | [`fpu/`](fpu) | El punto flotante, empezando por `fpu.v` | 8 |
| 7 | [`memory/memory_controller.v`](memory/memory_controller.v), [`misiri_soc.v`](misiri_soc.v) | A quién le toca cada dirección, y el núcleo ya con memoria, temporizador y flash. **Para usar MISIRI en otro diseño, se empieza por `misiri_soc`** | 6 y 14 |
| 8 | [`peripherals/`](peripherals), [`misiri_completo.v`](misiri_completo.v) | La consola, los pines, el sonido, el video y [la GPU](peripherals/gpu.v) | 9 y 15 |
| 9 | [`board/ax7035b_top.v`](board/ax7035b_top.v) | La placa: los relojes, la DDR3, HDMI y la red | 17 |

Para verlo moverse, corre `tb_programas` (abajo dice cómo) o abre [`CORE/CORE.xpr`](CORE/CORE.xpr) en Vivado.

---

## Qué es el núcleo y qué no

![Núcleo, memorias y lo que los rodea](../docs/arquitectura/capas.svg)

- **Núcleo:** `misiri_top` y lo que contiene. Pide instrucciones, las ejecuta y decide cuál sigue.
- **Memoria y periféricos:** están del otro lado de los dos buses. Guardan y contestan; no saben nada de instrucciones.
- **Alrededor:** la aplicación, los programas, las pruebas y los scripts.

`misiri_soc` une el núcleo con su memoria, el temporizador y el controlador de la flash: es lo que corre un programa.

---

## Camino de datos

![Camino de datos de MISIRI](../docs/arquitectura/camino_de_datos.svg)

En un ciclo:

1. `imem` entrega la instrucción en la subida del reloj.
2. `decode` la convierte en señales de control y `regfile_32x32` entrega los operandos.
3. Las unidades de cálculo trabajan a la vez y se usa el resultado de una.
4. Si es una carga, `dmem` entrega el dato a medio ciclo, en la bajada del reloj.
5. En la siguiente subida se guarda el resultado, **se escribe el dato en `dmem` y entra la instrucción siguiente, todo a la vez**. No chocan porque el programa y los datos van por buses distintos.

Si la instrucción o su dato están en una memoria que tarda, el paso 5 no ocurre hasta que contesta; mientras, nada cambia de valor.

---

## Cómo se conecta

Puertos de `misiri_soc`:

| Señal | Dirección | Bits | Para qué |
|---|---|---|---|
| `clk` | entrada | 1 | Reloj |
| `rst_n` | entrada | 1 | Reset, activo en 0. Puede llegar en cualquier momento y debe durar al menos un ciclo |
| `core_enable` | entrada | 1 | 0 congela el núcleo; 1 lo deja correr. Debe cambiar junto con el reloj |
| `irq_vect` | entrada | 7:1 | Siete líneas de interrupción; la 0 es la del temporizador. Cada una se sostiene hasta que el núcleo contesta |
| `irq_ack` | salida | 7:1 | Un pulso de un ciclo en la línea que se atendió |
| `x_addr` | salida | 27:2 | Dirección dentro del bus externo |
| `x_wdata` | salida | 32 | Dato que se escribe afuera |
| `x_we` | salida | 4 | Qué bytes se escriben; todos en 0 es una lectura |
| `x_req` | salida | 1 | Hay un acceso al bus externo. Se sostiene, con su dirección y su dato, hasta que `x_ready` vale 1; si baja antes, el acceso se canceló |
| `x_rdata` | entrada | 32 | Dato que llega de afuera, junto con `x_ready` |
| `x_ready` | entrada | 1 | El aparato ya contestó. Si siempre contesta en el mismo ciclo, va fijo en 1 |
| `x_firme` | entrada | 1 | Una interrupción ya no puede cortar el acceso en curso. Lo usa el puente entre dos chips; si no, va fijo en 0 |
| `flash_sck` `flash_cs_n` `flash_mosi` | salida | 1 | Reloj, selección y dato hacia la flash |
| `flash_miso` | entrada | 1 | Dato que viene de la flash |

Parámetros: `IMEM_FILE` es el programa, en hexadecimal; `IMEM_WORDS` y `DMEM_WORDS`, el tamaño de cada memoria en palabras de 32 bits (potencias de 2); `FPU = 0` quita el punto flotante.

[`misiri_completo`](misiri_completo.v) lo une con sus aparatos, los que son iguales en una placa o en un chip: la consola, la carga de programas, los pines, el sonido, el video y la GPU. En la placa AX7035B, [`ax7035b_top`](board/ax7035b_top.v) le da un reloj de 60 MHz, que saca con un MMCM de los 50 MHz del oscilador, y el botón de reset; le agrega al bus externo los cuatro LEDs (`0x20000010`), el display de seis dígitos (`0x20000014`) y la red, y lo conecta con la DDR3, con HDMI1 y con una flash SPI externa en el conector J10; la de configuración de la FPGA no se toca. La consola sale por una UART a 921600 baudios, por el USB de la placa (`CONSOLA` la usa; su estado en `0x20000018` y el byte recibido en `0x2000001C`). Un [`cargador`](peripherals/cargador.v) escucha la UART y recibe un programa, lo escribe en la memoria de programa y lo arranca, sin Vivado (`MISIRI.exe --cargar COM3 programa.hex`, o **F8** en la aplicación). También escucha el USB 2.0 de la placa, un FT232H que maneja [`usb`](peripherals/usb.v) (`--cargar USB programa.hex`), y contesta por el que le mandó el programa: uno de 32 KiB tarda 0.36 s por la UART y 9 ms por el USB. Lo que un programa imprime sale por el que lo cargó, sin cambiarle nada, y también después del botón de reset; con `SALIDA` (`0x2000003C`) puede escoger la UART, el USB o los dos. El que no lleva la consola lo avisa cada 2.2 s, y lo que llega se lee de los dos. De la placa a la PC, 100 KB por el USB tardan 28 ms. En el otro sentido, lo que el programa todavía no lee espera en el FT232H, hasta 8.7 ms, así que se le puede mandar un archivo sin pausas; por la UART solo hay lugar para 16 bytes. Al encender, [`arranque`](peripherals/arranque.v) carga el programa guardado en la flash externa, si hay uno bien guardado (`MISIRI.exe --guardar USB programa.hex`). Por HDMI1 sale una imagen de 1920 × 1080 a 30 Hz o de 1280 × 720 a 60 Hz, como escoja el programa (`VIDEO_MODO`, `0x20000038`), con sus relojes de un MMCM: una terminal de texto encima de una imagen a color, y el sonido. [`pantalla`](peripherals/pantalla.v) guarda las letras de la terminal, de hasta 240 × 67, con el tamaño de letra y el lugar que escoja el programa (`0x20000030` y `0x20000034`); `CONSOLA` escribe ahí y en la UART, `PANTALLA` (`0x20000020`) solo ahí y `PANTALLA_CURSOR` (`0x20000024`) mueve el cursor. La imagen vive en la DDR3 de la placa, que maneja la MIG de Xilinx: el núcleo solo la escribe, en `0x28000000`, y sigue; [`grafico`](peripherals/grafico.v) lleva esas escrituras a la memoria por una [`cola`](peripherals/cola.v) y lee la imagen para el video, con un byte por punto, una paleta de 256 colores, de 1 a 15 pixeles por punto y 32 imágenes para cambiar de una a otra. [`gpu`](peripherals/gpu.v) dibuja en esas imágenes mientras el núcleo hace otra cosa: llena rectángulos, copia dibujos con color transparente, espejo y escala, y pinta con textura y luz columnas de pared, pisos y techos en perspectiva y triángulos con Z; sus órdenes esperan en una cola de 64 escrituras (`0x20001000` a `0x20001068`), usa la DDR3 cuando el video y el núcleo la dejan libre, avisa por la interrupción 1 y empieza cada programa con sus registros en 0. [`video`](peripherals/video.v) junta la imagen y la terminal; [`hdmi`](peripherals/hdmi.v) las vuelve la señal de HDMI1 y, entre renglón y renglón, manda el sonido en los paquetes que arma [`paquetes`](peripherals/paquetes.v). [`perifericos`](peripherals/perifericos.v) lleva a J9 los pines, el PWM, el sonido y el I2C, y [`red`](peripherals/red.v) manda y recibe tramas de Ethernet por el conector de red, con su CRC y una guardada de cada lado; lo que dicen las tramas (ARP, DHCP, DNS, `ping` y pedir una página) lo hace en C `misiri.h`. Los pines de todo están en [`constrs/AX7035B.xdc`](../constrs/AX7035B.xdc).

| Direcciones | Qué hay |
|---|---|
| `0x00000000` a `0x00007FFF` | `imem`: el programa y sus constantes, de solo lectura |
| `0x10000000` a `0x1001FFFF` | `dmem`: los datos |
| `0x20000000` a `0x20001FFF` | El bus externo, los aparatos: la consola, la pantalla, la GPU y, en la placa, de `0x20000040` a `0x2000009C`, los pines, el PWM, el sonido, el I2C, la red y los productos de `modelo` |
| `0x28000000` a `0x2FFFFFFF` | El bus externo, la imagen: solo se escribe. En la placa está en la DDR3 |
| `0x30000000` a `0x30FFFFFF` | La flash, de solo lectura: programas y datos |
| `0x40000000` a `0x4000000F` | El temporizador, y el SPI para borrar y grabar la flash |
| Cualquier otra | Una trampa: ahí no hay nada |

---

## Instrucciones

| Grupo | Instrucciones |
|---|---|
| Aritmética y lógica | `ADD SUB AND OR XOR SLL SRL SRA SLT SLTU` |
| Con inmediato | `ADDI ANDI ORI XORI SLLI SRLI SRAI SLTI SLTIU LUI AUIPC` |
| Multiplicar y dividir | `MUL MULH MULHSU MULHU DIV DIVU REM REMU` |
| Memoria | `LB LH LW LBU LHU SB SH SW FENCE` |
| Saltos | `BEQ BNE BLT BGE BLTU BGEU JAL JALR` |
| Sistema | `ECALL EBREAK MRET WFI` |
| Registros de control | `CSRRW CSRRS CSRRC CSRRWI CSRRSI CSRRCI` |
| Punto flotante, aritmética | `FADD.S FSUB.S FMUL.S FDIV.S FSQRT.S FMADD.S FMSUB.S FNMSUB.S FNMADD.S` |
| Punto flotante, lo demás | `FSGNJ.S FSGNJN.S FSGNJX.S FMIN.S FMAX.S FEQ.S FLT.S FLE.S FCLASS.S FCVT.W.S FCVT.WU.S FCVT.S.W FCVT.S.WU` |

Cualquier otra combinación de bits es una trampa de instrucción ilegal: nada se ignora en silencio. Los números de punto flotante usan los mismos 32 registros que los enteros, así que se cargan y se guardan con `LW` y `SW`.

---

## Un programa, contado

Las primeras instrucciones de [`basico`](../sw/programas/basico.S): diez instrucciones, 17 ciclos.

| Dirección | Código | Instrucción | Qué hace | Ciclos |
|---|---|---|---|---|
| 0x00 | `00500293` | `ADDI x5, x0, 5` | x5 = 5 | 1 |
| 0x04 | `ffd00313` | `ADDI x6, x0, -3` | x6 = -3 | 1 |
| 0x08 | `026283b3` | `MUL x7, x5, x6` | x7 = -15 | 1 |
| 0x0C | `0253ce33` | `DIV x28, x7, x5` | x28 = -3 | 6 |
| 0x10 | `006e0463` | `BEQ x28, x6, +8` | Son iguales: salta a 0x18 | 1 |
| 0x14 | `00000e13` | `ADDI x28, x0, 0` | No se ejecuta | |
| 0x18 | `d003fed3` | `FCVT.S.W x29, x7` | x29 = -15.0 | 2 |
| 0x1C | `01deff53` | `FADD.S x30, x29, x29` | x30 = -30.0 | 2 |
| 0x20 | `10000fb7` | `LUI x31, 0x10000` | x31 = 0x10000000 | 1 |
| 0x24 | `01efa023` | `SW x30, 0(x31)` | Escribe -30.0 en `dmem` | 1 |
| 0x28 | `000fa283` | `LW x5, 0(x31)` | Lo vuelve a leer: x5 = -30.0 | 1 |

El programa completo tiene nueve instrucciones más, de un ciclo, que revisan el resultado. Con el ciclo de arranque son 1 + 17 + 9 = 27 ciclos, justo lo que mide la simulación.

---

## Verificación

Cada prueba compara el RTL con un modelo de referencia escrito aparte, salvo `tb_oficiales`, que no depende de él.

| Prueba | Qué comprueba | Cuánto, sin una sola diferencia |
|---|---|---|
| `tb_isa` | Instrucciones al azar, con interrupciones, errores de bus, memorias que tardan, pausas y resets | 120,000 instrucciones |
| `tb_isa_sin_fpu` | Lo mismo, en la versión sin punto flotante | 120,000 instrucciones |
| `tb_fpu` | Cada operación de punto flotante, con los cinco redondeos | 132,000 casos |
| `tb_memoria` | El controlador, la flash y el temporizador, con los dos buses trabajando a la vez y accesos que se abandonan | 400,000 ciclos; en 29,542 se escribió un dato y se cargó una instrucción |
| `tb_programas` | Catorce programas completos: el resultado, y que los ciclos sean la suma de lo que tarda cada instrucción más las esperas | 208,060 ciclos |
| `tb_placa` | El sistema en la placa: la flash queda libre mientras arranca; el programa con el que enciende muestra la flash en el display, prende un LED, saluda por la UART, por el USB y en la pantalla, regresa un texto y ejecuta el C y el ensamblador que le llegan, aunque vengan de un golpe; el botón de reset apaga los LEDs; un programa nuevo llega por la UART o por el USB y corre, y con la suma mala no arranca; la consola sale por donde se cargó, también después del botón de reset, o por donde dice `SALIDA`, y el otro canal avisa; uno que escribe en la imagen espera mientras la DDR3 no acepta nada y sus palabras llegan completas; otro le pide un rectángulo a la GPU, que lo dibuja y lo avisa por la interrupción 1; otro usa los pines, un PWM, el sonido y el I2C, otro manda por la red una trama que el cable le regresa, y otro lee de vuelta cada registro | `placa.hex` y 600 palabras en la DDR3 |
| `tb_arranque` | El encendido con la flash de J10: un programa bien guardado llega al cargador sin respuesta por la UART y corre; con la suma mal, con un tamaño que no cabe o con la flash vacía, `imem` no se toca y corre `placa.hex`; el núcleo espera a que la flash quede libre, el botón de reset no repite el arranque y nada corre antes de que el reloj del núcleo sea estable | 4 placas con su flash |
| `tb_uart` | La UART con su salida en su entrada: la duración de cada bit, los bytes de ida y vuelta, la cola de 16, y que descarta el ruido y los bytes sin bit de parada | 27 bytes y 2 malos |
| `tb_usb` | El USB 2.0 contra un modelo del FT232H con sus tiempos más lentos: los bytes en los dos sentidos, los anchos de cada pulso, que el chip y la FPGA nunca manejen el bus a la vez, que con la cola de 16 llena los bytes esperen en el chip sin perderse, y que si la PC o el programa no leen se descarte en lugar de esperar para siempre | 10 ciclos por byte como máximo |
| `tb_hdmi` | La imagen de HDMI1: cada símbolo TMDS se decodifica y da su byte, con la disparidad acotada a ±8; tres cuadros completos de 1920 × 1080 y dos de 1280 × 720, píxel por píxel, con terminales de distinto tamaño, lugar y fondo, contra la fuente y la imagen de atrás, con sus sincronías, y el modo cambiando solo entre cuadros; los serializadores, leídos como los lee un monitor; y el sonido, seguido con las reglas del estándar: los avisos, las guardas, la revisión de cada paquete, el reloj y las muestras, en orden | 20,000 símbolos, 3 cuadros de 2200 × 1125, 2 de 1650 × 750, 4,002 muestras de sonido y 2,008 símbolos en serie |
| `tb_pantalla` | La terminal de texto contra un modelo que sube el texto copiando renglones: cada ciclo, el cursor, el formato, el lugar y cuánto le falta de borrar; letras, `\r`, `\n`, `\b`, `\f`, cursores y formatos al azar, con lo que llega mientras borra perdido; y la terminal completa leída por el puerto del video | 40,000 bytes, cursores y formatos; 3,883 bajadas |
| `tb_grafico` | La imagen en la DDR3, con un modelo de la MIG que a ratos no acepta órdenes ni datos: escrituras de bytes sueltos y de palabras, la paleta, y cuadros completos con escalas 7, 1, 3 y 0 en 1920 × 1080 y 1 y 3 en 1280 × 720, punto por punto contra un modelo, con las lecturas que pide cada renglón | 13,696 escrituras, 271,300 lecturas, 4 cuadros de 1920 × 1080 y 2 de 1280 × 720 |
| `tb_gpu` | La GPU contra un modelo que dibuja punto por punto, con la DDR3 que a ratos no acepta nada, y HDMI1 y el núcleo usándola a la vez: rectángulos llenos en todas las orillas; copias con transparente, espejos y escalas; tramos con textura, luz y perspectiva; triángulos con Z; lo que se sale por una orilla; que cada orden vea lo que se escribió antes; que un programa no herede los registros del anterior; el aviso, y la cola llena | 169 copias, 300 tramos y 120 triángulos; 44,907 escrituras y 23,633 lecturas; 11,481 puntos pasaron por la Z y 11,380 se taparon |
| `tb_perifericos` | Los pines, el PWM contra una cuenta hecha aparte, el sonido a su paso y en orden, por los pines y hacia HDMI1, y el I2C contra un modelo de una EEPROM y de un sensor que revisa sus tiempos, estira el reloj y a veces no contesta | 400 cambios al azar de los temporizadores y 322 muestras |
| `tb_producto` | La unidad que multiplica pesos por un vector contra la misma cuenta hecha con enteros: vectores de todos los largos, valores al azar y los de las orillas, con y sin huecos entre palabras |
| `tb_red` | La red contra un chip que le regresa lo que manda, con el reloj a la par del dato y 2 ns atrás: los bytes, el largo y el CRC contra uno calculado aparte; que ningún dato cambie cerca de los flancos del reloj; que una trama dañada no llegue, y que una que llega sin recoger la anterior se pierda sin tocarla | Tramas de 60 a 1514 bytes |
| `tb_oficiales` | [`riscv-tests`](https://github.com/riscv-software-src/riscv-tests), de la organización de RISC-V | 74 pruebas: todas las que aplican |

**Compruébalo en tu placa.** Estos ejemplos vienen en `MISIRI.exe` y sirven para saber si una placa, otro `.bit` o un cambio en el circuito está bien:

| Programa | Qué revisa | Qué debe salir |
|---|---|---|
| `raros` | Lo que contesta el núcleo en los casos raros: dividir entre 0, NaN, un `float` que no cabe en un entero | `todo como debe` |
| `sha256` | Muchas cuentas seguidas con enteros | El hash de `"abc"`, que empieza con `ba7816bf`, a 3,869 ciclos cada uno |
| `tiempos`, `ensamblador` | Los ciclos de cada instrucción y los de una función completa | 1, 2 o 6 junto a cada una; `suma 100, en 29 ciclos` |
| `trampas`, `temporizador` | Los errores que atiende y que los avisos llegan a tiempo exacto | `trampas atendidas: 20`; `separados entre 1000 y 1000 ciclos` |
| `costos` | Lo que tarda cada orden de la GPU, contra lo que se midió en la placa | `todo como debe` |
| `pines`, `temperatura` | Los 32 pines de J9, los dos PWM y sus avisos, sin conectar nada; el I2C con los chips de la placa | `32 pines: cada uno por su lado`; la temperatura y la EEPROM leída a 100 y a 375 kHz |
| `sonido`, `arbolito` | El sonido por HDMI1, con un monitor que tenga bocinas o salida de audífonos | Una caja de música; 45 piezas, con cada LED del árbol a tiempo |
| `red` | El conector de red, con el cable en un módem | Una dirección y `contesta ping`; y el `ping` desde una computadora de esa red |
| `faro` | La red, el sonido, la GPU, un PWM, los LEDs y el display en el mismo programa | Un barco por cada `ping` y, al terminar con `q`, `0 tarde`: ningún cuadro se atrasó |
| `depurar` | GDB, por la UART: paso a paso, puntos de paro (uno, en el circuito) y vigilar una variable | Que `watch todo.suma` se detenga en `llenar`, con la suma en 70 |
| Los ocho juegos | Todo a la vez, durante el tiempo que se quiera | Que sigan jugando solos, sin trabarse, ensuciar la imagen ni cortar el sonido |

`enteros`, `flotantes`, `funciones`, `memoria` e `interrupciones` se revisan en el simulador, que dice si terminaron bien.

**Lo que ya se vio funcionar.** En simulación, también con las pruebas que publica la organización de RISC-V, y en la placa AX7035B: arranca desde su flash, cuenta en los LEDs, escribe en el display, habla por la UART y por el USB 2.0 y recibe programas por los dos, el botón de reset reinicia el programa y la GPU dibuja; un programa leyó 1 MiB seguido por el USB sin perder un byte; los 32 pines de J9 suben y bajan cada uno por su lado, el PWM da sus frecuencias, el sensor de temperatura y la EEPROM contestan y el sonido se oye en el monitor, por HDMI1, sin que la cola se vacíe (falta oírlo en una bocina conectada a J9); por la red, un módem le dio su dirección, trajo páginas de internet y contestó 5,000 pings seguidos, de 0 a 1472 bytes, sin perder ninguno, que mandó ella misma con otra dirección a través del módem (falta hacerlo desde una computadora); los programas del menú *Rendimiento* dan ahí los mismos ciclos que en el simulador de `MISIRI.exe`, salvo lo que esperan a la UART y a la GPU, y `atrapa` se juega con las teclas que manda su pestaña *Placa*. En 1280 × 720, un cuadro mide en la placa 1,000,421 ciclos: 59.97 por segundo. En el monitor, por HDMI1, se vieron la terminal, las imágenes que calcula el núcleo y las que dibuja la GPU. El arranque desde la flash de J10, por ahora solo en simulación.

Para saber si las pruebas encuentran errores, se metieron 273 a propósito en el RTL, uno a la vez. Detectan 269; los otros cuatro no cambian lo que hace el circuito, porque quitan una protección que otra parte ya cumple.

---

## Trabajar con el circuito

Desde la raíz del repo, con Vivado y Python 3:

```
vivado -mode batch -source scripts/vivado/build.tcl -tclargs sim      Corre todas las pruebas
vivado -mode batch -source scripts/vivado/build.tcl -tclargs check    Revisa el RTL; falla si a algún módulo le sobra un puerto
vivado -mode batch -source scripts/vivado/build.tcl -tclargs measure  Mide el reloj máximo y el tamaño
vivado -mode batch -source scripts/vivado/build.tcl -tclargs synth programa.hex   Sintetiza con tu programa adentro
vivado -mode batch -source scripts/vivado/build.tcl -tclargs bit programa.hex     Genera el .bit para la placa
vivado -mode batch -source scripts/vivado/build.tcl -tclargs cargar   Carga ese .bit en la placa por JTAG
vivado -mode batch -source scripts/vivado/build.tcl -tclargs grabar   Lo graba en la flash: la placa arranca sola
python scripts/sw/compilar.py                                         Recompila los programas; necesita GCC para RISC-V
```

Sin Vivado, en Linux y con Verilator 5, `bash scripts/verilator.sh` corre las mismas pruebas, y cada una con datos distintos cada vez que se corre; GitHub las corre así en cada cambio que se propone.

Los programas ya compilados están en `sw/hex`, así que para simular no hace falta compilador. Para correr también `riscv-tests` hay que descargarlas y prepararlas con `scripts/sw/oficiales.py`, que dice cómo.

### Si vas a cambiar algo

- Cada instrucción tarda un número fijo de ciclos, que da `decode` y nunca depende de los datos.
- Ningún puerto sin usar y ninguna instrucción ignorada en silencio: se usa, se quita o causa una trampa. `check` lo revisa.
- El reset es síncrono y activo en 0 en todos los módulos.
- Un archivo nuevo en `rtl/` o `tb/` entra solo a `check` y a `sim`; para verlo en Vivado, corre el modo `project`.
- Si cambia lo que tarda algo, un registro o una dirección, cambia también el simulador, [`ide/Maquina.cs`](../ide/Maquina.cs): `MISIRI.exe --probar .` compara los dos.
- [`chip/`](../chip/README.md) toma el lugar de `imem`, `dmem`, `ram` y `regfile_32x32` con los mismos puertos: si cambian aquí, cambian allá.
