// contra: RED FALCON, correr y disparar en ocho direcciones, a 1280x720 y 60 cuadros por segundo. Para MISIRI (60 MHz y GPU)
//
// A / D o flechas: correr        W / S: apuntar arriba, y pecho a tierra (abajo, si vas en el aire)        Espacio o K: saltar
// F o J: disparar        T: fuego automatico        C: bajar de una plataforma
// P: piloto automatico (asi empieza)        N: otro nivel        R: reiniciar        M: con o sin musica
//
// Todo se dibuja en cada cuadro: el cielo, el sol, dos capas lejanas y los arboles, cada una a su velocidad, el terreno con texturas
// y los personajes. Los dibujos se calculan al empezar: cada persona son piernas y torso aparte, hechos de huesos con volumen, para
// que corra hacia un lado y apunte hacia cualquiera. El agua, la lava y el nucleo se mueven solo cambiando la paleta.
#pragma GCC optimize("Os", "no-tree-ch", "no-move-loop-invariants", "no-jump-tables", "no-tree-loop-im", "no-caller-saves")
#include "misiri.h"

#define AQUI static inline __attribute__((always_inline))
#define CADA(p, lista) for (typeof(&lista[0]) p = lista; p < lista + sizeof lista / sizeof *lista; p++)
enum { ANCHO = 1280, ALTO = 720, TILE = 16, MAP_W = 144, MAP_H = 11, MUNDO_H = 176, VISTA = 320, BOSS_COL = 139 };      // Un punto del mundo, 4 de la pantalla
enum { DIBUJOS = 3, SILUETA = 4, FONDO = 5 };              // Paginas de la DDR3: los dibujos, los mismos en blanco, y las capas lejanas
enum { T_AIRE, T_TIERRA, T_PLAT, T_BRIDGE, T_ACERO, T_AGUA, T_CAJA, T_PILAR };       // Plataformas y puentes: se suben desde abajo; el puente estalla
enum { W_RIFLE, W_MGUN, W_SPREAD, W_LASER };
enum { EN_RUNNER, EN_SNIPER, EN_TURRET, EN_POD };
enum { JUGANDO, MUERTO, FIN_JUEGO };
enum { C_NEGRO = 1, C_BLANCO, C_VISOR, C_ASTRO, C_LEJOS = 8, C_MEDIO = 16, C_TRONCO = 24, C_HOJA = 32, C_AGUA = 40, C_PASTO = 48, C_ROCA = 56, C_ACERO = 64, C_TUR = 72, C_PIEL = 80, C_PANT = 88,
       C_METAL = 96, C_ENEM = 104, C_CUERO = 112, C_BANDA = 116, C_PRECAU = 120, C_VENTANA = 124, C_FUEGO = 128, C_LASER = 144, C_NUCLEO = 152, C_LETRAS = 160, C_CIELO = 192 };

static const u32 TEMA[3][24] = {                           // Cielo (3), astro y, de oscuro a claro: lejos, en medio, tronco, hojas, pasto, roca, acero, torretas, enemigos y ventanas
    { 0x102864, 0x8C5C9C, 0xFFB458, 0xFFF4C0, 0x5C5078, 0xD89C90, 0x0C3428, 0x64A848, 0x281810, 0x94683C, 0x08381C, 0x60C038, 0x0C5C14, 0xB8FF60, 0x30180C, 0xD89860, 0x1C2430, 0xC4D4E0, 0x28303C, 0xB8C8D8, 0x501018, 0xFF7058, 0xFFE080, 0x40F8FF },   // Jungla al atardecer
    { 0x04081C, 0x102A5C, 0x2C74A0, 0xE0F4FF, 0x101C38, 0x406C98, 0x081828, 0x3C80A0, 0x101824, 0x6C90B0, 0x0C3050, 0x50D8FF, 0x104468, 0x90F4FF, 0x141C28, 0x8CA4BC, 0x182030, 0xBCCCDC, 0x202C40, 0xA8C0E0, 0x48103C, 0xFF60A0, 0xFFD860, 0x50FFE0 },   // Fortaleza
    { 0x180410, 0x5C1024, 0xE04820, 0xFFE090, 0x340C1C, 0xA83C38, 0x240814, 0x883048, 0x280C14, 0xB05458, 0x3C0C1C, 0xD84C60, 0x541024, 0xFF9088, 0x240C14, 0xB8686C, 0x20141C, 0xB09CA4, 0x3C1828, 0xE098A8, 0x1C3C10, 0xB0F050, 0xFFB050, 0xFFF080 },   // Guarida
};
static const u32 AGUA[3][8] = {
    { 0xE8FCFF, 0x80E4FF, 0x38B8F0, 0x1C84D4, 0x105CA8, 0x1C84D4, 0x38B8F0, 0x60CCF8 }, { 0xC0FFFF, 0x40F0FF, 0x18B4D8, 0x0C749C, 0x084868, 0x0C749C, 0x18B4D8, 0x38D8F0 },
    { 0xFFF480, 0xFFD028, 0xFF8818, 0xE83810, 0xA01408, 0xE83810, 0xFF8818, 0xFFB820 },
};
static const struct { u8 donde, cuantos; u32 oscuro, claro; } FIJOS[] = {
    { C_PIEL, 8, 0x703018, 0xFFDCB8 }, { C_PANT, 8, 0x0C1850, 0x5C90FF }, { C_METAL, 8, 0x1C242C, 0xE0ECF4 }, { C_CUERO, 4, 0x201008, 0x8C5C34 }, { C_BANDA, 4, 0x8C0810, 0xFF5048 }, { C_PRECAU, 4, 0x905008, 0xFFE040 },
    { C_FUEGO, 4, 0x302830, 0x70646C }, { C_FUEGO + 4, 4, 0x981808, 0xF05010 }, { C_FUEGO + 8, 4, 0xFF7810, 0xFFD030 }, { C_FUEGO + 12, 4, 0xFFE860, 0xFFFFF0 }, { C_LASER, 8, 0x0850C0, 0xD0FFFF },
    { C_LETRAS, 8, 0xFFFFFF, 0xB0C4E0 }, { C_LETRAS + 8, 8, 0xFFF8B0, 0xF07010 }, { C_LETRAS + 16, 8, 0xFF9080, 0xC01020 },
};
static const s8 DIR8_X[8] = { 1, 1, 0, -1, -1, -1, 0, 1 }, DIR8_Y[8] = { 0, -1, -1, -1, 0, 1, 1, 1 };      // 0: derecha, y en contra del reloj
static const u8 LETRAS[43][5] = {                          // De '0' a 'Z', por columnas; el bit 0 es el de arriba
    { 0x3E, 0x51, 0x49, 0x45, 0x3E }, { 0, 0x42, 0x7F, 0x40, 0 }, { 0x72, 0x49, 0x49, 0x49, 0x46 }, { 0x21, 0x41, 0x49, 0x4D, 0x33 }, { 0x18, 0x14, 0x12, 0x7F, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 }, { 0x3C, 0x4A, 0x49, 0x49, 0x31 }, { 0x41, 0x21, 0x11, 9, 7 },
    { 0x36, 0x49, 0x49, 0x49, 0x36 }, { 0x46, 0x49, 0x49, 0x29, 0x1E }, { 0, 0, 0x14, 0, 0 }, { 0, 0x40, 0x34, 0, 0 }, { 0, 8, 0x14, 0x22, 0x41 }, { 0x14, 0x14, 0x14, 0x14, 0x14 }, { 0, 0x41, 0x22, 0x14, 8 }, { 2, 1, 0x59, 9, 6 },
    { 0x3E, 0x41, 0x5D, 0x59, 0x4E }, { 0x7C, 0x12, 0x11, 0x12, 0x7C }, { 0x7F, 0x49, 0x49, 0x49, 0x36 }, { 0x3E, 0x41, 0x41, 0x41, 0x22 }, { 0x7F, 0x41, 0x41, 0x41, 0x3E }, { 0x7F, 0x49, 0x49, 0x49, 0x41 }, { 0x7F, 9, 9, 9, 1 }, { 0x3E, 0x41, 0x41, 0x51, 0x73 },
    { 0x7F, 8, 8, 8, 0x7F }, { 0, 0x41, 0x7F, 0x41, 0 }, { 0x20, 0x40, 0x41, 0x3F, 1 }, { 0x7F, 8, 0x14, 0x22, 0x41 }, { 0x7F, 0x40, 0x40, 0x40, 0x40 }, { 0x7F, 2, 0x1C, 2, 0x7F }, { 0x7F, 4, 8, 0x10, 0x7F }, { 0x3E, 0x41, 0x41, 0x41, 0x3E },
    { 0x7F, 9, 9, 9, 6 }, { 0x3E, 0x41, 0x51, 0x21, 0x5E }, { 0x7F, 9, 0x19, 0x29, 0x46 }, { 0x26, 0x49, 0x49, 0x49, 0x32 }, { 3, 1, 0x7F, 1, 3 }, { 0x3F, 0x40, 0x40, 0x40, 0x3F }, { 0x1F, 0x20, 0x40, 0x20, 0x1F }, { 0x3F, 0x40, 0x38, 0x40, 0x3F },
    { 0x63, 0x14, 8, 0x14, 0x63 }, { 3, 4, 0x78, 4, 3 }, { 0x61, 0x59, 0x49, 0x4D, 0x43 },
};


typedef struct { s32 x, y, vx, vy; s8 hp; u8 tipo, vivo, dir, cd, flash; } enemigo;
typedef struct { s32 x, y, vx, vy; u8 act, tipo, dmg; } bala;
static u8 mapa[MAP_H][MAP_W], mecha[MAP_W], lienzo[128 * 128] __attribute__((aligned(4)));
static enemigo enem[24]; static bala pbul[32], ebul[28];
static struct { s32 x, y; u8 act, t, grande; } expl[14];
static struct { s32 x, y, vx, vy; u8 vida, col; } part[48];
static struct { s32 x, y, vx, vy; u8 act, arma, suelo; } caps[4];
static struct { s32 x; s16 core_hp, core_max, tur_hp[2]; u8 activo, muriendo, muerte_t, flash_c, cd_tur[2], cd_core, flash_t[2]; } boss;
static s32 cam, cam_x, pl_x, pl_y, pl_vx, pl_vy, sx0, sy0;      // Todo en 1/256 de punto del mundo, menos cam_x
static u8 pl_dir, pl_aim, pl_suelo, pl_prone, pl_arma, invuln_t, fire_cd, muzzle_t, shake_t, coyote_t, jbuf_t, drop_t;
static u8 estado_j, pausa_t, modo_auto = 1, autofire = 1, aviso_t, izq_t, der_t, arr_t, aba_t, tiro_t;
static u32 puntos, record, vidas, nivel, kills, cuadro, rng, pag;
static struct { s16 y, h; } trozo[2][20];                  // De cada capa lejana, en trozos de 64: donde empieza lo mas alto y cuanto mide

