# MISIRI Core

Núcleo RISC-V RV32I monociclo en Verilog. La descripción de la arquitectura está en `README.md`.

**Antes de trabajar, lee `docs/MASTERCONTEXTWINDOW.md`** (reglas, estado, errores conocidos y relevo) y la fase en curso de `docs/PLAN_DE_ACCION.md`. Al terminar, actualiza la MCW.

## Estructura

- `rtl/CORE/CORE.xpr`: proyecto de Vivado 2026.1 (parte `xc7a35tfgg484-2`, top `misiri_top`).
- `rtl/CORE/CORE.srcs/sources_1/`: RTL (`frontend/`, `control/`, `backend/`, `memory/`, `interfaces/`, `common/`).
- `rtl/CORE/CORE.srcs/sources_1/common/instructions.v`: macros de opcodes y ALU; se incluye con `` `include "../common/instructions.v" ``.
- `tb/`: testbenches (`tb_isa.sv` compara cada instrucción contra un modelo de referencia).
- `rtl/lib/`: memorias `IMEM.v` y `dmem.v`.
- `rtl/CORE/CORE.srcs/constrs_1/new/AX7035B.xdc`: restricciones de la placa AX7035B.
- `CORE.cache`, `CORE.runs`, `CORE.sim`, `CORE.hw`, `CORE.ip_user_files`, `.Xil`, `build/`: generados por Vivado. No editarlos.

## Compilar desde la terminal (Windows, cmd)

Vivado está en `D:\xilinx\2026.1\Vivado\bin`. Desde la raíz del repo:

```
D:\xilinx\2026.1\Vivado\bin\vivado.bat -mode batch -nojournal -log build/vivado.log -notrace -source scripts/vivado/build.tcl -tclargs <modo>
```

Modos: `check` (elaboración rápida, no modifica el proyecto), `sim` (corre todos los testbenches de `tb/`; falla si alguno falla), `synth`, `impl`, `bit`.
Los mensajes `WARNING`/`ERROR` salen en consola con `[archivo:línea]`. Corre `sim` y `check` después de editar RTL.
Los mismos modos están como tareas en `.vscode/tasks.json`.

## Convenciones

- Monociclo puro: sin pipeline ni handshakes; memorias responden en el mismo ciclo.
- Reset `rst_n` activo bajo, asíncrono. El vector de arranque es el parámetro `RESET_VECTOR`.
- Si agregas un archivo `.v`, también hay que agregarlo al proyecto (`add_files` en Tcl o desde la GUI) para que la síntesis lo vea.
- No ponerte como autor ni coautor en commits, PRs ni archivos.
