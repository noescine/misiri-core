// vida: el juego de la vida de Conway con 225,280 células en HDMI1: 40 generaciones por segundo con el tablero lleno, y 60 cuando se calma.
//
// N: otro comienzo al azar     1 a 4: un cañón de planeadores, una bellota, uno que crece sin parar y cinco células
// Espacio: pausa, y luego de una en una     C: continuar     Q: terminar
//
// Una célula viva sigue viva con 2 o 3 vecinas; una muerta nace con 3. El tablero da la vuelta por los bordes. El color
// dice la edad: la que nace sale blanca y se pone amarilla, naranja y roja; por donde hubo vida queda un rastro azul.
// Cada palabra lleva 32 células y todas se calculan a la vez: sus ocho vecinas se suman con circuitos hechos de "y",
// "o" y "o exclusivo", como en un sumador. La edad también: son otros tres bits por célula. Y donde nada cambió
// alrededor, nada va a cambiar: esas palabras ni se calculan ni se dibujan.
#include "misiri.h"

enum { ANCHO = 640, ALTO = 352, PALABRAS = ANCHO / 32, CUADRO = 900379, PRUEBA = 300 };    // CUADRO: ciclos de 1/60 s

static u32 vive[ALTO][PALABRAS], edad[ALTO][PALABRAS][3];   // Si vive, y tres bits de edad: de la célula o de su rastro; 0, nunca hubo
static u32 activas[ALTO];                               // Un bit por palabra que cambió en la última generación
static u32 baja[256], alta[256];                        // De cuatro células y dos de sus bits, los colores de sus cuatro puntos
static u32 vivas, huella, generacion, azar = 382;

static inline u32 contar(u32 x) { x -= x >> 1 & 0x55555555; x = (x & 0x33333333) + (x >> 2 & 0x33333333); return ((x + (x >> 4)) & 0x0F0F0F0F) * 0x01010101 >> 24; }
static inline u32 mayoria(u32 a, u32 b, u32 c) { return (a & b) | (c & (a ^ b)); }

static inline void dibujar(u32 f, u32 w, u32 donde) {   // Las células de una palabra, de ocho en ocho, si alguna cambió
    volatile u32 *d = (volatile u32 *)(GRAFICO_IMAGEN(0) + f * GRAFICO_RENGLON) + w * 8;
    const u32 M = 0x0F0F0F0F; u32 v = vive[f][w], *e = edad[f][w];
    u32 a = (e[0] & M) | (e[1] & M) << 4, b = (e[0] >> 4 & M) | (e[1] & ~M), c = (e[2] & M) | (v & M) << 4, g = (e[2] >> 4 & M) | (v & ~M);
    for (; donde; donde >>= 8, d += 2, a >>= 8, b >>= 8, c >>= 8, g >>= 8) if (donde & 255) { d[0] = baja[a & 255] | alta[c & 255]; d[1] = baja[b & 255] | alta[g & 255]; }
}

