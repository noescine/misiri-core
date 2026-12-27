// flappy: el pajaro entre tubos, a 1280x720 y 60 cuadros por segundo. Para MISIRI (60 MHz y GPU)
// Espacio, W o flecha arriba: volar     P: piloto automatico (asi empieza)     R: reiniciar     M: con o sin musica
//
// Todo se pinta en cada cuadro: el cielo con franjas, cinco capas que se mueven a distinta velocidad (nubes, dos cordilleras, la
// ciudad y los arbustos), copiadas de una tira de 1280 puntos que se calcula al empezar, y los tubos y el piso con texturas. El dia
// dura minuto y medio: solo cambia la paleta.
#pragma GCC optimize("Os")
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, SUELO_Y = 624, PASTO = 18, PAJARO_X = 280, PAJARO = 48, TUBO_W = 80, TAPA = 28, SEPARA = 348, VEL = 4, MAX_TUBOS = 5 };
enum { DIBUJOS = 3, TIRAS = 4 };                           // Paginas de la DDR3: el pajaro, los tubos, las nubes y las letras; y las capas del fondo
enum { ST_JUGANDO, ST_MUERTO };
enum { C_NEGRO = 1, C_BLANCO, C_ASTRO, C_NUBE = 8, C_LEJOS = 16, C_CERCA = 24, C_CIUDAD = 32, C_VENTANA = 38, C_ARBUSTO = 40, C_TUBO = 48, C_PASTO = 64, C_TIERRA = 72, C_PAJARO = 80, C_ALA = 88, C_PICO = 92, C_LETRAS = 96, C_CIELO = 128 };
static const s16 CAPA[4][4] = {                        // Renglon en la tira, alto, donde va en la pantalla, y velocidad en 1/16 de punto por cuadro
    { 0, 52, 452, 3 }, { 64, 50, 490, 7 }, { 128, 104, 498, 16 }, { 232, 44, 580, 40 },
};
static const u32 HORAS[4][4] = {                           // Dia, atardecer, noche y amanecer: arriba, en medio, el horizonte y la luz
    { 0x2E86E8, 0x72D6F6, 0xCAF4FA, 0xFFFFFF }, { 0x3A3C90, 0xF07860, 0xFFD890, 0xFFC8A0 }, { 0x060A24, 0x122050, 0x2C4478, 0x7080B8 }, { 0x3868B8, 0xF0A8B8, 0xFFE8C0, 0xFFE0D8 },
};
static const struct { u8 donde, cuantos, neblina; u32 oscuro, claro; } COLORES[] = {       // neblina, de 0 a 255: cuanto se pierde en el horizonte
    { C_NUBE, 8, 60, 0xB8CCE8, 0xFFFFFF }, { C_LEJOS, 8, 150, 0x3C6890, 0xD8ECF8 }, { C_CERCA, 8, 90, 0x2C6078, 0x78B8B0 }, { C_CIUDAD, 6, 56, 0x38506C, 0x9CC0D8 }, { C_ARBUSTO, 8, 14, 0x145030, 0x88E468 },
    { C_TUBO, 16, 0, 0x184C10, 0xD8FF98 }, { C_PASTO, 8, 0, 0x2C7018, 0xB8FC70 }, { C_TIERRA, 8, 0, 0x907040, 0xF0E0A8 }, { C_PAJARO, 8, 0, 0xB86000, 0xFFF898 }, { C_ALA, 4, 0, 0xB0BCC8, 0xFFFFFF }, { C_PICO, 4, 0, 0xB02810, 0xFFA850 },
};
static const u8 LETRAS[59][5] = {                          // De ' ' a 'Z', por columnas; el bit 0 es el de arriba
    { 0, 0, 0, 0, 0 }, { 0, 0, 0x5F, 0, 0 }, { 0, 7, 0, 7, 0 }, { 0x14, 0x7F, 0x14, 0x7F, 0x14 }, { 0x24, 0x2A, 0x7F, 0x2A, 0x12 }, { 0x23, 0x13, 8, 0x64, 0x62 }, { 0x36, 0x49, 0x56, 0x20, 0x50 }, { 0, 8, 7, 3, 0 },
    { 0, 0x1C, 0x22, 0x41, 0 }, { 0, 0x41, 0x22, 0x1C, 0 }, { 0x2A, 0x1C, 0x7F, 0x1C, 0x2A }, { 8, 8, 0x3E, 8, 8 }, { 0, 0x40, 0x30, 0, 0 }, { 8, 8, 8, 8, 8 }, { 0, 0, 0x60, 0x60, 0 }, { 0x20, 0x10, 8, 4, 2 },
    { 0x3E, 0x51, 0x49, 0x45, 0x3E }, { 0, 0x42, 0x7F, 0x40, 0 }, { 0x72, 0x49, 0x49, 0x49, 0x46 }, { 0x21, 0x41, 0x49, 0x4D, 0x33 }, { 0x18, 0x14, 0x12, 0x7F, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 }, { 0x3C, 0x4A, 0x49, 0x49, 0x31 }, { 0x41, 0x21, 0x11, 9, 7 },
    { 0x36, 0x49, 0x49, 0x49, 0x36 }, { 0x46, 0x49, 0x49, 0x29, 0x1E }, { 0, 0, 0x14, 0, 0 }, { 0, 0x40, 0x34, 0, 0 }, { 0, 8, 0x14, 0x22, 0x41 }, { 0x14, 0x14, 0x14, 0x14, 0x14 }, { 0, 0x41, 0x22, 0x14, 8 }, { 2, 1, 0x59, 9, 6 },
    { 0x3E, 0x41, 0x5D, 0x59, 0x4E }, { 0x7C, 0x12, 0x11, 0x12, 0x7C }, { 0x7F, 0x49, 0x49, 0x49, 0x36 }, { 0x3E, 0x41, 0x41, 0x41, 0x22 }, { 0x7F, 0x41, 0x41, 0x41, 0x3E }, { 0x7F, 0x49, 0x49, 0x49, 0x41 }, { 0x7F, 9, 9, 9, 1 }, { 0x3E, 0x41, 0x41, 0x51, 0x73 },
    { 0x7F, 8, 8, 8, 0x7F }, { 0, 0x41, 0x7F, 0x41, 0 }, { 0x20, 0x40, 0x41, 0x3F, 1 }, { 0x7F, 8, 0x14, 0x22, 0x41 }, { 0x7F, 0x40, 0x40, 0x40, 0x40 }, { 0x7F, 2, 0x1C, 2, 0x7F }, { 0x7F, 4, 8, 0x10, 0x7F }, { 0x3E, 0x41, 0x41, 0x41, 0x3E },
    { 0x7F, 9, 9, 9, 6 }, { 0x3E, 0x41, 0x51, 0x21, 0x5E }, { 0x7F, 9, 0x19, 0x29, 0x46 }, { 0x26, 0x49, 0x49, 0x49, 0x32 }, { 3, 1, 0x7F, 1, 3 }, { 0x3F, 0x40, 0x40, 0x40, 0x3F }, { 0x1F, 0x20, 0x40, 0x20, 0x1F }, { 0x3F, 0x40, 0x38, 0x40, 0x3F },
    { 0x63, 0x14, 8, 0x14, 0x63 }, { 3, 4, 0x78, 4, 3 }, { 0x61, 0x59, 0x49, 0x4D, 0x43 },
};


