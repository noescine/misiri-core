// pacman: el laberinto de MISIRI a 1280x720 y 60 cuadros por segundo, con 4 fantasmas y piloto automatico. Para MISIRI (60 MHz y GPU)
// WASD o flechas: jugar     P: piloto automatico (asi empieza)     R: reiniciar     M: con o sin musica
//
// El laberinto se calcula una vez, con su luz de neon, y se guarda en la DDR3. En cada cuadro solo se borra y se vuelve a pintar lo que
// se movio; por eso sobra tiempo para el piloto, que busca por donde ir con dos recorridos del laberinto completo.
#pragma GCC optimize("Os")
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, TILE = 32, MAP_W = 29, MAP_H = 21, OX = 176, OY = 8, L = 48 };       // L: el lado de los dibujos
enum { DIBUJOS = 3, FONDO = 4, SUELO = 5 };                // Paginas de la DDR3: los dibujos, el laberinto con lo que queda por comer, y sin nada
enum { DIR_ARR, DIR_DER, DIR_ABA, DIR_IZQ };
enum { ST_CASA, ST_ACTIVO, ST_ASUSTADO, ST_OJOS, ST_ENTRANDO };
enum { TX_NADA, TX_NIVEL = 2, TX_GOLPE, TX_FIN, TX_LISTO };
enum { C_NEGRO = 1, C_BLANCO, C_PUPILA, C_VERDE, C_PUERTA, C_MARCO, C_PUNTO = 8, C_PAC = 16, C_FANT = 24, C_CEREZA = 72, C_LETRAS = 80, C_MURO = 128 };   // La paleta; los muros, 64 tonos

static const char PLANTILLA[MAP_H][MAP_W + 1] = {
    "#############################",
    "#.............#.............#",
    "#.####.######.#.######.####.#",
    "#o####.######.#.######.####o#",
    "#...........................#",
    "#.####.##.#########.##.####.#",
    "#......##.....#.....##......#",
    "######.###### # ######.######",
    "######.##           ##.######",
    "######.## ####=#### ##.######",
    "      .   #       #   .      ",
    "######.## ######### ##.######",
    "######.##           ##.######",
    "######.## ######### ##.######",
    "#.............#.............#",
    "#.####.######.#.######.####.#",
    "#o............P............o#",
    "#.####.##.#########.##.####.#",
    "#.####.##.#########.##.####.#",
    "#...........................#",
    "#############################"
};

static const s8 DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };
static const u8 OPUESTA[4] = { DIR_ABA, DIR_IZQ, DIR_ARR, DIR_DER };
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

typedef struct { s32 x, y; u32 acum; u8 dir, sig_dir; } Pacman;
typedef struct { s32 x, y; u32 acum; u8 dir, estado; u16 espera; } Fantasma;
static u8 mapa[MAP_H][MAP_W], dist_peligro[MAP_H][MAP_W], dist_meta[MAP_H][MAP_W];
static u16 bfs_q[MAP_W * MAP_H * 2];
static Pacman pac; static Fantasma fant[4];
static u32 puntos, record, puntos_rest, comidos_nivel, nivel, vidas, cuadro, rng, poder_t, poder_total, combo_fant, pausa_t, fruta_t, reloj, pag, extra;
static u8 modo_auto = 1, estado_texto, puntos_[1024] __attribute__((aligned(4)));
static struct { s16 x, y, w, h; } sucio[2][400]; static u32 n_sucio[2];      // Lo que hay que borrar de cada pagina
enum { MAX_CHISPAS = 120 };
static struct { float x, y, vx, vy; u8 color, vida; } chispas[MAX_CHISPAS]; static u32 n_chispa;
static struct { s32 x, y; u32 n, t; } letrero;             // Los puntos que se ganan, donde se ganaron

static u32 rand_u32(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static float azar(void) { return (float)(s32)(rand_u32() & 0xFFFF) * (1 / 65536.0f); }
static float seno(float a) {
    a *= 0.15915494f; a -= (float)(s32)(a < 0 ? a - 0.5f : a + 0.5f);
    float y = a * (8.0f - 16.0f * __builtin_fabsf(a));
    return y * (0.775f + 0.225f * __builtin_fabsf(y));
}
static float raiz(float x) { return __builtin_sqrtf(x); }
static float entre(float x, float a, float b) { return __builtin_fminf(__builtin_fmaxf(x, a), b); }
static s32 iabs(s32 v) { return v < 0 ? -v : v; }
static s32 wrap_col(s32 c) { return c < 0 ? MAP_W - 1 : c >= MAP_W ? 0 : c; }
static u8 libre_fant(s32 r, s32 c) { return r >= 0 && r < MAP_H && (c < 0 || c >= MAP_W ? r == 10 : mapa[r][c] != '#' && mapa[r][c] != '='); }
#define libre_pac libre_fant

static void borrar_luego(u32 p, s32 x, s32 y, s32 w, s32 h) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > ANCHO) w = ANCHO - x;
    if (y + h > ALTO) h = ALTO - y;
    if (w > 0 && h > 0 && n_sucio[p] < 400) { u32 k = n_sucio[p]++; sucio[p][k].x = x; sucio[p][k].y = y; sucio[p][k].w = w; sucio[p][k].h = h; }
}
static void cambio(s32 x, s32 y, s32 w, s32 h) { borrar_luego(0, x, y, w, h); borrar_luego(1, x, y, w, h); }       // Algo del fondo ya es distinto
static void chispa(float x, float y, float fuerza, u32 color) {
    if (++n_chispa >= MAX_CHISPAS) n_chispa = 0;
    chispas[n_chispa].x = x; chispas[n_chispa].y = y; chispas[n_chispa].color = color; chispas[n_chispa].vida = 14 + (rand_u32() & 15);
    chispas[n_chispa].vx = (azar() - 0.5f) * fuerza; chispas[n_chispa].vy = (azar() - 0.5f) * fuerza;
}

