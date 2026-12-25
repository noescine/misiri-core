/* enlace.ld: en qué memoria queda cada parte de un programa.
 * Las direcciones son las de rtl/memory/memory_controller.v. */
OUTPUT_ARCH(riscv)
ENTRY(_start)

MEMORY
{
    imem (rx) : ORIGIN = 0x00000000, LENGTH = 32K - 4  /* Programa y constantes; por la última palabra pasa lo que corre desde la flash */
    dmem (rw) : ORIGIN = 0x10000000, LENGTH = 128K     /* Variables y pila */
}

SECTIONS
{
    .text : {
        KEEP(*(.init))
        *(.text .text.*)
        *(.rodata .rodata.* .srodata .srodata.*)
        . = ALIGN(4);
    } > imem

    /* Viajan en imem, junto al programa; arranque.S las copia a dmem */
    .data : ALIGN(4) {
        _data = .;
        __global_pointer$ = . + 0x800;
        *(.data .data.* .sdata .sdata.*)
        . = ALIGN(4);
        _data_fin = .;
    } > dmem AT > imem
    _data_rom = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(4) {
        _bss = .;
        *(.sbss .sbss.* .bss .bss.* COMMON)
        . = ALIGN(4);
        _bss_fin = .;
    } > dmem

    _pila = ORIGIN(dmem) + LENGTH(dmem);               /* Crece hacia abajo */

    /DISCARD/ : { *(.comment) *(.eh_frame*) *(.note*) }
}
