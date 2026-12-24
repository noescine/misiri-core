// raros: los casos raros de los números, con lo que MISIRI contesta siempre. En C varios de estos no están definidos, y otro
// compilador u otro procesador puede dar otra cosa; aquí se revisan todos, y si uno cambia, el programa termina con error.
#include "misiri.h"

static void es(const char *que, u32 da, u32 debe) {
    imprimir(que); imprimir_hex(da); imprimir(da == debe ? "\n" : "  <- mal\n");
    if (da != debe) fin(1);
}
static u32 bits(float f) { union { float f; u32 u; } v = { f }; return v.u; }

int main(void) {
    volatile s32 cero = 0, siete = 7, minimo = (s32)0x80000000, menos = -1;      // volatile: que la cuenta la haga el chip, no el compilador
    volatile float fcero = 0, uno = 1, grande = 5e9f, neg = -3.5f, nan, chico = 1e-40f;
    es("7 / 0            ", (u32)(siete / cero), 0xFFFFFFFF);
    es("7 % 0            ", (u32)(siete % cero), 7);
    es("minimo / -1      ", (u32)(minimo / menos), 0x80000000);
    es("minimo % -1      ", (u32)(minimo % menos), 0);
    es("1.0f / 0         ", bits(uno / fcero), 0x7F800000);        // Infinito
    nan = fcero / fcero;
    es("0.0f / 0         ", bits(nan), 0x7FC00000);                // NaN: no es un número
    es("NaN == NaN       ", nan == nan, 0);
    es("(s32)5e9f        ", (u32)(s32)grande, 0x7FFFFFFF);         // El mayor que cabe
    es("(u32)-3.5f       ", (u32)neg, 0);
    es("(s32)-3.5f       ", (u32)(s32)neg, 0xFFFFFFFD);            // Hacia el cero: -3
    es("(s32)NaN         ", (u32)(s32)nan, 0x7FFFFFFF);
    es("1e-40f * 1       ", bits(chico * uno), 0x000116C2);        // Más chico que lo normal, y no se vuelve 0
    escribir_csr(fflags, 0);
    volatile float r = uno / (uno + uno); es("1 / 2: fflags    ", leer_csr(fflags), 0);     // Exacto
    r = uno / (uno + uno + uno);          es("1 / 3: fflags    ", leer_csr(fflags), 1);     // Hubo que redondear
    r = uno / fcero;                      es("1 / 0: fflags    ", leer_csr(fflags), 9);     // Y se quedan hasta que se borran
    (void)r;
    imprimir("todo como debe\n");
    return 0;
}