// ---- Lo que se oye. Voces: 0, la melodia; 1, el bajo; de la 4 a la 6, los efectos
static u8 sin_musica;
static void ambiente(void) {                               // Al jugar, una tonada; con los fantasmas asustados, otra con prisa; en las pausas, nada
    static u8 va; u8 toca = sin_musica || estado_texto ? 0 : poder_t ? 2 : 1;
    if (toca == va) return;
    va = toca;
    musica(0, toca == 0 ? 0 : toca == 2 ? "o4cge-gcge-gca-e-a-ca-e-a-" :
        "o5eg2gage2" "fa2a>c<af2" "g2eg2edc" "df2d<bg3>" "eg2gage2" "a>c2<agea2" "fa>c<agbd2" ">c2<gec2r2", toca == 2 ? ONDA_PULSO : ONDA_TRIANGULO, toca == 2 ? 34 : 80, toca == 2 ? 62 : 125);
    musica(1, toca == 0 ? 0 : toca == 2 ? "o2c2>c2<c2>c2<<a-2>a-2<a-2>a-2" :
        "o3c2g2c2g2" "f2>c2<f2>c2<" "c2g2c2g2" "<g2>d2<g2>d2" "c2g2c2g2" "<a2>e2<a2>e2" "f2>c2<<g2>d2" "c2g2c2r2", ONDA_TRIANGULO, 110, toca == 2 ? 62 : 125);
}
static void preparar_entidades(void) {
    static const Fantasma F[4] = { { 14 * TILE, 8 * TILE, 0, DIR_IZQ, ST_ACTIVO, 0 }, { 14 * TILE, 10 * TILE, 0, DIR_ARR, ST_CASA, 60 }, { 12 * TILE, 10 * TILE, 0, DIR_DER, ST_CASA, 210 }, { 16 * TILE, 10 * TILE, 0, DIR_IZQ, ST_CASA, 390 } };
    pac = (Pacman){ 14 * TILE, 16 * TILE, 0, DIR_IZQ, DIR_IZQ };
    memcpy(fant, F, sizeof F);
    poder_t = 0; combo_fant = 200; fruta_t = 0; reloj = 0; estado_texto = TX_LISTO; pausa_t = 100;
}

// ---- El piloto (dos recorridos a lo ancho del laberinto): que tan cerca queda un fantasma de cada casilla, y que tan lejos la comida
static void bfs_peligro(void) {
    for (s32 r = 0; r < MAP_H; r++)
        for (s32 c = 0; c < MAP_W; c++)
            dist_peligro[r][c] = 99u;

    u32 head = 0u, tail = 0u;
    for (u32 i = 0u; i < 4u; i++) {
        if (fant[i].estado == ST_ACTIVO) {
            s32 gr = (fant[i].y + 16) / TILE;
            s32 gc = wrap_col((fant[i].x + 16) / TILE);
            if (dist_peligro[gr][gc] != 0u) {
                dist_peligro[gr][gc] = 0u;
                bfs_q[tail++] = (u16)((gr << 8) | gc);
            }
        }
    }

    while (head < tail) {
        u16 v = bfs_q[head++];
        s32 r = v >> 8;
        s32 c = v & 0xFF;
        u8 nd = (u8)(dist_peligro[r][c] + 1u);
        if (nd >= 24u) continue;
        for (u32 d = 0u; d < 4u; d++) {
            s32 nr = r + DY[d];
            s32 nc = c + DX[d];
            if (nr == 10) nc = wrap_col(nc);
            if (libre_pac(nr, nc) && dist_peligro[nr][nc] > nd) {
                dist_peligro[nr][nc] = nd;
                bfs_q[tail++] = (u16)((nr << 8) | nc);
            }
        }
    }
}

static void bfs_objetivo(u8 modo_obj) {
    // modo_obj: 0=puntos, 1=fantasmas asustados, 2=pastillas de poder
    for (s32 r = 0; r < MAP_H; r++)
        for (s32 c = 0; c < MAP_W; c++)
            dist_meta[r][c] = 99u;

    u32 head = 0u, tail = 0u;
    if (modo_obj == 1u) {
        for (u32 i = 0u; i < 4u; i++) {
            if (fant[i].estado == ST_ASUSTADO) {
                s32 gr = (fant[i].y + 16) / TILE;
                s32 gc = wrap_col((fant[i].x + 16) / TILE);
                if (dist_meta[gr][gc] != 0u) {
                    dist_meta[gr][gc] = 0u;
                    bfs_q[tail++] = (u16)((gr << 8) | gc);
                }
            }
        }
    } else {
        for (s32 r = 0; r < MAP_H; r++) {
            for (s32 c = 0; c < MAP_W; c++) {
                u8 t = mapa[r][c];
                u8 es_meta = (modo_obj == 2u) ? (t == 'o') : (t == '.' || t == 'o');
                if (es_meta && dist_peligro[r][c] >= 2u) {
                    dist_meta[r][c] = 0u;
                    bfs_q[tail++] = (u16)((r << 8) | c);
                }
            }
        }
        if (modo_obj == 0u && fruta_t > 0u && dist_peligro[12][14] >= 3u) {
            dist_meta[12][14] = 0u;
            bfs_q[tail++] = (u16)((12 << 8) | 14);
        }
    }

    while (head < tail) {
        u16 v = bfs_q[head++];
        s32 r = v >> 8;
        s32 c = v & 0xFF;
        u8 nd = (u8)(dist_meta[r][c] + 1u);
        for (u32 d = 0u; d < 4u; d++) {
            s32 nr = r + DY[d];
            s32 nc = c + DX[d];
            if (nr == 10) nc = wrap_col(nc);
            if (libre_pac(nr, nc) && dist_peligro[nr][nc] >= 2u && dist_meta[nr][nc] > nd) {
                dist_meta[nr][nc] = nd;
                bfs_q[tail++] = (u16)((nr << 8) | nc);
            }
        }
    }
}

