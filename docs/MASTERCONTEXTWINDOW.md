# MASTER CONTEXT WINDOW (MCW) — misiri-core

> Estado del proyecto para retomar el trabajo, sobre todo para agentes de IA que empiezan desde cero:
> reglas, qué hay hecho, decisiones vigentes, errores, pendientes y entorno. No es una bitácora
> (pautas en §1). Los pasos y sus criterios están en [PLAN_DE_ACCION.md](PLAN_DE_ACCION.md).
> Versión 0.3.0 · última actualización: 20 de diciembre de 2026.

## 1. Reglas de trabajo

- **Al empezar:** leer §1, §4, §5 y §9, y la fase en curso del plan. **Al cerrar:** MCW al día (§2–§6,
  podando lo viejo), el plan actualizado completo, la evidencia nueva con su línea en §10 y §9 reescrito.
- **Autoría:** los agentes no se ponen como autores ni coautores en commits, PRs ni archivos.
- **Un tema, un lugar:**

  | Tema | Dónde |
  |---|---|
  | Qué es, qué promete y cómo se usa | `README.md` |
  | Arquitectura a fondo: archivos, señales, instrucciones | `docs/arquitectura/arquitectura.html` (el PDF se genera) |
  | Estado, decisiones, errores y pendientes | esta MCW |
  | Fases, tareas y criterios de salida | `docs/PLAN_DE_ACCION.md` |
  | Resultados de pruebas | `docs/evidencia/AAAA-MM-DD_tema/` |
  | Comandos y convenciones para agentes | `CLAUDE.md` |

- **Documentación en el mismo commit que el cambio.** Al cambiar algo se reescribe lo que quedó viejo en
  lugar de agregar otra entrada. Al cerrar un error o un pendiente se borra de §5 o §6 y lo hecho pasa a §3.
- **Nada de archivos sueltos:** no se crean README, índices ni notas aparte.
- **Prueba primero:** cada corrección del RTL empieza con la prueba que falla y termina con esa prueba
  pasando. Después de editar RTL se corren `sim` y `check` (§7). Las pruebas incluyen siempre resultados
  en 0: ahí se escondía el error que detenía el PC.
- **Si cambia un puerto o un archivo de `rtl/`,** se pone al día su sección en `docs/arquitectura/arquitectura.html` y
  se regenera el PDF en el mismo commit (§7). El script avisa de lo que falte.
- **La versión** vive en `version.txt`; se cambia al cerrar una fase.
- **Un módulo por archivo**, con el nombre del módulo.
- **Un solo proyecto de Vivado,** `rtl/CORE/CORE.xpr`: no se crea otro. Las carpetas `CORE.*` y `build/` son
  generadas: no se editan ni se versionan.
- **Antes de cada commit se lee el `git diff` de `docs/` y `CLAUDE.md`:** el operador deja ahí notas mientras
  el agente trabaja. Se pasan a su sección, sin rutas ni nombres de otros proyectos.
- **Vivado abierto:** con el proyecto abierto en la GUI, desde la terminal solo se corren `sim` y `check`. Para
  `project`, `synth`, `impl` o `bit` se le pide al operador que cierre el proyecto; no se cierra a la fuerza.
- **Commits:** Conventional Commits en español, `<tipo>(<módulo>): <resumen>`, sin trailers de coautoría
  ni firmas de herramientas.
- **Ramas:** `feature/…`, `fix/…`, `chore/…` o `docs/…` → PR a `develop` → PR `develop` → `main`, con merge
  commit; la rama se borra al fusionar (nunca `develop`). Push forzado solo para
  sacar del historial algo que no debió publicarse, con respaldo antes y `--force-with-lease`.
- **Versiones:** `main` solo recibe fases cerradas; cada una sube +0.1.0 y lleva etiqueta `vX.Y.Z`. La
  1.0.0 es la que corre en la placa con pruebas automáticas.
- **El repo es público:** ni correos, ni claves, ni datos de otros proyectos.

