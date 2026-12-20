# MASTER CONTEXT WINDOW (MCW) — misiri-core

> Estado del proyecto para retomar el trabajo, sobre todo para agentes de IA que empiezan desde cero:
> reglas, qué hay hecho, decisiones vigentes, errores, pendientes y entorno. No es una bitácora
> (pautas en §1). Los pasos y sus criterios están en [PLAN_DE_ACCION.md](PLAN_DE_ACCION.md).
> Última actualización: 20 de diciembre de 2026.

## 1. Reglas de trabajo

- **Al empezar:** leer §1, §4, §5 y §9, y la fase en curso del plan. **Al cerrar:** MCW al día (§2–§6,
  podando lo viejo), el plan actualizado completo, la evidencia nueva con su línea en §10 y §9 reescrito.
- **Autoría:** los agentes no se ponen como autores ni coautores en commits, PRs ni archivos.
- **Un tema, un lugar:**

  | Tema | Dónde |
  |---|---|
  | Arquitectura, señales y uso | `README.md` |
  | Estado, decisiones, errores y pendientes | esta MCW |
  | Fases, tareas y criterios de salida | `docs/PLAN_DE_ACCION.md` |
  | Resultados de pruebas | `docs/evidencia/AAAA-MM-DD_tema/` |
  | Comandos y convenciones para agentes | `CLAUDE.md` |

- **Documentación en el mismo commit que el cambio.** Al cambiar algo se reescribe lo que quedó viejo en
  lugar de agregar otra entrada. Al cerrar un error o un pendiente se borra de §5 o §6 y lo hecho pasa a §3.
- **Nada de archivos sueltos:** no se crean README, índices ni notas aparte.
- **Prueba primero:** cada corrección del RTL empieza con la prueba que falla y termina con esa prueba
  pasando. Después de editar RTL se corre `check` (§7).
- **Un módulo por archivo**, con el nombre del módulo. Un `.v` nuevo se agrega también al proyecto de
  Vivado.
- **No se editan** las carpetas que genera Vivado (`CORE.cache`, `CORE.runs`, `CORE.sim`, `CORE.hw`,
  `CORE.ip_user_files`, `.Xil`, `build/`).
- **Vivado abierto:** con el proyecto abierto en la GUI, desde la terminal solo se corre `check`. Para
  `synth`, `impl` o `bit` se le pide al operador que cierre el proyecto; no se cierra a la fuerza.
- **Commits:** Conventional Commits en español, `<tipo>(<módulo>): <resumen>`, sin trailers de coautoría
  ni firmas de herramientas.
- **Ramas:** `feature/…`, `fix/…`, `chore/…` o `docs/…` → PR a `develop` → PR `develop` → `main`, con merge
  commit; la rama se borra al fusionar (nunca `develop`). Sin push forzado.
- **Versiones:** `main` solo recibe fases cerradas; cada una sube +0.1.0 y lleva etiqueta `vX.Y.Z`. La
  1.0.0 es la que corre en la placa con pruebas automáticas.
- **El repo es público:** ni correos, ni claves, ni datos de otros proyectos.

## 2. Estado del repositorio

- **Solo existe `main`** (último commit `98cc312`, "rev.5", 12 feb 2026). Sin etiquetas ni CI.
- **Sin commitear (20 dic):** `CLAUDE.md`, `_vscode/`, `scripts/`, `docs/`, los cambios de `.gitignore`,
  el `CORE.xpr` migrado de Vivado 2024.2 a 2026.1 y los archivos que cambió la última síntesis.
- **75 archivos generados por Vivado están versionados** (58 de `CORE.sim`, 15 de `CORE.runs`), por eso cada
  síntesis ensucia `git status`.
- **`_vscode/` no hace nada** hasta que se llame `.vscode/`: ahí están las tareas de Vivado y la revisión
  al guardar.

## 3. Qué hay hecho

**Objetivo del repo** (README): un núcleo RISC-V RV32I monociclo, modular, determinista y fácil de
verificar. Placa: Alinx AX7035B (`xc7a35tfgg484-2`, reloj de 50 MHz).

**Resumen:** el núcleo se elabora y sintetiza sin errores, pero **todavía no puede correr un programa
real**: se detiene en el primer `NOP` (E1). Nunca se ha generado un bitstream que funcione en la placa.

