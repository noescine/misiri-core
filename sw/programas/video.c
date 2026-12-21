// video: cuánto tarda el núcleo en preparar un cuadro para una pantalla de 640 x 480, antes de que
// exista el video. Cada escena dibuja en dmem lo que después iría a la memoria de video; si esa
// memoria contesta en el mismo ciclo, como los demás aparatos del bus externo, cuesta lo mismo.
// Da los ciclos de un cuadro, cuántos caben en un segundo a 50 MHz, qué parte gasta de un cuadro
// de 60 Hz (833,333 ciclos) y una huella del dibujo, que debe salir igual en la placa y en la
// simulación. El display muestra el número de escena.
#include "misiri.h"

enum { COLS = 80, FILAS = 30,                 // Texto de 8 x 16 puntos en 640 x 480
       ANCHO1 = 640, ALTO1 = 480,               // Un bit por punto: 38,400 bytes
       CUADROS = 8 };

static u8 texto[FILAS][COLS];
static u8 letras[96][16];                       // Una letra de 8 x 16 por carácter imprimible (de relleno)
static u8 onda[256];                            // Una onda de 0 a 63 para el plasma
static u8 mono[16][16];                         // El dibujo de los sprites; 0 es transparente
// Un byte por punto (RGB332): 160 x 120 ampliado 4 veces, o 320 x 240 ampliado 2, que ocupa 76,800 bytes
static union { u32 w[320 * 240 / 4]; u8 uno[ALTO1][ANCHO1 / 8]; u8 ocho[320 * 240]; } p;
static u32 fila, col, azar, ancho, alto;        // ancho y alto: los de la escena de 8 bits

static u32 siguiente(void) { azar ^= azar << 13; azar ^= azar >> 17; azar ^= azar << 5; return azar; }

// ---- Terminal de texto
static void subir(void) {                       // Todas las filas suben una y la última queda en blanco
    u32 *d = (u32 *)texto, k = 0;
    for (; k < (FILAS - 1) * COLS / 4; k++) d[k] = d[k + COLS / 4];
    for (; k < FILAS * COLS / 4; k++) d[k] = 0x20202020;
}
static void poner(char c) {                     // Como una terminal: salta al final de la fila y sube al final
    if (c == '\n' || col == COLS) {
        col = 0;
        if (++fila == FILAS) { subir(); fila = FILAS - 1; }
        if (c == '\n') return;
    }
    texto[fila][col++] = c;
}
static void poner_num(u32 n) { char c[10]; int k = 0; do c[k++] = '0' + n % 10; while (n /= 10); while (k) poner(c[--k]); }
static void poner_texto(const char *s) { while (*s) poner(*s++); }

