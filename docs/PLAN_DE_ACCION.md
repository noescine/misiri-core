# Plan de acción — misiri-core

> De un núcleo que sintetiza pero no corre programas, a uno verificado que corre un programa en la
> AX7035B. El estado y los errores (E1–E12) están en la [MCW](MASTERCONTEXTWINDOW.md).
> 20 de diciembre de 2026. Estado: **aprobado**, fase 1 en curso.
>
> **Este documento se actualiza completo en cada sesión y cada vez que algo cambie.**

| Fase | Qué queda al terminar | Versión |
|---|---|---|
| 0. Ordenar el repo | Carpetas claras y `git status` limpio después de sintetizar | 0.1.0 |
| 1. Núcleo correcto | Las 40 instrucciones pasan contra el modelo de referencia | 0.2.0 |
| 2. Memorias y programas | Programas en ensamblador corren completos en simulación | 0.3.0 |
| 3. Placa | Un programa corre en la AX7035B y se ve el resultado | 0.4.0 |
| 4. Cierre | Pruebas automáticas en GitHub y documentación final | 1.0.0 |

Cada fase se cierra cuando se cumple su criterio de salida, no antes.

## Decisiones

Aprobadas por el operador el 20 de diciembre de 2026.

| # | Pregunta | Decisión | Alternativa descartada |
|---|---|---|---|
| **D1** | ¿Cómo contestan las memorias en el mismo ciclo? | **LUTRAM con lectura combinacional.** Conserva el monociclo puro y ya cerró a 50 MHz con 4 KiB de programa y 1 KiB de datos (832 LUT de memoria, 9 %) | BRAM: mucha más memoria, pero contesta un ciclo tarde y el núcleo dejaría de ser monociclo |
| **D2** | ¿Se reorganizan las carpetas? | **Sí, en la fase 0**, antes de tocar código: hoy el RTL vive dentro del proyecto de Vivado, junto a lo generado | Dejarlas y solo limpiar lo generado |
| **D3** | ¿Ramas y versiones? | `feature/…` o `fix/…` → `develop` → `main`, con PR; `main` solo recibe fases cerradas. Versión **+0.1.0 por fase**, con etiqueta | Trabajar directo en `main` |
| **D4** | ¿Qué debe mostrar la placa para decir "funciona"? | **LEDs primero y después UART**, que deja leer resultados en la PC | Display de 7 segmentos |

## Fase 0. Ordenar el repo

No cambia el comportamiento del núcleo. Con Vivado cerrado.

1. Commitear lo que está pendiente (MCW §2).
2. Renombrar `_vscode/` a `.vscode/`.
3. Dejar de versionar lo que genera Vivado (75 archivos y `misiri_top.dcp`). Se quedan en el disco. El
   `.gitignore` pasa a ignorar carpetas completas en vez de extensiones sueltas como `*.txt` o `*.sh`,
   que también esconden archivos propios.
4. Mover los archivos a esta estructura (D2):

   ```
   misiri-core/
   ├── rtl/
   │   ├── misiri_top.v       el núcleo
   │   ├── common/            instructions.v, imm_types.v
   │   ├── frontend/          pc_reg.v, pc_mux.v, branch_unit.v
   │   ├── control/           decode.v, imm_gen.v
   │   ├── backend/           alu.v, regfile_32x32.v
   │   ├── memory/            lsu_align.v, lsu_bus_if.v, imem.v, dmem.v
   │   └── board/             ax7035b_top.v (fase 3)
   ├── tb/                    testbenches
   ├── sw/                    programas de prueba en ensamblador (fase 2)
   ├── constrs/               AX7035B.xdc
   ├── vivado/                crear_proyecto.tcl; el proyecto se genera aquí y no se versiona
   ├── scripts/vivado/        build.tcl
   └── docs/
   ```

   - Cada archivo toma el nombre de su módulo: `Brch_M.v` → `branch_unit.v`, `Program_counter.v` →
     `pc_reg.v`, `ALU.v` → `alu.v`.
   - `crear_proyecto.tcl` arma el `.xpr` con todo lo que haya en `rtl/`, `tb/` y `constrs/`. Así el
     proyecto deja de guardar rutas y versiones de cada PC.
   - Los `` `include "../common/…" `` siguen funcionando sin cambios.
5. Borrar `Control_Unit.v` (no está en el proyecto; queda en el historial de git).
6. Corregir el README (MCW §5, al final) y las rutas en `CLAUDE.md`, `build.tcl` y `.vscode/`.

**Criterio de salida:** `check` da 0 errores y, después de `synth`, `git status` no muestra cambios.

## Fase 1. Núcleo correcto

1. Llevar `tb_isa.sv` de la evidencia a `tb/` y agregar el modo `sim` a `build.tcl`, que termine con error
   si algo falla.
2. Corregir en este orden. Cada error es un commit, con su prueba fallando antes y pasando después:

   | Orden | Error | Corrección |
   |---|---|---|
   | 1 | **E1** PC detenido | Conectar `is_branch` y exigirlo en `branch_unit` |
   | 2 | E2, E3 `LUI` y `AUIPC` | `decode` elige el operando A de la ALU: `rs1`, PC o 0 |
   | 3 | E4 `BLT` y `BGE` | Flag de overflow en la ALU; condición = signo XOR overflow |
   | 4 | E5 `LB` y `LH` | `decode` saca `mem_signed` (`funct3[2]` negado) |
   | 5 | E6 `core_enable` | Que también detenga la escritura de registros y el bus de datos |
   | 6 | E7 latches | Vector de reset como parámetro constante; se quita el puerto `boot_pc` |
   | 7 | E12 tipo R no soportada | No escribir `rd` |

3. Pasar `regfile_32x32` a `rst_n` asíncrono y quitar la etiqueta de BRAM, que no puede cumplirse con
   lectura combinacional.

Las correcciones 1 a 6 ya se probaron juntas en una copia (`05_correcciones_probadas.diff`).

**Criterio de salida:** 40 de 40 instrucciones sin fallos, con resultados en 0 incluidos; 0 latches en la
síntesis.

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

**Riesgo:** quedan 2.6 ns de margen. Si los periféricos no caben, la primera salida es bajar el reloj del
núcleo (p. ej. a 25 MHz), no cambiar la arquitectura.

## Fase 4. Cierre

1. GitHub Actions con las simulaciones en cada PR. Vivado no está disponible ahí: hay que usar Verilator o
   Icarus y confirmar antes que aceptan los testbenches.
2. README y MCW al día, y versión 1.0.0 con su bitstream.

## Fuera de este plan

Interrupciones y CSR, extensiones (M, C) y versión con pipeline. Se discuten después de la 1.0.0, ya con
pruebas que avisen si algo se rompe.
