// mundo: un juego de plataformas. Las flechas de los lados hacen caminar, la de arriba salta y la de abajo detiene; m
// quita la música y q termina. Se aplasta a las babas cayéndoles encima; los picos y los hoyos cuestan una vida, y la bandera guarda el lugar.
// Es el de plataformas del manual (sección 7), ya crecido: un mundo de 128 cuadros, tres planos, enemigos, animación y final.
//
// A 640 x 360 puntos de 2 x 2 pixeles y 60 cuadros por segundo. Los planos se dibujan una sola vez; en cada cuadro gpu
// copia la parte que se ve de cada uno, los de atrás más despacio, y encima lo que se mueve.
#include "misiri.h"

enum { ANCHO = 640, ALTO = 360, LADO = 32, FILAS = 11, TRAMOS = 4, COLUMNAS = 32 * TRAMOS,      // El mundo: 4096 x 352 puntos
       ARRIBA = ALTO - FILAS * LADO,
       DIBUJOS = 2, MUNDO = 3, CIELOS = 4, LOMAS = 5,        // Las imágenes 0 y 1 se ven; estas guardan
       BABAS = 16, CHISPAS = 24, VIDAS = 3 };
// Los colores, por gamas de 8 tonos, de oscuro a claro; el 0 es transparente
enum { CAFE = 8, PIEL = 16, ROJO = 24, MARINO = 32, VERDE = 40, ORO = 48, GRIS = 56, HOJA = 64, PASTO = 72, TIERRA = 80, BARRO = 88,
       MONTE = 96, LOMA = 104, CIELO = 112, NUBE = 144, NEGRO = 1, BLANCO = 2 };

// ---- El mundo, en cuatro tramos. # suelo, = ladrillo, o moneda, e baba, ^ picos, b bandera, M meta, a árbol, f flor
static const char tramos[TRAMOS][FILAS][33] = { {
    "................................", "................................", "................................", "................................",
    "..........................ooo...", ".............ooo..........===...", ".............===................", ".......o............ooo.........",
    "..f...===..f.a....e.===.f..e..a.", "################################", "################################" }, {
    "................................", "................................", "................................", "................................",
    "................................", ".........o..........o.o.........", "........===......o.=====........", "....oo........o.................",
    "a..e....f......===.f.....e.^^.b.", "#####..######...######..########", "#####..######...######..########" }, {
    "................................", "......................o.........", ".....................===........", "................oo...........o..",
    "...............====.........===.", "..........o.....................", ".........===...........o........", "....oo................===.......",
    "..f.==...e....f..^^^..f..e.e..b.", "##########..####################", "##########..####################" }, {
    "................................", "................................", "................................", "................................",
    "............ooo.................", "......oo....===...oo............", ".....====........====...........", "................................",
    ".f.e.^^....e..f....^^..e..a..M..", "########..#####...##############", "########..#####...##############" } };
static char mundo[FILAS][COLUMNAS];
static u32 suelo(s32 f, s32 c) { return f >= 0 && f < FILAS && c >= 0 && c < COLUMNAS && mundo[f][c] == '#'; }
static u32 solido(s32 x, s32 y) {                            // ¿Hay suelo o ladrillo en el punto (x, y)?
    if (x < 0 || x >= COLUMNAS * LADO) return 1;             // Las orillas del mundo detienen
    if (y < 0 || y >= FILAS * LADO) return 0;                // Arriba y abajo no hay nada
    char q = mundo[y / LADO][x / LADO];
    return q == '#' || q == '=';
}