// ---- Dibujo
static void punto1(int x, int y) { p.uno[y][x >> 3] |= 0x80 >> (x & 7); }
static void punto8(int x, int y, u8 c) { p.ocho[y * ancho + x] = c; }
static void linea(int x0, int y0, int x1, int y1, int ocho, u8 c) {   // Bresenham
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        if (ocho) punto8(x0, y0, c); else punto1(x0, y0);
        if (x0 == x1 && y0 == y1) return;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
static void borrar(u32 n) { for (u32 k = 0; k < n / 4; k++) p.w[k] = 0; }

// ---- Las escenas: cada una dibuja el cuadro t
static void llenar_pantalla(u32 t) {
    fila = col = 0;
    for (u32 k = 0; k < FILAS * COLS; k++) poner(' ' + 1 + (k + t) % 94);
}
static void una_linea(u32 t) { poner_texto("cuadro "); poner_num(t); poner_texto(" ciclos "); poner_num(t * 12345); poner('\n'); }
static void texto_a_puntos(u32 t) {             // Sin generador de caracteres: la letra la pone el núcleo
    (void)t;
    for (u32 f = 0; f < FILAS; f++)
        for (u32 c = 0; c < COLS; c++) {
            const u8 *l = letras[texto[f][c] - ' '];
            u8 *d = &p.uno[f * 16][c];
            for (u32 r = 0; r < 16; r++) d[r * (ANCHO1 / 8)] = l[r];
        }
}
static void borrar_1(u32 t) { (void)t; borrar(sizeof p.uno); }
static void lineas_1(u32 t) {
    borrar(sizeof p.uno);
    azar = 2463534242u + t;
    for (int k = 0; k < 100; k++) {
        u32 a = siguiente(), b = siguiente();
        linea(a % ANCHO1, (a >> 16) % ALTO1, b % ANCHO1, (b >> 16) % ALTO1, 0, 0);
    }
}
static void borrar_8(u32 t) { (void)t; borrar(ancho * alto); }
static void plasma(u32 t) {
    u8 *d = p.ocho;
    for (u32 y = 0; y < alto; y++)
        for (u32 x = 0; x < ancho; x++)
            *d++ = onda[(2 * x + t) & 255] + onda[(3 * y + 2 * t) & 255] + onda[(x + y + 3 * t) & 255];
}
static void cubo(u32 t) {                       // Un cubo de alambre que gira en dos ejes, con perspectiva
    static const s8 v[8][3] = {{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    static const u8 a[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
    float c = 1, s = 0, escala = alto / 2;      // Ocupa lo mismo de la pantalla en los dos tamaños
    for (u32 k = 0; k < t; k++) { float n = c * 0.99500417f - s * 0.09983342f; s = s * 0.99500417f + c * 0.09983342f; c = n; }
    int px[8], py[8];
    borrar(ancho * alto);
    for (int k = 0; k < 8; k++) {
        float x = v[k][0], y = v[k][1], z = v[k][2];
        float x1 = x * c - z * s, z1 = x * s + z * c;   // Gira en y
        float y1 = y * c - z1 * s, z2 = y * s + z1 * c; // Gira en x
        float f = escala / (z2 + 4.0f);
        px[k] = ancho / 2 + (int)(x1 * f); py[k] = alto / 2 + (int)(y1 * f);
    }
    for (int k = 0; k < 12; k++) linea(px[a[k][0]], py[a[k][0]], px[a[k][1]], py[a[k][1]], 1, 0xFF);
}
static void sprites(u32 t) {                    // 32 dibujos de 16 x 16 que se mueven, con transparencia
    borrar(ancho * alto);
    for (u32 k = 0; k < 32; k++) {
        u32 x0 = (k * 37 + t * (k % 5 + 1)) % (ancho - 16), y0 = (k * 23 + t * (k % 3 + 1)) % (alto - 16);
        u8 *d = &p.ocho[y0 * ancho + x0];
        for (u32 y = 0; y < 16; y++, d += ancho)
            for (u32 x = 0; x < 16; x++) { u8 c = mono[y][x]; if (c) d[x] = c + k; }
    }
}
static void copiar(u32 t) {                     // Pasar un cuadro terminado a la memoria de video
    (void)t;
    u32 n = ancho * alto / 4, *o = p.w, *d = p.w + n;
    for (u32 k = 0; k < n; k++) d[k] = o[k];
}

static u32 huella(const u8 *b, u32 n) { u32 h = 5381; while (n--) h = h * 33 + *b++; return h; }

static void columna(u32 n, u32 ancho, int decimal) {    // Alineado a la derecha; con decimal, n va en décimos
    u32 cifras = decimal ? 3 : 1;
    for (u32 v = decimal ? n / 10 : n; v >= 10; v /= 10) cifras++;
    while (ancho-- > cifras) imprimir_car(' ');
    imprimir_num(decimal ? n / 10 : n);
    if (decimal) { imprimir_car('.'); imprimir_car('0' + n % 10); }
}

// Las de 8 bits dicen su tamaño; las demás, 0. La huella va sobre lo que dibujó cada una
static const struct { const char *nombre; void (*dibujar)(u32); u16 ancho, alto; } escenas[] = {
    {"texto 80x30: llenar la pantalla  ", llenar_pantalla, 0, 0},
    {"texto 80x30: una linea y subir   ", una_linea,       0, 0},
    {"640x480 1 bit: letras de 8x16    ", texto_a_puntos,  0, 0},
    {"640x480 1 bit: borrar            ", borrar_1,        0, 0},
    {"640x480 1 bit: borrar, 100 lineas", lineas_1,        0, 0},
    {"160x120 8 bits: borrar           ", borrar_8,        160, 120},
    {"160x120 8 bits: plasma           ", plasma,          160, 120},
    {"160x120 8 bits: borrar, cubo 3D  ", cubo,            160, 120},
    {"160x120 8 bits: 32 sprites       ", sprites,         160, 120},
    {"160x120 8 bits: copiar el cuadro ", copiar,          160, 120},
    {"320x240 8 bits: borrar           ", borrar_8,        320, 240},
    {"320x240 8 bits: plasma           ", plasma,          320, 240},
    {"320x240 8 bits: borrar, cubo 3D  ", cubo,            320, 240},
    {"320x240 8 bits: 32 sprites       ", sprites,         320, 240},
};
enum { ESCENAS = sizeof escenas / sizeof escenas[0] };

int main(void) {
    for (u32 k = 0; k < sizeof letras; k++) ((u8 *)letras)[k] = k * 0x9E3779B1u >> 24;
    for (u32 k = 0; k < 256; k++) { s32 d = (s32)(k & 127) - 64; onda[k] = (k & 128 ? d * d : 4096 - d * d) >> 6; }
    for (u32 y = 0; y < 16; y++)
        for (u32 x = 0; x < 16; x++) { s32 dx = 2 * x - 15, dy = 2 * y - 15; mono[y][x] = dx * dx + dy * dy < 200 ? 1 + (x ^ y) % 7 : 0; }

    imprimir("escena                               bytes  ciclos/cuadro  cuadros/s  % de 60 Hz    huella\n");
    u32 todo = 0;
    for (u32 e = 0; e < ESCENAS; e++) {
        DISPLAY = bcd(e + 1);
        ancho = escenas[e].ancho; alto = escenas[e].alto;
        if (e == 1) { fila = FILAS - 1; col = 0; }       // La terminal escribe abajo y sube
        u32 t0 = leer_csr(mcycle);
        for (u32 t = 0; t < CUADROS; t++) escenas[e].dibujar(t);
        u32 ciclos = (leer_csr(mcycle) - t0) / CUADROS;
        todo += ciclos * CUADROS;
        const u8 *dibujo = e < 2 ? &texto[0][0] : ancho == 0 ? &p.uno[0][0] : escenas[e].dibujar == copiar ? &p.ocho[ancho * alto] : p.ocho;
        u32 bytes = e < 2 ? sizeof texto : ancho == 0 ? sizeof p.uno : ancho * alto;
        imprimir(escenas[e].nombre); columna(bytes, 6, 0); columna(ciclos, 15, 0);
        columna(500000000u / ciclos, 11, 1); columna(ciclos * 12 / 10000, 12, 1);
        imprimir("  "); imprimir_hex(huella(dibujo, bytes)); imprimir_car('\n');
        if (escenas[e].dibujar == copiar)                // El cuadro copiado es igual al original
            for (u32 k = 0; k < bytes / 4; k++) COMPROBAR(p.w[k] == p.w[k + bytes / 4]);
    }
    imprimir_num(ESCENAS); imprimir(" escenas, "); imprimir_num(CUADROS); imprimir(" cuadros cada una: ");
    imprimir_num(todo); imprimir(" ciclos, "); imprimir_tiempo(todo); imprimir(" a 50 MHz\n");
    COMPROBAR(texto[FILAS - 1][0] == ' ' && texto[FILAS - 2][7] == '7');   // Subió: la última línea dice "cuadro 7"
    return 0;
}
