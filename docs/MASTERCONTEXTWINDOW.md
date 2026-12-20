# MASTER CONTEXT WINDOW (MCW) — misiri-core

> Lo que hace falta saber para retomar el trabajo, sobre todo si eres un agente de IA que empieza desde cero: reglas,
> estado, decisiones vigentes, errores abiertos y entorno. No es una bitácora (pautas en §1).
> Cómo es el circuito está en el [PDF de arquitectura](arquitectura/arquitectura.pdf); lo que sigue, en el
> [plan](PLAN_DE_ACCION.md).
> Versión 0.4.0 · última actualización: 20 de diciembre de 2026.

## 1. Reglas de trabajo

- **Al empezar:** leer §1 a §4 y §7, y la fase en curso del plan. **Al cerrar:** MCW y plan al día, podando lo viejo, y
  §7 reescrito. Al terminar una fase, además, un reporte detallado al operador: qué se trabajó y cómo.
- **Autoría:** los agentes no se ponen como autores ni coautores en commits, PRs ni archivos.
- **Un tema, un lugar:**

  | Tema | Dónde |
  |---|---|
  | Qué es, qué promete y cómo se usa | `README.md` |
  | Arquitectura a fondo: módulos, señales, instrucciones, medidas | `docs/arquitectura/capitulos/*.html` (el PDF se genera) |
  | Estado, decisiones, errores abiertos y entorno | esta MCW |
  | Lo que sigue: fases, tareas y criterios de salida | `docs/PLAN_DE_ACCION.md` |
  | Comandos y convenciones para agentes | `CLAUDE.md` |

- **La documentación describe solo lo que existe y funciona.** Lo que está por hacerse va en el plan y en ningún otro
  lado.
- **Nada suelto ni ignorado en silencio.** Un puerto que no se usa se usa o se elimina; una instrucción que el núcleo no
  tiene se implementa o causa una trampa. Documentarlo no basta. `check` y el generador del PDF se detienen si sobra un
  puerto.
- **Lo resuelto se borra:** ni evidencia de errores corregidos ni fases cerradas; quedan en git. Las cifras del README y
  del PDF se repiten con los modos `sim`, `check` y `measure` (§5). Si el RTL cambia, se miden otra vez.
- **Documentación en el mismo commit que el cambio.** Al cambiar algo se reescribe lo que quedó viejo en lugar de agregar
  otra entrada.
- **Nada de archivos sueltos:** no se crean README, índices ni notas aparte.
- **Prueba primero:** cada cambio del RTL empieza con la prueba que falla y termina con esa prueba pasando. Después se
  corren `sim` y `check`. Las pruebas también se prueban: con un error puesto a propósito deben fallar.
- **Si cambia un puerto o un archivo de `rtl/`,** se pone al día su apartado en `docs/arquitectura/capitulos/` y se
  regenera el PDF en el mismo commit. El script avisa de lo que falte.
- **La versión** vive en `version.txt`; se cambia al cerrar una fase.
- **Un módulo por archivo**, con el nombre del módulo.
- **Un solo proyecto de Vivado,** `rtl/CORE/CORE.xpr`: no se crea otro. Las carpetas `CORE.*` y `build/` son generadas:
  no se editan ni se versionan.
- **Antes de cada commit se lee el `git diff` de `docs/` y `CLAUDE.md`:** el operador deja ahí notas mientras el agente
  trabaja. Se pasan a su sección, sin rutas ni nombres de otros proyectos.
- **Vivado abierto:** con el proyecto abierto en la GUI, desde la terminal solo se corren `sim`, `check` y `measure`. Para
  `project`, `synth`, `impl` o `bit` se le pide al operador que cierre el proyecto; no se cierra a la fuerza.
- **Commits:** Conventional Commits en español, `<tipo>(<módulo>): <resumen>`, sin trailers de coautoría ni firmas de
  herramientas.