AQUI u8 solido(u8 t) { return t == T_TIERRA || t == T_ACERO || t == T_CAJA; }
AQUI u8 plataforma(u8 t) { return t == T_PLAT || t == T_BRIDGE; }
static u8 es_piso(u8 t) { return solido(t) || plataforma(t); }
AQUI s32 iabs(s32 v) { return v < 0 ? -v : v; }
AQUI s32 pl_alto(void) { return pl_prone ? 10 : 20; }
static u8 mapa_en(s32 r, s32 c) { return (u32)r >= MAP_H || (u32)c >= MAP_W ? T_AIRE : mapa[r][c]; }
static u32 rand_u32(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static float azar(void) { return (float)(s32)(rand_u32() & 0xFFFF) * (1 / 65536.0f); }
static u32 revuelve(u32 x) { x *= 2654435761u; x ^= x >> 15; x *= 2246822519u; return x ^ x >> 13; }
static float seno(float a) {
    a *= 0.15915494f; a -= (float)(s32)(a < 0 ? a - 0.5f : a + 0.5f);
    float y = a * (8.0f - 16.0f * __builtin_fabsf(a));
    return y * (0.775f + 0.225f * __builtin_fabsf(y));
}
AQUI float entre(float x, float a, float b) { return __builtin_fminf(__builtin_fmaxf(x, a), b); }
static u32 mezcla(u32 a, u32 b, float t) {
    u32 r = 0, f = (u32)(t * 256);
    for (u32 s = 0; s < 24; s += 8) r |= ((a >> s & 255) * (256 - f) + (b >> s & 255) * f) >> 8 << s;
    return r;
}
static u32 tono(u32 base, u32 n, float t) { return base + (u32)entre(t * n + azar() * 0.5f, 0, n - 0.01f); }

// ---- El taller: dibujos de huesos redondos con contorno, en un lienzo de 128 x 128
static float ox, oy, cs = 1, sn, sombra;
static void marco(float x, float y, float a) { ox = x; oy = y; cs = seno(a + 1.5707963f); sn = seno(a); }
static __attribute__((noinline)) void hueso(float x0, float y0, float x1, float y1, float r0, float r1, u32 c, u32 n, float borde) {    // De un punto a otro, con su radio en cada punta
    float ax = ox + x0 * cs - y0 * sn, ay = oy + x0 * sn + y0 * cs, dx = (x1 - x0) * cs - (y1 - y0) * sn, dy = (x1 - x0) * sn + (y1 - y0) * cs;
    float q = 1 / (dx * dx + dy * dy + 0.01f), m = __builtin_fmaxf(r0, r1) + borde + 1, bx = ax + dx, by = ay + dy;
    s32 xa = (s32)entre(__builtin_fminf(ax, bx) - m, 0, 127), xb = (s32)entre(__builtin_fmaxf(ax, bx) + m, 0, 127), ya = (s32)entre(__builtin_fminf(ay, by) - m, 0, 127), yb = (s32)entre(__builtin_fmaxf(ay, by) + m, 0, 127);
    for (s32 y = ya; y <= yb; y++) for (s32 x = xa; x <= xb; x++) {
        float px = (float)x + 0.5f - ax, py = (float)y + 0.5f - ay, t = entre((px * dx + py * dy) * q, 0, 1), r = r0 + (r1 - r0) * t;
        px -= t * dx; py -= t * dy; float d = px * px + py * py;
        if (d < r * r) { float l = 0.60f - sombra - (px * 0.28f + py * 0.50f) / r - d / (r * r) * 0.12f; lienzo[y << 7 | x] = c + (u32)entre(l * n, 0, n - 0.01f); }
        else if (d < (r + borde) * (r + borde)) lienzo[y << 7 | x] = C_NEGRO;
    }
}
#define H(x0, y0, x1, y1, r0, r1, c, n, b) { x0, y0, x1, y1, (s8)(u8)((r0) * 4), (s8)(u8)((r1) * 4), (s8)(c), (s8)((n) << 4 | (u8)((b) * 5)) }     // Uno de medidas fijas, en 8 bytes
#define LISTA(...) do { static const s8 l_[][8] = { __VA_ARGS__ }; huesos(l_, sizeof l_ / 8); } while (0)
static void huesos(const s8 (*p)[8], u32 n) { for (; n--; p++) { const u8 *u = (const u8 *)*p; hueso((*p)[0], (*p)[1], (*p)[2], (*p)[3], u[4] * 0.25f, u[5] * 0.25f, u[6], u[7] >> 4, (u[7] & 15) * 0.2f); } }
static void renglon_en(u32 lugar, const u8 *p, u32 n) { volatile u32 *d = (volatile u32 *)(0x28000000 + lugar); const u32 *s = (const u32 *)p; for (u32 k = 0; k < n / 4; k++) d[k] = s[k]; }
static void guardar(u32 x, u32 y, u32 w, u32 h) {          // Pasa el lienzo a los dibujos y a las siluetas, y lo deja limpio
    for (u32 k = 0; k < h; k++) {
        u8 *p = lienzo + k * 128; renglon_en(GPU_LUGAR(DIBUJOS, x, y + k), p, w);
        for (u32 i = 0; i < w; i++) if (p[i]) p[i] = C_BLANCO;
        renglon_en(GPU_LUGAR(SILUETA, x, y + k), p, w);
    }
    memset(lienzo, 0, sizeof lienzo);
}
enum { X_TORSO = 0, X_GIRO = 880, X_TIERRA = 1392, X_CARA = 1520, Y_PIERNAS = 96, Y_FUEGO = 160, Y_COSAS = 256, X_CANON = 0, X_BASE = 640, X_POD = 720, X_CAPS = 800, X_NUCLEO = 992, X_ROTO = 1088, X_ALA = 1184, X_COPA = 1312,
       X_SOL = 1440, X_MATA = 1568, Y_LOSAS = 384, Y_BALAS = 448, Y_LETRAS = 512, Y_LUCES = 560 };
enum { L_TIERRA = 0, L_ACERO = 128, L_AGUA = 256, L_MURO = 320, L_TRONCO = 384, L_CASCADA = 448, L_PLAT = 512, L_PUENTE = 576, L_CAJA = 640, L_PILAR = 704, L_TODAS = 768 };

static void cabeza(u32 e) {
    if (e) {
        LISTA(H(0, 2, 3, 4, 7, 5, C_CUERO, 4, 1.5f), H(-1, -2, 1, -2, 9.5f, 9, C_ENEM, 8, 1.5f), H(3, 1, 8, 1, 2.6f, 2.2f, C_VISOR, 1, 1.2f));
    } else {
        LISTA(H(-9, -2, -18, 3, 1.8f, 1.2f, C_BANDA, 4, 1), H(-9, -2, -16, -3, 1.8f, 1.2f, C_BANDA, 4, 1), H(0, -1, 2, 2, 8, 6.5f, C_PIEL, 8, 1.5f), H(-5, 0, -4, -5, 4.5f, 5, C_CUERO, 4, 0), H(-3, -7, 4, -7, 4, 3, C_CUERO, 4, 1.2f), H(-8, -3, 7, -4, 2, 2, C_BANDA, 4, 0.7f), H(5, 0, 5, 1, 1, 1, C_NEGRO, 1, 0));
    }
}
static void arma(void) { LISTA(H(-6, 2, 5, 0, 2.6f, 3, C_METAL, 6, 1.4f), H(12, 3, 10, 10, 2.4f, 2.2f, C_METAL, 5, 1.2f), H(19, -1, 36, -1, 1.8f, 1.8f, C_METAL, 8, 1.2f), H(5, 0, 19, 0, 3.6f, 3.2f, C_METAL, 8, 1.4f)); }
static void brazo(float x0, float y0, float x1, float y1, u32 c) {
    float ex = (x0 + x1) * 0.5f - (y1 - y0) * 0.32f, ey = (y0 + y1) * 0.5f + (x1 - x0) * 0.32f;
    hueso(x0, y0, ex, ey, 5, 4.2f, c, 8, 1.4f); hueso(ex, ey, x1, y1, 4.2f, 3.4f, c, 8, 1.4f);
}
static void torso(float a, u32 e) {                        // La cadera, en (30, 62)
    u32 c = e ? C_ENEM : C_PIEL; float hx = 31, hy = 44, u = seno(a + 1.5708f), v = seno(a);
    marco(0, 0, 0); sombra = 0.18f; brazo(hx + 4, hy + 1, hx + 20 * u - 2 * v, hy + 20 * v + 2 * u, c); sombra = 0;
    hueso(30, 56, 30, 60, 8.5f, 8, e ? C_ENEM : C_PANT, 8, 1.5f); hueso(29, 45, 30, 55, 11.5f, 8, c, 8, 1.5f);
    if (e) { LISTA(H(29, 46, 30, 53, 9.5f, 7.5f, C_METAL, 5, 1), H(22, 60, 38, 60, 1.8f, 1.8f, C_CUERO, 4, 1)); }
    else {
        LISTA(H(25, 43, 26, 44, 5.5f, 5, C_PIEL, 8, 0.6f), H(35, 43, 35, 44, 5.5f, 5, C_PIEL, 8, 0.6f), H(31, 52, 31, 57, 0.7f, 0.5f, C_PIEL, 1, 0), H(20, 36, 38, 57, 2, 2, C_CUERO, 4, 0.8f), H(22, 60, 38, 60, 2, 2, C_CUERO, 4, 1), H(31, 60, 32, 60, 2, 2, C_PRECAU, 4, 0.5f));
    }
    marco(33, 29, a * 0.35f); cabeza(e); marco(hx, hy + 2, a); arma(); marco(0, 0, 0); brazo(hx - 5, hy - 1, hx + 8 * u - 3 * v, hy + 2 + 8 * v + 3 * u, c);
}
static void piernas(u32 k, u32 e) {                        // La cadera, en (30, 6). De 0 a 7, corriendo; 8, de pie; 9, en el aire
    marco(0, 0, 0);
    for (u32 j = 0; j < 2; j++) {
        float a = k * 0.7854f + j * 3.1416f, th = 0.22f + 0.78f * seno(a), fl = 0.30f + 1.15f * __builtin_fmaxf(0, seno(a + 1.5708f)), x = j ? 32 : 28, y = 6;
        if (k == 8) { th = j ? 0.42f : -0.22f; fl = 0.16f; } else if (k == 9) { th = j ? 1.15f : 0.1f; fl = 1.2f; }
        float rx = x + 17 * seno(th), ry = y + 17 * seno(th + 1.5708f), tx = rx + 16 * seno(th - fl), ty = ry + 16 * seno(th - fl + 1.5708f), f = k < 8 ? __builtin_fmaxf(0, fl - 0.6f) : 0;
        sombra = j ? 0 : 0.2f; u32 c = e ? C_ENEM : C_PANT;
        hueso(tx, ty + 1, tx + 7 * seno(1.5708f - f), ty + 2 + 7 * seno(f), 4.2f, 3.2f, C_CUERO, 4, 1.4f);
        hueso(rx, ry, tx, ty, 5, 4, c, 8, 1.4f); hueso(x, y, rx, ry, 6.8f, 5.2f, c, 8, 1.4f); hueso(tx - (tx - rx) * 0.3f, ty - (ty - ry) * 0.3f, tx, ty, 4.4f, 4.2f, C_CUERO, 4, 0.8f);
    }
    sombra = 0;
}
static void personas(void) {
    static const float APUNTA[5] = { 0, -0.7854f, -1.5708f, 0.7854f, 1.5708f };
    for (u32 e = 0; e < 2; e++) {
        for (u32 k = 0; k < 5; k++) { torso(APUNTA[k], e); guardar(X_TORSO + (e * 5 + k) * 88, 0, 88, 88); }
        for (u32 k = 0; k < 10; k++) { piernas(k, e); guardar((e * 10 + k) * 64, Y_PIERNAS, 64, 52); }
    }
    for (u32 k = 0; k < 8; k++) {                          // El salto mortal
        marco(32, 32, k * 0.7854f);
        LISTA(H(-8, 12, 4, 17, 4.5f, 4, C_CUERO, 4, 1.5f), H(12, 8, -6, 13, 5.5f, 4.5f, C_PANT, 8, 1.5f), H(-4, -8, -8, 5, 11, 9, C_PIEL, 8, 1.5f), H(-8, 7, 12, 6, 7, 6, C_PANT, 8, 1.5f), H(-12, -2, 22, 0, 2.2f, 1.8f, C_METAL, 8, 1.3f), H(-2, -7, 6, 3, 4.8f, 3.6f, C_PIEL, 8, 1.4f)); float s = sn, c = cs, x = ox, y = oy;
        ox += 8 * c + 15 * s; oy += 8 * s - 15 * c; cabeza(0); ox = x; oy = y; guardar(X_GIRO + k * 64, 0, 64, 64);
    }
    marco(0, 0, 0); LISTA(H(8, 35, 2, 34, 4.4f, 3.6f, C_CUERO, 4, 1.4f), H(24, 34, 9, 35, 5.4f, 4.2f, C_PANT, 8, 1.4f), H(40, 31, 24, 33, 8, 6, C_PANT, 8, 1.5f), H(56, 26, 42, 31, 10, 8, C_PIEL, 8, 1.5f));      // Pecho a tierra
    LISTA(H(46, 20, 58, 36, 2, 2, C_CUERO, 4, 0.8f)); marco(68, 14, 0); cabeza(0); marco(68, 23, 0); arma(); marco(0, 0, 0); brazo(58, 26, 76, 25, C_PIEL); guardar(X_TIERRA, 0, 112, 44);
    marco(20, 16, 0); cabeza(0); guardar(X_CARA, 0, 32, 32);
}
static void bola(float x, float y, float r, float calor) { // Una bola de fuego: gana la luz mas fuerte
    for (s32 j = (s32)(y - r); j <= (s32)(y + r); j++) for (s32 i = (s32)(x - r); i <= (s32)(x + r); i++) if ((u32)i < 128 && (u32)j < 128) {
        float dx = i - x, dy = j - y, l = 1 - (dx * dx + dy * dy) / (r * r); if (l <= 0) continue;
        u32 c = C_FUEGO + (u32)entre((l * 0.6f + 0.05f - dy / r * 0.12f) * 9 + calor * 11 - 3 + azar(), 0, 15.9f); if (c > lienzo[j << 7 | i]) lienzo[j << 7 | i] = c;
    }
}
static void cosas(void) {
    for (u32 g = 0; g < 2; g++) for (u32 f = 0; f < 8; f++) {       // Explosiones: se abren, se enfrian y quedan en humo
        float t = f / 7.0f, m = g ? 48 : 28, r = m * (0.35f + 0.65f * __builtin_sqrtf(t)); rng = 77 + g;
        for (u32 k = 0; k < 11; k++) { float a = azar() * 6.28f, d = (0.25f + 0.45f * azar()) * r; bola(m + d * seno(a + 1.57f), m + d * seno(a) - t * m * 0.12f, m * (0.20f + 0.26f * azar()) * (f == 7 ? 0.6f : 1.12f - 0.35f * t), 1 - t * 1.05f); }
        if (f < 3) bola(m, m, r * 0.85f, 1.1f - t);
        guardar(g ? f * 96 : 768 + f * 56, Y_FUEGO, g ? 96 : 56, g ? 96 : 56);
    }
    for (u32 k = 0; k < 8; k++) { marco(40, 40, k * -0.7854f); LISTA(H(8, 0, 32, 0, 5, 4.4f, C_METAL, 8, 1.6f), H(31, 0, 34, 0, 5.5f, 5.5f, C_METAL, 7, 1.4f)); guardar(X_CANON + k * 80, Y_COSAS, 80, 80); }
    marco(0, 0, 0); LISTA(H(16, 68, 64, 68, 7, 7, C_ACERO, 8, 1.6f), H(40, 48, 40, 42, 25, 22, C_TUR, 8, 1.8f), H(26, 57, 54, 57, 2, 2, C_TUR, 3, 1), H(40, 40, 40, 40, 11, 11, C_METAL, 4, 1.5f), H(40, 40, 40, 40, 6, 6, C_VISOR, 1, 1)); guardar(X_BASE, Y_COSAS, 80, 80);
    for (u32 k = 0; k < 4; k++) {                          // El halcon con el arma, y las tres insignias que suelta
        u32 c = k == 2 ? C_BANDA : k == 3 ? C_LASER + 2 : k == 1 ? C_PRECAU : C_BANDA, x = k ? 32 : 40;
        for (s32 s = -1; s < 2; s += 2) for (u32 i = 0; i < 3; i++) hueso(x + s * 10, 22 + i * 3, x + s * (k ? 28 : 36 - i * 5), 10 + i * 10, 4, 2, k ? C_PRECAU : C_METAL, k ? 4 : 8, 1.4f);
        hueso(x - (k ? 0 : 5), 24, x + (k ? 0 : 5), 24, 14, 14, k ? C_METAL : C_BANDA, k ? 8 : 4, 1.6f); hueso(x, 24, x, 24, k ? 11 : 7, k ? 11 : 7, k ? c : C_PRECAU, 4, 1.2f); guardar(k ? X_CAPS + k * 64 - 64 : X_POD, Y_COSAS, k ? 64 : 80, 48);
    }
    for (u32 k = 0; k < 2; k++) {                          // El nucleo del jefe, entero y roto
        LISTA(H(48, 48, 48, 48, 45, 45, C_TUR, 8, 2)); for (u32 i = 0; i < 8; i++) hueso(48 + 38 * seno(i * 0.785f + 0.39f), 48 + 38 * seno(i * 0.785f + 1.96f), 48 + 38 * seno(i * 0.785f + 0.39f), 48 + 38 * seno(i * 0.785f + 1.96f), 3, 3, C_METAL, 8, 1);
        hueso(48, 48, 48, 48, 31, 31, k ? C_FUEGO : C_NUCLEO, k ? 3 : 8, 2.5f); if (k) for (u32 i = 0; i < 9; i++) bola(48 + 22 * seno(i * 2.4f), 48 + 22 * seno(i * 3.7f), 7, 0.4f); else LISTA(H(38, 36, 42, 34, 5, 3, C_BLANCO, 1, 0));
        guardar(X_NUCLEO + k * 96, Y_COSAS, 96, 96);
    }
    for (u32 i = 0; i < 6; i++) hueso(104, 56 + i * 4, 10 + i * 13, 14 + i * 14, 9, 4, C_BANDA, 4, 2);          // Medio halcon rojo: el emblema
    LISTA(H(127, 40, 127, 84, 14, 9, C_BANDA, 4, 2), H(127, 26, 127, 28, 11, 11, C_PRECAU, 4, 2), H(127, 34, 127, 44, 5, 1, C_CUERO, 4, 1.5f), H(120, 25, 121, 26, 2.2f, 2, C_NEGRO, 1, 0), H(118, 88, 112, 104, 4, 3, C_PRECAU, 4, 1.5f)); guardar(X_ALA, Y_COSAS, 128, 112);
    for (u32 y = 0; y < 128; y++) for (u32 x = 0; x < 128; x++) { float dx = x - 63.5f, dy = y - 63.5f, d = __builtin_sqrtf(dx * dx + dy * dy); if (d < 46) lienzo[y << 7 | x] = C_ASTRO + (d > 40); else if (d < 63 && azar() * 17 > d - 46) lienzo[y << 7 | x] = C_ASTRO + (d < 54 ? 2 : 3); }
    guardar(X_SOL, Y_COSAS, 128, 128);
    for (u32 k = 0; k < 8; k++) { marco(24, 24, (k & 3) * -0.7854f); if (k < 4) { LISTA(H(-9, 0, 9, 0, 4, 4, C_FUEGO + 9, 3, 0), H(-6, 0, 8, 0, 2, 2, C_BLANCO, 1, 0)); } else { LISTA(H(-21, 0, 21, 0, 4, 4, C_LASER, 4, 0), H(-20, 0, 20, 0, 1.8f, 1.8f, C_LASER + 7, 1, 0)); } guardar(k * 48, Y_BALAS, 48, 48); }
    marco(24, 24, 0); for (u32 k = 0; k < 4; k++) { hueso(0, 0, 0, 0, k == 3 ? 13 : 11 - k, k == 3 ? 13 : 11 - k, k == 3 ? C_FUEGO + 10 : C_BANDA + (k == 1), k == 3 ? 6 : 3, 1); hueso(-2, -2, -1, -2, k == 3 ? 7 : 4.5f, k == 3 ? 7 : 4.5f, k == 3 ? C_BLANCO : C_FUEGO + 13, k == 3 ? 1 : 3, 0); guardar(384 + k * 48, Y_BALAS, 48, 48); }
    for (u32 t = 0; t < 4; t++) for (u32 y = 0; y < 8; y++) for (u32 k = 0; k < 59; k += 16) {       // Las letras, en tres tintas y su sombra
        for (u32 i = 0; i < 128; i++) { u32 l = k + i / 8; lienzo[i] = l < 43 && (i & 7) < 5 && LETRAS[l][i & 7] >> y & 1 ? (t == 3 ? C_NEGRO : C_LETRAS + t * 8 + y) : 0; }
        renglon_en(GPU_LUGAR(DIBUJOS, k * 8, Y_LETRAS + t * 8 + y), lienzo, 128);
    }
    for (u32 y = 0; y < 8; y++) for (u32 k = 0; k < 256; k += 128) { for (u32 i = 0; i < 128; i++) lienzo[i] = k + i; renglon_en(GPU_LUGAR(DIBUJOS, k, Y_LUCES + y), lienzo, 128); }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, Y_LUCES), GPU_LUCES, 256, 8);         // Texturas sin sombra: cada color, el mismo
    memset(lienzo, 0, sizeof lienzo);
}

