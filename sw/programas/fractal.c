// fractal: un explorador del conjunto de Mandelbrot a color, en 1920 x 1080 puntos.
//
// W A S D o flechas: moverse     E o +: acercarse     R o -: alejarse     1 a 6: lugares     C: que los colores corran o no     Q: terminar
//
// Cada punto es una cuenta que se repite hasta que se escapa, z = z * z + c, en punto fijo: 4 bits enteros y 28 de
// fracción. mulh da la mitad de arriba del producto en 1 ciclo, así que una vuelta cuesta 10 (con float, 20).
// Se dibuja en cinco pasadas: primero cuadros de 16 x 16 puntos, que llena gpu, y luego de 8, 4, 2 y 1. Cada pasada
// calcula solo lo que falta, y una tecla la interrumpe: así se responde pronto aunque la imagen completa tarde.
#include "misiri.h"

enum { ANCHO = 1920, ALTO = 1080, UNO = 1 << 28, LADO = ANCHO / 4 };
static u32 negro[ALTO / 4 + 1][LADO / 32 + 1];       // De cada 4 x 4 puntos, si el primero es del conjunto: un bit

static u32 tono(u32 k) {                             // Una vuelta de colores: negro, azul, cian, blanco, amarillo, rojo y de vuelta
    static const u32 PASOS[] = { 0x000010, 0x1030C0, 0x20C0F0, 0xF0F0F0, 0xF0D020, 0xD03010, 0x400010, 0x000010 };
    u32 t = k * 7, i = t / 255, f = t % 255, c = 0;
    for (u32 s = 0; s < 24; s += 8) c |= ((PASOS[i] >> s & 255) * (255 - f) + (PASOS[i + 1] >> s & 255) * f) / 255 << s;
    return c;
}
static void colores(u32 corre) { for (u32 k = 0; k < 255; k++) GRAFICO_PALETA[1 + k] = tono((k + corre) % 255); }

static inline s32 alto(s32 a, s32 b) { return (s64)a * b >> 32; }
static u32 total;
static inline u32 dentro(s32 cr, s32 ci) {           // En el cardioide o en el círculo grande nunca se escapa
    float x = (float)cr * (1.0f / UNO), y = (float)ci * (1.0f / UNO), y2 = y * y, q = (x - 0.25f) * (x - 0.25f) + y2;
    return q * (q + x - 0.25f) <= 0.25f * y2 || (x + 1) * (x + 1) + y2 <= 0.0625f;
}
// El color de un punto: cuántas vueltas da antes de escaparse, o negro si no se escapa en max
static inline u32 color(s32 cr, s32 ci, u32 max) {
    s32 zr = cr, zi = ci, ar = cr, ai = ci; u32 k = 0, otra = 32;
    for (;;) {
        #define VUELTA(j) { s32 a = alto(zr, zr), b = alto(zi, zi); if (a + b > 4 << 24) { k += j; break; } zi = (alto(zr, zi) << 5) + ci; zr = ((a - b) << 4) + cr; }
        VUELTA(0) VUELTA(1) VUELTA(2) VUELTA(3) VUELTA(4) VUELTA(5) VUELTA(6) VUELTA(7)
        VUELTA(8) VUELTA(9) VUELTA(10) VUELTA(11) VUELTA(12) VUELTA(13) VUELTA(14) VUELTA(15)
        if ((k == 0 && dentro(cr, ci)) || (k += 16) >= max || (zr == ar && zi == ai)) return 0;      // Si vuelve a un z de antes, se va a repetir siempre
        if (k == otra) { otra *= 2; ar = zr; ai = zi; }
    }
    total += k;
    return 1 + k % 255;
}

// Una pasada, con cuadros de s x s. 0 si llegó una tecla
static u32 pasada(s32 x0, s32 y0, s32 paso, u32 max, u32 s) {
    u32 mitad = y0 == -paso * (ALTO / 2);            // Arriba y abajo son iguales: basta calcular la mitad y ponerla dos veces
    for (u32 y = 0; y < (mitad ? ALTO / 2 + 1 : ALTO); y += s) {
        if (UART_ESTADO & 2) return 0;
        u32 faltan = s == 16 || y & s, otro = mitad && y > 0 && y < ALTO / 2 ? ALTO - y : 0;     // Si no, la mitad de este renglón ya está
        s32 ci = y0 + (s32)y * paso;
        volatile u8 *aqui = GRAFICO_IMAGEN(0) + y * GRAFICO_RENGLON, *alla = GRAFICO_IMAGEN(0) + otro * GRAFICO_RENGLON;
        // shortcut: si las cuatro esquinas de un cuadro de 4 x 4 son del conjunto, se toma entero como negro; un hilo más delgado se pierde
        u32 todo[LADO / 32 + 1] = { 0 }, *a = negro[y >> 2], *b = negro[(y >> 2) + 1];
        if (s < 4) for (u32 i = 0; i < LADO / 32; i++) todo[i] = a[i] & b[i] & (a[i] >> 1 | a[i + 1] << 31) & (b[i] >> 1 | b[i + 1] << 31);
        for (u32 x = faltan ? 0 : s, da = faltan ? s : 2 * s; x < ANCHO; x += da) {
            u32 i = x >> 2, bit = 1u << (i & 31), c = todo[i >> 5] & bit ? 0 : color(x0 + (s32)x * paso, ci, max);
            if (s >= 4) { if (c) a[i >> 5] &= ~bit; else a[i >> 5] |= bit; }
            if (s > 1) {
                gpu_llenar(GPU_LUGAR(0, x, y), s, y + s > ALTO ? ALTO - y : s, c);
                if (otro) gpu_llenar(GPU_LUGAR(0, x, otro + 1 - s), s, s, c);
            } else { aqui[x] = c; if (otro) alla[x] = c; }
        }
    }
    gpu_esperar();
    return 1;
}

