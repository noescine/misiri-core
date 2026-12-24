// ciclos: cuánto cuesta cada vuelta de los ciclos de C más comunes. Para medir otro, se agrega un renglón con MIDE.
#include "misiri.h"

enum { N = 1000 };
static u8 a[N], b[N];
static float x[N], y[N];
static s32 fijo[N];
static const u8 tabla[256] = { [1] = 7 };

// Corre un ciclo que da N vueltas y dice cuántos ciclos de reloj tomó cada una
#define MIDE(que, codigo) do {                                       \
    u32 t = leer_csr(mcycle); codigo; t = leer_csr(mcycle) - t;      \
    imprimir(que); imprimir_num((t + N / 2) / N); imprimir("\n"); } while (0)

int main(void) {
    volatile u32 siete = 7; volatile float tres = 3.0f; volatile u32 guarda;
    u32 n = siete, s = 0; float d = tres, f = 0;
    MIDE("tabla de la ROM: a[i] = tabla[a[i]]   ", for (u32 i = 0; i < N; i++) a[i] = tabla[a[i]]);
    MIDE("dividir entre una variable: i / n     ", for (u32 i = 0; i < N; i++) s += i / n);
    MIDE("dividir entre una constante: i / 7    ", for (u32 i = 0; i < N; i++) s += i / 7);
    MIDE("dividir entre 8                       ", for (u32 i = 0; i < N; i++) s += i / 8);
    MIDE("punto fijo 16.16: (s64)v * n >> 16    ", for (u32 i = 0; i < N; i++) fijo[i] = (s64)fijo[i] * (s32)n >> 16);
    MIDE("float: y[i] = y[i] / d                ", for (u32 i = 0; i < N; i++) y[i] = y[i] / d);
    MIDE("float: y[i] = y[i] * r, con r = 1 / d ", float r = 1 / d; for (u32 i = 0; i < N; i++) y[i] = y[i] * r);
    MIDE("float: suma += x[i] * y[i]            ", for (u32 i = 0; i < N; i++) f += x[i] * y[i]);
    u32 t = leer_csr(mcycle); memcpy(b, a, N); t = leer_csr(mcycle) - t;
    imprimir("memcpy de 1000 bytes, en total        "); imprimir_num(t); imprimir("\n");
    guarda = s + (u32)f; (void)guarda;
    return 0;
}
