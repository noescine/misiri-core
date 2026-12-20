# Plan de acción — misiri-core

> Del núcleo original, que se detenía en el primer `NOP`, a uno verificado que corre un programa en la
> AX7035B. El estado y los errores abiertos están en la [MCW](MASTERCONTEXTWINDOW.md).
> 20 de diciembre de 2026. Estado: **fases 0, 1 y A cerradas; sigue la 2**.
>
> **Este documento se actualiza completo en cada sesión y cada vez que algo cambie.**

| Fase | Qué queda al terminar | Versión | Estado |
|---|---|---|---|
| 0. Ordenar el repo | Carpetas claras y `git status` limpio después de sintetizar | 0.2.0 | **Cerrada** (20 dic) |
| 1. Núcleo correcto | Las 40 instrucciones pasan contra el modelo de referencia | 0.1.0 | **Cerrada** (20 dic) |
| A. Documento de arquitectura | PDF generado por script que explica el proyecto, y README acorde | 0.3.0 | **Cerrada** (20 dic) |
| 2. Memorias y programas | Programas en ensamblador corren completos en simulación | 0.4.0 | Pendiente |
| 3. Placa | Un programa corre en la AX7035B y se ve el resultado | 0.5.0 | Pendiente |
| 4. Cierre | Pruebas automáticas en GitHub y documentación final | 1.0.0 | Pendiente |

Cada fase se cierra cuando se cumple su criterio de salida, no antes. La 1 se hizo antes que la 0 porque
mover carpetas pide cerrar Vivado, y la A antes que la 2 porque define qué promete el proyecto.

## Decisiones

D1 a D4, aprobadas por el operador el 20 de diciembre de 2026. D5 y D6 son propuestas de la fase A, que faltan
por aprobar.

| # | Pregunta | Decisión | Alternativa descartada |
|---|---|---|---|
| **D1** | ¿Cómo contestan las memorias en el mismo ciclo? | **LUTRAM con lectura combinacional.** Conserva el monociclo puro y ya cerró a 50 MHz con 4 KiB de programa y 1 KiB de datos (832 LUT de memoria, 9 %) | BRAM: mucha más memoria, pero contesta un ciclo tarde y el núcleo dejaría de ser monociclo |
| **D2** | ¿Se reorganizan las carpetas? | **Sí, en la fase 0**, antes de tocar código: hoy el RTL vive dentro del proyecto de Vivado, junto a lo generado | Dejarlas y solo limpiar lo generado |
| **D3** | ¿Ramas y versiones? | `feature/…` o `fix/…` → `develop` → `main`, con PR; `main` solo recibe fases cerradas. Versión **+0.1.0 por fase**, con etiqueta | Trabajar directo en `main` |
| **D4** | ¿Qué debe mostrar la placa para decir "funciona"? | **LEDs primero y después UART**, que deja leer resultados en la PC | Display de 7 segmentos |
| **D5** | ¿Qué promete el proyecto? (propuesta) | **Tiempo exacto:** ciclos = instrucciones ejecutadas | Prometer velocidad: un pipeline siempre gana |
| **D6** | ¿Por dónde crece? (propuesta) | **Hilos intercalados primero,** después de la 1.0.0, con el monociclo como referencia de las pruebas | Pipeline de un solo hilo: más rápido, pero los saltos y las cargas dejan de costar siempre lo mismo |
| **D7** | ¿Los registros pasan a LUTRAM? (por decidir) | Ahorra unas 540 LUT y 1000 registros, al mismo reloj. A cambio, el reset ya no los pone en 0 | Dejarlos como están |

## Fase 0. Ordenar el repo (cerrada)

No cambió el comportamiento del núcleo. Quedó así:

```
misiri-core/
├── rtl/
│   ├── misiri_top.v       el núcleo
│   ├── common/            instructions.v, imm_types.v
│   ├── frontend/          pc_reg.v, pc_mux.v, branch_unit.v
│   ├── control/           decode.v, imm_gen.v
│   ├── backend/           alu.v, regfile_32x32.v
│   ├── memory/            lsu_align.v, lsu_bus_if.v, imem.v, dmem.v, memory_controller.v
│   └── CORE/              CORE.xpr, el proyecto de Vivado (lo que genera no se versiona)
├── tb/                    testbenches
├── constrs/               AX7035B.xdc
├── scripts/               vivado/build.tcl y docs/generar_pdf.py
├── docs/                  arquitectura, MCW, plan y evidencia
├── version.txt            la versión del proyecto
└── build/                 registros y simulación, generados; no se versionan
```

