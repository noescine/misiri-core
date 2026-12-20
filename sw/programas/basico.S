# basico: el ejemplo del README. Diez instrucciones que suman 17 ciclos.
    .section .init, "ax"
    .globl _start
_start:
    addi     x5, x0, 5              # x5  = 5
    addi     x6, x0, -3             # x6  = -3
    mul      x7, x5, x6             # x7  = -15
    div      x28, x7, x5            # x28 = -3
    beq      x28, x6, 1f            # Son iguales: salta
    addi     x28, x0, 0             # No se ejecuta
1:  fcvt.s.w x29, x7                # x29 = -15.0
    fadd.s   x30, x29, x29          # x30 = -30.0
    lui      x31, 0x10000           # x31 = 0x10000000, donde empieza dmem
    sw       x30, 0(x31)            # dmem[0] = -30.0
    lw       x5, 0(x31)             # x5  = -30.0

    # ---- Comprobar y terminar: 0 = todo bien
    li       a0, 1
    li       a1, 0xC1F00000         # -30.0
    bne      x5, a1, 2f
    li       a0, 2
    bne      x28, x6, 2f
    li       a0, 0
2:  li       t0, 0x20000004
    sw       a0, 0(t0)
3:  j        3b