## 2. Estado del repositorio

- **Ramas:** `main` (fases cerradas, con etiqueta) y `develop` (integración). Sin CI.
- **Proyecto de Vivado:** `build.tcl` pone al día `rtl/CORE/CORE.xpr` con lo que haya en
  `rtl/`, `constrs/` y `tb/`.
- **Qué trajo cada versión:**

  | Versión | Cambio |
  |---|---|
  | 0.1.0 | Núcleo corregido y verificado contra un modelo de referencia; base de trabajo: compilación por terminal, MCW, plan y evidencia |
  | 0.2.0 | Repo ordenado: el RTL fuera del proyecto de Vivado, cada archivo con el nombre de su módulo y un script que lo pone al día |
  | 0.3.0 | Documento de arquitectura en PDF, prueba de ciclos con programas completos, README reescrito y prototipo de hilos |

## 3. Qué hay hecho

**Objetivo del repo** (README): un núcleo RISC-V RV32I monociclo, modular, determinista y fácil de
verificar. Placa: Alinx AX7035B (`xc7a35tfgg484-2`, reloj de 50 MHz).

**Resumen:** el núcleo ejecuta bien las 40 instrucciones de RV32I en simulación, una por ciclo también en
programas completos con memorias ideales, y sintetiza sin latches.
**Faltan las memorias** (E8–E10) para correr programas completos y el top de la placa (E11). Nunca se ha
generado un bitstream que funcione en la placa.

| Módulo | Qué hace | Estado |
|---|---|---|
| `misiri_top` | Une el núcleo; saca los buses de instrucciones y datos | Verificado |
| `pc_reg` | Registro del PC | Verificado |
| `pc_mux` | Siguiente PC: JALR, JAL, branch, +4 | Verificado |
| `branch_unit` | Condición del salto | Verificado |
| `decode` | Todas las señales de control | Verificado |
| `imm_gen` | Inmediatos I, S, B, J, U | Verificado |
| `alu` | 10 operaciones y flags | Verificado |
| `regfile_32x32` | 32 registros, lectura combinacional | Verificado |
| `lsu_align`, `lsu_bus_if` | Alineación y byte enables | Verificados con accesos alineados |
| `imem` | ROM de programa | Lectura registrada (E8) y programa mal codificado (E10) |
| `dmem` | 1 KiB con byte enables | Lectura registrada (E8) |
| `memory_controller` | Decodifica IMEM/DMEM | No sirve con este núcleo (E9) |

- **Verificado** quiere decir: pasa `tb/tb_isa.sv`, que compara cada instrucción contra un modelo de
  referencia (500 vectores cada una: registros, PC y bus de datos), más `core_enable` y el reset.
- **Ciclos:** `tb/tb_ciclos.sv` corre tres programas completos y exige ciclos = instrucciones ejecutadas.
- **Prototipo de hilos** (no es parte de `rtl/`): 2 y 3 hilos intercalados, idénticos al monociclo en 1200 programas al
  azar por hilo. 78 y 83 MHz en total (§10).
- **Compilación por terminal:** `scripts/vivado/build.tcl` con `check`, `sim`, `project`, `synth`, `impl`
  y `bit`. Faltan por probar `impl` y `bit`, que necesitan el top de la placa.
- **Síntesis del núcleo solo:** 1425 LUT (7 %), 1023 registros (2 %), 0 latches.

## 4. Decisiones vigentes

- **Monociclo puro:** sin pipeline, forwarding ni esperas; cada instrucción termina en un ciclo. Por eso
  las memorias deben contestar en el mismo ciclo.
- **El control está centralizado en `decode`:** los demás módulos no vuelven a mirar el opcode.
- **Buses separados** de instrucciones y datos: en un ciclo se lee la instrucción y se accede al dato.
- **Reset `rst_n`** activo bajo y asíncrono. El vector de arranque es el parámetro `RESET_VECTOR`, no un
  puerto: cargar un puerto en un reset asíncrono infiere latches.
