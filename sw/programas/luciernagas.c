// luciernagas: 380 relojes que no se conocen, en HDMI1 a 1280 x 720 y 60 Hz. Cada una carga hasta que brilla, y al
// brillar apura un poco a las que alcanzan a verla. Nadie dirige, y en medio minuto brillan juntas. La raya de abajo
// dice qué tan de acuerdo van. Espacio las espanta y vuelven a empezar; q termina.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, N = 380, CERCA = 100,                   // Las primeras 100 están cerca: más grandes y con halo
       ALCANCE = 105, VECINAS = 60, DURA = 30,                           // Lo que alcanzan a ver, en puntos, y lo que brillan, en cuadros
       FONDO = 2, LUCES = 3, RAYA = 716,
       CIELO = 1, LUZ = 64, CAMPO = 128, ESTRELLA = 255 };               // Lugares en la paleta
static float x[N], y[N], fase[N], paso[N];
static u16 vecina[N][VECINAS];                        // Las que ve cada una: no cambian, así que se buscan una sola vez
static u8 cuantas[N], brillo[N];
static u32 antes[2][N];                               // Dónde quedó cada una en cada página, y de qué tamaño, para borrar solo eso
static u8 lado[2][N];
static u8 fila[ANCHO] __attribute__((aligned(4)));

static u32 semilla = 20261224;
static u32 azar(void) { semilla ^= semilla << 13; semilla ^= semilla >> 17; semilla ^= semilla << 5; return semilla >> 8; }
static float suerte(void) { return (float)(azar() & 0xFFFF) / 65536.0f; }
static float seno(float a) {                          // a en vueltas, de 0 a 2
    a -= (float)(s32)a;
    float s = 1;
    if (a > 0.5f) { a -= 0.5f; s = -1; }
    float p = a * (0.5f - a);
    return s * 16 * p / (1.25f - 4 * p);
}

