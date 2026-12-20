// misiri.c: salida de texto por la consola del bus externo.
#include "misiri.h"

void imprimir(const char *texto) {
    while (*texto) CONSOLA = (u8)*texto++;
}

void imprimir_num(u32 n) {
    if (n >= 10) imprimir_num(n / 10);
    CONSOLA = '0' + n % 10;
}

void imprimir_hex(u32 n) {
    for (int k = 28; k >= 0; k -= 4) CONSOLA = "0123456789abcdef"[n >> k & 15];
}
