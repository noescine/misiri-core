// video: tres animaciones a 60 cuadros por segundo en 1280 x 720, y cuánto cuestan según quién dibuja.
// El plasma lo hace el núcleo solo, 220,160 puntos por cuadro; un toro de alambre con 4,096 líneas, entre los dos: gpu
// pinta el fondo y el núcleo gira los puntos y traza las líneas; y las mariposas las copia gpu, y el núcleo nada más
// decide a dónde vuelan. Cada una dura 5 segundos y al final queda la tabla. El display dice el número de escena.
//
// Cada cuadro se dibuja en una imagen de la DDR3 mientras se ve la otra, y se cambian cuando empieza un cuadro de la
// pantalla: si todo cabe en 1/60 s no se ve ningún corte.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 688,                            // Abajo quedan 2 renglones de letras de 8 x 16
       CUADROS = 300, CUADRO = 900379,                      // Ciclos de 54 MHz en un cuadro de 1280 x 720 a 60 Hz
       GAJOS = 64, ANILLO = 32,                             // El toro: puntos a lo largo y alrededor del tubo
       MARIPOSAS = 1800, LADO = 16, DIBUJOS = 2,            // La imagen 2 guarda las mariposas: 8 colores por 4 aleteos
       FONDO = 224 };                                       // De este color al 255, el fondo, de arriba a abajo
static s8 seno[256];                                        // De -127 a 127: la vuelta completa son 256
static u32 espera;                                          // Ciclos que el núcleo esperó a gpu

static u32 mezcla(u32 a, u32 b, s32 k, s32 n) {             // El color a k de n del camino de a a b
    u32 r = 0;
    for (int s = 0; s < 24; s += 8) {
        s32 x = a >> s & 255, y = b >> s & 255;
        r |= (u32)(x + (y - x) * k / n) << s;
    }
    return r;
}
static void fondo(u32 pag) {
    for (u32 k = 0; k < 32; k++) gpu_llenar(GPU_LUGAR(pag, 0, k * ALTO / 32), ANCHO, (k + 1) * ALTO / 32 - k * ALTO / 32, FONDO + k);
}
static void esperar(void) { u32 c = leer_csr(mcycle); gpu_esperar(); espera += leer_csr(mcycle) - c; }

// ---- Plasma: cada punto es la suma de cuatro ondas, y se suman de cuatro puntos en cuatro, cada uno en su byte: como
// ninguna onda pasa de 63, la suma cabe. En 640 x 344, de 2 x 2 pixeles
static u32 larga[256 + 640], corta[256 + 640];              // En k, la onda en k, k + 1, k + 2 y k + 3, juntas en una palabra
static void preparar_plasma(void) {
    static const u32 arco[] = { 0x080830, 0x3010A0, 0xC020A0, 0xFF6040, 0xFFE080, 0x40D0B0, 0x1050A0, 0x080830 };
    for (u32 k = 0; k < 256; k++) GRAFICO_PALETA[k] = mezcla(arco[k * 7 / 256], arco[k * 7 / 256 + 1], k * 7 % 256, 256);
    for (u32 k = 0; k < 256 + 640; k++) for (u32 j = 0; j < 4; j++) {
        larga[k] |= (u32)((seno[(k + j) & 255] + 128) >> 2) << (8 * j);
        corta[k] |= (u32)((seno[(k + j) * 2 & 255] + 128) >> 2) << (8 * j);
    }
}
static void plasma(u32 pag, u32 t) {
    static u32 fila[160];
    for (u32 k = 0; k < 160; k++) fila[k] = larga[(k * 4 + 2 * t + seno[(k + t) & 255] / 4) & 255];
    for (u32 y = 0; y < ALTO / 2; y++) {                    // En cada renglón, dos ondas inclinadas que además se tuercen
        const u32 *a = fila, *b = &corta[(y + seno[(y + 3 * t) & 255] / 3 - t) & 255], *c = &larga[(seno[(y / 2 + 2 * t) & 255] / 2 - y + t) & 255];
        u32 d = (u32)((seno[(y + y / 2 + t) & 255] + 128) >> 2) * 0x01010101;
        volatile u32 *p = (volatile u32 *)(GRAFICO_IMAGEN(pag) + y * GRAFICO_RENGLON);
        for (const u32 *fin = fila + 160; a < fin; a += 8, b += 32, c += 32, p += 8) {
#define CUATRO(k) p[k] = a[k] + b[4 * k] + c[4 * k] + d
            CUATRO(0); CUATRO(1); CUATRO(2); CUATRO(3); CUATRO(4); CUATRO(5); CUATRO(6); CUATRO(7);
        }
    }
}