static void pintar_noche(void) {
    static s16 bosque[ANCHO], pasto[ANCHO];           // Hasta qué renglón llegan
    static const u8 trama[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    for (s32 i = 0; i < ANCHO; i++) { bosque[i] = 500 - (s32)(14 * seno((float)i / 900 + 0.1f)); pasto[i] = ALTO; }
    for (u32 k = 0; k < 220; k++) {                   // Pinos: un triángulo con las orillas dentadas
        s32 a = azar() % ANCHO, w = 7 + azar() % 14, h = w * 4 + azar() % 20;
        for (s32 i = -w; i <= w; i++) if (a + i >= 0 && a + i < ANCHO) {
            s32 d = i < 0 ? -i : i, b = 508 - (w - d) * h / w + (d % 4) * 4;
            if (b < bosque[a + i]) bosque[a + i] = b;
        }
    }
    for (u32 k = 0; k < 1500; k++) {                  // Hojas de pasto, inclinadas para cualquier lado
        s32 a = azar() % ANCHO, h = 40 + azar() % 120, lado = azar() & 1 ? 1 : -1;
        for (s32 j = 0; j < 14; j++) { s32 i = a + j * lado, b = ALTO - h + j * j * h / 196; if (i >= 0 && i < ANCHO && b < pasto[i]) pasto[i] = b; }
    }
    for (s32 j = 0; j < ALTO; j++) {
        for (s32 i = 0; i < ANCHO; i++) {
            u32 t = trama[(j & 3) * 4 + (i & 3)], c;
            if (j >= pasto[i]) { s32 g = j - pasto[i]; c = CAMPO + (g < 3 ? 26 : g < 40 ? 16 - g / 4 : 6) + (t > 8); }
            else if (j >= bosque[i]) c = j < 512 ? CAMPO + 32 + (((j - 420) * 4 + (s32)t) >> 5) : CAMPO + 10 + (((j - 512) * 2 + (s32)t) >> 4);
            else c = azar() % 2400 == 0 ? ESTRELLA - azar() % 4 : CIELO + ((u32)(j * 28) + t * 16) / 256;
            fila[i] = c;
        }
        grafico_renglon(FONDO, j, fila, ANCHO);
    }
}

// Cada luz, con 16 brillos: el halo, de 20 x 20, que se pinta al doble; el centro, y las de lejos, de 16 x 16
static void pintar_luces(void) {
    for (s32 j = 0; j < 20; j++) {
        for (s32 i = 0; i < 20 * 16; i++) {
            s32 a = 2 * (i % 20) - 19, b = 2 * j - 19, l = i / 20 + 1, f = 361 - a * a - b * b, v = f <= 0 ? 0 : f * f / 361 * l / 150;
            fila[i] = v < 7 || (v < 16 && (s32)(azar() % 16) >= v) ? 0 : LUZ + (v > 63 ? 63 : v);
        }
        grafico_renglon(LUCES, j, fila, 20 * 16);
    }
    for (s32 j = 0; j < 32; j++) {
        for (s32 i = 0; i < 16 * 16; i++) {
            s32 a = 2 * (i % 16) - 15, b = 2 * (j % 16) - 15, d = a * a + b * b, l = i / 16;
            s32 v = j < 16 ? (l + 3) * 900 / (d + 60) - (l + 3) * 3 : (l + 2) * 260 / (d + 24) - (l + 2);
            fila[i] = v < (j < 16 ? 8 + l * 2 : 6) ? 0 : LUZ + (v > 63 ? 63 : v);
        }
        grafico_renglon(LUCES, 32 + j, fila, 16 * 16);
    }
}

int main(void) {
    video_modo(1);                                    // 1280 x 720 a 60 Hz
    grafico_esperar();
    for (u32 c = 0; c < 64; c++) {
        GRAFICO_PALETA[CIELO + c] = (3 + c / 4) << 16 | (5 + c / 2) << 8 | (16 + c);
        GRAFICO_PALETA[LUZ + c] = (c * c / 16) << 16 | (c * 4) << 8 | (c * c / 40);
        GRAFICO_PALETA[CAMPO + c] = c < 32 ? (1 + c / 3) << 16 | (4 + c) << 8 | (7 + c / 3) : (2 + c / 12) << 16 | (c / 5) << 8 | (6 + c / 6);
    }
    for (u32 c = 0; c < 4; c++) GRAFICO_PALETA[ESTRELLA - c] = 0x383C3F * (4 - c);
    pantalla_formato(40, 4, 1, 0);
    pantalla_lugar(16, 16);
    pintar_noche();
    pintar_luces();
    gpu_copiar(GPU_LUGAR(FONDO, 0, 0), GPU_LUGAR(0, 0, 0), ANCHO, ALTO, 0);
    gpu_copiar(GPU_LUGAR(FONDO, 0, 0), GPU_LUGAR(1, 0, 0), ANCHO, ALTO, 0);

    for (u32 i = 0; i < N; i++) {
        x[i] = 50 + suerte() * (ANCHO - 100); y[i] = i < CERCA ? 130 + suerte() * 480 : 260 + suerte() * 340;
        fase[i] = suerte(); paso[i] = (0.97f + suerte() * 0.06f) / 110;  // Ninguna va igual: difieren hasta 6 %
    }
    for (u32 i = 0; i < N; i++) for (u32 j = 0; j < N; j++) {
        float a = x[j] - x[i], b = y[j] - y[i];
        if (i != j && a * a + b * b < ALCANCE * ALCANCE && cuantas[i] < VECINAS) vecina[i][cuantas[i]++] = j;
    }

    u32 inicio = leer_csr(mcycle), peor = 0, trabajo = 0;
    for (u32 t = 0, pag = 0;; t++, pag ^= 1) {
        static u16 cola[N];
        u32 n = 0, m = 0;
        for (u32 i = 0; i < N; i++) {
            if (brillo[i]) brillo[i]--;
            fase[i] += paso[i];
            if (fase[i] >= 1) { fase[i] = 0; brillo[i] = DURA + 1; cola[m++] = i; }
        }
        while (n < m) {                               // La que se prende puede prender a otra, y esa a otra
            u32 i = cola[n++];
            for (u32 k = 0; k < cuantas[i]; k++) {
                u32 j = vecina[i][k];
                if (brillo[j] < DURA && fase[j] > 0.1f && (fase[j] *= 1.035f) >= 1) { fase[j] = 0; brillo[j] = DURA + 1; cola[m++] = j; }
            }
        }

        if (t > 1) for (u32 i = 0; i < N; i++) gpu_copiar(GPU_LUGAR(FONDO, 0, 0) + antes[pag][i], GPU_LUGAR(pag, 0, 0) + antes[pag][i], lado[pag][i], lado[pag][i], 0);
        float c = 0, s = 0;
        for (s32 i = N - 1; i >= 0; i--) {            // Primero las de lejos
            c += seno(fase[i] + 0.25f); s += seno(fase[i]);
            float vuelo = i < CERCA ? 14 : 5;         // Cada una da vueltas alrededor de su lugar
            u32 a = (u32)(x[i] + vuelo * seno((float)((t + (u32)i * 37) & 511) / 512)), b = (u32)(y[i] + vuelo * seno((float)((t + (u32)i * 91) & 255) / 256)), l = brillo[i] / 2;
            if (l > 15) l = 15;
            u32 q = i < CERCA && l > 2 ? 20 : 8;
            antes[pag][i] = GPU_LUGAR(0, a - q, b - q); lado[pag][i] = 2 * q;
            if (q == 20) gpu_copiar(GPU_LUGAR(LUCES, l * 20, 0), GPU_LUGAR(pag, a - 20, b - 20), 20, 20, GPU_TRANSPARENTE(0) | GPU_ESCALA(2));
            gpu_copiar(GPU_LUGAR(LUCES, l * 16, i < CERCA ? 32 : 48), GPU_LUGAR(pag, a - 8, b - 8), 16, 16, GPU_TRANSPARENTE(0));
        }

        float acuerdo = __builtin_sqrtf(c * c + s * s) / N;              // De 0, cada quien por su lado, a 1, todas a la vez
        static u8 alto[2];                            // La raya: lo de este cuadro y lo del anterior, que falta en esta página
        alto[pag] = (u8)(acuerdo * 36);
        u32 col = t / 4 % ANCHO;
        if (t % (4 * ANCHO) < 2) gpu_copiar(GPU_LUGAR(FONDO, 0, RAYA - 40), GPU_LUGAR(pag, 0, RAYA - 40), ANCHO, 44, 0);
        gpu_llenar(GPU_LUGAR(pag, col, RAYA - alto[pag]), 2, 2, LUZ + 40);
        LEDS = (1u << (u32)(acuerdo * 4.99f)) - 1;
        DISPLAY = bcd((u32)(acuerdo * 100));
        if (t % 300 == 0) {
            imprimir_num(t / 60); imprimir(" s, acuerdo "); imprimir_num((u32)(acuerdo * 100)); imprimir(" de 100\n");
        }
        gpu_esperar();
        trabajo = leer_csr(mcycle) - inicio;
        if (t > 2 && trabajo > peor) peor = trabajo;
        grafico_ver(pag, 1);
        inicio = leer_csr(mcycle);
        if (UART_ESTADO & 2) {
            char k = leer_car();
            if (k == ' ') for (u32 i = 0; i < N; i++) { fase[i] = suerte(); brillo[i] = 0; }
            if (k == 'q') { imprimir("el cuadro mas largo: "); imprimir_tiempo(peor); imprimir("\n"); return 0; }
        }
    }
}
