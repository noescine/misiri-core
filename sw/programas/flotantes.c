// flotantes: cada cuenta de punto flotante se compara bit a bit con la que hizo el compilador.
#include "misiri.h"

static u32 bits(float x) { union { float f; u32 u; } v = {x}; return v.u; }
static float opaco(float x) { asm ("" : "+r"(x)); return x; }

#define IGUAL(a, op, b) COMPROBAR(bits(opaco(a) op opaco(b)) == bits((a) op (b)))
#define OP(op, a, b) ({ float r_; asm volatile (#op " %0, %1, %2" : "=r"(r_) : "r"(a), "r"(b)); r_; })

enum { NX = 1, UF = 2, OF = 4, DZ = 8, NV = 16 };        // Banderas, en fflags
#define CON_BANDERAS(esperadas, cuenta) do {                                    \
        escribir_csr(fflags, 0); cuenta; COMPROBAR(leer_csr(fflags) == (esperadas)); } while (0)

static float arcotangente(float n) {                     // De 1/n, con su serie
    float potencia = 1 / n, suma = potencia;
    for (int k = 3; k < 17; k += 2) {
        potencia = -potencia / (n * n);
        suma += potencia / k;
    }
    return suma;
}

int main(void) {
    IGUAL(0.1f, +, 0.2f);
    IGUAL(16777216.0f, +, 1.0f);                         // Empate: se queda el par
    IGUAL(1.0000001f, -, 1.0f);                          // Se cancelan casi todos los bits
    IGUAL(0.1f, *, 0.1f);
    IGUAL(1e-20f, *, 1e-20f);                            // Subnormal
    IGUAL(1.0f, /, 3.0f);
    IGUAL(-355.0f, /, 113.0f);
    COMPROBAR(bits(__builtin_sqrtf(opaco(2.0f))) == bits(1.41421356f));
    COMPROBAR((s32)opaco(-2.9f) == -2 && (u32)opaco(4e9f) == 4000000000u);
    COMPROBAR(bits((float)(s32)bits(opaco(-0.0f))) == bits(-2147483648.0f));

    // 0.1 no es exacto en binario: sumado diez veces no da 1
    float suma = 0;
    for (int k = 0; k < 10; k++) suma += opaco(0.1f);
    COMPROBAR(suma != 1.0f && bits(suma) == bits(1.0f) + 1);

    // pi con la fórmula de Machin
    float pi = 4 * (4 * arcotangente(5) - arcotangente(239));
    imprimir("pi = "); imprimir_num((u32)pi); imprimir(".");
    imprimir_num((u32)((pi - (u32)pi) * 1000000)); imprimir("\n");
    COMPROBAR(pi > 3.141591f && pi < 3.141594f);

    // Un giro de 90 grados, cuatro veces, regresa al mismo lugar
    static const float GIRO[2][2] = {{0, -1}, {1, 0}};
    float x = 3.5f, y = -1.25f;
    for (int k = 0; k < opaco(4); k++) {
        float nx = GIRO[0][0] * x + GIRO[0][1] * y;
        y = GIRO[1][0] * x + GIRO[1][1] * y;
        x = nx;
    }
    COMPROBAR(x == 3.5f && y == -1.25f);

    // Banderas
    CON_BANDERAS(0,       OP(fadd.s, 1.5f, 2.5f));
    CON_BANDERAS(NX,      OP(fdiv.s, 1.0f, 3.0f));
    CON_BANDERAS(DZ,      COMPROBAR(bits(OP(fdiv.s, 1.0f, 0.0f)) == 0x7F800000));
    CON_BANDERAS(OF | NX, COMPROBAR(bits(OP(fmul.s, 1e30f, 1e30f)) == 0x7F800000));
    CON_BANDERAS(UF | NX, OP(fmul.s, 1e-20f, 1e-20f));
    CON_BANDERAS(NV,      COMPROBAR(bits(OP(fdiv.s, 0.0f, 0.0f)) == 0x7FC00000));

    // El mismo cociente redondeado hacia abajo y hacia arriba
    escribir_csr(frm, 2); u32 abajo  = bits(OP(fdiv.s, 1.0f, 3.0f));
    escribir_csr(frm, 3); u32 arriba = bits(OP(fdiv.s, 1.0f, 3.0f));
    escribir_csr(frm, 0);
    COMPROBAR(arriba == abajo + 1);
    return 0;
}