// ---- Toro de alambre: gira en dos ejes, con perspectiva; lo cercano es más claro
static float tubo[ANILLO][2], vuelta[GAJOS][2];             // Coseno y seno de cada punto
static void preparar_toro(void) {
    for (u32 k = 0; k < 32; k++) GRAFICO_PALETA[FONDO + k] = mezcla(0x04060C, 0x142848, k, 31);
    for (u32 k = 0; k < 64; k++) GRAFICO_PALETA[k] = k < 32 ? mezcla(0x1C3C68, 0x30B0E0, k, 32) : mezcla(0x30B0E0, 0xFFFFFF, k - 32, 31);
    // Un ángulo tras otro, girando siempre lo mismo: 360 / 32 y 360 / 64 grados
    tubo[0][0] = vuelta[0][0] = 1;
    for (u32 k = 1; k < ANILLO; k++) { float c = tubo[k - 1][0], s = tubo[k - 1][1]; tubo[k][0] = c * 0.9807853f - s * 0.1950903f; tubo[k][1] = s * 0.9807853f + c * 0.1950903f; }
    for (u32 k = 1; k < GAJOS; k++) { float c = vuelta[k - 1][0], s = vuelta[k - 1][1]; vuelta[k][0] = c * 0.9951847f - s * 0.0980171f; vuelta[k][1] = s * 0.9951847f + c * 0.0980171f; }
}
static inline void linea(u32 pag, const s32 *a, const s32 *b) {      // Bresenham, sin preguntar si se sale: el toro siempre cabe
    s32 dx = b[0] - a[0], dy = b[1] - a[1], ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    s32 px = dx < 0 ? -1 : 1, py = dy < 0 ? -GRAFICO_RENGLON : GRAFICO_RENGLON, n = ax, m = ay, e;
    if (ay > ax) { n = ay; m = ax; s32 t = px; px = py; py = t; }     // Se avanza siempre por px, y a veces además por py
    volatile u8 *p = GRAFICO_IMAGEN(pag) + a[1] * GRAFICO_RENGLON + a[0];
    u32 color = (a[2] + b[2]) >> 1;
    e = -(n >> 1);
    for (s32 k = n; k >= 0; k--) { *p = color; p += px; e += m; if (e > 0) { e -= n; p += py; } }
}
static void toro(u32 pag, u32 t) {
    static s32 punto[GAJOS][ANILLO][3];                     // x, y y color
    static float c1 = 1, s1 = 0, c2 = 1, s2 = 0;
    float c = c1 * 0.99995f - s1 * 0.0099998f; s1 = s1 * 0.99995f + c1 * 0.0099998f; c1 = c;     // 0.010 y 0.017 radianes por cuadro
    c = c2 * 0.9998555f - s2 * 0.0169992f; s2 = s2 * 0.9998555f + c2 * 0.0169992f; c2 = c;
    (void)t;
    fondo(pag);                                             // Mientras gpu lo pinta, el núcleo gira los puntos
    for (u32 i = 0; i < GAJOS; i++) for (u32 j = 0; j < ANILLO; j++) {
        float r = 1.0f + 0.42f * tubo[j][0], x = r * vuelta[i][0], y = r * vuelta[i][1], z = 0.42f * tubo[j][1];
        float y1 = y * c1 - z * s1, z1 = y * s1 + z * c1;   // Gira en x
        float x2 = x * c2 - z1 * s2, z2 = x * s2 + z1 * c2; // Gira en y
        float f = 880.0f / (z2 + 3.8f);
        s32 *p = punto[i][j];
        p[0] = ANCHO / 2 + (s32)(x2 * f); p[1] = ALTO / 2 + (s32)(y1 * f); p[2] = 32 - (s32)(z2 * 21.0f);
    }
    esperar();                                              // Las líneas van encima del fondo
    for (u32 i = 0; i < GAJOS; i++) for (u32 j = 0; j < ANILLO; j++) {
        linea(pag, punto[i][j], punto[i][j == ANILLO - 1 ? 0 : j + 1]);
        linea(pag, punto[i][j], punto[i == GAJOS - 1 ? 0 : i + 1][j]);
    }
}

