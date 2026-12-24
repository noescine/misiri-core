// laberinto: un recorrido en 2.5D por un laberinto, a 640 x 360 puntos de 2 x 2 pixeles y 60 cuadros por
// segundo. El núcleo camina, busca con un rayo por columna a qué distancia está la pared (DDA) y manda
// las órdenes; gpu pinta todo: el piso y el techo por renglones, y encima cada columna de pared y de los
// adornos, que tienen color transparente. La luz baja con la distancia. Al final dice cuánto tardó cada parte.
#include "misiri.h"

enum { ANCHO = 640, ALTO = 360, ESCALA = 2, CUADROS = 600, MEDIO = ALTO / 2,
       LADRILLO = 0, PIEDRA = 16, ORBE = 20, LOSA = 24, MADERA = 28, VIGA = 29,   // Lugar de cada textura, de 256 en 256 bytes
       ORBES = 5, DIBUJOS = 2 };
#define UNO 65536.0f                                                // 1 en 16.16
#define TONO(tinte, k) ((tinte) << 3 | (k))                         // Un color: 8 tonos de cada tinte, 7 el más claro

static const char mapa[16][17] = {
    "1111111111111111", "1......2.......1", "1......2.......1", "1..33......33..1",
    "1..3........3..1", "1......11......1", "1......11......1", "122..........221",
    "1......33......1", "1......33......1", "1..2........2..1", "1..22......22..1",
    "1.......1......1", "1.......1......1", "1.......1......1", "1111111111111111" };
static const float camino[][2] = {
    {9.5f, 2}, {13.5f, 2}, {13.5f, 6}, {10.5f, 7.5f}, {13.5f, 9}, {13.5f, 13.5f}, {10, 13.5f}, {9.5f, 11}, {6.5f, 11},
    {6, 13.5f}, {1.8f, 13.5f}, {1.8f, 9}, {4.5f, 7.5f}, {1.8f, 6}, {1.8f, 2}, {5.5f, 2}, {5.5f, 4}, {9.5f, 4} };
static const float orbes[ORBES][2] = {{7, 7.5f}, {9, 7.5f}, {12.5f, 5}, {3.5f, 13}, {11.5f, 12.5f}};
enum { PASOS = sizeof camino / sizeof camino[0] };

static u8 t[64][64] __attribute__((aligned(4)));
static float lejos[ANCHO];                                          // Distancia de la pared en cada columna

static u32 ruido(u32 x, u32 y) { u32 h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static u8 tono(u32 tinte, s32 k) { return TONO(tinte, k < 0 ? 0 : k > 7 ? 7 : k); }

static void a_gpu(u32 lugar, u32 lado, u32 renglon) {              // t pasa a la imagen de los dibujos, y de ahí a gpu
    for (u32 y = 0; y < lado; y++) grafico_renglon(DIBUJOS, renglon + y, t[y], lado);
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, renglon), lugar * 256, lado, lado);
}
static void texturas(void) {
    static const u32 tintes[] = {0xF0F0F0, 0xE06040, 0x90A0B8, 0xC08040, 0x70B070, 0x5068A0, 0x60E0FF};
    for (u32 c = 0; c < sizeof tintes / 4; c++) for (u32 k = 0; k < 8; k++) {
        u32 v = tintes[c];
        GRAFICO_PALETA[TONO(c, k)] = (v >> 16) * k / 7 << 16 | (v >> 8 & 255) * k / 7 << 8 | (v & 255) * k / 7;
    }
    // La tabla de luz: cada nivel quita un tono
    for (u32 l = 0; l < 8; l++) {
        for (u32 c = 0; c < 256; c++) t[c >> 6][c & 63] = (c & 7) > l ? c - l : c & ~7u;
        grafico_renglon(DIBUJOS, 256 + l, t[0], 256);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 256), GPU_LUCES, 256, 8);

    for (u32 y = 0; y < 64; y++) for (u32 x = 0; x < 64; x++) {     // Ladrillos de 32 x 16, a tresbolillo
        u32 bx = (x + (y >> 4 & 1) * 16) & 31, by = y & 15;
        t[y][x] = bx < 2 || by < 2 ? tono(2, 3 + (ruido(x, y) & 1)) : tono(1, 5 + (ruido((x + (y >> 4 & 1) * 16) >> 5 & 1, y >> 4) & 1) + (ruido(x, y) % 5 == 0) - (by == 15 || bx == 31));
    }
    a_gpu(LADRILLO, 64, 0);
    for (u32 y = 0; y < 32; y++) for (u32 x = 0; x < 32; x++)       // Bloques de piedra
        t[y][x] = tono(2, (x & 15) == 0 || (y & 15) == 0 ? 2 : 5 + (s32)(ruido(x, y) % 3) - 1);
    a_gpu(PIEDRA, 32, 64);
    for (u32 y = 0; y < 16; y++) for (u32 x = 0; x < 16; x++)       // Tablas
        t[y][x] = tono(3, (x & 7) == 0 ? 2 : 5 + (s32)(ruido(x, y >> 3) % 3) - 1);
    a_gpu(MADERA, 16, 96);
    for (u32 y = 0; y < 32; y++) for (u32 x = 0; x < 32; x++)       // Piso de ajedrez
        t[y][x] = tono((x ^ y) & 16 ? 4 : 2, (x & 15) == 0 || (y & 15) == 0 ? 3 : 6 - (s32)(ruido(x, y) % 4 == 0));
    a_gpu(LOSA, 32, 128);
    for (u32 y = 0; y < 16; y++) for (u32 x = 0; x < 16; x++)       // Techo con vigas
        t[y][x] = tono(5, x < 2 || y < 2 ? 3 : 5 + (s32)(ruido(x, y) & 1));
    a_gpu(VIGA, 16, 160);
    for (s32 y = 0; y < 32; y++) for (s32 x = 0; x < 32; x++) {     // Un orbe; el 255 no se pinta
        s32 dx = 2 * x - 31, dy = 2 * y - 31, r = dx * dx + dy * dy;
        t[y][x] = r > 700 ? 255 : tono(6, 7 - ((dx + 8) * (dx + 8) + (dy + 8) * (dy + 8)) / 220);
    }
    a_gpu(ORBE, 32, 192);
}

