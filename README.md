# MISIRI Core

Núcleo RISC-V **RV32I monociclo** de 32 bits, en Verilog: **una instrucción por ciclo de reloj, siempre**.

Su objetivo no es ser rápido, sino predecible: el tiempo de un programa se cuenta, no se estima. Tantas instrucciones ejecutadas, tantos ciclos, sin importar los datos. Es modular, concentra el control en un solo bloque (`decode`) y se verifica contra un modelo de referencia.

📄 **[Documento de arquitectura (PDF)](docs/arquitectura/arquitectura.pdf)**: cada archivo, el recorrido de una instrucción paso a paso, el set de instrucciones completo y hacia dónde puede crecer.

---

## 📌 Estado

| Qué | Estado |
|---|---|
| Las 40 instrucciones de RV32I | ✅ Verificadas en simulación |
| Un ciclo por instrucción en programas completos | ✅ Verificado en simulación, con memorias ideales |
| Memorias del repositorio (`imem`, `dmem`, `memory_controller`) | ❌ Contestan tarde; todavía no sirven con este núcleo |
| Correr en la placa AX7035B | ❌ Pendiente |

Lo que falta y en qué orden está en el [plan de acción](docs/PLAN_DE_ACCION.md).

---

## 🎯 Qué promete y qué no

**Promete**, y las pruebas lo comprueban:

- Cada instrucción termina en un ciclo: también las cargas, los almacenamientos y los saltos, se tomen o no.
- Ciclos = instrucciones ejecutadas. Los datos solo cambian el tiempo si cambian qué instrucciones se ejecutan.

**No promete:**

- **Velocidad.** Todo el recorrido tiene que caber en un ciclo, así que el reloj es más lento que el de un núcleo con pipeline. Medido en la FPGA de la placa: unos 69 MHz como máximo (la placa usa 50).
- **Un ciclo con cualquier memoria.** La memoria debe contestar en el mismo ciclo. La LUTRAM de la FPGA puede; la BRAM contesta un ciclo después, y la DDR3 de la placa, muchos.
- Interrupciones, CSR ni extensiones. `irq_vect` se ignora e `irq_ack` siempre es 0.

---

## 🧭 Qué es el núcleo y qué no

![Núcleo, memorias y lo que los rodea](docs/arquitectura/capas.svg)

- **Núcleo:** `misiri_top` y lo que instancia. Pide instrucciones, opera y decide el siguiente PC.
- **Memorias y su controlador:** están al otro lado de los buses. Guardan y contestan; no saben nada de instrucciones.
- **Alrededor:** pruebas, restricciones de la placa y scripts.

`lsu_align` y `lsu_bus_if` son del núcleo aunque estén en `rtl/memory/`.

---

## 🔄 Camino de datos

![Camino de datos de misiri_top](docs/arquitectura/camino_de_datos.svg)

En un solo ciclo:

1. El **PC** sale por `i_addr` y la instrucción llega por `i_rdata`.
2. **`decode`** produce todas las señales de control; `imm_gen`, dentro de él, arma el inmediato.
3. **`regfile_32x32`** entrega los dos operandos.
4. **`alu`** calcula el resultado, la dirección o la comparación.
5. **`lsu_align`** y **`lsu_bus_if`** acceden al dato, si es carga o almacenamiento.
6. **`branch_unit`** decide si se salta y **`pc_mux`** elige el siguiente PC.
7. En el flanco de reloj se escriben el registro destino y el PC.

No hay registros intermedios: el único estado del núcleo son el PC y los 32 registros.

Prioridad del siguiente PC: `JALR` → `(rs1 + imm_I) & ~1`; `JAL` → `PC + imm_J`; salto tomado → `PC + imm_B`; lo demás → `PC + 4`.

---

## 💾 Puertos de `misiri_top`

| Señal | Dirección | Bits | Descripción |
|---|---|---|---|
| `clk` | entrada | 1 | Reloj |
| `rst_n` | entrada | 1 | Reset asíncrono, activo bajo: PC a `RESET_VECTOR` y registros a 0 |
| `core_enable` | entrada | 1 | En 0 congela el PC, los registros y el bus de datos |
| `i_addr` | salida | 32 | Dirección de la instrucción (el PC) |
| `i_req` | salida | 1 | Petición de instrucción (`core_enable`) |
| `i_rdata` | entrada | 32 | Instrucción, **en el mismo ciclo** |
| `d_addr` | salida | 32 | Dirección del dato |
| `d_wdata` | salida | 32 | Dato por escribir, ya alineado |
| `d_we` | salida | 4 | Bytes por escribir; 0000 en una lectura |
| `d_req` | salida | 1 | Hay una carga o un almacenamiento |
| `d_rdata` | entrada | 32 | Dato leído, **en el mismo ciclo** |
| `irq_vect` | entrada | 8 | Se ignora |
| `irq_ack` | salida | 1 | Siempre 0 |
| `dbg_pc` | salida | 32 | El PC, para depurar |

