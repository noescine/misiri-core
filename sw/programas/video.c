// video: animación en HDMI1, y cuánto le cuesta al núcleo cada cuadro según quién dibuja.
// Tres escenas de 3 segundos, por omisión en 320 x 169 puntos de 6 x 6 pixeles: un plasma, que el
// núcleo calcula punto por punto; un cubo de alambre que gira, con el fondo de gpu y las líneas del
// núcleo; y 32 sprites con transparencia, que copia gpu. Cada cuadro se dibuja en una imagen de la
// DDR3 mientras se ve la otra, y se cambia al empezar un cuadro de la pantalla: va a 30 por segundo
// si todo cabe en 1/30 s.
// Da los ciclos de cálculo (el núcleo decidiendo qué va en dónde), los de dibujo (escribiendo puntos
// o esperando a gpu) y qué fracción de 1/30 s gastan. El display muestra el número de escena.
//
// El tamaño se escoge con ANCHO: 960, 640, 480, 384, 320, 240, 192, 160 o 128 (1920 / ANCHO es la
// escala); ALTO sale de él.
#include "misiri.h"

enum { ANCHO = 320, ESCALA = 1920 / ANCHO, ALTO = (1080 - 64) / ESCALA,   // Abajo, 2 renglones de letras
       CUADROS = 90,                                        // 90 cuadros: 3 s a 30 por segundo
       CUADRO = 1800758,                                    // Ciclos de 54 MHz en un cuadro de 1920x1080 a 30 Hz
       SPRITES = 32, LADO = 16, DIBUJOS = 2,                // La imagen 2 guarda los sprites, uno junto al otro
       FONDO = 254, BLANCO = 255 };
_Static_assert(1920 % ANCHO == 0 && ANCHO % 4 == 0 && ESCALA <= 15 && ANCHO > LADO, "ANCHO: 1920 entre 1 a 15, y múltiplo de 4");

static u8 onda[256];                                        // Una onda de 0 a 63 para el plasma
static u32 dibujo;                                          // Ciclos escribiendo puntos o esperando a gpu