static u32 opaca(u32 textura, u32 lado, s32 luz) { return GPU_TEXTURA(textura, lado) | GPU_LUZ(luz > 7 ? 7 : luz); }

// Una columna de la textura, de v = 0 a su orilla, que se ve de alto puntos con el centro en el horizonte
static void vertical(u32 p, s32 x, float alto, float textura_u, float lado, u32 orden) {
    float dv = lado / alto * UNO;
    s32 y0 = (s32)(MEDIO - alto * 0.5f + 0.5f), y1 = (s32)(MEDIO + alto * 0.5f + 0.5f);
    if (y0 < 0) y0 = 0;
    if (y1 > ALTO) y1 = ALTO;
    if (y1 <= y0) return;
    GPU_DESTINO = GPU_LUGAR(p, x, y0);
    GPU_TAMANO  = y1 - y0;
    GPU_U       = (s32)(textura_u * lado * UNO);
    GPU_V       = (s32)(lado * 0.5f * UNO + ((float)(y0 - MEDIO) + 0.5f) * dv);
    GPU_DV      = (s32)dv;
    GPU_TRAMO   = orden | GPU_ABAJO;
}

static void dibujar(u32 p, float px, float py, float dx, float dy) {
    const float K = 0.8888889f;                                     // Medio ancho entre la distancia al plano: 320 / 360
    float cx = -dy * K, cy = dx * K;                               // Hacia la derecha de la pantalla
    // Piso y techo: un renglón está todo a la misma distancia
    GPU_TAMANO = ANCHO;
    GPU_DL = 0;                                                     // Cada tramo, con una sola luz
    for (s32 y = 0; y < MEDIO; y++) {
        float z = MEDIO / ((float)y + 0.5f), e = z * 32.0f * UNO;
        if (z > 24.0f) e = 24.0f * 32.0f * UNO;
        s32 luz = (s32)(z * 0.6f);
        GPU_U  = (s32)(px * 32.0f * UNO) + (s32)((dx - cx) * e);
        GPU_V  = (s32)(py * 32.0f * UNO) + (s32)((dy - cy) * e);
        GPU_DU = (s32)(cx * e * (2.0f / ANCHO));
        GPU_DV = (s32)(cy * e * (2.0f / ANCHO));
        GPU_DESTINO = GPU_LUGAR(p, 0, MEDIO + y);
        GPU_TRAMO   = opaca(LOSA, 32, luz);
        GPU_DESTINO = GPU_LUGAR(p, 0, MEDIO - 1 - y);
        GPU_TRAMO   = opaca(VIGA, 16, luz);
    }
    // Paredes
    GPU_DU = 0;
    for (s32 x = 0; x < ANCHO; x++) {
        float c = (float)(2 * x + 1) * (1.0f / ANCHO) - 1.0f, rx = dx + cx * c, ry = dy + cy * c;
        s32 mx = (s32)px, my = (s32)py, sx = rx < 0 ? -1 : 1, sy = ry < 0 ? -1 : 1, lado;
        float ax = __builtin_fabsf(1.0f / rx), ay = __builtin_fabsf(1.0f / ry);
        float tx = (rx < 0 ? px - (float)mx : (float)mx + 1.0f - px) * ax, ty = (ry < 0 ? py - (float)my : (float)my + 1.0f - py) * ay;
        do {
            if (tx < ty) { tx += ax; mx += sx; lado = 0; } else { ty += ay; my += sy; lado = 1; }
        } while (mapa[my][mx] == '.');
        float z = lado ? ty - ay : tx - ax, u = lado ? px + z * rx : py + z * ry;
        u -= (float)(s32)u;
        lejos[x] = z;
        char que = mapa[my][mx];
        s32 luz = (s32)(z * 0.6f) + lado;
        if (que == '1')      vertical(p, x, ALTO / z, u, 64, opaca(LADRILLO, 64, luz));
        else if (que == '2') vertical(p, x, ALTO / z, u, 32, opaca(PIEDRA, 32, luz));
        else                 vertical(p, x, ALTO / z, u, 32, opaca(MADERA, 16, luz));   // Se repite: 2 x 2
    }
    // Orbes, del más lejano al más cercano
    float zo[ORBES], xo[ORBES];
    u32 orden[ORBES];
    for (u32 k = 0; k < ORBES; k++) {
        float ox = orbes[k][0] - px, oy = orbes[k][1] - py;
        zo[k] = ox * dx + oy * dy; xo[k] = (oy * dx - ox * dy) * (1.0f / K);
        u32 j = k;
        while (j > 0 && zo[orden[j - 1]] < zo[k]) { orden[j] = orden[j - 1]; j--; }
        orden[j] = k;
    }
    for (u32 j = 0; j < ORBES; j++) {
        float z = zo[orden[j]];
        if (z < 0.3f) continue;
        float alto = ALTO * 0.5f / z, centro = ANCHO / 2 * (1.0f + xo[orden[j]] / z), izq = centro - alto * 0.5f;
        s32 luz = (s32)(z * 0.4f), x0 = (s32)izq, x1 = (s32)(izq + alto);
        for (s32 x = x0 < 0 ? 0 : x0; x < x1 && x < ANCHO; x++) {
            float u = ((float)x + 0.5f - izq) / alto;
            if (z < lejos[x] && u >= 0 && u < 1.0f) vertical(p, x, alto, u, 32, opaca(ORBE, 32, luz) | GPU_TRANSPARENTE(255));
        }
    }
}

