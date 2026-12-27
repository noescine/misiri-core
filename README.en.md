# MISIRI Core

[Español](README.md) · **English**

![An axolotl asleep on a chip labelled MISIRI, at the bottom of a canal with flowers, bubbles and the moon reflected on the water](docs/img/ajolote.png)

A 32-bit RISC-V processor in Verilog in which **every instruction always takes the same time, whatever the data**. You count how long a program takes; you never estimate it.

It runs 78 instructions: integers, multiply and divide, 32-bit floating point, control registers and interrupts (RV32IM with Zicsr and Zfinx, machine mode only). It runs C programs built with GCC, and it is tested on an Alinx AX7035B board (Artix-7 35T) together with its own GPU, HDMI video and sound, USB, Ethernet and a GPIO header.

This page is a summary. The full documentation is in Spanish; code, register names and tables read the same in any language.

| | |
|---|---|
| **[MISIRI.exe](https://github.com/noescine/misiri-core/releases)** | Write a program, run it on the PC with no Vivado and no board, see how many cycles it takes and send it to the board |
| **[Programmer's manual (PDF, Spanish)](docs/MANUAL_DEL_PROGRAMADOR.pdf)** | How to write a game or a program for MISIRI, or port one |
| **[Datasheet (PDF, Spanish)](docs/datasheet.pdf)** | Memory map, registers, interrupt table, pins, timing and power |
| **[Architecture (PDF, Spanish)](docs/arquitectura/arquitectura.pdf)** | Every module from the inside, the data path step by step and the reasons behind the design |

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
| Clock | 60 MHz on the board; 62.9 MHz at most, 63.8 without floating point |
| Size | 4,260 LUTs, 20 % of the FPGA; 2,329 without floating point |
| CoreMark, measured on the board | 3.69 per MHz: 221 at 60 MHz (GCC 15.2, `-O2 -funroll-all-loops -mbranch-cost=1`). Three runs gave exactly the same 678,041,603 cycles. `scripts/sw/coremark.py` repeats it |
| Interrupts | Eight lines with fixed priority. The handler starts two cycles after the line goes up, always |
| 2D graphics, on the board | 1280 × 720 at 60 frames per second, drawn by a GPU while the core does something else: 1,800 sprites with a transparent colour, or 512 balls of 32 × 32 that cost the core 0.21 ms per frame |
| 3D graphics, on the board | Also 1280 × 720 at 60: a textured first-person maze in 12.4 ms per frame, and 3,072 textured and lit triangles in 13.0 ms |
| Neural networks, on the board | A small unit multiplies 16 two-bit weights and adds them up in the time of one `lw` and one `sw`. With it the `modelo` example, a 96,000-weight network that writes text, takes 0.5 ms per letter: 12.9 times faster than the core alone. `tonadas` uses the same unit to compose folk tunes, and plays them as it writes them |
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

The `maqueta` example is a scale model of the 130 nm chip being designed from this same circuit: press `c` to pull its nine layers apart and `1` to `9` to switch each one on or off. The chip is still a design; it has not been fabricated.

To step through a program on the board, put `depurar();` in it and connect GDB over the UART: breakpoints, watched variables and backtraces work with no debug hardware, because every instruction takes a known number of cycles.

Without a program, the board starts a console on the monitor: type `help`, a line of C or, with the network cable plugged in, `ping google.com`.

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
| `0x20000000` to `0x2FFFFFFF` | The external bus: on the board, its devices, the GPU and the image in DDR3 |
| `0x30000000` to `0x30FFFFFF` | The flash, read-only |
| `0x40000000` to `0x4000000F` | The timer, and the SPI port that erases and writes the flash |
| Any other | A trap: nothing is ignored in silence |

---

## Verification

Each test compares the RTL with a reference model written separately, cycle by cycle: 240,000 random instructions with interrupts, bus errors and slow memories, 132,000 floating-point cases, 400,000 cycles of memory traffic, and tests for the GPU, HDMI, USB, Ethernet and every other device. The official [`riscv-tests`](https://github.com/riscv-software-src/riscv-tests) that apply also pass, all 73. Out of 273 bugs planted on purpose, the tests catch 269; the other four do not change what the circuit does.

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
| `rtl/` | The core, the memories and the devices, one module per file |
| `chip/` | MISIRI as a 130 nm chip: pads, SDRAM controller, memories and what Yosys and LibreLane need |
| `tb/` | Tests and the reference model |
| `ide/` | The source of `MISIRI.exe`; build it with `ide\compilar.cmd` |
| `sw/` | Programs in C and assembly, and their start-up code |
| `constrs/`, `scripts/`, `docs/` | Board pins; build and test scripts; manual, datasheet and architecture |

---

## License

**Creative Commons BY-NC-ND 4.0**: non-commercial use, attribution required, and no derivative works without explicit permission.

© 2025 David Alexander Ramírez Díaz. All rights reserved.

---

**MISIRI** – A RISC-V core made in Mexico, with identity and determinism.  
Questions and reports: open an [*issue*](https://github.com/noescine/misiri-core/issues), in Spanish or English.
