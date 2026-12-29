# MISIRI Core

**Español** · [English](README.en.md)

![Un ajolote dormido sobre un chip que dice MISIRI, en el fondo de un canal con flores, burbujas y la luna reflejada en el agua](docs/img/ajolote.png)

**México sabe diseñar procesadores, y aquí hay uno que se puede encender, medir y revisar.**

Un procesador es la pieza que obedece a los programas: hay uno en cada teléfono, en cada coche y en cada cajero. MISIRI es uno completo, diseñado en México: calcula, dibuja en un monitor, suena y se conecta a la red. Funciona hoy en una placa de desarrollo, sobre un chip reprogramable, y ya tiene el plano para que una fábrica lo haga como chip propio. **Ese chip todavía no se fabrica.**

**Lo que lo distingue: cada instrucción tarda siempre lo mismo.** Un procesador común es como un coche en la ciudad: casi siempre llega rápido, pero depende del tráfico. MISIRI es como un tren con horario: va más lento, y se sabe a qué hora llega. Eso se busca donde llegar tarde es fallar, como en un robot o en un instrumento de medición.

> **¿Vienes a usarlo, a cambiarlo o a fabricarlo?** Pasa directo al [software](sw/README.md), al [circuito](rtl/README.md) o al [chip](chip/README.md); qué hay en cada uno está en [¿A qué vienes?](#a-qué-vienes)

![El chip visto desde arriba, sobre una tarjeta verde: 23 bloques de memoria, en medio una mancha de colores que son sus compuertas y, en la orilla, las patas; a la izquierda se explica lo que se ve](docs/img/maqueta.png)

*El chip de MISIRI, a escala, dibujado por el propio MISIRI. Lleva unos 10.6 millones de transistores: nueve de cada diez guardan datos.*

## El chip ya tiene plano: recórrelo capa por capa

Un chip se fabrica por capas, una encima de otra, y el plano dice qué lleva cada una. Estas son las nueve de MISIRI. En cada imagen, a la izquierda está la capa completa y a la derecha, un pedacito ampliado, tal como va en el plano: en las siete primeras mide menos que el grueso de un cabello. Un clic abre la capa completa en `.svg`, que se puede ampliar sin que pierda detalle; en **[las capas del chip](docs/capas/README.md)** están todas, y cómo verlas encimadas.

| | | |
|---|---|---|
| [![Las compuertas del chip, agrupadas por color, y al lado una ampliación con transistores en rojo y verde](docs/img/capa1.png)](docs/capas/chip/1_compuertas.svg?raw=true) | [![Las 23 memorias del chip en azul y de otros colores, y al lado las celdas de sus bits](docs/img/capa2.png)](docs/capas/chip/2_memorias.svg?raw=true) | [![Los rieles del primer metal, en azul, y al lado el dibujo interior de las compuertas](docs/img/capa3.png)](docs/capas/chip/3_metal_1.svg?raw=true) |
| **1 · Compuertas.** 95,736, cada una del color de su parte. En la ampliación, donde el rojo cruza el verde hay un transistor | **2 · Memorias.** 23, con los 160 KiB del programa y sus datos, y las colas. En la ampliación, los bits: cada uno son seis transistores | **3 · Metal 1.** 0.85 metros de rieles, que le llevan corriente a cada fila, y el dibujo interior de cada compuerta |
| [![Los cables del segundo metal, en rosa, y al lado una ampliación donde se ven uno por uno](docs/img/capa4.png)](docs/capas/chip/4_metal_2.svg?raw=true) | [![Los cables del tercer metal, en verde, y al lado una ampliación donde se ven uno por uno](docs/img/capa5.png)](docs/capas/chip/5_metal_3.svg?raw=true) | [![Los cables del cuarto metal, en amarillo, y al lado los que cruzan de arriba a abajo](docs/img/capa6.png)](docs/capas/chip/6_metal_4.svg?raw=true) |
| **4 · Metal 2.** 1.87 metros de cable, de arriba a abajo. Cada uno mide 0.2 milésimas de milímetro de ancho; un cabello, unas 70 | **5 · Metal 3.** 2.53 metros, de lado a lado: es el que más cable lleva. Donde hay un punto, la señal cambia de piso | **6 · Metal 4.** 0.66 metros, para los viajes largos |
| [![El quinto metal, en morado, sobre las memorias, y al lado sus cables](docs/img/capa7.png)](docs/capas/chip/7_metal_5.svg?raw=true) | [![Una cuadrícula naranja que cubre el chip, y al lado sus barras dobles](docs/img/capa8.png)](docs/capas/chip/8_alimentacion.svg?raw=true) | [![Las patas del borde del chip, y al lado una de ellas](docs/img/capa9.png)](docs/capas/chip/9_patas.svg?raw=true) |
| **7 · Metal 5.** 0.73 metros, y la corriente de las memorias | **8 · Alimentación.** Los dos metales más gruesos, en cuadrícula: reparten la corriente a todo el chip | **9 · Patas.** 152: 123 llevan una señal y 29 lo alimentan. En el cuadro claro se suelda el hilo de oro |

### Vuela por dentro, desde tu PC

![El explorador: el chip con sus siete metales separados como los pisos de un edificio y, a la derecha, la lista de capas para prenderlas y apagarlas](docs/img/explorador.jpg)

**`MISIRI_explorador.exe`** es ese mismo plano, completo y en 3D: cada compuerta, cada cable y cada transistor, en su lugar y a escala. Se descarga de la [página de versiones](https://github.com/noescine/misiri-core/releases), no se instala y no pide la placa ni saber de circuitos: la primera vez que lo abres, una visita guiada te enseña a usarlo, parte por parte.

| | |
|---|---|
| ![Un acercamiento a unos transistores: barras rojas que cruzan bloques verdes y cafés, con postes amarillos encima](docs/img/explorador_transistor.jpg) | ![El núcleo mientras multiplica 25 por 17: los cables de cada sección, encendidos en su color, y abajo una línea de tiempo con lo que trabaja en cada momento](docs/img/explorador_cuenta.jpg) |
| **Del chip a un transistor.** Un recorrido de 35 paradas explica qué es cada cosa y para qué sirve. También vas por donde quieras: un clic en una compuerta o en un cable dice qué es, qué hace y con quién está conectado | **Cómo piensa.** Escribes dos números y ves cómo los suma, resta, multiplica o divide: el resultado sale de simular las compuertas del plano, y se encienden conforme trabajan. Aquí, 25 × 17, frenado hasta que un segundo tuyo son dos milmillonésimas del chip |

| Es | Por qué se puede decir |
|---|---|
| **Fabricable** | Está hecho con las celdas, las memorias y las reglas de un proceso real de 130 nanómetros, el SG13G2 de IHP, y pasa sus revisiones con 0 fallas: anchos y separaciones (DRC), que el dibujo sea el mismo circuito (LVS), antenas y densidad de metal |
| **Explorable** | [`MISIRI_explorador.exe`](https://github.com/noescine/misiri-core/releases) lo recorre en una PC, del chip completo a un transistor, y enseña cómo hace una cuenta; en la placa lo hacen los ejemplos `maqueta` y `pasos`. El plano se descarga completo y [se ve capa por capa](docs/capas/README.md). [`chip/`](chip/README.md) explica cada paso, y GitHub puede volver a hacerlo desde el principio |
| **Viable** | El mismo circuito ya trabaja en la placa. Las compuertas del plano corren doce programas, en simulación, en los mismos ciclos; se calcula que irán a 27.6 MHz y gastarán de 90 a 261 miliwatts |

**Lo que falta es fabricarlo.** Hasta entonces, la velocidad y el consumo son cálculos, y la última palabra es la revisión de la propia fábrica. [Cuánto costaría](#qué-falta-y-qué-se-lograría-con-apoyo) está más abajo.

## Pasar de la placa a 130 nanómetros lo sube de liga

Hoy MISIRI vive prestado: ocupa un chip reprogramable, una FPGA, que diseñó y fabricó alguien más. Ahí compite con otros diseños para FPGA. Hecho en su propio chip compite en otra liga, la de los **microcontroladores**: los procesadores chicos que van dentro de un coche, un medidor o una máquina.

| | En la placa, hoy | En un chip de 130 nanómetros, según el plano |
|---|---|---|
| Qué es | Un diseño dentro de un chip ajeno | Una pieza propia, que se puede soldar en cualquier tarjeta |
| Con quién se compara | Otros procesadores para FPGA | Microcontroladores de 32 bits |
| Consumo, dibujando | 1.40 watts | 0.26 watts, cinco veces menos |
| Reloj | 60 MHz | 27.6 MHz |
| Trabajo con la misma energía | El de hoy | 2.5 veces el de hoy |
| Cada instrucción tarda siempre lo mismo | Sí | Sí: es el mismo circuito, en los mismos ciclos |

- **Es una liga con mercado.** No es la de los teléfonos, que usan transistores mucho más chicos, y sigue viva: en septiembre de 2026, un fabricante alemán de chips para coches [contrató obleas de 130 nanómetros hasta 2037](https://biz.heraldcorp.com/article/10867167), y hay [microcontroladores comerciales](https://www.electronicdesign.com/technologies/embedded/digital-ics/processors/microcontrollers/article/21789164/8-bit-mcus-give-first-glimpse-of-ultra-low-power-technology) hechos en un proceso de ese tamaño.
- **Tiene con qué entrar.** Por cada MHz, MISIRI da 3.69 puntos de CoreMark, y Arm publica [3.42 para su Cortex-M4](https://www.arm.com/-/media/Arm%20Developer%20Community/PDF/Processor%20Datasheets/Arm%20Cortex-M4%20Processor%20Datasheet.pdf). En velocidad total no lo alcanza, porque ese corre a más megahertz. Lo que MISIRI ofrece a cambio es saber de antemano cuánto tarda todo.
- **No todo mejora.** El reloj baja a menos de la mitad: la FPGA de la placa es de 28 nanómetros, y este primer plano se hizo para que saliera bien, no para que fuera rápido. El consumo de los dos lados es calculado; el del chip se sabrá al medirlo.

## Por qué le importa a México

- **Compramos mucho más de lo que vendemos.** En 2024 el país importó circuitos integrados por 25,778 millones de dólares y exportó 3,388 millones ([DataMéxico](https://www.economia.gob.mx/datamexico/es/profile/product/electronic-integrated-circuits), código 8542).
- **Diseñar no tiene que esperar a la fábrica.** Una fábrica de chips cuesta miles de millones de dólares. Un diseño pide gente preparada: para estudiar MISIRI, cambiarlo y volver a armarlo bastan una PC común, una placa de desarrollo y herramientas que se consiguen gratis. Y quien diseña decide qué hace el chip.
- **Ya es una meta pública.** Kutsari, de la Secretaría de Ciencia, Humanidades, Tecnología e Innovación (antes Conacyt), prepara un Centro Nacional de Diseño de Semiconductores con sedes en Puebla, Jalisco y Sonora ([comunicado 52/2025](https://secihti.mx/wp-content/uploads/2025/12/Comunicado52_28122025.pdf)). Los semiconductores son también una línea de su convocatoria 2026 para madurar tecnologías ([términos de referencia](https://secihti.mx/wp-content/uploads/2026/03/TDR_Capitulo_A-20260325T144954.pdf)).
- **No se empieza de cero.** El Instituto Politécnico Nacional presentó en 2015 su procesador [Lagarto I](https://www.repositoriodigital.ipn.mx/bitstream/123456789/21978/2/COM-244-2015.pdf), y de la familia Lagarto vienen chips del [Centro de Supercomputación de Barcelona](https://www.imb-cnm.csic.es/en/node/597). MISIRI se suma a ese camino.
- **Sirve para enseñar, y en español.** El [manual](docs/MANUAL_DEL_PROGRAMADOR.pdf), la [hoja de datos](docs/datasheet.pdf) y el [documento de arquitectura](docs/arquitectura/arquitectura.pdf) explican el procesador entero, y una [guía](chip/README.md#cómo-estudiarlo) enseña cómo un texto se vuelve el plano de un chip.

## Qué está demostrado, y cómo lo comprueba alguien más

No hace falta creerle a esta página: cada renglón se puede repetir sin pedir permiso.

| Qué | Cómo se comprueba |
|---|---|
| Es un procesador de verdad y cumple el estándar | Entiende RISC-V, un estándar abierto por el que nadie paga licencia, y pasa las 74 pruebas que le aplican de las que publica su organización. GitHub las repite con cada cambio que se propone |
| Corre en un circuito real, no solo en una simulación | La placa es comercial, una Alinx AX7035B, y el archivo que la vuelve MISIRI está en la [página de versiones](https://github.com/noescine/misiri-core/releases) |
| Su rendimiento se puede comparar | En CoreMark, una prueba común en la industria, da 3.69 puntos por MHz, medidos en la placa. Tres corridas dieron exactamente los mismos ciclos |
| Hace cosas que se ven y se oyen | [Juegos, gráficos en 3D a 60 cuadros por segundo y música](#hecho-en-misiri), y un [modelo de lenguaje](#modelo-un-modelo-de-lenguaje-dentro-de-misiri) pequeño que escribe en español. Con `MISIRI.exe` se prueban en una PC con Windows, [sin la placa](#pruébalo) |
| El plano del chip cumple las reglas de la fábrica | Se hizo con herramientas abiertas y con las reglas que la fábrica publica. El procedimiento completo está en [`chip/`](chip/README.md) |

## Qué falta, y qué se lograría con apoyo

| Paso | Qué hace falta | Qué queda |
|---|---|---|
| Fabricarlo | Un lugar en una corrida compartida de IHP, el instituto alemán para cuyo proceso está hecho el plano. Sus [precios de 2026](https://europractice-ic.com/schedules-prices-2026/) para esas corridas son de 2,800 euros por milímetro cuadrado si el diseño es abierto y de 5,840 si no: por los 15 de MISIRI, unos 42 mil u 88 mil euros, antes de impuestos, envío y empaquetado | Un procesador diseñado en México, en silicio |
| Ponerlo a trabajar | Empaquetarlo y hacerle una tarjeta con sus memorias, relojes y conectores | Una pieza que se enciende en un salón o en un laboratorio |
| Medirlo | Un laboratorio con equipo de medición | Su velocidad y su consumo reales, que hoy son cálculos |
| Enseñar con él | Una escuela que lo use en sus clases | Personas que ya vieron por dentro un procesador completo y saben cambiarlo |

**Para apoyarlo, llevarlo a una escuela o preguntar**, abre un [*issue*](https://github.com/noescine/misiri-core/issues): es público y le llega directo al autor.

**Qué no es.** No compite con el procesador de un teléfono: corre a 60 MHz, decenas de veces más lento, y lo suyo es la exactitud. No todo lo de alrededor es propio: el procesador, la GPU, el video, el sonido y la red son diseño de MISIRI, pero en la placa el controlador de la memoria DDR3 es de Xilinx, y en el plano del chip las compuertas, las memorias y las patas son piezas de IHP, con [licencia Apache 2.0](chip/LICENCIA_IHP.txt). No está certificado para coches, hospitales ni nada donde una falla lastime a alguien. Y no es un proyecto de gobierno ni tiene apoyo oficial: que aquí se nombre a una institución no quiere decir que lo respalde.

---

## ¿A qué vienes?

En términos técnicos, MISIRI es un RISC-V de 32 bits en Verilog, RV32IM con Zicsr y Zfinx, en modo máquina: 78 instrucciones de enteros, multiplicación y división, punto flotante de 32 bits, registros de control e interrupciones. El tiempo de un programa se cuenta, no se estima. Corre programas en C compilados con GCC. En la placa, que lleva una FPGA, lo acompañan su propia GPU, video y sonido por HDMI, USB y red; el [chip](#el-chip) es de 130 nanómetros.

| Vienes por | Empieza en | Ahí está |
|---|---|---|
| **Aprender desde cero**: cómo se diseña un chip | **[El curso](curso/CURSO.pdf)** | Del transistor a un procesador de 4 bits hecho por ti, con su calculadora y su plano. Diecinueve capítulos y diez laboratorios que se revisan solos, con herramientas gratuitas; una placa ayuda, pero no hace falta |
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

**`maqueta`**, la imagen con que empieza esta página, es el [chip de 130 nanómetros](chip/README.md) hecho con este mismo circuito, a escala y con sus alturas verdaderas. Sola, da un recorrido guiado: las ocho partes y luego las nueve capas, cada una de lejos y tan de cerca que se ve cada transistor y cada cable. También se va por donde uno quiera: con `1` a `9` se vuela a una capa, con `m` se escoge una parte, y con las flechas, `+` y `-` se camina y se acerca. Un renglón dice siempre qué hay en el centro.

![Barras rosas que cruzan de arriba a abajo, con postes grises que bajan hacia barras azules; a la izquierda se explica que por los postes baja la señal al metal 1](docs/img/maqueta_cerca.png)

**`pasos`** es para quien nunca ha visto trabajar a un procesador. Se le escribe una cuenta, como `25*17`, el núcleo la hace, y en el plano se encienden, en ocho pasos, las compuertas que trabajan: el contador, la memoria, el decodificador, los registros, la sumadora o el multiplicador. Las ocho cosas pasan en un solo tic del reloj.

![El plano del núcleo con sus secciones por nombre; la sumadora, encendida en rojo, y los cables que le llegan de los registros. A la derecha, los ocho pasos y la cuenta en binario](docs/img/pasos.png)

Las dos las dibuja la placa sola. En una PC, con todo el detalle del plano, está el [explorador](#vuela-por-dentro-desde-tu-pc).

![Una tira de papel perforado pasa por un peine de metal; el diente que suena está levantado. Abajo, 128 neuronas de colores y 48 barras, con la escogida en naranja](docs/img/tonadas.png)

**`tonadas`** es una caja de música que compone mientras toca: una red de neuronas de 64,512 pesos que aprendió de 912 melodías populares de la [Nottingham Music Database](http://abc.sourceforge.net/NMD/). Escoge compás, acordes y notas, piensa 48 versiones de cada frase y toca la que más le convence. Cada hoyo de la tira suena por el monitor cuando llega al peine.

Para ver cómo se pinta una de las tres pinturas, trazo por trazo, escógela en *Ejemplos › Pinturas* de `MISIRI.exe`, compílala y simúlala o mándala a la placa.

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

Está en *Ejemplos › Redes de neuronas*. Ahí mismo está `tonadas`, la caja de música de arriba, que es su pariente: la misma clase de red, que en lugar de letras escoge notas.

---

## Pruébalo

![La aplicación con el ejemplo jacaranda: el código arriba y, en la pestaña Pantalla, lo que dibuja en HDMI1, un árbol en flor que creció desde un chip enterrado](docs/img/aplicacion.png)

1. Descarga `MISIRI.exe` de la [página de versiones](https://github.com/noescine/misiri-core/releases). Es para Windows y no se instala. (Para ver el chip por dentro es [`MISIRI_explorador.exe`](#vuela-por-dentro-desde-tu-pc), y con ese basta.)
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
| Mide | 4.09 × 3.66 mm, con 95,736 compuertas, 23 memorias, 152 patas y 5.81 metros de cable. Son unos 10.6 millones de transistores, y nueve de cada diez están en las memorias |
| Reloj | 27.6 MHz para el núcleo y 74.25 para el video, en el peor caso de fabricación, voltaje y temperatura |
| Consumo | 90 mW al calcular y 261 al dibujar con la GPU |
| Afuera necesita | Dos SDRAM para las imágenes, una flash con el programa, dos osciladores y un transmisor de DVI |
| Comprobado | El dibujo cumple las reglas de la fábrica (DRC), es el mismo circuito que la red de compuertas (LVS), y esas compuertas corren doce programas en los mismos ciclos que el RTL |

El dibujo completo, `misiri_chip.gds.gz`, está en la [página de versiones](https://github.com/noescine/misiri-core/releases). Cómo se hizo, qué cambia contra la placa, cómo verlo por capas y qué falta para fabricarlo está en **[`chip/`](chip/README.md)**, que es también una guía para estudiarlo.

---

## En cifras

| Qué | Cuánto |
|---|---|
| Ciclos por instrucción | 1, 2 o 6, según cuál sea |
| Memoria | 32 KiB para el programa, 128 KiB para los datos y hasta 16 MiB de flash SPI (W25Q, aparte de la de configuración) |
| Reloj | 60 MHz en la placa; 62.9 MHz como máximo, 63.3 sin punto flotante |
| Tamaño | 4,332 LUT, el 21 % de la FPGA; 2,365 sin punto flotante |
| Punto flotante | 33 veces más rápido que calcularlo con instrucciones de enteros, en la prueba `mandelbrot` |
| Gráficos 2D, en la placa | A 1280 × 720 y 60 cuadros por segundo, con una GPU que dibuja mientras el núcleo hace otra cosa: 1,800 mariposas con color transparente, un toro de alambre de 4,096 líneas o 512 pelotas de 32 × 32, que al núcleo le cuestan 0.21 ms por cuadro. Llena la pantalla 17 veces más rápido que él, y copia una imagen de 1280 × 720 en 10.3 ms. Son los ejemplos `video`, `gpu` y `costos` |
| Gráficos 3D, en la placa | También a 1280 × 720 y 60 cuadros por segundo: un laberinto en primera persona con paredes, piso y techo con seis texturas de 64 × 64 y luz, en 12.4 ms por cuadro, y dos anillos enlazados de 3,072 triángulos con textura, luz y brillo, en 13.0 ms, de los 16.7 que hay. Son `laberinto` y `anillos` |
| Cálculo, a 60 MHz, medido en la placa | 1,000 dígitos de π en 45 ms y 5,000 en 1.03 s; una matriz de 64 × 64 por otra en 12.4 ms, a 2.8 ciclos por multiplicación con su suma (42 MFLOPS); un hash SHA-256 cada 3,869 ciclos; una generación del juego de la vida de 640 × 352 células en 22.1 ms, con su dibujo; un plasma de 640 × 344 en 7.3 ms; un Mandelbrot de 1920 × 1080 en 2.2 s, y un raytracer de cinco esferas con sombras y reflejos, también de 1920 × 1080, en 7.0 s. Son `pi`, `matrices`, `sha256`, `vida`, `video`, `fractal` y `raytracer`; *Rendimiento › Medir todo* (o `MISIRI.exe --rendimiento`) los mide de una vez en la placa, con los de la GPU |
| CoreMark, medido en la placa | 3.69 por MHz: 221 a 60 MHz, con GCC 15.2 y `-O2 -funroll-all-loops -mbranch-cost=1`. Tres corridas dieron los mismos 678,041,603 ciclos. Lo repite `scripts/sw/coremark.py`; la sección 11 del documento de arquitectura lo compara con otros núcleos |
| Sonido | Estéreo de 16 bits a 48 kHz, por HDMI1 junto con la imagen; también por dos pines de J9, con una resistencia y un condensador en cada uno. Es el ejemplo `sonido` |
| Para conectarle cosas, en la placa | En el conector J9: 32 pines de 3.3 V, dos de ellos con PWM, e I2C, que también lee el sensor de temperatura y la EEPROM de la placa. Son `pines` y `temperatura`, y el manual dice qué va en cada pin. En el conector de red, Ethernet a 100 Mb/s: con el cable en un módem, `red` pide su dirección y contesta `ping`, y cualquier programa puede pedir una página o un archivo con `red_web` |
| Comprobado | En simulación, con las 74 pruebas que aplican de las que publica la organización de RISC-V, y en la placa AX7035B. Qué se probó y qué falta, en [`rtl/`](rtl/README.md#verificación) |

El reloj máximo y el tamaño son los que da Vivado, después del ruteo, para la FPGA de la placa Alinx AX7035B: una Artix-7 35T. En la placa, a 60 MHz, sobran 0.34 ns por ciclo.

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

Se puede leer, estudiar y compartir sin fines de lucro y con crédito. Para venderlo o publicar una versión cambiada hace falta permiso del autor, y se pide en un [*issue*](https://github.com/noescine/misiri-core/issues).

© 2025 David Alexander Ramírez Díaz  
Todos los derechos reservados.
