// arbolito: un árbol de Navidad que es un circuito impreso y toca el Canon en re de Pachelbel (hacia 1680), en HDMI1 a
// 1280 x 720 y 60 Hz. Cada LED es una nota: sale del chip, corre por su pista y suena justo cuando llega al LED.
// Un canon es la misma melodía varias veces, cada una más tarde: las tres voces leen la misma tabla y solo cambia cuánto
// esperan antes de empezar. No llama a nada de misiri.c: todo lo que se ve y se oye es escribir en un registro.
// La interrupción de SONIDO toca; el programa pinta el dibujo una vez y después solo cambia sus colores, en la paleta;
// la GPU traza las pistas y mueve la nieve. Vuelve a empezar sola; q termina.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, X = 742, ESCENA = 2,            // X: el tronco. ESCENA: el dibujo sin la nieve que cae
       NOTAS = 17, TRECHOS = 5, COPOS = 150,                     // Una pista mide cinco trechos de 37 ms
       CIELO = 1, ASTRO = 17, LUNA = 20, NIEVE = 24, PLACA = 34, ORILLA, LETRA, ORO, CHIP, CHIP_LUZ, CERRO, VENTANA,
       PIEL = 42, BRANQUIA = 47, OJO = 49, BLANCO, ROJO, FAROL = 53, LED = 77, PISTA = 162, COPO = 247 };

// ---------------------------------------------------------------- La música
// Las notas, del LED de abajo a la estrella
enum { SI3, DO4, RE4, MI4, FA4, SOL4, LA4, SI4, DO5, RE5, MI5, FA5, SOL5, LA5, SI5, DO6, RE6, NADA };      // DO y FA, sostenidos
static const u8  tecla[NOTAS] = { 59, 61, 62, 64, 66, 67, 69, 71, 73, 74, 76, 78, 79, 81, 83, 85, 86 };    // La de un piano: 69 es el la de 440 Hz
static const u16 hertz[NOTAS] = { 0x247, 0x277, 0x294, 0x330, 0x370, 0x392, 0x440, 0x494, 0x554, 0x587, 0x659, 0x740, 0x784, 0x880, 0x988, 0x1109, 0x1175 };
static const u8  bajo[8] = { 50, 45, 47, 42, 43, 38, 43, 45 };   // Ocho notas que no cambian en toda la pieza: un farol cada una
static const u8  acorde[8][3] = { {57,62,66}, {57,61,64}, {54,59,62}, {54,57,61}, {55,59,62}, {54,57,62}, {55,59,62}, {57,61,64} };
static const u8  tema[][2] = {                                   // Nota y cuánto dura: 8 es un tiempo
    {FA5,8}, {MI5,8}, {RE5,8}, {DO5,8}, {SI4,8}, {LA4,8}, {SI4,8}, {DO5,8},
    {RE5,8}, {DO5,8}, {SI4,8}, {LA4,8}, {SOL4,8}, {FA4,8}, {SOL4,8}, {MI4,8},
    {RE4,4}, {FA4,4}, {LA4,4}, {SOL4,4}, {FA4,4}, {RE4,4}, {FA4,4}, {MI4,4}, {RE4,4}, {SI3,4}, {RE4,4}, {LA4,4}, {SOL4,4}, {SI4,4}, {LA4,4}, {SOL4,4},
    {FA4,4}, {RE4,4}, {MI4,4}, {DO5,4}, {RE5,4}, {FA5,4}, {LA5,4}, {LA4,4}, {SI4,4}, {SOL4,4}, {LA4,4}, {FA4,4}, {RE4,4}, {RE5,4}, {RE5,6}, {DO5,2},
    {RE5,2}, {DO5,2}, {RE5,2}, {RE4,2}, {DO4,2}, {LA4,2}, {MI4,2}, {FA4,2}, {RE4,2}, {RE5,2}, {DO5,2}, {SI4,2}, {DO5,2}, {FA5,2}, {LA5,2}, {SI5,2},
    {SOL5,2}, {FA5,2}, {MI5,2}, {SOL5,2}, {FA5,2}, {MI5,2}, {RE5,2}, {DO5,2}, {SI4,2}, {LA4,2}, {SOL4,2}, {FA4,2}, {MI4,2}, {SOL4,2}, {FA4,2}, {MI4,2},
    {RE4,2}, {MI4,2}, {FA4,2}, {SOL4,2}, {LA4,2}, {MI4,2}, {LA4,2}, {SOL4,2}, {FA4,2}, {SI4,2}, {LA4,2}, {SOL4,2}, {LA4,2}, {SOL4,2}, {FA4,2}, {MI4,2},
    {RE4,2}, {SI3,2}, {SI4,2}, {DO5,2}, {RE5,2}, {DO5,2}, {SI4,2}, {LA4,2}, {SOL4,2}, {FA4,2}, {MI4,2}, {SI4,2}, {LA4,2}, {SI4,2}, {LA4,2}, {SOL4,2},
    {FA4,4}, {FA5,4}, {MI5,8}, {NADA,4}, {RE5,4}, {FA5,8}, {SI5,8}, {LA5,8}, {SI5,8}, {DO6,8},              // Y sube hasta la estrella
    {RE6,4}, {RE5,4}, {DO5,8}, {NADA,4}, {SI4,4}, {RE5,8}, {RE5,12}, {RE5,4}, {RE5,4}, {SOL5,4}, {MI5,4}, {LA5,4},
    {LA5,2}, {FA5,1}, {SOL5,1}, {LA5,2}, {FA5,1}, {SOL5,1}, {LA5,1}, {LA4,1}, {SI4,1}, {DO5,1}, {RE5,1}, {MI5,1}, {FA5,1}, {SOL5,1},
    {FA5,2}, {RE5,1}, {MI5,1}, {FA5,2}, {FA4,1}, {SOL4,1}, {LA4,1}, {SI4,1}, {LA4,1}, {SOL4,1}, {LA4,1}, {FA4,1}, {SOL4,1}, {LA4,1},
    {SOL4,2}, {SI4,1}, {LA4,1}, {SOL4,2}, {FA4,1}, {MI4,1}, {FA4,1}, {MI4,1}, {RE4,1}, {MI4,1}, {FA4,1}, {SOL4,1}, {LA4,1}, {SI4,1},
    {SOL4,2}, {SI4,1}, {LA4,1}, {SI4,2}, {DO5,1}, {RE5,1}, {LA4,1}, {SI4,1}, {DO5,1}, {RE5,1}, {MI5,1}, {FA5,1}, {SOL5,1}, {LA5,1},
    {FA5,2}, {RE5,1}, {MI5,1}, {FA5,2}, {MI5,1}, {RE5,1}, {MI5,1}, {DO5,1}, {RE5,1}, {MI5,1}, {FA5,1}, {MI5,1}, {RE5,1}, {DO5,1},
    {RE5,2}, {SI4,1}, {DO5,1}, {RE5,2}, {RE4,1}, {MI4,1}, {FA4,1}, {SOL4,1}, {FA4,1}, {MI4,1}, {FA4,1}, {RE5,1}, {DO5,1}, {RE5,1},
    {SI4,2}, {RE5,1}, {DO5,1}, {SI4,2}, {LA4,1}, {SOL4,1}, {LA4,1}, {SOL4,1}, {FA4,1}, {SOL4,1}, {LA4,1}, {SI4,1}, {DO5,1}, {RE5,1},
    {SI4,2}, {RE5,1}, {DO5,1}, {RE5,2}, {DO5,1}, {SI4,1}, {DO5,1}, {RE5,1}, {MI5,1}, {RE5,1}, {DO5,1}, {RE5,1}, {SI4,1}, {DO5,1}, {RE5,4},
    {RE4,3}, {FA4,3}, {LA4,3}, {RE5,3}, {FA5,3}, {LA5,3}, {RE6,8} };                                         // Solo la última voz sigue hasta aquí
