# El chip

[Volver al inicio](../README.md) · Si vienes por los programas, [`sw/`](../sw/README.md); si vienes por el circuito, [`rtl/`](../rtl/README.md)

![MISIRI como un chip, visto desde arriba: 23 memorias en rectángulos, con su nombre, y en medio una columna de puntos de colores que son las compuertas del núcleo, la GPU y lo demás; alrededor, 152 patas](../docs/img/chip.png)

MISIRI como un solo chip de 130 nanómetros, en el proceso abierto SG13G2 de IHP y con herramientas también abiertas. Esta página dice en qué va y sirve de guía para estudiarlo: cómo un Verilog termina siendo un dibujo que una fábrica puede hacer.

## En qué va

**El diseño está completo y no se ha fabricado.** Todo lo de esta tabla sale de simular y de los reportes de las herramientas, sobre el dibujo terminado; ninguna cifra viene de medir una pieza.

| Qué | Cuánto |
|---|---|
| Mide | 4.09 × 3.66 mm, con 95,736 compuertas y 23 memorias: unos 10.6 millones de transistores, nueve de cada diez en las memorias |
| Patas | 152: 123 de señal, a 3.3 V, y 29 de alimentación. Lo de adentro va a 1.2 V |
| Cable | 5.81 metros, con 605,309 pasos de una capa a otra |
| Reloj | 27.648 MHz para el núcleo y 74.25 para el video, la GPU y la SDRAM, en el chip más lento que puede salir de la fábrica (1.08 V y 125 °C) |
| Consumo, a 1.2 V y 25 °C | 90 mW calculando y 261 dibujando con la GPU |
| Reglas de la fábrica (DRC) | 0 errores, 0 antenas y ninguna zona con poco metal |
| Dibujo contra compuertas (LVS) | Son el mismo circuito |
| Compuertas contra Verilog | Doce programas, 243,258 ciclos: todas las patas hacen lo mismo |