// ---- Cada nivel tiene sus losas, sus plantas y sus capas lejanas
static void grietas(s32 x, s32 y, float *cerca, float *otro) {     // Que tan lejos quedan las dos piedras mas cercanas; da la vuelta cada 64
    static const u8 P[8][2] = { { 9, 13 }, { 31, 7 }, { 53, 16 }, { 20, 32 }, { 45, 36 }, { 5, 47 }, { 30, 55 }, { 57, 57 } }; s32 a = 99999, b = 99999;
    for (u32 k = 0; k < 8; k++) { s32 dx = ((x - P[k][0] + 96) & 63) - 32, dy = ((y - P[k][1] + 96) & 63) - 32, d = dx * dx + dy * dy; if (d < a) { b = a; a = d; } else if (d < b) b = d; }
    *cerca = __builtin_sqrtf(a); *otro = __builtin_sqrtf(b);
}
static float placa(s32 x, s32 y, s32 w, s32 h) {           // Una lamina con su bisel y sus remaches
    x &= w - 1; y &= h - 1; if (x == 0 || y == 0) return 0;
    if (y < 3 || x < 3) return 0.95f;
    if (y > h - 3 || x > w - 3) return 0.18f;
    s32 rx = x < w / 2 ? x - 7 : x - w + 8, ry = y < h / 2 ? y - 7 : y - h + 8, d = rx * rx + ry * ry;
    return d < 5 ? 0.95f : d < 10 ? 0.15f : 0.62f - y * 0.22f / h;
}
static u32 losa(u32 x, u32 y) {                            // x: que losa, de 64 en 64
    u32 k = x >> 6; x &= 63; float a, b; grietas(x, y, &a, &b); float g = b - a;
    float roca = nivel == 1 ? placa(x + (y & 32), y, 64, 32) * 0.8f : g < 1.6f ? 0.02f : 0.42f + entre(g * 0.02f, 0, 0.25f) + (nivel ? a * 0.012f : 0.18f - a * 0.012f) + (azar() < 0.05f ? -0.2f : 0) + (g < 3.5f ? 0.14f : 0);
    s32 borde = 13 + (s32)(3 * seno(x * 0.589f) + 2.6f * seno(x * 1.374f)) + (x * 7 % 5 == 0 ? 4 : 0), h = y;
    switch (k) {
    case 0: return h < borde ? tono(C_PASTO, 8, h < 3 ? 1 : 0.92f - h * 0.045f + (x * 5 % 7 < 2 ? -0.22f : 0)) : h < borde + 3 ? tono(C_ROCA, 8, 0) : tono(C_ROCA, 8, roca);
    case 1: return tono(C_ROCA, 8, roca - y * 0.004f - 0.06f);
    case 2: return h < 8 ? tono(C_PASTO, 8, h < 2 ? 1 : 0.5f) : h < 11 ? C_NEGRO : tono(C_ACERO, 8, placa(x, y, 64, 64) - ((x + y) & 63) * 0.001f);
    case 3: return tono(C_ACERO, 8, placa(x, y, 32, 32) - 0.12f - y * 0.002f);
    case 4: { u32 o = x + y * 2 + (s32)(5 * seno(y * 0.196f) + 4 * seno(x * 0.196f)); return y < 5 + 2 * seno(x * 0.196f) ? C_BLANCO : C_AGUA + ((y < 12 ? x >> 3 : o >> 3) & 7); }
    case 5: return nivel == 2 ? tono(C_TUR, 8, g < 2 ? 0.05f : 0.30f + g * 0.022f + (0.2f - a * 0.012f)) : (y & 31) > 8 && (y & 31) < 24 && y > 32 && x > 8 && x < 56 ? (y & 3) < 2 ? C_NEGRO : tono(C_TUR, 8, 0.3f) : tono(C_TUR, 8, placa(x, y, 64, 64) - 0.05f);
    case 6: { float c = (x - 31.5f) / 32, l = 0.62f - c * 0.4f - c * c * 0.35f; return nivel == 1 ? (x > 26 && x < 36 ? C_VENTANA + 1 : tono(C_TRONCO, 8, (y & 31) < 3 ? 0.1f : l)) : tono(C_TRONCO, 8, l + 0.16f * seno(x * 0.6f + 1.4f * seno(y * 0.196f)) + (nivel == 2 && (y & 31) < 5 ? 0.25f : 0)); }
    case 7: { u32 v = x * 5 % 11; return v == 3 ? C_BLANCO : C_AGUA + ((y + v * 3 + (x >> 2) * 5) >> 3 & 7); }
    case 8:                                                // Plataforma: cubierta y celosia
        if (y < 14) return y < 2 ? tono(C_ACERO, 8, 1) : y > 11 ? C_NEGRO : tono(C_ACERO, 8, (x & 15) < 2 ? 0.15f : 0.68f - y * 0.025f);
        x &= 31; return y > 35 ? 0 : y > 31 ? tono(C_ACERO, 8, y == 32 ? 0.6f : 0.25f) : iabs((s32)x - ((s32)y - 14) * 16 / 9) < 3 || iabs(32 - (s32)x - ((s32)y - 14) * 16 / 9) < 3 || x < 3 ? tono(C_ACERO, 8, 0.34f) : 0;
    case 9:                                                // Puente: franjas de peligro y la carga abajo
        if (y < 20) return y < 3 ? tono(C_ACERO, 8, 1) : y > 17 ? C_NEGRO : ((x + y) & 31) < 16 ? C_PRECAU + 2 + (y < 8) : C_CUERO;
        if (y < 28) return tono(C_ACERO, 8, y < 22 ? 0.7f : 0.3f);
        { s32 dx = x - 32, dy = y - 36, d = dx * dx + dy * dy; return d < 20 ? C_VISOR : d < 80 ? tono(C_BANDA, 4, 0.7f - dy * 0.05f) : d < 110 ? C_NEGRO : 0; }
    case 10: { float p = placa(x, y, 64, 64); s32 u = x < 32 ? x : 63 - x, v = y < 32 ? y : 63 - y; return u < 9 || v < 9 || iabs((s32)x - (s32)y) < 5 || iabs(63 - (s32)x - (s32)y) < 5 ? C_PRECAU + (u32)(p * 3.9f) : C_CUERO + (u32)(((x >> 3) & 1) + p * 2); }
    default: { float c = ((s32)x - 32) / 21.0f; return c < -1 || c > 1 ? 0 : tono(C_TUR, 8, ((y & 31) < 3 ? 0.05f : (y & 31) < 6 ? 0.7f : 0.45f) - c * 0.3f - c * c * 0.2f); }
    }
}
static float altura(u32 capa, u32 x) {                     // Que tan alta es una capa lejana en ese punto; da la vuelta cada 1280
    float a = x * (6.2831853f / 1280), s; u32 h;
    switch (nivel * 2 + capa) {
    case 0: return 60 + 130 * (1 - __builtin_fabsf(seno(a * 1.5f + 0.4f))) + 60 * (1 - __builtin_fabsf(seno(a * 3.5f + 2))) + 16 * __builtin_fabsf(seno(a * 9.5f)) + 6 * __builtin_fabsf(seno(a * 23.5f));      // Montanas
    case 1: s = seno(a * 10.5f); return 58 + 34 * __builtin_sqrtf(__builtin_fabsf(s)) + 16 * seno(a * 3) + 4 * __builtin_fabsf(seno(a * 47.5f));                          // Copas de arboles
    case 2: h = revuelve(x >> 6); s = 90 + h % 190; x &= 63; return x < 5 || x > 58 ? s - 24 : x > 28 && x < 32 && h & 0x1000 ? s + 30 : x < 14 && h & 0x2000 ? s - 14 : s;        // Torres
    case 3: h = revuelve((x >> 6) + 40); s = 46 + h % 56; x &= 63; if (h & 0x4000) { float c = ((s32)x - 32) / 30.0f; return c * c < 1 ? s + 24 * __builtin_sqrtf(1 - c * c) : 34; } return x < 4 || x > 40 ? 34 : s;    // Tanques y chimeneas
    case 4: s = 1 - __builtin_fabsf(seno(a * 3.5f)); h = 0; return 60 + 120 * s * s + 34 * (1 - __builtin_fabsf(seno(a * 8.5f + 1))) + 5 * seno(a * 40);        // Picos
    default: s = seno(a * 5 + 1); return 60 + 40 * s * s + 30 * __builtin_fabsf(seno(a * 12.5f)) + 5 * seno(a * 60);
    }
}
static const s16 CAPA_Y[2] = { 452, 576 };                 // Donde se apoya cada una
static void capas(void) {
    static float alto[66];
    for (u32 k = 0; k < 2; k++) for (u32 c = 0; c < 20; c++) {
        float a = 999, b = 0; for (u32 x = 0; x < 66; x++) { alto[x] = altura(k, (c * 64 + x) % ANCHO); if (x < 64) { a = __builtin_fminf(a, alto[x]); b = __builtin_fmaxf(b, alto[x]); } }
        s32 h = (s32)(b - a) + (nivel == 1 ? 42 : 24), fondo = (s32)b; if (h > fondo) h = fondo;
        trozo[k][c].y = CAPA_Y[k] - fondo; trozo[k][c].h = h;
        for (s32 y = 0; y < h; y++) {
            for (u32 x = 0; x < 64; x++) {
                float d = y - (b - alto[x]), cuesta = alto[x + 2] - alto[x], t; u32 base = k ? C_MEDIO : C_LEJOS, v = revuelve(((c * 64 + x) >> 3) * 57 + ((y + (s32)alto[0]) >> 4) * 911 + k);
                if (d < 0) { lienzo[x] = 0; continue; }
                if (nivel == 1) t = d < 2 ? 0.8f : (x & 63) < 9 ? 0.62f : 0.42f; else t = 0.52f + cuesta * (k ? 0.07f : 0.10f) + (d < 2.5f ? 0.2f : 0) + (k ? 0.24f * seno(x * 0.6f + 2 * seno(y * 0.4f)) * seno(y * 0.7f + c) : 0) + (azar() - 0.5f) * 0.1f;
                t += (0.30f - t) * entre((y - h + 34) / 34.0f, 0, 1);           // Abajo se pierde en la neblina
                lienzo[x] = nivel == 1 && d > 8 && y < h - 10 && (x & 7) > 1 && (x & 7) < 6 && ((y + (s32)alto[0]) & 15) > 4 && ((y + (s32)alto[0]) & 15) < 12 && v % 5 < 2 && !(k && v & 64) ? C_VENTANA + (v >> 8 & 1) * !k : tono(base, 8, t);
            }
            renglon_en(GPU_LUGAR(FONDO, c * 64, k * 300 + y), lienzo, 64);
        }
    }
}
static void vestir(void) {                                 // Paleta y dibujos del nivel
    static const u8 RAMPA[10][2] = { { C_LEJOS, 8 }, { C_MEDIO, 8 }, { C_TRONCO, 8 }, { C_HOJA, 8 }, { C_PASTO, 8 }, { C_ROCA, 8 }, { C_ACERO, 8 }, { C_TUR, 8 }, { C_ENEM, 8 }, { C_VENTANA, 2 } };
    const u32 *t = TEMA[nivel];
    for (u32 k = 0; k < 64; k++) GRAFICO_PALETA[C_CIELO + k] = k < 32 ? mezcla(t[0], t[1], k / 32.0f) : mezcla(t[1], t[2], (k - 32) / 31.0f);
    for (u32 k = 0; k < 4; k++) GRAFICO_PALETA[C_ASTRO + k] = mezcla(t[3], t[1], k / 5.0f);
    for (u32 g = 0; g < 10; g++) for (u32 k = 0; k < RAMPA[g][1]; k++) GRAFICO_PALETA[RAMPA[g][0] + k] = mezcla(t[4 + g * 2], t[5 + g * 2], (float)k / (RAMPA[g][1] - 1));
    for (u32 g = 0; g < sizeof FIJOS / sizeof *FIJOS; g++) for (u32 k = 0; k < FIJOS[g].cuantos; k++) GRAFICO_PALETA[FIJOS[g].donde + k] = mezcla(FIJOS[g].oscuro, FIJOS[g].claro, (float)k / (FIJOS[g].cuantos - 1));
    GRAFICO_PALETA[0] = 0; GRAFICO_PALETA[C_NEGRO] = 0x0A080E; GRAFICO_PALETA[C_BLANCO] = 0xFFFFFF; GRAFICO_PALETA[C_VISOR] = 0x40F8FF;
    rng = 0x1234567 + nivel;
    for (u32 k = 0; k < L_TODAS; k += 64) { for (u32 y = 0; y < 64; y++) for (u32 x = 0; x < 64; x++) lienzo[y << 7 | x] = losa(k + x, y); guardar(k, Y_LOSAS, 64, 64); }
    marco(0, 0, 0);
    if (nivel == 1) { hueso(20, 20, 128, 20, 9, 9, C_TRONCO, 8, 2); hueso(100, 30, 128, 58, 5, 5, C_TRONCO, 7, 2); for (u32 k = 0; k < 4; k++) hueso(34 + k * 24, 34, 34 + k * 24, 40, 4, 6, C_VENTANA + 1, 1, 2); }      // Media copa: una viga con luces, hojas, o tentaculos
    else for (u32 k = 0; k < (nivel ? 7u : 34u); k++) {
        if (nivel) { float x = 122 - k * 17, y = 14 + k * k * 1.1f; hueso(x, y, x + 17, 14 + (k - 1.0f) * (k - 1.0f) * 1.1f, 13 - k, 14 - k, C_TRONCO, 8, 1.4f); for (u32 i = 0; i < 3 && k < 6; i++) hueso(x + 4 * seno(i + k), y + 12 + i * 12, x + 4 * seno(i + 1.0f + k), y + 24 + i * 12, 6 - i * 1.7f, 4.5f - i * 1.6f, C_HOJA, 8, 1.4f); }
        else { float a = azar() * 3.1f + 1.57f, d = 1 - k / 40.0f; hueso(126 + 100 * d * seno(a + 1.57f), 56 + 40 * d * seno(a * 2) * 0.6f - 16 * (1 - d), 126 + 90 * d * seno(a + 1.57f), 58 + 40 * d * seno(a * 2) * 0.6f - 16 * (1 - d), 15 + 6 * azar(), 13, C_HOJA, 8, k & 1 ? 1.2f : 0); }
    }
    guardar(X_COPA, Y_COSAS, 128, 128);
    for (u32 k = 0; k < 4; k++) {                          // Lo que crece en el piso
        if (nivel == 0) for (u32 i = 0; i < 9 + k * 2; i++) { float x = 10 + azar() * 44, a = (azar() - 0.5f) * 26; hueso(x, 32, x + a, 6 + azar() * 14, 2.6f, 0.8f, C_HOJA + (i & 1), 7, 0.9f); }
        else if (nivel == 1) { hueso(14 + k * 3, 30, 48, 30, 5, 5, C_ACERO, 7, 1.5f); hueso(24 + k * 4, 28, 24 + k * 4, 10, 3, 2, C_ACERO, 8, 1.4f); hueso(24 + k * 4, 8, 24 + k * 4, 9, 3.5f, 3.5f, k & 1 ? C_VISOR : C_PRECAU + 3, 1, 1.4f); }
        else for (u32 i = 0; i < 3 + k; i++) { float x = 12 + azar() * 40, r = 5 + azar() * 6; hueso(x, 32, x, 30 - r, r, r * 0.8f, C_ENEM, 8, 1.4f); }
        guardar(X_MATA + k * 64, Y_COSAS, 64, 32);
    }
    capas();
}