- **`core_enable = 0` congela todo el estado:** PC, registros y bus de datos.
- **Lo que RV32I no define no escribe nada** en las tipo R (p. ej. `MUL`); no hay excepción de
  instrucción ilegal.
- **Alcance:** RV32I sin CSR, interrupciones ni extensiones. `irq_vect`/`irq_ack` son marcadores.
- **`FENCE`, `ECALL` y `EBREAK`** no hacen nada y el PC avanza; la simulación usa `EBREAK` como fin del
  programa.
- **El monociclo cabe a 50 MHz:** con IMEM de 4 KiB y DMEM de 1 KiB en LUTRAM llega a unos 69 MHz después del
  ruteo. El camino más lento es una carga. Cada cosa que se agregue al bus de datos le quita margen.
- **Memorias en LUTRAM con lectura combinacional** (D1); la BRAM contesta un ciclo tarde.
- **Lo que se promete es tiempo exacto, no velocidad** (D5, por aprobar): ciclos = instrucciones ejecutadas.
- **La placa muestra el resultado primero en los LEDs y después por la UART** (D4).

## 5. Errores conocidos

Los marcados «sim» se reprodujeron en simulación (§10). Los números E1–E7 y E12, ya corregidos, no se
reusan.

| # | Error | Causa | Visto |
|---|---|---|---|
| E8 | `imem` y `dmem` entregan el dato un ciclo tarde | Lectura registrada; cada instrucción se ejecuta con el PC de la siguiente | sim |
| E9 | `memory_controller` devuelve solo 1 bit de la DMEM (`0xDEADBEEF` se lee `0x00000001`) | `dmem_rdata` sin declarar. Además tiene un solo puerto para los dos buses y pide `size` en vez de `d_we` | sim |
| E10 | El programa de `imem.v` no es el del README | `JAL` codificado con +16 en vez de +8 (debe ser `0x0080006F`) y el `ADD` a x8 lee x24 en vez de x6 (debe ser `0x00730433`). Además, de las 2048 palabras solo se alcanzan 1024 | sim |
| E11 | Los 26 critical warnings: ningún puerto del XDC existe en `misiri_top`, ni siquiera el reloj | El XDC viene de otro diseño (`CLK`, `RESET`, `OUT_DP`…). Sin reloj restringido no hay timing válido | `check` |

## 6. Pendientes

El orden y los criterios están en el plan.

1. **Fase 2:** memorias y programas (E8–E10).
2. **Fase 3:** top de la placa, XDC (E11) y bitstream.
3. **Fase 4:** CI y versión 1.0.0.
4. **Decisiones del operador:** D5, D6 y D7 del plan.

Fuera del plan por ahora: interrupciones con CSR, versión con pipeline y los hilos intercalados.

## 7. Entorno local (Windows)

- **Vivado 2026.1** en `D:\xilinx\2026.1\Vivado\bin` (no está en el `PATH`). Desde la raíz, en cmd:

  ```
  D:\xilinx\2026.1\Vivado\bin\vivado.bat -mode batch -nojournal -log build/vivado.log -notrace -source scripts/vivado/build.tcl -tclargs check
  ```

- **Simulación:** el mismo comando con `sim` al final corre todos los `tb/*.sv` con xsim, sin usar el
  proyecto. Para repetir con otra semilla: `xsim tb_isa -sv_seed N -runall` en `build/sim`. No hay Icarus ni
  Verilator.
- **xsim 2026.1 puede dejar en `X`** la salida de `lsu_align` con todas sus entradas conocidas. No es el RTL: con
  `xelab -debug typical` no pasa, y `sim` ya lo usa.
- **PDF:** `python scripts/docs/generar_pdf.py`. Necesita Python 3 y Chrome o Edge; nada que instalar.
- **Compilador RISC-V:** el GCC de ESP-IDF sirve para este núcleo con `-march=rv32i -mabi=ilp32 -nostdlib`
  (probado con el programa del README):
  `C:\Espressif\tools\riscv32-esp-elf\esp-15.2.0_20251204\riscv32-esp-elf\bin\riscv32-esp-elf-gcc.exe`.