El parámetro `RESET_VECTOR` (por defecto `0x00000000`) es la dirección de arranque. Es una constante a propósito: cargar un puerto en un reset asíncrono infiere latches.

No hay señales de confirmación en ningún bus.

---

## 📋 Instrucciones

| Grupo | Instrucciones |
|---|---|
| Aritmética y lógica | `ADD SUB AND OR XOR SLL SRL SRA SLT SLTU` |
| Con inmediato | `ADDI ANDI ORI XORI SLLI SRLI SRAI SLTI SLTIU LUI AUIPC` |
| Carga | `LB LH LW LBU LHU` |
| Almacenamiento | `SB SH SW` |
| Salto | `BEQ BNE BLT BGE BLTU BGEU JAL JALR` |
| Sin efecto, solo avanza el PC | `FENCE ECALL EBREAK` |

Las tipo R que RV32I no define (p. ej. `MUL`) tampoco tienen efecto. No se detectan instrucciones ilegales ni accesos desalineados. El formato bit por bit y lo que hace cada una están en la sección 4 del PDF; las señales de `decode`, en la 5.

---

## 🧪 Verificación

| Prueba | Qué comprueba |
|---|---|
| `tb/tb_isa.sv` | Cada instrucción contra un modelo de referencia: 500 casos al azar cada una, con registros, PC y bus de datos |
| `tb/tb_ciclos.sv` | Programas completos: el resultado y que los ciclos sean iguales a las instrucciones ejecutadas |

Se corren con el modo `sim` de `scripts/vivado/build.tcl`; los comandos están en [CLAUDE.md](CLAUDE.md).

Uno de los programas que corre `tb_ciclos`, ocho instrucciones en ocho ciclos:

| Dirección | Código | Instrucción | Resultado |
|---|---|---|---|
| 0x00 | `00500093` | `ADDI x1, x0, 5` | x1 = 5 |
| 0x04 | `00a00113` | `ADDI x2, x0, 10` | x2 = 10 |
| 0x08 | `002081b3` | `ADD x3, x1, x2` | x3 = 15 |
| 0x0C | `ffd00213` | `ADDI x4, x0, -3` | x4 = -3 |
| 0x10 | `001222b3` | `SLT x5, x4, x1` | x5 = 1 (x4 < x1) |
| 0x14 | `0080006f` | `JAL x0, 8` | salta a 0x1C |
| 0x18 | `00100313` | `ADDI x6, x0, 1` | no se ejecuta |
| 0x1C | `00200393` | `ADDI x7, x0, 2` | x7 = 2 |
| 0x20 | `00730433` | `ADD x8, x6, x7` | x8 = 2 (x6 sigue en 0) |

---

## 🔮 Hacia dónde puede crecer

La idea es escalar **sin perder el tiempo exacto**, usando el monociclo como referencia: cada versión más grande se compara con él, instrucción por instrucción.

1. **Hilos intercalados.** Con dos o tres programas turnándose en el mismo camino de datos, cada uno conserva su ritmo exacto y el programa puede vivir en BRAM. Hay un [prototipo medido](docs/evidencia/2026-12-20_hilos/) que da los mismos resultados que el monociclo; todavía no es parte del núcleo.
2. **Varios núcleos** en la misma FPGA, unidos por una red con turnos fijos. Propuesta.
3. **Chiplets:** la misma red entre chips, con mensajes de plazo fijo en lugar de memoria compartida. Propuesta.

Los núcleos multihilo de tiempo predecible ya existen; la sección 7 del PDF dice cuáles y qué podría aportar este.

---

## 📁 Carpetas

| Carpeta | Contenido |
|---|---|
| `rtl/` | El núcleo y las memorias, un módulo por archivo; `rtl/CORE/CORE.xpr` es el proyecto de Vivado |
| `tb/` | Pruebas |
| `constrs/` | Pines y reloj de la AX7035B |
| `scripts/` | Compilación con Vivado y generación del PDF |
| `docs/` | Arquitectura, plan, estado y evidencia de las pruebas |

---

## 📄 Licencia

**Creative Commons BY-NC-ND 4.0**  
- Uso no comercial.  
- No se permiten obras derivadas sin autorización explícita.  
- Atribución obligatoria al autor.

© 2025 David Alexander Ramírez Díaz  
Todos los derechos reservados.

---

**MISIRI** – Núcleo RISC-V hecho en México, con identidad y determinismo.  
Para preguntas, contribuciones o reportes, contacta al autor.
