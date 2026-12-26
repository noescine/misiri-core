// tetris: Tetris a 1280x720 y 60 cuadros por segundo, dibujado con la GPU. Para MISIRI (60 MHz)
// A/D o flechas: mover     W/X/arriba: girar     Z: girar al reves     S/abajo: bajar     Espacio: caer
// C: guardar la pieza      P: piloto automatico  R: reiniciar          M: con o sin musica
//
// El fondo se calcula una vez y se mueve solo, cambiando la paleta. El pozo con sus bloques fijos se guarda aparte en la DDR3 y
// en cada cuadro se copia de un jalon; encima van la pieza, su sombra, las chispas y los letreros.
#pragma GCC optimize("Os")
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, T = 32, COLS = 10, FILAS = 20, POZO_X = 480, POZO_Y = 36, BORDE = 8 };
enum { DIBUJOS = 3, FONDO = 4, PILA = 5 };                 // Paginas de la DDR3: bloques y letras, el fondo, y el pozo con lo ya puesto
enum { C_NEGRO = 1, C_REJA, C_MARCO, C_BRILLO, C_BLANCO, C_DESTELLO, C_PIEZAS = 16, C_GRIS = 72, C_LETRAS = 80, C_FONDO = 128, C_VIDRIO = 192 };

static const u32 PIEZAS[7][3] = {                          // Color, luz y sombra: I, O, T, S, Z, J, L
    { 0x00D4F0, 0x8AF6FF, 0x00587A }, { 0xF2CC00, 0xFFFF88, 0x7C5A00 }, { 0xB436FF, 0xE29CFF, 0x4E0E80 }, { 0x26DA48, 0x90FFA6, 0x0A5A1A },
    { 0xF22E38, 0xFF949A, 0x740810 }, { 0x2A66FF, 0x90B6FF, 0x0C2478 }, { 0xFF8618, 0xFFC67E, 0x7C3600 },
};
static const u16 FORMAS[7][4] = {                          // Cajas de 4x4: el bit 15 es (0,0) y el 0, (3,3)
    { 0x0F00, 0x2222, 0x00F0, 0x4444 }, { 0x6600, 0x6600, 0x6600, 0x6600 }, { 0x4E00, 0x4640, 0x0E40, 0x4C40 }, { 0x6C00, 0x4620, 0x06C0, 0x8C40 },
    { 0xC600, 0x2640, 0x0C60, 0x4C80 }, { 0x8E00, 0x6440, 0x0E20, 0x44C0 }, { 0x2E00, 0x4460, 0x0E80, 0xC440 },
};
static const u8 GRAVEDAD[15] = { 48, 40, 34, 28, 22, 18, 14, 12, 10, 8, 6, 5, 4, 3, 2 };     // Cuadros por renglon, segun el nivel
static const u32 CIELOS[8][2] = {                          // Los dos colores del fondo: cambian con el nivel
    { 0x081030, 0x2048A0 }, { 0x100828, 0x7030A8 }, { 0x041C24, 0x108888 }, { 0x200810, 0xA83048 }, { 0x061C10, 0x208850 }, { 0x201004, 0xB06820 }, { 0x140828, 0xB030A0 }, { 0x101820, 0x6080A8 },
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

// ---- La partida
static u8  tablero[FILAS][COLS], sim_tab[FILAS][COLS];
static u8  cola[14], pieza, rot, hold_usado, esc_st, modo_auto, ia_listo, ia_rot_obj, ia_tick;
static s8  hold_pieza;
static s32 px, py, ia_x_obj;
static u32 cola_idx, puntos, record, lineas, nivel, cuadro, rng, grav_t, lock_t, giros, flash_t, flash_mask, gameover_t, combo, seguidas;
// ---- Lo que se ve
enum { LIMPIAR = 26, MAX_CHISPAS = 220, DURA_LETRERO = 60 };
static struct { float x, y, vx, vy; u8 color, vida; } chispas[MAX_CHISPAS];
static float ver_x, ver_y, golpe; static u32 pag, sucio_pila, sucios[2], n_chispa, letrero_t, estela_t; static u32 estela_col, estela_color; static s32 estela_y, estela_fin; static const char *letrero; static u8 puntos_[1280] __attribute__((aligned(4)));

static u32 rand_u32(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static float azar(void) { return (float)(s32)(rand_u32() & 0xFFFF) * (1 / 65536.0f); }
static float seno(float a) {
    a *= 0.15915494f; a -= (float)(s32)(a < 0 ? a - 0.5f : a + 0.5f);
    float y = a * (8.0f - 16.0f * __builtin_fabsf(a));
    return y * (0.775f + 0.225f * __builtin_fabsf(y));
}
static u8 celda_forma(u32 p, u32 r, s32 fr, s32 fc) { return FORMAS[p][r & 3] >> (15 - (fr * 4 + fc)) & 1; }

static void chispa(float x, float y, float fuerza, u32 color) {
    if (++n_chispa >= MAX_CHISPAS) n_chispa = 0;
    chispas[n_chispa].x = x; chispas[n_chispa].y = y; chispas[n_chispa].color = color; chispas[n_chispa].vida = 24 + (rand_u32() & 31);
    chispas[n_chispa].vx = (azar() - 0.5f) * fuerza; chispas[n_chispa].vy = (azar() - 0.75f) * fuerza;
}
static void anunciar(const char *s) { letrero = s; letrero_t = DURA_LETRERO; }

// ---- Lo que se oye. Voces: 0, la melodia; 1, los acordes, nota por nota; 2, el bajo; 3, la bateria; de la 4 a la 7, los efectos
static u8 sin_musica;
static void tocar_musica(u32 si) {
#define CM  "cg>e-<gcg>e-<gcg>e-<gcg>e-<g"
#define LAB "<a->e->c<e-<a->e->c<e-<a->e->c<e-<a->e->c<e-"
#define MIB "e-b->g<b-e-b->g<b-e-b->g<b-e-b->g<b-"
#define SIB "<b->f>d<f<b->f>d<f<b->f>d<f<b->f>d<f"
#define FAM "f>c<a->c<f>c<a->c<f>c<a->c<f>c<a->c<"
#define SOL "<g>dbd<g>dbd<g>dbd<g>dbd"
#define BAJO(n) n "2" n "2>" n "2<" n "2" n "2" n "2>" n "2<" n "2"
    static const char *const PARTES[4] = {
        "o5g4e-2f2g4b-4" "a-6g2e-4c4" "e-4g4b-6a-2" "f8d4r4" "e-4d2c2g4>c4<" ">c6<b-2a-4e-4" "a-4g2f2a-4>c4<" "b6g2d4r4"
        "c4e-4a-6g2" "f4b-4>d6<b-2" ">e-6d2c4<g4" ">c8<r8" "a-4g4f4e-4" "d4f4b-6a-2" "g4f4e-4d4" "<b4>d4g8",
        CM LAB MIB SIB CM LAB FAM SOL LAB SIB CM CM LAB SIB SOL SOL,
        "o2" BAJO("c") BAJO("a-") BAJO("e-") BAJO("b-") BAJO("c") BAJO("a-") BAJO("f") BAJO("g")
        BAJO("a-") BAJO("b-") BAJO("c") BAJO("c") BAJO("a-") BAJO("b-") BAJO("g") BAJO("g"),
        "o4cr3o7cr1o9cr1o4crcr1o7cr1o9cr1" };
    static const u8 COMO[4][2] = { { ONDA_CUADRADA, 44 }, { ONDA_PULSO, 26 }, { ONDA_TRIANGULO, 130 }, { ONDA_RUIDO, 34 } };
    for (u32 k = 0; k < 4; k++) musica(k, si && !sin_musica ? PARTES[k] : 0, COMO[k][0], COMO[k][1], 108);
}

static void bloque(u32 en, s32 x, s32 y, u32 cual) { gpu_copiar(GPU_LUGAR(DIBUJOS, cual * T, 0), GPU_LUGAR(en, x, y), T, T, GPU_TRANSPARENTE(0)); }
static void ensuciar(void) { sucios[0] = sucios[1] = 14; }     // Los tres tableros, en las dos paginas

static u8 cabe(u32 p, u32 r, s32 x, s32 y) {
    for (s32 fr = 0; fr < 4; fr++) for (s32 fc = 0; fc < 4; fc++) {
        if (!celda_forma(p, r, fr, fc)) continue;
        s32 nx = x + fc, ny = y + fr;
        if (nx < 0 || nx >= COLS || ny >= FILAS || (ny >= 0 && tablero[ny][nx])) return 0;
    }
    return 1;
}
static void llenar_bolsa(u32 pos) {
    for (u32 i = 0; i < 7; i++) cola[pos + i] = i;
    for (u32 i = 6; i > 0; i--) { u32 j = rand_u32() % (i + 1); u8 tmp = cola[pos + i]; cola[pos + i] = cola[pos + j]; cola[pos + j] = tmp; }
}
static u8 siguiente_de_cola(void) {
    u8 p = cola[cola_idx++];
    if (cola_idx >= 7) { for (u32 i = 0; i < 7; i++) cola[i] = cola[i + 7]; llenar_bolsa(7); cola_idx = 0; }
    return p;
}
static void perder(void) { tocar_musica(0); musica(4, "o5g3f+3f3e3e-12.", ONDA_PULSO, 90, 70); gameover_t = 260; if (puntos > record) record = puntos; }
static void sacar_pieza(u8 p) {
    pieza = p; rot = 0; px = 3; py = p == 0 ? -1 : 0;
    grav_t = lock_t = giros = ia_listo = 0; ensuciar();
    ver_x = px * T; ver_y = (py - 1) * T;
    if (!cabe(pieza, rot, px, py)) perder();
}
static void reiniciar_partida(void) {
    memset(tablero, 0, sizeof tablero);
    puntos = lineas = combo = seguidas = 0; nivel = 1; hold_pieza = -1; hold_usado = 0; flash_t = flash_mask = gameover_t = 0; sucio_pila = 1; tocar_musica(1);
    cola_idx = 0; llenar_bolsa(0); llenar_bolsa(7); sacar_pieza(siguiente_de_cola());
}
static void tocar(void) { if (lock_t && giros < 15) { lock_t = 1; giros++; } }              // Moverla en el suelo da otro rato, hasta 15 veces
static u8 mover_pieza(s32 dx, s32 dy) {
    if (!cabe(pieza, rot, px + dx, py + dy)) return 0;
    px += dx; py += dy;
    if (!dy) { tocar(); sonar(5, ONDA_CUADRADA, 76, 26, 40, 0); }
    return 1;
}
static u8 rotar_pieza(s32 delta) {                          // Si topa, prueba a un lado, arriba o abajo, con la tabla del Tetris moderno
    static const s8 CAJA[4][5][2] = { { { 0, 0 } }, { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, -2 }, { 1, -2 } }, { { 0, 0 } }, { { 0, 0 }, { -1, 0 }, { -1, 1 }, { 0, -2 }, { -1, -2 } } };
    static const s8 LARGA[7][2] = { { 0, 0 }, { -1, 0 }, { 1, 0 }, { -2, 0 }, { 2, 0 }, { 0, -1 }, { 0, -2 } };
    u8 nr = (rot + delta) & 3;
    for (u32 k = 0; k < (pieza ? 5 : 7); k++) {
        s32 dx = pieza ? CAJA[rot][k][0] - CAJA[nr][k][0] : LARGA[k][0], dy = pieza ? CAJA[rot][k][1] - CAJA[nr][k][1] : LARGA[k][1];
        if (cabe(pieza, nr, px + dx, py + dy)) { px += dx; py += dy; rot = nr; tocar(); sonar(5, ONDA_PULSO, 72, 50, 80, 8); return 1; }
    }
    return 0;
}
static void fijar_pieza(void) {
    u8 desbordo = 0; sonar(6, ONDA_TRIANGULO, 50, 190, 140, -14);
    for (s32 fr = 0; fr < 4; fr++) for (s32 fc = 0; fc < 4; fc++) if (celda_forma(pieza, rot, fr, fc)) {
        if (py + fr < 0) { desbordo = 1; continue; }
        tablero[py + fr][px + fc] = pieza + 1; bloque(PILA, POZO_X + (px + fc) * T, POZO_Y + (py + fr) * T, pieza);
    }
    if (desbordo) { perder(); return; }
    hold_usado = 0; flash_mask = 0;
    u32 n = 0;
    for (s32 r = 0; r < FILAS; r++) { u8 llena = 1; for (s32 c = 0; c < COLS; c++) if (!tablero[r][c]) { llena = 0; break; } if (llena) { flash_mask |= 1u << r; n++; } }
    if (n) {
        static const char *const NOMBRE[5] = { "", "LINEA", "DOBLE", "TRIPLE", "TETRIS!" };
        static const char *const SUENA[5] = { "", "o5ceg4.", "o5cegb-4.", "o5ceg>ce4.", "o5ceg>ceg>ceg8." };
        musica(4, SUENA[n], ONDA_PULSO, 90, 55); musica(7, "o7c4.", ONDA_RUIDO, 70, 40 * n);
        flash_t = LIMPIAR; anunciar(NOMBRE[n]); golpe = 2.0f + n * 1.5f;
    } else { combo = 0; sacar_pieza(siguiente_de_cola()); }
}
static void completar_limpieza(void) {
    static const u16 TABLA_PTS[5] = { 0, 100, 300, 500, 800 };
    u32 n = 0; s32 dst = FILAS - 1;
    for (s32 src = FILAS - 1; src >= 0; src--) {
        if (flash_mask & 1u << src) n++;
        else { if (dst != src) memcpy(tablero[dst], tablero[src], COLS); dst--; }
    }
    while (dst >= 0) memset(tablero[dst--], 0, COLS);
    u32 gana = TABLA_PTS[n] * nivel + combo * 50 * nivel;
    if (n == 4) { if (seguidas) gana += gana / 2; seguidas = 1; } else seguidas = 0;     // Dos TETRIS seguidos valen la mitad mas
    puntos += gana; if (puntos > record) record = puntos;
    combo++; lineas += n; flash_mask = 0; sucio_pila = 1;
    u32 antes = nivel; nivel = 1 + lineas / 10; if (nivel != antes) { anunciar("NIVEL +"); musica(4, "o5g2>c2e2g2>c8.", ONDA_CUADRADA, 80, 60); }
    sacar_pieza(siguiente_de_cola());
}
static void caida_rapida(void) {
    u32 dist = 0; sonar(7, ONDA_RUIDO, 108, 90, 170, -36);
    estela_y = (py < 0 ? 0 : py) * T; estela_col = 0; estela_color = C_PIEZAS + pieza * 8 + 2;
    while (cabe(pieza, rot, px, py + 1)) { py++; dist++; }
    estela_t = 9; estela_fin = py * T; golpe = 5; ver_x = px * T; ver_y = py * T;
    for (s32 fr = 3, fc = 0; fc < 4; fc++, fr = 3) {        // Polvo donde pega
        while (fr >= 0 && !celda_forma(pieza, rot, fr, fc)) fr--;
        if (fr >= 0) estela_col |= 1u << (px + fc);
        if (fr >= 0) for (u32 k = 0; k < 4; k++) chispa((px + fc + azar()) * T, (py + fr + 1) * T - 3, 5, C_PIEZAS + pieza * 8 + 6);
    }
    puntos += dist * 2; if (puntos > record) record = puntos;
    fijar_pieza();
}
static void usar_hold(void) {
    if (hold_usado) return;
    s8 antes = hold_pieza; hold_pieza = pieza; musica(5, "o5eb3.", ONDA_TRIANGULO, 130, 50);
    sacar_pieza(antes < 0 ? siguiente_de_cola() : antes);
    hold_usado = 1;
}

// ---- El piloto: prueba todos los lugares y escoge el que deja menos altura, menos huecos y menos picos
static s32 ia_mejor(u32 cual) {
    s32 mejor = -10000000;
    for (u32 r = 0; r < 4; r++) for (s32 x = -2; x < COLS; x++) {
        s32 y = cual == 0 ? -1 : 0;
        if (!cabe(cual, r, x, y)) continue;
        while (cabe(cual, r, x, y + 1)) y++;
        memcpy(sim_tab, tablero, sizeof tablero);
        u8 invalida = 0;
        for (s32 fr = 0; fr < 4; fr++) for (s32 fc = 0; fc < 4; fc++) if (celda_forma(cual, r, fr, fc)) { if (y + fr < 0) invalida = 1; else sim_tab[y + fr][x + fc] = 1; }
        if (invalida) continue;
        s32 lin = 0, alt_total = 0, huecos = 0, picos = 0, prev = 0; u32 llenas = 0;
        for (s32 sr = 0; sr < FILAS; sr++) { u8 llena = 1; for (s32 c = 0; c < COLS; c++) if (!sim_tab[sr][c]) { llena = 0; break; } if (llena) { lin++; llenas |= 1u << sr; } }
        for (s32 c = 0; c < COLS; c++) {
            s32 alt = 0, quedan = FILAS - lin;
            for (s32 sr = 0; sr < FILAS; sr++) if (!(llenas >> sr & 1)) { if (sim_tab[sr][c]) { if (!alt) alt = quedan; } else if (alt) huecos++; quedan--; }
            alt_total += alt;
            if (c) picos += alt > prev ? alt - prev : prev - alt;
            prev = alt;
        }
        s32 sc = lin * 760 - alt_total * 51 - huecos * 356 - picos * 18;
        if (sc > mejor) { mejor = sc; ia_rot_obj = r; ia_x_obj = x; }
    }
    return mejor;
}
static void paso_ia(void) {
    static s32 con;
    if (ia_listo < 2) {                                     // Una busqueda por cuadro
        if (!ia_listo) con = hold_usado ? -10000000 : ia_mejor(hold_pieza < 0 ? cola[cola_idx] : (u32)hold_pieza);
        else if (ia_mejor(pieza) + 60 < con) { usar_hold(); return; }                  // La guardada queda mejor
        ia_listo++; ia_tick = 0; return;
    }
    if (++ia_tick < 4) return;
    ia_tick = 0;
    if (rot != ia_rot_obj) { if (!rotar_pieza(1)) ia_rot_obj = rot; }
    else if (px < ia_x_obj) { if (!mover_pieza(1, 0)) ia_x_obj = px; }
    else if (px > ia_x_obj) { if (!mover_pieza(-1, 0)) ia_x_obj = px; }
    else caida_rapida();
}

// ---- Teclas
static void accion(u32 a) {
    modo_auto = 0;
    if (gameover_t) { if (gameover_t < 200) reiniciar_partida(); return; }
    if (flash_t) return;
    if (a == 1) mover_pieza(-1, 0);
    else if (a == 2) mover_pieza(1, 0);
    else if (a == 3) rotar_pieza(1);
    else if (a == 4) rotar_pieza(-1);
    else if (a == 5) { if (mover_pieza(0, 1)) { puntos++; if (puntos > record) record = puntos; grav_t = 0; } else fijar_pieza(); }
    else if (a == 6) caida_rapida();
    else usar_hold();
}
static void leer_uart(void) {
    static const char TECLAS[] = "aj1dl2wix3zq4sk5 6ce7";    // Las letras y, despues, la accion que hacen
    while (UART_ESTADO & 2) {
        u32 c = UART_DATO;
        rng ^= leer_csr(mcycle) ^ c << 7; if (!rng) rng = 1;
        if (esc_st == 1) { esc_st = c == '[' ? 2 : 0; continue; }
        if (esc_st == 2) { esc_st = 0; if (c >= 'A' && c <= 'D') accion("3521"[c - 'A'] - '0'); continue; }
        if (c == 27) { esc_st = 1; continue; }
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == 'p') { modo_auto ^= 1; ia_listo = 0; ensuciar(); }
        else if (c == 'r') reiniciar_partida();
        else if (c == 'm') { sin_musica ^= 1; tocar_musica(!gameover_t); }
        else if (c < '1' || c > '7') for (const char *t = TECLAS; *t; t++) if (*t == (char)c) { while (*t > '7' || *t == ' ') t++; accion(*t - '0'); ensuciar(); break; }
    }
}