enum { TEMA = sizeof tema / 2, FINAL = TEMA - 7, ESPERA = 64, VUELTA = 192,       // Una vuelta del bajo: 64 lugares de la tabla, 192 pasos
       BLOQUE = 64, PASO = 28, VOCES = 16 };                     // Las muestras se calculan de 64 en 64; un paso son 28 bloques

// Quién toca: las tres voces del canon, el bajo y las dos manos del arpa; y de qué lado se oye: izquierda, derecha o en medio
enum { BAJO = 3, ARPA = 4 };
static const u8 lado[6] = { 0, 1, 2, 2, 0, 1 };
typedef struct { u32 fase, paso; s32 a, b, sube; u16 cae; u8 quien, faltan; } voz;             // a: su fuerza, 65536 veces; b: la de su brillo
static voz voces[VOCES];
static s16 seno[1024], onda[1024];
static u32 tonos[12];
static s32 mezcla[3][BLOQUE], largos[2][BLOQUE];                 // Izquierda, derecha y en medio; y lo que devuelve el cuarto
static s32 cuarto[4][1800], pasa[2][700], filtro[4];
static u32 donde[6];
static struct { u32 cual, espera; } canon[3];
static volatile u8 pista[NOTAS][TRECHOS], led[NOTAS], farol[8];  // Un bit por voz: quién va pasando por cada trecho, y quién llegó
static volatile u32 pasos;
static u8 fresca[4];

static u32 suena(const voz *v) { return v->faltan ? ~0u : (u32)v->a; }                         // La que apenas empieza cuenta como la más fuerte
static void tocar(u32 nota, s32 fuerza, u32 quien, u32 cae) {    // En la voz que menos se oiga
    voz *v = voces;
    for (voz *o = voces; o < voces + VOCES; o++) {
        if (o->quien == quien && o->cae < 700) o->cae = 700;     // Su nota anterior se apaga, como al soltar una tecla
        if (suena(o) < suena(v)) v = o;
    }
    v->paso = tonos[nota % 12] << (nota / 12 - 3); v->fase = 0; v->a = 0; v->b = fuerza << 14; v->sube = fuerza << 14; v->faltan = 4;
    v->cae = cae; v->quien = quien;
}

