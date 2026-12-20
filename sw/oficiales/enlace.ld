/* enlace.ld: reparte una prueba de riscv-tests entre las dos memorias de MISIRI. */
OUTPUT_ARCH(riscv)
ENTRY(_start)

SECTIONS
{
    . = 0x00000000;                                    /* imem */
    .text.init : { *(.text.init) }
    .text      : { *(.text) }

    . = 0x10000000;                                    /* dmem */
    .tohost    : { *(.tohost) }                        /* Aquí escribe su resultado */
    .data      : { *(.data) *(.data.*) }
    .bss       : { *(.bss) }
}