| Módulo (archivo) | Qué hace | Estado |
|---|---|---|
| `misiri_top` | Une el núcleo; saca los buses de instrucciones y datos | Con errores: E1, E5, E6 |
| `pc_reg` (`Program_counter.v`) | Registro del PC | Funciona en simulación; reset mal planteado (E7) |
| `pc_mux` | Siguiente PC: JALR, JAL, branch, +4 | Correcto |
| `branch_unit` (`Brch_M.v`) | Condición del salto | E1 y E4 |
| `decode` | Todas las señales de control | Faltan el operando A (E2, E3) y el signo de las cargas (E5) |
| `imm_gen` | Inmediatos I, S, B, J, U | Correcto (está en `memory/`, es de `control/`) |
| `alu` (`ALU.v`) | 10 operaciones y flags | Correcta; le falta el flag de overflow (E4) |
| `regfile_32x32` | 32 registros, lectura combinacional | Correcto; reset síncrono y activo alto, distinto de la convención |
| `lsu_align`, `lsu_bus_if` | Alineación y byte enables | Correctos |
| `imem` (`rtl/lib/IMEM.v`) | ROM de programa | Lectura registrada (E8) y programa mal codificado (E10) |
| `dmem` (`rtl/lib/dmem.v`) | 1 KiB con byte enables | Lectura registrada (E8) |
| `memory_controller` | Decodifica IMEM/DMEM | No sirve con este núcleo (E9) |
| `Control_unit` (`Control_Unit.v`) | Control de una versión anterior | Fuera del proyecto de Vivado; se borra en la fase 0 |

- **Síntesis del núcleo solo** (20 dic): 1491 LUT (7 %), 1088 registros (3 %), de ellos 32 latches (E7).
- **Compilación por terminal:** `scripts/vivado/build.tcl` con `check`, `synth`, `impl` y `bit`. Probado
  `check` (20 s). Falta un modo `sim`.
- **No hay testbench en el proyecto.** El de §10 compara las 40 instrucciones contra un modelo de
  referencia y es la base del de la fase 1.

## 4. Decisiones vigentes

- **Monociclo puro:** sin pipeline, forwarding ni esperas; cada instrucción termina en un ciclo. Por eso
  las memorias deben contestar en el mismo ciclo.
- **El control está centralizado en `decode`:** los demás módulos no vuelven a mirar el opcode.
- **Buses separados** de instrucciones y datos: en un ciclo se lee la instrucción y se accede al dato.
- **Reset `rst_n`** activo bajo y asíncrono.
- **Alcance:** RV32I sin CSR, interrupciones ni extensiones. `irq_vect`/`irq_ack` son marcadores.
- **`FENCE`, `ECALL` y `EBREAK`** no hacen nada y el PC avanza; la simulación usa `EBREAK` como fin del
  programa.
- **El monociclo cabe a 50 MHz:** la copia corregida, con IMEM de 4 KiB y DMEM de 1 KiB en LUTRAM, cerró
  después del ruteo con 2.6 ns de margen (límite ≈ 57 MHz). Cada cosa que se agregue al bus de datos le
  quita margen.

- **Memorias en LUTRAM con lectura combinacional** (D1); la BRAM contesta un ciclo tarde.
- **La placa muestra el resultado primero en los LEDs y después por la UART** (D4).

## 5. Errores conocidos

Los marcados «sim» se reprodujeron en simulación (§10). Con las correcciones de
`05_correcciones_probadas.diff`, en una copia fuera del repo, pasaron las 40 instrucciones (500 vectores
cada una). **En el repo no se ha corregido ninguno.**

| # | Error | Causa | Visto |
|---|---|---|---|
| **E1** | **El PC se queda detenido** con cualquier instrucción que no sea salto y cuyo resultado sea 0: `NOP`, `ADDI x1,x0,0`, una comparación falsa, una carga de la dirección 0. También con `FENCE`, `ECALL` y `EBREAK` | `branch_type` vale `000` (BEQ) por defecto y `misiri_top` deja `is_branch` sin conectar: se "toma" un salto de 0 bytes | sim |
| E2 | `LUI` suma basura | El operando A de la ALU es `rs1`, que en `LUI` son bits del inmediato; debe ser 0 | sim |
| E3 | `AUIPC` no suma el PC | Igual que E2; el operando A debe ser el PC | sim |
| E4 | `BLT`/`BGE` fallan con valores muy separados (p. ej. `0x80000000` y `0x7fffffff`) | Usan solo el signo de la resta, sin overflow | sim |
| E5 | `LB`/`LH` no extienden el signo | `mem_signed` fijo en 0 en `misiri_top` | sim |
| E6 | Con `core_enable = 0` los registros se siguen escribiendo | Solo detiene al PC. En el bus de datos pasa lo mismo, pero eso solo se vio leyendo el código | sim |
| E7 | El PC se sintetiza con 32 latches | El reset asíncrono carga `boot_pc`, un puerto y no una constante | síntesis |
| E8 | `imem` y `dmem` entregan el dato un ciclo tarde | Lectura registrada; cada instrucción se ejecuta con el PC de la siguiente | sim |
| E9 | `memory_controller` devuelve solo 1 bit de la DMEM (`0xDEADBEEF` se lee `0x00000001`) | `dmem_rdata` sin declarar. Además tiene un solo puerto para los dos buses y pide `size` en vez de `d_we` | sim |
| E10 | El programa de `IMEM.v` no es el del README | `JAL` codificado con +16 en vez de +8 (debe ser `0x0080006F`) y el `ADD` a x8 lee x24 en vez de x6 (debe ser `0x00730433`). Además, de las 2048 palabras solo se alcanzan 1024 | sim |
| E11 | Los 26 critical warnings: ningún puerto del XDC existe en `misiri_top`, ni siquiera el reloj | El XDC viene de otro diseño (`CLK`, `RESET`, `OUT_DP`…). Sin reloj restringido no hay timing válido | `check` |
| E12 | Una instrucción tipo R no soportada (p. ej. `MUL`) escribe 0 en `rd` | `decode` activa `reg_write` antes de revisar `funct7` | lectura |