// Un paso: todo lo que va por las pistas avanza un trecho, y lo que sale por la otra punta suena
static void paso(void) {
    u32 t = pasos++;
    for (u32 n = 0; n < NOTAS; n++) {
        u32 llega = pista[n][TRECHOS - 1];
        for (u32 k = TRECHOS - 1; k; k--) pista[n][k] = pista[n][k - 1];
        pista[n][0] = 0;
        led[n] |= llega;
        for (u32 v = 0; v < 3; v++) if (llega >> v & 1) {
            tocar(tecla[n], 9500 - 200 * n, v, 90 + 7 * n);
            fresca[v] = 4;
            if (!v || canon[v - 1].cual >= FINAL) DISPLAY = hertz[n];                          // La voz que va adelante, en Hz: un dígito cada 4 bits
        }
    }
    if (t % 3 == 0) for (u32 v = 0; v < 3; v++) {                // Cada voz mete la nota que sigue por el chip
        if (canon[v].espera) canon[v].espera--;
        if (canon[v].espera || canon[v].cual >= (v < 2 ? FINAL : TEMA)) continue;
        u32 n = tema[canon[v].cual][0];
        canon[v].espera = tema[canon[v].cual++][1];
        if (n != NADA) pista[n][0] |= 1 << v;
    }
    if (t >= TRECHOS && t <= TRECHOS + 13 * VUELTA) {            // El bajo y el arpa no tienen pista: esperan lo que ella tarda
        t -= TRECHOS;
        u32 k = t / 24 % 8, m = t / 6 % 4;
        if (t % 24 == 0) { tocar(bajo[k], 9000, BAJO, 40); farol[k] = 1; fresca[BAJO] = 6; }
        if (t % 6 == 0 && t < 13 * VUELTA) tocar(acorde[k][m == 3 ? 1 : m], t < VUELTA ? 5000 : 2600, ARPA + (m & 1), 110);
    }
    u32 l = 0;
    for (u32 v = 0; v < 4; v++) if (fresca[v]) { fresca[v]--; l |= 1 << v; }
    LEDS = l;                                                    // Los de verdad: las tres voces y el bajo
}

static void bloque(void) {                                       // Las 64 muestras que siguen, a la cola
    static u32 van;
    if (++van == PASO) { van = 0; paso(); }
    for (u32 k = 0; k < BLOQUE; k++) mezcla[0][k] = mezcla[1][k] = mezcla[2][k] = largos[0][k] = largos[1][k] = 0;
    for (voz *v = voces; v < voces + VOCES; v++) {
        s32 a = v->a, b = v->b, da, db = -(b >> 5) >> 6, *m = mezcla[lado[v->quien]];
        if (v->faltan) { v->faltan--; da = v->sube >> 6; }       // Sube en 5 ms, para que no truene, y luego cae sola
        else { da = -(s32)((u32)a / 65536 * v->cae) >> 6; if (a < 1 << 22) { v->a = 0; continue; } }
        u32 f = v->fase, p = v->paso;
        for (u32 k = 0; k < BLOQUE; k++) {
            m[k] += (onda[f >> 22] * (a >> 16) + seno[f << 2 >> 22] * (b >> 18)) >> 15;
            f += p; a += da; b += db;
        }
        v->fase = f; v->a = a; v->b = b;
    }
    static const u16 mide[6] = { 1548, 1623, 1695, 1760, 245, 605 };                           // El eco del cuarto: cuatro vueltas que nunca coinciden
    for (u32 c = 0; c < 4; c++) {
        s32 *q = cuarto[c] + donde[c], *final = cuarto[c] + mide[c], lento = filtro[c];
        for (u32 k = 0; k < BLOQUE; k++) {
            s32 y = *q;
            lento += (y - lento) * 5 >> 3;
            *q++ = ((mezcla[0][k] + mezcla[1][k] + mezcla[2][k]) >> 2) + (lento * 222 >> 8);
            if (q == final) q = cuarto[c];
            largos[0][k] += y; largos[1][k] += c & 1 ? -y : y;
        }
        filtro[c] = lento; donde[c] = q - cuarto[c];
    }
    for (u32 c = 0; c < 2; c++) {
        s32 *q = pasa[c] + donde[4 + c], *final = pasa[c] + mide[4 + c];
        for (u32 k = 0; k < BLOQUE; k++) {
            s32 y = *q, x = largos[c][k] + (y >> 1);
            *q++ = x; largos[c][k] = y - (x >> 1);
            if (q == final) q = pasa[c];
        }
        donde[4 + c] = q - pasa[c];
    }
    for (u32 k = 0; k < BLOQUE; k++) {
        s32 e = mezcla[2][k] * 3 >> 2, i = e + mezcla[0][k] + (mezcla[1][k] >> 1) + (largos[0][k] >> 2), d = e + mezcla[1][k] + (mezcla[0][k] >> 1) + (largos[1][k] >> 2);
        i = i > 32767 ? 32767 : i < -32768 ? -32768 : i; d = d > 32767 ? 32767 : d < -32768 ? -32768 : d;
        SONIDO = SONIDO_MUESTRA(i, d);
    }
}
static void __attribute__((interrupt("machine"), aligned(4))) atender(void) { while (SONIDO >= BLOQUE) bloque(); }    // Leído, cuántas caben

static void empezar(void) {                                      // La pieza, desde el principio
    quitar_csr(mstatus, 8);
    for (u32 v = 0; v < 3; v++) { canon[v].cual = 0; canon[v].espera = ESPERA * (v + 1) + 1; }              // Lo único que distingue a una voz de otra
    pasos = 0;
    poner_csr(mstatus, 8);
}

