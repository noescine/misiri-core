# MISIRI Core

Procesador RISC-V de 32 bits, en Verilog, en el que **cada instrucción tarda siempre lo mismo, sin importar los datos**. El tiempo de un programa se cuenta, no se estima.

Ejecuta 78 instrucciones: enteros, multiplicación y división, punto flotante de 32 bits, registros de control e interrupciones. Corre programas en C compilados con GCC. En los términos del estándar es un RV32IM con Zicsr y Zfinx, en modo máquina.

📄 **[Documento de arquitectura (PDF)](docs/arquitectura/arquitectura.pdf)**: cada módulo por dentro, el recorrido de una instrucción paso a paso y las 78 instrucciones, con diagramas.

---

## 📌 En cifras

| Qué | Cuánto |
|---|---|
| Ciclos por instrucción | 1, 2 o 6, según cuál sea |
| Memoria | 64 KiB para el programa y 64 KiB para los datos |
| Reloj máximo | 59 MHz; 61 sin punto flotante |
| Tamaño | 4,726 LUT, el 23 % de la FPGA; 2,285 sin punto flotante |
| Comprobado | En simulación, también con las pruebas que publica la organización de RISC-V. **No se ha corrido en una placa** |

El reloj y el tamaño son los que da Vivado, después del ruteo, para la FPGA de la placa Alinx AX7035B: una Artix-7 35T.

---

## 🎯 Qué promete y qué no

**Promete**, y las pruebas lo comprueban, que cada instrucción tarda esto:

| Ciclos | Instrucciones | Cuántas |
|---|---|---|
| 1 | Las de enteros, incluidas multiplicar, cargas, almacenamientos y saltos; las de control, y las de punto flotante que no están abajo | 63 |
| 2 | `FADD.S` `FSUB.S` `FMUL.S` `FMADD.S` `FMSUB.S` `FNMSUB.S` `FNMADD.S` `FCVT.S.W` `FCVT.S.WU` | 9 |
| 6 | `DIV` `DIVU` `REM` `REMU` `FDIV.S` `FSQRT.S` | 6 |

Un salto tarda lo mismo si se toma o no, y una división, lo mismo con cualquier par de números. Aparte solo se cuentan un ciclo al arrancar y, en cada trampa o interrupción, un ciclo más los que llevara la instrucción que se abandona. `WFI` espera a propósito.

**No promete:**

- **Velocidad.** Casi todas las instrucciones hacen su recorrido completo en un ciclo, y por eso el ciclo es largo.
- **Ese tiempo con cualquier memoria.** Las del repo contestan en el mismo ciclo. Lo que se conecte al bus externo también debe hacerlo: no hay señal de espera.

---

## 🧭 Qué es el núcleo y qué no

![Núcleo, memorias y lo que los rodea](docs/arquitectura/capas.svg)

- **Núcleo:** `misiri_top` y lo que contiene. Pide instrucciones, las ejecuta y decide cuál sigue.
- **Memoria:** está del otro lado de los dos buses. Guarda y contesta; no sabe nada de instrucciones.
- **Alrededor:** pruebas, programas y scripts.

`misiri_soc` une el núcleo con su memoria: es lo que corre un programa.

---

## 🔄 Camino de datos

![Camino de datos de MISIRI](docs/arquitectura/camino_de_datos.svg)

En un ciclo:

1. `imem` entrega la instrucción en la subida del reloj.
2. `decode` la convierte en señales de control y `regfile_32x32` entrega los operandos.
3. Las unidades de cálculo trabajan a la vez y se usa el resultado de una.
4. Si es una carga, `dmem` entrega el dato a medio ciclo, en la bajada del reloj.
5. En la siguiente subida se guarda el resultado, **se escribe el dato en `dmem` y entra la instrucción siguiente, todo a la vez**. No chocan porque el programa y los datos van por buses distintos.

---

## 💾 Cómo se conecta

Puertos de `misiri_soc`:

| Señal | Dirección | Bits | Para qué |
|---|---|---|---|
| `clk` | entrada | 1 | Reloj |
| `rst_n` | entrada | 1 | Reset, activo en 0. Puede llegar en cualquier momento |
| `core_enable` | entrada | 1 | 0 congela el núcleo; 1 lo deja correr |
| `irq_vect` | entrada | 8 | Ocho líneas de interrupción. Cada una se sostiene hasta que el núcleo contesta |
| `irq_ack` | salida | 8 | Un pulso de un ciclo en la línea que se atendió |
| `x_addr` | salida | 27:2 | Dirección dentro del bus externo |
| `x_wdata` | salida | 32 | Dato que se escribe afuera |
| `x_we` | salida | 4 | Qué bytes se escriben; todos en 0 es una lectura |
| `x_req` | salida | 1 | Hay un acceso al bus externo |
| `x_rdata` | entrada | 32 | Dato que llega de afuera, **en el mismo ciclo** |

Parámetros: `IMEM_FILE` es el programa, en hexadecimal; `IMEM_WORDS` y `DMEM_WORDS`, el tamaño de cada memoria en palabras de 32 bits (potencias de 2); `FPU = 0` quita el punto flotante.

| Direcciones | Qué hay |
|---|---|
| `0x00000000` a `0x0000FFFF` | `imem`: el programa y sus constantes, de solo lectura |
| `0x10000000` a `0x1000FFFF` | `dmem`: los datos |
| `0x20000000` a `0x2FFFFFFF` | El bus externo |
| Cualquier otra | Una trampa: ahí no hay nada |

---

## 📋 Instrucciones