static u8 elegir_dir_ia(void) {
    s32 pr = pac.y / TILE;
    s32 pc = pac.x / TILE;

    bfs_peligro();

    u8 hay_asustado = 0u;
    if (poder_t > 36u) {
        for (u32 i = 0u; i < 4u; i++)
            if (fant[i].estado == ST_ASUSTADO) hay_asustado = 1u;
    }

    u8 d_pel = dist_peligro[pr][pc];
    u8 modo_obj = 0u;
    if (hay_asustado) {
        modo_obj = 1u;
    } else if (d_pel <= 5u) {
        // Si hay peligro cerca, busca pastilla de poder alcanzable
        bfs_objetivo(2u);
        if (dist_meta[pr][pc] <= 6u) modo_obj = 2u;
    }
    if (modo_obj != 2u) bfs_objetivo(modo_obj);

    u8 mejor_dir = pac.dir;
    s32 mejor_val = -100000;

    for (u32 d = 0u; d < 4u; d++) {
        s32 nr = pr + DY[d];
        s32 nc = pc + DX[d];
        if (nr == 10) nc = wrap_col(nc);
        if (!libre_pac(nr, nc)) continue;

        u8 dp = dist_peligro[nr][nc];
        u8 dm = dist_meta[nr][nc];
        s32 val;

        if (d_pel <= 4u && modo_obj != 2u && !hay_asustado) {
            // Modo evasion: alejarse del fantasma mas cercano sin entrar en trampa
            val = (s32)dp * 200;
            if (dm < 99u) val -= (s32)dm * 6;
            if (mapa[nr][nc] == 'o') val += 500;
            if (mapa[nr][nc] == '.') val += 25;
        } else {
            // Modo caza / recoleccion
            if (dp <= 1u) {
                val = -50000 + (s32)dp * 1000;
            } else {
                val = 10000 - (s32)dm * 40;
                if (dp <= 3u) val -= (4 - (s32)dp) * 180;
                if (mapa[nr][nc] == '.') val += 15;
                if (mapa[nr][nc] == 'o') val += (d_pel <= 6u) ? 120 : 20;
            }
        }

        if (d == pac.dir) val += 12;
        if (d == OPUESTA[pac.dir]) val -= 18;

        if (val > mejor_val) {
            mejor_val = val;
            mejor_dir = (u8)d;
        }
    }
    return mejor_dir;
}