- **Ramas:** `feature/…`, `fix/…`, `chore/…` o `docs/…` → PR a `develop` → PR `develop` → `main`, con merge commit; la
  rama se borra al fusionar (nunca `develop`). Push forzado solo para sacar del historial algo que no debió publicarse,
  con respaldo antes y `--force-with-lease`.
- **Versiones:** `main` solo recibe fases cerradas; cada una sube +0.1.0 y lleva etiqueta `vX.Y.Z`. La 1.0.0 es la que
  corre en la placa con pruebas automáticas.
- **El repo es público:** ni correos, ni claves, ni datos de otros proyectos. La licencia no se cambia si el operador no
  lo pide.

## 2. Estado

- **Funciona, en simulación:** `misiri_soc`, que es el núcleo con 64 KiB de programa y 64 KiB de datos, corre programas
  en C. Son 78 instrucciones: RV32IM, Zicsr, Zfinx y modo máquina, con trampas y ocho interrupciones. Pasan las seis
  pruebas de `tb/`, entre ellas las 73 de `riscv-tests` que aplican.
- **Medido con la herramienta, después del ruteo:** 59 MHz y 4,726 LUT con FPU; 61 MHz y 2,285 LUT sin ella; 0 latches.
- **No se ha corrido en la placa.** `misiri_soc` no tiene asignados los pines de la AX7035B (E11) y nunca se ha generado un
  bitstream.
- **Ramas:** `main` (fases cerradas, con etiqueta) y `develop` (integración). Sin CI.

## 3. Decisiones vigentes

- **Se promete tiempo exacto, no velocidad.** Cada instrucción tarda 1, 2 o 6 ciclos según cuál sea, nunca según los
  datos. El número es una constante que sale de `decode` (`extra`). No se aceptan atajos, como terminar antes una
  división fácil.
- **Por qué unas tardan más:** dividir, sacar raíz o redondear en un ciclo bajaría el reloj de todas. Con el reparto
  actual, los tres recorridos más largos quedan parejos: una carga, el valor exacto de la FPU y una etapa del divisor.
- **Sin pipeline, adelantos ni esperas:** cada instrucción termina antes de que empiece la siguiente.
- **Memorias síncronas, cada una en su bus.** `imem` toma la dirección en la subida del reloj; `dmem` lee en la bajada y
  escribe en la subida. Así una carga cabe en un ciclo y el dato se escribe en el mismo flanco en que entra la
  instrucción siguiente. Sirve igual con la BRAM de una FPGA que con la SRAM de un chip: el operador pidió no limitar el
  diseño a esta FPGA.
- **`imem` tiene un segundo puerto,** para que el programa lea sus constantes. Escribir en ella causa una trampa.
- **Los registros son una memoria de tres lecturas, sin reset.** La tercera es para `fmadd.s` y sus variantes.
- **FPU Zfinx, no F:** usa los 32 registros de enteros, así que no agrega registros, cargas ni trabajo al guardar el
  contexto. Divide con el mismo divisor que los enteros. `FPU = 0` la quita completa.
- **El control está en `decode`:** ningún otro módulo mira el opcode.
- **Una instrucción deja todo su resultado o ninguno.** Si causa una trampa no escribe registros, CSR ni memoria. Una
  interrupción corta la instrucción en curso, que después se repite completa; así siempre tarda lo mismo en entrar. Si
  coincide con un error de esa instrucción, gana la interrupción.
- **`fence` no tiene circuito:** lo que pide se cumple siempre, porque cada acceso termina en su ciclo.
- **El bus externo no tiene señal de espera:** lo que se conecte contesta en el mismo ciclo.
- **Reset `rst_n`** activo en 0 y asíncrono. El vector de arranque es el parámetro `RESET_VECTOR`, no un puerto: cargar un
  puerto en un reset asíncrono infiere latches.
- **`core_enable = 0` congela todo el estado:** PC, registros, CSR y bus de datos.

## 4. Errores abiertos