// ---------------------------------------------------------------- El dibujo
static const s16 lugar[NOTAS][2] = {                             // Los LEDs, desde el tronco: la escala sube por el árbol como una guirnalda
    {-194, 522}, {-128, 474}, {128, 474}, {194, 522}, {148, 426}, {92, 378}, {-92, 378}, {-148, 426},
    {-100, 330}, {-60, 282}, {60, 282}, {100, 330}, {54, 236}, {24, 188}, {-24, 188}, {-54, 236}, {0, 92} };
static const s16 piso[4][4] = { {110, 262, 436, 556}, {82, 206, 340, 458}, {56, 152, 246, 362}, {0, 100, 118, 268} };         // De cada piso: medio ancho arriba y abajo, y de dónde a dónde
static const u8 trama[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };           // Entre dos colores, qué puntos llevan el que sigue
static s16 suelo[ANCHO], cerro[ANCHO];
static u8 fila[ANCHO] __attribute__((aligned(4)));

static inline float raiz(float x) { asm ("fsqrt.s %0, %0" : "+r"(x)); return x; }
static float limite(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float lejos(float x, float y) { return raiz(x * x + y * y); }
static float ola(float x) { return (float)seno[(u32)(s32)(x * 1024) & 1023] * (1 / 32000.0f); }              // x en vueltas
static float punteado(s32 x, s32 y) { return ((float)trama[(y & 3) * 4 + (x & 3)] + 0.5f) / 16; }
static u32 azar(void) { static u32 s = 20261224; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s >> 8; }
static void llena(u32 en, u32 ancho, u32 alto, u32 color) { GPU_DESTINO = en; GPU_TAMANO = ancho | alto << 16; GPU_LLENAR = color; }
static void copia(u32 de, u32 a, u32 ancho, u32 alto) { GPU_ORIGEN = de; GPU_DESTINO = a; GPU_TAMANO = ancho | alto << 16; GPU_COPIAR = 0; }

// Un renglón de la escena: el cielo, los cerros, la nieve, el árbol, el chip y los faroles
static void renglon(s32 j) {
    float y = (float)j, cielo = y * y * (13.0f / (600 * 600)) + 1.2f, puntos[4], medio[4], baja[4], sesgo[4];
    u32 pisos = 0, cuantos = 0, cerca[16];
    for (s32 k = 0; k < 4; k++) puntos[k] = punteado(k, j);
    for (u32 k = 0; k < 4; k++) {                                // Los pisos del árbol que pasan por aquí
        const s16 *p = piso[k];
        if (j < p[2] || j > p[3]) continue;
        medio[pisos] = (float)p[0] + (float)((p[1] - p[0]) * (j - p[2])) / (float)(p[3] - p[2]);
        baja[pisos] = (float)(p[3] - 15 - j); sesgo[pisos++] = 15 / (float)p[1];
    }
    for (u32 n = 0; n < 16; n++) if (j - lugar[n][1] < 46 && lugar[n][1] - j < 46) cerca[cuantos++] = n;     // Y los LEDs
    for (s32 i = 0; i < ANCHO; i++) {
        float t = puntos[i & 3], dx = (float)(i - X), ax = dx < 0 ? -dx : dx;
        u32 c;
        if (j < cerro[i]) {
            u32 a = azar() & 0xFFFF;
            c = a > 65485 ? ASTRO + (a & 1) : CIELO + (u32)(cielo + t);
            if (i > 34 && i < 394 && j < 312) {                  // La luna: un círculo menos otro, y su halo
                float mx = (float)(i - 214), my = y - 132, r = lejos(mx, my);
                if (r < 180 && (r < 70 || c < ASTRO)) { float g = 1 - r / 180; c = CIELO + (u32)(cielo + t + 5 * g * g); }
                if (r < 46) { float m = 46 - r, s = lejos(mx - 20, my + 13) - 42; if (s > 0) c = LUNA + (u32)limite((m < s ? m : s) * 2 + t, 0, 3); }
            }
            if (j < 172 && ax < 80) {                            // La estrella: cinco puntas, y su luz alrededor
                float sy = 92 - y, r = lejos(dx, sy), menor = 99;
                if (r < 38) for (u32 k = 0; k < 5; k++) {
                    float s = ola((float)k * 0.2f), q = ola((float)k * 0.2f + 0.25f), u = dx * q + sy * s, v = sy * q - dx * s;
                    u = (u < 0 ? -u : u) * 2.9f + v;
                    if (v >= 0 && u < menor) menor = u;
                }
                if (menor < 38) c = LED + 16 * 5 + (menor + 6 * t > 24);
                else if (r < 72) c = LED + 16 * 5 + 2 + (u32)limite((r - 22) * (3 / 58.0f) + t, 0, 2);
            }
        } else if (j < suelo[i]) c = CERRO;
        else {                                                   // La nieve: más clara cerca del árbol
            float clara = 1 / (1 + dx * dx * (1.0f / 62000) + (y - 600) * (y - 600) * (1.0f / 3000));
            c = NIEVE + (u32)limite(1.2f + (y - (float)suelo[i]) * 0.016f + 6.5f * clara + (float)(azar() & 255) * 0.0022f + t, 0, 9);
        }
        if (ax < 264) {                                          // El árbol: h, qué tan adentro
            float h = j > 520 && j < 576 ? 82 - ax : -1;
            for (u32 k = 0; k < pisos; k++) {
                float a = (medio[k] - ax) * 0.66f, b = baja[k] + ax * sesgo[k];
                if (b < a) a = b;
                if (a > h) h = a;
            }
            if (h > 0) c = h < 3 ? ORILLA : PLACA;
            float menor = 46, r;
            if (h >= 3) for (u32 k = 0; k < cuantos; k++) {      // El LED más cercano y la luz que da sobre la placa
                const s16 *q = lugar[cerca[k]];
                float lx = dx - (float)q[0], ly = y - (float)q[1];
                if (lx > 46 || lx < -46 || (r = lejos(lx, ly)) > menor) continue;
                menor = r;
                u32 g = r < 13 ? lejos(lx + 3, ly + 4) + 3 * t > 7 : 2 + (u32)((r - 13) * (3 / 33.0f) + t);
                if (g < 5) c = LED + cerca[k] * 5 + g;
            }
            if (ax < 100 && j > 575 && y < 642 - 5 * ola(dx * 0.0023f + 0.2f) - 2 * ola(dx * 0.009f)) c = j < 579 || ax > 97 || lejos(dx + 86, y - 590) < 4 ? CHIP_LUZ : CHIP;
        }
        if (j > 636 && i >= 18 && i < 1258) {                    // Los faroles: bolsas de papel con una vela
            s32 k = (i - 18) / 155, fx = i - 96 - k * 155, w = 17 + (j - 640) / 14;
            float u = (float)fx, a = (y - 694) / 21, b = (y - 676) / 24;
            if (fx > -w && fx < w && j > 640 + (fx & 3) && j < 696) c = FAROL + (u32)k * 3 + (u * u * (1 / 225.0f) + b * b < 0.5f + t ? 2 : 1);
            else if (t > u * u * (1 / 5476.0f) + a * a) c = FAROL + (u32)k * 3;
        }
        fila[i] = c;
    }
    volatile u32 *a = (volatile u32 *)&GRAFICO_IMAGEN(ESCENA)[j * GRAFICO_RENGLON];             // Cuatro puntos por palabra, directo a la DDR3
    for (u32 k = 0; k < ANCHO / 4; k++) a[k] = ((u32 *)fila)[k];
}

// El ajolote, hecho de óvalos, uno encima de otro. El tono de cada punto, en décimas: a, más b hacia la derecha, más c hacia abajo
typedef struct { s16 x, y, rx, ry; u8 color, tonos; s8 a, b, c; } ovalo;
static void pinta(s32 x, s32 y, ovalo o) {
    for (s32 j = -o.ry; j <= o.ry; j++) for (s32 i = -o.rx; i <= o.rx; i++) {
        s32 px = x + o.x + i, py = y + o.y + j;
        float u = (float)i / (float)o.rx, v = (float)j / (float)o.ry;
        if (u * u + v * v > 1) continue;
        u32 tono = o.color == ROJO ? (u32)(px + py) / 9 % 3 == 0 : (u32)limite(((float)o.a + (float)o.b * u + (float)o.c * v) / 10 + punteado(px, py), 0, o.tonos);
        GRAFICO_IMAGEN(ESCENA)[py * GRAFICO_RENGLON + px] = o.color + tono;
    }
}
static void ajolote(s32 x, s32 y) {                              // (x, y): entre sus pies
    static const s16 branquia[6][4] = { {-42,-118,-84,-124}, {-38,-128,-74,-150}, {-28,-136,-50,-172}, {52,-130,72,-160}, {60,-122,92,-142}, {64,-112,98,-116} };
    static const ovalo partes[] = {
        {0,-40, 40,42, PIEL,4, 18,17,-10}, {12,-34, 24,30, PIEL,4, 32,8,0}, {-16,-3, 17,9, PIEL,4, 24,0,-13}, {24,-3, 17,9, PIEL,4, 24,0,-13},      // Cuerpo, panza y pies
        {-28,-42, 9,20, ROJO,0, 0,0,0}, {5,-62, 42,14, ROJO,0, 0,0,0}, {34,-42, 9,15, PIEL,4, 30,10,0},   // La bufanda y una mano
        {12,-106, 56,41, PIEL,4, 24,16,-12}, {20,-92, 7,4, BRANQUIA + 1,0, 0,0,0}, {60,-92, 6,4, BRANQUIA + 1,0, 0,0,0},                             // Cabeza y mejillas
        {26,-110, 6,8, OJO,0, 0,0,0}, {54,-110, 6,8, OJO,0, 0,0,0}, {28,-113, 2,3, BLANCO,0, 0,0,0}, {56,-113, 2,3, BLANCO,0, 0,0,0} };
    for (s32 k = 0; k <= 12; k++) { s32 r = 19 - 5 * k / 4; pinta(x, y, (ovalo){ -26 - 13 * k / 2, -14 - (312 - 10 * k) * k / 144, r, r, PIEL, 3, 16, 4, -12 }); }
    for (u32 q = 0; q < 6; q++) for (s32 k = 0; k <= 8; k++) {
        const s16 *b = branquia[q];
        pinta(x, y, (ovalo){ b[0] + (b[2] - b[0]) * k / 8, b[1] + (b[3] - b[1]) * k / 8, 9 - k / 2, 9 - k / 2, BRANQUIA, 1, 3, 0, -15 });
    }
    for (u32 k = 0; k < sizeof partes / sizeof *partes; k++) pinta(x, y, partes[k]);
    for (s32 k = -14; k < 16; k++) GRAFICO_IMAGEN(ESCENA)[(y - 94 - (k >> 1) * (k >> 1) / 8 + (k & 1)) * GRAFICO_RENGLON + x + 41 + (k >> 1)] = OJO;    // Sonríe
}

// ---- Los colores: 256 registros. Lo que brilla es que cambian ellos, no el dibujo
static s32 luz[NOTAS][TRECHOS + 1][3], vela[8], todo[3];
static const u8 tinta[3][3] = { {255, 190, 70}, {70, 215, 255}, {255, 95, 190} };                // La primera voz, la segunda y la tercera
static void color(u32 k, s32 r, s32 g, s32 b) { GRAFICO_PALETA[k] = (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b); }
static void colores(void) {
    static u32 reloj;
    static const s16 lleva[5] = { 256, 235, 120, 62, 24 };       // Lo que le toca de la luz al LED y a lo que lo rodea
    s32 suma[3] = { 0, 0, 0 };
    reloj++;
    for (u32 n = 0; n < NOTAS; n++) {
        for (u32 k = 0; k <= TRECHOS; k++) {
            u32 van = k < TRECHOS ? pista[n][k] : led[n];
            if (k == TRECHOS) led[n] = 0;
            for (u32 q = 0; q < 3; q++) {
                s32 l = luz[n][k][q];
                l -= k < TRECHOS ? l >> 2 : (l >> 6) + (l > 0);  // La pista se apaga en un instante; el LED, en un par de segundos
                for (u32 v = 0; v < 3; v++) if (van >> v & 1 && l < tinta[v][q]) l = tinta[v][q];
                luz[n][k][q] = l;
            }
            s32 *l = luz[n][k];
            if (k < TRECHOS) color(PISTA + n * 5 + k, 44 + l[0], 138 + l[1], 85 + l[2]);
        }
        s32 *l = luz[n][TRECHOS];
        u32 e = n == 16;                                         // La estrella está sobre el cielo, no sobre la placa
        for (u32 k = 0; k < 5; k++) {
            s32 p = lleva[k], w = k ? 0 : (l[0] + l[1] + l[2]) / 4;
            if (k < 2) color(LED + n * 5 + k, (e ? 150 : 150 - 60 * k) * (300 - l[0]) / 300 + l[0] * p / 256 + w, (e ? 124 : 172 - 60 * k) * (300 - l[1]) / 300 + l[1] * p / 256 + w, (e ? 60 : 160 - 60 * k) * (300 - l[2]) / 300 + l[2] * p / 256 + w);
            else color(LED + n * 5 + k, (e ? 8 : 15) + l[0] * p / 256, (e ? 15 : 92) + l[1] * p / 256, (e ? 38 : 54) + l[2] * p / 256);
        }
        for (u32 q = 0; q < 3; q++) suma[q] += l[q];
    }
    for (u32 q = 0; q < 3; q++) todo[q] += (suma[q] / 7 - todo[q]) / 4;
    for (u32 k = 0; k < 8; k++) {                                // Las velas tiemblan
        vela[k] -= vela[k] >> 7;
        if (farol[k]) { farol[k] = 0; vela[k] = 4096; }
        s32 l = 110 + (vela[k] >> 5) + (s32)(azar() & 15);
        color(FAROL + k * 3, 74 + l * 160 / 256, 88 + l * 72 / 256, 124 - l * 60 / 256);
        color(FAROL + k * 3 + 1, 96 + l * 150 / 256, 70 + l * 90 / 256, 56 + l * 10 / 256);
        color(FAROL + k * 3 + 2, 120 + l * 135 / 256, 84 + l * 150 / 256, 58 + l * 72 / 256);
    }
    for (s32 k = 0; k < 10; k++) color(NIEVE + k, 34 + k * 15 + todo[0] * k * k / 150, 50 + k * 16 + todo[1] * k * k / 150, 92 + k * 15 + todo[2] * k * k / 150);
    for (s32 k = 0; k < 5; k++) color(PIEL + k, 118 + k * 33 + todo[0] * k / 12, 62 + k * 34 + todo[1] * k / 12, 98 + k * 31 + todo[2] * k / 12);
    for (u32 k = 0; k < 2; k++) { s32 b = 150 + seno[(reloj * 5 + k * 512) & 1023] / 340; color(ASTRO + k, b, b, b + 20); }
}
static void degradado(u32 desde, u32 n, u32 a, u32 b) {
    for (u32 k = 0; k < n; k++) {
        u32 c = 0;
        for (u32 s = 0; s < 24; s += 8) c |= (((a >> s & 255) * (n - 1 - k) + (b >> s & 255) * k) / (n - 1)) << s;
        GRAFICO_PALETA[desde + k] = c;
    }
}

static u32 cuadro(u32 pagina) {                                  // Espera al que sigue y le pone sus colores. Da la tecla, si hay
    static u32 ultimo;
    while (GPU_ESTADO & 1) {}
    GRAFICO_PAGINA = pagina;
    if (GRAFICO_PAGINA == pagina) while (leer_csr(mcycle) - ultimo < FRECUENCIA / 60) {}         // Sigue siendo la misma: no hay a quién esperar
    while (GRAFICO_PAGINA != pagina) {}
    ultimo = leer_csr(mcycle);
    colores();
    return UART_ESTADO & 2 ? UART_DATO & 0xFF : 0;
}

// ---- Las pistas: del chip hacia arriba, 45 grados hacia afuera y derecho hasta su LED, sin que se crucen
static void trazar(u32 n) {
    s32 de = lugar[n][0] < 0 ? -1 : 1, afuera = lugar[n][0] * de, y = lugar[n][1], r = n < 16 ? (n >> 2) : 4, orilla = n % 4 == 0 || n % 4 == 3;
    s32 x0 = n == 16 ? 0 : 9 * (8 - 2 * r - !orilla), sube = n == 16 ? 122 : orilla ? y - 22 : y, dobla = n == 16 ? 0 : orilla ? 16 : 12;
    s32 llega = n == 16 ? 0 : afuera - (orilla ? 9 : 12), cae = n < 16 && orilla ? 13 : 0;
    s32 punto[5][2] = { {x0, 572}, {x0, sube + dobla}, {x0 + dobla, sube}, {llega - cae, sube}, {llega, sube + cae} };
    if (n == 14 || n == 13) { punto[2][0] = punto[3][0] = punto[4][0] = 21; punto[2][1] = punto[3][1] = punto[4][1] = 198; punto[1][1] = 210; }
    llena(GPU_LUGAR(ESCENA, X + x0 * de - 3, 560), 6, 16, ORO);  // Su contacto
    for (u32 vez = 0, largo = 0, va = 0; vez < 2; vez++) {       // Primero se mide, luego se pinta
        s32 x = punto[0][0], j = punto[0][1];
        for (u32 k = 1; k < 5; k++) while (x != punto[k][0] || j != punto[k][1]) {
            s32 ex = (punto[k][0] > x) - (punto[k][0] < x), ey = (punto[k][1] > j) - (punto[k][1] < j);
            x += ex; j += ey;
            if (!vez) { largo++; continue; }
            u32 g = ex && ey ? 3 : 4;
            llena(GPU_LUGAR(ESCENA, X + x * de - 2, j - 2), g, g, PISTA + n * 5 + va * 5 / largo);
            if (++va % 64 == 0) cuadro(ESCENA);                  // Se ve cómo crece
        }
    }
    led[n] |= 1 << n % 3;                                        // Ya está conectado: prende
}
static void letrero(u32 n) {                                     // El nombre de la nota, como se imprime en una placa: 5 x 7, un byte por columna
    static const u8 forma[11][5] = { {0x46,0x49,0x49,0x49,0x31}, {0,0x41,0x7F,0x41,0}, {0x7F,0x41,0x41,0x22,0x1C}, {0x3E,0x41,0x41,0x41,0x3E}, {0x14,0x7F,0x14,0x7F,0x14},
        {0x7F,0x09,0x19,0x29,0x46}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x02,0x0C,0x02,0x7F}, {0x7F,0x09,0x09,0x09,0x01}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x40,0x40,0x40,0x40} };
    static const s8 dice[7][3] = { {0,1,-1}, {2,3,4}, {5,6,-1}, {7,1,-1}, {8,9,4}, {0,3,10}, {10,9,-1} };                     // SI DO# RE MI FA# SOL LA
    const s8 *d = dice[n % 7];
    u32 ancho = d[2] < 0 ? 11 : 17, x = X + lugar[n][0] - ancho / 2, y = lugar[n][1] + 16;
    for (u32 k = 0; k < 3 && d[k] >= 0; k++) for (u32 i = 0; i < 5; i++) for (u32 j = 0; j < 7; j++)
        if (forma[(u32)d[k]][i] >> j & 1) llena(GPU_LUGAR(ESCENA, x + k * 6 + i, y + j), 1, 1, LETRA);
}