// ---- Pac-Man y los fantasmas avanzan de punto en punto: asi nunca se saltan el centro de una casilla
static void ganar(u32 n, s32 x, s32 y) { puntos += n; if (n > 50) { letrero.x = x; letrero.y = y; letrero.n = n; letrero.t = 50; } }
static u8 paso_pacman(void) {
    if (!modo_auto && pac.sig_dir == OPUESTA[pac.dir]) pac.dir = pac.sig_dir;       // Dar la vuelta se puede en cualquier lugar
    if (pac.x % TILE == 0 && pac.y % TILE == 0) {
        s32 pr = pac.y / TILE, pc = pac.x / TILE;
        if (modo_auto) pac.dir = pac.sig_dir = elegir_dir_ia();
        else if (libre_pac(pr + DY[pac.sig_dir], pc + DX[pac.sig_dir])) pac.dir = pac.sig_dir;
        if (!libre_pac(pr + DY[pac.dir], pc + DX[pac.dir])) return 0;
    }
    pac.x += DX[pac.dir]; pac.y += DY[pac.dir];
    if (pac.x < 0) pac.x += MAP_W * TILE;
    if (pac.x >= MAP_W * TILE) pac.x -= MAP_W * TILE;
    if (pac.x % TILE || pac.y % TILE) return 1;
    s32 pr = pac.y / TILE, pc = pac.x / TILE, sx = OX + pac.x, sy = OY + pac.y; u8 t = mapa[pr][pc];
    if (t == '.' || t == 'o') {
        sonar(4, ONDA_TRIANGULO, comidos_nivel & 1 ? 62 : 69, 110, 75, comidos_nivel & 1 ? 8 : -8);
        mapa[pr][pc] = ' '; puntos_rest--; comidos_nivel++; ganar(t == '.' ? 10 : 50, 0, 0);
        gpu_copiar(GPU_LUGAR(SUELO, sx, sy), GPU_LUGAR(FONDO, sx, sy), TILE, TILE, 0); cambio(sx, sy, TILE, TILE);
        if (comidos_nivel == 50 || comidos_nivel == 130) fruta_t = 540;
    }
    if (t == 'o') {
        sonar(5, ONDA_PULSO, 55, 80, 420, 26);
        poder_t = poder_total = nivel < 4 ? 420 - nivel * 50 : 240; combo_fant = 200;
        for (u32 k = 0; k < 24; k++) chispa(sx + 16, sy + 16, 9, C_PUNTO + 4 + (k & 3));
        for (u32 i = 0; i < 4; i++) if (fant[i].estado == ST_ACTIVO) { fant[i].estado = ST_ASUSTADO; fant[i].dir = OPUESTA[fant[i].dir]; }
    }
    if (fruta_t && pr == 12 && pc == 14) { fruta_t = 0; musica(5, "o6ceg>c3.", ONDA_CUADRADA, 60, 55); ganar(300 + (nivel - 1) * 200, sx, sy); for (u32 k = 0; k < 24; k++) chispa(sx + 16, sy + 16, 8, C_CEREZA + 3 + (k & 3)); }
    return 1;
}
static void paso_fantasma(u32 idx) {
    Fantasma *g = &fant[idx];
    if (g->estado == ST_CASA) {
        s32 tx = 14 * TILE, ty = 8 * TILE;
        if (g->x != tx) { g->x += g->x < tx ? 1 : -1; g->dir = g->x < tx ? DIR_DER : DIR_IZQ; }
        else if (g->y > ty) { g->y--; g->dir = DIR_ARR; }
        else { g->estado = poder_t > 48 ? ST_ASUSTADO : ST_ACTIVO; g->dir = idx & 1 ? DIR_DER : DIR_IZQ; }
        return;
    }
    if (g->estado == ST_ENTRANDO) { g->y++; g->dir = DIR_ABA; if (g->y >= 10 * TILE) { g->estado = ST_CASA; g->espera = 48; } return; }
    if (g->x % TILE == 0 && g->y % TILE == 0) {
        s32 gr = g->y / TILE, gc = g->x / TILE;
        if (g->estado == ST_OJOS && gr == 8 && gc == 14) { g->estado = ST_ENTRANDO; return; }
        s32 pr = (pac.y + 16) / TILE, pc = wrap_col((pac.x + 16) / TILE), tr = pr, tc = pc;
        if (g->estado == ST_OJOS) { tr = 8; tc = 14; }
        else if (reloj % 1620 < 420) {                      // Cada tanto se dispersan: 7 s a su esquina y 20 s de caza
            static const s8 ESQ_R[4] = { 1, 1, 19, 19 }, ESQ_C[4] = { 27, 1, 27, 1 };
            tr = ESQ_R[idx]; tc = ESQ_C[idx];
        } else if (idx == 1) { tr = pr + DY[pac.dir] * 4; tc = pc + DX[pac.dir] * 4; }                 // Pinky: 4 casillas adelante de Pac-Man
        else if (idx == 2) {                                // Inky: del otro lado de donde viene Blinky
            tr = (pr + DY[pac.dir] * 2) * 2 - (fant[0].y + 16) / TILE; tc = (pc + DX[pac.dir] * 2) * 2 - (fant[0].x + 16) / TILE;
        } else if (idx == 3 && iabs(gr - pr) + iabs(gc - pc) < 7) { tr = 19; tc = 1; }                 // Clyde: de cerca le da miedo
        u8 opciones[4]; u32 n_op = 0;
        for (u32 d = 0; d < 4; d++) if (d != OPUESTA[g->dir] && libre_fant(gr + DY[d], gr + DY[d] == 10 ? wrap_col(gc + DX[d]) : gc + DX[d])) opciones[n_op++] = d;
        if (!n_op) g->dir = OPUESTA[g->dir];
        else if (g->estado == ST_ASUSTADO) g->dir = opciones[rand_u32() % n_op];
        else {
            s32 mejor = 0x7FFFFFFF;
            for (u32 k = 0; k < n_op; k++) {
                s32 dr = gr + DY[opciones[k]] - tr, dc = gc + DX[opciones[k]] - tc, d2 = dr * dr + dc * dc;
                if (d2 < mejor) { mejor = d2; g->dir = opciones[k]; }
            }
        }
    }
    g->x += DX[g->dir]; g->y += DY[g->dir];
    if (g->x < 0) g->x += MAP_W * TILE;
    if (g->x >= MAP_W * TILE) g->x -= MAP_W * TILE;
}
static void mover(void) {                                  // Velocidades en 1/16 de punto por cuadro: Pac-Man va a 8 casillas por segundo
    for (pac.acum += 68; pac.acum >= 16; pac.acum -= 16) if (!paso_pacman()) { pac.acum = 0; break; }
    for (u32 i = 0; i < 4; i++) {
        Fantasma *g = &fant[i];
        if (g->estado == ST_CASA && g->espera) { g->espera--; continue; }
        u32 v = g->estado == ST_OJOS ? 144 : g->estado == ST_ASUSTADO || g->estado == ST_CASA || g->estado == ST_ENTRANDO ? 36 : 58 + (nivel > 6 ? 6 : nivel) * 2;
        if (g->estado == ST_ACTIVO && g->y == 10 * TILE && (g->x < 6 * TILE || g->x > 22 * TILE)) v = 38;     // En el tunel van despacio
        for (g->acum += v; g->acum >= 16; g->acum -= 16) paso_fantasma(i);
        if (g->estado != ST_ACTIVO && g->estado != ST_ASUSTADO) continue;
        s32 dx = iabs(pac.x - g->x), dy = iabs(pac.y - g->y);
        if (dx > MAP_W * TILE / 2) dx = MAP_W * TILE - dx;
        if (dx + dy > 20) continue;
        if (g->estado == ST_ASUSTADO) {
            ganar(combo_fant, OX + g->x, OY + g->y); if (combo_fant < 1600) combo_fant <<= 1;
            g->estado = ST_OJOS; pausa_t = 14; sonar(5, ONDA_CUADRADA, combo_fant < 1600 ? 60 : 67, 80, 330, 30); sonar(6, ONDA_RUIDO, 90, 70, 200, 20);
            for (u32 k = 0; k < 24; k++) chispa(OX + g->x + 16, OY + g->y + 16, 10, C_FANT + 32 + (k & 7));
        } else { musica(5, vidas > 1 ? "o5bb-aa-gg-fee-dd-c<b8." : "o5g3f+3f3e6<b2b-2a2a-12.", ONDA_PULSO, 80, 80); vidas--; estado_texto = vidas ? TX_GOLPE : TX_FIN; pausa_t = vidas ? 110 : 260; if (puntos > record) record = puntos; return; }
    }
}

