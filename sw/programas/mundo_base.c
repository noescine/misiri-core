// mundo_base: alguien que camina y salta por un mundo de cuadros más ancho que la pantalla (mundo es el mismo, ya
// crecido). Las flechas de los lados lo hacen caminar, la de arriba salta, la de abajo lo detiene, y q termina.
#include "misiri.h"

enum { ANCHO = 320, ALTO = 180, ESCALA = 4,                  // 1280 x 720 pixeles, con puntos de 4 x 4
       LADO = 16, FILAS = 11, COLUMNAS = 64,                 // El mundo: 1024 x 176 puntos
       ARRIBA = ALTO - FILAS * LADO,                         // Los 4 puntos que sobran, de cielo
       DIBUJOS = 2, MUNDO = 3 };                             // Las imágenes 0 y 1 se ven; estas guardan

// Los colores, y la letra de cada uno en los dibujos. El punto es el cielo, y también lo transparente
static const char letras[] = ".gtrjoapcsn";
static const u32 colores[] = { 0x70B8F0, 0x48A848, 0x90602C, 0xC86038, 0x783818, 0xFFC830, 0xFFF0A0,
                               0xF4C8A0, 0x5A3420, 0xD83850, 0x283048 };

// Seis dibujos de 8 x 8, uno junto al otro: pasto, tierra, ladrillo, moneda, de pie y dando un paso
enum { PASTO, TIERRA, LADRILLO, MONEDA, DE_PIE, PASO };
static const char dibujos[8][49] = {
    "ggggggggttttttttrrrjrrrr..........cccc....cccc..",
    "gtggtggtttjtttttrrrjrrrr..oooo...cccccc..cccccc.",
    "ttttttttttttttttjjjjjjjj.oaaaao...npnp....npnp..",
    "ttjtttttttttttjtrrrrrrrj.oaooao...pppp....pppp..",
    "tttttjttttttttttrrrrrrrj.oaooao..ssssss..ssssss.",
    "tttttttttjttttttjjjjjjjj.oaaaao..pssssp..pssssp.",
    "tjttttttttttttttrrrjrrrr..oooo....n..n....nnn...",
    "ttttttjtttttjtttjjjjjjjj..........n..n...n...n.." };

static char mundo[FILAS][COLUMNAS + 1] = {
    "................................................................",
    "................................................................",
    "................................................................",
    "..........................................o.....................",
    ".........................o...............===....................",
    "............o...........===.........o..............o............",
    "...........===....................=====...........===.....o.....",
    "......o............o........o................o...........===....",
    "....=====.........===................................=..........",
    "##################..##########...################..#############",
    "##################..##########...################..#############" };

static u32 color(char c) { u32 k = 0; while (letras[k] != c) k++; return k; }
static u32 solido(s32 x, s32 y) {                           // ¿Hay suelo o ladrillo en el punto (x, y)?
    if (x < 0 || x >= COLUMNAS * LADO) return 1;             // Las orillas del mundo detienen
    if (y < 0 || y >= FILAS * LADO) return 0;                // Arriba y abajo no hay nada
    return mundo[y / LADO][x / LADO] == '#' || mundo[y / LADO][x / LADO] == '=';
}

