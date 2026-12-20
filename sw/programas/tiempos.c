// tiempos: mide con mcycle cuánto tarda cada instrucción, con datos al azar.
#include "misiri.h"

static u32 vez;

// Repite 8 veces una instrucción entre dos lecturas de mcycle. %2 es el destino, %3 y %4 los
// operandos y %5 una dirección
#define MIDE(nombre, ciclos, instr) do {                                            \
        u32 t0, t1, r;                                                              \
        asm volatile ("csrr %0, mcycle\n .rept 8\n" instr "\n .endr\n csrr %1, mcycle" \
            : "=&r"(t0), "=&r"(t1), "=&r"(r) : "r"(a), "r"(b), "r"(p) : "ra", "memory"); \
        COMPROBAR(t1 - t0 - 1 == 8 * (ciclos));                                     \
        if (vez == 0) { imprimir_num(ciclos); imprimir("  " nombre "\n"); } } while (0)

// Producto punto de ocho parejas, sin saltos que dependan de los datos
static __attribute__((noinline)) float producto(const float *x, const float *y) {
    float suma = 0;
    for (int k = 0; k < 8; k++) suma += x[k] * y[k];
    return suma;
}

int main(void) {
    static u32 lugar[8], x[8], y[8];
    u32 *p = lugar;
    for (vez = 0; vez < 10; vez++) {
        u32 a = AZAR, b = AZAR;
        if (vez == 1) b = 0;                             // Dividir entre 0 tampoco cambia el tiempo
        MIDE("ADD", 1, "add %2, %3, %4");
        MIDE("SLL", 1, "sll %2, %3, %4");
        MIDE("LW", 1, "lw %2, 0(%5)");
        MIDE("SW", 1, "sw %3, 0(%5)");
        MIDE("BEQ, se toma", 1, "beq %3, %3, 1f\n1:");
        MIDE("BNE, no se toma", 1, "bne %3, %3, 1f\n1:");
        MIDE("JAL", 1, "jal 1f\n1:");
        MIDE("AUIPC y JALR", 2, "auipc ra, 0\n jalr 8(ra)");
        MIDE("CSRRW", 1, "csrrw %2, mscratch, %3");
        MIDE("MUL", 1, "mul %2, %3, %4");
        MIDE("MULHU", 1, "mulhu %2, %3, %4");
        MIDE("DIV", 6, "div %2, %3, %4");
        MIDE("REMU", 6, "remu %2, %3, %4");
        MIDE("FADD.S", 2, "fadd.s %2, %3, %4");
        MIDE("FMUL.S", 2, "fmul.s %2, %3, %4");
        MIDE("FMADD.S", 2, "fmadd.s %2, %3, %4, %3");
        MIDE("FCVT.S.W", 2, "fcvt.s.w %2, %3");
        MIDE("FCVT.W.S", 1, "fcvt.w.s %2, %3");
        MIDE("FLT.S", 1, "flt.s %2, %3, %4");
        MIDE("FDIV.S", 6, "fdiv.s %2, %3, %4");
        MIDE("FSQRT.S", 6, "fsqrt.s %2, %3");
    }

    // Una función completa: siempre los mismos ciclos, aunque los datos cambien
    u32 primero = 0;
    for (vez = 0; vez < 10; vez++) {
        for (int k = 0; k < 8; k++) { x[k] = AZAR; y[k] = AZAR; }
        u32 antes = leer_csr(mcycle);
        lugar[0] += producto((float *)x, (float *)y) > 0;
        u32 ciclos = leer_csr(mcycle) - antes;
        if (vez == 0) { primero = ciclos; imprimir_num(ciclos); imprimir("  producto punto\n"); }
        COMPROBAR(ciclos == primero);
    }
    return 0;
}
