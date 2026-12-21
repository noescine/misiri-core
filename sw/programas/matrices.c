// matrices: multiplica matrices cuadradas de 4 x 4 a 64 x 64, con enteros y con flotantes, por
// fuerza bruta: N x N x N multiplicaciones y sumas. Como cada instrucción tarda siempre lo mismo,
// los ciclos por multiplicación no cambian con el tamaño, y el tiempo crece justo como N al cubo.
// En la placa, el display muestra en decimal el tamaño que va calculando.
#include "misiri.h"

enum { MAXIMO = 64 };

// Las mismas memorias sirven para las dos pasadas: tres matrices de 64 x 64 ocupan 48 KiB
static union { s32 e[3][MAXIMO * MAXIMO]; float f[3][MAXIMO * MAXIMO]; } m;
static s32 x[MAXIMO], y[MAXIMO], z[MAXIMO];
static float xf[MAXIMO], yf[MAXIMO], zf[MAXIMO];

static void llenar(int n) {                              // Enteros de -3 a 3: los flotantes los guardan exactos
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            m.e[0][i * n + j] = (i * 7 + j * 3) % 7 - 3;
            m.e[1][i * n + j] = (i * 5 + j * 11) % 5 - 2;
        }
}

static void multiplicar_e(int n, const s32 *a, const s32 *b, s32 *c) {
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            s32 s = 0;
            for (int k = 0; k < n; k++) s += a[i * n + k] * b[k * n + j];
            c[i * n + j] = s;
        }
}

static void multiplicar_f(int n, const float *a, const float *b, float *c) {
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            float s = 0;
            for (int k = 0; k < n; k++) s += a[i * n + k] * b[k * n + j];
            c[i * n + j] = s;
        }
}

// La revisión de Freivalds: si C = A B, entonces C x = A (B x). Cuesta N x N, no N x N x N
static void por_vector_e(int n, const s32 *a, const s32 *x, s32 *y) {
    for (int i = 0; i < n; i++) { s32 s = 0; for (int k = 0; k < n; k++) s += a[i * n + k] * x[k]; y[i] = s; }
}
static void por_vector_f(int n, const float *a, const float *x, float *y) {
    for (int i = 0; i < n; i++) { float s = 0; for (int k = 0; k < n; k++) s += a[i * n + k] * x[k]; y[i] = s; }
}

static void columna(u32 n, u32 ancho, int decimal) {    // Alineado a la derecha; con decimal, n va en décimos
    u32 cifras = decimal ? 3 : 1;
    for (u32 v = decimal ? n / 10 : n; v >= 10; v /= 10) cifras++;
    while (ancho-- > cifras) imprimir_car(' ');
    imprimir_num(decimal ? n / 10 : n);
    if (decimal) { imprimir_car('.'); imprimir_car('0' + n % 10); }
}

int main(void) {
    // Cada multiplicación va con su suma: dos operaciones. MOPS y MFLOPS son millones de ellas por segundo a 50 MHz
    imprimir("     N   multiplicaciones   ciclos enteros  por mult.  microseg.   MOPS   ciclos float  por mult.  microseg.  MFLOPS\n");
    for (int n = 4; n <= MAXIMO; n *= 2) {
        u32 mults = n * n * n;
        DISPLAY = bcd(n);
        llenar(n);
        u32 t0 = leer_csr(mcycle);
        multiplicar_e(n, m.e[0], m.e[1], m.e[2]);
        u32 enteros = leer_csr(mcycle) - t0;
        for (int k = 0; k < n; k++) x[k] = k + 1;
        por_vector_e(n, m.e[1], x, y);                   // y = B x
        por_vector_e(n, m.e[0], y, z);                   // z = A B x
        por_vector_e(n, m.e[2], x, y);                   // y = C x
        for (int k = 0; k < n; k++) COMPROBAR(y[k] == z[k]);

        for (int k = 0; k < n * n; k++) { m.f[0][k] = m.e[0][k]; m.f[1][k] = m.e[1][k]; }
        t0 = leer_csr(mcycle);
        multiplicar_f(n, m.f[0], m.f[1], m.f[2]);
        u32 flotantes = leer_csr(mcycle) - t0;
        for (int k = 0; k < n; k++) xf[k] = k + 1;
        por_vector_f(n, m.f[1], xf, yf);
        por_vector_f(n, m.f[0], yf, zf);
        por_vector_f(n, m.f[2], xf, yf);
        for (int k = 0; k < n; k++) COMPROBAR(yf[k] == zf[k] && zf[k] == z[k]);   // Y da lo mismo que con enteros

        columna(n, 6, 0); columna(mults, 19, 0); columna(enteros, 17, 0); columna(enteros * 10 / mults, 11, 1);
        columna(enteros / 50, 11, 0); columna(mults * 1000 / enteros, 7, 1);
        columna(flotantes, 15, 0); columna(flotantes * 10 / mults, 11, 1);
        columna(flotantes / 50, 11, 0); columna(mults * 1000 / flotantes, 8, 1); imprimir_car('\n');
    }
    return 0;
}
