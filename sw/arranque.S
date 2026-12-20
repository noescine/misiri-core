# arranque.S: lo que corre antes y después de main en los programas en C.
    .section .init, "ax"
    .globl _start
_start:
    .option push
    .option norelax
    la   gp, __global_pointer$
    .option pop
    la   sp, _pila
    la   t0, trampa_inesperada
    csrw mtvec, t0

    la   a0, _data                  # Copiar las variables con valor inicial
    la   a1, _data_fin
    la   a2, _data_rom
1:  bgeu a0, a1, 2f
    lw   t0, 0(a2)
    sw   t0, 0(a0)
    addi a0, a0, 4
    addi a2, a2, 4
    j    1b

2:  la   a0, _bss                   # Poner en 0 las demás
    la   a1, _bss_fin
3:  bgeu a0, a1, 4f
    sw   zero, 0(a0)
    addi a0, a0, 4
    j    3b

4:  call main                       # Lo que devuelve main es el resultado

    .globl fin
fin:                                # fin(resultado): avisa y se queda dormido
    li   t0, 0x20000004
    sw   a0, 0(t0)
5:  wfi
    j    5b

    .balign 4
    .globl trampa_inesperada
trampa_inesperada:                  # Resultado: 0xBAD00000 + causa
    csrr a0, mcause
    li   t0, 0xBAD00000
    or   a0, a0, t0
    j    fin
