// matrices: multiplica matrices cuadradas de 4 x 4 a 64 x 64, con enteros y con flotantes: N x N x N
// multiplicaciones y sumas. Se calculan 16 resultados a la vez, de 4 renglones por 4 columnas, todos en
// registros: así cada dato que se lee sirve para cuatro multiplicaciones, y un cuarto de las lecturas basta.
// Al final, lo que tarda la de siempre, un resultado a la vez, y cuántas veces más es.
// En la placa, el display muestra en decimal el tamaño que va calculando.
#include "misiri.h"

enum { MAXIMO = 64 };

// Las mismas memorias sirven para las dos pasadas: cuatro matrices de 64 x 64 ocupan 64 KiB
static union { s32 e[4][MAXIMO * MAXIMO]; float f[4][MAXIMO * MAXIMO]; } m;
static union { s32 e[MAXIMO * MAXIMO]; float f[MAXIMO * MAXIMO]; } de_a;       // A y cuatro columnas de B, en el orden en que se usan
static union { s32 e[MAXIMO * 4]; float f[MAXIMO * 4]; } de_b;

static void llenar(u32 n) {                              // Enteros de -3 a 3: los flotantes los guardan exactos
    for (u32 i = 0; i < n; i++)
        for (u32 j = 0; j < n; j++) {
            m.e[0][i * n + j] = (s32)((i * 7 + j * 3 + i * j) % 7) - 3;
            m.e[1][i * n + j] = (s32)((i * 5 + j * 11 + i * j) % 5) - 2;
        }
}

// Las dos versiones de cada tipo. Con float, a * b + s es una sola instrucción: fmadd
#define VERSIONES(tipo, letra) \
static void directo_##letra(u32 n, const tipo *a, const tipo *b, tipo *c) { \
    for (u32 i = 0; i < n; i++) \
        for (u32 j = 0; j < n; j++) { \
            tipo s = 0; \
            for (u32 k = 0; k < n; k++) s += a[i * n + k] * b[k * n + j]; \
            c[i * n + j] = s; \
        } \
} \
static void bloques_##letra(u32 n, const tipo *a, const tipo *b, tipo *c) { \
    tipo *f = de_a.letra, *t; \
    for (u32 i = 0; i < n; i += 4, a += 4 * n) \
        for (u32 k = 0; k < n; k++, f += 4) { f[0] = a[k]; f[1] = a[n + k]; f[2] = a[2 * n + k]; f[3] = a[3 * n + k]; } \
    for (u32 j = 0; j < n; j += 4, b += 4, c += 4) { \
        const tipo *q = b, *fin_ = de_b.letra + 4 * n; \
        for (t = de_b.letra; t != fin_; t += 4, q += n) { t[0] = q[0]; t[1] = q[1]; t[2] = q[2]; t[3] = q[3]; } \
        f = de_a.letra; \
        for (tipo *d = c; d < c + n * n; d += n) { \
            tipo s00 = 0, s01 = 0, s02 = 0, s03 = 0, s10 = 0, s11 = 0, s12 = 0, s13 = 0; \
            tipo s20 = 0, s21 = 0, s22 = 0, s23 = 0, s30 = 0, s31 = 0, s32_ = 0, s33 = 0; \
            t = de_b.letra; \
            do { \
                tipo a0 = f[0], a1 = f[1], a2 = f[2], a3 = f[3], x = t[0]; f += 4; \
                s00 += a0 * x; s10 += a1 * x; s20 += a2 * x; s30 += a3 * x; x = t[1]; \
                s01 += a0 * x; s11 += a1 * x; s21 += a2 * x; s31 += a3 * x; x = t[2]; \
                s02 += a0 * x; s12 += a1 * x; s22 += a2 * x; s32_ += a3 * x; x = t[3]; t += 4; \
                s03 += a0 * x; s13 += a1 * x; s23 += a2 * x; s33 += a3 * x; \
            } while (t != fin_); \
            d[0] = s00; d[1] = s01; d[2] = s02; d[3] = s03; d += n; d[0] = s10; d[1] = s11; d[2] = s12; d[3] = s13; d += n; \
            d[0] = s20; d[1] = s21; d[2] = s22; d[3] = s23; d += n; d[0] = s30; d[1] = s31; d[2] = s32_; d[3] = s33; \
        } \
    } \
}
VERSIONES(s32, e)
VERSIONES(float, f)

static void columna(u32 n, u32 ancho, int decimal) {    // Alineado a la derecha; con decimal, n va en décimos
    u32 cifras = decimal ? 3 : 1;
    for (u32 v = decimal ? n / 10 : n; v >= 10; v /= 10) cifras++;
    while (ancho-- > cifras) imprimir_car(' ');
    imprimir_num(decimal ? n / 10 : n);
    if (decimal) { imprimir_car('.'); imprimir_car('0' + n % 10); }
}
#define MEDIR(hacer) ({ u32 t_ = leer_csr(mcycle); hacer; leer_csr(mcycle) - t_; })

int main(void) {
    // Cada multiplicación va con su suma: dos operaciones. MOPS y MFLOPS son millones de ellas por segundo en la placa
    imprimir("     N   ciclos enteros  por mult.   MOPS   ciclos float  por mult.  MFLOPS\n");
    u32 enteros = 0, flotantes = 0, directo = 0;
    for (u32 n = 4; n <= MAXIMO; n *= 2) {
        u32 mults = n * n * n;
        DISPLAY = bcd(n);
        llenar(n);
        directo = MEDIR(directo_e(n, m.e[0], m.e[1], m.e[3]));
        enteros = MEDIR(bloques_e(n, m.e[0], m.e[1], m.e[2]));
        for (u32 k = 0; k < n * n; k++) COMPROBAR(m.e[2][k] == m.e[3][k]);

        for (u32 k = 0; k < n * n; k++) { m.f[0][k] = m.e[0][k]; m.f[1][k] = m.e[1][k]; }
        flotantes = MEDIR(bloques_f(n, m.f[0], m.f[1], m.f[2]));
        for (u32 k = 0; k < n * n; k++) COMPROBAR(m.f[2][k] == (float)m.e[3][k]);      // Y da lo mismo que con enteros

        columna(n, 6, 0); columna(enteros, 17, 0); columna(enteros * 10 / mults, 11, 1); columna(mults * (FRECUENCIA / 50000) / enteros, 7, 1);
        columna(flotantes, 15, 0); columna(flotantes * 10 / mults, 11, 1); columna(mults * (FRECUENCIA / 50000) / flotantes, 8, 1);
        imprimir_car('\n');
    }
    u32 directo_flotantes = MEDIR(directo_f(MAXIMO, m.f[0], m.f[1], m.f[3]));
    imprimir("De uno en uno, la ultima tarda "); columna(directo * 10 / enteros, 0, 1); imprimir(" veces mas con enteros y ");
    columna(directo_flotantes * 10 / flotantes, 0, 1); imprimir(" con float\n");
    return 0;
}