// ---- Mariposas de 16 x 16 con el 0 transparente
static void preparar_mariposas(void) {
    static const char ala[LADO][9] = {                      // La mitad derecha: b, cuerpo; e, orilla; w, ala; l, mancha
        ".b......", "..b.eee.", "..bewwwe", "b.ewwlwe", "bewwllwe", "bewwlwwe", "bwwwwwe.", "bwwwwe..",
        "bwwee...", "bwwwwe..", "bewwlwe.", "b.ewwwe.", "b.ewwe..", "...ee...", "........", "........" };
    static const u32 tinte[8] = { 0xFF7020, 0xFFD030, 0x40B0FF, 0xF050A0, 0x70E060, 0xF0F0F0, 0xB070FF, 0xFF4040 };
    static const u8 ancho[4] = { 8, 6, 3, 6 };              // Las alas abiertas, a medias, casi cerradas y a medias
    for (u32 k = 0; k < 32; k++) GRAFICO_PALETA[FONDO + k] = mezcla(0x4890D8, 0x3C8048, k, 31);
    GRAFICO_PALETA[1] = 0x201820;
    for (u32 c = 0; c < 8; c++) { GRAFICO_PALETA[8 + c * 4] = mezcla(tinte[c], 0, 3, 4); GRAFICO_PALETA[9 + c * 4] = tinte[c]; GRAFICO_PALETA[10 + c * 4] = mezcla(tinte[c], 0xFFFFFF, 3, 4); }
    for (u32 y = 0; y < LADO; y++) {
        static u8 fila[8 * 4 * LADO] __attribute__((aligned(4)));
        for (u32 k = 0; k < 32; k++) for (u32 x = 0; x < 8; x++) {
            u32 n = x * 8 / ancho[k & 3]; char q = n < 8 ? ala[y][n] : '.';
            fila[k * LADO + 8 + x] = fila[k * LADO + 7 - x] = q == '.' ? 0 : q == 'b' ? 1 : 8 + (k >> 2) * 4 + (q == 'w' ? 1 : q == 'l' ? 2 : 0);
        }
        grafico_renglon(DIBUJOS, y, fila, sizeof fila);
    }
}
static void mariposas(u32 pag, u32 t) {
    static struct { u32 lugar, dibujo; } vuelo[MARIPOSAS];
    fondo(pag);
    for (u32 k = 0; k < MARIPOSAS; k++) {                   // Cada una, a su paso, subiendo y bajando con dos ondas
        u32 x = (k * 40503 + t * (k % 7 + 2) * 6) >> 3, y = (k * 977 + t * (k % 3 + 1)) >> 1;
        x = (x + seno[(k * 29 + t) & 255] / 4) % (ANCHO - LADO);
        y = (y + 64 + seno[(k * 53 + 2 * t) & 255] / 3) % (ALTO - LADO);
        vuelo[k].lugar = GPU_LUGAR(pag, x, y);
        vuelo[k].dibujo = GPU_LUGAR(DIBUJOS, ((k & 7) * 4 + (((t + k * 5) >> 2) & 3)) * LADO, 0);
    }
    u32 c = leer_csr(mcycle);                               // Con la cola llena, el núcleo espera un lugar
    GPU_TAMANO = LADO | LADO << 16;
    for (u32 k = 0; k < MARIPOSAS; k++) { GPU_ORIGEN = vuelo[k].dibujo; GPU_DESTINO = vuelo[k].lugar; GPU_COPIAR = GPU_TRANSPARENTE(0); }
    gpu_esperar();
    espera += leer_csr(mcycle) - c;
}