// ---- Pintar un cuadro
static void pega(u32 o, s32 x, s32 y, s32 w, s32 h, u32 op) {          // Una copia que puede asomarse por las orillas
    s32 a = x < 0 ? -x : 0, b = x + w > ANCHO ? x + w - ANCHO : 0, c = y < 0 ? -y : 0;
    if (a + b < w && c < h && y < ALTO) gpu_copiar(o + (op & GPU_ESPEJO_X ? b : a) + c * 2048, GPU_LUGAR(pag, x + a, y + c), w - a - b, h - c, op | GPU_TRANSPARENTE(0));
}
#define DIB(x, y) GPU_LUGAR(DIBUJOS, x, y)
static void barra(s32 x, s32 y, s32 w, s32 h, u32 c) { if (x < 0) { w += x; x = 0; } if (x + w > ANCHO) w = ANCHO - x; if (w > 0 && h > 0 && y >= 0) gpu_llenar(GPU_LUGAR(pag, x, y), w, h, c); }
static void tapiz(u32 lx, s32 x, s32 y, s32 w, s32 h, u32 u, u32 v) {  // La losa lx repetida: un rectangulo con textura es medio triangulo de lados rectos
    static u32 puesta[2]; u32 n = lx >> 6 & 1; if (puesta[n] != lx + (nivel + 1) * 4096) { puesta[n] = lx + (nivel + 1) * 4096; gpu_cargar(DIB(lx, Y_LOSAS), n * 4096, 64, 64); }
    if (x < 0) { u -= x; w += x; x = 0; }
    if (x + w > ANCHO) w = ANCHO - x;
    if (w <= 0) return;
    GPU_U = u << 16; GPU_V = v << 16; GPU_DU = 65536; GPU_DV = 0; GPU_DUY = 0; GPU_DVY = 65536; GPU_L = 7 << 16; GPU_DL = 0; GPU_DLY = 0;
    GPU_XI = 0; GPU_DXI = 0; GPU_XD = w << 16; GPU_DXD = 0; GPU_DESTINO = GPU_LUGAR(pag, x, y); GPU_TAMANO = h << 16; GPU_TRIANGULO = GPU_TEXTURA(n * 16, 64) | GPU_TRANSPARENTE(0);
}
static void texto(s32 x, s32 y, const char *s, u32 tam, u32 t) {
    for (; *s; s++, x += 6 * tam) if (*s > ' ') for (u32 k = 0; k < 2; k++) gpu_copiar(DIB((*s - '0') * 8, Y_LETRAS + (k ? t * 8 : 24)), GPU_LUGAR(pag, x + (k ? 0 : (tam + 1) / 2), y + (k ? 0 : (tam + 1) / 2)), 5, 8, GPU_TRANSPARENTE(0) | GPU_ESCALA(tam));
}
static void centrado(s32 y, const char *s, u32 tam, u32 t) { u32 n = 0; while (s[n]) n++; texto(640 - (s32)(n * 6 - 1) * (s32)tam / 2, y, s, tam, t); }
static void cifras(s32 x, s32 y, u32 n, u32 c, u32 tam, u32 t) { char b[9]; b[c] = 0; while (c) { b[--c] = '0' + n % 10; n /= 10; } texto(x, y, b, tam, t); }
AQUI s32 px(s32 v) { return (v >> 6) - sx0; }              // Del mundo a la pantalla
AQUI s32 py(s32 v) { return (v >> 6) - sy0; }
static u8 elegir_dir8(s32 dx, s32 dy) {
    s32 ax = iabs(dx), ay = iabs(dy);
    if (ax > ay * 2) return dx >= 0 ? 0 : 4;
    if (ay > ax * 2) return dy < 0 ? 2 : 6;
    return dx >= 0 ? (dy < 0 ? 1 : 7) : dy < 0 ? 3 : 5;
}
static void persona(s32 x, s32 pies, u32 e, u32 paso, u32 dir8, u32 der, u32 flash) {
    static const u8 POSE[8] = { 0, 1, 2, 1, 0, 3, 4, 3 }; u32 op = der ? 0 : GPU_ESPEJO_X, m = flash ? 0x400000 : 0; s32 sube = paso < 8 && paso & 1 ? 2 : 0;
    pega(m + DIB((e * 10 + paso) * 64, Y_PIERNAS), der ? x - 30 : x - 34, pies - 47, 64, 52, op);
    pega(m + DIB((e * 5 + POSE[dir8]) * 88, 0), der ? x - 30 : x - 58, pies - 103 - sube, 88, 88, op);
}
static void fondo(void) {                                  // Lo que tapa el muro del jefe no se pinta
    s32 fin = boss.x * 4 - sx0; if (fin > ANCHO) fin = ANCHO;
    for (u32 k = 0; k < 64; k++) gpu_llenar(GPU_LUGAR(pag, 0, k * 7), ANCHO, 7, C_CIELO + k);
    if (nivel == 1) for (u32 k = 0; k < 60; k++) { u32 h = revuelve(k + 7); if (((cuadro >> 4) + k) % 13) gpu_llenar(GPU_LUGAR(pag, h % ANCHO, (h >> 12) % 300), 2, 2, k & 3 ? C_CIELO + 60 : C_BLANCO); }
    pega(DIB(X_SOL, Y_COSAS), 880 - (cam >> 10), nivel ? 90 : 210, 128, 128, 0);
    for (u32 k = 0; k < 2; k++) {
        u32 o = (u32)(cam >> (k ? 8 : 9)) % ANCHO, c = o >> 6;
        if (k && !nivel) for (s32 x = 300 - (s32)(o % 640); x < ANCHO; x += 640) { tapiz(L_CASCADA, x, 372, 52, 150, 0, -(cuadro * 3)); barra(x - 8, 368, 68, 6, C_LEJOS + 6); }        // Las cascadas
        for (s32 x = -(s32)(o & 63); x < fin; x += 64, c = c == 19 ? 0 : c + 1) {
            s32 y = trozo[k][c].y, h = trozo[k][c].h, abajo = k ? 640 : 540;
            pega(GPU_LUGAR(FONDO, c * 64, k * 300), x, y, 64, h, 0); barra(x, y + h, 64, abajo - y - h, (k ? C_MEDIO : C_LEJOS) + 2);
        }
    }
    u32 o = (u32)(cam >> 7) & 511;                         // Los arboles, a media velocidad
    for (s32 x = 90 - (s32)o; x < fin + 128; x += 512) {
        s32 COPA_H = nivel == 1 ? 72 : 88, alto = 150 + (revuelve((x + (cam >> 7)) >> 9) & 63);
        tapiz(L_TRONCO, x - 28, alto + 30, 56, 640 - alto - 30, 4, 0); pega(DIB(X_COPA, Y_COSAS), x - 128, alto - 30, 128, COPA_H, 0); pega(DIB(X_COPA, Y_COSAS), x, alto - 30, 128, COPA_H, GPU_ESPEJO_X);
    }
}
static void terreno(void) {
    s32 c0 = cam >> 12, c1 = c0 + 22; if (c1 > MAP_W) c1 = MAP_W;
    for (s32 r = 0; r < 10; r++) for (s32 c = c0; c < c1; c++) {
        u32 t = mapa[r][c]; s32 x = c * 64 - sx0, y = r * 64 - sy0, n = 1;
        if (t == T_PLAT) { while (c + n < c1 && mapa[r][c + n] == T_PLAT) n++; tapiz(L_PLAT, x, y, n * 64, 36, 0, 0); c += n - 1; }
        else if (t == T_PILAR) tapiz(L_PILAR, x + 11, y, 42, 64, 11, 0);
        else if (t == T_BRIDGE && mecha[c] & 2) pega(0x400000 + DIB(L_PUENTE, Y_LOSAS), x, y, 64, 48, 0);
        else if (t == T_BRIDGE) tapiz(L_PUENTE, x, y, 64, 48, 0, 0);
        else if (t == T_CAJA || (t == T_ACERO && r < 9)) pega(DIB(t == T_CAJA ? L_CAJA : L_ACERO, Y_LOSAS), x, y, 64, 64, 0);
    }
    for (s32 pasada = 0; pasada < 3; pasada++) for (s32 r = 9; r < 11; r++) for (s32 c = c0; c < c1; c++) {        // El piso, por tramos iguales: primero la tierra, luego el acero y al final el agua
        static const u8 QUE[3] = { T_TIERRA, T_ACERO, T_AGUA }; s32 n = 0, x = c * 64 - sx0, y = r * 64 - sy0;
        while (c + n < c1 && mapa[r][c + n] == QUE[pasada]) n++;
        if (n) { tapiz(pasada == 2 ? L_AGUA : (pasada ? L_ACERO : L_TIERRA) + (r - 9) * 64, x, y, n * 64, 64, pasada == 2 ? cuadro >> 1 : 0, 0); c += n - 1; }
    }
    for (s32 c = c0; c < c1; c++) { u32 h = revuelve(c + nivel * 200); if (mapa[9][c] == T_TIERRA && mapa[8][c] != T_CAJA && h & 1) pega(DIB(X_MATA + (h >> 1 & 3) * 64, Y_COSAS), c * 64 - sx0, 9 * 64 - 27 - sy0, 64, 32, h & 16 ? GPU_ESPEJO_X : 0); }
}
static void canon(s32 x, s32 y, u32 dir8, u32 flash) {     // Una torreta, con su centro ahi
    u32 m = flash ? 0x400000 : 0; pega(m + DIB(X_CANON + dir8 * 80, Y_COSAS), x - 40, y - 40, 80, 80, 0); pega(m + DIB(X_BASE, Y_COSAS), x - 40, y - 40, 80, 80, 0);
}
static void jefe(void) {
    s32 x = boss.x * 4 - sx0; if (x >= ANCHO) return;
    tapiz(L_MURO, x, 128, ANCHO - x, 448, 0, 0); barra(x - 6, 116, ANCHO - x + 6, 14, C_ACERO + 5); barra(x - 6, 128, ANCHO - x + 6, 3, C_NEGRO); barra(x, 130, 5, 446, C_TUR + 7);
    pega(DIB(X_ALA, Y_COSAS), x + 32, 156, 128, 112, 0); pega(DIB(X_ALA, Y_COSAS), x + 158, 156, 128, 112, GPU_ESPEJO_X);
    pega((boss.flash_c ? 0x400000 : 0) + DIB(boss.core_hp > 0 ? X_NUCLEO : X_ROTO, Y_COSAS), x + 30, 480, 96, 96, 0);
    for (u32 k = 0; k < 2; k++) {
        s32 y = 5 * 64 + 34 + k * 128;
        if (boss.tur_hp[k] > 0) canon(x + 30, y, elegir_dir8(pl_x - (boss.x << 8), pl_y - ((s32)(5 + k * 2) << 12)), boss.flash_t[k]);
        else gpu_copiar(DIB(X_ROTO, Y_COSAS), GPU_LUGAR(pag, x + 4 > 0 ? x + 4 : 0, y - 48), x + 100 > ANCHO ? ANCHO - x - 4 : 96, 96, GPU_TRANSPARENTE(0));
    }
}
static const char *const NOMBRES[3] = { "JUNGLA", "FORTALEZA", "GUARIDA" };
static void insignia(u32 arma, s32 x, s32 y) {
    pega(DIB(X_CAPS + (arma ? arma - 1 : 0) * 64, Y_COSAS), x, y, 64, 48, 0);
    if (x > 0 && x < ANCHO - 64 && y > 0) texto(x + 25, y + 13, &"R\0M\0S\0L"[arma * 2], 3, 0);
}
static void marcador(void) {
    texto(24, 14, "PUNTOS", 2, 1); cifras(24, 34, puntos, 6, 4, 0); texto(200, 14, "RECORD", 2, 1); cifras(200, 34, record, 6, 4, 0);
    for (u32 v = 0; v + 1 < vidas && v < 6; v++) gpu_copiar(DIB(X_CARA, 0), GPU_LUGAR(pag, 380 + v * 38, 28), 32, 32, GPU_TRANSPARENTE(0));
    insignia(pl_arma, 608, 16);
    texto(1010, 14, NOMBRES[nivel], 2, 1); texto(1010, 34, "NIVEL", 4, 0); cifras(1154, 34, nivel + 1, 1, 4, 0); texto(1196, 14, "BAJAS", 2, 1); cifras(1196, 38, kills, 3, 3, 0);
    if (modo_auto) texto(700, 34, "PILOTO", 3, 1);
    if (boss.activo && !boss.muriendo) {
        s32 hp = boss.core_hp + boss.tur_hp[0] + boss.tur_hp[1], todo = boss.core_max + 28 + (s32)nivel * 10; if (hp < 0) hp = 0;
        gpu_llenar(GPU_LUGAR(pag, 436, 84), 408, 18, C_NEGRO); gpu_llenar(GPU_LUGAR(pag, 440, 88), 400, 10, C_CUERO); if (hp) { gpu_llenar(GPU_LUGAR(pag, 440, 88), hp * 400 / todo, 10, C_BANDA + 2); gpu_llenar(GPU_LUGAR(pag, 440, 88), hp * 400 / todo, 4, C_BANDA + 3); }
        if (aviso_t && aviso_t & 16) centrado(250, "ALERTA: RED FALCON", 6, 2);
    }
    if (estado_j == FIN_JUEGO) { centrado(270, "FIN DEL JUEGO", 9, 2); centrado(370, "R: OTRA VEZ", 4, 0); }
    if (boss.muriendo && boss.muerte_t > 30) centrado(270, "NIVEL SUPERADO", 8, 1);
}
static void tiro_en(const bala *b, u32 k, s32 w) { pega(DIB(k * 48 + 24 - w / 2, Y_BALAS + 24 - w / 2), px(b->x) - w / 2, py(b->y) - w / 2, w, w, 0); }
static void dibujar(void) {
    sx0 = (cam >> 6) + (shake_t ? (s32)(rand_u32() % 13) - 6 : 0); if (sx0 < 0) sx0 = 0;
    sy0 = shake_t ? (s32)(rand_u32() % 9) - 4 : 0;
    fondo(); jefe(); terreno();
    CADA(k, caps) if (k->act) insignia(k->arma, px(k->x) - 8, py(k->y) - 8);
    CADA(e, enem) if (e->vivo) {
        s32 x = px(e->x) + 32, y = py(e->y); if (x < -60 || x > ANCHO + 60) continue;
        s32 dx = pl_x - e->x, dy = pl_y - e->y;
        if (e->tipo == EN_POD) pega((e->flash ? 0x400000 : 0) + DIB(X_POD, Y_COSAS), x - 40, y - 4, 80, 48, 0);
        else if (e->tipo == EN_TURRET) canon(x, y + 28, elegir_dir8(dx, dy), e->flash);
        else if (e->tipo == EN_RUNNER) persona(x, y + 80, 1, e->vy ? 9 : (cuadro / 5 + (e - enem) * 3) & 7, e->vx > 0 ? 0 : 4, e->vx > 0, e->flash);
        else persona(x, y + 80, 1, 8, elegir_dir8(dx, dy), dx > 0, e->flash);
    }
    if (estado_j == JUGANDO && (!invuln_t || invuln_t & 4)) {
        s32 x = px(pl_x) + 32, y = py(pl_y); u32 op = pl_dir ? 0 : GPU_ESPEJO_X; s32 gx = x + (pl_dir ? 62 : -62), gy = y + 16;
        if (pl_prone) pega(DIB(X_TIERRA, 0), pl_dir ? x - 48 : x - 64, y, 112, 44, op);
        else if (!pl_suelo) { pega(DIB(X_GIRO + (cuadro >> 1 & 7) * 64, 0), x - 32, y + 4, 64, 64, op); gx = x + DIR8_X[pl_aim] * 40; gy = y + 36 + DIR8_Y[pl_aim] * 40; }
        else { u32 d = pl_aim == 2 || pl_aim == 6; persona(x, y + 80, 0, pl_vx ? cuadro / 4 & 7 : 8, pl_aim, pl_dir, 0); s32 l = DIR8_X[pl_aim] && DIR8_Y[pl_aim] ? 28 : 38; gx = x + (pl_dir ? 2 : -2) * d + DIR8_X[pl_aim] * l; gy = y + 23 + DIR8_Y[pl_aim] * l; }
        if (muzzle_t) pega(DIB(384 + 3 * 48, Y_BALAS), gx - 24, gy - 24, 48, 48, 0);
    } else if (estado_j == MUERTO && pausa_t > 8) { s32 t = 48 - pausa_t; pega(DIB(X_GIRO + (t >> 2 & 7) * 64, 0), px(pl_x) - t * 2, py(pl_y) - t * 9 + t * t / 3, 64, 64, 0); }
    CADA(b, pbul) if (b->act) tiro_en(b, b->tipo == W_SPREAD ? 8 + (cuadro >> 1 & 1) : (elegir_dir8(b->vx, b->vy) & 3u) + (b->tipo == W_LASER) * 4, b->tipo == W_LASER ? 48 : 28);
    CADA(b, ebul) if (b->act) tiro_en(b, b->tipo ? 8 + (cuadro >> 2 & 1) : 10, 28);
    CADA(e, expl) if (e->act) { u32 f = e->t * 8 / (e->grande ? 24 : 16), w = e->grande ? 96 : 56; pega(DIB(e->grande ? f * 96 : 768 + f * 56, Y_FUEGO), px(e->x << 8) - w / 2, py(e->y << 8) - w / 2, w, w, 0); }
    CADA(p, part) if (p->vida) { s32 x = px(p->x), y = py(p->y), l = p->vida > 10 ? 5 : 3; if (x > 0 && x < ANCHO - 8 && y > 0 && y < ALTO - 8) gpu_llenar(GPU_LUGAR(pag, x, y), l, l, p->col + (p->vida >> 3 & 3)); }
    gpu_llenar(GPU_LUGAR(pag, 0, 704), ANCHO, 16, C_NEGRO); marcador();
}