// ---- Dibujar
static u32 mezcla(u32 a, u32 b, float t) {
    u32 r = 0, f = (u32)(t * 256);
    for (u32 s = 0; s < 24; s += 8) r |= ((a >> s & 255) * (256 - f) + (b >> s & 255) * f) >> 8 << s;
    return r;
}
static void texto(s32 x, s32 y, const char *s, u32 tam, u32 tono) {       // tono: 0 blanco, 1 dorado, 2 acero
    for (u32 sombra = 1; sombra < 2; sombra--) {
        s32 lx = x + sombra * tam / 2;
        for (const char *p = s; *p; p++, lx += 6 * tam) if (*p != ' ') gpu_copiar(GPU_LUGAR(DIBUJOS, (*p - 32) * 8, 256 + (sombra ? 24 : tono * 8)), GPU_LUGAR(pag, lx, y + sombra * tam / 2), 5, 8, GPU_TRANSPARENTE(0) | GPU_ESCALA(tam));
    }
}
static void numero(s32 x, s32 y, u32 n, u32 cifras, u32 tam, u32 tono) {
    char b[12]; b[cifras] = 0;
    for (u32 k = cifras; k--; n /= 10) b[k] = '0' + n % 10;
    texto(x, y, b, tam, tono);
}
static void mini_pieza(s32 cx, s32 cy, u32 p) {             // Bloques de 24, centrados
    s32 ox = cx - (p < 2 ? 48 : 36), oy = cy - (p ? 24 : 36);
    for (s32 fr = 0; fr < 4; fr++) for (s32 fc = 0; fc < 4; fc++) if (celda_forma(p, 0, fr, fc)) gpu_copiar(GPU_LUGAR(DIBUJOS, p * 24, 64), GPU_LUGAR(pag, ox + fc * 24, oy + fr * 24), 24, 24, 0);
}
static const s16 CUADROS[][4] = { { POZO_X, POZO_Y, COLS * T, FILAS * T }, { 256, 36, 192, 168 }, { 256, 236, 192, 440 }, { 832, 36, 192, 640 } };   // El pozo y los tableros
static void preparar(void) {                               // Todo lo que no cambia se dibuja una vez
    static const u32 FIJOS[7] = { 0, 0x05070F, 0x1C2848, 0x2E4B8E, 0x6CA2FF, 0xFFFFFF, 0x6CF2FF };
    for (u32 k = 0; k < 7; k++) GRAFICO_PALETA[k] = FIJOS[k];
    for (u32 p = 0; p < 8; p++) for (u32 t = 0; t < 8; t++) {
        const u32 GRIS[3] = { 0x606878, 0xA0A8B8, 0x202430 }, *c = p < 7 ? PIEZAS[p] : GRIS;
        GRAFICO_PALETA[C_PIEZAS + p * 8 + t] = t < 4 ? mezcla(c[2], c[0], t / 4.0f) : t < 7 ? mezcla(c[0], c[1], (t - 4) / 2.6f) : mezcla(c[1], 0xFFFFFF, 0.6f);
        static const u32 TINTA[3][2] = { { 0xFFFFFF, 0x88A8E8 }, { 0xFFF8B0, 0xF08010 }, { 0xA0C0F8, 0x5070B0 } };
        if (p < 3) GRAFICO_PALETA[C_LETRAS + p * 8 + t] = mezcla(TINTA[p][0], TINTA[p][1], t / 7.0f);
    }
    // Los bloques: el 0 a 6, las piezas; 7, gris; 8 a 14, la sombra de cada pieza; 15, blanco. Abajo, los mismos de 24 puntos
    for (u32 lado = 32; lado >= 24; lado -= 8) for (s32 y = 0; y < (s32)lado; y++) {
        for (u32 b = 0; b < 16; b++) for (s32 x = 0; x < (s32)lado; x++) {
            s32 m = lado - 1, a = x < y ? x : y, z = m - (x > y ? x : y), d = a < z ? a : z; float t;
            if (d == 0) t = 0.4f;
            else if (d < 5) t = a < z || (a == z && x + y < m) ? 6.4f - d * 0.2f : 0.8f + d * 0.25f;         // El canto: con luz arriba y a la izquierda
            else t = 4.6f - (x + y) * 1.6f / m + ((x - y + 64) % 18 < 3 && x + y < m ? 1.0f : 0);
            if (d == 5 && a <= z) t = 5.8f;
            if (x + y < 14 && x > 2 && y > 2 && x < 9 && y < 9) t = 7;
            t += azar() * 0.7f; u32 c = b < 8 ? C_PIEZAS + b * 8 + (t > 7 ? 7 : (u32)t) : b == 15 ? C_BLANCO : d < 2 ? C_PIEZAS + (b - 8) * 8 + 4 : (x + y) % 6 == 0 ? C_PIEZAS + (b - 8) * 8 + 1 : 0;
            puntos_[b * lado + x] = c;
        }
        grafico_renglon(DIBUJOS, (lado == 24 ? 64 : 0) + y, puntos_, 16 * lado);
    }
    // Las letras: tres tintas y su sombra
    for (u32 tono = 0; tono < 4; tono++) for (u32 y = 0; y < 8; y++) {
        for (u32 k = 0; k < 59 * 8; k++) puntos_[k] = (k & 7) < 5 && LETRAS[k / 8][k & 7] >> y & 1 ? (tono == 3 ? C_NEGRO : C_LETRAS + tono * 8 + y) : 0;
        grafico_renglon(DIBUJOS, 256 + tono * 8 + y, puntos_, 59 * 8);
    }
    // El fondo: ondas de 64 tonos, a la mitad del tamaño; adentro de los tableros, de otros 32 mas oscuros
    for (s32 y = 0; y < ALTO / 2; y++) {
        float fy = y, onda = seno(fy * 0.013f) * 1.5f;
        for (s32 x = 0; x < ANCHO / 2; x++) {
            float fx = x, v = 11 * (seno(fx * 0.011f + onda) + seno(fy * 0.017f + fx * 0.006f) + seno((fx + fy) * 0.008f + 2)) + 32 + azar() * 1.5f;
            u32 c = (u32)(v + 64) & 63, dentro = 0;
            for (u32 k = 0; k < 4; k++) if (x * 2 >= CUADROS[k][0] && x * 2 < CUADROS[k][0] + CUADROS[k][2] && y * 2 >= CUADROS[k][1] && y * 2 < CUADROS[k][1] + CUADROS[k][3]) dentro = 1;
            puntos_[x] = dentro ? C_VIDRIO + c / 2 : C_FONDO + c;
        }
        grafico_renglon(PILA, y, puntos_, ANCHO / 2);
    }
    gpu_copiar(GPU_LUGAR(PILA, 0, 0), GPU_LUGAR(FONDO, 0, 0), ANCHO / 2, ALTO / 2, GPU_ESCALA(2));
    for (u32 k = 0; k < 4; k++) {                          // Los marcos, con su canto claro
        s32 x = CUADROS[k][0], y = CUADROS[k][1], w = CUADROS[k][2], h = CUADROS[k][3];
        for (s32 d = 1; d <= BORDE; d++) {
            u32 c = d == 1 || d == BORDE ? C_NEGRO : d == 3 ? C_BRILLO : C_MARCO, s = d > 3 && d < BORDE ? C_REJA : c;
            gpu_llenar(GPU_LUGAR(FONDO, x - d, y - d), w + d * 2, 1, c); gpu_llenar(GPU_LUGAR(FONDO, x - d, y - d), 1, h + d * 2, c);
            gpu_llenar(GPU_LUGAR(FONDO, x - d, y + h + d - 1), w + d * 2, 1, s); gpu_llenar(GPU_LUGAR(FONDO, x + w + d - 1, y - d), 1, h + d * 2, s);
        }
    }
    for (u32 c = 1; c < COLS; c++) gpu_llenar(GPU_LUGAR(FONDO, POZO_X + c * T, POZO_Y), 1, FILAS * T, C_REJA);
    for (u32 r = 1; r < FILAS; r++) gpu_llenar(GPU_LUGAR(FONDO, POZO_X, POZO_Y + r * T), COLS * T, 1, C_REJA);
    pag = FONDO;
    texto(304, 48, "HOLD", 4, 2); texto(880, 48, "NEXT", 4, 2);
    texto(268, 250, "PUNTOS", 2, 2); texto(268, 326, "RECORD", 2, 2); texto(268, 402, "LINEAS", 2, 2); texto(268, 478, "NIVEL", 2, 2);
    gpu_copiar(GPU_LUGAR(FONDO, 0, 0), GPU_LUGAR(0, 0, 0), ANCHO, ALTO, 0); gpu_copiar(GPU_LUGAR(FONDO, 0, 0), GPU_LUGAR(1, 0, 0), ANCHO, ALTO, 0); gpu_copiar(GPU_LUGAR(FONDO, 0, 0), GPU_LUGAR(PILA, 0, 0), ANCHO, ALTO, 0);
    pag = 0;
    pantalla_formato(116, 1, 0, 0); pantalla_lugar(176, ALTO - 20);
    pantalla_cursor(0, 0);
    for (const char *s = "A/D: mover   W/Z: girar   S: bajar   Espacio: caer   C: guardar   P: piloto automatico   R: reiniciar   M: musica"; *s; s++) pantalla_car(*s);
}
static void animar_fondo(void) {                           // Las ondas caminan y cambian de color sin volver a pintarlas
    static float a[6]; static u32 fase;
    if (cuadro & 1) return;
    u32 meta[2] = { CIELOS[(nivel - 1) & 7][0], CIELOS[(nivel - 1) & 7][1] }, col[2] = { 0, 0 };
    for (u32 k = 0; k < 6; k++) { float m = meta[k / 3] >> k % 3 * 8 & 255; a[k] += (m - a[k]) * 0.03f; col[k / 3] |= (u32)a[k] << k % 3 * 8; }
    fase++;
    for (u32 k = 0; k < 64; k++) {
        s32 d = ((k * 4 + fase) & 255) - 128; if (d < 0) d = -d;
        float t = d / 128.0f; u32 c = mezcla(col[0], col[1], t * t * (3 - 2 * t));
        GRAFICO_PALETA[C_FONDO + k] = c; if (!(k & 1)) GRAFICO_PALETA[C_VIDRIO + k / 2] = c >> 2 & 0x3F3F3F;
    }
}
static void dibujar_pila(void) {                           // El pozo con los bloques ya puestos: solo cuando cambia
    static s32 antes; s32 r0 = 0;                          // Desde el renglon mas alto que estuvo o esta ocupado
    while (r0 < FILAS - 1) { u32 hay = 0; for (s32 c = 0; c < COLS; c++) hay |= tablero[r0][c]; if (hay) break; r0++; }
    s32 desde = antes < r0 ? antes : r0; antes = r0 > 4 ? r0 - 4 : 0;
    gpu_copiar(GPU_LUGAR(FONDO, POZO_X, POZO_Y + desde * T), GPU_LUGAR(PILA, POZO_X, POZO_Y + desde * T), COLS * T, (FILAS - desde) * T, 0);
    for (s32 r = r0; r < FILAS; r++) for (s32 c = 0; c < COLS; c++) if (tablero[r][c]) bloque(PILA, POZO_X + c * T, POZO_Y + r * T, tablero[r][c] - 1);
    sucio_pila = 0;
}
static void dibujar_lado(u32 k) {                          // 1: la guardada; 2: los numeros; 3: las que siguen
    gpu_copiar(GPU_LUGAR(FONDO, CUADROS[k][0], CUADROS[k][1]), GPU_LUGAR(pag, CUADROS[k][0], CUADROS[k][1]), CUADROS[k][2], CUADROS[k][3], 0);
    if (k == 1) { if (hold_pieza >= 0) mini_pieza(352, 136, hold_pieza); return; }
    if (k == 3) { for (u32 i = 0; i < 5; i++) mini_pieza(928, 140 + i * 112, cola[cola_idx + i]); return; }
    numero(268, 272, puntos, 7, 4, 0); numero(268, 348, record, 7, 4, 1); numero(268, 424, lineas, 4, 4, 0); numero(268, 500, nivel, 2, 6, 1);
    for (u32 i = 0; i < 10; i++) gpu_llenar(GPU_LUGAR(pag, 268 + i * 17, 564), 13, 22, i < lineas % 10 ? C_PIEZAS + nivel % 7 * 8 + 5 : C_REJA);     // Lo que falta para otro nivel
    if (modo_auto) texto(268, 612, "PILOTO", 4, 1);
}
static void dibujar_escena(void) {
    if (sucio_pila) dibujar_pila();
    else for (u32 k = 1; k < 4; k++) if (sucios[pag] >> k & 1) { sucios[pag] ^= 1u << k; dibujar_lado(k); break; }      // Uno por cuadro, para no pasarse
    s32 baja = (s32)golpe; golpe *= 0.72f;                  // El pozo entero brinca cuando algo cae
    gpu_copiar(GPU_LUGAR(PILA, POZO_X - BORDE, POZO_Y - BORDE - baja), GPU_LUGAR(pag, POZO_X - BORDE, POZO_Y - BORDE), COLS * T + BORDE * 2, FILAS * T + BORDE * 2 + 8, 0);
    s32 oy = POZO_Y + baja;
    if (estela_t) {                                        // La estela de la pieza que cayo de golpe se borra de arriba a abajo
        estela_t--;
        for (s32 c = 0; c < COLS; c++) if (estela_col >> c & 1) for (u32 k = 0; k < 4; k++) {
            s32 y0 = estela_y + (estela_fin - estela_y) * (9 - (s32)estela_t + (s32)(k * 5 % 4)) / 12;
            if (y0 < estela_fin) gpu_llenar(GPU_LUGAR(pag, POZO_X + c * T + 3 + k * 8, oy + y0), 2, estela_fin - y0, estela_color + (k & 1));
        }
    }
    if (flash_t) for (s32 r = 0; r < FILAS; r++) if (flash_mask >> r & 1) {        // Las lineas llenas: destello, y se deshacen del centro a las orillas
        s32 t = LIMPIAR - flash_t;
        for (s32 c = 0; c < COLS; c++) {
            s32 d = c < 5 ? 4 - c : c - 5, x = POZO_X + c * T, y = oy + r * T;
            if (t < 5 + d * 4) { if (t > d * 4 || t < 3) bloque(pag, x, y, 15); }
            else gpu_copiar(GPU_LUGAR(FONDO, x, POZO_Y + r * T), GPU_LUGAR(pag, x, y), T, T, 0);
            if (t == 5 + d * 4) for (u32 k = 0; k < 5; k++) chispa((c + azar()) * T, (r + azar()) * T, 9, C_PIEZAS + (tablero[r][c] - 1) * 8 + 4 + (k & 3));
        }
    }
    if (!flash_t && !gameover_t) {
        s32 gy = py; while (cabe(pieza, rot, px, gy + 1)) gy++;
        ver_x += (px * T - ver_x) * 0.45f; ver_y += (py * T - ver_y) * 0.40f;       // Se desliza en vez de brincar
        s32 vx = (s32)(ver_x + 64.5f) - 64, vy = (s32)(ver_y + 64.5f) - 64;
        for (s32 vez = 0; vez < 2; vez++) for (s32 fr = 0; fr < 4; fr++) for (s32 fc = 0; fc < 4; fc++) if (celda_forma(pieza, rot, fr, fc)) {
            if (!vez) { if (gy > py && gy + fr >= 0) bloque(pag, POZO_X + (px + fc) * T, oy + (gy + fr) * T, 8 + pieza); }
            else if (vy + fr * T >= 0) bloque(pag, POZO_X + vx + fc * T, oy + vy + fr * T, lock_t > 20 && lock_t & 4 ? 15 : pieza);
        }
    }
    if (gameover_t) {                                      // Se apaga de abajo hacia arriba
        s32 n = (260 - (s32)gameover_t) / 2; if (n > FILAS) n = FILAS;
        for (s32 r = FILAS - n; r < FILAS; r++) for (s32 c = 0; c < COLS; c++) if (tablero[r][c]) bloque(pag, POZO_X + c * T, oy + r * T, 7);
        if (gameover_t < 200) { gpu_llenar(GPU_LUGAR(pag, POZO_X, 270), COLS * T, 130, C_NEGRO); texto(POZO_X + 28, 290, "GAME OVER", 5, 1); texto(POZO_X + 46, 352, "OTRA: CUALQUIER TECLA", 2, 0); }
    }
    for (u32 k = 0; k < MAX_CHISPAS; k++) if (chispas[k].vida) {
        typeof(chispas[0]) *c = &chispas[k]; c->vida--; c->x += c->vx; c->y += c->vy; c->vy += 0.32f;
        s32 x = (s32)c->x, y = (s32)c->y, l = c->vida > 20 ? 6 : c->vida > 9 ? 4 : 2;
        if (c->x < 0 || x > COLS * T - 6 || c->y < 0 || y > FILAS * T - 6) { if (c->y > 0) c->vida = 0; continue; }
        gpu_llenar(GPU_LUGAR(pag, POZO_X + x, oy + y), l, l, c->color);
    }
    if (letrero_t) {                                       // El letrero crece, se queda y sube
        u32 n = 0, t = DURA_LETRERO - letrero_t; while (letrero[n]) n++;
        u32 tam = t < 6 ? 2 + t : 7; if (tam * 6 * n > COLS * T) tam = COLS * T / (6 * n);
        texto(POZO_X + (COLS * T - (s32)(tam * (6 * n - 1))) / 2, 250 - (t > 40 ? (t - 40) * 3 : 0), letrero, tam, letrero[0] == 'T' || letrero[0] == 'N');
        if (combo > 1 && t < 45) { texto(POZO_X + 80, 320, "COMBO", 4, 0); numero(POZO_X + 210, 320, combo, 2, 4, 1); }
        letrero_t--;
    }
}

int main(void) {
    grafico_esperar(); video_modo(1);
    rng = AZAR | 1; nivel = 1;
    preparar(); reiniciar_partida();
    for (;;) {
        leer_uart();
        if (gameover_t) { if (!--gameover_t) reiniciar_partida(); }
        else if (flash_t) { if (!--flash_t) completar_limpieza(); }
        else if (modo_auto) paso_ia();
        else if (!cabe(pieza, rot, px, py + 1)) { if (++lock_t >= 32) fijar_pieza(); }
        else { lock_t = 0; if (++grav_t >= GRAVEDAD[nivel > 15 ? 14 : nivel - 1]) { grav_t = 0; py++; } }
        animar_fondo(); dibujar_escena();
        DISPLAY = bcd(puntos > 999999 ? 999999 : puntos);
        LEDS = flash_t ? (flash_t & 4 ? 15 : 0) : modo_auto ? 1u << (cuadro >> 4 & 3) : nivel & 15;
        gpu_esperar(); grafico_ver(pag, 1); pag ^= 1; cuadro++;
    }
}