// ---- La nieve que cae: cada imagen borra los copos que ella misma puso
static struct { float x, y, baja; u32 gira; } copo[COPOS];
static u32 antes[2][COPOS];
static void nevar(u32 pag) {
    for (u32 k = 0; k < COPOS; k++) if (antes[pag][k]) copia(GPU_LUGAR(ESCENA, 0, 0) + antes[pag][k], GPU_LUGAR(pag, 0, 0) + antes[pag][k], 4, 4);
    for (u32 k = 0; k < COPOS; k++) {
        copo[k].y += copo[k].baja; copo[k].gira += 3;
        if (copo[k].y > ALTO - 6) { copo[k].y = 0; copo[k].x = (float)(8 + azar() % (ANCHO - 16)); }
        u32 a = GPU_LUGAR(0, (u32)(copo[k].x + 7 * ola((float)copo[k].gira * (1 / 1024.0f))), (u32)copo[k].y), en = GPU_LUGAR(pag, 0, 0) + a;
        antes[pag][k] = a;
        if (k & 3) llena(en, 2, 2, COPO); else { llena(en + 1, 2, 4, COPO); llena(en + 2048, 4, 2, COPO); }
    }
}

int main(void) {
    float x = 32000, y = 0, f = 65.40639f / 4 * (4294967296.0f / 48000.0f);
    for (u32 k = 0; k < 1024; k++) { seno[k] = (s16)y; float z = x * 0.99998118f - y * 0.00613588f; y = x * 0.00613588f + y * 0.99998118f; x = z; }
    for (u32 k = 0; k < 1024; k++) onda[k] = (s16)((seno[k] * 200 + seno[k * 2 & 1023] * 44 + seno[k * 3 & 1023] * 20 + seno[k * 5 & 1023] * 6) >> 8);
    for (u32 k = 0; k < 12; k++, f *= 1.0594631f) tonos[k] = (u32)(f * 2);
    for (u32 i = 0; i < ANCHO; i++) {
        float u = (float)i / ANCHO;
        suelo[i] = (s16)(590 + 9 * ola(u * 1.3f + 0.1f) + 4 * ola(u * 3.1f)); cerro[i] = (s16)(548 - 26 * ola(u * 0.9f + 0.62f) - 12 * ola(u * 2.3f + 0.3f));
    }
    for (u32 k = 0; k < COPOS; k++) { copo[k].x = (float)(8 + azar() % (ANCHO - 16)); copo[k].y = (float)(azar() % (ALTO - 8)); copo[k].baja = 0.5f + (float)(azar() & 255) / 256; copo[k].gira = azar(); }

    VIDEO_MODO = 1;                                              // 1280 x 720 a 60 Hz
    while (VIDEO_MODO != 1) {}
    while (!(GRAFICO_ESCALA >> 8 & 1)) {}                        // La DDR3 tarda unos milisegundos en despertar
    PANTALLA_FORMATO = 6 | 1 << 8 | 1 << 16;                     // Una terminal de seis letras: lo que dice el chip
    PANTALLA_LUGAR = (X - 48) | 594 << 16;
    llena(GPU_LUGAR(ESCENA, 0, 0), ANCHO, ALTO, 0);
    while (GPU_ESTADO & 1) {}
    degradado(CIELO, 16, 0x050A20, 0x24457C); degradado(LUNA, 4, 0x3A4668, 0xFFF6D8);
    GRAFICO_PALETA[0] = 0; GRAFICO_PALETA[PLACA] = 0x0F5C36; GRAFICO_PALETA[ORILLA] = 0xC8A24C; GRAFICO_PALETA[LETRA] = 0xE4F0E6; GRAFICO_PALETA[ORO] = 0xE0B24A;
    GRAFICO_PALETA[CHIP] = 0x15191E; GRAFICO_PALETA[CHIP_LUZ] = 0x46525C; GRAFICO_PALETA[CERRO] = 0x0C1836; GRAFICO_PALETA[VENTANA] = 0xFFC860;
    GRAFICO_PALETA[BRANQUIA] = 0xB03C74; GRAFICO_PALETA[BRANQUIA + 1] = 0xF0709C; GRAFICO_PALETA[OJO] = 0x1C1018; GRAFICO_PALETA[BLANCO] = 0xFFFFFF;
    GRAFICO_PALETA[ROJO] = 0xB4202C; GRAFICO_PALETA[ROJO + 1] = 0xF4E8E0; GRAFICO_PALETA[COPO] = 0xDCE8FF;
    GRAFICO_PAGINA = ESCENA;
    GRAFICO_ESCALA = 1;

    empezar();
    escribir_csr(mtvec, (u32)atender);
    escribir_csr(mie, 1 << 20);                                  // La interrupción 4 es la de SONIDO
    GPIO_FUNCION = 0xC;                                          // También por A2 y A3
    SONIDO = 0;                                                  // Con la primera muestra empieza a pedir
    for (s32 j = 0; j < ALTO; j++) { renglon(j); if (j % 8 == 7 && cuadro(ESCENA) == 'q') return 0; }
    ajolote(352, 630);
    for (const char *s = "MISIRI"; *s; s++) { while (PANTALLA & 1) {} PANTALLA = *s; }
    for (u32 k = 0; k < 14; k++) llena(GPU_LUGAR(ESCENA, 900 + azar() % 330, 556 + azar() % 16), 2, 3, VENTANA);              // Un pueblo, lejos
    for (u32 n = 0; n < NOTAS; n++) { trazar(n); if (n < 16) letrero(n); if (cuadro(ESCENA) == 'q') return 0; }
    copia(GPU_LUGAR(ESCENA, 0, 0), GPU_LUGAR(0, 0, 0), ANCHO, ALTO); copia(GPU_LUGAR(ESCENA, 0, 0), GPU_LUGAR(1, 0, 0), ANCHO, ALTO);
    for (u32 pag = 0; ; pag ^= 1) {
        nevar(pag);
        if (cuadro(pag) == 'q') return 0;
        if (pasos > 14 * VUELTA) {                               // Se acabó: destellos callados y, al medio minuto, otra vez
            if (azar() % 16 == 0) led[azar() % NOTAS] |= 1 << azar() % 3;
            if (pasos > 14 * VUELTA + 800) empezar();
        }
    }
}