// ---- El juego: 60 pasos por segundo
static void chispas(s32 x, s32 y, u32 col, u32 n) {
    static u32 i; while (n--) { if (++i >= sizeof part / sizeof *part) i = 0; part[i].x = x << 8; part[i].y = y << 8; part[i].vx = ((s32)(rand_u32() & 15) - 8) * 56; part[i].vy = ((s32)(rand_u32() & 15) - 10) * 52; part[i].vida = 12 + (rand_u32() & 15); part[i].col = col; }
}
static void estallar(s32 x, s32 y, u32 grande) {
    CADA(e, expl) if (!e->act) { e->x = x; e->y = y; e->act = 1; e->t = 0; e->grande = grande; break; }
    chispas(x, y, C_FUEGO + 8, grande ? 10 : 5);
    if (shake_t < (grande ? 10 : 3)) shake_t = grande ? 10 : 3;
    sonar(5, ONDA_RUIDO, grande ? 66 : 80, grande ? 190 : 120, grande ? 700 : 300, -24);
}
static void poner(s32 r, s32 c0, s32 c1, u32 t) { for (; c0 <= c1; c0++) mapa[r][c0] = t; }
static void agregar_enemigo(s32 col, s32 fila, u32 tipo) {
    CADA(e, enem) if (!e->vivo) {
        if (tipo != EN_POD) while (fila < 9 && !es_piso(mapa[fila][col])) fila++;       // De pie en lo primero que haya abajo
        e->x = col << 12; e->y = (fila * TILE - (tipo == EN_TURRET ? 16 : tipo == EN_POD ? 0 : 20)) << 8; e->vx = tipo == EN_RUNNER ? -220 : tipo == EN_POD ? 230 : 0; e->vy = 0;
        e->hp = tipo == EN_TURRET ? 4 + nivel : tipo == EN_POD ? 1 : 1 + (nivel > 0); e->tipo = tipo; e->vivo = 1; e->dir = 0; e->cd = 35 + (e - enem) * 11 % 45; e->flash = 0; return;
    }
}
// Cada tramo: nivel, renglon, columnas y que es. La tierra y el acero ocupan tambien el renglon de abajo
static const u8 TRAMOS[][5] = {
    { 0, 6, 8, 17, T_PLAT }, { 0, 4, 12, 16, T_PLAT }, { 0, 9, 23, 32, T_BRIDGE }, { 0, 6, 26, 30, T_PLAT }, { 0, 9, 33, 60, T_TIERRA }, { 0, 7, 37, 46, T_PLAT }, { 0, 5, 42, 52, T_PLAT }, { 0, 7, 51, 58, T_PLAT }, { 0, 8, 48, 48, T_CAJA },
    { 0, 9, 61, 70, T_BRIDGE }, { 0, 5, 63, 68, T_PLAT }, { 0, 9, 71, 86, T_TIERRA }, { 0, 7, 74, 83, T_PLAT }, { 0, 5, 78, 86, T_PLAT }, { 0, 9, 87, 94, T_BRIDGE }, { 0, 9, 95, 118, T_TIERRA }, { 0, 7, 98, 108, T_PLAT }, { 0, 5, 103, 113, T_PLAT },
    { 0, 7, 112, 118, T_PLAT }, { 0, 9, 119, 121, T_PLAT }, { 0, 7, 127, 134, T_PLAT }, { 0, 5, 130, 134, T_PLAT },
    { 1, 7, 6, 15, T_PLAT }, { 1, 5, 14, 22, T_PLAT }, { 1, 9, 23, 30, T_BRIDGE }, { 1, 9, 31, 54, T_ACERO }, { 1, 7, 34, 42, T_PLAT }, { 1, 5, 40, 50, T_PLAT }, { 1, 8, 39, 39, T_ACERO }, { 1, 8, 47, 47, T_CAJA }, { 1, 8, 57, 64, T_PLAT },
    { 1, 6, 65, 72, T_PLAT }, { 1, 9, 73, 98, T_ACERO }, { 1, 7, 76, 86, T_PLAT }, { 1, 5, 82, 93, T_PLAT }, { 1, 9, 99, 106, T_BRIDGE }, { 1, 9, 107, 121, T_ACERO }, { 1, 7, 110, 119, T_PLAT }, { 1, 7, 126, 133, T_PLAT }, { 1, 5, 129, 134, T_PLAT },
    { 2, 7, 8, 18, T_PLAT }, { 2, 9, 23, 29, T_BRIDGE }, { 2, 9, 30, 48, T_TIERRA }, { 2, 6, 33, 44, T_PLAT }, { 2, 8, 51, 57, T_PLAT }, { 2, 6, 59, 66, T_PLAT }, { 2, 9, 68, 92, T_TIERRA }, { 2, 7, 71, 82, T_PLAT }, { 2, 5, 77, 89, T_PLAT },
    { 2, 9, 93, 101, T_BRIDGE }, { 2, 9, 102, 118, T_TIERRA }, { 2, 7, 105, 116, T_PLAT }, { 2, 8, 119, 121, T_PLAT }, { 2, 7, 126, 134, T_PLAT }, { 2, 5, 130, 134, T_PLAT },
};
static const u8 QUIEN[20][3] = {
    { 18, 8, EN_RUNNER }, { 36, 8, EN_RUNNER }, { 52, 8, EN_RUNNER }, { 74, 8, EN_RUNNER }, { 98, 8, EN_RUNNER }, { 112, 8, EN_RUNNER }, { 125, 8, EN_RUNNER }, { 14, 5, EN_SNIPER }, { 44, 4, EN_SNIPER }, { 79, 4, EN_SNIPER }, { 106, 4, EN_SNIPER },
    { 116, 6, EN_SNIPER }, { 38, 8, EN_TURRET }, { 57, 8, EN_TURRET }, { 83, 8, EN_TURRET }, { 101, 8, EN_TURRET }, { 115, 8, EN_TURRET }, { 12, 2, EN_POD }, { 56, 2, EN_POD }, { 96, 2, EN_POD },
};
static void cargar_nivel(u32 n) {
    gpu_esperar(); nivel = n % 3; pag = 0;
    for (u32 k = 0; k < 2; k++) { grafico_ver(k ^ 1, 1); pag = k; gpu_llenar(GPU_LUGAR(k, 0, 0), ANCHO, ALTO, 0); texto(370, 250, "NIVEL", 8, 1); cifras(850, 250, nivel + 1, 1, 8, 1); centrado(350, NOMBRES[nivel], 6, 0); gpu_esperar(); }
    grafico_ver(1, 1); u32 t = leer_csr(mcycle); vestir(); pag = 0;
    memset(mapa, 0, sizeof mapa); memset(mecha, 0, sizeof mecha); memset(enem, 0, sizeof enem); memset(pbul, 0, sizeof pbul); memset(ebul, 0, sizeof ebul); memset(expl, 0, sizeof expl); memset(part, 0, sizeof part); memset(caps, 0, sizeof caps);
    poner(10, 0, MAP_W - 1, T_AGUA); for (s32 r = 9; r < 11; r++) { poner(r, 0, 22, T_TIERRA); poner(r, 122, MAP_W - 1, T_TIERRA); }
    for (u32 k = 0; k < sizeof TRAMOS / 5; k++) { const u8 *p = TRAMOS[k]; if (p[0] == nivel) { poner(p[1], p[2], p[3], p[4]); if (p[1] == 9 && solido(p[4])) poner(10, p[2], p[3], p[4]); } }
    for (s32 c = 10; c < 130; c += 22) for (s32 r = 2; r <= 8; r++) if (mapa[r][c] == T_AIRE) mapa[r][c] = T_PILAR;
    for (u32 k = 0; k < 20; k++) agregar_enemigo(QUIEN[k][0], QUIEN[k][1], QUIEN[k][2]);
    memset(&boss, 0, sizeof boss); boss.x = BOSS_COL * TILE; boss.core_max = boss.core_hp = 34 + nivel * 14; boss.tur_hp[0] = boss.tur_hp[1] = 14 + nivel * 5; boss.cd_tur[0] = 45; boss.cd_tur[1] = 75; boss.cd_core = 90;
    pl_x = 3 * TILE << 8; pl_y = (9 * TILE - 20) << 8; pl_vx = pl_vy = 0; pl_dir = 1; pl_aim = 0; pl_suelo = 1; pl_prone = 0; invuln_t = 60; fire_cd = muzzle_t = shake_t = coyote_t = jbuf_t = drop_t = 0; cam = cam_x = 0; estado_j = JUGANDO; pausa_t = 0; aviso_t = 0;
    while (leer_csr(mcycle) - t < FRECUENCIA / 2 * 3) {}   // Segundo y medio de letrero
}
static u8 sin_musica;
static void ambiente(void) {                               // Voces: 0, la melodia; 1, el bajo; de la 4 a la 6, los efectos. Con el jefe, mas aprisa
    static u8 va; u8 toca = sin_musica || estado_j == FIN_JUEGO ? 0 : 1 + boss.activo; if (toca == va) return;
    va = toca; u32 ms = toca == 2 ? 88 : 112;
    musica(0, toca ? "o5e3gf+2e2" "d3ec2<b2>" "c3de2g2" "f+6r2" "g3ab2>d2<" ">c3<ba2f+2" "g2f+2e2d+2" "e6r2" : 0, ONDA_PULSO, 60, ms);
    musica(1, toca ? "o2e2eee2e2" "d2ddd2d2" "c2ccc2c2" "<b2bbb2b2>" "g2ggg2g2" "a2aaa2a2" "b2bbb2b2" "e2eee2<b2" : 0, ONDA_TRIANGULO, 130, ms);
}
static void nueva_partida(void) { puntos = 0; vidas = 3; kills = 0; pl_arma = W_RIFLE; cargar_nivel(0); }
static void bala_jug(s32 x, s32 y, s32 vx, s32 vy, u32 dmg) { CADA(b, pbul) if (!b->act) { *b = (bala){ x << 8, y << 8, vx, vy, 54, pl_arma, dmg }; return; } }
static void bala_enem(s32 x, s32 y, s32 vx, s32 vy, u32 grande) { CADA(b, ebul) if (!b->act) { *b = (bala){ x << 8, y << 8, vx, vy, 140, grande, 1 }; return; } }
static void disparar(void) {
    if (fire_cd) return;
    s32 x = pl_x >> 8, y = pl_y >> 8, bx = x + (pl_dir ? 13 : 2), by = y + (pl_prone ? 4 : 6), dx = DIR8_X[pl_aim], dy = DIR8_Y[pl_aim];
    if (pl_aim == 2) { bx = x + 8; by = y - 2; } else if (pl_aim == 6) { bx = x + 8; by = y + 18; } else if (pl_aim == 1 || pl_aim == 3) by = y + 1;
    s32 v = pl_arma == W_LASER ? 1480 : pl_arma == W_MGUN ? 1280 : 1120, vx = dx * v, vy = dy * v;
    if (dx && dy) { vx = vx * 72 / 100; vy = vy * 72 / 100; }
    if (pl_arma == W_SPREAD) { for (s32 k = -360; k <= 360; k += 180) bala_jug(bx, by, vx - dy * k, vy + dx * k, 2); fire_cd = 12; }        // Abanico de cinco
    else if (pl_arma == W_LASER) { bala_jug(bx, by, vx, vy, 3); bala_jug(bx - dx * 5, by - dy * 5, vx, vy, 3); fire_cd = 11; }
    else if (pl_arma == W_MGUN) { bala_jug(bx, by, vx, vy, 2); fire_cd = 6; }
    else { bala_jug(bx, by, vx, vy, 1); fire_cd = 10; }
    muzzle_t = 3; sonar(4, pl_arma == W_LASER ? ONDA_SENO : ONDA_PULSO, 84 - pl_arma * 4, 50, 80, -20);
}
static void apuntado(s32 sx, s32 sy, s32 tx, s32 ty, s32 v, u32 grande) {
    s32 dx = tx - sx, dy = ty - sy, ax = iabs(dx), ay = iabs(dy), m = ax > ay ? ax + (ay >> 1) : ay + (ax >> 1); if (m < 1) m = 1;
    bala_enem(sx, sy, dx * v / m, dy * v / m, grande);
}
static void matar_jugador(void) {
    if (invuln_t) return;
    estallar((pl_x >> 8) + 8, (pl_y >> 8) + 10, 0); sonar(6, ONDA_CUADRADA, 64, 90, 500, -30); estado_j = MUERTO; pausa_t = 48; pl_arma = W_RIFLE;
}
static u8 hay_piso_col(s32 col, s32 r) {
    if ((u32)col >= MAP_W) return 0;
    for (r = r < 0 ? 0 : r; r < MAP_H; r++) { if (es_piso(mapa[r][col])) return 1; if (mapa[r][col] == T_AGUA) return 0; }
    return 0;
}
static u8 izq, der, arr, aba, salto, tiro;
static u32 golpe(s32 vx, s32 vy, u32 abajo) {              // Si hace eso, en cuantos cuadros le da algo; 46 si nada
    s32 x = pl_x, piso = pl_y - (pl_prone ? 2560 : 0), y = piso, h = abajo ? 10 : 20; if (!pl_suelo) piso = 1 << 20;
    if (abajo) y = piso = y + 2560;
    for (s32 t = 2; t < 46; t += 2) {
        x += 2 * vx; if (vy || !pl_suelo) { y += 2 * vy + 50; vy += 100; if (y > piso) { y = piso; vy = 0; } }
        CADA(b, ebul) if (b->act) { s32 bx = (b->x + b->vx * t - x) >> 8, by = (b->y + b->vy * t - y) >> 8; if (bx > 0 && bx < 16 && by > 0 && by < h + 2) return t; }
        CADA(e, enem) if (e->vivo && e->tipo != EN_POD) { s32 ex = (e->x + (e->tipo ? 0 : e->vx * t) - x) >> 8, ey = (e->y - y) >> 8; if (ex > -14 && ex < 14 && ey > -19 && ey < h) return t; }
    }
    return 46;
}
static void piloto(void) {
    izq = der = arr = aba = salto = tiro = 0;
    s32 x = pl_x >> 8, y = pl_y >> 8, pc = (x + 8) >> 4, pr = (y + pl_alto() - 1) >> 4; u8 caza = 0;
    s32 meta = boss.x - 104;
    CADA(k, caps) if (k->act && iabs((k->x >> 8) - x) < 110) { meta = k->x >> 8; caza = 1; break; }
    if (boss.activo && !caza) { meta = boss.x - 108 + (cuadro >> 5 & 1 ? 16 : -12); if (x < meta - 6) der = 1; else if (x > meta + 6) izq = 1; }
    else if (x < meta - 4) der = 1; else if (x > meta + 4) izq = 1;
    if (der && pl_suelo) { s32 c = (x + 18) >> 4; if (!hay_piso_col(c, pr - 1) || solido(mapa_en(pr, c)) || (mecha[pc] && mecha[pc] < 8)) salto = 1; }
    if (izq && pl_suelo && !hay_piso_col((x - 4) >> 4, pr - 1)) izq = 0;
    s32 v = der ? 430 : izq ? -430 : 0, s = pl_suelo ? 0 : pl_vy;          // Seguir, saltar, agacharse, frenar o regresar: lo que mas tarde en doler
    u32 que = 0, mejor_t = golpe(v, salto ? -1040 : s, 0);
    if (mejor_t < 46) for (u32 i = 0; i < 5; i++) {
        static const u8 PRUEBA[5] = { 2, 3, 1, 4, 5 }; u32 k = PRUEBA[i];
        if ((k & 1 ? k != 3 : k == 2) && (!pl_suelo || (k == 2 && mecha[pc]))) continue;
        u32 t = golpe(k > 3 ? (v >= 0 ? -430 : 430) : k > 1 ? 0 : v, k == 1 || k == 5 ? -1040 : s, k == 2); if (t > mejor_t) { mejor_t = t; que = k; }
    }
    if (que == 1 || que == 5) salto = 1; else if (que) salto = 0;
    if (que == 2) aba = 1;
    if (que == 2 || que == 3) der = izq = 0;
    if (que > 3) { izq = v >= 0; der = !izq; }
    s32 tx = 0, ty = 0, mejor = 210; u8 hay = 0;           // A quien apuntarle: el halcon, el mas cercano, o el jefe
    CADA(e, enem) if (e->vivo) {
        s32 ex = (e->x >> 8) + 7, ey = (e->y >> 8) + 8; if (ex < cam_x - 8 || ex > cam_x + VISTA + 16) continue;
        s32 d = iabs(ex - x - 8) + iabs(ey - y - 8); if (e->tipo == EN_POD) d -= 70;
        if (d < mejor) { mejor = d; tx = ex; ty = ey; hay = 1; }
    }
    if (boss.activo && !boss.muriendo && (!hay || mejor > 70)) { hay = 1; u32 k = boss.tur_hp[0] > 0 ? 0 : boss.tur_hp[1] > 0 ? 1 : 2; if (k && pl_suelo && y < 112) drop_t = 10; tx = boss.x + 12; ty = k == 0 ? 88 : k == 1 ? 122 : 140; }
    if (hay) { tiro = 1; pl_aim = elegir_dir8(tx - x - 8, ty - y - 8); if (DIR8_X[pl_aim]) pl_dir = DIR8_X[pl_aim] > 0; }
}
static void teclas(void) {                                 // Una terminal no avisa cuando sueltas una tecla: cada una dura un rato
    static u8 escape;
    while (UART_ESTADO & 2) {
        u32 c = UART_DATO; rng ^= leer_csr(mcycle) ^ c << 5; if (!rng) rng = 1;
        if (escape == 1) { escape = c == '[' ? 2 : 0; continue; }
        if (escape == 2) { escape = 0; if (c < 'A' || c > 'D') continue; c = "wsda"[c - 'A']; }
        if (c == 27) { escape = 1; continue; }
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == 'p') modo_auto ^= 1;
        else if (c == 't') autofire ^= 1;
        else if (c == 'n') cargar_nivel(nivel + 1);
        else if (c == 'r') nueva_partida();
        else if (c == 'm') sin_musica ^= 1;
        else if (c == 'a' || c == 'd' || c == 'w' || c == 's' || c == 'c' || c == ' ' || c == 'k' || c == 'f' || c == 'j') {
            modo_auto = 0;
            if (c == 'a') { izq_t = izq_t ? 9 : 14; der_t = 0; aba_t = pl_suelo ? 0 : aba_t; } else if (c == 'd') { der_t = der_t ? 9 : 14; izq_t = 0; aba_t = pl_suelo ? 0 : aba_t; }
            else if (c == 's') { aba_t = aba_t ? 9 : 14; arr_t = 0; if (pl_suelo) izq_t = der_t = 0; }
            else {                                         // Al apretar otra tecla, Windows deja de repetir la de correr: se sostiene un rato
                u32 t = c == ' ' || c == 'k' ? 40 : 24; if (izq_t) izq_t = t; if (der_t) der_t = t;
                if (c == 'w') { arr_t = arr_t ? 9 : 24; aba_t = 0; } else if (c == 'c') drop_t = 10; else if (c == 'f' || c == 'j') { tiro_t = 24; if (arr_t) arr_t = 24; if (aba_t) aba_t = 24; }
                else if (aba_t) drop_t = 10; else jbuf_t = 8;
            }
        }
    }
}
static void mover_jugador(void) {
    if (modo_auto) { piloto(); if (salto) jbuf_t = 3; }
    else { izq = izq_t != 0; der = der_t != 0; arr = arr_t != 0; aba = aba_t != 0; tiro = tiro_t || autofire; if (izq_t) izq_t--; if (der_t) der_t--; if (arr_t) arr_t--; if (aba_t) aba_t--; if (tiro_t) tiro_t--; }
    u32 tierra = pl_suelo && aba && !izq && !der;
    if (tierra != pl_prone) pl_y += tierra ? 2560 : -2560;
    pl_prone = tierra;
    if (!modo_auto) {
        if (der) pl_dir = 1; else if (izq) pl_dir = 0;
        pl_aim = arr ? (der ? 1 : izq ? 3 : 2) : aba && !pl_suelo ? (der ? 7 : izq ? 5 : 6) : pl_dir ? 0 : 4;
    }
    pl_vx = pl_prone ? 0 : der ? 430 : izq ? -430 : 0;
    if (pl_vx && !modo_auto) pl_dir = pl_vx > 0;
    if (jbuf_t && (pl_suelo || coyote_t)) { if (pl_prone) { pl_prone = 0; pl_y -= 2560; } pl_vy = -1040; pl_suelo = coyote_t = jbuf_t = 0; sonar(6, ONDA_TRIANGULO, 52, 130, 140, 12); }
    if (tiro) disparar();
    s32 h = pl_alto(); pl_x += pl_vx; if (pl_x < cam_x << 8) pl_x = cam_x << 8; if (pl_x > (boss.x - 16) << 8) pl_x = (boss.x - 16) << 8;
    s32 x0 = (pl_x >> 8) + 2, x1 = x0 + 11, y0 = (pl_y >> 8) + 2, y1 = (pl_y >> 8) + h - 2;
    if (pl_vx && y1 >= 0) { s32 c = (pl_vx > 0 ? x1 : x0) >> 4; for (s32 r = (y0 < 0 ? 0 : y0) >> 4; r <= y1 >> 4; r++) if (solido(mapa_en(r, c))) { pl_x = (pl_vx > 0 ? c * TILE - 14 : (c + 1) * TILE - 2) << 8; break; } }
    u8 era = pl_suelo; s32 pies = (pl_y >> 8) + h; pl_vy += 50; if (pl_vy > 1100) pl_vy = 1100; pl_y += pl_vy; pl_suelo = 0;
    x0 = (pl_x >> 8) + 2; x1 = x0 + 11; y1 = (pl_y >> 8) + h - 1;
    if (pl_vy >= 0 && y1 >= 0) {
        s32 r = y1 >> 4;
        for (s32 c = x0 >> 4; c <= x1 >> 4; c++) {
            u32 t = mapa_en(r, c); if (t == T_AGUA) { matar_jugador(); return; }
            if (solido(t) || (plataforma(t) && !drop_t && pies <= r * TILE + 5)) { pl_y = (r * TILE - h) << 8; pl_vy = 0; pl_suelo = 1; break; }
        }
    }
    if (era && !pl_suelo && pl_vy >= 0) coyote_t = 6;
    if ((pl_y >> 8) > MUNDO_H + 8) matar_jugador();
}
static void balas_jugador(void) {
    CADA(b, pbul) if (b->act) {
        b->act--; b->x += b->vx; b->y += b->vy; s32 bx = b->x >> 8, by = b->y >> 8;
        if (bx < cam_x - 8 || bx > cam_x + VISTA + 8 || by < -16 || by > MUNDO_H) { b->act = 0; continue; }
        if (solido(mapa_en(by >> 4, bx >> 4))) { chispas(bx, by, C_FUEGO + 10, 2); b->act = 0; continue; }
        CADA(e, enem) if (e->vivo) {
            s32 ex = e->x >> 8, ey = e->y >> 8; if (bx < ex - 2 || bx > ex + 17 || by < ey - 2 || by > ey + 19) continue;
            e->hp -= b->dmg; e->flash = 3; if (b->tipo != W_LASER) b->act = 0; else chispas(bx, by, C_LASER + 2, 1);
            if (e->hp <= 0) {
                e->vivo = 0; kills++; puntos += e->tipo == EN_TURRET ? 300 : 150; estallar(ex + 8, ey + 8, e->tipo == EN_TURRET);
                if (e->tipo == EN_POD) CADA(k, caps) if (!k->act) { static const u8 CICLO[3] = { W_SPREAD, W_LASER, W_MGUN }; k->x = ex << 8; k->y = ey << 8; k->vx = 180; k->vy = -420; k->act = 1; k->suelo = 0; k->arma = CICLO[(kills + nivel) % 3]; break; }
            }
            if (!b->act) break;
        }
        if (!b->act || !boss.activo || bx < boss.x || bx > boss.x + 34) continue;
        b->act = 0; u32 k = by >= 76 && by <= 100 ? 0 : by >= 110 && by <= 134 ? 1 : 2;
        if (k < 2 && boss.tur_hp[k] > 0) { boss.tur_hp[k] -= b->dmg; boss.flash_t[k] = 3; if (boss.tur_hp[k] <= 0) { boss.tur_hp[k] = 0; puntos += 1000; estallar(boss.x + 10, 88 + (s32)k * 32, 1); } }
        else if (by >= 128 && by <= 160 && !boss.muriendo) {       // Con una torreta viva, el nucleo casi no siente
            boss.core_hp -= boss.tur_hp[0] > 0 || boss.tur_hp[1] > 0 ? 1 : b->dmg; boss.flash_c = 3; chispas(bx, by, C_FUEGO + 10, 3);
            if (boss.core_hp <= 0) { boss.core_hp = 0; boss.muriendo = 1; boss.muerte_t = 0; memset(ebul, 0, sizeof ebul); estallar(boss.x + 14, 140, 1); }
        } else chispas(bx, by, C_FUEGO + 10, 2);
    }
}
static void mover_enemigos(void) {
    s32 x = pl_x >> 8, y = pl_y >> 8, h = pl_alto();
    CADA(e, enem) if (e->vivo) {
        if (e->flash) e->flash--;
        s32 ex = e->x >> 8, ey = e->y >> 8; if (ex > cam_x + VISTA + 32 || ex < cam_x - 40) continue;
        if (e->tipo == EN_POD) { e->x += e->vx; u32 t = cuadro + (e - enem) * 9; s32 s = t & 32 ? 32 - (s32)(t & 31) : (s32)(t & 31); e->y = ((2 * TILE << 8) + (s << 7)); if ((e->x >> 8) > boss.x - 24) e->vivo = 0; continue; }
        if (e->tipo == EN_RUNNER) {
            e->x += e->vx; e->vy += 48; if (e->vy > 900) e->vy = 900; e->y += e->vy;
            s32 by = (e->y >> 8) + 19, cx = (e->x >> 8) + 8;
            if (e->vy >= 0 && es_piso(mapa_en(by >> 4, cx >> 4))) { e->y = ((by >> 4) * TILE - 20) << 8; e->vy = 0; if (!hay_piso_col((cx - 6) >> 4, (by >> 4) - 1)) e->vy = -780; }       // Salta los fosos
            if ((e->y >> 8) > MUNDO_H + 10) { e->vivo = 0; continue; }
        } else if (e->cd) e->cd--;
        else { apuntado(ex + 8, ey + 7, x + 8, y + h / 2, e->tipo == EN_TURRET ? 440 : 480, 0); e->cd = 68 - nivel * 10 + (rand_u32() & 23); }
        ex = e->x >> 8; ey = e->y >> 8; if (x + 13 > ex + 2 && x + 3 < ex + 14 && y + h > ey + 2 && y < ey + 18) { matar_jugador(); return; }
    }
    if (!boss.activo && cuadro % (260 - nivel * 50) == 0) { s32 c = (cam_x + VISTA + 20) >> 4; if (c < 124 && es_piso(mapa_en(9, c))) agregar_enemigo(c, 8, EN_RUNNER); }       // Refuerzos
    if (boss.activo && !boss.muriendo) {
        if (boss.flash_c) boss.flash_c--;
        for (u32 k = 0; k < 2; k++) {
            if (boss.flash_t[k]) boss.flash_t[k]--;
            if (boss.tur_hp[k] <= 0) continue;
            if (boss.cd_tur[k]) boss.cd_tur[k]--; else { apuntado(boss.x + 2, 88 + k * 32, x + 8, y + h / 2, 460 + nivel * 40, 1); boss.cd_tur[k] = 58 - nivel * 8 + (rand_u32() & 15); }
        }
        if (boss.cd_core) boss.cd_core--; else { bala_enem(boss.x + 2, 140, -420, -140, 1); bala_enem(boss.x + 2, 140, -460, 0, 1); bala_enem(boss.x + 2, 140, -420, 110, 1); boss.cd_core = 88 - nivel * 12; }
    }
    CADA(b, ebul) if (b->act) {
        b->act--; b->x += b->vx; b->y += b->vy; s32 bx = b->x >> 8, by = b->y >> 8;
        if (bx < cam_x - 8 || bx > cam_x + VISTA + 8 || by < -8 || by > MUNDO_H) { b->act = 0; continue; }
        if (bx >= x + 3 && bx <= x + 13 && by >= y + 2 && by <= y + h - 1) { b->act = 0; matar_jugador(); return; }
    }
}
static void paso(void) {
    u8 *const RELOJES[] = { &invuln_t, &fire_cd, &muzzle_t, &shake_t, &coyote_t, &jbuf_t, &drop_t, &aviso_t }; for (u32 k = 0; k < 8; k++) if (*RELOJES[k]) --*RELOJES[k];
    CADA(e, expl) if (e->act && ++e->t >= (e->grande ? 24 : 16)) e->act = 0;
    CADA(p, part) if (p->vida) { p->vida--; p->x += p->vx; p->y += p->vy; p->vy += 42; }
    if (puntos > record) record = puntos;
    if (estado_j == FIN_JUEGO) { if (!--pausa_t) nueva_partida(); return; }
    if (estado_j == MUERTO) {
        if (pausa_t) { pausa_t--; return; }
        if (vidas < 2) { musica(6, "e3d3c3<b9.", ONDA_PULSO, 90, 130); estado_j = FIN_JUEGO; pausa_t = 200; return; }
        vidas--; s32 x = cam_x + 36; if (x > (BOSS_COL - 8) * TILE) x = (BOSS_COL - 8) * TILE;
        pl_x = x << 8; pl_y = 2 * TILE << 8; pl_vx = pl_vy = 0; pl_suelo = pl_prone = 0; invuln_t = 110; estado_j = JUGANDO; return;
    }
    if (boss.muriendo) {
        if (++boss.muerte_t < 130) { if (!(boss.muerte_t & 7) && boss.muerte_t < 100) estallar(boss.x + 6 + rand_u32() % 36, 64 + rand_u32() % 80, 1); return; }
        puntos += 5000; cargar_nivel(nivel + 1); return;
    }
    s32 pc = ((pl_x >> 8) + 8) >> 4;                       // Los puentes se encienden al pasar
    for (s32 c = 0; c < MAP_W; c++) {
        if (mapa[9][c] == T_BRIDGE && !mecha[c] && pc >= c) mecha[c] = 18;
        if (mecha[c] && !--mecha[c]) { mapa[9][c] = T_AIRE; estallar(c * TILE + 8, 9 * TILE + 6, 1); }
    }
    mover_jugador(); if (estado_j) return;
    s32 meta = pl_x - (VISTA / 3 << 8), tope = (MAP_W * TILE - VISTA) << 8; if (meta > tope) meta = tope;
    if (meta > cam) cam += (meta - cam + 7) >> 3;
    cam_x = cam >> 8; if (cam_x + VISTA >= boss.x - 16 && !boss.activo) { boss.activo = 1; aviso_t = 150; }
    s32 x = pl_x >> 8, y = pl_y >> 8;
    CADA(k, caps) if (k->act) {
        if (!k->suelo) { k->x += k->vx; k->vy += 32; k->y += k->vy; s32 cy = (k->y >> 8) + 10, cx = (k->x >> 8) + 6; if (k->vy > 0 && es_piso(mapa_en(cy >> 4, cx >> 4))) { k->y = ((cy >> 4) * TILE - 10) << 8; k->suelo = 1; } if ((k->y >> 8) > MUNDO_H + 12) { k->act = 0; continue; } }
        if (iabs(x + 2 - (k->x >> 8)) < 14 && iabs(y + pl_alto() / 2 - (k->y >> 8) - 5) < 14) { u32 antes = puntos / 10000; musica(6, "o5eb>e3.", ONDA_CUADRADA, 60, 60); pl_arma = k->arma; k->act = 0; puntos += 500; if (puntos / 10000 > antes) vidas++; chispas(x + 8, y + 6, C_LASER + 4, 6); }
    }
    balas_jugador(); mover_enemigos();
}