| Grupo | Instrucciones |
|---|---|
| Aritmética y lógica | `ADD SUB AND OR XOR SLL SRL SRA SLT SLTU` |
| Con inmediato | `ADDI ANDI ORI XORI SLLI SRLI SRAI SLTI SLTIU LUI AUIPC` |
| Multiplicar y dividir | `MUL MULH MULHSU MULHU DIV DIVU REM REMU` |
| Memoria | `LB LH LW LBU LHU SB SH SW FENCE` |
| Saltos | `BEQ BNE BLT BGE BLTU BGEU JAL JALR` |
| Sistema | `ECALL EBREAK MRET WFI` |
| Registros de control | `CSRRW CSRRS CSRRC CSRRWI CSRRSI CSRRCI` |
| Punto flotante, aritmética | `FADD.S FSUB.S FMUL.S FDIV.S FSQRT.S FMADD.S FMSUB.S FNMSUB.S FNMADD.S` |
| Punto flotante, lo demás | `FSGNJ.S FSGNJN.S FSGNJX.S FMIN.S FMAX.S FEQ.S FLT.S FLE.S FCLASS.S FCVT.W.S FCVT.WU.S FCVT.S.W FCVT.S.WU` |

Cualquier otra combinación de bits es una trampa de instrucción ilegal: nada se ignora en silencio. Los números de punto flotante usan los mismos 32 registros que los enteros, así que se cargan y se guardan con `LW` y `SW`.

---

## ⏱️ Un programa, contado

Las primeras instrucciones de [`basico`](sw/programas/basico.S): diez instrucciones, 17 ciclos.

| Dirección | Código | Instrucción | Qué hace | Ciclos |
|---|---|---|---|---|
| 0x00 | `00500293` | `ADDI x5, x0, 5` | x5 = 5 | 1 |
| 0x04 | `ffd00313` | `ADDI x6, x0, -3` | x6 = -3 | 1 |
| 0x08 | `026283b3` | `MUL x7, x5, x6` | x7 = -15 | 1 |
| 0x0C | `0253ce33` | `DIV x28, x7, x5` | x28 = -3 | 6 |
| 0x10 | `006e0463` | `BEQ x28, x6, +8` | Son iguales: salta a 0x18 | 1 |
| 0x14 | `00000e13` | `ADDI x28, x0, 0` | No se ejecuta | |
| 0x18 | `d003fed3` | `FCVT.S.W x29, x7` | x29 = -15.0 | 2 |
| 0x1C | `01deff53` | `FADD.S x30, x29, x29` | x30 = -30.0 | 2 |
| 0x20 | `10000fb7` | `LUI x31, 0x10000` | x31 = 0x10000000 | 1 |
| 0x24 | `01efa023` | `SW x30, 0(x31)` | Escribe -30.0 en `dmem` | 1 |
| 0x28 | `000fa283` | `LW x5, 0(x31)` | Lo vuelve a leer: x5 = -30.0 | 1 |

El programa completo tiene nueve instrucciones más, de un ciclo, que revisan el resultado. Con el ciclo de arranque son 1 + 17 + 9 = 27 ciclos, justo lo que mide la simulación.

---

## 🧪 Verificación

Cada prueba compara el RTL con un modelo de referencia escrito aparte, salvo `tb_oficiales`, que no depende de él.

| Prueba | Qué comprueba | Cuánto, sin una sola diferencia |
|---|---|---|
| `tb_isa` | Instrucciones al azar, con interrupciones, errores de bus, pausas y resets | 120,000 instrucciones |
| `tb_isa_sin_fpu` | Lo mismo, en la versión sin punto flotante | 120,000 instrucciones |
| `tb_fpu` | Cada operación de punto flotante, con los cinco redondeos | 132,000 casos |
| `tb_memoria` | El controlador con los dos buses trabajando a la vez | 100,000 ciclos; en 15,220 se escribió un dato y se cargó una instrucción |
| `tb_programas` | Nueve programas completos: el resultado, y que los ciclos sean la suma de lo que tarda cada instrucción | 91,765 ciclos |
| `tb_oficiales` | [`riscv-tests`](https://github.com/riscv-software-src/riscv-tests), de la organización de RISC-V | 73 pruebas: todas las que aplican |

Para saber si las pruebas encuentran errores, se metieron 118 a propósito en el RTL, uno a la vez. Los detectaron todos.

---

## 🛠️ Cómo se usa

Desde la raíz del repo, con Vivado y Python 3:

```
vivado -mode batch -source scripts/vivado/build.tcl -tclargs sim      Corre todas las pruebas
vivado -mode batch -source scripts/vivado/build.tcl -tclargs check    Revisa el RTL; falla si a algún módulo le sobra un puerto
vivado -mode batch -source scripts/vivado/build.tcl -tclargs measure  Mide el reloj máximo y el tamaño
python scripts/sw/compilar.py                                         Recompila los programas; necesita GCC para RISC-V
python scripts/docs/generar_pdf.py                                    Regenera el PDF; necesita Chrome o Edge
```

Los programas ya compilados están en `sw/hex`, así que para simular no hace falta compilador. Para correr también `riscv-tests` hay que descargarlas y prepararlas con `scripts/sw/oficiales.py`, que dice cómo.

---

## 📁 Carpetas

| Carpeta | Contenido |
|---|---|
| `rtl/` | El núcleo y las memorias, un módulo por archivo; `rtl/CORE/CORE.xpr` es el proyecto de Vivado |
| `tb/` | Las pruebas y el modelo de referencia |
| `sw/` | Programas en C y en ensamblador, y lo que necesitan para arrancar |
| `constrs/` | Pines de la placa AX7035B |
| `scripts/` | Compilar, simular y generar el PDF |
| `docs/` | El documento de arquitectura, el plan y el estado del trabajo |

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
