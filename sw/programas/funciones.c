// funciones: llamadas, recursión y apuntadores a función.
#include "misiri.h"

#define SIN_INTEGRAR __attribute__((noinline))

static SIN_INTEGRAR u32 hanoi(u32 discos) {              // Movimientos para resolverlo: 2^n - 1
    return discos == 0 ? 0 : hanoi(discos - 1) + 1 + hanoi(discos - 1);
}

static SIN_INTEGRAR u32 ackermann(u32 m, u32 n) {
    return m == 0 ? n + 1 : ackermann(m - 1, n == 0 ? 1 : ackermann(m, n - 1));
}

typedef int (*orden_t)(s32, s32);
static int menor(s32 a, s32 b) { return a < b; }
static int mayor(s32 a, s32 b) { return a > b; }

static void ordenar(s32 *v, int n, orden_t antes) {      // Quicksort
    while (n > 1) {
        s32 pivote = v[n / 2];
        int i = 0, j = n - 1;
        while (i <= j) {
            while (antes(v[i], pivote)) i++;
            while (antes(pivote, v[j])) j--;
            if (i <= j) { s32 t = v[i]; v[i++] = v[j]; v[j--] = t; }
        }
        ordenar(v, j + 1, antes);
        v += i; n -= i;
    }
}

int main(void) {
    COMPROBAR(hanoi(8) == 255);
    COMPROBAR(ackermann(2, 3) == 9);

    static s32 v[40];
    orden_t ordenes[2] = {menor, mayor};
    for (int vez = 0; vez < 2; vez++) {
        u32 suma = 0, despues = 0;
        for (int k = 0; k < 40; k++) { v[k] = AZAR; suma += v[k]; }
        ordenar(v, 40, ordenes[vez]);
        for (int k = 0; k < 40; k++) despues += v[k];
        for (int k = 1; k < 40; k++) COMPROBAR(!ordenes[vez](v[k], v[k - 1]));
        COMPROBAR(despues == suma);
    }
    imprimir("hanoi(8) = "); imprimir_num(hanoi(8));
    imprimir(", ackermann(2, 3) = "); imprimir_num(ackermann(2, 3)); imprimir("\n");
    return 0;
}