int main(void) {
    grafico_esperar();
    video_modo(1);                                           // 1280 x 720 a 60 cuadros por segundo
    for (u32 k = 0; k < sizeof colores / sizeof colores[0]; k++) GRAFICO_PALETA[k] = colores[k];
    for (u32 y = 0; y < 8; y++)                              // Los dibujos: cada letra es un punto
        for (u32 x = 0; x < 48; x++) GRAFICO_IMAGEN(DIBUJOS)[y * GRAFICO_RENGLON + x] = color(dibujos[y][x]);

    // El mundo entero se dibuja una sola vez. Después, cada cuadro copia la parte que se ve
    gpu_llenar(GPU_LUGAR(MUNDO, 0, 0), COLUMNAS * LADO, ALTO, 0);
    for (u32 f = 0; f < FILAS; f++) for (u32 c = 0; c < COLUMNAS; c++) {
        if (mundo[f][c] == '.') continue;
        u32 d = mundo[f][c] == '=' ? LADRILLO : mundo[f][c] == 'o' ? MONEDA : mundo[f - 1][c] == '#' ? TIERRA : PASTO;
        gpu_copiar(GPU_LUGAR(DIBUJOS, 8 * d, 0), GPU_LUGAR(MUNDO, c * LADO, ARRIBA + f * LADO), 8, 8, GPU_ESCALA(2));
    }
    pantalla_formato(40, 1, 1, 0);                           // Un renglón de texto sobre la imagen
    pantalla_lugar(16, 16);
    imprimir("Monedas: 0");

    float x = 32, y = 64, vx = 0, vy = 0;                    // En puntos del mundo, y puntos por cuadro
    u32 monedas = 0, parte = 0, espejo = 0, piso = 0;
    for (u32 t = 0;; t++) {
        // 1. Las teclas que llegaron, sin esperar. Una flecha son tres bytes: ESC, [ y una letra
        while (UART_ESTADO & 2) {
            char k = UART_DATO;
            if (k == 'q') return 0;
            if (parte == 2) {
                if (k == 'C') { vx = 2; espejo = 0; }
                if (k == 'D') { vx = -2; espejo = GPU_ESPEJO_X; }
                if (k == 'B') vx = 0;
                if (k == 'A' && piso) vy = -5.6f;
            }
            parte = k == 27 ? 1 : parte == 1 && k == '[' ? 2 : 0;
        }
        // 2. Mover: primero de lado y luego de arriba a abajo. Si choca, no avanza
        s32 frente = (s32)(x + vx) + (vx > 0 ? 12 : 3);
        if (!solido(frente, (s32)y + 2) && !solido(frente, (s32)y + 15)) x += vx;
        vy += 0.28f;                                         // La gravedad
        if (vy > 6) vy = 6;
        s32 borde = (s32)(y + vy) + (vy > 0 ? 16 : 1);       // Los pies, o la cabeza
        piso = 0;
        if (!solido((s32)x + 4, borde) && !solido((s32)x + 11, borde)) y += vy;
        else {
            if (vy > 0) { piso = 1; y = borde / LADO * LADO - 16; }   // Parado justo en la orilla
            vy = 0;
        }
        if (y > ALTO) { x = 32; y = 64; vx = 0; }            // Se cayó: desde el principio
        u32 f = ((s32)y + 8) / LADO, c = ((s32)x + 8) / LADO;
        if (y > 0 && f < FILAS && mundo[f][c] == 'o') {      // Una moneda: se quita del mundo y de su dibujo
            mundo[f][c] = '.';
            gpu_llenar(GPU_LUGAR(MUNDO, c * LADO, ARRIBA + f * LADO), LADO, LADO, 0);
            DISPLAY = bcd(++monedas);
            imprimir("\fMonedas: "); imprimir_num(monedas);
        }
        // 3. Dibujar en la imagen que no se ve: la parte del mundo y, encima, el personaje
        u32 p = t & 1;
        s32 camara = (s32)x - ANCHO / 2;                     // Lo sigue, sin salirse del mundo
        if (camara < 0) camara = 0;
        if (camara > COLUMNAS * LADO - ANCHO) camara = COLUMNAS * LADO - ANCHO;
        gpu_copiar(GPU_LUGAR(MUNDO, camara, 0), GPU_LUGAR(p, 0, 0), ANCHO, ALTO, 0);
        u32 d = vx != 0 && (!piso || (t / 8 & 1)) ? PASO : DE_PIE;    // Camina: 8 cuadros cada dibujo
        gpu_copiar(GPU_LUGAR(DIBUJOS, 8 * d, 0), GPU_LUGAR(p, (s32)x - camara, ARRIBA + (s32)y), 8, 8,
                   GPU_TRANSPARENTE(0) | GPU_ESCALA(2) | espejo);
        gpu_esperar();
        grafico_ver(p, ESCALA);                              // Se ve al empezar el siguiente cuadro
    }
}
