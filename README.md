# MISIRI Core

**Español** · [English](README.en.md)

![Un ajolote dormido sobre un chip que dice MISIRI, en el fondo de un canal con flores, burbujas y la luna reflejada en el agua](docs/img/ajolote.png)

Procesador RISC-V de 32 bits, en Verilog, en el que **cada instrucción tarda siempre lo mismo, sin importar los datos**. El tiempo de un programa se cuenta, no se estima.

Ejecuta 78 instrucciones: enteros, multiplicación y división, punto flotante de 32 bits, registros de control e interrupciones. Corre programas en C compilados con GCC. Lee programas y datos de una memoria flash, y trae un temporizador. En los términos del estándar es un RV32IM con Zicsr y Zfinx, en modo máquina.

| | |
|---|---|
| **[MISIRI.exe](https://github.com/noescine/misiri-core/releases)** | Para escribir un programa, correrlo en la PC sin Vivado ni placa, medir cuánto tarda y mandarlo a la placa |
| **[Manual del programador](docs/MANUAL_DEL_PROGRAMADOR.pdf)** | Cómo hacer un juego o un programa para MISIRI, o traer uno que ya existe: qué puede hacer la máquina y qué no, un juego completo explicado parte por parte, dibujar en 2D y en 3D, cada función de `misiri.h` con lo que tarda, y recetas |
| **[Hoja de datos (PDF)](docs/datasheet.pdf)** | El mapa de memoria, cada registro bit por bit, las interrupciones, los pines, los tiempos y el consumo, para consultar algo rápido |
| **[Documento de arquitectura (PDF)](docs/arquitectura/arquitectura.pdf)** | Cada módulo por dentro, el recorrido de los datos paso a paso, las 78 instrucciones y el porqué del diseño |

---

## Hecho en MISIRI

Todo esto lo dibujan programas de MISIRI: el núcleo decide, la GPU pinta y sale por HDMI1. Las tres pinturas están hechas en `pintar`, con las mismas teclas que tendría que apretar una persona. Las imágenes se guardaron con el simulador de `MISIRI.exe`.

| | |
|---|---|
| ![Un taller: a la izquierda, un relojero de bigote pone notas en una banda; a la derecha, un pulpo morado con boina las recibe y pinta un cuadro con muchos brazos; al fondo, tres puertas cerradas](docs/img/taller.png) | ![Un atardecer en el mar, con un velero y una jacaranda en flor sobre un cerro](docs/img/atardecer.png) |
| **El taller.** Así es MISIRI por dentro: el núcleo es un relojero que nunca se atrasa y deja sus pedidos en una cola de 64; la GPU los toma y pinta. Las tres puertas cerradas del fondo son lo que le faltaba cuando se pintó: pines, sonido y relojes para medir lo de afuera. La 1.3.0 las abrió | **Atardecer con jacaranda** |
| ![Un árbol de flores moradas que crece desde un chip enterrado](docs/img/jacaranda.png) | ![Un cuarto en primera persona, con paredes de ladrillo y de madera, dos orbes azules, piso de losas y techo con vigas](docs/img/laberinto.png) |
| **`jacaranda`**, un programa: el árbol crece solo y cada vez sale distinto | **`laberinto`**, en 3D a 60 cuadros por segundo |
| ![Un árbol de Navidad que es un circuito impreso, con un LED por nota y sus pistas hasta un chip que dice MISIRI; a un lado, un ajolote con bufanda, y al frente ocho faroles de papel en la nieve](docs/img/arbolito.png) | ![Cientos de luciérnagas encendidas sobre un claro del bosque, de noche](docs/img/luciernagas.png) |
| **`arbolito`** toca 45 piezas tranquilas, del Canon de Pachelbel a Satie: cada nota sale del chip, corre por su pista y suena cuando prende su LED | **`luciernagas`**: 380 que acaban brillando juntas sin que nadie las dirija |

![Un faro de noche sobre una isla de piedra, con su luz hacia la izquierda, la luna sobre el mar y cinco veleros de colores](docs/img/faro.png)

**`faro`** lo usa todo a la vez: cada `ping` que le llega a la placa por la red es un barco que entra a la bahía con su campana, mientras suena una barcarola, el faro gira a 60 cuadros por segundo, los LEDs dicen hacia dónde apunta, un LED en J9 se enciende cuando te da en la cara y el display cuenta los barcos.

![Un chip abierto en capas que flotan una sobre otra: abajo la placa con sus hilos dorados, encima las compuertas y las memorias, y arriba cinco metales y una cuadrícula naranja; a la izquierda, la lista de las nueve capas](docs/img/maqueta.png)

**`maqueta`** es el chip de 130 nanómetros que se está diseñando con este mismo circuito, a escala: sus 23 memorias, sus compuertas donde van quedando y cuánto cable lleva cada metal. Gira sola y va señalando cada parte; con `c` se abre en nueve capas y con `1` a `9` se prende y se apaga cada una. Sigue en diseño: no se ha fabricado.

![Arriba, 160 neuronas de colores; en medio, una barra por letra; abajo, el texto que va escribiendo y dieciséis palabras, con la escogida marcada](docs/img/modelo.png)

**`modelo`** es una red de 96,000 pesos que escribe texto, toda dentro del chip. Arriba están sus 160 neuronas; abajo, las dieciséis palabras que pensó antes de decir una. No entiende lo que escribe: aprendió qué letra suele ir después, leyendo los documentos de MISIRI.

![Una tira de papel perforado pasa por un peine de metal; el diente que suena está levantado. Abajo, 128 neuronas de colores y 48 barras, con la escogida en naranja](docs/img/tonadas.png)

**`tonadas`** es una caja de música que compone mientras toca. La misma clase de red, con 64,512 pesos, aprendió de 912 melodías populares de la [Nottingham Music Database](http://abc.sourceforge.net/NMD/): escoge compás, acordes y notas, piensa 48 versiones de cada frase y toca la que más le convence. Cada hoyo de la tira suena por el monitor cuando llega al peine.

Para ver cómo se pinta una de las pinturas, trazo por trazo, en tu monitor:

```
MISIRI.exe --cargar USB sw\hex\pintar.hex < sw\dibujos\taller.txt
```

### Juegos

Ocho juegos completos, cada uno en un solo archivo de C que cabe, con todo y dibujos, en los 32 KiB del programa. Salen a 1280 × 720 (`oblea`, con puntos de 2 × 2) y, medidos en la placa, a 60 cuadros por segundo; `voxel`, a 59. Juegan solos, y así prueban de corrido el núcleo, la GPU, la DDR3 y el video; con las teclas que salen en pantalla juegas tú (`tetris` empieza contigo, y con `p` sigue solo). Suenan por el monitor, con música original y efectos.

| | |
|---|---|
| ![Un pasillo de fábrica visto en primera persona, con un robot tirado en el piso y un tablero con salud, remaches y blindaje](docs/img/oblea.png) | ![Una avioneta blanca y roja sobre el mar, con una costa verde al fondo y un mapa en la esquina](docs/img/vuelo.png) |
| **`oblea`**: tres niveles en una fábrica de chips donde despertaron las máquinas | **`vuelo`**: pasear en avioneta sobre cuatro paisajes |
| ![Una isla de cubos con pasto, piedra y playa junto al mar, y ocho bloques para escoger abajo](docs/img/voxel.png) | ![Un soldado que corre y dispara en una selva al atardecer, con puentes, cascadas y enemigos](docs/img/contra.png) |
| **`voxel`**: una isla de cubos para recorrer, cavar y construir | **`contra`**: correr y disparar en ocho direcciones |

Los otros cuatro son `mario5` (*Super MISIRI Bros*, ocho mundos), `pacman`, `tetris` y `flappibird`. Son versiones propias, escritas para este chip como pruebas de concepto: sirven para probar el circuito y para enseñar a programarlo. No son copias ni productos oficiales, no tienen relación con los dueños de los juegos en que se inspiran y no hay fines de lucro. Los nombres son de sus dueños: si alguno pide que se retire un juego, se retira; basta con abrir un [issue](https://github.com/noescine/misiri-core/issues).

---

## Pruébalo

![La aplicación con el ejemplo jacaranda: el código arriba y, en la pestaña Pantalla, lo que dibuja en HDMI1, un árbol en flor que creció desde un chip enterrado](docs/img/aplicacion.png)

1. Descarga `MISIRI.exe` de la [página de versiones](https://github.com/noescine/misiri-core/releases). Es para Windows y no se instala.
2. Descarga un GCC para RISC-V: el menú *Ayuda* lleva a uno gratuito.
3. Elige un programa en *Ejemplos*, o escribe el tuyo, y compílalo con **F7**: la consola dice qué avisó el compilador. **F5** simula en la PC lo último que compilaste, en las pestañas del simulador: qué imprimió el programa y cuántos ciclos tardaría en la placa. Lo que escribas bajo su salida le llega por la UART, y abajo se ven los LEDs y el display, como en la placa. Lo que dibuja en HDMI1 sale en la pestaña *Pantalla*, y con ella a la vista cada tecla le llega al programa al momento; lo que toca suena en las bocinas de la PC. Los ejemplos van separados en juegos, 2D, 3D, periféricos, cálculo, el núcleo y la GPU paso a paso, y las pruebas del núcleo. Para empezar el tuyo están los dos juegos que el manual arma paso a paso, uno mínimo y uno de plataformas, y ya crecidos, `atrapa` y `mundo`; `plaza`, la base de un juego en 3D, y `giro`, un programa escrito como los de la PC con la capa que lo trae a MISIRI. `pintar` es un lienzo para dibujar con las flechas; `jacaranda`, un árbol que crece desde un chip y florece; `luciernagas`, 380 luces que acaban brillando juntas; `modelo`, un modelo de lenguaje de 96,000 pesos y 160 neuronas con memoria, que le sigue a lo que le escribas y siempre tarda lo mismo en cada letra. Lo que guardes en `Documentos\MISIRI` sale en *Ejemplos › Mis programas*.
4. Con la placa, **F8** le manda lo último que compilaste por el cable de la UART o por el USB 2.0 de la placa, el que escojas en la pestaña *Placa* (si están los dos, empieza con el USB, que es más rápido), y ahí mismo se ve lo que imprime. El menú *Rendimiento* mide en la FPGA los once programas más exigentes, todos o por grupo, y da una tabla con lo que tardó cada uno y los ciclos que contó. El menú *Placa* también pone el circuito (`.bit`) en la FPGA o en su flash, con el Vivado que tengas instalado, y eso se hace una vez; y con una flash W25Q en el conector J10, *Guardar el programa* lo deja ahí para que la placa encienda con él.
5. Para ir paso a paso en la placa, pon `depurar();` en tu programa y conéctale GDB por la UART: puntos de paro, variables y quién llamó a quién (sección 17 del manual).
6. Sin cargarle nada, la placa enciende con un programa que dice MISIRI en el monitor y muestra el texto que le mandes desde la pestaña *Placa*, por la UART o por el USB. Si es C o ensamblador, lo ejecuta y dice el resultado: un renglón, una función o un programa corto. Con `help` dice qué hace cada parte de la placa y cómo probarla. Con el cable de red en un módem, `red` pide su dirección, `ping google.com` mide cuánto tarda en contestar y `web example.com` muestra el texto de una página (de las que van sin cifrar, `http`).

```c
#include "misiri.h"

int main(void) {
    volatile float a = 1.5f, b = 2.25f;
    u32 antes = leer_csr(mcycle);
    float c = a * b;
    u32 ciclos = leer_csr(mcycle) - antes - 1;   // 1: lo que tarda la primera lectura

    imprimir_num(ciclos); imprimir(" ciclos\n");  // Siempre los mismos, con cualquier par de números
    return c != 3.375f;                          // 0: todo salió bien
}
```

La aplicación cuenta los mismos ciclos que el circuito. ¿Hiciste algo con MISIRI, o encontraste un programa que no da lo que debe? Cuéntalo en [*Issues*](https://github.com/noescine/misiri-core/issues).

---

## En cifras

| Qué | Cuánto |
|---|---|
| Ciclos por instrucción | 1, 2 o 6, según cuál sea |
| Memoria | 32 KiB para el programa, 128 KiB para los datos y hasta 16 MiB de flash SPI (W25Q, aparte de la de configuración) |
| Reloj | 60 MHz en la placa; 62.9 MHz como máximo, 63.8 sin punto flotante |
| Tamaño | 4,260 LUT, el 20 % de la FPGA; 2,329 sin punto flotante |
| Punto flotante | 33 veces más rápido que calcularlo con instrucciones de enteros, en la prueba `mandelbrot` |
| Gráficos 2D, en la placa | A 1280 × 720 y 60 cuadros por segundo, con una GPU que dibuja mientras el núcleo hace otra cosa: 1,800 mariposas con color transparente, un toro de alambre de 4,096 líneas o 512 pelotas de 32 × 32, que al núcleo le cuestan 0.21 ms por cuadro. Llena la pantalla 17 veces más rápido que él, y copia una imagen de 1280 × 720 en 10.3 ms. Son los ejemplos `video`, `gpu` y `costos` |
| Gráficos 3D, en la placa | También a 1280 × 720 y 60 cuadros por segundo: un laberinto en primera persona con paredes, piso y techo con seis texturas de 64 × 64 y luz, en 12.4 ms por cuadro, y dos anillos enlazados de 3,072 triángulos con textura, luz y brillo, en 13.0 ms, de los 16.7 que hay. Son `laberinto` y `anillos` |
| Cálculo, a 60 MHz, medido en la placa | 1,000 dígitos de π en 45 ms y 5,000 en 1.03 s; una matriz de 64 × 64 por otra en 12.4 ms, a 2.8 ciclos por multiplicación con su suma (42 MFLOPS); un hash SHA-256 cada 3,869 ciclos; una generación del juego de la vida de 640 × 352 células en 22.1 ms, con su dibujo; un plasma de 640 × 344 en 7.3 ms; un Mandelbrot de 1920 × 1080 en 2.2 s, y un raytracer de cinco esferas con sombras y reflejos, también de 1920 × 1080, en 7.0 s. Son `pi`, `matrices`, `sha256`, `vida`, `video`, `fractal` y `raytracer`; *Rendimiento › Medir todo* (o `MISIRI.exe --rendimiento`) los mide de una vez en la placa, con los de la GPU |
| CoreMark, medido en la placa | 3.69 por MHz: 221 a 60 MHz, con GCC 15.2 y `-O2 -funroll-all-loops -mbranch-cost=1`. Tres corridas dieron los mismos 678,041,603 ciclos. Lo repite `scripts/sw/coremark.py`; la sección 11 del documento de arquitectura lo compara con otros núcleos |
| Redes de neuronas, en la placa | `producto` multiplica 16 pesos de 2 bits y los suma en lo que tardan un `lw` y un `sw`. Con él, el ejemplo `modelo`, una red de 96,000 pesos que escribe texto, lee una letra en 0.5 ms: 12.9 veces más rápido que con el núcleo solo. `tonadas` compone música con la misma unidad |
| Sonido | Estéreo de 16 bits a 48 kHz, por HDMI1 junto con la imagen; también por dos pines de J9, con una resistencia y un condensador en cada uno. Es el ejemplo `sonido` |
| Para conectarle cosas, en la placa | En el conector J9: 32 pines de 3.3 V, dos de ellos con PWM, e I2C, que también lee el sensor de temperatura y la EEPROM de la placa. Son `pines` y `temperatura`, y el manual dice qué va en cada pin. En el conector de red, Ethernet a 100 Mb/s: con el cable en un módem, `red` pide su dirección y contesta `ping`, y cualquier programa puede pedir una página o un archivo con `red_web` |
| Comprobado | En simulación, también con las pruebas que publica la organización de RISC-V, y en la placa AX7035B: arranca desde su flash, cuenta en los LEDs, escribe en el display, habla por la UART y por el USB 2.0 y recibe programas por los dos, el botón de reset reinicia el programa y la GPU dibuja; un programa leyó 1 MiB seguido por el USB sin perder un byte; los 32 pines de J9 suben y bajan cada uno por su lado, el PWM da sus frecuencias, el sensor de temperatura y la EEPROM contestan y el sonido se oye en el monitor, por HDMI1, sin que la cola se vacíe (falta oírlo en una bocina conectada a J9); por la red, un módem le dio su dirección, trajo páginas de internet y contestó 5,000 pings seguidos, de 0 a 1472 bytes, sin perder ninguno, que mandó ella misma con otra dirección a través del módem (falta hacerlo desde una computadora); los programas del menú *Rendimiento* dan ahí los mismos ciclos que en el simulador de `MISIRI.exe`, salvo lo que esperan a la UART y a la GPU, y `atrapa` se juega con las teclas que manda su pestaña *Placa*. En 1280 × 720, un cuadro mide en la placa 1,000,421 ciclos: 59.97 por segundo. En el monitor, por HDMI1, se vieron la terminal, las imágenes que calcula el núcleo y las que dibuja la GPU. El arranque desde la flash de J10, por ahora solo en simulación |

El reloj máximo y el tamaño son los que da Vivado, después del ruteo, para la FPGA de la placa Alinx AX7035B: una Artix-7 35T. En la placa, a 60 MHz, sobran 0.25 ns por ciclo.

---

## Qué promete y qué no

**Promete**, y las pruebas lo comprueban, que cada instrucción tarda esto:

| Ciclos | Instrucciones | Cuántas |
|---|---|---|
| 1 | Las de enteros, incluidas multiplicar, cargas, almacenamientos y saltos; las de control, y las de punto flotante que no están abajo | 63 |
| 2 | `FADD.S` `FSUB.S` `FMUL.S` `FMADD.S` `FMSUB.S` `FNMSUB.S` `FNMADD.S` `FCVT.S.W` `FCVT.S.WU` | 9 |
| 6 | `DIV` `DIVU` `REM` `REMU` `FDIV.S` `FSQRT.S` | 6 |

Un salto tarda lo mismo si se toma o no, y una división, lo mismo con cualquier par de números. Aparte solo se cuentan un ciclo al arrancar y, en cada trampa o interrupción, un ciclo más los que llevara la instrucción que se abandona. `WFI` espera a propósito.

**Las memorias lentas también tienen su tiempo.** Las internas contestan sin espera. Una flash no puede, así que el núcleo la espera, y esa espera es siempre igual: leer un dato de ella son 134 ciclos, sea cual sea la dirección. Si llega una interrupción a la mitad, la lectura se abandona y se repite al volver: la interrupción entra en el mismo tiempo de siempre.

**No promete:**

- **Velocidad.** Casi todas las instrucciones hacen su recorrido completo en un ciclo, y por eso el ciclo es largo.
- **El tiempo de lo que se conecte al bus externo.** El núcleo espera lo que ese aparato tarde. Con uno que tarde siempre lo mismo, el tiempo sigue siendo exacto.
- **El tiempo de grabar la flash.** Borrar y grabar dependen del chip.

---

## Qué es el núcleo y qué no

![Núcleo, memorias y lo que los rodea](docs/arquitectura/capas.svg)

- **Núcleo:** `misiri_top` y lo que contiene. Pide instrucciones, las ejecuta y decide cuál sigue.
- **Memoria y periféricos:** están del otro lado de los dos buses. Guardan y contestan; no saben nada de instrucciones.
- **Alrededor:** la aplicación, los programas, las pruebas y los scripts.

`misiri_soc` une el núcleo con su memoria, el temporizador y el controlador de la flash: es lo que corre un programa.

---

## Camino de datos

![Camino de datos de MISIRI](docs/arquitectura/camino_de_datos.svg)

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
| `flash_sck` `flash_cs_n` `flash_mosi` | salida | 1 | Reloj, selección y dato hacia la flash |
| `flash_miso` | entrada | 1 | Dato que viene de la flash |

Parámetros: `IMEM_FILE` es el programa, en hexadecimal; `IMEM_WORDS` y `DMEM_WORDS`, el tamaño de cada memoria en palabras de 32 bits (potencias de 2); `FPU = 0` quita el punto flotante.

[`misiri_completo`](rtl/misiri_completo.v) lo une con sus aparatos, los que son iguales en una placa o en un chip: la consola, la carga de programas, los pines, el sonido, el video y la GPU. En la placa AX7035B, [`ax7035b_top`](rtl/board/ax7035b_top.v) le da un reloj de 60 MHz, que saca con un MMCM de los 50 MHz del oscilador, y el botón de reset; le agrega al bus externo los cuatro LEDs (`0x20000010`), el display de seis dígitos (`0x20000014`) y la red, y lo conecta con la DDR3, con HDMI1 y con una flash SPI externa en el conector J10; la de configuración de la FPGA no se toca. La consola sale por una UART a 921600 baudios, por el USB de la placa (`CONSOLA` la usa; su estado en `0x20000018` y el byte recibido en `0x2000001C`). Un [`cargador`](rtl/peripherals/cargador.v) escucha la UART y recibe un programa, lo escribe en la memoria de programa y lo arranca, sin Vivado (`MISIRI.exe --cargar COM3 programa.hex`, o **F8** en la aplicación). También escucha el USB 2.0 de la placa, un FT232H que maneja [`usb`](rtl/peripherals/usb.v) (`--cargar USB programa.hex`), y contesta por el que le mandó el programa: uno de 32 KiB tarda 0.36 s por la UART y 9 ms por el USB. Lo que un programa imprime sale por el que lo cargó, sin cambiarle nada, y también después del botón de reset; con `SALIDA` (`0x2000003C`) puede escoger la UART, el USB o los dos. El que no lleva la consola lo avisa cada 2.2 s, y lo que llega se lee de los dos. De la placa a la PC, 100 KB por el USB tardan 28 ms. En el otro sentido, lo que el programa todavía no lee espera en el FT232H, hasta 8.7 ms, así que se le puede mandar un archivo sin pausas; por la UART solo hay lugar para 16 bytes. Al encender, [`arranque`](rtl/peripherals/arranque.v) carga el programa guardado en la flash externa, si hay uno bien guardado (`MISIRI.exe --guardar USB programa.hex`). Por HDMI1 sale una imagen de 1920 × 1080 a 30 Hz o de 1280 × 720 a 60 Hz, como escoja el programa (`VIDEO_MODO`, `0x20000038`), con sus relojes de un MMCM: una terminal de texto encima de una imagen a color, y el sonido. [`pantalla`](rtl/peripherals/pantalla.v) guarda las letras de la terminal, de hasta 240 × 67, con el tamaño de letra y el lugar que escoja el programa (`0x20000030` y `0x20000034`); `CONSOLA` escribe ahí y en la UART, `PANTALLA` (`0x20000020`) solo ahí y `PANTALLA_CURSOR` (`0x20000024`) mueve el cursor. La imagen vive en la DDR3 de la placa, que maneja la MIG de Xilinx: el núcleo solo la escribe, en `0x28000000`, y sigue; [`grafico`](rtl/peripherals/grafico.v) lleva esas escrituras a la memoria por una [`cola`](rtl/peripherals/cola.v) y lee la imagen para el video, con un byte por punto, una paleta de 256 colores, de 1 a 15 pixeles por punto y 32 imágenes para cambiar de una a otra. [`gpu`](rtl/peripherals/gpu.v) dibuja en esas imágenes mientras el núcleo hace otra cosa: llena rectángulos, copia dibujos con color transparente, espejo y escala, y pinta con textura y luz columnas de pared, pisos y techos en perspectiva y triángulos con Z; sus órdenes esperan en una cola de 64 escrituras (`0x20001000` a `0x20001068`), usa la DDR3 cuando el video y el núcleo la dejan libre, avisa por la interrupción 1 y empieza cada programa con sus registros en 0. [`video`](rtl/peripherals/video.v) junta la imagen y la terminal; [`hdmi`](rtl/peripherals/hdmi.v) las vuelve la señal de HDMI1 y, entre renglón y renglón, manda el sonido en los paquetes que arma [`paquetes`](rtl/peripherals/paquetes.v). [`perifericos`](rtl/peripherals/perifericos.v) lleva a J9 los pines, el PWM, el sonido y el I2C, y [`red`](rtl/peripherals/red.v) manda y recibe tramas de Ethernet por el conector de red, con su CRC y una guardada de cada lado; lo que dicen las tramas (ARP, DHCP, DNS, `ping` y pedir una página) lo hace en C `misiri.h`. Los pines de todo están en [`constrs/AX7035B.xdc`](constrs/AX7035B.xdc).

| Direcciones | Qué hay |
|---|---|
| `0x00000000` a `0x00007FFF` | `imem`: el programa y sus constantes, de solo lectura |
| `0x10000000` a `0x1001FFFF` | `dmem`: los datos |
| `0x20000000` a `0x2FFFFFFF` | El bus externo; en la placa, de `0x28000000` en adelante, la imagen de HDMI1 en la DDR3, y de `0x20000040` a `0x2000009C`, los pines, el PWM, el sonido, el I2C, la red y los productos de `modelo` |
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

Las primeras instrucciones de [`basico`](sw/programas/basico.S): diez instrucciones, 17 ciclos.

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
| `tb_oficiales` | [`riscv-tests`](https://github.com/riscv-software-src/riscv-tests), de la organización de RISC-V | 73 pruebas: todas las que aplican |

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
| `depurar` | GDB, por la UART: paso a paso, puntos de paro y vigilar una variable, sin nada en el circuito | Que `watch todo.suma` se detenga en `llenar`, con la suma en 70 |
| Los ocho juegos | Todo a la vez, durante el tiempo que se quiera | Que sigan jugando solos, sin trabarse, ensuciar la imagen ni cortar el sonido |

`enteros`, `flotantes`, `funciones`, `memoria` e `interrupciones` se revisan en el simulador, que dice si terminaron bien.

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

---

## Carpetas

| Carpeta | Contenido |
|---|---|
| `rtl/` | El núcleo, las memorias y los periféricos, un módulo por archivo; `rtl/board/`, el sistema en la placa; `rtl/CORE/CORE.xpr` es el proyecto de Vivado |
| `chip/` | MISIRI como un chip de 130 nm, en diseño: las patas, la SDRAM y las memorias, con sus pruebas, y lo que piden Yosys y LibreLane para acomodarlo |
| `tb/` | Las pruebas y el modelo de referencia |
| `ide/` | El código de `MISIRI.exe`; se construye con `ide\compilar.cmd` |
| `sw/` | Programas en C y en ensamblador, y lo que necesitan para arrancar; `sw/dibujos/`, tres pinturas para `pintar`; `sw/modelo/`, cómo se entrena `modelo` con tu propio texto |
| `constrs/` | Pines de la placa AX7035B que usa `ax7035b_top`: reloj, botón de reset, LEDs, display, UART, USB 2.0, flash, HDMI1, J9, I2C y red |
| `scripts/` | Compilar los programas, simular, sintetizar y medir |
| `docs/` | El manual del programador, la hoja de datos y el documento de arquitectura |

---

## Licencia

**Creative Commons BY-NC-ND 4.0**  
- Uso no comercial.  
- No se permiten obras derivadas sin autorización explícita.  
- Atribución obligatoria al autor.

© 2025 David Alexander Ramírez Díaz  
Todos los derechos reservados.

---

**MISIRI** – Núcleo RISC-V hecho en México, con identidad y determinismo.  
Para preguntas o reportes, abre un [*issue*](https://github.com/noescine/misiri-core/issues).