typedef struct { s32 x, gap_y, alto; float base; u8 contado; } Tubo;
static Tubo tubos[MAX_TUBOS];
static float ave_y, ave_vy, ave_giro, sacude; static u32 puntos, record, cuadro, rng, avance, pausa_t, pag, late, destello;
static u8 estado, modo_auto = 1, vuela, aletea, espera = 1, puntos_[1280] __attribute__((aligned(4)));
enum { MAX_PLUMAS = 60 };
static struct { float x, y, vx, vy; u8 color, vida, lado; } plumas[MAX_PLUMAS]; static u32 n_pluma;

static u32 rand_u32(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static float azar(void) { return (float)(s32)(rand_u32() & 0xFFFF) * (1 / 65536.0f); }
static float seno(float a) {
    a *= 0.15915494f; a -= (float)(s32)(a < 0 ? a - 0.5f : a + 0.5f);
    float y = a * (8.0f - 16.0f * __builtin_fabsf(a));
    return y * (0.775f + 0.225f * __builtin_fabsf(y));
}
static float entre(float x, float a, float b) { return __builtin_fminf(__builtin_fmaxf(x, a), b); }
static u32 mezcla(u32 a, u32 b, float t) {
    u32 r = 0, f = (u32)(t * 256);
    for (u32 s = 0; s < 24; s += 8) r |= ((a >> s & 255) * (256 - f) + (b >> s & 255) * f) >> 8 << s;
    return r;
}
static u32 porluz(u32 c, u32 luz) { u32 r = 0; for (u32 s = 0; s < 24; s += 8) r |= (c >> s & 255) * (luz >> s & 255) / 255 << s; return r; }

// ---- La hora: un color de cada momento del dia, y de ahi salen todos
static float noche;
static void colorear(void) {
    float t = (float)(cuadro % 5400) / 1350.0f; u32 a = (u32)t, b = (a + 1) & 3, h[4]; t = entre((t - (float)a) * 2.2f - 0.9f, 0, 1);     // Casi todo el rato es la misma hora, y luego cambia
    for (u32 k = 0; k < 4; k++) h[k] = mezcla(HORAS[a][k], HORAS[b][k], t);
    noche = a == 2 ? 1 - t : b == 2 ? t : 0;
    u32 blanco = destello ? destello-- : 0;
    for (u32 k = 0; k < 64; k++) { u32 c = k < 38 ? mezcla(h[0], h[1], k / 38.0f) : mezcla(h[1], h[2], (k - 38) / 25.0f); GRAFICO_PALETA[C_CIELO + k] = blanco ? mezcla(c, 0xFFFFFF, blanco / 8.0f) : c; }
    u32 cerca = mezcla(h[3], 0xFFFFFF, 0.55f);              // A lo que esta enfrente le cambia menos la luz
    for (u32 g = 0; g < sizeof COLORES / sizeof *COLORES; g++) for (u32 k = 0; k < COLORES[g].cuantos; k++)
        GRAFICO_PALETA[COLORES[g].donde + k] = mezcla(porluz(mezcla(COLORES[g].oscuro, COLORES[g].claro, (float)k / (COLORES[g].cuantos - 1)), COLORES[g].neblina ? h[3] : cerca), h[2], COLORES[g].neblina / 256.0f);
    GRAFICO_PALETA[C_VENTANA] = mezcla(porluz(0x7894B0, h[3]), h[2], 0.2f); GRAFICO_PALETA[C_VENTANA + 1] = mezcla(mezcla(0xA0C8E0, h[2], 0.3f), 0xFFE070, noche);     // De noche se prenden
    GRAFICO_PALETA[C_ASTRO] = mezcla(0xFFF8C0, 0xE8F0FF, noche);
}

// ---- Los dibujos: se calculan una vez
static u32 tono(u32 base, u32 n, float t) { return base + (u32)entre(t * n + azar() * 0.6f, 0, n - 0.01f); }
static float sierra(float x, u32 k) {                      // Una cordillera que da la vuelta cada 1280 puntos, de 0 a 1
    static const u8 F[2][4] = { { 3, 7, 13, 29 }, { 4, 9, 17, 37 } }; float a = x * (6.2831853f / 1280), h = 0.5f;
    for (u32 i = 0; i < 4; i++) { float s = seno(a * F[k][i] + i * 2.1f + k); h += (0.5f - __builtin_fabsf(s)) * (i == 0 ? 0.55f : i == 1 ? 0.35f : i == 2 ? 0.16f : 0.07f); }
    return entre(h, 0, 1);
}
static void renglon_en(u32 lugar, u32 n) { volatile u32 *p = (volatile u32 *)(0x28000000 + lugar); const u32 *q = (const u32 *)puntos_; for (u32 k = 0; k < n / 4; k++) p[k] = q[k]; }
static void pintar_capas(void) {
    static float alto[1284];
    for (u32 k = 0; k < 2; k++) {
        for (u32 x = 0; x < 1284; x++) alto[x] = (1 - sierra(x, k)) * 56;
        for (u32 y = 0; y < 64; y++) {
            for (u32 x = 0; x < ANCHO; x++) {              // Clara la ladera que sube, oscura la que baja, y nieve en lo mas alto de la de atras
                float d = (float)y - alto[x], cuesta = alto[x + 3] - alto[x], t = 0.42f - cuesta * 0.16f - d * 0.004f;
                if (!k && alto[x] + d * 1.6f < 18 + 5 * seno(x * 0.9f)) t += 0.42f;
                puntos_[x] = d < 0 ? 0 : tono(k ? C_CERCA : C_LEJOS, 8, d < 1.2f ? t + 0.15f : t);
            }
            renglon_en(GPU_LUGAR(TIRAS, 0, CAPA[k][0] + y), ANCHO);
        }
    }
    u32 y0 = CAPA[2][0], h = CAPA[2][1];                   // La ciudad: edificios con su lado en sombra, ventanas y antenas
    gpu_llenar(GPU_LUGAR(TIRAS, 0, y0), ANCHO, h, 0);
    for (u32 fila = 0; fila < 2; fila++) for (s32 x = 0; x < ANCHO;) {
        s32 w = 26 + (rand_u32() & 31), a = (fila ? 22 : 44) + rand_u32() % (fila ? 44 : 52), y = y0 + h - a, luz = C_CIUDAD + (fila ? 1 : 3);
        if (x + w > ANCHO - 20) w = ANCHO - x;
        gpu_llenar(GPU_LUGAR(TIRAS, x, y), w, a, luz); gpu_llenar(GPU_LUGAR(TIRAS, x, y), 3, a, luz + 2); gpu_llenar(GPU_LUGAR(TIRAS, x + w - 6, y), 6, a, luz - 1); gpu_llenar(GPU_LUGAR(TIRAS, x, y), w, 2, luz + 2);
        if (rand_u32() % 3 == 0) { gpu_llenar(GPU_LUGAR(TIRAS, x + w / 2, y - 7), 2, 7, luz); gpu_llenar(GPU_LUGAR(TIRAS, x + w / 2 - 5, y - 3), 12, 3, luz); }
        for (s32 vy = y + 7; vy < y + a - 6; vy += 9) for (s32 vx = x + 6; vx < x + w - 10; vx += 7) gpu_llenar(GPU_LUGAR(TIRAS, vx, vy), 4, 5, C_VENTANA + (rand_u32() % 5 < 2));
        x += w + (rand_u32() % 4 == 0 ? 10 : 0);
    }
    for (u32 x = 0; x < 1284; x++) {                       // Los arbustos: bolas que se enciman
        float m = 48; for (s32 k = -1; k < 41; k++) { float d = (float)(s32)x - k * 32 - 5 * seno((k % 40 + 40) % 40 * 2.4f), r = 21 + 8 * seno((k % 40 + 40) % 40 * 1.7f), q = r * r - d * d; if (q > 0) m = __builtin_fminf(m, 40 - __builtin_sqrtf(q) + 6 * seno((k + 40) % 40 * 3.1f)); }
        alto[x] = m;
    }
    for (u32 y = 0; y < 48; y++) {
        for (u32 x = 0; x < ANCHO; x++) { float d = (float)y - alto[x]; puntos_[x] = d < 0 ? 0 : tono(C_ARBUSTO, 8, 0.92f - d * 0.026f - (alto[x + 2] - alto[x]) * 0.10f + (azar() < 0.12f ? 0.2f : 0)); }
        renglon_en(GPU_LUGAR(TIRAS, 0, CAPA[3][0] + y), ANCHO);
    }
}
static u32 pintar_pajaro(s32 x, s32 y, u32 f) {            // En una caja de 64x48: cuerpo, pico, ojo y ala
    static const s8 ALA_Y[3] = { 18, 25, 31 }; u32 c = 0;
    s32 dx = x - 28, dy = y - 25, d = dx * dx * 289 + dy * dy * 484;
    if (d <= 185000) c = C_NEGRO;
    if (d <= 143000) c = tono(C_PAJARO, 8, 0.62f - dx * 0.011f - dy * 0.030f - (d > 110000 ? 0.12f : 0));
    s32 bx = x - 51, by = y - 24, db = bx * bx * 16 + by * by * 81;
    if (db <= 2400 && x >= 41) c = C_NEGRO;
    if (db <= 1296 && x >= 43) c = C_PICO + (by < -2 ? 3 : by < 1 ? 2 : 1);
    bx = x - 50; by = y - 31; db = bx * bx * 16 + by * by * 100;
    if (db <= 1800 && x >= 41) c = C_NEGRO;
    if (db <= 900 && x >= 43) c = C_PICO;
    if (y == 28 && x >= 43 && x <= 59) c = C_NEGRO;
    s32 ex = x - 39, ey = y - 17, de = ex * ex + ey * ey;
    if (de <= 120) c = C_NEGRO;
    if (de <= 80) c = de > 58 && ey > 0 ? C_ALA : C_BLANCO;
    ex = x - 42; if (ex * ex + ey * ey <= 14) c = C_NEGRO;
    if (x >= 40 && x <= 42 && y >= 13 && y <= 15) c = C_BLANCO;
    s32 wx = x - 18, wy = y - ALA_Y[f], dw = wx * wx * 36 + wy * wy * 121;
    if (dw <= 6700) c = C_NEGRO;
    if (dw <= 4600) c = C_ALA + (wy < -1 ? 3 : wy < 2 ? 2 : wy < 4 ? 1 : 0);
    return c;
}
static void pintar_dibujos(void) {
    for (u32 y = 0; y < 64; y++) {                         // Tres aleteos, de 64x64
        for (u32 x = 0; x < 192; x++) puntos_[x] = y < 8 || y >= 56 ? 0 : pintar_pajaro(x & 63, y - 8, x >> 6);
        grafico_renglon(DIBUJOS, y, puntos_, 192);
    }
    for (u32 y = 0; y < 4; y++) {                          // El tubo: un renglon del cuerpo, uno de su sombra bajo la tapa, uno de la tapa y uno de su canto
        for (u32 x = 0; x < 64; x++) {
            float a = (x - 31.5f) / 32, luz = 0.62f - a * 0.52f - a * a * 0.25f; if (x > 9 && x < 16) luz += 0.30f; if (x > 57) luz += 0.10f;
            puntos_[x] = x < 2 || x > 61 ? C_NEGRO : tono(C_TUBO, 16, luz + (y == 1 ? -0.28f : y == 2 ? 0.04f : y == 3 ? 0.28f : 0));
        }
        grafico_renglon(DIBUJOS, 64 + y, puntos_, 64);
    }
    for (u32 y = 0; y < 64; y++) {                         // El piso, de 64x64: pasto en rayas y tierra con piedritas
        for (u32 x = 0; x < 64; x++) {
            float t = 0.62f - (y - PASTO) * 0.004f + (azar() < 0.07f ? -0.25f : 0) + (azar() < 0.03f ? 0.3f : 0);
            puntos_[x] = y < 2 ? C_NEGRO : y < PASTO ? tono(C_PASTO, 8, ((x + y) & 31) < 16 ? 0.55f - y * 0.01f : 0.85f - y * 0.01f) : y < PASTO + 3 ? tono(C_PASTO, 8, 0.1f) : tono(C_TIERRA, 8, y < PASTO + 9 ? t + 0.25f : t);
        }
        grafico_renglon(DIBUJOS, 128 + y, puntos_, 64);
    }
    for (u32 n = 0; n < 3; n++) for (s32 y = 0; y < 72; y++) {          // Las nubes: planas abajo, con bolas de luz
        static const s8 BOLAS[3][5][3] = { { { 60, 46, 24 }, { 96, 36, 32 }, { 132, 48, 22 }, { 32, 54, 16 }, { 160, 56, 14 } }, { { 48, 50, 20 }, { 80, 40, 28 }, { 114, 52, 18 }, { 80, 56, 14 }, { 26, 58, 12 } }, { { 70, 48, 22 }, { 104, 42, 28 }, { 44, 54, 16 }, { 136, 40, 30 }, { 166, 54, 16 } } };
        for (s32 x = 0; x < 192; x++) {
            float mejor = -1;
            for (u32 b = 0; b < 5; b++) { s32 dx = x - (u8)BOLAS[n][b][0], dy = y - BOLAS[n][b][1], r = BOLAS[n][b][2]; float q = 1 - (float)(dx * dx + dy * dy) / (float)(r * r); if (q > 0) { float l = 0.55f - (float)dy / r * 0.42f - (float)dx / r * 0.18f + __builtin_sqrtf(q) * 0.12f; if (l > mejor) mejor = l; } }
            puntos_[x] = mejor < 0 || y > 62 ? 0 : tono(C_NUBE, 8, mejor);
        }
        renglon_en(GPU_LUGAR(DIBUJOS, n * 192, 320 + y), 192);
    }
    for (s32 y = 0; y < 64; y++) { for (s32 x = 0; x < 64; x++) { s32 d = (x - 32) * (x - 32) + (y - 32) * (y - 32); puntos_[x] = d < 24 * 24 ? C_ASTRO : 0; } grafico_renglon(DIBUJOS, 400 + y, puntos_, 64); }
    for (u32 t = 0; t < 4; t++) for (u32 y = 0; y < 8; y++) {
        for (u32 k = 0; k < 59 * 8; k++) puntos_[k] = (k & 7) < 5 && LETRAS[k / 8][k & 7] >> y & 1 ? (t == 3 ? C_NEGRO : C_LETRAS + t * 8 + y) : 0;
        grafico_renglon(DIBUJOS, 256 + t * 8 + y, puntos_, 59 * 8);
    }
    for (u32 k = 0; k < 256; k++) puntos_[k] = k;
    for (u32 y = 0; y < 8; y++) grafico_renglon(DIBUJOS, 480 + y, puntos_, 256);
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 480), GPU_LUCES, 256, 8);          // Sin sombras: cada color, el mismo
    static const u32 TINTA[3][2] = { { 0xFFFFFF, 0xC8D8F0 }, { 0xFFF8B0, 0xF08010 }, { 0xFFFFFF, 0xFFFFFF } };
    for (u32 k = 0; k < 24; k++) GRAFICO_PALETA[C_LETRAS + k] = mezcla(TINTA[k / 8][0], TINTA[k / 8][1], (k & 7) / 7.0f);
    GRAFICO_PALETA[C_NEGRO] = 0x181E1C; GRAFICO_PALETA[C_BLANCO] = 0xFFFFFF;
}

