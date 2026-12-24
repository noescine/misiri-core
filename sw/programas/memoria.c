// memoria: accesos de 1, 2 y 4 bytes, constantes en la memoria de programa, más de 16 KiB de
// programa y bus externo.
#include "misiri.h"

static const u32 TABLA[4] = {0x03020100, 0x07060504, 0x8B8A8988, 0x8F8E8D8C};   // Se queda en imem
static volatile u32 con_valor[3] = {10, 20, 30};                                // Se copia a dmem
static volatile u32 sin_valor[3];                                               // Empieza en 0
static char texto[] = "MISIRI";

int main(void) {
    // 16.4 KiB de instrucciones: lo que sigue, y la tabla, quedan en la segunda mitad de imem
    __asm__ volatile (".rept 4100\n nop\n .endr");

    // Lo que preparó arranque.S
    COMPROBAR(con_valor[0] == 10 && con_valor[1] == 20 && con_valor[2] == 30);
    COMPROBAR(sin_valor[0] == 0 && sin_valor[1] == 0 && sin_valor[2] == 0);

    // Cada byte y cada media palabra de la tabla, con y sin signo
    const volatile u8 *tabla = (const volatile u8 *)TABLA;
    for (int k = 0; k < 16; k++) {
        u8 bien = k < 8 ? k : 0x80 + k;
        COMPROBAR(tabla[k] == bien);
        COMPROBAR(((const volatile s8 *)tabla)[k] == (s8)bien);
    }
    for (int k = 0; k < 8; k++) {
        u16 bien = (k < 4 ? 0x0100 : 0x8988) + 0x0202 * (k % 4);
        COMPROBAR(((const volatile u16 *)tabla)[k] == bien);
        COMPROBAR(((const volatile s16 *)tabla)[k] == (s16)bien);
    }

    // Escribir una parte de la palabra no toca lo demás, y se lee en la instrucción siguiente
    volatile union { u32 w; u16 h[2]; u8 b[4]; } x;
    x.w = 0x11223344;
    x.b[2] = 0xAA;   COMPROBAR(x.w == 0x11AA3344);
    x.h[0] = 0xBEEF; COMPROBAR(x.w == 0x11AABEEF);
    x.b[0] = 0x55;   COMPROBAR(x.w == 0x11AABE55);
    x.b[3] = 0x77;   COMPROBAR(x.w == 0x77AABE55);
    x.h[1] = 0x1234; COMPROBAR(x.w == 0x1234BE55);
    x.b[1] = 0x00;   COMPROBAR(x.w == 0x12340055);

    // La última palabra de dmem
    volatile u32 *ultima = (volatile u32 *)0x1001FFFC;
    u32 guardada = *ultima;
    *ultima = 0x12345678;
    COMPROBAR(*ultima == 0x12345678);
    *ultima = guardada;

    // Voltear un texto en su lugar
    for (int i = 0, j = sizeof texto - 2; i < j; i++, j--) {
        char c = texto[i]; texto[i] = texto[j]; texto[j] = c;
    }
    imprimir(texto); imprimir("\n");
    COMPROBAR(texto[0] == 'I' && texto[1] == 'R' && texto[2] == 'I' && texto[3] == 'S' &&
              texto[4] == 'I' && texto[5] == 'M' && texto[6] == 0);

    // Copiar y llenar: alineado, sin alinear, encimado hacia los dos lados, y cuando lo pide GCC por su cuenta
    static struct { u8 b[300]; } a, c;
    memset(&a, 0x5A, sizeof a);
    c = a;
    COMPROBAR(memcmp(&a, &c, sizeof a) == 0 && c.b[299] == 0x5A);
    for (u32 k = 0; k < 40; k++) a.b[k] = k;
    memcpy(c.b + 1, a.b, 30);                       // c: 5A, 0 a 29, 5A
    COMPROBAR(c.b[0] == 0x5A && c.b[1] == 0 && c.b[30] == 29 && c.b[31] == 0x5A);
    memmove(a.b + 4, a.b, 20);                      // a: 0 a 3, 0 a 19, 24 a 39
    COMPROBAR(a.b[3] == 3 && a.b[4] == 0 && a.b[23] == 19 && a.b[24] == 24);
    memmove(a.b, a.b + 4, 20);                      // a: 0 a 19, 16 a 19, 24 a 39
    COMPROBAR(a.b[0] == 0 && a.b[19] == 19 && a.b[20] == 16 && a.b[24] == 24);
    memset(a.b + 3, 0xFF, 6);
    COMPROBAR(a.b[2] == 2 && a.b[3] == 0xFF && a.b[8] == 0xFF && a.b[9] == 9);
    COMPROBAR(memcmp(a.b, c.b + 1, 3) == 0 && memcmp(a.b, c.b + 1, 4) > 0 && memcmp(c.b + 1, a.b, 4) < 0);

    // Bus externo: dos lecturas seguidas traen números distintos
    COMPROBAR(AZAR != AZAR);
    return 0;
}
