# MISIRI Core

[Español](README.md) · **English**

![An axolotl asleep on a chip labelled MISIRI, at the bottom of a canal with flowers, bubbles and the moon reflected on the water](docs/img/ajolote.png)

**Mexico can design processors, and here is one you can switch on, measure and inspect.** It is a 32-bit RISC-V core in Verilog in which **every instruction always takes the same time, whatever the data**: you count how long a program takes; you never estimate it. It runs today on a development board, and its layout for a foundry is complete. **The chip has not been fabricated yet.**

It runs 78 instructions: integers, multiply and divide, 32-bit floating point, control registers and interrupts (RV32IM with Zicsr and Zfinx, machine mode only). It runs C programs built with GCC, and it is tested on an Alinx AX7035B board (Artix-7 35T) together with its own GPU, HDMI video and sound, USB, Ethernet and a GPIO header. It also runs [`modelo`](#modelo-a-language-model-inside-misiri), a language model that fits in its 32 KiB of program memory.

![The chip seen from above on a green board: 23 memory blocks, a patch of colours in the middle, which are its gates, and the pads around the edge; the text on the left explains the view](docs/img/maqueta.png)

*The MISIRI chip, to scale, drawn by MISIRI itself. It holds about 10.6 million transistors, nine out of ten of them in its memories.*

This page is a summary. The full documentation is in Spanish; code, register names and tables read the same in any language.

## The layout, layer by layer

On the left of each picture, the whole layer; on the right, a tiny piece of it, exactly as it is in the layout. A click opens the whole layer as an `.svg`, which you can enlarge without losing detail. [All of them](docs/capas/README.md), and a viewer that stacks them, are in one place.

| | | |
|---|---|---|
| [![The gates of the chip, grouped by colour, and next to them a close-up with transistors in red and green](docs/img/capa1.png)](docs/capas/chip/1_compuertas.svg?raw=true) | [![The 23 memories of the chip, and next to them their bit cells](docs/img/capa2.png)](docs/capas/chip/2_memorias.svg?raw=true) | [![The rails of the first metal, in blue, and next to them the inner drawing of the gates](docs/img/capa3.png)](docs/capas/chip/3_metal_1.svg?raw=true) |
| **1 · Gates.** 95,736, each in the colour of its part. In the close-up, wherever red crosses green there is a transistor | **2 · Memories.** 23, with the 160 KiB of program and data, and the queues. In the close-up, the bits: six transistors each | **3 · Metal 1.** 0.85 metres of rails that feed every row, and the inner drawing of each gate |
| [![The wires of the second metal, in pink, and a close-up where they can be told apart](docs/img/capa4.png)](docs/capas/chip/4_metal_2.svg?raw=true) | [![The wires of the third metal, in green, and a close-up where they can be told apart](docs/img/capa5.png)](docs/capas/chip/5_metal_3.svg?raw=true) | [![The wires of the fourth metal, in yellow, and a close-up of some of them](docs/img/capa6.png)](docs/capas/chip/6_metal_4.svg?raw=true) |
| **4 · Metal 2.** 1.87 metres of wire, top to bottom. Each is 0.2 thousandths of a millimetre wide; a hair is about 70 | **5 · Metal 3.** 2.53 metres, side to side: the busiest one. A dot is where a signal changes floor | **6 · Metal 4.** 0.66 metres, for the long trips |
| [![The fifth metal, in purple, over the memories, and a close-up of its wires](docs/img/capa7.png)](docs/capas/chip/7_metal_5.svg?raw=true) | [![An orange grid over the chip, and a close-up of its double bars](docs/img/capa8.png)](docs/capas/chip/8_alimentacion.svg?raw=true) | [![The pads around the chip, and a close-up of one](docs/img/capa9.png)](docs/capas/chip/9_patas.svg?raw=true) |
| **7 · Metal 5.** 0.73 metres, and the supply of the memories | **8 · Power.** The two thickest metals, in a grid that feeds the whole chip | **9 · Pads.** 152: 123 carry a signal and 29 feed the chip. The gold wire is bonded to the light square |

### Fly through it on your PC

![The explorer: the chip with its seven metals pulled apart like the floors of a building and, on the right, the list of layers to switch on and off](docs/img/explorador.jpg)

**`MISIRI_explorador.exe`** is that same layout, complete and in 3D: every gate, wire and transistor, in its place and to scale. It is on the [releases page](https://github.com/noescine/misiri-core/releases), needs no installation and no board, and its texts are in Spanish. The first time it opens, a guided visit teaches you every part of it.

| | |
|---|---|
| ![A close-up of a few transistors: red bars across green and brown blocks, with yellow posts on top](docs/img/explorador_transistor.jpg) | ![The core multiplying 25 by 17: the wires of each section lit in its colour, and below them a timeline of what works at each moment](docs/img/explorador_cuenta.jpg) |
| **From the chip to one transistor.** A tour of 35 stops, or go wherever you like: click on a gate or a wire to read what it is, what it does and what it connects to | **How it thinks.** Type two numbers and watch it add, subtract, multiply or divide: the result comes from simulating the gates of the layout, which light up as they work |

| It is | Why we can say so |
|---|---|
| **Manufacturable** | It uses the cells, memories and rules of a real 130 nm process, IHP's SG13G2, and passes its checks with 0 errors: design rules (DRC), layout against netlist (LVS), antennas and metal density |
| **Open to inspection** | [`MISIRI_explorador.exe`](https://github.com/noescine/misiri-core/releases) flies through it on a PC, from the whole chip down to one transistor, and shows how it does a sum; on the board, the `maqueta` and `pasos` examples do. The full layout can be downloaded and [seen layer by layer](docs/capas/README.md). [`chip/`](chip/README.md) explains every step, and GitHub can redo it from scratch |
| **Viable** | The same circuit already works on the board. The gates of the layout run twelve programs, in simulation, in the same cycles; they are calculated to reach 27.6 MHz and use 90 to 261 mW |

Until it is fabricated, speed and power are calculations, and the foundry's own review has the last word.

## From the board to 130 nm: a different league

On the board MISIRI borrows someone else's reprogrammable chip, and competes with other FPGA designs. As its own 130 nm chip it would be a part you can solder on any board, and it would compete with 32-bit **microcontrollers**. By the layout's figures it draws 0.26 W instead of 1.40 W, runs at 27.6 MHz instead of 60, and does 2.5 times the work with the same energy, in exactly the same cycles. Both power figures are calculated.

It is not the league of phone processors, and it is a live one: in September 2026 a German maker of car chips [contracted 130 nm wafers until 2037](https://biz.heraldcorp.com/article/10867167). Per MHz, MISIRI scores 3.69 in CoreMark, and Arm publishes [3.42 for its Cortex-M4](https://www.arm.com/-/media/Arm%20Developer%20Community/PDF/Processor%20Datasheets/Arm%20Cortex-M4%20Processor%20Datasheet.pdf), which runs at a higher clock. What MISIRI offers in return is knowing beforehand how long everything takes.

## Why it matters

In 2024 Mexico imported 25,778 million dollars of integrated circuits and exported 3,388 million ([DataMéxico](https://www.economia.gob.mx/datamexico/es/profile/product/electronic-integrated-circuits), code 8542). A chip factory costs billions; a design takes trained people, a PC, a development board and tools that can be had for free. MISIRI is documented in Spanish from the first instruction to the last layer of metal, so that it can be taught, and it follows the path opened by [Lagarto I](https://www.repositoriodigital.ipn.mx/bitstream/123456789/21978/2/COM-244-2015.pdf), presented by the Instituto Politécnico Nacional in 2015.

What is missing is to fabricate it: at the [2026 prices](https://europractice-ic.com/schedules-prices-2026/) of IHP's shared runs, its 15 mm² come to about 42 thousand euros as an open design or 88 thousand otherwise, before taxes, shipping and packaging; then a board for it, and a laboratory to measure it. To support it, take it to a school or ask, open an [*issue*](https://github.com/noescine/misiri-core/issues). It has no government or institutional backing, and it is not certified for anything where a failure could hurt someone.

## What brings you here?

| You come for | Start at | What is there |
|---|---|---|
| **Learning from scratch**: how a chip is designed | **[The course](curso/CURSO.pdf)** | From one transistor to a 4-bit processor of your own, with its calculator and its layout. Nineteen chapters and ten labs that check themselves, with free tools; no board needed |
| **The software**: make a game or a program, or just try it | **[`sw/`](sw/README.md)** | How to write, simulate and send a program with `MISIRI.exe`, the examples, and what to read in the manual. No board needed |
| **The RTL**: understand the circuit, change it or use it in your own design | **[`rtl/`](rtl/README.md)** | The order to read the Verilog in, the data path, the ports, the instructions, the tests and how to synthesize it |
| **The chip**: see how Verilog becomes silicon | **[`chip/`](chip/README.md)** | The design for a foundry, its figures, and a step-by-step guide to study it |

Those pages are in Spanish, like the full documents: the [programmer's manual](docs/MANUAL_DEL_PROGRAMADOR.pdf), the [datasheet](docs/datasheet.pdf) (memory map, registers, interrupt table, pins, timing and power) and the [architecture](docs/arquitectura/arquitectura.pdf), every module from the inside. [`MISIRI.exe`](https://github.com/noescine/misiri-core/releases) is on the releases page.

---

## What it promises

| Cycles | Instructions | How many |
|---|---|---|
| 1 | Integer instructions, including multiply, loads, stores and branches; control instructions, and the floating-point ones not listed below | 63 |
| 2 | `FADD.S` `FSUB.S` `FMUL.S` `FMADD.S` `FMSUB.S` `FNMSUB.S` `FNMADD.S` `FCVT.S.W` `FCVT.S.WU` | 9 |
| 6 | `DIV` `DIVU` `REM` `REMU` `FDIV.S` `FSQRT.S` | 6 |

A branch takes the same whether it is taken or not, and a division the same for any two numbers. There is no pipeline, no cache and no branch prediction, so no instruction depends on its neighbours. Slow memories have fixed times too: reading a word from the external flash is always 134 cycles, and an interrupt cuts that wait short instead of queueing behind it.

What it does **not** promise is a fast clock: most instructions do their whole trip in one cycle, so the cycle is long.

---

## Figures

| What | How much |
|---|---|
| Memory | 32 KiB for the program, 128 KiB for data and up to 16 MiB of SPI flash |
| Clock | 60 MHz on the board; 62.9 MHz at most, 63.3 without floating point |
| Size | 4,332 LUTs, 21 % of the FPGA; 2,365 without floating point |
| CoreMark, measured on the board | 3.69 per MHz: 221 at 60 MHz (GCC 15.2, `-O2 -funroll-all-loops -mbranch-cost=1`). Three runs gave exactly the same 678,041,603 cycles. `scripts/sw/coremark.py` repeats it |
| Interrupts | Eight lines with fixed priority. The handler starts two cycles after the line goes up, always |
| 2D graphics, on the board | 1280 × 720 at 60 frames per second, drawn by a GPU while the core does something else: 1,800 sprites with a transparent colour, or 512 balls of 32 × 32 that cost the core 0.21 ms per frame |
| 3D graphics, on the board | Also 1280 × 720 at 60: a textured first-person maze in 12.4 ms per frame, and 3,072 textured and lit triangles in 13.0 ms |
| Sound | 16-bit stereo at 48 kHz, inside the HDMI signal and on two pins of the J9 header |
| Connections | 32 pins at 3.3 V with two PWM timers, I2C, UART, USB 2.0 and 100 Mb/s Ethernet |

The maximum clock and the size come from Vivado after routing. Everything marked as measured was measured on the board.

---

## Quick start

1. Download `MISIRI.exe` from the [releases page](https://github.com/noescine/misiri-core/releases). It runs on Windows and needs no installation. Its menus are in Spanish.
2. Get a GCC for RISC-V; the *Ayuda* (help) menu links to a free one.
3. Pick a program under *Ejemplos* (examples), or write your own, and press **F7** to compile it. **F5** simulates it on the PC, with its text, its HDMI image and its sound, and counts the same cycles as the circuit.
4. With a board, *Placa* (board) puts the `.bit` file on the FPGA, once, using your own Vivado. From then on, **F8** sends the program over the UART or USB: 32 KiB take 9 ms over USB.

```c
#include "misiri.h"

int main(void) {
    volatile float a = 1.5f, b = 2.25f;
    u32 before = leer_csr(mcycle);
    float c = a * b;
    u32 cycles = leer_csr(mcycle) - before - 1;   // 1: what the first read takes

    imprimir_num(cycles); imprimir(" cycles\n");  // Always the same, for any two numbers
    return c != 3.375f;                           // 0: all went well
}
```

To step through a program on the board, put `depurar();` in it and connect GDB over the UART: breakpoints, watched variables and backtraces. One breakpoint is in hardware; the rest needs none, because every instruction takes a known number of cycles.

Without a program, the board starts a console on the monitor: type `help`, a line of C or, with the network cable plugged in, `ping google.com`.

---

## `modelo`: a language model inside MISIRI

![At the top, 160 coloured neurons; in the middle, one bar per letter; at the bottom, the text it is writing and sixteen words, with the chosen one marked](docs/img/modelo.png)

[`modelo`](sw/programas/modelo.c) writes Spanish letter by letter **with no PC, no internet and no operating system**: the network, its 96,000 weights and the drawing fit in the 32 KiB of the program.

| What it can do | How |
|---|---|
| Carry on from what you write | Send it the start of a sentence; it goes quiet, listens and continues |
| Think before it speaks | For every word it says it thinks of sixteen, each with the one that would follow, and says the most convincing. It remembers the last 64 word pairs so as not to repeat itself |
| Always take the same time | Reading a letter takes 29,968 cycles, 0.5 ms at 60 MHz, whatever the letter. The program counts them and ends with an error if they ever change |
| Learn from another text | `python sw/modelo/entrenar.py my_text.txt my_model.c` trains it on your PC in a few minutes and leaves a program ready to compile |

It is a recurrent network (GRU) of 160 neurons with 2-bit weights. On the board a small circuit, [`producto.v`](rtl/peripherals/producto.v), multiplies them 16 at a time: 12.9 times faster than the core alone. Out of every thousand words it says, 996 exist in the texts it learned from.

What it **cannot** do is understand. It learned which letter tends to come next from 440 thousand letters of MISIRI's own documents and code, so it sounds like them, answers no questions and often makes no sense. It knows 30 symbols: `a` to `z` without accents, space, full stop, comma and new line. `tonadas`, a music box that composes while it plays, is the same kind of network choosing notes instead of letters.

---

## The chip

![MISIRI as a chip, seen from above: 23 memories as labelled rectangles and, between them, a column of coloured dots, the gates of the core, the GPU and the rest; 152 pads around the edge](docs/img/chip.png)

The same circuit as the board, laid out for a 130 nm chip with open tools and IHP's open SG13G2 process. Each dot is a gate in its place and each rectangle a memory. **It has not been fabricated**: the design exists and passes the checks below, and its figures are calculated, not measured.

| What | How much |
|---|---|
| Size | 4.09 × 3.66 mm, with 95,736 gates, 23 memories, 152 pads and 5.81 metres of wire; about 10.6 million transistors, nine out of ten in the memories |
| Clock | 27.6 MHz for the core and 74.25 for video, at the worst corner of process, voltage and temperature |
| Power | 90 mW when computing and 261 when drawing with the GPU |
| Left on the board | Ethernet, and the `producto` circuit that `modelo` and `tonadas` use |
| Needs outside | Two SDRAMs for the images, a flash with the program, two oscillators and a DVI transmitter |
| Checked | The layout meets the foundry's rules (DRC) and is the same circuit as the netlist (LVS), and its gates run twelve programs in the same cycles as the RTL |

The gates, memories and pads are IHP's, under the [Apache 2.0 licence](chip/LICENCIA_IHP.txt). On a PC, the [explorer](#fly-through-it-on-your-pc) shows all of it. For the board, the `maqueta` example is this chip in 3D, to scale: a guided tour of its eight parts and nine layers, or you fly it yourself with `1` to `9`, the arrows, `+` and `-`. The `pasos` example takes a sum you type and lights up, step by step, the gates that work on it. The layout itself, `misiri_chip.gds.gz`, is on the [releases page](https://github.com/noescine/misiri-core/releases). How it was made, how to study it and what is missing to fabricate it is in [`chip/`](chip/README.md).

---

## How it is built

![The core, its memories and what surrounds them](docs/arquitectura/capas.svg)

In one cycle, `imem` delivers the instruction on the rising edge of the clock, `decode` and the register file prepare it, the arithmetic units compute, and `dmem` delivers a load on the falling edge. On the next rising edge the result is stored, the data is written **and the next instruction arrives, all at once**: program and data travel on separate buses.

| Module | What it holds |
|---|---|
| [`misiri_top`](rtl/misiri_top.v) | The core |
| [`misiri_soc`](rtl/misiri_soc.v) | The core with its memories, timer and flash controller. Start here to use it in your own design |
| [`misiri_completo`](rtl/misiri_completo.v) | The above plus console, program loader, pins, sound, video and GPU: what a board and a chip have in common |
| [`ax7035b_top`](rtl/board/ax7035b_top.v) | The whole system on the AX7035B, with its clocks, DDR3, HDMI and Ethernet |

| Addresses | What is there |
|---|---|
| `0x00000000` to `0x00007FFF` | `imem`: the program and its constants, read-only |
| `0x10000000` to `0x1001FFFF` | `dmem`: data |
| `0x20000000` to `0x20001FFF` | The external bus, devices: console, screen, GPU, pins, sound and network |
| `0x28000000` to `0x2FFFFFFF` | The external bus, images: write only. On the board they live in the DDR3 |
| `0x30000000` to `0x30FFFFFF` | The flash, read-only |
| `0x40000000` to `0x4000000F` | The timer, and the SPI port that erases and writes the flash |
| Any other | A trap: nothing is ignored in silence |

---

## Verification

Each test compares the RTL with a reference model written separately, cycle by cycle: 240,000 random instructions with interrupts, bus errors and slow memories, 132,000 floating-point cases, 400,000 cycles of memory traffic, and tests for the GPU, HDMI, USB, Ethernet and every other device. The official [`riscv-tests`](https://github.com/riscv-software-src/riscv-tests) that apply also pass, all 74. Out of 273 bugs planted on purpose, the tests catch 269; the other four do not change what the circuit does.

With Vivado and Python 3, from the root of the repository:

```
vivado -mode batch -source scripts/vivado/build.tcl -tclargs sim      Runs every test
vivado -mode batch -source scripts/vivado/build.tcl -tclargs check    Lints the RTL; an unused port is an error
vivado -mode batch -source scripts/vivado/build.tcl -tclargs measure  Maximum clock and size
vivado -mode batch -source scripts/vivado/build.tcl -tclargs bit program.hex   Builds the .bit with your program inside
python scripts/sw/compilar.py                                         Rebuilds the programs; needs GCC for RISC-V
```

Without Vivado, on Linux with Verilator 5, `bash scripts/verilator.sh` runs the same tests; GitHub does so on every pull request.

---

## Folders

| Folder | Contents |
|---|---|
| [`rtl/`](rtl/README.md) | The core, the memories and the devices, one module per file |
| [`chip/`](chip/README.md) | MISIRI as a 130 nm chip: pads, SDRAM controller, memories and what Yosys and LibreLane need |
| `tb/` | Tests and the reference model |
| `ide/` | The source of `MISIRI.exe`; build it with `ide\compilar.cmd` |
| [`sw/`](sw/README.md) | Programs in C and assembly, and their start-up code |
| `constrs/`, `scripts/`, `docs/` | Board pins; build and test scripts; manual, datasheet and architecture |

---

## License

**Creative Commons BY-NC-ND 4.0**: non-commercial use, attribution required, and no derivative works without explicit permission.

© 2025 David Alexander Ramírez Díaz. All rights reserved.

---

**MISIRI** – A RISC-V core made in Mexico, with identity and determinism.  
Questions and reports: open an [*issue*](https://github.com/noescine/misiri-core/issues), in Spanish or English.