// ---- Dibujar cada cuadro
static void texto(s32 x, s32 y, const char *s, u32 tam, u32 t) {       // Con contorno
    for (; *s; s++, x += 6 * tam) if (*s != ' ') for (u32 k = 0; k < 5; k++) {
        static const s8 O[5][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 1, 2 }, { 0, 0 } }; s32 g = tam > 3 ? tam / 2 : 1;
        gpu_copiar(GPU_LUGAR(DIBUJOS, (*s - 32) * 8, 256 + (k < 4 ? 24 : t * 8)), GPU_LUGAR(pag, x + O[k][0] * g, y + O[k][1] * g), 5, 8, GPU_TRANSPARENTE(0) | GPU_ESCALA(tam));
    }
}
static void numero(s32 centro, s32 y, u32 n, u32 tam, u32 t) { char b[8]; u32 k = 7; b[7] = 0; do { b[--k] = '0' + n % 10; n /= 10; } while (n && k); texto(centro - (s32)((7 - k) * 6 - 1) * (s32)tam / 2, y, b + k, tam, t); }
static void tapiz(s32 x, s32 y, s32 w, s32 h, float u, float v, float du, float dv, u32 op) {    // Un rectangulo con textura: es medio triangulo de lados rectos
    if (x < 0) { u -= x * du; w += x; x = 0; }
    if (x + w > ANCHO) w = ANCHO - x;
    if (y < 0) { v -= y * dv; h += y; y = 0; }
    if (w <= 0 || h <= 0) return;
    GPU_U = (s32)(u * 65536); GPU_V = (s32)(v * 65536); GPU_DU = (s32)(du * 65536); GPU_DV = 0; GPU_DUY = 0; GPU_DVY = (s32)(dv * 65536);
    GPU_L = 7 << 16; GPU_DL = 0; GPU_DLY = 0; GPU_XI = 0; GPU_DXI = 0; GPU_XD = w << 16; GPU_DXD = 0; GPU_DESTINO = GPU_LUGAR(pag, x, y); GPU_TAMANO = h << 16; GPU_TRIANGULO = op;
}
static void cielo(void) {
    for (u32 k = 0; k < 64; k++) gpu_llenar(GPU_LUGAR(pag, 0, k * 8), ANCHO, 8, C_CIELO + k);
    if (noche > 0.3f) for (u32 k = 0; k < 70; k++) { u32 h = k * 2654435761u, b = (cuadro >> 4) + k; if (b % 11) gpu_llenar(GPU_LUGAR(pag, h >> 21 < ANCHO ? h >> 21 : (h >> 21) - 800, (h >> 8) % 420), 2, k % 5 ? 1 : 2, C_BLANCO); }
    float a = (float)(cuadro % 2700) / 2700; s32 sx = (s32)(a * 1500) - 110, sy = (s32)(300 - 230 * seno(a * 3.1416f));                    // El sol, y luego la luna
    if (sx >= 0 && sx < ANCHO - 64) gpu_copiar(GPU_LUGAR(DIBUJOS, 0, 400), GPU_LUGAR(pag, sx, sy), 64, 64, GPU_TRANSPARENTE(0));
    for (u32 k = 0; k < 6; k++) {
        s32 x = (s32)((k * 290 + 7400 - avance * (5 + k % 3) / 16 % 1740) % 1740) - 200, y = 50 + (k * 97) % 230, x0 = x < 0 ? -x : 0, w = x + 192 > ANCHO ? ANCHO - x : 192;
        if (w - x0 > 0) gpu_copiar(GPU_LUGAR(DIBUJOS, k % 3 * 192 + x0, 320), GPU_LUGAR(pag, x + x0, y), w - x0, 64, GPU_TRANSPARENTE(0));
    }
}
static void capa(u32 k) {
    u32 o = avance * CAPA[k][3] / 16 % ANCHO, h = CAPA[k][1], y = CAPA[k][2];
    gpu_copiar(GPU_LUGAR(TIRAS, o, CAPA[k][0]), GPU_LUGAR(pag, 0, y), ANCHO - o, h, GPU_TRANSPARENTE(0));
    if (o) gpu_copiar(GPU_LUGAR(TIRAS, 0, CAPA[k][0]), GPU_LUGAR(pag, ANCHO - o, y), o, h, GPU_TRANSPARENTE(0));
}
static void tapa(s32 x, s32 y) {
    u32 op = GPU_TEXTURA(0, 64); float du = 64.0f / TUBO_W;
    tapiz(x, y, TUBO_W, TAPA, 0, 2, du, 0, op); tapiz(x, y + 3, TUBO_W, 4, 0, 3, du, 0, op);
    s32 x0 = x < 0 ? 0 : x, w = x + TUBO_W > ANCHO ? ANCHO - x0 : x + TUBO_W - x0;
    gpu_llenar(GPU_LUGAR(pag, x0, y), w, 3, C_NEGRO); gpu_llenar(GPU_LUGAR(pag, x0, y + TAPA - 3), w, 3, C_NEGRO);
}
static void pintar_tubo(const Tubo *t) {
    if (t->x >= ANCHO || t->x + TUBO_W <= 0) return;
    u32 op = GPU_TEXTURA(0, 64); s32 w = TUBO_W - 8, x = t->x + 4, abajo = t->gap_y + t->alto; float du = 64.0f / w;
    tapiz(x, 0, w, t->gap_y - TAPA, 0, 0, du, 0, op); tapiz(x, t->gap_y - TAPA - 5, w, 5, 0, 1, du, 0, op); tapa(t->x, t->gap_y - TAPA);
    tapiz(x, abajo + TAPA, w, SUELO_Y - abajo - TAPA, 0, 0, du, 0, op); tapiz(x, abajo + TAPA, w, 6, 0, 1, du, 0, op); tapa(t->x, abajo);
}
static void pintar_ave(void) {                             // Un cuadro con textura, girado segun va subiendo o cayendo
    gpu_cargar(GPU_LUGAR(DIBUJOS, (estado == ST_MUERTO ? 1 : aletea ? (aletea > 8 ? 2 : aletea > 4 ? 1 : 0) : cuadro / 7 % 3) * 64, 0), 4096, 64, 64);
    float s = seno(ave_giro) * PAJARO * 0.5f, c = seno(ave_giro + 1.5708f) * PAJARO * 0.5f, cx = PAJARO_X + 24, cy = ave_y + 18; gpu_vertice v[4];
    for (u32 k = 0; k < 4; k++) { float x = k == 1 || k == 2 ? 1 : -1, y = k > 1 ? 1 : -1; v[k] = (gpu_vertice){ cx + x * c - y * s, cy + x * s + y * c, 0, x > 0 ? 63.9f : 0, y > 0 ? 63.9f : 0, 7 }; }
    gpu_triangulo(pag, &v[0], &v[1], &v[2], GPU_TEXTURA(16, 64) | GPU_TRANSPARENTE(0)); gpu_triangulo(pag, &v[0], &v[2], &v[3], GPU_TEXTURA(16, 64) | GPU_TRANSPARENTE(0));
}
static void dibujar(void) {
    cielo();
    capa(0); gpu_llenar(GPU_LUGAR(pag, 0, 504), ANCHO, 42, C_LEJOS + 2);
    capa(1); gpu_llenar(GPU_LUGAR(pag, 0, 540), ANCHO, 62, C_CERCA + 2);
    capa(2); capa(3);
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 64), 0, 64, 4); gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 128), 4096, 64, 64);
    for (u32 k = 0; k < MAX_TUBOS; k++) pintar_tubo(&tubos[k]);
    u32 u = avance * VEL & 63; tapiz(0, SUELO_Y, ANCHO, 64, u, 0, 1, 1, GPU_TEXTURA(16, 64)); tapiz(0, SUELO_Y + 64, ANCHO, ALTO - SUELO_Y - 64, u, 28, 1, 1, GPU_TEXTURA(16, 64));
    pintar_ave();
    for (u32 k = 0; k < MAX_PLUMAS; k++) if (plumas[k].vida) {
        typeof(plumas[0]) *p = &plumas[k]; p->vida--; p->x += p->vx; p->y += p->vy; p->vx *= 0.96f; p->vy = p->vy * 0.95f + 0.09f;
        if (p->x > 2 && p->x < ANCHO - 8 && p->y > 2 && p->y < ALTO - 8) gpu_llenar(GPU_LUGAR(pag, (s32)p->x, (s32)p->y), p->lado, p->lado > 3 ? p->lado - 2 : p->lado, p->color);
        else p->vida = 0;
    }
    if (espera) { texto(442, 200, "FLAPPY", 11, 1); if (cuadro & 32) texto(400, 330, "ESPACIO PARA VOLAR", 4, 0); }
    else if (estado == ST_JUGANDO) { numero(640, 44 - (s32)late, puntos, 8 + late / 4, 0); if (late) late--; }
    else if (pausa_t < 70) {
        gpu_llenar(GPU_LUGAR(pag, 436, 196), 408, 268, C_NEGRO); gpu_llenar(GPU_LUGAR(pag, 442, 202), 396, 256, C_TIERRA + 6); gpu_llenar(GPU_LUGAR(pag, 450, 210), 380, 240, C_TIERRA + 4);
        texto(510, 226, "GAME OVER", 5, 1); texto(480, 296, "PUNTOS", 3, 0); numero(546, 330, puntos, 7, 0); texto(690, 296, "RECORD", 3, 0); numero(744, 330, record, 7, 1); texto(492, 412, "ESPACIO: OTRA VEZ", 3, 0);
    }
    if (modo_auto) texto(ANCHO - 130, 16, "PILOTO", 3, 1);
}