int main(void) {
    grafico_esperar(); video_modo(1); rng = AZAR | 1; pantalla_formato(90, 1, 0, 0); pantalla_lugar(280, ALTO - 16);
    grafico_ver(0, 1); gpu_llenar(0, ANCHO, ALTO, 0); personas(); cosas(); nueva_partida();
    pantalla_cursor(0, 0); for (const char *s = "A/D correr  W/S apuntar  Espacio saltar  F disparar  T auto  P piloto  N nivel  M musica"; *s; s++) pantalla_car(*s);
    for (;;) {
        teclas(); paso(); ambiente();
        for (u32 k = 0; k < 8; k++) GRAFICO_PALETA[C_AGUA + k] = AGUA[nivel][(k + (cuadro >> 2)) & 7];
        u32 pul = cuadro & 16 ? 31 - (cuadro & 31) : cuadro & 15; for (u32 k = 0; k < 8; k++) GRAFICO_PALETA[C_NUCLEO + k] = mezcla(mezcla(0x500010, 0xFF2858, pul / 15.0f), 0xFFE0E0, k / 9.0f);
        dibujar();
        DISPLAY = bcd(puntos); LEDS = muzzle_t || boss.muriendo ? 15 : (1u << (vidas > 4 ? 4 : vidas)) - 1;
        gpu_esperar(); grafico_ver(pag, 1); pag ^= 1; cuadro++;
    }
}