static void columna(u32 n, u32 ancho) {                     // Alineado a la derecha
    u32 cifras = 1;
    for (u32 v = n; v >= 10; v /= 10) cifras++;
    while (ancho-- > cifras) imprimir_car(' ');
    imprimir_num(n);
}
static void decimas(u32 n, u32 ancho) { columna(n / 10, ancho - 2); imprimir_car('.'); imprimir_car('0' + n % 10); }

static const struct { const char *nombre; void (*preparar)(void), (*dibujar)(u32, u32); u32 escala; } escenas[] = {
    { "plasma          ", preparar_plasma, plasma, 2 }, { "toro de alambre ", preparar_toro, toro, 1 }, { "1,800 mariposas ", preparar_mariposas, mariposas, 1 },
};
enum { ESCENAS = sizeof escenas / sizeof escenas[0] };

int main(void) {
    float c = 1, s = 0;                                     // El seno, girando 360 / 256 grados cada vez
    for (u32 k = 0; k < 256; k++) { seno[k] = (s32)(s * 127.0f); float n = c * 0.9996988f - s * 0.0245412f; s = s * 0.9996988f + c * 0.0245412f; c = n; }
    grafico_esperar(); video_modo(1);
    pantalla_formato(160, 2, 0, 1); pantalla_lugar(0, ALTO);

    u32 nucleo[ESCENAS], gpu[ESCENAS], cuadros_s[ESCENAS];
    for (u32 e = 0; e < ESCENAS; e++) {
        DISPLAY = bcd(e + 1);
        imprimir("\fEscena "); imprimir_num(e + 1); imprimir(" de "); imprimir_num(ESCENAS); imprimir(": "); imprimir(escenas[e].nombre);
        GRAFICO_ESCALA = 0;                                 // Sin imagen mientras cambian los colores
        escenas[e].preparar();
        u32 total = 0, primero = 0;
        espera = 0;
        for (u32 t = 0; t < CUADROS; t++) {
            u32 t0 = leer_csr(mcycle);
            escenas[e].dibujar(t & 1, t);
            total += leer_csr(mcycle) - t0;
            grafico_ver(t & 1, escenas[e].escala);          // Se ve al empezar el cuadro siguiente
            if (t == 1) primero = leer_csr(mcycle);         // El 0 puede no esperar: su imagen quizá ya se veía
        }
        cuadros_s[e] = FRECUENCIA * 10u / ((leer_csr(mcycle) - primero) / (CUADROS - 2));   // En décimas
        nucleo[e] = (total - espera) / CUADROS; gpu[e] = espera / CUADROS;
    }

    pantalla_formato(80, ESCENAS + 2, 1, 1);                // Al final, la tabla completa, con letras más grandes
    pantalla_lugar(0, 720 - 32 * (ESCENAS + 2));
    imprimir("escena            nucleo      gpu   ciclos/cuadro   % de 1/60 s   cuadros/s\n");
    for (u32 e = 0; e < ESCENAS; e++) {
        imprimir(escenas[e].nombre); columna(nucleo[e], 8); columna(gpu[e], 9);
        columna(nucleo[e] + gpu[e], 16); decimas((nucleo[e] + gpu[e]) / (CUADRO / 1000), 14);
        decimas(cuadros_s[e], 12); imprimir_car('\n');
    }
    imprimir_num(ESCENAS); imprimir(" escenas de "); imprimir_num(CUADROS); imprimir(" cuadros en 1280x720");
    return 0;
}
