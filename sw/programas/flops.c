// flops: cuántas operaciones de punto flotante hace el núcleo por segundo, en millones (MFLOP/s), medidas con mcycle.
// Primero cada instrucción por separado, que es lo más que puede dar; luego lo que queda en cuentas de verdad,
// donde también hay que leer, guardar y dar la vuelta. fmadd multiplica y suma en una: son dos operaciones.
#include "misiri.h"

enum { N = 256, VERTICES = 128 };
static float x[N], y[N], puntos[VERTICES][4], salida[VERTICES][4], m[4][4];

static void renglon(const char *que, u32 operaciones, u32 ciclos) {
    u32 decimos = operaciones * (FRECUENCIA / 100000) / ciclos;
    imprimir(decimos < 100 ? "   " : "  "); imprimir_num(decimos / 10); imprimir_car('.'); imprimir_car('0' + decimos % 10);
    imprimir("   "); imprimir(que); imprimir_car('\n');
}

// 64 veces la misma, sin nada en medio
#define SUELTA(que, operaciones, instruccion) do { u32 t0, t1; float r, a = 1.5f, b = 0.75f; \
        asm volatile ("csrr %0, mcycle\n .rept 64\n" instruccion "\n .endr\n csrr %1, mcycle" : "=&r"(t0), "=&r"(t1), "=&r"(r) : "r"(a), "r"(b)); \
        renglon(que, 64 * (operaciones), t1 - t0 - 1); } while (0)
#define MEDIR(que, operaciones, hacer) do { u32 t_ = leer_csr(mcycle); hacer; renglon(que, operaciones, leer_csr(mcycle) - t_); } while (0)

static __attribute__((noinline)) float punto(const float *a, const float *b) {
    float s = 0, r = 0, t = 0, u = 0;
    for (const float *f = a + N; a != f; a += 8, b += 8) {
        s += a[0] * b[0]; r += a[1] * b[1]; t += a[2] * b[2]; u += a[3] * b[3];
        s += a[4] * b[4]; r += a[5] * b[5]; t += a[6] * b[6]; u += a[7] * b[7];
    }
    return s + r + t + u;
}

static __attribute__((noinline)) void escalar_y_sumar(float k, const float *a, float *b) {
    for (const float *f = a + N; a != f; a += 8, b += 8) {
        b[0] += k * a[0]; b[1] += k * a[1]; b[2] += k * a[2]; b[3] += k * a[3];
        b[4] += k * a[4]; b[5] += k * a[5]; b[6] += k * a[6]; b[7] += k * a[7];
    }
}

static __attribute__((noinline)) void transformar(void) {        // Un vértice por la matriz: 16 multiplicaciones y 12 sumas
    float a = m[0][0], b = m[0][1], c = m[0][2], d = m[0][3], e = m[1][0], f = m[1][1], g = m[1][2], h = m[1][3];
    float i = m[2][0], j = m[2][1], k = m[2][2], l = m[2][3], n = m[3][0], o = m[3][1], p = m[3][2], q = m[3][3];
    for (u32 v = 0; v < VERTICES; v++) {
        float X = puntos[v][0], Y = puntos[v][1], Z = puntos[v][2], W = puntos[v][3];
        salida[v][0] = a * X + b * Y + c * Z + d * W;
        salida[v][1] = e * X + f * Y + g * Z + h * W;
        salida[v][2] = i * X + j * Y + k * Z + l * W;
        salida[v][3] = n * X + o * Y + p * Z + q * W;
    }
}

static __attribute__((noinline)) void normalizar(void) {         // Tres cuadrados, dos sumas, raíz, división y tres multiplicaciones
    for (u32 v = 0; v < VERTICES; v++) {
        float X = puntos[v][0], Y = puntos[v][1], Z = puntos[v][2], r = X * X + Y * Y + Z * Z;
        asm ("fsqrt.s %0, %0" : "+r"(r));
        r = 1.0f / r;
        salida[v][0] = X * r; salida[v][1] = Y * r; salida[v][2] = Z * r;
    }
}

int main(void) {
    float s = 0;
    for (u32 k = 0; k < N; k++) { x[k] = (float)(k % 7); y[k] = (float)(k % 5); s += x[k] * y[k]; }
    for (u32 v = 0; v < VERTICES; v++) { puntos[v][0] = v; puntos[v][1] = 2; puntos[v][2] = 1; puntos[v][3] = 1; }
    for (u32 k = 0; k < 4; k++) { m[k][k] = 2; m[k][3] = k + 1; }

    imprimir("MFLOP/s a "); imprimir_num(FRECUENCIA / 1000000); imprimir(" MHz\n");
    SUELTA("fadd, 64 seguidas", 1, "fadd.s %2, %3, %4");
    SUELTA("fmul", 1, "fmul.s %2, %3, %4");
    SUELTA("fmadd: el maximo", 2, "fmadd.s %2, %3, %4, %3");
    SUELTA("fdiv", 1, "fdiv.s %2, %3, %4");
    SUELTA("fsqrt", 1, "fsqrt.s %2, %3");
    float r;
    MEDIR("producto punto de 256", 2 * N + 3, r = punto(x, y));
    COMPROBAR(r == s);
    MEDIR("y = k * x + y, de 256", 2 * N, escalar_y_sumar(3, x, y));
    COMPROBAR(y[255] == 3 * x[255] + 0);
    MEDIR("128 vertices por una matriz de 4 x 4", 28 * VERTICES, transformar());
    COMPROBAR(salida[5][0] == 11 && salida[5][1] == 6 && salida[5][2] == 5 && salida[5][3] == 4);
    MEDIR("128 vectores a largo 1, con raiz y division", 10 * VERTICES, normalizar());
    COMPROBAR(salida[2][0] == salida[2][1] && salida[2][0] > 0.6666f && salida[2][0] < 0.6667f);
    imprimir("Otras cuentas: matrices y mandelbrot\n");
    return 0;
}