static void punto(u32 pag, int x, int y, u8 c) {
    if ((u32)x < ANCHO && (u32)y < ALTO) GRAFICO_IMAGEN(pag)[y * GRAFICO_RENGLON + x] = c;
}
static void linea(u32 pag, int x0, int y0, int x1, int y1, u8 c) {   // Bresenham
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        punto(pag, x0, y0, c);
        if (x0 == x1 && y0 == y1) return;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

// ---- Las escenas: cada una dibuja el cuadro t en la imagen pag
static void plasma(u32 pag, u32 t) {
    static u8 fila[ANCHO] __attribute__((aligned(4)));
    for (u32 y = 0; y < ALTO; y++) {
        for (u32 x = 0; x < ANCHO; x++)
            fila[x] = onda[(2 * x + t) & 255] + onda[(3 * y + 2 * t) & 255] + onda[(x + y + 3 * t) & 255];
        u32 c = leer_csr(mcycle);
        grafico_renglon(pag, y, fila, ANCHO);
        dibujo += leer_csr(mcycle) - c;
    }
}
static void cubo(u32 pag, u32 t) {                          // Gira en dos ejes, con perspectiva
    static const s8 v[8][3] = {{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    static const u8 a[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
    static float c = 1, s = 0;                              // El ángulo avanza 0.05 por cuadro
    if (t == 0) { c = 1; s = 0; }
    else { float n = c * 0.99875026f - s * 0.04997917f; s = s * 0.99875026f + c * 0.04997917f; c = n; }
    int px[8], py[8];
    gpu_llenar(GPU_LUGAR(pag, 0, 0), ANCHO, ALTO, FONDO);   // Mientras se llena, el núcleo gira las esquinas
    for (int k = 0; k < 8; k++) {
        float x = v[k][0], y = v[k][1], z = v[k][2];
        float x1 = x * c - z * s, z1 = x * s + z * c;       // Gira en y
        float y1 = y * c - z1 * s, z2 = y * s + z1 * c;     // Gira en x
        float f = ALTO * 1.1f / (z2 + 4.0f);
        px[k] = ANCHO / 2 + (int)(x1 * f); py[k] = ALTO / 2 + (int)(y1 * f);
    }
    u32 m = leer_csr(mcycle);
    gpu_esperar();                                          // Las líneas van encima del fondo
    for (int k = 0; k < 12; k++) linea(pag, px[a[k][0]], py[a[k][0]], px[a[k][1]], py[a[k][1]], BLANCO);
    dibujo += leer_csr(mcycle) - m;
}
static void sprites(u32 pag, u32 t) {                       // Dibujos de 16 x 16 que se mueven
    gpu_llenar(GPU_LUGAR(pag, 0, 0), ANCHO, ALTO, FONDO);
    for (u32 k = 0; k < SPRITES; k++) {
        u32 x = (k * 37 + t * (k % 5 + 1)) % (ANCHO - LADO), y = (k * 23 + t * (k % 3 + 1)) % (ALTO - LADO);
        gpu_copiar(GPU_LUGAR(DIBUJOS, LADO * k, 0), GPU_LUGAR(pag, x, y), LADO, LADO, GPU_TRANSPARENTE(0));
    }
    u32 c = leer_csr(mcycle);
    gpu_esperar();
    dibujo += leer_csr(mcycle) - c;
}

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
static void decimas(u32 n, u32 ancho) { columna(n / 10, ancho - 2); imprimir_car('.'); imprimir_car('0' + n % 10); }

static const struct { const char *nombre; void (*dibujar)(u32, u32); } escenas[] = {
    {"plasma       ", plasma}, {"cubo alambre ", cubo}, {"32 sprites   ", sprites},
};
enum { ESCENAS = sizeof escenas / sizeof escenas[0] };

int main(void) {
    for (u32 k = 0; k < 256; k++) { s32 d = (s32)(k & 127) - 64; onda[k] = (k & 128 ? d * d : 4096 - d * d) >> 6; }
    // La paleta: un arco iris que da la vuelta cada 192 colores, un fondo azul oscuro y blanco
    static const u32 arco[] = {0x0030FF, 0x00E0FF, 0x20FF40, 0xFFF000, 0xFF3010, 0xE000C0, 0x0030FF};
    for (u32 k = 0; k < FONDO; k++) GRAFICO_PALETA[k] = mezcla(arco[k % 192 / 32], arco[k % 192 / 32 + 1], k % 32, 32);
    GRAFICO_PALETA[FONDO] = 0x101830; GRAFICO_PALETA[BLANCO] = 0xFFFFFF;

    pantalla_formato(120, 2, 1, 1);                         // Abajo, opaca: 2 renglones de letras de 16 x 32
    pantalla_lugar(0, 1080 - 64);
    grafico_esperar();
    for (u32 y = 0; y < LADO; y++) {                        // Los sprites: el mismo, con otros colores; 0 es transparente
        static u8 fila[SPRITES * LADO] __attribute__((aligned(4)));
        for (u32 x = 0; x < sizeof fila; x++) {
            s32 i = x % LADO, dx = 2 * i - (LADO - 1), dy = 2 * y - (LADO - 1);
            fila[x] = dx * dx + dy * dy < 200 ? 1 + (i ^ y) % 7 + 5 * (x / LADO) : 0;
        }
        grafico_renglon(DIBUJOS, y, fila, sizeof fila);
    }

    u32 calculo[ESCENAS], espera[ESCENAS], cuadros_s[ESCENAS];
    for (u32 e = 0; e < ESCENAS; e++) {
        DISPLAY = bcd(e + 1);
        imprimir("\fEscena "); imprimir_num(e + 1); imprimir(" de "); imprimir_num(ESCENAS); imprimir(": ");
        imprimir(escenas[e].nombre);
        u32 total = 0, primero = 0;
        dibujo = 0;
        for (u32 t = 0; t < CUADROS; t++) {
            u32 t0 = leer_csr(mcycle);
            escenas[e].dibujar(t & 1, t);
            total += leer_csr(mcycle) - t0;
            grafico_ver(t & 1, ESCALA);                     // Se ve al empezar el cuadro siguiente
            if (t == 1) primero = leer_csr(mcycle);         // El 0 puede no esperar: su imagen quizá ya se veía
        }
        cuadros_s[e] = FRECUENCIA * 10u / ((leer_csr(mcycle) - primero) / (CUADROS - 2));   // En décimas
        calculo[e] = (total - dibujo) / CUADROS; espera[e] = dibujo / CUADROS;
    }

    pantalla_formato(120, ESCENAS + 2, 1, 1);               // Al final, la tabla completa
    pantalla_lugar(0, 1080 - 32 * (ESCENAS + 2));
    imprimir("escena          calculo (CPU)   dibujo   ciclos/cuadro   % de 1/30 s   cuadros/s\n");
    for (u32 e = 0; e < ESCENAS; e++) {
        imprimir(escenas[e].nombre); columna(calculo[e], 16); columna(espera[e], 9);
        columna(calculo[e] + espera[e], 16); decimas((calculo[e] + espera[e]) / (CUADRO / 1000), 14);
        decimas(cuadros_s[e], 12); imprimir_car('\n');
    }
    imprimir_num(ESCENAS); imprimir(" escenas de "); imprimir_num(CUADROS); imprimir(" cuadros de ");
    imprimir_num(ANCHO); imprimir("x"); imprimir_num(ALTO); imprimir(" en "); imprimir_tiempo(leer_csr(mcycle));
    return 0;
}