static void decimal(float x) {                       // Con cinco decimales
    if (x < 0) { imprimir_car('-'); x = -x; }
    u32 n = (u32)(x * 100000 + 0.5f);
    imprimir_num(n / 100000); imprimir_car('.');
    for (u32 p = 10000; p; p /= 10) imprimir_car('0' + n / p % 10);
}

int main(void) {
    static const float LUGARES[6][3] = { { -0.6f, 0, 1 }, { -0.7453f, 0.1127f, 128 }, { 0.2850f, 0.0110f, 64 }, { -1.7687f, 0.0017f, 256 }, { -0.1591f, 1.0338f, 64 }, { -0.7269f, 0.1889f, 512 } };
    grafico_esperar();
    pantalla_formato(120, 2, 1, 1); pantalla_lugar(0, ALTO - 64);           // Abajo, opaca: 2 renglones de letras de 16 x 32
    GRAFICO_PALETA[0] = 0; colores(0);
    gpu_llenar(GPU_LUGAR(0, 0, 0), ANCHO, ALTO, 0); gpu_esperar();
    grafico_ver(0, 1);

    s32 cx = -0.6f * UNO, cy = 0, paso = 3.2f / ANCHO * UNO; u32 corre = 1, fase = 0, escape = 0, cerca = 0;
    for (;;) {
        // Lo que se ve, desde el principio y hasta que llegue una tecla
        u32 max = 256 + 64 * cerca, s = 16, inicio = leer_csr(mcycle); total = 0;
        for (u32 k = 0; k <= ALTO / 4; k++) for (u32 i = 0; i <= LADO / 32; i++) negro[k][i] = 0;
        imprimir("\fMandelbrot 1920x1080 en "); decimal((float)cx / UNO); imprimir(", "); decimal((float)-cy / UNO); imprimir(", de cerca x"); imprimir_num(1 << cerca); imprimir(", hasta "); imprimir_num(max); imprimir(" vueltas\n");
        while (s && pasada(cx - paso * (ANCHO / 2), cy - paso * (ALTO / 2), paso, max, s)) s >>= 1;
        if (!s) {
            u32 t = leer_csr(mcycle) - inicio;
            imprimir("Dibujo: "); imprimir_num(t); imprimir(" ciclos ("); imprimir_tiempo(t); imprimir("), "); imprimir_num(total); imprimir(" vueltas. WASD mover, E y R acercar y alejar, 1 a 6 lugares, C colores, Q terminar");
            DISPLAY = bcd(t / (FRECUENCIA / 1000));  // Milisegundos
        }
        while (!(UART_ESTADO & 2)) if (corre && !s) { u32 t = leer_csr(mcycle); colores(++fase % 255); while (leer_csr(mcycle) - t < FRECUENCIA / 30) {} }
        while (UART_ESTADO & 2) {
            u32 c = UART_DATO;
            if (escape == 1) { escape = c == '[' ? 2 : 0; continue; }
            if (escape == 2) { escape = 0; c = c == 'A' ? 'w' : c == 'B' ? 's' : c == 'C' ? 'd' : 'a'; }
            if (c == 27) { escape = 1; continue; }
            if (c >= 'A' && c <= 'Z') c += 32;
            if (c == 'w') cy -= paso * (ALTO / 8);
            if (c == 's') cy += paso * (ALTO / 8);
            if (c == 'a') cx -= paso * (ANCHO / 8);
            if (c == 'd') cx += paso * (ANCHO / 8);
            if ((c == 'e' || c == '+') && cerca < 12) { cerca++; paso >>= 1; }
            if ((c == 'r' || c == '-') && cerca) { cerca--; paso <<= 1; }
            if (c == 'c') corre ^= 1;
            if (c == 'q') return 0;
            if (c >= '1' && c <= '6') {
                const float *l = LUGARES[c - '1'];
                cx = l[0] * UNO; cy = -l[1] * UNO; paso = 3.2f / ANCHO * UNO; cerca = 0;
                for (u32 n = l[2]; n > 1; n >>= 1) { cerca++; paso >>= 1; }
            }
            if (cx > 2 * UNO - 1) cx = 2 * UNO - 1;
            if (cx < -5 * (UNO / 2)) cx = -5 * (UNO / 2);
            if (cy > 3 * (UNO / 2)) cy = 3 * (UNO / 2);
            if (cy < -3 * (UNO / 2)) cy = -3 * (UNO / 2);
        }
    }
}
