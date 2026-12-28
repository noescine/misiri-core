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

El dibujo es un archivo GDS, `misiri_chip.gds.gz`, y está en la [página de versiones](https://github.com/noescine/misiri-core/releases). Se abre con [KLayout](https://www.klayout.de), que es gratuito. Para verlo sin instalar nada, [cada capa está también en `.svg`](../docs/capas/README.md).

---

## Cómo estudiarlo

Va de lo que se ve a lo que se calcula. Los cinco primeros pasos se hacen leyendo y con `MISIRI.exe`; ninguno pide la placa.

### 1. Míralo

![El chip en seis vistas, una por capa de metal: las tres primeras llenas de cables finos; las otras, con los viajes largos y la cuadrícula de la corriente](../docs/img/chip_capas.png)

Abre el ejemplo `maqueta` en `MISIRI.exe` (*Ejemplos › 3D*), compílalo con F7 y simúlalo con F5: es este mismo chip, a escala. Solo, recorre sus ocho partes y sus nueve capas, y a cada una se le acerca hasta que se ven los transistores, los bits de una memoria o los cables. Con el espacio lo tomas tú: `1` a `9` vuelan a una capa, `m` cambia a la lista de las partes, las flechas caminan, y `+` y `-` acercan y alejan. Las nueve capas están también en [`docs/capas/`](../docs/capas/README.md), en `.svg`, con una página para encimarlas. Busca tres cosas:

- **Las memorias ocupan casi todo.** Son 6.14 mm² contra 1.32 de compuertas. En un chip, guardar cuesta más lugar que calcular.
- **Las compuertas se juntan solas** en la franja de en medio, cada una cerca de con quien habla. Las memorias y las patas se pusieron a mano.
- **Cada metal tiene un oficio.** En la imagen, arriba van el 1, el 2 y el 3, y abajo, el 4, el 5 y los dos gruesos juntos. El 1 lleva la corriente a las compuertas; el 2 y el 3, casi todas las señales, uno a lo alto y el otro a lo ancho; el 4 y el 5, los viajes largos y la corriente de las memorias, y los gruesos, la de todo el chip.

### 2. Míralo trabajar

![El plano del núcleo con sus secciones por nombre; la sumadora, encendida en rojo, y los cables que le llegan de los registros. A la derecha, los ocho pasos y la cuenta en binario](../docs/img/pasos.png)

Abre `pasos` (*Ejemplos › Núcleo, paso a paso*) y escríbele una cuenta: `25*17` y Enter. El núcleo la hace de verdad, y en el plano se encienden las compuertas que trabajan en cada paso, donde quedaron. Con el espacio se detiene y con `n` pasa al siguiente. Compara la sumadora con el multiplicador: 1,058 compuertas contra 5,322, y las dos cuentas tardan lo mismo, un ciclo.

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
| Dibujarlo completo | En tu copia del repo en GitHub, *Actions › chip › Run workflow*. Instala todo solo, con las versiones exactas que se usaron | De siete a diez horas |

El proceso de IHP se instala con [`ciel`](https://github.com/fossi-foundation/ciel); el comando, con su versión, está en `chip.yml`.

---

## Lo que falta para fabricarlo

- **Una cadena de prueba.** Los registros no se pueden leer desde afuera: un chip que salga mal solo se descubre si un programa falla.
- **Una tarjeta,** con la flash, las dos SDRAM, dos osciladores, el transmisor de DVI y el conector del USB.
- **La revisión de la fábrica,** que pasa el dibujo por sus propias reglas.
- **Medirlo.** Hasta entonces, el reloj y el consumo son cálculos.
