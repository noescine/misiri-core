// video: animación en HDMI1, y cuánto le cuesta al núcleo cada cuadro.
// Tres escenas de 3 segundos, por omisión en 320 x 169 puntos de 6 x 6 pixeles: un plasma, un cubo
// de alambre que gira y 32 sprites con transparencia. El núcleo dibuja cada cuadro en dmem
// (el cálculo) y lo pasa a una imagen de la DDR3 (el dibujo) mientras se ve la otra; la cambia al
// empezar un cuadro de la pantalla, así que va a 30 cuadros por segundo si los dos caben en 1/30 s.
// Da los ciclos de cada parte, qué fracción de ese tiempo gastan y una huella del último cuadro,
// que debe salir igual en la placa y en la simulación. El display muestra el número de escena.
//
// El tamaño se escoge con ANCHO: 480, 384, 320, 240, 192, 160 o 128 (1920 / ANCHO es la escala);
// ALTO sale de él. El cuadro se calcula en dmem, que tiene que tener lugar para ANCHO x ALTO bytes.
#include "misiri.h"

enum { ANCHO = 320, ESCALA = 1920 / ANCHO, ALTO = (1080 - 64) / ESCALA,   // Abajo, 2 renglones de letras
       CUADROS = 90,                                        // 90 cuadros: 3 s a 30 por segundo
       CUADRO = 1800758,                                    // Ciclos de 54 MHz en un cuadro de 1920x1080 a 30 Hz
       FONDO = 254, BLANCO = 255 };
_Static_assert(1920 % ANCHO == 0 && ANCHO % 4 == 0 && ESCALA <= 15 && ANCHO > 16, "ANCHO: 1920 entre 1 a 15, y múltiplo de 4");
_Static_assert(ANCHO * ALTO <= 122000, "El cuadro no cabe en dmem");

static u8 p[ALTO][ANCHO] __attribute__((aligned(4)));      // El cuadro que se calcula, un byte por punto
static u8 onda[256];                                        // Una onda de 0 a 63 para el plasma
static u8 mono[16][16];                                     // El dibujo de los sprites; 0 es transparente