| # | Error | Causa | Visto |
|---|---|---|---|
| E11 | 26 critical warnings al sintetizar con el proyecto: ningún puerto del XDC existe en `misiri_soc`, ni siquiera el reloj | El XDC viene de otro diseño (`CLK`, `RESET`, `OUT_DP`…). Sin reloj restringido, `impl` no revisa tiempos | `synth` |

Los demás números hasta E12 ya están corregidos y no se reusan.

## 5. Entorno local (Windows)

- **Vivado 2026.1** en `D:\xilinx\2026.1\Vivado\bin` (no está en el `PATH`). Desde la raíz, en cmd:

  ```
  D:\xilinx\2026.1\Vivado\bin\vivado.bat -mode batch -nojournal -log build/vivado.log -notrace -source scripts/vivado/build.tcl -tclargs sim
  ```

- **Un Vivado a la vez:** la PC tiene 8 GB y tres la dejan sin memoria.
- **`sim`** corre todos los `tb/*.sv` con xsim, sin el proyecto, en minuto y medio. Para repetir con otra semilla:
  `xsim tb_isa -sv_seed N -runall` en `build/sim`. No hay Icarus ni Verilator.
- **`riscv-tests`** no viene en el repo. Se descarga aparte y se prepara una vez con `python scripts/sw/oficiales.py
  <carpeta>`; mientras no esté, `sim` se salta `tb_oficiales` y lo avisa.
- **`measure`** da, en diez minutos, las cifras del README y de la sección 10 del PDF; deja los reportes en
  `build/measure`. Pide 16 ns, que no se alcanzan, porque con un periodo holgado la herramienta deja de mejorar y el
  reloj sale más bajo.
- **Compilador RISC-V:** `python scripts/sw/compilar.py` encuentra solo el GCC de ESP-IDF, en `C:\Espressif`.
- **PDF:** `python scripts/docs/generar_pdf.py`. Necesita Python 3 y Chrome o Edge; nada que instalar.
- **Dos rarezas de xsim 2026.1:** puede dejar en `X` una señal con todas sus entradas conocidas si se compila sin
  `-debug typical` (`sim` ya lo usa), y al imprimir texto junta dos `%` seguidos en uno.
- **En la GUI:** abrir `rtl/CORE/CORE.xpr`; si hay archivos nuevos, correr antes `project`. *Run Simulation* corre
  `tb_isa`.
- **Agentes:** `launch_simulation` falla con «Spawn failed» si la terminal tiene la variable
  `NoDefaultCurrentDirectoryInExePath` (Claude Code la pone). Usar `sim`, o quitarla con
  `env -u NoDefaultCurrentDirectoryInExePath`.

## 6. Hardware

- **Placa Alinx AX7035B** (`xc7a35tfgg484-2`): reloj de 50 MHz en Y18 y botón de reset en F20, según el XDC.
- **En el XDC, sin probar con este proyecto:** UART (G15, G16), display de 7 segmentos, LEDs y botones.
- No hay registro de que la placa esté conectada ni de alguna prueba en ella.

## 7. Relevo de la última sesión

Lo reescribe completo quien termina una sesión (§1). Última: 20 de diciembre de 2026.

**Qué se hizo (0.4.0):** memorias síncronas y un controlador que escribe un dato mientras entra la instrucción siguiente;
`misiri_soc`; multiplicación, división, CSR, trampas, interrupciones y FPU. Ningún puerto suelto, con revisión automática.
Modelo de referencia nuevo, nueve programas y las pruebas oficiales de RISC-V. El PDF se rehízo con un apartado y un
esquema por módulo, y se borró la evidencia de lo resuelto.

**Lo que conviene saber:**

- Una prueba que nunca falla no dice nada. Las de ahora se revisaron con 118 errores puestos a propósito, uno a la vez. En
  la primera vuelta se escaparon tres, y hubo que agregar casos. Conviene hacer lo mismo con lo que se agregue.
- No publicar estimaciones como resultados: medir.
- El operador pide resolver los defectos, no documentarlos: un pin sin uso en el PDF fue motivo de queja.

**Quedó a medias:** nada. Sigue la fase 3 del plan.