// ---- Dibujar
static u32 mezcla(u32 a, u32 b, float t) {
    u32 r = 0, f = (u32)(t * 256);
    for (u32 s = 0; s < 24; s += 8) r |= ((a >> s & 255) * (256 - f) + (b >> s & 255) * f) >> 8 << s;
    return r;
}
static void texto(u32 en, s32 x, s32 y, const char *s, u32 tam, u32 tono) {       // tono: 0 blanco, 1 dorado, 2 acero
    for (; *s; s++, x += 6 * tam) if (*s != ' ') {
        gpu_copiar(GPU_LUGAR(DIBUJOS, (*s - 32) * 8, 280), GPU_LUGAR(en, x + tam / 2, y + tam / 2), 5, 8, GPU_TRANSPARENTE(0) | GPU_ESCALA(tam));
        gpu_copiar(GPU_LUGAR(DIBUJOS, (*s - 32) * 8, 256 + tono * 8), GPU_LUGAR(en, x, y), 5, 8, GPU_TRANSPARENTE(0) | GPU_ESCALA(tam));
    }
}
static const char *cifras(u32 n, u32 cuantas) { static char b[12]; b[cuantas] = 0; while (cuantas--) { b[cuantas] = '0' + n % 10; n /= 10; } return b; }
static void dibujo(u32 col, u32 fila, s32 x, s32 y, u32 op) {            // Un dibujo de 48 centrado en una casilla de 32
    gpu_copiar(GPU_LUGAR(DIBUJOS, col * L, fila * L), GPU_LUGAR(pag, x - 8, y - 8), L, L, GPU_TRANSPARENTE(0) | op); borrar_luego(pag, x - 8, y - 8, L, L);
}
static u32 esfera(float x, float y, float r, u32 base) {   // Un tono de 0 a 7, con la luz arriba a la izquierda
    float z = raiz(entre(1 - (x * x + y * y) / (r * r), 0, 1)), l = (-0.45f * x - 0.6f * y) / r + 0.66f * z;
    return base + (u32)entre(1.5f + l * 5.6f + azar() * 0.5f, 0, 7);
}
static u32 pintar(u32 fila, u32 col, float x, float y) {   // El color del punto (x, y), desde el centro, de cada dibujo
    float r2 = x * x + y * y;
    if (fila < 2) {                                        // Pac-Man: fila 0, la boca hacia la derecha y hacia abajo; fila 1, cuando pierde
        float a = fila ? 0.3f + col * 0.28f : (col & 3) * 0.32f, h = fila || col > 3 ? (fila ? -y : y) : x, w = fila || col > 3 ? x : y, m = raiz((h + 3) * (h + 3) + w * w);
        if (r2 > 21.5f * 21.5f || (a > 0.01f && h + 3 > m * seno(1.5708f - a))) return 0;
        return r2 > 20 * 20 ? C_PAC : esfera(x, y, 21, C_PAC);
    }
    if (fila == 2) {                                       // Los fantasmas: 4, mas el azul y el blanco del susto, con dos vaivenes de la orilla
        if (col >= 12) return 0;
        float f = col & 1 ? 1.5708f : -1.5708f, abajo = 18 + 2.6f * seno(x * 0.62f + f);
        if (__builtin_fabsf(x) > 18.5f || y > abajo || (y < -2 && x * x + (y + 2) * (y + 2) > 18.5f * 18.5f)) return 0;
        float l = 5.4f - __builtin_fabsf(x + 6) * 0.17f - (y > 0 ? y * 0.10f : 0) + (x * x + (y + 2) * (y + 2) > 280 && y < 4 ? -1.2f : 0);
        return C_FANT + col / 2 * 8 + (u32)entre(l + azar() * 0.6f, 0, 7);
    }
    if (col < 4) {                                         // Los ojos, hacia cada lado
        float ex = __builtin_fabsf(x - DX[col] * 2) - 7.5f, ey = y + 5 - DY[col] * 2, sx = x - DX[col] * 4.5f; sx = __builtin_fabsf(sx) - 7.5f; float sy = y + 5 - DY[col] * 5.0f;
        if (sx * sx + sy * sy < 9.5f) return C_PUPILA;
        return ex * ex / 26 + ey * ey / 42 < 1 ? C_BLANCO : 0;
    }
    if (col < 6) {                                         // La cara de susto
        float ex = __builtin_fabsf(x) - 6; u32 c = col == 4 ? C_BLANCO : C_CEREZA + 4;
        if (ex * ex + (y + 5) * (y + 5) < 8) return c;
        float o = 8 + 2.2f * seno(x * 0.9f); return __builtin_fabsf(x) < 13 && __builtin_fabsf(y - o) < 1.3f ? c : 0;
    }
    if (col == 6) {                                        // La cereza
        float a = x + 8, b = y - 8, c = x - 8, d = y - 5;
        if (a * a + b * b < 72) return esfera(a, b, 8.5f, C_CEREZA);
        if (c * c + d * d < 72) return esfera(c, d, 8.5f, C_CEREZA);
        float t = (y + 18) / 20; return t > 0 && t < 1.1f && (__builtin_fabsf(x - 4 + t * t * 12) < 1.4f || __builtin_fabsf(x - 4 - t * t * 4) < 1.4f) ? C_VERDE : 0;
    }
    if (col < 11) { float r = 8 + (col - 7) * 1.3f; return r2 < r * r ? esfera(x, y, r, C_PUNTO) : r2 < (r + 5) * (r + 5) && ((u32)(x + 64) + (u32)(y + 64)) & 1 && azar() < 0.5f ? C_PUNTO + 1 : 0; }     // La pastilla
    return 0;
}
static const u32 NEON[6] = { 0x2458FF, 0xFF30B0, 0x20D890, 0xFF7A20, 0xA050FF, 0x20C8F0 };        // Los muros cambian de color con el nivel
static void colorear_muros(void) {
    u32 c = NEON[(nivel - 1) % 6]; float brillo = 1;
    if (estado_texto == TX_NIVEL && pausa_t >> 3 & 1) c = 0xE0E8FF;
    else if (poder_t) { brillo = 0.75f + 0.25f * seno(cuadro * 0.2f); if (poder_t < 120 && poder_t >> 3 & 1) c = 0xE0E8FF; }
    for (u32 k = 0; k < 64; k++) { float t = k / 63.0f * brillo; GRAFICO_PALETA[C_MURO + k] = t < 0.75f ? mezcla(0x04060F, c, t * t * 1.77f) : mezcla(c, 0xFFFFFF, (t - 0.75f) * 2.6f); }
}
static u32 muro(s32 r, s32 c) { return r >= 0 && r < MAP_H && c >= 0 && c < MAP_W && mapa[r][c] == '#'; }
static __attribute__((noinline, optimize("O2"))) void laberinto(void) {      // Cada punto brilla segun que tan lejos queda de la orilla del muro
    for (s32 y = 0; y < MAP_H * TILE; y++) {
        s32 r = y / TILE; float fy = (float)(y % TILE) + 0.5f;
        for (s32 c = 0; c < MAP_W; c++) {
            u32 yo = muro(r, c), v = 0;                    // v: que vecinos son distintos. En las esquinas del tablero no hay muro de mas
            for (s32 k = 0; k < 9; k++) { s32 rr = r + k / 3 - 1, cc = c + k % 3 - 1; u32 m = muro(rr, cc); if (rr < 0 || rr >= MAP_H || cc < 0 || cc >= MAP_W) m = r != 10; if (m != yo) v |= 1u << k; }
            for (s32 x = 0; x < TILE; x++) {
                float fx = (float)x + 0.5f, a = v >> 3 & 1 ? fx : 99, b = v >> 5 & 1 ? 32 - fx : 99, e = v >> 1 & 1 ? fy : 99, f = v >> 7 & 1 ? 32 - fy : 99;
                float h = a < b ? a : b, w = e < f ? e : f, d = h < w ? h : w, R = yo ? 14 : 0;
                if (h < R && w < R) d = R - raiz((R - h) * (R - h) + (R - w) * (R - w));       // Las esquinas hacia afuera van redondas
                else for (s32 k = 0; k < 4; k++) if (v >> (k < 2 ? k * 2 : 2 + k * 2) & 1) { float dx = k & 1 ? 32 - fx : fx, dy = k & 2 ? 32 - fy : fy, q = raiz(dx * dx + dy * dy); if (q < d) d = q; }
                float t;
                if (yo) { float q = d - 5; t = q > 0 ? 0.20f + 0.8f / (1 + q * q * 0.16f) - (q > 9 ? 0.05f : 0) : 0.95f / (1 + q * q * 0.22f); }
                else t = d < 14 ? 0.16f * (1 - d / 14) : 0;
                puntos_[c * TILE + x] = C_MURO + (u32)entre(t * 63 + azar() * 0.9f, 0, 63);
            }
        }
        grafico_renglon(SUELO, OY + y, puntos_, 0);
        volatile u32 *p = (volatile u32 *)(GRAFICO_IMAGEN(SUELO) + (OY + y) * 2048 + OX); const u32 *q = (const u32 *)puntos_;
        for (u32 k = 0; k < MAP_W * TILE / 4; k++) p[k] = q[k];
    }
    gpu_llenar(GPU_LUGAR(SUELO, OX + 13 * TILE, OY + 9 * TILE + 13), 3 * TILE, 6, C_PUERTA);
}
static void cargar_laberinto(void) {
    puntos_rest = comidos_nivel = 0;
    gpu_copiar(GPU_LUGAR(SUELO, OX, OY), GPU_LUGAR(FONDO, OX, OY), MAP_W * TILE, MAP_H * TILE, 0);
    for (s32 r = 0; r < MAP_H; r++) for (s32 c = 0; c < MAP_W; c++) {
        u8 ch = PLANTILLA[r][c]; if (ch == 'P') ch = ' ';
        mapa[r][c] = ch;
        if (ch == '.' || ch == 'o') puntos_rest++;
        if (ch == '.') { s32 x = OX + c * TILE + 12, y = OY + r * TILE + 12; gpu_llenar(GPU_LUGAR(FONDO, x + 1, y), 6, 8, C_PUNTO + 5); gpu_llenar(GPU_LUGAR(FONDO, x, y + 1), 8, 6, C_PUNTO + 5); gpu_llenar(GPU_LUGAR(FONDO, x + 2, y + 2), 3, 3, C_PUNTO + 7); }
    }
    n_sucio[0] = n_sucio[1] = 0; cambio(OX, OY, MAP_W * TILE, MAP_H * TILE);
    preparar_entidades();
}
static void preparar(void) {
    static const u32 FIJOS[7] = { 0, 0x04060F, 0xFFFFFF, 0x102080, 0x38DD55, 0xFF77BB, 0x2B4278 };
    static const u32 TONOS[9][2] = { { 0xFFD000, C_PAC }, { 0xFF2828, C_FANT }, { 0xFF88D0, C_FANT + 8 }, { 0x00EEFF, C_FANT + 16 }, { 0xFF9820, C_FANT + 24 }, { 0x2034F0, C_FANT + 32 }, { 0xE8ECFF, C_FANT + 40 }, { 0xE81830, C_CEREZA }, { 0xFFB897, C_PUNTO } };
    static const u32 TINTA[3][2] = { { 0xFFFFFF, 0x88A8E8 }, { 0xFFF8B0, 0xF08010 }, { 0xA0C0F8, 0x5070B0 } };
    for (u32 k = 0; k < 7; k++) GRAFICO_PALETA[k] = FIJOS[k];
    for (u32 k = 0; k < 9; k++) for (u32 t = 0; t < 8; t++) GRAFICO_PALETA[TONOS[k][1] + t] = t < 5 ? mezcla(0x080410, TONOS[k][0], 0.32f + t * 0.17f) : mezcla(TONOS[k][0], 0xFFFFFF, (t - 4) * 0.24f);
    for (u32 k = 0; k < 24; k++) GRAFICO_PALETA[C_LETRAS + k] = mezcla(TINTA[k / 8][0], TINTA[k / 8][1], (k & 7) / 7.0f);
    for (u32 y = 0; y < L * 4; y++) { for (u32 x = 0; x < 12 * L; x++) puntos_[x] = pintar(y / L, x / L, (float)(x % L) - 23.5f, (float)(y % L) - 23.5f); grafico_renglon(DIBUJOS, y, puntos_, 12 * L); }
    for (u32 tono = 0; tono < 4; tono++) for (u32 y = 0; y < 8; y++) {
        for (u32 k = 0; k < 59 * 8; k++) puntos_[k] = (k & 7) < 5 && LETRAS[k / 8][k & 7] >> y & 1 ? (tono == 3 ? C_NEGRO : C_LETRAS + tono * 8 + y) : 0;
        grafico_renglon(DIBUJOS, 256 + tono * 8 + y, puntos_, 59 * 8);
    }
    gpu_llenar(GPU_LUGAR(SUELO, 0, 0), ANCHO, ALTO, C_NEGRO);
    for (s32 r = 0; r < MAP_H; r++) memcpy(mapa[r], PLANTILLA[r], MAP_W);
    gpu_esperar(); laberinto();
    texto(SUELO, 24, 40, "PUNTOS", 2, 2); texto(SUELO, 24, 130, "RECORD", 2, 2); texto(SUELO, 24, 220, "NIVEL", 2, 2); texto(SUELO, 24, 330, "VIDAS", 2, 2); texto(SUELO, 1122, 40, "FANTASMAS", 2, 2); texto(SUELO, 1122, 400, "PODER", 2, 2);
    for (u32 p = 0; p < 3; p++) gpu_copiar(GPU_LUGAR(SUELO, 0, 0), GPU_LUGAR(p < 2 ? p : FONDO, 0, 0), ANCHO, ALTO, 0);
    pantalla_formato(80, 1, 0, 0); pantalla_lugar(320, ALTO - 24); pantalla_cursor(0, 0);
    for (const char *s = "WASD o flechas: jugar     P: piloto automatico     R: reiniciar     M: musica"; *s; s++) pantalla_car(*s);
}
static void tablero(void) {                                // Los numeros, en el fondo; solo cuando cambian
    static u32 v[4] = { ~0u, ~0u, ~0u, ~0u }; u32 n[4] = { puntos, puntos > record ? puntos : record, nivel, vidas };
    static const s16 LUGAR[4][3] = { { 60, 150, 21 }, { 150, 150, 21 }, { 242, 100, 42 }, { 350, 100, 170 } };
    for (u32 k = 0; k < 4; k++) if (v[k] != n[k]) {
        v[k] = n[k]; s32 y = LUGAR[k][0], w = LUGAR[k][1], h = LUGAR[k][2] + 6;
        gpu_llenar(GPU_LUGAR(FONDO, 24, y), w, h, C_NEGRO); cambio(24, y, w, h);
        if (k < 2) texto(FONDO, 24, y, cifras(n[k], 6), 4, k);
        else if (k == 2) texto(FONDO, 24, y, cifras(nivel, 2), 6, 1);
        else for (u32 i = 1; i < vidas && i < 4; i++) gpu_copiar(GPU_LUGAR(DIBUJOS, 2 * L, 0), GPU_LUGAR(FONDO, 24, y + (i - 1) * 54), L, L, GPU_TRANSPARENTE(0));
    }
}
static void dibujar_fantasma(u32 i, s32 x, s32 y) {
    Fantasma *g = &fant[i]; u32 paso = cuadro >> 3 & 1;
    if (g->estado == ST_ASUSTADO) { u32 b = poder_t < 120 && poder_t >> 3 & 1; dibujo(8 + b * 2 + paso, 2, x, y, 0); dibujo(4 + b, 3, x, y, 0); return; }
    if (g->estado != ST_OJOS && g->estado != ST_ENTRANDO) dibujo(i * 2 + paso, 2, x, y, 0);
    dibujo(g->dir, 3, x, y, 0);
}
static void dibujar(void) {
    for (u32 k = 0; k < n_sucio[pag]; k++) { typeof(sucio[0][0]) *s = &sucio[pag][k]; gpu_copiar(GPU_LUGAR(FONDO, s->x, s->y), GPU_LUGAR(pag, s->x, s->y), s->w, s->h, 0); }
    n_sucio[pag] = 0;
    for (u32 k = 0; k < 4; k++) {                          // Las pastillas laten
        static const u8 DONDE[4][2] = { { 3, 1 }, { 3, 27 }, { 16, 1 }, { 16, 27 } }; s32 r = DONDE[k][0], c = DONDE[k][1], f = cuadro / 6 % 6;
        if (mapa[r][c] == 'o') dibujo(7 + (f > 3 ? 6 - f : f), 3, OX + c * TILE, OY + r * TILE, 0);
    }
    if (fruta_t && (fruta_t > 120 || fruta_t & 8)) dibujo(6, 3, OX + 14 * TILE, OY + 12 * TILE + (s32)(seno(cuadro * 0.1f) * 3), 0);
    u32 muere = estado_texto == TX_GOLPE || estado_texto == TX_FIN;
    if (muere) { u32 f = ((vidas ? 110 : 260) - pausa_t) / 8; if (f < 11) dibujo(f, 1, OX + pac.x, OY + pac.y, 0); }
    else if (pausa_t < 14 || estado_texto) {               // La boca: 0 a 3 y de regreso; hacia arriba o a la izquierda, en espejo
        u32 f = pausa_t ? 1 : cuadro / 2 % 6; if (f > 3) f = 6 - f;
        dibujo(f + (pac.dir & 1 ? 0 : 4), 0, OX + pac.x, OY + pac.y, pac.dir == DIR_IZQ ? GPU_ESPEJO_X : pac.dir == DIR_ARR ? GPU_ESPEJO_Y : 0);
    }
    if (!muere && estado_texto != TX_NIVEL) for (u32 i = 0; i < 4; i++) dibujar_fantasma(i, OX + fant[i].x, OY + fant[i].y);
    for (u32 k = 0; k < MAX_CHISPAS; k++) if (chispas[k].vida) {
        typeof(chispas[0]) *c = &chispas[k]; c->vida--; c->x += c->vx; c->y += c->vy; c->vx *= 0.93f; c->vy *= 0.93f;
        s32 l = c->vida > 10 ? 5 : 3; gpu_llenar(GPU_LUGAR(pag, (s32)c->x, (s32)c->y), l, l, c->color); borrar_luego(pag, (s32)c->x, (s32)c->y, l, l);
    }
    gpu_copiar(GPU_LUGAR(FONDO, OX - 48, OY + 9 * TILE), GPU_LUGAR(pag, OX - 48, OY + 9 * TILE), 48, 3 * TILE, 0);      // Lo que se asoma del tunel
    gpu_copiar(GPU_LUGAR(FONDO, OX + MAP_W * TILE, OY + 9 * TILE), GPU_LUGAR(pag, OX + MAP_W * TILE, OY + 9 * TILE), 48, 3 * TILE, 0);
    for (u32 i = 0; i < 4; i++) dibujar_fantasma(i, 1160, 90 + i * 70);
    s32 h = poder_t ? (s32)(poder_t * 200 / poder_total) : 0;
    gpu_llenar(GPU_LUGAR(pag, 1156, 430), 40, 204, C_MURO + 12); gpu_llenar(GPU_LUGAR(pag, 1158, 432), 36, 200 - h, C_NEGRO); if (h) gpu_llenar(GPU_LUGAR(pag, 1158, 632 - h), 36, h, C_MURO + 48);
    if (modo_auto) { texto(pag, 24, 600, "PILOTO", 3, 1); } borrar_luego(pag, 24, 600, 112, 28);
    if (letrero.t) { letrero.t--; texto(pag, letrero.x - 12, letrero.y + 4 - (50 - (s32)letrero.t) / 2, cifras(letrero.n, letrero.n > 999 ? 4 : 3), 3, 1); borrar_luego(pag, letrero.x - 12, letrero.y - 24, 76, 60); }
    if (estado_texto) {
        const char *s = estado_texto == TX_LISTO ? "LISTO!" : estado_texto == TX_NIVEL ? "GANASTE!" : estado_texto == TX_FIN ? "GAME OVER" : ""; u32 n = 0; while (s[n]) n++;
        s32 x = OX + 14 * TILE + 16 - n * 12, y = OY + 12 * TILE + 2; texto(pag, x, y, s, 4, 1); borrar_luego(pag, x, y, n * 24 + 4, 36);
    }
}

