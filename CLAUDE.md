# MISIRI Core

Núcleo RISC-V de 32 bits en Verilog (RV32IM, Zicsr, Zfinx y modo máquina) en el que cada instrucción tarda siempre lo mismo. Qué es y qué promete está en `README.md`; cómo es por dentro, en `docs/arquitectura/`.

**Antes de trabajar, lee `docs/MASTERCONTEXTWINDOW.md`** (reglas, estado, decisiones, errores abiertos y relevo) y la fase en curso de `docs/PLAN_DE_ACCION.md`. Al terminar, actualiza la MCW.

## Estructura

- `rtl/`: `misiri_top.v` es el núcleo; `misiri_soc.v` lo une con su memoria y es el top. Los módulos están en `common/`, `frontend/`, `control/`, `backend/`, `fpu/` y `memory/`. Un módulo por archivo, con su mismo nombre.
- `rtl/common/instructions.v`: macros de opcodes, operaciones, CSR y causas de trampa; se incluye con `` `include "../common/instructions.v" ``.
- `tb/`: testbenches (`tb_*.sv`) y el modelo de referencia contra el que comparan (`modelo_nucleo.svh`, `modelo_fp.svh`).
- `sw/`: los programas que corre `tb_programas.sv`. Se compilan con `python scripts/sw/compilar.py`; los `.hex` se versionan.
- `constrs/AX7035B.xdc`: pines de la placa AX7035B (parte `xc7a35tfgg484-2`).
- `scripts/vivado/build.tcl`: compila, simula, mide y pone al día el proyecto de Vivado.
- `docs/arquitectura/`: el PDF y su fuente, `capitulos/*.html`. Se regenera con `python scripts/docs/generar_pdf.py`; si cambian los puertos o archivos de `rtl/`, se actualiza su apartado.
- `rtl/CORE/CORE.xpr`: el proyecto de Vivado; apunta a los archivos de `rtl/`, `constrs/` y `tb/`. No crear otro. Sus carpetas `CORE.*` y `build/` son generadas: no se versionan ni se editan.

## Compilar desde la terminal (Windows, cmd)

Vivado está en `D:\xilinx\2026.1\Vivado\bin`. Desde la raíz del repo:

```
D:\xilinx\2026.1\Vivado\bin\vivado.bat -mode batch -nojournal -log build/vivado.log -notrace -source scripts/vivado/build.tcl -tclargs <modo>
```

Modos que no usan el proyecto: `check` (revisa el RTL; falla con cualquier aviso o puerto que sobre), `sim` (corre todos los testbenches de `tb/`; falla si alguno falla) y `measure` (reloj máximo y tamaño; tarda diez minutos).
Modos con proyecto (pedir antes que cierren Vivado): `project` (pone al día `rtl/CORE/CORE.xpr` con los archivos del repo), `synth`, `impl`, `bit`.
Los mensajes `WARNING`/`ERROR` salen en consola con `[archivo:línea]`. Corre `sim` y `check` después de editar RTL.
Los mismos modos están como tareas en `.vscode/tasks.json`.

## Convenciones

- Cada instrucción tarda un número fijo de ciclos, que da `decode`: nunca depende de los datos. Sin pipeline, adelantos ni esperas.
- Ningún puerto sin usar ni instrucción ignorada en silencio: se usa, se elimina o causa una trampa.
- La documentación describe solo lo que existe y funciona; lo pendiente va en el plan, y lo resuelto se borra.
- Reset `rst_n` activo bajo, asíncrono. El vector de arranque es el parámetro `RESET_VECTOR`.
- Un `.v` nuevo en `rtl/` o un `.sv` nuevo en `tb/` entra solo a `check` y `sim`; para verlo en la GUI, correr `project`.
- No ponerte como autor ni coautor en commits, PRs ni archivos.