El dibujo es un archivo GDS, `misiri_chip.gds.gz`, y está en la [página de versiones](https://github.com/noescine/misiri-core/releases). Se abre con [KLayout](https://www.klayout.de), que es gratuito. Sin instalar nada se ve con `MISIRI_explorador.exe`, de la misma página, o [capa por capa, en `.svg`](../docs/capas/README.md).

Las compuertas, las memorias y las patas son piezas del proceso abierto de IHP, © IHP PDK Authors, con [licencia Apache 2.0](LICENCIA_IHP.txt). El plano, sus capas y el explorador las llevan adentro: si los compartes, comparte también esa licencia.

---

## Cómo estudiarlo

Va de lo que se ve a lo que se calcula. Los cinco primeros pasos se hacen leyendo y con el explorador; ninguno pide la placa.

### 1. Míralo

![El explorador: el chip con sus siete metales separados como los pisos de un edificio y, a la derecha, la lista de capas para prenderlas y apagarlas](../docs/img/explorador.jpg)

Descarga `MISIRI_explorador.exe` de la [página de versiones](https://github.com/noescine/misiri-core/releases) y ábrelo: es este plano completo, en 3D. La primera vez, una visita guiada te lleva por todo el programa y te deja probar cada cosa; dura unos cuatro minutos y se repite con F1. Pide Windows de 64 bits, una tarjeta gráfica con OpenGL 4.3, que también cumplen las integradas de hoy, y 1.5 GB de memoria libre.

| Para | Haz |
|---|---|
| Que te lleve | Sigue el *Recorrido*: 35 paradas, del chip completo a un transistor |
| Ir por tu cuenta | Arrastra para moverte, con el botón derecho para girar, y usa la rueda para acercarte. *Inicio* regresa al chip completo |
| Saber qué es algo | Haz clic en ello. Dice qué hace, de qué parte es y con quién está conectado, y de ahí se salta a lo que sigue |
| Encontrar algo del Verilog | Búscalo por su nombre: `u_alu.sum[31]` es la señal de ese módulo |
| Quitar lo que estorba | En *Capas y partes* se apaga cada piso, se separan todos y se vuela a cada parte |

![El chip en seis vistas, una por capa de metal: las tres primeras llenas de cables finos; las otras, con los viajes largos y la cuadrícula de la corriente](../docs/img/chip_capas.png)

El ejemplo `maqueta` de `MISIRI.exe` es el mismo chip, dibujado por MISIRI y con el detalle que cabe en su memoria. Las nueve capas están también en [`docs/capas/`](../docs/capas/README.md), en `.svg`, con una página para encimarlas. Busca tres cosas:

- **Las memorias ocupan casi todo.** Son 6.14 mm² contra 1.32 de compuertas. En un chip, guardar cuesta más lugar que calcular.
- **Las compuertas se juntan solas** en la franja de en medio, cada una cerca de con quien habla. Las memorias y las patas se pusieron a mano.
- **Cada metal tiene un oficio.** En la imagen, arriba van el 1, el 2 y el 3, y abajo, el 4, el 5 y los dos gruesos juntos. El 1 lleva la corriente a las compuertas; el 2 y el 3, casi todas las señales, uno a lo alto y el otro a lo ancho; el 4 y el 5, los viajes largos y la corriente de las memorias, y los gruesos, la de todo el chip.

### 2. Míralo trabajar

![El núcleo mientras multiplica 25 por 17: los cables de cada sección, encendidos en su color, y abajo una línea de tiempo con lo que trabaja en cada momento](../docs/img/explorador_cuenta.jpg)

En la pestaña *Una cuenta* del explorador, escribe 25 × 17 y dale a *Calcular*. El núcleo lee los dos números de su memoria, los multiplica y guarda el resultado: cuatro instrucciones. Cada compuerta hace su función y tarda lo que dicen las tablas de IHP para un chip típico, con sus cables, así que el resultado sale de ellas y no de la PC. Abajo, la línea de tiempo dice qué sección trabaja en cada momento. Fíjate en dos cosas. La multiplicación queda lista a los 14 nanosegundos de los 36 que dura el ciclo: la segunda mitad es de la memoria de los datos, que contesta cuando el reloj baja, y todo lleva margen para el chip más lento. Y las secciones que nadie pidió también se mueven, porque a todas les llegan los números.

`pasos`, en `MISIRI.exe` (*Ejemplos › Núcleo, paso a paso*), lo cuenta en ocho pasos y corre también en la placa. Compara la sumadora con el multiplicador: 1,058 compuertas contra 5,322, y las dos cuentas tardan lo mismo, un ciclo.

### 3. Encuentra qué cambia contra la placa

El núcleo, la GPU y los aparatos son **el mismo Verilog**, [`rtl/misiri_completo.v`](../rtl/misiri_completo.v). Lo que una FPGA ya trae hecho, en un chip hay que ponerlo, y es lo que hay en esta carpeta. Ábrelos en este orden:

| Archivo | Qué hace | Compáralo con |
|---|---|---|
| [`regfile_32x32.v`](regfile_32x32.v) | Los 32 registros. Es el más corto y el mejor para empezar | [`backend/regfile_32x32.v`](../rtl/backend/regfile_32x32.v) |
| [`dmem.v`](dmem.v) | Los datos, en ocho memorias de IHP de un solo puerto | [`memory/dmem.v`](../rtl/memory/dmem.v) |
| [`imem.v`](imem.v) | El programa. La memoria tiene un puerto y el núcleo necesita dos: se usa dos veces por ciclo | [`memory/imem.v`](../rtl/memory/imem.v) |
| [`ram.v`](ram.v) | Las memorias chicas del video, la GPU y el sonido | [`common/ram.v`](../rtl/common/ram.v) |
| [`sdram.v`](sdram.v) | El controlador de dos SDRAM comunes, donde viven las imágenes | La DDR3 de la placa, que maneja Xilinx |
| [`misiri_chip.v`](misiri_chip.v) | Las patas, los relojes y el reset. Es el que junta a los demás | [`ax7035b_top.v`](../rtl/board/ax7035b_top.v) |

Las instrucciones tardan los mismos ciclos que en la placa. Lo que cambia es cuánto dura cada ciclo.

Hay tres archivos más que este chip no usa: [`enlace.v`](enlace.v), [`puente_nucleo.v`](puente_nucleo.v) y [`puente_aparatos.v`](puente_aparatos.v). Sirven para partirlo en dos, el núcleo en uno y los aparatos en otro, con 22 líneas entre ellos.

El plano es el del circuito de la 2.0.0. El punto de paro y la interrupción 5 llegaron en la 2.1.0 y todavía no están dibujados.

### 4. Sigue el camino, del Verilog al dibujo

Cada paso toma lo que dejó el anterior. [`chip.yml`](../.github/workflows/chip.yml) los corre todos, en orden, y es buen resumen.

| | Paso | Con qué | Dónde se dice cómo | Qué mirar |
|---|---|---|---|---|
| 1 | **Síntesis:** el Verilog se vuelve compuertas | Yosys | [`sintesis.tcl`](sintesis.tcl) | Que las compuertas van en grupos, y cada uno tiene su plazo |
| 2 | **Plano:** dónde van las memorias, las patas y la corriente | LibreLane | [`config.yaml`](config.yaml), [`pdn.tcl`](pdn.tcl) | Las coordenadas de cada memoria |
| 3 | **Colocación, relojes y cables** | OpenROAD | [`chip.sdc`](chip.sdc) | Los relojes y los plazos de cada pata: es lo que la herramienta trata de cumplir |
| 4 | **Tiempos:** el camino más lento y el que llega demasiado pronto | OpenRCX y OpenSTA | [`chip.sdc`](chip.sdc) | Tres chips posibles: el lento, el normal y el rápido. Tiene que cumplir en los tres |
| 5 | **Relleno:** metal que no conecta nada, para que cada capa quede pareja al pulirla | KLayout | [`relleno.py`](relleno.py) | Las tiras de una micra entre cable y cable |
| 6 | **Reglas de la fábrica (DRC)** | KLayout y Magic | Las trae el proceso | Anchos, separaciones y densidad |
| 7 | **Dibujo contra red (LVS)** | Magic y Netgen | Las trae el proceso | Saca el circuito del dibujo y lo compara con las compuertas del paso 1 |
| 8 | **Simular las compuertas** | Verilator | [`simular.sh`](simular.sh), [`tb_chip.sv`](tb_chip.sv) | Los programas entran por el USB del chip y salen por sus patas |
| 9 | **Consumo** | OpenSTA | [`consumo.tcl`](consumo.tcl) | Cuenta cuántas veces cambió cada cable en el paso 8 |

### 5. Contesta estas preguntas

Son las que más costaron. Cada una se contesta leyendo el archivo que va al final.

1. **¿Por qué el núcleo va a 27.6 MHz y no a más?** Sigue una instrucción desde que sale de la memoria hasta que llega a `dmem`: tiene medio ciclo y 2 ns ([`imem.v`](imem.v) y el inicio de [`chip.sdc`](chip.sdc)).
2. **¿Por qué el reloj de la SDRAM y el que recibe sus datos salen de la misma celda?** El dato da toda la vuelta, del chip a la memoria y de regreso, en 13.5 ns ([`misiri_chip.v`](misiri_chip.v), donde está `u_sdram`).
3. **¿Por qué las memorias están donde están?** Los cables casi no pueden pasarles por encima. Con las mismas piezas en otro lugar, a los cables les faltaron casi 250 mil lugares ([`config.yaml`](config.yaml)).
4. **¿Por qué hay celdas que solo sirven para atrasar una señal?** Un dato que llega demasiado pronto pisa al anterior, y eso no se arregla con un reloj más lento ([`chip.yml`](../.github/workflows/chip.yml), las dos correcciones).
5. **¿Por qué 180 de los 261 mW al dibujar son de las patas?** Mover una señal afuera del chip cuesta mucho más que adentro ([`consumo.tcl`](consumo.tcl)).

### 6. Repítelo

| Qué | Cómo | Tarda |
|---|---|---|
| Probar el controlador de la SDRAM y el puente entre dos chips | `bash scripts/verilator.sh tb_sdram tb_puente`, en Linux y con Verilator 5 | Unos minutos |
| Sacar las compuertas | `PDK_ROOT=... yosys -c chip/sintesis.tcl`, con el proceso de IHP instalado. Deja `chip/red.v` y dice cuánto ocupa | Minutos |
| Correr los programas en esas compuertas | `PDK_ROOT=... bash chip/simular.sh chip/red.v` | Una hora |
| Armar el explorador | Descarga `chip.dat` de la página de versiones, ponlo en `build\` y corre `explorador\compilar.cmd`, en Windows. Con `explorador/empacar.py` se saca `chip.dat` de otro plano, de lo que deja `chip.yml` | Segundos; `chip.dat`, unos minutos |
| Dibujarlo completo | En tu copia del repo en GitHub, *Actions › chip › Run workflow*. Instala todo solo, con las versiones exactas que se usaron | De siete a diez horas |

El proceso de IHP se instala con [`ciel`](https://github.com/fossi-foundation/ciel); el comando, con su versión, está en `chip.yml`.

---

## Lo que falta para fabricarlo

- **Una cadena de prueba.** Los registros no se pueden leer desde afuera: un chip que salga mal solo se descubre si un programa falla.
- **Una tarjeta,** con la flash, las dos SDRAM, dos osciladores, el transmisor de DVI y el conector del USB.
- **La revisión de la fábrica,** que pasa el dibujo por sus propias reglas.
- **Medirlo.** Hasta entonces, el reloj y el consumo son cálculos.