Las fases siguientes agregan `sw/` (programas, fase 2) y `rtl/board/` (top de la placa, fase 3). Se sigue
trabajando en el proyecto original, `CORE.xpr`, por pedido del operador; el modo `project` de `build.tcl`, y
también `synth`, `impl` y `bit`, lo ponen al día con los archivos del repo.

**Criterio de salida, cumplido:** `check` da 0 errores y, después de `synth`, `git status` no muestra cambios.

## Fase 1. Núcleo correcto (cerrada)

Testbench `tb/tb_isa.sv`, modo `sim` y las correcciones E1–E7 y E12, cada una en su commit. El registro está
en `docs/evidencia/2026-12-20_nucleo_corregido/`.

**Criterio de salida, cumplido:** 40 de 40 instrucciones sin fallos, con resultados en 0 incluidos, y 0
latches en la síntesis.

## Fase A. Documento de arquitectura (cerrada)

Pedida por el operador el 20 de diciembre de 2026. Quedó así:

- **El PDF:** `docs/arquitectura/arquitectura.pdf`. Se edita `arquitectura.html` y se genera con
  `python scripts/docs/generar_pdf.py`, que pone la versión (`version.txt`) y la fecha, y dibuja los diagramas.
  Los puertos los lee del RTL: si a un archivo de `rtl/` le falta sección, o a un puerto su descripción, no
  genera nada.
- **¿Qué tan real es "un solo ciclo"?** Real en el núcleo, con memorias que contesten en el mismo ciclo. Lo
  comprueba `tb/tb_ciclos.sv` con programas completos. El reloj llega a unos 69 MHz.
- **Qué promete el proyecto (D5):** no velocidad, sino tiempo exacto: una instrucción por ciclo, siempre.
- **Cómo puede crecer (D6):** hilos intercalados, después varios núcleos y chiplets con turnos fijos. Hay un
  prototipo de 2 y 3 hilos que da lo mismo que el monociclo, medido en `docs/evidencia/2026-12-20_hilos/`.
- **README** reescrito con lo anterior.

**Criterio de salida, cumplido:** el PDF se genera con un comando, cubre todos los archivos de `rtl/`, y el
README no promete nada que las pruebas no respalden.

## Fase 2. Memorias y programas

1. `imem` y `dmem` con lectura combinacional (D1). El programa se carga de un archivo con `$readmemh`.
2. Reemplazar `memory_controller` por un decodificador del bus de datos que use `d_we`. Mapa propuesto:

   | Región | Inicio | Tamaño |
   |---|---|---|
   | IMEM | `0x0000_0000` | 4 KiB |
   | DMEM | `0x0000_2000` (como hoy) | 1 KiB |
   | Periféricos (fase 3) | `0x1000_0000` | un registro por periférico |

   Los datos no se pueden leer de la IMEM: las constantes de un programa van en la DMEM.
3. Script que compile `sw/*.S` a hexadecimal con el GCC de ESP-IDF (MCW §7). Así nadie vuelve a codificar
   instrucciones a mano (E10).
4. Programas que se revisan solos y terminan en `EBREAK`: el del README, un ciclo (Fibonacci), arreglos en
   memoria con `LB`/`LH`/`SB`/`SH` y llamadas a función con `JAL`/`JALR`.

   `tb/tb_ciclos.sv` ya corre tres programas así con memorias ideales: falta correrlos con las del repo.
5. Al cambiar las memorias, poner al día sus secciones del PDF y regenerarlo.

**Criterio de salida:** todos los programas terminan con el resultado esperado y la tabla del README es la
que de verdad se ejecuta.

## Fase 3. Placa

1. `ax7035b_top`: reloj, reset sincronizado, núcleo, memorias y periféricos. Solo salen los pines que se
   usan.
2. XDC con los nombres de ese top y solo los pines usados (E11).
3. Periféricos de D4, cada uno con su simulación antes de ir a la placa.
4. `bit`, programar la placa y guardar la evidencia.

**Criterio de salida:** 0 critical warnings, margen de timing positivo a 50 MHz y un programa corriendo en
la placa, con foto o registro de la UART en `docs/evidencia/`.

**Riesgo:** el núcleo con memorias llega a unos 69 MHz y la placa pide 50. Si los periféricos no caben, la primera
salida es bajar el reloj del núcleo (p. ej. a 25 MHz), no cambiar la arquitectura.

## Fase 4. Cierre

1. GitHub Actions con las simulaciones en cada PR. Vivado no está disponible ahí: hay que usar Verilator o
   Icarus y confirmar antes que aceptan los testbenches.
2. README y MCW al día, y versión 1.0.0 con su bitstream.

## Fuera de este plan

Interrupciones y CSR, extensiones (M, C), versión con pipeline y los hilos intercalados (D6). Se discuten después
de la 1.0.0, ya con pruebas que avisen si algo se rompe.