int main(void) {
    grafico_esperar();
    pantalla_formato(80, 5, 1, 0);
    pantalla_lugar(0, 0);
    texturas();
    video_modo(1);
    float px = 9.5f, py = 4, dx = 0, dy = -1;
    u32 k = 0, nucleo = 0, total = 0, peor = 0, inicio = 0;
    for (u32 n = 0; n < CUADROS; n++) {
        float ox = camino[k][0] - px, oy = camino[k][1] - py, r = __builtin_sqrtf(ox * ox + oy * oy);
        if (r < 0.1f) { k = (k + 1) % PASOS; }
        else {
            dx += (ox / r - dx) * 0.05f; dy += (oy / r - dy) * 0.05f;
            float s = 1.0f / __builtin_sqrtf(dx * dx + dy * dy);
            dx *= s; dy *= s;
            px += ox / r * 0.03f; py += oy / r * 0.03f;
        }
        u32 c0 = leer_csr(mcycle);
        dibujar(n & 1, px, py, dx, dy);
        u32 c1 = leer_csr(mcycle);
        gpu_esperar();
        u32 c2 = leer_csr(mcycle) - c0;
        nucleo += c1 - c0; total += c2;
        if (c2 > peor) peor = c2;
        grafico_ver(n & 1, ESCALA);
        if (n == 1) inicio = leer_csr(mcycle);
    }
    u32 decimas = FRECUENCIA * 10u / ((leer_csr(mcycle) - inicio) / (CUADROS - 2));
    imprimir("laberinto: "); imprimir_num(CUADROS); imprimir(" cuadros de 640x360 a ");
    imprimir_num(decimas / 10); imprimir_car('.'); imprimir_car('0' + decimas % 10); imprimir(" por segundo\n");
    imprimir("Un cuadro: el nucleo termina de mandarlo a los "); imprimir_tiempo(nucleo / CUADROS);
    imprimir("\ny gpu de pintarlo a los "); imprimir_tiempo(total / CUADROS); imprimir("; el peor, "); imprimir_tiempo(peor); imprimir_car('\n');
    return 0;
}