// ---- El juego
static void soltar(u32 n, float fuerza) {
    while (n--) {
        if (++n_pluma >= MAX_PLUMAS) n_pluma = 0;
        typeof(plumas[0]) *p = &plumas[n_pluma]; p->x = PAJARO_X + 8 + azar() * 20; p->y = ave_y + 8 + azar() * 20; p->vx = (azar() - 0.8f) * fuerza; p->vy = (azar() - 0.6f) * fuerza; p->vida = 26 + (rand_u32() & 31); p->lado = 3 + rand_u32() % 5; p->color = rand_u32() & 1 ? C_PAJARO + 4 + (rand_u32() & 3) : C_ALA + 3;
    }
}
static void nuevo_tubo(Tubo *t, s32 x, s32 ref) {
    s32 y = 90 + (s32)(rand_u32() % 288);
    if (y > ref + 140) y = ref + 140;
    if (y < ref - 140) y = ref - 140;
    t->x = x; t->gap_y = y; t->base = y; t->contado = 0; t->alto = puntos < 45 ? 176 - (s32)puntos * 2 / 3 : 146;        // El hueco se va cerrando
}
// Lo que se oye. Voces: 0, la melodia; 1, los acordes, nota por nota; 2, el bajo; de la 4 a la 6, los efectos
static u8 sin_musica;
static void tocar_musica(u32 si) {
    si = si && !sin_musica;
    musica(0, si ? "o5c2f2a2g2" "f3df4" "d2f2b-2a2" "g6r2" "a2>c2<a2f2" "g2f2d4" "f2d2c2e2" "f6r2" : 0, ONDA_SENO, 70, 160);
    musica(1, si ? "fa>c<afa>c<a" "dfafdfaf" "<b->dfd<b->dfd" "cegecege" "fa>c<afa>c<a" "dfafdfaf" "<b->dfdcege" "fa>c<af4" : 0, ONDA_TRIANGULO, 46, 160);
    musica(2, si ? "o2f8d8<b-8>c8f8d8<b-4>c4f8" : 0, ONDA_TRIANGULO, 120, 160);
}
static void reiniciar(void) {
    tocar_musica(1);
    ave_y = 280; ave_vy = -2.3f; ave_giro = 0; puntos = 0; estado = ST_JUGANDO; pausa_t = 0; vuela = 0; aletea = 0; late = 0;
    for (s32 i = 0, ref = 226; i < MAX_TUBOS; i++) { nuevo_tubo(&tubos[i], 900 + i * SEPARA, ref); ref = tubos[i].gap_y; }
}
static void teclas(void) {
    static u8 escape;
    while (UART_ESTADO & 2) {
        u32 c = UART_DATO; rng ^= leer_csr(mcycle) ^ c << 5; if (!rng) rng = 1;
        if (escape == 1) { escape = c == '[' ? 2 : 0; continue; }
        if (escape == 2) { escape = 0; if (c != 'A') continue; c = ' '; }
        if (c == 27) { escape = 1; continue; }
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == 'p') { modo_auto ^= 1; espera = 0; }
        else if (c == 'r') reiniciar();
        else if (c == 'm') { sin_musica ^= 1; tocar_musica(estado == ST_JUGANDO); }
        else if (c == ' ' || c == 'w' || c == 'f') { modo_auto = 0; vuela = 1; }
    }
}
static void piloto(void) {                                 // Aletea cuando baja de la linea que pasa por la parte baja del siguiente hueco
    const Tubo *t = 0;
    for (u32 i = 0; i < MAX_TUBOS; i++) if (tubos[i].x + TUBO_W > PAJARO_X && (!t || tubos[i].x < t->x)) t = &tubos[i];
    if ((ave_y > t->gap_y + t->alto - 70 && ave_vy > -0.6f && ave_y - 52 > t->gap_y + 4) || ave_y > SUELO_Y - 74) vuela = 1;
}
static void chocar(void) { tocar_musica(0); sonar(5, ONDA_RUIDO, 92, 170, 260, -40); sonar(6, ONDA_TRIANGULO, 52, 220, 420, -26); estado = ST_MUERTO; pausa_t = 100; destello = 8; sacude = 14; if (puntos > record) record = puntos; soltar(30, 9); }
static void mover(void) {
    if (aletea) aletea--;
    if (estado == ST_MUERTO) {
        ave_vy = entre(ave_vy + 0.30f, -9, 9); ave_y += ave_vy; ave_giro = entre(ave_giro + 0.12f, -2, 1.5f);
        if (ave_y > SUELO_Y - 36) ave_y = SUELO_Y - 36;
        if (pausa_t) { pausa_t--; if (vuela && pausa_t < 60) reiniciar(); } else if (modo_auto) reiniciar();
        vuela = 0; return;
    }
    avance++;
    if (modo_auto) piloto();
    if (vuela) { ave_vy = -5.35f; vuela = 0; aletea = 12; espera = 0; soltar(3, 3); sonar(4, ONDA_SENO, 64, 80, 110, 9); sonar(5, ONDA_RUIDO, 78, 34, 90, 16); }
    if (espera && !modo_auto) return;
    ave_vy = entre(ave_vy + 0.273f, -9, 6.2f); ave_y += ave_vy; if (ave_y < 0) { ave_y = 0; ave_vy = 0; }
    float meta = entre(ave_vy * 0.13f - 0.12f, -0.5f, 0.9f); ave_giro += (meta - ave_giro) * (meta < ave_giro ? 0.35f : 0.10f);
    s32 max_x = 0, ult = 226, y = (s32)ave_y;
    for (u32 i = 0; i < MAX_TUBOS; i++) if (tubos[i].x > max_x) { max_x = tubos[i].x; ult = (s32)tubos[i].base; }
    for (u32 i = 0; i < MAX_TUBOS; i++) {
        Tubo *t = &tubos[i]; t->x -= VEL;
        if (puntos >= 20) t->gap_y = (s32)(t->base + 26 * seno((float)cuadro * 0.03f + (float)i * 2));         // Desde los 20 puntos, suben y bajan
        if (!t->contado && t->x + TUBO_W / 2 < PAJARO_X) { t->contado = 1; puntos++; late = 12; musica(6, puntos % 10 ? "o6eb4." : "o6ceg>c6.", ONDA_CUADRADA, 46, 70); }
        if (t->x <= -TUBO_W) nuevo_tubo(t, max_x + SEPARA - VEL, ult);
        if (PAJARO_X + 40 > t->x + 3 && PAJARO_X + 8 < t->x + TUBO_W - 3 && (y + 5 < t->gap_y || y + 31 > t->gap_y + t->alto)) { ave_vy = -3; chocar(); return; }
    }
    if (y >= SUELO_Y - 36) { ave_y = SUELO_Y - 36; chocar(); }
}

int main(void) {
    grafico_esperar(); video_modo(1); rng = AZAR | 1;
    pintar_dibujos(); pintar_capas(); espera = 0;
    pantalla_formato(80, 1, 0, 0); pantalla_lugar(320, ALTO - 20); pantalla_cursor(0, 0);
    for (const char *s = "  Espacio o W: volar     P: piloto automatico     R: reiniciar     M: musica"; *s; s++) pantalla_car(*s);
    reiniciar();
    for (;;) {
        teclas(); mover();
        if (!(cuadro & 3) || destello) colorear();
        dibujar();
        DISPLAY = bcd(puntos); LEDS = estado == ST_MUERTO ? (cuadro & 4 ? 15 : 0) : aletea ? 15 : 1u << (cuadro >> 4 & 3);
        gpu_esperar(); grafico_ver(pag, 1); pag ^= 1; cuadro++;
    }
}