- **En la GUI:** abrir `rtl/CORE/CORE.xpr`; si hay archivos nuevos, correr antes `project`. *Run Simulation* corre `tb_isa`.
- **Agentes:** `launch_simulation` falla con «Spawn failed» si la terminal tiene la variable
  `NoDefaultCurrentDirectoryInExePath` (Claude Code la pone). Usar `sim`, o quitarla con
  `env -u NoDefaultCurrentDirectoryInExePath`.

## 8. Hardware

- **Placa AX7035B:** reloj de 50 MHz en Y18 y botón de reset en F20, según el XDC.
- **En el XDC, sin probar con este proyecto:** UART (G15, G16), display de 7 segmentos, LEDs y botones.
- No hay registro de que la placa esté conectada ni de alguna prueba en ella.

## 9. Relevo de la última sesión

Lo reescribe completo quien termina una sesión (§1). Última: 20 de diciembre de 2026.

**Qué se hizo:** lectura del código, testbench contra un modelo de referencia y corrección de E1–E7 y E12
(0.1.0); carpetas nuevas (0.2.0); documento de arquitectura en PDF, `tb_ciclos`, README reescrito y prototipo de
hilos (0.3.0).

**El camino:**

- La primera versión de `tb_isa` dio por buenas 14 instrucciones cuando solo lo estaban 6: los vectores casi
  nunca producían un resultado 0. Por eso uno de cada cuatro opera 0 + 0.
- La primera versión de `tb_hilos` daba OK comparando `X` con `X`. Lo delataron los conteos por opcode: casi no
  corría instrucciones válidas. Ahora una `X` es falla y se exige una cobertura mínima.
- El límite de reloj se dio primero como 57 MHz. Era falso: con un periodo holgado, la herramienta deja de
  mejorar en cuanto cumple. Para medirlo hay que pedir periodos que no se alcancen.
- Los 3 hilos se estimaron a mano en unos 120 MHz y midieron 83. No publicar estimaciones como resultados.
- La PC tiene 8 GB: tres Vivado a la vez la dejaron sin memoria. Correrlos de uno en uno.

**Quedó a medias:** nada. Sigue la fase 2. El operador debe aprobar D5 y D6 y decidir D7 (plan).

## 10. Evidencia

- `2026-12-20_lectura_inicial/`: el estado del núcleo antes de corregir nada (§3, §5).
  - `01`: las 40 instrucciones con el núcleo sin corregir; `02`: con la copia corregida.
  - Los nombres de archivo son los de antes de la 0.2.0.
  - `03`: el programa de `IMEM.v` y `memory_controller`.
  - `04`: el timing a 50 MHz de la copia corregida (§4).
  - `05`: las correcciones probadas. Es una prueba, no el código final: pone el vector de reset en
    `0x100` porque así lo pide el testbench.
  - `tb_isa.sv`, `tb_prog.sv`, `fpga_probe.v` y `probe.tcl`: con lo que se hicieron.
- `2026-12-20_nucleo_corregido/`: la corrección de E1–E7 y E12 (§3).
  - `01` y `02`: las pruebas antes y después; `03`: cuántas pasaban tras cada corrección, y con otras
    semillas; `04`: latches, recursos y timing a 50 MHz.
- `2026-12-20_ciclos/`: una instrucción por ciclo en programas completos (§3).
  - `01`: los tres programas; `02`: la prueba falla con tres defectos puestos a propósito; `03` y `tb_pasos.sv`: los
    valores de la sección 3 del PDF.
- `2026-12-20_hilos/`: el prototipo `misiri_hilos.v` de 2 y 3 hilos (§3).
  - `01`: contra el monociclo (`tb_hilos.sv`); `02`: con defectos puestos a propósito; `03`: reloj y recursos de 1, 2 y
    3 hilos, y el camino más lento (`sonda.v`, `sonda.tcl`).
