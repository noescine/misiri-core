# MISIRI Core

**Español** · [English](README.en.md)

![Un ajolote dormido sobre un chip que dice MISIRI, en el fondo de un canal con flores, burbujas y la luna reflejada en el agua](docs/img/ajolote.png)

**Un procesador diseñado en México, que ya funciona en una placa y ya tiene el plano para fabricarse como chip.** Es un RISC-V de 32 bits, en Verilog, en el que **cada instrucción tarda siempre lo mismo, sin importar los datos**: el tiempo de un programa se cuenta, no se estima.

Ejecuta 78 instrucciones: enteros, multiplicación y división, punto flotante de 32 bits, registros de control e interrupciones. Corre programas en C compilados con GCC. En los términos del estándar es un RV32IM con Zicsr y Zfinx, en modo máquina. En la placa, que lleva una FPGA, lo acompañan su propia GPU, video y sonido por HDMI, USB y red. El [chip](#el-chip) es de 130 nanómetros y no se ha fabricado. Entre lo que corre está [`modelo`](#modelo-un-modelo-de-lenguaje-dentro-de-misiri), un modelo de lenguaje que escribe texto sin salir de los 32 KiB del programa.

## ¿A qué vienes?

| Vienes por | Empieza en | Ahí está |
|---|---|---|
| **El panorama**: qué significa para México, sin saber de circuitos | **[`docs/MEXICO.md`](docs/MEXICO.md)** | Qué es, en palabras de todos los días; qué está demostrado y cómo comprobarlo; por qué le importa al país, y qué falta para fabricarlo |
| **El software**: hacer un juego o un programa, o nada más probarlo | **[`sw/`](sw/README.md)** | Cómo escribir, simular y mandar un programa con `MISIRI.exe`, los ejemplos y qué leer del manual. No pide saber de circuitos, y sin placa también se puede |
| **El RTL**: entender el circuito, cambiarlo o usarlo en otro diseño | **[`rtl/`](rtl/README.md)** | En qué orden leer el Verilog, el camino de los datos, los puertos, las instrucciones, las pruebas y cómo se sintetiza |
| **La fabricación del chip**: ver cómo un Verilog se vuelve silicio | **[`chip/`](chip/README.md)** | El diseño para una fábrica, sus cifras, y una guía para estudiarlo paso a paso |

Para consultar un dato: la **[hoja de datos](docs/datasheet.pdf)** trae el mapa de memoria, cada registro bit por bit, las interrupciones, los pines, los tiempos y el consumo. Los documentos completos son el **[manual del programador](docs/MANUAL_DEL_PROGRAMADOR.pdf)**, para el software, y el **[documento de arquitectura](docs/arquitectura/arquitectura.pdf)**, para el circuito. **[`MISIRI.exe`](https://github.com/noescine/misiri-core/releases)** se descarga de la página de versiones.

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

**`maqueta`** es el [chip de 130 nanómetros](chip/README.md) hecho con este mismo circuito, a escala: sus 23 memorias, sus compuertas donde quedaron y cuánto cable lleva cada metal. Gira sola y va señalando cada parte; con `c` se abre en nueve capas y con `1` a `9` se prende y se apaga cada una. No se ha fabricado.

![Una tira de papel perforado pasa por un peine de metal; el diente que suena está levantado. Abajo, 128 neuronas de colores y 48 barras, con la escogida en naranja](docs/img/tonadas.png)

**`tonadas`** es una caja de música que compone mientras toca: una red de neuronas de 64,512 pesos que aprendió de 912 melodías populares de la [Nottingham Music Database](http://abc.sourceforge.net/NMD/). Escoge compás, acordes y notas, piensa 48 versiones de cada frase y toca la que más le convence. Cada hoyo de la tira suena por el monitor cuando llega al peine.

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

## `modelo`: un modelo de lenguaje dentro de MISIRI

![Arriba, 160 neuronas de colores; en medio, una barra por letra; abajo, el texto que va escribiendo y dieciséis palabras, con la escogida marcada](docs/img/modelo.png)

[`modelo`](sw/programas/modelo.c) escribe en español, letra por letra, **sin una PC, sin internet y sin sistema operativo**: la red, sus 96,000 pesos y el dibujo caben en los 32 KiB del programa. En la imagen, arriba están sus 160 neuronas; en medio, qué tan probable ve cada letra; abajo, lo que lleva escrito y las dieciséis palabras que pensó antes de escoger una.

| Qué puede hacer | Cómo |
|---|---|
| Seguirle a lo que escribas | Le mandas el principio de una frase desde la pestaña *Placa* o la del simulador; se calla, escucha y le sigue |
| Pensar antes de hablar | Por cada palabra que dice piensa dieciséis, cada una con la que le seguiría, y dice la que más le convence. Recuerda los últimos 64 pares de palabras para no repetirse |
| Tardar siempre lo mismo | Leer una letra son 29,968 ciclos, 0.5 ms a 60 MHz, sea cual sea. El programa los cuenta, y termina con error si alguna vez cambian |
| Aprender de otro texto | `python sw/modelo/entrenar.py mi_texto.txt mi_modelo.c` lo entrena en tu PC, en unos minutos, y deja el programa listo para compilar |

**Cómo es por dentro.** Es una red recurrente (GRU): con cada letra que lee cambia su memoria, y de cómo quedó escoge la que sigue. Cada peso ocupa 2 bits, y en la placa los multiplica un circuito hecho para eso, [`producto.v`](rtl/peripherals/producto.v), de 16 en 16: 12.9 veces más rápido que el núcleo solo.

**Qué tan bien escribe.** De cada mil palabras que dice, 996 existen en los textos con que aprendió, y de cada cien pares de palabras seguidas, 86.

**Qué no puede.** No entiende lo que escribe, no contesta preguntas y no sabe nada del mundo: aprendió qué letra suele ir después leyendo 440 mil letras de los documentos y el código de MISIRI, así que solo suena a ellos. Sus frases llevan palabras buenas que muchas veces no dicen nada. Conoce 30 signos: de la `a` a la `z`, sin acentos ni `ñ`, el espacio, el punto, la coma y el cambio de renglón.

Está en *Ejemplos › Cálculo*. `tonadas`, la caja de música de arriba, es su pariente: la misma clase de red, que en lugar de letras escoge notas.

---

## Pruébalo

![La aplicación con el ejemplo jacaranda: el código arriba y, en la pestaña Pantalla, lo que dibuja en HDMI1, un árbol en flor que creció desde un chip enterrado](docs/img/aplicacion.png)

1. Descarga `MISIRI.exe` de la [página de versiones](https://github.com/noescine/misiri-core/releases). Es para Windows y no se instala.
2. Descarga un GCC para RISC-V: el menú *Ayuda* lleva a uno gratuito.
3. Elige un programa en *Ejemplos*, compílalo con **F7** y simúlalo con **F5**: lo que imprime, lo que dibuja, lo que suena y cuántos ciclos tarda. Con la placa, **F8** se lo manda.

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

La aplicación cuenta los mismos ciclos que el circuito. Lo que sigue, con placa o sin ella, está en [`sw/`](sw/README.md). ¿Hiciste algo con MISIRI, o encontraste un programa que no da lo que debe? Cuéntalo en [*Issues*](https://github.com/noescine/misiri-core/issues).

---

## El chip

![MISIRI como un chip, visto desde arriba: 23 memorias en rectángulos, con su nombre, y en medio una columna de puntos de colores que son las compuertas del núcleo, la GPU y lo demás; alrededor, 152 patas](docs/img/chip.png)

El mismo circuito de la placa, hecho para un chip de 130 nanómetros con herramientas abiertas y el proceso SG13G2 de IHP, que también lo es. En la imagen, cada punto es una compuerta en su lugar y cada rectángulo, una memoria. **No se ha fabricado**: el diseño existe y pasa las revisiones de abajo, y sus cifras son cálculos, no mediciones.

| Qué | Cuánto |
|---|---|
| Lleva | El núcleo con su punto flotante, 32 KiB para el programa y 128 para los datos, la GPU, el video, el sonido, los pines y la carga de programas. El conector de red y `producto`, el circuito que usan `modelo` y `tonadas`, se quedan en la placa |
| Mide | 4.09 × 3.66 mm, con 90,675 compuertas, 23 memorias, 152 patas y 5.70 metros de cable |
| Reloj | 27.6 MHz para el núcleo y 74.25 para el video, en el peor caso de fabricación, voltaje y temperatura |
| Consumo | 89 mW al calcular y 261 al dibujar con la GPU |
| Afuera necesita | Dos SDRAM para las imágenes, una flash con el programa, dos osciladores y un transmisor de DVI |
| Comprobado | El dibujo cumple las reglas de la fábrica (DRC), es el mismo circuito que la red de compuertas (LVS), y esas compuertas corren doce programas en los mismos ciclos que el RTL |

Cómo se hizo, qué cambia contra la placa, cómo verlo por capas y qué falta para fabricarlo está en **[`chip/`](chip/README.md)**, que es también una guía para estudiarlo.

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
| Sonido | Estéreo de 16 bits a 48 kHz, por HDMI1 junto con la imagen; también por dos pines de J9, con una resistencia y un condensador en cada uno. Es el ejemplo `sonido` |
| Para conectarle cosas, en la placa | En el conector J9: 32 pines de 3.3 V, dos de ellos con PWM, e I2C, que también lee el sensor de temperatura y la EEPROM de la placa. Son `pines` y `temperatura`, y el manual dice qué va en cada pin. En el conector de red, Ethernet a 100 Mb/s: con el cable en un módem, `red` pide su dirección y contesta `ping`, y cualquier programa puede pedir una página o un archivo con `red_web` |
| Comprobado | En simulación, con las 73 pruebas que aplican de las que publica la organización de RISC-V, y en la placa AX7035B. Qué se probó y qué falta, en [`rtl/`](rtl/README.md#verificación) |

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

## Carpetas

| Carpeta | Contenido | Para quién |
|---|---|---|
| [`sw/`](sw/README.md) | Programas en C y en ensamblador, sus `.hex` ya compilados, las funciones de `misiri.h` y lo que necesitan para arrancar | Software |
| `ide/` | El código de `MISIRI.exe`; se construye con `ide\compilar.cmd` | Software |
| [`rtl/`](rtl/README.md) | El núcleo, las memorias y los periféricos, un módulo por archivo; `rtl/board/`, el sistema en la placa; `rtl/CORE/CORE.xpr` es el proyecto de Vivado | RTL |
| `tb/` | Las pruebas y el modelo de referencia contra el que comparan | RTL |
| `constrs/` | Pines de la placa AX7035B que usa `ax7035b_top` | RTL |
| [`chip/`](chip/README.md) | Lo que cambia para el chip, sus pruebas, y lo que piden Yosys y LibreLane para dibujarlo | Fabricación |
| `scripts/` | Compilar los programas, simular, sintetizar y medir | Los tres |
| `docs/` | El manual del programador, la hoja de datos y el documento de arquitectura | Los tres |

---

## Licencia

**Creative Commons BY-NC-ND 4.0**  
- Uso no comercial.  
- No se permiten obras derivadas sin autorización explícita.  
- Atribución obligatoria al autor.

© 2025 David Alexander Ramírez Díaz  
Todos los derechos reservados.
