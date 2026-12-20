# MISIRI Core

Núcleo RISC-V RV32I monociclo en Verilog. La descripción de la arquitectura está en `README.md`.

**Antes de trabajar, lee `docs/MASTERCONTEXTWINDOW.md`** (reglas, estado, errores conocidos y relevo) y la fase en curso de `docs/PLAN_DE_ACCION.md`. Al terminar, actualiza la MCW.

## Estructura

- `rtl/`: el núcleo. `misiri_top.v` es el top; los módulos están en `common/`, `frontend/`, `control/`, `backend/` y `memory/`. Un módulo por archivo, con su mismo nombre.
- `rtl/common/instructions.v`: macros de opcodes y ALU; se incluye con `` `include "../common/instructions.v" ``.
- `tb/`: testbenches. `tb_isa.sv` compara cada instrucción contra un modelo de referencia; `tb_ciclos.sv` corre programas y cuenta ciclos.
- `constrs/AX7035B.xdc`: restricciones de la placa AX7035B (parte `xc7a35tfgg484-2`).
- `scripts/vivado/build.tcl`: compila, simula y pone al día el proyecto de Vivado.
- `docs/arquitectura/`: fuente (`arquitectura.html`) y PDF de la arquitectura. Se regenera con `python scripts/docs/generar_pdf.py`; si cambian los puertos o archivos de `rtl/`, se actualiza su sección en el HTML.
- `rtl/CORE/CORE.xpr`: el proyecto de Vivado; apunta a los archivos de `rtl/`, `constrs/` y `tb/`. No crear otro. Sus carpetas `CORE.*` y `build/` son generadas: no se versionan ni se editan.

## Compilar desde la terminal (Windows, cmd)

Vivado está en `D:\xilinx\2026.1\Vivado\bin`. Desde la raíz del repo:

```
D:\xilinx\2026.1\Vivado\bin\vivado.bat -mode batch -nojournal -log build/vivado.log -notrace -source scripts/vivado/build.tcl -tclargs <modo>
```

Modos que no usan el proyecto: `check` (elaboración rápida) y `sim` (corre todos los testbenches de `tb/`; falla si alguno falla).
Modos con proyecto (pedir antes que cierren Vivado): `project` (pone al día `rtl/CORE/CORE.xpr` con los archivos del repo), `synth`, `impl`, `bit`.
Los mensajes `WARNING`/`ERROR` salen en consola con `[archivo:línea]`. Corre `sim` y `check` después de editar RTL.
Los mismos modos están como tareas en `.vscode/tasks.json`.

## Convenciones

- Monociclo puro: sin pipeline ni handshakes; memorias responden en el mismo ciclo.
- Reset `rst_n` activo bajo, asíncrono. El vector de arranque es el parámetro `RESET_VECTOR`.
- Un `.v` nuevo en `rtl/` o un `.sv` nuevo en `tb/` entra solo a `check` y `sim`; para verlo en la GUI, correr `project`.
- No ponerte como autor ni coautor en commits, PRs ni archivos.
