# Plan de acción — misiri-core

> Del núcleo original, que se detenía en el primer `NOP`, a uno verificado que corre un programa en la
> AX7035B. El estado y los errores abiertos están en la [MCW](MASTERCONTEXTWINDOW.md).
> 20 de diciembre de 2026. Estado: **fases 0 y 1 cerradas; siguen la A y la 2**.
>
> **Este documento se actualiza completo en cada sesión y cada vez que algo cambie.**

| Fase | Qué queda al terminar | Versión | Estado |
|---|---|---|---|
| 0. Ordenar el repo | Carpetas claras y `git status` limpio después de sintetizar | 0.2.0 | **Cerrada** (20 dic) |
| 1. Núcleo correcto | Las 40 instrucciones pasan contra el modelo de referencia | 0.1.0 | **Cerrada** (20 dic) |
| A. Documento de arquitectura | PDF generado por script que explica el proyecto, y README acorde | 0.3.0 | Pendiente |
| 2. Memorias y programas | Programas en ensamblador corren completos en simulación | 0.4.0 | Pendiente |
| 3. Placa | Un programa corre en la AX7035B y se ve el resultado | 0.5.0 | Pendiente |
| 4. Cierre | Pruebas automáticas en GitHub y documentación final | 1.0.0 | Pendiente |

Cada fase se cierra cuando se cumple su criterio de salida, no antes. La 1 se hizo antes que la 0 porque
mover carpetas pide cerrar Vivado. La A no depende de la 2; conviene hacerla primero, porque define qué promete
el proyecto.

## Decisiones

Aprobadas por el operador el 20 de diciembre de 2026.

| # | Pregunta | Decisión | Alternativa descartada |
|---|---|---|---|
| **D1** | ¿Cómo contestan las memorias en el mismo ciclo? | **LUTRAM con lectura combinacional.** Conserva el monociclo puro y ya cerró a 50 MHz con 4 KiB de programa y 1 KiB de datos (832 LUT de memoria, 9 %) | BRAM: mucha más memoria, pero contesta un ciclo tarde y el núcleo dejaría de ser monociclo |
| **D2** | ¿Se reorganizan las carpetas? | **Sí, en la fase 0**, antes de tocar código: hoy el RTL vive dentro del proyecto de Vivado, junto a lo generado | Dejarlas y solo limpiar lo generado |
| **D3** | ¿Ramas y versiones? | `feature/…` o `fix/…` → `develop` → `main`, con PR; `main` solo recibe fases cerradas. Versión **+0.1.0 por fase**, con etiqueta | Trabajar directo en `main` |
| **D4** | ¿Qué debe mostrar la placa para decir "funciona"? | **LEDs primero y después UART**, que deja leer resultados en la PC | Display de 7 segmentos |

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
├── scripts/vivado/        build.tcl: compila, simula y crea el proyecto
├── docs/                  MCW, plan y evidencia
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

## Fase A. Documento de arquitectura

Pedida por el operador el 20 de diciembre de 2026.

1. **PDF que se genera solo:** la fuente es un HTML en `docs/arquitectura/` y un script lo convierte a PDF y le
   pone versión y fecha. Los diagramas se dibujan en el mismo HTML, para que cambien con el texto.
2. **Contenido:**
   - La arquitectura y el flujo de la información, con diagramas.
   - Cada archivo: qué hace, sus señales y su lugar en el conjunto, con imagen.
   - Una instrucción paso a paso, de la lectura a la escritura del resultado. Al menos una aritmética, una
     carga, un almacenamiento y un salto.
   - El set de instrucciones: la forma de cada formato (R, I, S, B, U, J), campo por campo, y la tabla
     completa.
   - **Qué es el núcleo y qué no:** separar `misiri_top` de las memorias y su controlador, y de lo demás que lo
     rodea (pruebas, restricciones, top de la placa).
3. **¿Qué tan real es "un solo ciclo"?** Decir qué se puede prometer y qué no. Lo que ya se sabe:
   - En el núcleo es real: las pruebas ejecutan cada instrucción en un solo flanco de reloj.
   - Depende de las memorias: solo se cumple si contestan en el mismo ciclo. Las actuales no lo hacen (E8), y
     una memoria externa como la DDR3 de la placa tampoco podría.
   - Cuesta velocidad: la instrucción más lenta fija el reloj, hoy en unos 57 MHz como máximo.
4. **Qué puede aportar el proyecto,** aunque sea mínimo. Primera idea, por discutir: no competir en velocidad
   sino en **tiempo de ejecución exacto**. Si todas las instrucciones tardan lo mismo, sin importar los
   datos, el tiempo de un programa se conoce contando instrucciones. Falta buscar qué existe ya antes de
   afirmar que es nuevo.
5. **README al día** con lo que salga de los puntos 2 a 4.

**Criterio de salida:** el PDF se genera con un comando, cubre todos los archivos de `rtl/`, y el README no
promete nada que las pruebas no respalden.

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

**Riesgo:** quedan 2.46 ns de margen. Si los periféricos no caben, la primera salida es bajar el reloj del
núcleo (p. ej. a 25 MHz), no cambiar la arquitectura.

## Fase 4. Cierre

1. GitHub Actions con las simulaciones en cada PR. Vivado no está disponible ahí: hay que usar Verilator o
   Icarus y confirmar antes que aceptan los testbenches.
2. README y MCW al día, y versión 1.0.0 con su bitstream.

## Fuera de este plan

Interrupciones y CSR, extensiones (M, C) y versión con pipeline. Se discuten después de la 1.0.0, ya con
pruebas que avisen si algo se rompe.