static __attribute__((noinline)) void siguiente(void) { // La generación que sigue, en el mismo tablero
    static u32 filas[3][PALABRAS + 2], primera[PALABRAS + 2];    // Tres renglones como estaban antes, con las orillas repetidas
    #define TRAER(d, f) do { for (u32 w_ = 0; w_ < PALABRAS; w_++) d[w_ + 1] = vive[f][w_]; d[0] = d[PALABRAS]; d[PALABRAS + 1] = d[1]; } while (0)
    u32 *a = filas[0], *c = filas[1], *b = filas[2], *t, arriba = activas[ALTO - 1], aqui = activas[0], ultima = aqui;
    TRAER(a, ALTO - 1); TRAER(c, 0); TRAER(primera, 0);
    for (u32 f = 0; f < ALTO; f++) {
        u32 abajo = f == ALTO - 1 ? ultima : activas[f + 1], m = arriba | aqui | abajo, cambio = 0;
        if (f == ALTO - 1) for (u32 w = 0; w < PALABRAS + 2; w++) b[w] = primera[w]; else TRAER(b, f + 1);
        m |= m << 1 | m >> 1 | m >> (PALABRAS - 1) | m << (PALABRAS - 1);
        for (u32 w = 0; w < PALABRAS; w++) if (m >> w & 1) {
            u32 a1 = a[w + 1], v = c[w + 1], b1 = b[w + 1];
            u32 ai = a1 << 1 | a[w] >> 31, ad = a1 >> 1 | a[w + 2] << 31, ci = v << 1 | c[w] >> 31, cd = v >> 1 | c[w + 2] << 31, bi = b1 << 1 | b[w] >> 31, bd = b1 >> 1 | b[w + 2] << 31;
            u32 au = a1 ^ ai ^ ad, ad2 = mayoria(a1, ai, ad), bu = b1 ^ bi ^ bd, bd2 = mayoria(b1, bi, bd), cu = ci ^ cd, cd2 = ci & cd;       // Cada renglón: unos y doses
            u32 u = au ^ bu ^ cu, d = mayoria(au, bu, cu), x = ad2 ^ bd2, y = cd2 ^ d;
            u32 n = (x ^ y) & ~((ad2 & bd2) | (cd2 & d)) & (u | v);        // Un solo dos: son 2 o 3 vecinas
            u32 *e = edad[f][w], e0 = e[0], e1 = e[1], e2 = e[2], igual = ~(n ^ v);
            u32 s = (v | e0 | e1 | e2) & ~(e0 & e1 & e2), q0 = ((e0 ^ s) & igual) | (v & ~n), q1 = (e1 ^ (e0 & s)) & igual, q2 = (e2 ^ (e1 & e0 & s)) & igual;       // Un año más, hasta 7
            u32 otras = (q0 ^ e0) | (q1 ^ e1) | (q2 ^ e2) | (n ^ v);
            if (otras) {
                e[0] = q0; e[1] = q1; e[2] = q2; cambio |= 1u << w;
                vive[f][w] = n;
                dibujar(f, w, otras);
            }
        }
        activas[f] = cambio; arriba = aqui; aqui = abajo;
        t = a; a = c; c = b; b = t;
    }
    generacion++;
}

static void revisar(void) {                             // Cuántas viven, y un número que depende de dónde está cada una
    vivas = huella = 0;
    for (u32 *p = vive[0], k = 1; p < vive[ALTO]; p++, k += 0x9E3779B2) { vivas += contar(*p); huella = (huella ^ *p) * (k | 1); }
}

static u32 al_azar(void) { azar ^= azar << 13; azar ^= azar >> 17; azar ^= azar << 5; return azar; }
static void empezar(const char *dibujo, u32 x, u32 y) { // Un dibujo en el formato de siempre (RLE): 3o son tres vivas, b muertas y $ otro renglón. Sin él, al azar
    memset(edad, 0, sizeof edad); memset(vive, 0, sizeof vive); generacion = 0;
    if (!dibujo) for (u32 f = 0; f < ALTO; f++) for (u32 w = 0; w < PALABRAS; w++) { u32 a = al_azar(), b = al_azar(); vive[f][w] = a & (b | al_azar()); }     // 3 de cada 8
    else for (u32 n = 0, i = x; *dibujo; dibujo++) {
        if (*dibujo >= '0' && *dibujo <= '9') { n = n * 10 + *dibujo - '0'; continue; }
        if (!n) n = 1;
        if (*dibujo == '$') { y += n; i = x; n = 0; }
        for (; n; n--, i++) if (*dibujo == 'o') vive[y][i >> 5] |= 1u << (i & 31);
    }
    for (u32 f = 0; f < ALTO; f++) for (u32 w = 0; w < PALABRAS; w++) dibujar(f, w, ~0u);
    for (u32 f = 0; f < ALTO; f++) activas[f] = (1 << PALABRAS) - 1;
}

static void decir(const char *s) { while (*s) pantalla_car(*s++); }      // Solo en HDMI1
static void numero(u32 n) { char b[11]; u32 k = 10; b[10] = 0; do b[--k] = '0' + n % 10; while (n /= 10); decir(b + k); }