static void empezar(void) { puntos = 0; nivel = 1; vidas = 3; extra = 0; cargar_laberinto(); musica(5, "o5cg>c<gab>dc<b>c4.", ONDA_CUADRADA, 60, 130); }
static void teclas(void) {
    static u8 escape;
    while (UART_ESTADO & 2) {
        u32 c = UART_DATO; rng ^= c << 9 ^ leer_csr(mcycle); if (!rng) rng = 1;
        if (escape == 1) { escape = c == '[' ? 2 : 0; continue; }
        if (escape == 2) { escape = 0; if (c < 'A' || c > 'D') continue; c = "wsda"[c - 'A']; }
        if (c == 27) { escape = 1; continue; }
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == 'p') modo_auto ^= 1;
        else if (c == 'r') empezar();
        else if (c == 'm') sin_musica ^= 1;
        else for (u32 d = 0; d < 4; d++) if ("wdsa"[d] == (char)c) { modo_auto = 0; pac.sig_dir = d; }
    }
}

int main(void) {
    grafico_esperar(); video_modo(1); rng = AZAR | 1; nivel = 1; colorear_muros();
    preparar(); empezar();
    for (;;) {
        teclas();
        if (pausa_t) {
            if (!--pausa_t) {
                u32 e = estado_texto; estado_texto = TX_NADA;
                if (e == TX_FIN) empezar();
                else if (e == TX_NIVEL) { nivel++; cargar_laberinto(); }
                else if (e == TX_GOLPE) preparar_entidades();
            }
        } else {
            reloj++;
            if (poder_t && !--poder_t) for (u32 i = 0; i < 4; i++) if (fant[i].estado == ST_ASUSTADO) fant[i].estado = ST_ACTIVO;
            if (fruta_t) fruta_t--;
            mover();
            if (!extra && puntos >= 10000) { extra = 1; vidas++; musica(6, "o6g>ceg4.", ONDA_CUADRADA, 60, 70); }
            if (!pausa_t && !puntos_rest) { puntos += 500; estado_texto = TX_NIVEL; pausa_t = 130; musica(5, "o5c2e2g2>c2<g2>c8.", ONDA_CUADRADA, 60, 100); }
        }
        ambiente();
        if (!(cuadro & 3)) colorear_muros();
        tablero(); dibujar();
        DISPLAY = bcd(puntos); LEDS = poder_t ? (cuadro & 8 ? 10 : 5) : vidas > 3 ? 15 : (1u << vidas) - 1;
        gpu_esperar(); grafico_ver(pag, 1); pag ^= 1; cuadro++;
    }
}