// ---- Los dibujos se hacen con óvalos sombreados en este cuadro, y de ahí pasan a una imagen
static u8 t[96][96] __attribute__((aligned(4)));
static u32 ruido(u32 x, u32 y) { u32 h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static inline float raiz(float x) { asm ("fsqrt.s %0, %0" : "+r"(x)); return x; }
static float onda(float x) { x -= (float)(s32)x; x = x * 2 - 1; return 4 * x * (1 - (x < 0 ? -x : x)); }     // Un seno, con x en vueltas
static u32 tono(u32 gama, s32 k) { return gama + (k < 0 ? 0 : k > 7 ? 7 : k); }
static void ovalo(float cx, float cy, float rx, float ry, u32 gama) {      // Con luz de arriba a la izquierda
    for (s32 y = 0; y < 96; y++) for (s32 x = 0; x < 96; x++) {
        float a = ((float)x + 0.5f - cx) / rx, b = ((float)y + 0.5f - cy) / ry, r = a * a + b * b;
        if (r < 1) t[y][x] = tono(gama, (s32)(1.5f + 4.5f * raiz(1 - r) - 1.6f * a - 2.6f * b));
    }
}
static void caja(s32 x0, s32 y0, s32 x1, s32 y1, u32 c) { for (s32 y = y0; y < y1; y++) for (s32 x = x0; x < x1; x++) t[y][x] = c; }
static void contorno(void) {                                 // Una orilla oscura: separa el dibujo del fondo
    for (s32 y = 0; y < 96; y++) for (s32 x = 0; x < 96; x++)
        if (!t[y][x] && ((x && t[y][x - 1] > 2) || (x < 95 && t[y][x + 1] > 2) || (y && t[y - 1][x] > 2) || (y < 95 && t[y + 1][x] > 2))) t[y][x] = NEGRO;
}
static void guardar(u32 imagen, u32 x, u32 y, u32 ancho, u32 alto) {       // Pasa a la imagen lo que no es transparente, y limpia
    for (u32 j = 0; j < alto; j++) for (u32 i = 0; i < ancho; i++) if (t[j][i]) GRAFICO_IMAGEN(imagen)[(y + j) * GRAFICO_RENGLON + x + i] = t[j][i];
    memset(t, 0, sizeof t);
}
// En DIBUJOS: seis poses de 48 x 48, cuatro caras de la moneda de 32, tres babas de 32 y dos banderas de 32 x 96
enum { QUIETO, CORRE, SALTA = CORRE + 4 };
static void heroe(u32 pose) {
    static const s8 pie[6][4] = { { -4, 0, 4, 0 }, { 9, -1, -9, -4 }, { 3, 0, -3, -7 }, { -9, -4, 9, -1 }, { -3, -7, 3, 0 }, { 9, -6, -8, -2 } };       // Los dos pies: x, y
    const s8 *q = pie[pose]; float baja = pose == CORRE || pose == CORRE + 2 ? 1 : 0;
    for (u32 k = 0; k < 2; k++) {                            // La pierna de atrás y la de adelante, en tres óvalos, y el zapato
        float px = q[2 - 2 * k], py = q[3 - 2 * k];
        for (float i = 0; i < 4; i++) ovalo(24 + px * i / 4, 33 + (9 + py) * i / 4, 4.2f, 4.5f, MARINO);
        ovalo(26 + px, 44 + py, 6, 3.4f, CAFE);
        if (!k) { ovalo(24 - px * 0.9f, 28, 3.6f, 5, ROJO); ovalo(24 - px * 1.2f, 32, 3, 3, PIEL); }                        // El brazo de atrás
        else ovalo(24, 27 + baja, 8.5f, 9, ROJO);
    }
    ovalo(24 + q[2] * 0.9f, 28, 3.6f, 5, ROJO); ovalo(24 + q[2] * 1.2f, 32, 3, 3, PIEL);
    ovalo(25, 14 + baja, 8.5f, 8, PIEL); ovalo(33, 16 + baja, 2.5f, 2, PIEL);
    caja(28, 12 + baja, 30, 16 + baja, NEGRO);
    ovalo(24, 9 + baja, 15, 3.6f, CAFE); ovalo(24, 5 + baja, 8.5f, 5.5f, CAFE);        // El sombrero
    for (u32 x = 16; x < 33; x++) t[(u32)(8 + baja)][x] = tono(ROJO, 5);
    contorno(); guardar(DIBUJOS, 48 * pose, 0, 48, 48);
}
static void dibujos(void) {
    static const u8 ancho[4] = { 11, 8, 3, 8 };
    for (u32 k = 0; k < 6; k++) heroe(k);
    for (u32 k = 0; k < 4; k++) {                            // La moneda gira
        ovalo(16, 16, ancho[k], 11, ORO);
        if (ancho[k] > 4) for (s32 y = 10; y < 22; y++) for (s32 x = 16 - ancho[k] / 3; x < 16 + ancho[k] / 3; x++) t[y][x] = tono(ORO, y == 10 || x == 16 - ancho[k] / 3 ? 2 : 7);
        contorno(); guardar(DIBUJOS, 32 * k, 48, 32, 32);
    }
    for (u32 k = 0; k < 3; k++) {                            // La baba: dos pasos y aplastada
        float alto = k == 2 ? 5 : 12 - (float)k * 2, cy = 31 - alto;
        ovalo(16, cy + 1, 13 + (float)k, alto, VERDE); caja(0, 31, 32, 32, 0);
        if (k < 2) for (u32 i = 0; i < 2; i++) { ovalo(12 + 9 * (float)i, cy - 2, 3.4f, 3.8f, NUBE); caja(11 + 9 * i, (s32)cy - 3, 14 + 9 * i, (s32)cy + 1, NEGRO); }
        contorno(); guardar(DIBUJOS, 128 + 32 * k, 48, 32, 32);
    }
    for (u32 k = 0; k < 2; k++) {                            // Banderas: sin tocar y ya guardada
        caja(5, 6, 9, 64, tono(GRIS, 6)); caja(8, 6, 9, 64, tono(GRIS, 2)); ovalo(7, 5, 4, 4, ORO);
        for (s32 x = 9; x < 31; x++) for (s32 y = 9; y < 30; y++) { s32 h = (s32)(2 * onda((float)x / 22)); if (y + h < 30 && y + h > 9) t[y + h][x] = tono(k ? VERDE : ROJO, 5 + h - (y > 24)); }
        contorno(); guardar(DIBUJOS, 288 + 32 * k, 0, 32, 64);
    }
}
static void escenario(void) {
    static u8 fila[2048] __attribute__((aligned(4)));
    // Atrás: el cielo con nubes y los montes; en medio, las lomas, con el resto transparente
    for (s32 y = 0; y < ALTO; y++) {
        for (u32 x = 0; x < 1152; x++) {
            u32 r = ruido(x, y); float f = (float)x / 1152;
            s32 monte = (s32)(215 - 34 * onda(f * 3.1f) - 20 * onda(f * 7.3f + 0.2f) - 6 * onda(f * 23)), c = y * 124 / 260 + (r & 3), h = y - monte;
            fila[x] = h >= 0 ? tono(MONTE, (30 - h / 4 + (s32)(r & 3)) / 4) : (u32)(CIELO + (c / 4 > 31 ? 31 : c / 4));
        }
        grafico_renglon(CIELOS, y, fila, 1152);
        for (u32 x = 0; x < 2048; x++) {
            float f = (float)x / 2048; s32 h = y - (s32)(268 - 26 * onda(f * 5) - 14 * onda(f * 11 + 0.3f) - 3 * onda(f * 47));
            fila[x] = h < 0 ? 0 : tono(LOMA, (31 - h / 3 + (s32)(ruido(x, y) & 3)) / 4 - (h > 3 && ruido(x >> 3, y >> 2) % 9 == 0));
        }
        grafico_renglon(LOMAS, y, fila, 2048);
    }
    for (u32 k = 0; k < 14; k++) {                           // Las nubes: óvalos encimados
        u32 r = ruido(k, 99); float a = 0.6f + (float)(r & 7) * 0.08f;
        ovalo(24, 34, 20 * a, 9 * a, NUBE); ovalo(62, 34, 24 * a, 10 * a, NUBE); ovalo(36, 26, 17 * a, 14 * a, NUBE); ovalo(54, 27, 13 * a, 11 * a, NUBE);
        guardar(CIELOS, k * 82 + (r >> 4 & 15), 8 + (r >> 8 & 63), 96, 56);
    }
    // Adelante: el mundo. Mide 4096 puntos de largo y un renglón de la imagen, 2048: la segunda mitad va abajo de la primera
    gpu_llenar(GPU_LUGAR(MUNDO, 0, 0), 2048, 1024, 0); gpu_esperar();
    for (u32 k = 0; k < COLUMNAS * FILAS * 2; k++) {         // Dos vueltas: primero los árboles, y lo demás encima
        s32 f = k / COLUMNAS % FILAS, c = k % COLUMNAS;
        u32 X = c % 64 * LADO, Y = c / 64 * 512 + f * LADO; char q = mundo[f][c];
        if ((q == 'a') != (k < COLUMNAS * FILAS)) continue;
        if (q == '#') for (s32 y = 0; y < LADO; y++) for (s32 x = 0; x < LADO; x++) {      // Con pasto donde arriba no hay más suelo
            u32 gx = c * LADO + x, gy = f * LADO + y, r = ruido(gx, gy), piedra = ruido((gx + (gy >> 3) * 5) / 11, gy / 8);
            s32 k = 4 + (s32)(r % 3) - 1 + (piedra % 7 == 0 ? 2 : 0) - (gy % 8 == 7 && piedra % 7 == 0 ? 3 : 0) - (f - 9) - (y > 20 && !suelo(f + 1, c));
            if ((x < 3 && !suelo(f, c - 1)) || (x > 28 && !suelo(f, c + 1))) k -= 2;
            s32 hierba = 8 + (s32)(ruido(gx >> 1, 7) % 6);
            t[y][x] = suelo(f - 1, c) || y > hierba ? tono(TIERRA, y < hierba + 3 && !suelo(f - 1, c) ? 1 : k) : tono(PASTO, 7 - y / 2 + (s32)(ruido(gx >> 1, gy >> 2) % 3));
        }
        if (q == '=') for (s32 y = 0; y < LADO; y++) for (s32 x = 0; x < LADO; x++) {
            u32 bx = (x + (y >> 4) * 8) & 15, by = y & 15;
            t[y][x] = bx == 15 || by == 15 ? tono(CAFE, 1) : tono(BARRO, 4 + (s32)(ruido(c * LADO + x, y) % 2) + (bx == 0 || by == 0 ? 2 : 0) - (bx == 14 || by == 14 ? 2 : 0));
        }
        if (q == '^') for (s32 y = 6; y < LADO; y++) for (s32 x = 0; x < LADO; x++) { s32 a = x % 16 - 8, m = (y - 6) * 8 / 26; if (a >= -m && a < m) t[y][x] = tono(GRIS, a < -1 ? 7 : a < 2 ? 5 : 2); }
        if (q == 'f') { caja(15, 18, 17, 32, tono(HOJA, 4)); for (u32 k = 0; k < 4; k++) ovalo(16 + (k & 1 ? 0 : k ? 5 : -5), 14 + (k & 1 ? k > 1 ? 5 : -5 : 0), 4, 4, c & 1 ? ROJO : NUBE); ovalo(16, 14, 3, 3, ORO); }
        if (q == '#' || q == '=' || q == '^' || q == 'f') { if (q == '^') contorno(); guardar(MUNDO, X, Y, LADO, LADO); }
        if (q == 'a') {                                      // De 96 x 96
            for (s32 y = 50; y < 96; y++) for (s32 x = 42; x < 54; x++) t[y][x] = tono(CAFE, 6 - (x - 42) / 2 + (s32)(ruido(x, y >> 2) % 2));
            ovalo(30, 46, 24, 20, HOJA); ovalo(66, 46, 25, 21, HOJA); ovalo(48, 28, 28, 24, HOJA); ovalo(48, 50, 22, 14, HOJA);
            contorno(); guardar(MUNDO, X < LADO ? 0 : X - LADO, Y - 64, 96, 96);
        }
        if (q == 'M') {                                      // La meta: dos postes con un lienzo a cuadros
            caja(4, 0, 9, 96, tono(GRIS, 6)); caja(87, 0, 92, 96, tono(GRIS, 6)); caja(8, 0, 9, 96, tono(GRIS, 2)); caja(91, 0, 92, 96, tono(GRIS, 2));
            for (s32 y = 4; y < 34; y++) for (s32 x = 9; x < 87; x++) t[y][x] = ((x - 9) / 10 + (y - 4) / 10) & 1 ? tono(GRIS, 0) : tono(NUBE, 6);
            contorno(); guardar(MUNDO, X - LADO, Y - 64, 96, 96);
        }
    }
}
static void gama(u32 lugar, u32 n, u32 de, u32 a) {
    for (u32 k = 0; k < n; k++) {
        u32 r = 0;
        for (u32 s = 0; s < 24; s += 8) { s32 x = de >> s & 255, y = a >> s & 255; r |= (u32)(x + (y - x) * (s32)k / (s32)(n - 1)) << s; }
        GRAFICO_PALETA[lugar + k] = r;
    }
}

// ---- El juego
static struct { float x; s32 fila, vx, aplastada; } babas[BABAS];           // vx, 0: ya no está
static struct { float x, y, vx, vy; u32 vida; } chispas[CHISPAS];
static u32 chispa, p;                                        // p: la imagen que no se ve
static void copiar(u32 u, u32 v, s32 x, s32 y, u32 ancho, u32 alto, u32 opciones) {
    if (x > -(s32)ancho && x < ANCHO && y < ALTO && y >= 0) {                               // Por la izquierda no se puede asomar: se recorta
        u32 corta = x < 0 ? -x : 0;
        gpu_copiar(GPU_LUGAR(DIBUJOS, u + (opciones & GPU_ESPEJO_X ? 0 : corta), v), GPU_LUGAR(p, x + corta, y), ancho - corta, y + (s32)alto > ALTO ? (u32)(ALTO - y) : alto, GPU_TRANSPARENTE(0) | opciones);
    }
}
// Lo que se oye. Voces: 0, la melodía; 1, el bajo; de la 4 a la 6, los efectos
static u32 sin_musica;
static void tocar_musica(u32 si) {
#define RE  "d2a2>d2<a2"
#define SOL "<g2>d2g2d2"
#define LA  "<a2>e2a2e2"
#define MIM "<e2b2>e2<b2>"
#define SIM "<b2>f+2b2f+2"
    si = si && !sin_musica;
    musica(0, si ? "o5d2f+a2f+d2" "b2gb2a2r" "a2f+a2>d2<r" "g2ec+2e2r" "d2f+a2f+d2" "b2>d<b2a2r" "g2f+e2f+g2" "a6r2"
                   ">d2c+<b2>c+d2<" "a2f+d2f+a2" "g2ab2ag2" "f+2ga4r" "e2f+g2f+e2" "a2b>c+2<ba2" "d2a2f+2a2" "d4r4" : 0, ONDA_PULSO, 50, 130);
    musica(1, si ? "o3" RE SOL RE LA RE SOL MIM LA SIM RE SOL RE MIM LA RE "d2a2d4" : 0, ONDA_TRIANGULO, 110, 130);
}
static u32 jugar(void) {                                     // 0: q
    float x = 64, y = 200, vx = 0, vy = 0, camara = 0, sx = 64, sy = 200;     // En puntos del mundo; (sx, sy), donde se empieza otra vez
    s32 quiere = 0, espejo = 0, vidas = VIDAS, monedas = 0, bandera = -1, cayendo = 0;
    u32 parte = 0, aire = 9, salto = 0, cambio = 1, total = 0, n = 0, inicio = leer_csr(mcycle), segundos = 0;
    for (u32 f = 0; f < FILAS; f++) for (u32 c = 0; c < COLUMNAS; c++) {
        char q = mundo[f][c] = tramos[c / 32][f][c % 32];
        total += q == 'o';
        if (q == 'e' && n < BABAS) { babas[n].x = c * LADO; babas[n].fila = f; babas[n].vx = -1; babas[n++].aplastada = 0; }
    }
    tocar_musica(1);
    for (u32 cuadro = 0;; cuadro++) {
        // 1. Leer. Una flecha son tres bytes: ESC, [ y una letra
        while (UART_ESTADO & 2) {
            u8 k = UART_DATO;
            if (k == 'q') { tocar_musica(0); return 0; }
            if (k == 'm') { sin_musica ^= 1; tocar_musica(1); }
            if (parte == 2) {
                if (k == 'C') quiere = 1;
                if (k == 'D') quiere = -1;
                if (k == 'B') quiere = 0;
                if (k == 'A') salto = 7;                     // Se vale apretar un poco antes de tocar el suelo
            }
            parte = k == 27 ? 1 : parte == 1 && k == '[' ? 2 : 0;
        }
        // 2. Mover. Se choca con un cuerpo de 18 x 38; al perder una vida, cae sin chocar con nada
        if (salto) salto--;
        if (!cayendo) {
            vx += ((float)quiere * 3.8f - vx) * 0.18f;
            if (quiere) espejo = quiere < 0 ? GPU_ESPEJO_X : 0;
            s32 frente = (s32)(x + vx) + (vx > 0 ? 18 : 0);
            if (!solido(frente, (s32)y + 1) && !solido(frente, (s32)y + 20) && !solido(frente, (s32)y + 37)) x += vx; else vx = 0;
            if (salto && aire < 6) { vy = -11.4f; aire = 9; salto = 0; sonar(4, ONDA_PULSO, 58, 55, 160, 12); }                    // Y se vale saltar un poco después de la orilla
        }
        vy += 0.56f;
        if (vy > 13) vy = 13;
        s32 borde = (s32)(y + vy) + (vy > 0 ? 38 : 0);
        if (aire < 9) aire++;
        if (cayendo || (!solido((s32)x + 1, borde) && !solido((s32)x + 17, borde))) y += vy;
        else { if (vy > 0) { aire = 0; y = (float)(borde / LADO * LADO - 38); } vy = 0; }
        s32 mala = 0, c = (s32)(x + 9) / LADO, f = (s32)(y + 20) / LADO;
        for (s32 j = f - 1; j <= f + 1; j++) if (!cayendo && j >= 0 && j < FILAS && c < COLUMNAS) {
            char q = mundo[j][c];
            if (q == 'o' && y < j * LADO + 28 && y + 38 > j * LADO + 4) {                   // Una moneda, con sus chispas
                mundo[j][c] = '.'; monedas++; cambio = 1; musica(5, "o6f+a3.", ONDA_CUADRADA, 45, 55);
                for (u32 k = 0; k < 6; k++) {
                    chispas[chispa].x = (float)(c * LADO + 14); chispas[chispa].y = (float)(j * LADO + 14); chispas[chispa].vida = 22;
                    chispas[chispa].vx = (float)(s32)k - 2.5f; chispas[chispa].vy = -3 - (float)(k * 5 % 3); chispa = (chispa + 1) % CHISPAS;
                }
            }
            if (q == '^' && y + 38 > j * LADO + 14 && vy > 0) mala = 1;
            if (q == 'b' && bandera < c) { bandera = c; sx = (float)(c * LADO); sy = (float)(j * LADO - 8); musica(5, "o5df+a>d4.", ONDA_CUADRADA, 60, 70); }
            if (q == 'M') {
                tocar_musica(0); musica(4, "o5df+a>d<gb>dg<a>c+ea>d8.", ONDA_CUADRADA, 60, 90);
                pantalla_cursor(1, 0); imprimir("Llegaste con "); imprimir_num(monedas); imprimir(" de "); imprimir_num(total); imprimir(" monedas en "); imprimir_num(segundos); imprimir(" s. Una tecla para otra vez");
                return leer_car() != 'q';
            }
        }
        for (u32 k = 0; k < n; k++) if (babas[k].vx) {
            if (babas[k].aplastada) { if (--babas[k].aplastada == 0) babas[k].vx = 0; continue; }
            s32 bx = (s32)babas[k].x + babas[k].vx * (cuadro & 1), adelante = bx + (babas[k].vx > 0 ? 30 : 1), by = babas[k].fila * LADO;
            if (solido(adelante, by + 20) || !solido(adelante, by + 40) || mundo[babas[k].fila][adelante / LADO] == '^') babas[k].vx = -babas[k].vx; else babas[k].x = (float)bx;    // Se regresa
            if (!cayendo && x + 18 > bx + 4 && x < bx + 28 && y + 38 > by + 10 && y < by + 30) {
                if (vy > 1 && y + 38 < by + 28) { babas[k].aplastada = 24; vy = salto ? -11.4f : -7; sonar(6, ONDA_TRIANGULO, 60, 200, 110, -18); } else mala = 1;
            }
        }
        if (!cayendo && (mala || y > ALTO)) { vidas--; cambio = 1; cayendo = 50; vy = -9; sonar(6, ONDA_SIERRA, 64, 90, 600, -26); }
        if (cayendo && --cayendo == 0) {
            if (!vidas) { tocar_musica(0); musica(4, "o5a2f2d2<a6.", ONDA_PULSO, 80, 110); pantalla_cursor(1, 0); imprimir("Se acabaron las vidas. Una tecla para otra vez"); return leer_car() != 'q'; }
            x = sx; y = sy; vx = vy = 0; quiere = 0; espejo = 0;
        }
        if (leer_csr(mcycle) - inicio >= FRECUENCIA) { inicio += FRECUENCIA; segundos++; cambio = 1; }

        // 3. Dibujar los planos y encima lo que se mueve
        camara += (x + (float)quiere * 90 - ANCHO / 2 - camara) * 0.07f;                     // Se adelanta hacia donde camina
        if (camara < 0) camara = 0;
        if (camara > COLUMNAS * LADO - ANCHO) camara = COLUMNAS * LADO - ANCHO;
        s32 k0 = (s32)camara, corte = 2048 - k0;
        gpu_copiar(GPU_LUGAR(CIELOS, k0 / 7, 0), GPU_LUGAR(p, 0, 0), ANCHO, 300, 0);
        gpu_copiar(GPU_LUGAR(LOMAS, k0 * 2 / 5, 220), GPU_LUGAR(p, 0, 220), ANCHO, ALTO - 220, GPU_TRANSPARENTE(0));
        if (corte > 0) gpu_copiar(GPU_LUGAR(MUNDO, k0, LADO), GPU_LUGAR(p, 0, ARRIBA + LADO), corte < ANCHO ? corte : ANCHO, (FILAS - 1) * LADO, GPU_TRANSPARENTE(0));
        if (corte < ANCHO) gpu_copiar(GPU_LUGAR(MUNDO, corte > 0 ? 0 : -corte, 512 + LADO), GPU_LUGAR(p, corte > 0 ? corte : 0, ARRIBA + LADO), corte > 0 ? ANCHO - corte : ANCHO, (FILAS - 1) * LADO, GPU_TRANSPARENTE(0));
        for (s32 j = 0; j < FILAS; j++) for (s32 i = k0 / LADO; i <= (k0 + ANCHO) / LADO && i < COLUMNAS; i++) {
            if (mundo[j][i] == 'o') copiar(32 * ((cuadro / 7 + i) & 3), 48, i * LADO - k0, ARRIBA + j * LADO, 32, 32, 0);
            if (mundo[j][i] == 'b') copiar(bandera >= i ? 320 : 288, 0, i * LADO - k0, ARRIBA + j * LADO - 32, 32, 64, 0);
        }
        for (u32 k = 0; k < n; k++) if (babas[k].vx) copiar(babas[k].aplastada ? 192 : 128 + 32 * (cuadro / 14 & 1), 48, (s32)babas[k].x - k0, ARRIBA + babas[k].fila * LADO, 32, 32, babas[k].vx > 0 ? 0 : GPU_ESPEJO_X);
        u32 pose = cayendo || aire > 3 ? SALTA : vx > 0.6f || vx < -0.6f ? CORRE + (cuadro / 5 & 3) : QUIETO;
        copiar(48 * pose, 0, (s32)x - 15 - k0, ARRIBA + (s32)y - 9, 48, 48, espejo);
        for (u32 k = 0; k < CHISPAS; k++) if (chispas[k].vida) {
            chispas[k].vida--; chispas[k].x += chispas[k].vx; chispas[k].y += chispas[k].vy; chispas[k].vy += 0.3f;
            s32 a = (s32)chispas[k].x - k0, b = ARRIBA + (s32)chispas[k].y;
            if (a >= 0 && a < ANCHO - 4 && b >= 0 && b < ALTO - 4) gpu_llenar(GPU_LUGAR(p, a, b), 3, 3, ORO + 5 + (k & 1));
        }
        if (cambio) {
            cambio = 0; DISPLAY = bcd(monedas); LEDS = (1 << vidas) - 1;
            pantalla_cursor(0, 0); imprimir("Monedas "); imprimir_num(monedas); imprimir_car('/'); imprimir_num(total); imprimir("   Vidas "); imprimir_num(vidas); imprimir("   Tiempo "); imprimir_num(segundos); imprimir("  ");
        }
        gpu_esperar();
        // 4. Mostrar, en cuanto empiece el cuadro siguiente
        grafico_ver(p, 2);
        p ^= 1;
    }
}

int main(void) {
    static const struct { u8 lugar, n; u32 de, a; } gamas[] = {
        { CAFE, 8, 0x241008, 0xB07038 }, { PIEL, 8, 0x8C4C30, 0xFFE0C0 }, { ROJO, 8, 0x600818, 0xFF6858 }, { MARINO, 8, 0x0C1430, 0x5070C0 }, { VERDE, 8, 0x0C4028, 0x90F078 },
        { ORO, 8, 0x804008, 0xFFF090 }, { GRIS, 8, 0x303848, 0xE8F0F8 }, { HOJA, 8, 0x0C3018, 0x70C050 }, { PASTO, 8, 0x246020, 0xA0E858 }, { TIERRA, 8, 0x3C2010, 0xC08850 },
        { BARRO, 8, 0x501808, 0xF08858 }, { MONTE, 8, 0x5878A8, 0xA8C0E0 }, { LOMA, 8, 0x347050, 0x88C080 }, { CIELO, 32, 0x3078D8, 0xE0F4FF }, { NUBE, 8, 0xA0B4D8, 0xFFFFFF } };
    grafico_esperar();
    video_modo(1);                                           // 1280 x 720 a 60 cuadros por segundo
    pantalla_formato(80, 2, 1, 0); pantalla_lugar(8, 4);
    imprimir("Construyendo el mundo...");
    GRAFICO_PALETA[NEGRO] = 0x181018; GRAFICO_PALETA[BLANCO] = 0xFFFFFF;
    for (u32 k = 0; k < sizeof gamas / sizeof gamas[0]; k++) gama(gamas[k].lugar, gamas[k].n, gamas[k].de, gamas[k].a);
    gpu_llenar(GPU_LUGAR(DIBUJOS, 0, 0), 512, 96, 0); gpu_esperar();
    for (u32 f = 0; f < FILAS; f++) for (u32 c = 0; c < COLUMNAS; c++) mundo[f][c] = tramos[c / 32][f][c % 32];
    dibujos(); escenario();
    do imprimir_car('\f'); while (jugar());
    return 0;
}