int main(void) {
    static const u32 COLOR[16] = { 0x000000, 0x4060E0, 0x3048B8, 0x243890, 0x1C2C70, 0x142054, 0x101840, 0x0C1230,      // El rastro
                                   0xFFFFFF, 0xFFF4A0, 0xFFDC50, 0xFFB830, 0xFF9020, 0xF86820, 0xE84828, 0xD03038 };    // Y las vivas
    static const char *const DIBUJOS[4] = { "24bo$22bobo$12b2o6b2o12b2o$11bo3bo4b2o12b2o$2o8bo5bo3b2o$2o8bo3bob2o4bobo$10bo5bo7bo$11bo3bo$12b2o", "bo$3bo$2o2b3o", "3obo$o$3b2o$b2obo$obobo", "b2o$2o$bo" };
    grafico_esperar(); video_modo(1);
    pantalla_formato(160, 1, 0, 1); pantalla_lugar(0, 704);
    for (u32 k = 0; k < 16; k++) GRAFICO_PALETA[k] = COLOR[k];
    for (u32 k = 0; k < 256; k++) for (u32 j = 0; j < 4; j++) { u32 c = (k >> j & 1) | (k >> (j + 4) & 1) << 1; baja[k] |= c << (j * 8); alta[k] |= c << (j * 8 + 2); }

    // Primero, una revisión: un planeador avanza una casilla en diagonal cada 4 generaciones, y cruza las dos orillas
    empezar("bo$2bo$3o", ANCHO - 6, ALTO - 6);
    for (u32 g = 0; g < 40; g++) siguiente();
    revisar(); COMPROBAR(vivas == 5 && vive[4][0] == 2 << 4 && vive[5][0] == 4 << 4 && vive[6][0] == 7 << 4);

    empezar(0, 0, 0);
    gpu_llenar(GPU_LUGAR(0, 0, ALTO), ANCHO, 8, 0); gpu_esperar(); grafico_ver(0, 2);
    static u32 huellas[64]; u32 pausa = 0, suma = 0, quieta = 0, medido = 0, van = 0, segundo = leer_csr(mcycle), ritmo = 0;
    for (u32 sigue = segundo;;) {
        while (UART_ESTADO & 2) {
            u32 c = UART_DATO;
            if (c == ' ') { pausa = pausa ? 2 : 1; }
            if (c == 'c') pausa = 0;
            if (c == 'q') return 0;
            if (c == 'n' || c == 'N') { empezar(0, 0, 0); quieta = 0; }
            if (c >= '1' && c <= '4') { empezar(DIBUJOS[c - '1'], ANCHO / 2 - 16, ALTO / 2 - 8); quieta = 0; }
        }
        if (pausa != 1) {
            u32 t = leer_csr(mcycle); siguiente(); suma += leer_csr(mcycle) - t; van++;
            if (pausa) pausa = 1;
        }
        if (!medido && generacion == PRUEBA) {
            medido = 1; imprimir_num(PRUEBA); imprimir(" generaciones de "); imprimir_num(ANCHO * ALTO); imprimir(" celulas. Cada una: "); imprimir_num(suma / PRUEBA);
            imprimir(" ciclos ("); imprimir_tiempo(suma / PRUEBA); imprimir("), con todo y dibujo\n");
        }
        u32 ahora = leer_csr(mcycle);
        if (ahora - segundo >= FRECUENCIA / 2) { ritmo = van * 2; van = 0; segundo += FRECUENCIA / 2; if (ahora - segundo > FRECUENCIA) segundo = ahora; }
        if (generacion % 8 == 0 || pausa) {
            revisar();
            // shortcut: dos tableros con la misma huella se toman por iguales
            for (u32 k = 0; k < 64 && !quieta && !pausa && generacion >= 512; k++) if (huellas[k] == huella) quieta = generacion;
            huellas[generacion / 8 & 63] = huella;
            DISPLAY = bcd(generacion); pantalla_cursor(0, 0);
            decir("Generacion "); numero(generacion); decir(": "); numero(vivas); decir(" vivas, "); numero(ritmo); decir(" por segundo. ");
            if (quieta) { decir("Se repite desde la "); numero(quieta); decir(". "); }
            decir("N al azar, 1 a 4 dibujos, espacio pausa, C continuar, Q terminar      ");
        }
        if (quieta && generacion - quieta > 600) { empezar(0, 0, 0); quieta = 0; }       // Diez segundos quieta: otra
        sigue += CUADRO; if ((s32)(leer_csr(mcycle) - sigue) > 0) sigue = leer_csr(mcycle); else while ((s32)(leer_csr(mcycle) - sigue) < 0) {}
    }
}