**README por corregir:** menciona `i_ack` y `d_ack`, que no existen; dice que `decode` saca `imm_type`,
que es interno; y en `SUB`, `flag_carry = 1` significa que **no** hubo préstamo.

## 6. Pendientes

El orden y los criterios están en el plan.

1. **Fase 0:** ordenar el repo.
2. **Fase 1:** testbench en el repo y E1–E7, E12.
3. **Fase 2:** memorias y programas (E8–E10).
4. **Fase 3:** top de la placa, XDC (E11) y bitstream.
5. **Fase 4:** CI y versión 1.0.0.

Fuera del plan por ahora (README, "Trabajo Futuro"): interrupciones con CSR y versión con pipeline.

## 7. Entorno local (Windows)

- **Vivado 2026.1** en `D:\xilinx\2026.1\Vivado\bin` (no está en el `PATH`). Desde la raíz, en cmd:

  ```
  D:\xilinx\2026.1\Vivado\bin\vivado.bat -mode batch -nojournal -log build/vivado.log -notrace -source scripts/vivado/build.tcl -tclargs check
  ```

- **Simulación por terminal:** `xvlog`, `xelab` y `xsim`, de la misma carpeta. No hay Icarus ni Verilator.
- **Compilador RISC-V:** el GCC de ESP-IDF sirve para este núcleo con `-march=rv32i -mabi=ilp32 -nostdlib`
  (probado con el programa del README):
  `C:\Espressif\tools\riscv32-esp-elf\esp-15.2.0_20251204\riscv32-esp-elf\bin\riscv32-esp-elf-gcc.exe`.
- **Proyecto:** `rtl/CORE/CORE.xpr`, top `misiri_top`. El top de simulación es `memory_controller`, elegido
  solo por Vivado: hay que cambiarlo al agregar el testbench.

## 8. Hardware

- **Placa AX7035B:** reloj de 50 MHz en Y18 y botón de reset en F20, según el XDC.
- **En el XDC, sin probar con este proyecto:** UART (G15, G16), display de 7 segmentos, LEDs y botones.
- No hay registro de que la placa esté conectada ni de alguna prueba en ella.

## 9. Relevo de la última sesión

Lo reescribe completo quien termina una sesión (§1). Última: 20 de diciembre de 2026.

**Qué se hizo:** lectura de todo el código, el proyecto de Vivado y el XDC; simulación de las 40
instrucciones contra un modelo de referencia; prueba de las correcciones y del timing en una copia; esta
MCW, el plan y la evidencia. **El RTL no se tocó y no se hizo ningún commit.**

**El camino:**

- La primera corrida del testbench dio por buenas 14 instrucciones. Era falso: los vectores casi nunca
  producían un resultado 0. Al forzarlo quedaron 6 (`JAL`, `JALR`, `BEQ`, `BNE`, `BLTU`, `BGEU`). Una
  prueba del núcleo siempre debe incluir resultados en 0.
- El commit `5ea3cff` dice que el mini programa se verificó. Hoy no pasa: el código cambió después, en
  `87f64fd`.

**Quedó a medias:** las decisiones D1–D4 del plan. La fase 0 espera D2 y D3.

## 10. Evidencia

- `2026-12-20_lectura_inicial/`: el estado del núcleo antes de corregir nada (§3, §5).
  - `01`: las 40 instrucciones con el núcleo actual; `02`: con la copia corregida.
  - `03`: el programa de `IMEM.v` y `memory_controller`.
  - `04`: el timing a 50 MHz de la copia corregida (§4).
  - `05`: las correcciones probadas. Es una prueba, no el código final: pone el vector de reset en
    `0x100` porque así lo pide el testbench.
  - `tb_isa.sv`, `tb_prog.sv`, `fpga_probe.v` y `probe.tcl`: con lo que se hicieron.