static void punto(int x, int y, u8 c) { if ((u32)x < ANCHO && (u32)y < ALTO) p[y][x] = c; }
static void linea(int x0, int y0, int x1, int y1, u8 c) {   // Bresenham
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        punto(x0, y0, c);
        if (x0 == x1 && y0 == y1) return;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
static void borrar(void) { u32 *w = (u32 *)p; for (u32 k = 0; k < sizeof p / 4; k++) w[k] = FONDO * 0x01010101u; }

// ---- Las escenas: cada una calcula el cuadro t en p
static void plasma(u32 t) {
    u8 *d = &p[0][0];
    for (u32 y = 0; y < ALTO; y++)
        for (u32 x = 0; x < ANCHO; x++)
            *d++ = onda[(2 * x + t) & 255] + onda[(3 * y + 2 * t) & 255] + onda[(x + y + 3 * t) & 255];
}
static void cubo(u32 t) {                                   // Gira en dos ejes, con perspectiva
    static const s8 v[8][3] = {{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    static const u8 a[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
    static float c = 1, s = 0;                              // El ángulo avanza 0.05 por cuadro
    if (t == 0) { c = 1; s = 0; }
    else { float n = c * 0.99875026f - s * 0.04997917f; s = s * 0.99875026f + c * 0.04997917f; c = n; }
    int px[8], py[8];
    borrar();
    for (int k = 0; k < 8; k++) {
        float x = v[k][0], y = v[k][1], z = v[k][2];
        float x1 = x * c - z * s, z1 = x * s + z * c;       // Gira en y
        float y1 = y * c - z1 * s, z2 = y * s + z1 * c;     // Gira en x
        float f = ALTO * 1.1f / (z2 + 4.0f);
        px[k] = ANCHO / 2 + (int)(x1 * f); py[k] = ALTO / 2 + (int)(y1 * f);
    }
    for (int k = 0; k < 12; k++) linea(px[a[k][0]], py[a[k][0]], px[a[k][1]], py[a[k][1]], BLANCO);
}
static void sprites(u32 t) {                                // 32 dibujos de 16 x 16 que se mueven
    borrar();
    for (u32 k = 0; k < 32; k++) {
        u32 x0 = (k * 37 + t * (k % 5 + 1)) % (ANCHO - 16), y0 = (k * 23 + t * (k % 3 + 1)) % (ALTO - 16);
        for (u32 y = 0; y < 16; y++)
            for (u32 x = 0; x < 16; x++) { u8 c = mono[y][x]; if (c) p[y0 + y][x0 + x] = c + 5 * k; }
    }
}

static u32 huella(void) { u32 h = 5381; const u8 *b = &p[0][0]; for (u32 n = sizeof p; n--;) h = h * 33 + *b++; return h; }

static u32 mezcla(u32 a, u32 b, s32 k, s32 n) {            // El color a k de n del camino de a a b
    u32 r = 0;
    for (int s = 0; s < 24; s += 8) {
        s32 x = a >> s & 255, y = b >> s & 255;
        r |= (u32)(x + (y - x) * k / n) << s;
    }
    return r;
}

static void columna(u32 n, u32 ancho) {                     // Alineado a la derecha
    u32 cifras = 1;
    for (u32 v = n; v >= 10; v /= 10) cifras++;
    while (ancho-- > cifras) imprimir_car(' ');
    imprimir_num(n);
}

static const struct { const char *nombre; void (*calcular)(u32); } escenas[] = {
    {"plasma       ", plasma}, {"cubo 3D      ", cubo}, {"32 sprites   ", sprites},
};
enum { ESCENAS = sizeof escenas / sizeof escenas[0] };

int main(void) {
    for (u32 k = 0; k < 256; k++) { s32 d = (s32)(k & 127) - 64; onda[k] = (k & 128 ? d * d : 4096 - d * d) >> 6; }
    for (u32 y = 0; y < 16; y++)
        for (u32 x = 0; x < 16; x++) { s32 dx = 2 * x - 15, dy = 2 * y - 15; mono[y][x] = dx * dx + dy * dy < 200 ? 1 + (x ^ y) % 7 : 0; }
    // La paleta: un arco iris que da la vuelta cada 192 colores, un fondo azul oscuro y blanco
    static const u32 arco[] = {0x0030FF, 0x00E0FF, 0x20FF40, 0xFFF000, 0xFF3010, 0xE000C0, 0x0030FF};
    for (u32 k = 0; k < FONDO; k++) GRAFICO_PALETA[k] = mezcla(arco[k % 192 / 32], arco[k % 192 / 32 + 1], k % 32, 32);
    GRAFICO_PALETA[FONDO] = 0x101830; GRAFICO_PALETA[BLANCO] = 0xFFFFFF;

    pantalla_formato(120, 2, 1, 1);                         // Abajo, opaca: 2 renglones de letras de 16 x 32
    pantalla_lugar(0, 1080 - 64);
    grafico_esperar();

    u32 calculo[ESCENAS], dibujo[ESCENAS], cuadros_s[ESCENAS], marca[ESCENAS];
    for (u32 e = 0; e < ESCENAS; e++) {
        DISPLAY = bcd(e + 1);
        imprimir("\fEscena "); imprimir_num(e + 1); imprimir(" de "); imprimir_num(ESCENAS); imprimir(": ");
        imprimir(escenas[e].nombre);
        calculo[e] = dibujo[e] = 0;
        u32 primero = 0;
        for (u32 t = 0; t < CUADROS; t++) {
            u32 t0 = leer_csr(mcycle);
            escenas[e].calcular(t);
            u32 t1 = leer_csr(mcycle);
            for (u32 y = 0; y < ALTO; y++) grafico_renglon(t & 1, y, p[y], ANCHO);
            u32 t2 = leer_csr(mcycle);
            calculo[e] += t1 - t0; dibujo[e] += t2 - t1;
            grafico_ver(t & 1, ESCALA);                     // Se ve al empezar el cuadro siguiente
            if (t == 1) primero = leer_csr(mcycle);         // El 0 puede no esperar: su imagen quizá ya se veía
        }
        cuadros_s[e] = FRECUENCIA * 10u / ((leer_csr(mcycle) - primero) / (CUADROS - 2));   // En décimas
        calculo[e] /= CUADROS; dibujo[e] /= CUADROS; marca[e] = huella();
    }

    pantalla_formato(120, ESCENAS + 2, 1, 1);               // Al final, la tabla completa
    pantalla_lugar(0, 1080 - 32 * (ESCENAS + 2));
    imprimir("escena          calculo (CPU)   dibujo   ciclos/cuadro   % de 1/30 s   cuadros/s    huella\n");
    for (u32 e = 0; e < ESCENAS; e++) {
        imprimir(escenas[e].nombre); columna(calculo[e], 16); columna(dibujo[e], 9);
        columna(calculo[e] + dibujo[e], 16); columna((calculo[e] + dibujo[e]) * 100 / CUADRO, 14);
        columna(cuadros_s[e] / 10, 10); imprimir_car('.'); imprimir_car('0' + cuadros_s[e] % 10); imprimir("  "); imprimir_hex(marca[e]); imprimir_car('\n');
    }
    imprimir_num(ESCENAS); imprimir(" escenas de "); imprimir_num(CUADROS); imprimir(" cuadros de ");
    imprimir_num(ANCHO); imprimir("x"); imprimir_num(ALTO); imprimir(" en "); imprimir_tiempo(leer_csr(mcycle));
    return 0;
}
