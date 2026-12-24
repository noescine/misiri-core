// laberinto: un recorrido en 2.5D por un laberinto, a 1280 x 720 y 60 cuadros por segundo. El núcleo camina, busca
// con rayos a qué distancia está cada pared (DDA) y manda las órdenes; gpu pinta todo: el piso y el techo
// por renglones, las paredes en tiras y encima los orbes, que tienen color transparente. La luz baja con la distancia.
// Son seis texturas de 64 x 64 y en la memoria de gpu caben dos: en cada cuadro se cambian dos veces.
// Al final dice cuánto tardó cada parte.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, CUADROS = 600, MEDIO = ALTO / 2, ORBES = 5, DIBUJOS = 2,
       LADRILLO, PIEDRA, MADERA, LOSA, TECHO, ORBE };               // Las texturas, una bajo otra en la imagen DIBUJOS
#define UNO 65536.0f                                                // 1 en 16.16
#define TONO(tinte, l) ((tinte) << 3 | (l))                         // Un color: 32 tintes, cada uno con 8 niveles; 0 es el más claro
enum { MEZCLA = 0, BARRO = 3, ROCA = 9, TABLA = 15, MUSGO = 20, AZUL = 24, LUZ = 27, TINTES = 31 };       // Dónde empieza cada gama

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

// ---- Las texturas
static u32 ruido(u32 x, u32 y) { u32 h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static s32 nube(u32 x, u32 y, u32 paso) {                           // De 0 a 255, sin saltos y que se repite cada 64 puntos
    u32 n = 64 / paso, i = x / paso, j = y / paso, a = x % paso, b = y % paso;
    s32 p = ruido(i, j) & 255, q = ruido((i + 1) % n, j) & 255, r = ruido(i, (j + 1) % n) & 255, s = ruido((i + 1) % n, (j + 1) % n) & 255;
    return ((p * (s32)(paso - a) + q * (s32)a) * (s32)(paso - b) + (r * (s32)(paso - a) + s * (s32)a) * (s32)b) / (s32)(paso * paso);
}
static u8 tono(u32 gama, s32 k, s32 n) { return TONO(gama + (k < 0 ? 0 : k >= n ? n - 1 : k), 0); }        // El k de una gama de n
static s32 filo(u32 a, u32 b, u32 ancho, u32 alto) { return a == 0 || b == 0 ? 1 : a == ancho - 1 || b == alto - 1 ? -2 : 0; }      // Claro arriba, oscuro abajo
static u8 punto(u32 que, u32 x, u32 y) {
    s32 grano = (s32)(ruido(x, y) % 3) - 1, mancha = (nube(x, y, 16) + nube(x, y, 8)) / 100 - 2;       // De -2 a 3
    if (que == LADRILLO) {                                          // De 32 x 16, a tresbolillo, con musgo en las juntas
        u32 fila = y >> 4, bx = (x + (fila & 1) * 16) & 31, by = y & 15, cual = ruido((x + (fila & 1) * 16) >> 5 & 1, fila) >> 8;
        if (bx < 2 || by < 2) return nube(x, y, 16) > 150 ? tono(MUSGO, grano, 4) : tono(MEZCLA, 1 + grano, 3);
        return tono(BARRO, 2 + (s32)(cual & 1) + (mancha + grano) / 2 + filo(bx - 2, by - 2, 30, 14), 6);
    }
    if (que == PIEDRA) return (x & 31) == 0 || (y & 31) == 0 ? tono(MEZCLA, 0, 3) : tono(ROCA, 2 + mancha + (grano > 0) + filo((x & 31) - 1, (y & 31) - 1, 31, 31), 6);
    if (que == MADERA) {                                            // Tablas de 16 con dos cinchos de hierro
        u32 a = y & 31;
        if (a >= 12 && a < 20) return (x & 15) >= 7 && (x & 15) <= 8 && a >= 15 && a <= 16 ? tono(ROCA, 5, 6) : tono(ROCA, a == 12 ? 3 : a == 19 ? 0 : 1 + (grano > 0), 6);
        return (x & 15) == 0 ? tono(MEZCLA, 0, 3) : tono(TABLA, 2 + (s32)(ruido(x >> 4, 7) & 1) + (s32)(ruido(x, (y + nube(x, y, 16) / 32) >> 4) % 3) - 1 + filo((x & 15) - 1, 1, 15, 9), 5);
    }
    if (que == LOSA) {                                              // Ajedrez de mármol
        if ((x & 31) == 0 || (y & 31) == 0) return tono(MEZCLA, 0, 3);
        s32 k = mancha + (grano > 0) + filo((x & 31) - 1, (y & 31) - 1, 31, 31);
        return (x ^ y) & 32 ? tono(MUSGO, 1 + k, 4) : tono(ROCA, 2 + k, 6);
    }
    if (que == TECHO) return x < 8 || y < 8 ? tono(TABLA, 1 + (s32)(ruido(x < 8 ? x : x >> 3, x < 8 ? y >> 3 : y) % 3) - (x == 7 || y == 7), 5) : tono(AZUL, 1 + (mancha + grano) / 2, 3);
    s32 dx = 2 * x - 63, dy = 2 * y - 63, r = dx * dx + dy * dy;    // Un orbe; el 255 no se pinta
    return r > 3500 ? 255 : r > 2900 ? tono(LUZ, 1, 4) : tono(LUZ, 3 - ((dx + 18) * (dx + 18) + (dy + 18) * (dy + 18)) / 900 + (nube(x, y, 8) > 150), 4);
}
static void preparar(void) {
    static const struct { u32 desde, hasta, n; } gamas[] = {
        {0x2C2A28, 0x6A645C, 3}, {0x6A2418, 0xE87C54, 6}, {0x404858, 0xB4C0D0, 6}, {0x4C2C14, 0xC88C4C, 5}, {0x285030, 0x78B070, 4}, {0x283458, 0x5068A0, 3}, {0x1890C0, 0xE8FFFF, 4} };
    u32 tinte = 0;
    for (u32 g = 0; g < sizeof gamas / sizeof gamas[0]; g++) for (u32 k = 0; k < gamas[g].n; k++, tinte++) for (u32 l = 0; l < 8; l++) {
        u32 color = 0;
        for (u32 s = 0; s < 24; s += 8) {                           // Lo lejano se pierde en un azul casi negro
            s32 a = gamas[g].desde >> s & 255, b = gamas[g].hasta >> s & 255, v = a + (b - a) * (s32)k / (s32)(gamas[g].n - 1), niebla = 0x040810 >> s & 255;
            color |= (u32)(niebla + (v - niebla) * (s32)(8 - l) / 8) << s;
        }
        GRAFICO_PALETA[TONO(tinte, l)] = color;
    }
    for (u32 l = 0; l < 8; l++) {                                   // La tabla de luz: el mismo tinte, en su nivel
        for (u32 c = 0; c < 256; c++) t[c >> 6][c & 63] = c >= TONO(TINTES, 0) ? c : (c & ~7u) | l;
        grafico_renglon(DIBUJOS, l, t[0], 256);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 0), GPU_LUCES, 256, 8);
    for (u32 q = LADRILLO; q <= ORBE; q++) for (u32 y = 0; y < 64; y++) {
        for (u32 x = 0; x < 64; x++) t[0][x] = punto(q, x, y);
        grafico_renglon(DIBUJOS, 64 * q + y, t[0], 64);
    }
}

// ---- El dibujo
static u32 textura(u32 mitad, float luz) { s32 l = (s32)luz; return GPU_TEXTURA(16 * mitad, 64) | GPU_LUZ(l > 7 ? 7 : l); }
static void traer(u32 a, u32 b) {                                   // Las dos texturas que siguen, a la memoria de gpu
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 64 * a), 0, 64, 64); gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 64 * b), 4096, 64, 64);
}

// Lo que ve un rayo: 1 / z, u / z, qué pared es (su tipo y su plano) y en qué casilla. A lo largo de una pared, los dos
// primeros cambian parejo de columna en columna
typedef struct { float inv, u; s32 cual, casilla; } vista;
static float px = 9.5f, py = 4, dx = 0, dy = -1;                    // Dónde está y hacia dónde mira
static float inv[ANCHO + 1], uz[ANCHO + 1];                         // Lo que se ve en cada columna
static s32 cual[ANCHO + 1];                                         // Una de más, que no es de ninguna pared
#define PLANO 0.8888889f                                            // Medio ancho entre la distancia al plano: 640 / 720

static vista rayo(s32 x) {
    float c = ((float)(2 * x + 1) * (1.0f / ANCHO) - 1.0f) * PLANO, rx = dx - dy * c, ry = dy + dx * c;
    s32 mx = (s32)px, my = (s32)py, sx = rx < 0 ? -1 : 1, sy = ry < 0 ? -1 : 1, lado;
    float ax = __builtin_fabsf(1.0f / rx), ay = __builtin_fabsf(1.0f / ry);
    float tx = (rx < 0 ? px - (float)mx : (float)mx + 1.0f - px) * ax, ty = (ry < 0 ? py - (float)my : (float)my + 1.0f - py) * ay;
    do {
        if (tx < ty) { tx += ax; mx += sx; lado = 0; } else { ty += ay; my += sy; lado = 1; }
    } while (mapa[my][mx] == '.');
    float z = lado ? ty - ay : tx - ax, i = 1.0f / z;
    return (vista){ i, (lado ? px + z * rx : py + z * ry) * i, mapa[my][mx] << 8 | (lado ? my : mx) << 1 | lado, lado ? mx : my };
}
// De la columna x0 a la x1, sin ella: si en las dos se ve la misma pared, entre las dos también; si no, se parte a la mitad
static void llenar(s32 x0, vista a, s32 x1, vista b) {
    s32 salto = a.casilla - b.casilla;
    if ((a.cual != b.cual || salto > 1 || salto < -1) && x1 - x0 > 1) {
        s32 m = (x0 + x1) >> 1; vista v = rayo(m);
        llenar(x0, a, m, v); llenar(m, v, x1, b);
        return;
    }
    float n = 1.0f / (float)(x1 - x0), di = (b.inv - a.inv) * n, du = (b.u - a.u) * n;
    for (s32 x = x0; x < x1; x++, a.inv += di, a.u += du) { inv[x] = a.inv; uz[x] = a.u; cual[x] = a.cual; }
}

// Una pared, de la columna x a la xb. Pintarla por columnas cuesta el triple: en la DDR3, cada renglón es otro lugar.
// Va por renglones, en tiras: dentro de una, u y v avanzan parejo, y en sus dos orillas son exactas
static void pared(u32 p, s32 x, s32 xb, u32 mitad) {
    float n = xb - x > 1 ? 1.0f / (float)(xb - x - 1) : 0, di = (inv[xb - 1] - inv[x]) * n, du = (uz[xb - 1] - uz[x]) * n;
    for (s32 w; x < xb; x += w) {
        float i0 = inv[x], cabe = i0 / (__builtin_fabsf(di) * 8.0f + 0.0001f);        // Más ancha donde la distancia cambia menos
        w = cabe > 128 ? 128 : cabe < 2 ? 2 : (s32)cabe;
        if (w > xb - x) w = xb - x;
        float r = 1.0f / (float)w, z0 = 1.0f / i0, z1 = 1.0f / (i0 + di * (float)w), u = uz[x] * z0;
        float i1 = i0 + di * (float)(w - 1), corto = (i0 < i1 ? i0 : i1) * MEDIO, largo = (i0 < i1 ? i1 : i0) * MEDIO;
        s32 y = (s32)(MEDIO - largo + 0.5f), y0 = (s32)(MEDIO - corto + 0.5f), y1 = (s32)(MEDIO + corto + 0.5f), yb = (s32)(MEDIO + largo + 0.5f);
        if (y < 0 || largo > MEDIO) y = 0;                          // De y a y0 y de y1 a yb no están todas las columnas
        if (y0 < 0 || corto > MEDIO) y0 = 0;
        if (y1 > ALTO) y1 = ALTO;
        if (yb > ALTO) yb = ALTO;
        s32 u0 = (s32)(u * (64 * UNO)), pu = (s32)(((uz[x] + du * (float)w) * z1 - u) * r * (64 * UNO));
        float sv = z0 * (64 * UNO / ALTO), sd = (z1 - z0) * r * (64 * UNO / ALTO) * 256.0f, yc = (float)y + 0.5f - MEDIO;
        s32 v = (s32)(32 * UNO + yc * sv), d = (s32)(yc * sd), pv = (s32)sv, pd = (s32)sd;        // d y pd, con 8 bits más
        float luz = z0 * 0.7f + (float)(cual[x] & 1);
        u32 orden[2] = { textura(mitad, luz), textura(mitad, luz + 0.5f) }, lugar = GPU_LUGAR(p, x, y);       // Uno sí y uno no, un poco más oscuros: no se nota dónde cambia
        GPU_DU = pu;
        for (; y < yb; y++, lugar += GRAFICO_RENGLON, v += pv, d += pd) {
            if (y < y0 || y >= y1) {                                // La orilla inclinada
                s32 k = (s32)(((float)(y < MEDIO ? 2 * (MEDIO - y) - 1 : 2 * (y - MEDIO) + 1) * (0.5f / MEDIO) - i0) / di), a = 0, b = w;
                if (di > 0) a = k + 1; else b = k + 1;
                if (b > w) b = w;
                if (a >= b) continue;
                GPU_DESTINO = lugar + a; GPU_TAMANO = b - a; GPU_U = u0 + a * pu; GPU_V = v + a * (d >> 8); GPU_DV = d >> 8;
                GPU_TRAMO = orden[y & 1];
                continue;
            }
            GPU_TAMANO = w; GPU_U = u0;
            for (; y < y1; y++, lugar += GRAFICO_RENGLON, v += pv, d += pd) { GPU_DESTINO = lugar; GPU_V = v; GPU_DV = d >> 8; GPU_TRAMO = orden[y & 1]; }
            y--; lugar -= GRAFICO_RENGLON; v -= pv; d -= pd;
        }
    }
}
static void paredes(u32 p, s32 tipo, u32 mitad) {
    for (s32 x = 0, b; x < ANCHO; x = b) {
        for (b = x + 1; cual[b] == cual[x]; b++) {}
        if (cual[x] >> 8 == tipo) pared(p, x, b, mitad);
    }
}
static void dibujar(u32 p, u32 cuadro) {
    vista a = rayo(0), b;
    for (s32 x = 0; x < ANCHO; x += 16, a = b) { b = rayo(x + 16); llenar(x, a, x + 16, b); }

    // Piso y techo: un renglón está todo a la misma distancia. Solo de la primera a la última columna donde se asoma
    static s16 izq[MEDIO + 1], der[MEDIO + 1];
    for (u32 y = 0; y <= MEDIO; y++) { izq[y] = ANCHO; der[y] = -1; }
    for (s32 x = 0; x < ANCHO; x++) {
        s32 y = inv[x] < 1 ? (s32)(inv[x] * MEDIO + 0.5f) : MEDIO;
        if (x < izq[y]) izq[y] = x;
        der[y] = x;
    }
    traer(LOSA, TECHO);
    float cx = -dy * PLANO, cy = dx * PLANO;                       // Hacia la derecha de la pantalla
    GPU_DL = 0;                                                     // Cada tramo, con una sola luz
    s32 x0 = ANCHO, x1 = -1;
    for (s32 y = 0; y < MEDIO; y++) {
        if (izq[y] < x0) x0 = izq[y];
        if (der[y] > x1) x1 = der[y];
        if (x1 < x0) continue;
        float z = MEDIO / ((float)y + 0.5f), e = z * (32 * UNO), luz = z * 0.7f + (y & 1 ? 0.5f : 0);       // Una textura cada 2 casillas
        s32 pu = (s32)(cx * e * (2.0f / ANCHO)), pv = (s32)(cy * e * (2.0f / ANCHO));
        GPU_U  = (s32)(px * (32 * UNO)) + (s32)((dx - cx) * e) + x0 * pu;
        GPU_V  = (s32)(py * (32 * UNO)) + (s32)((dy - cy) * e) + x0 * pv;
        GPU_DU = pu;
        GPU_DV = pv;
        GPU_TAMANO  = x1 - x0 + 1;
        GPU_DESTINO = GPU_LUGAR(p, x0, MEDIO + y);
        GPU_TRAMO   = textura(0, luz);
        GPU_DESTINO = GPU_LUGAR(p, x0, MEDIO - 1 - y);
        GPU_TRAMO   = textura(1, luz + 1);
    }
    traer(LADRILLO, PIEDRA);
    paredes(p, '1', 0); paredes(p, '2', 1);
    traer(MADERA, ORBE);
    paredes(p, '3', 0);

    // Los orbes, del más lejano al más cercano. Suben y bajan
    float zo[ORBES], xo[ORBES];
    u32 orden[ORBES];
    for (u32 k = 0; k < ORBES; k++) {
        float ox = orbes[k][0] - px, oy = orbes[k][1] - py;
        zo[k] = ox * dx + oy * dy; xo[k] = (oy * dx - ox * dy) * (1.0f / PLANO);
        u32 j = k;
        while (j > 0 && zo[orden[j - 1]] < zo[k]) { orden[j] = orden[j - 1]; j--; }
        orden[j] = k;
    }
    for (u32 j = 0; j < ORBES; j++) {
        float z = zo[orden[j]];
        if (z < 0.3f) continue;
        s32 vaiven = (s32)((cuadro + orden[j] * 25) & 127) - 64;
        float i = 1.0f / z, lado = ALTO * 0.45f * i, x = ANCHO / 2 * (1.0f + xo[orden[j]] * i) - lado * 0.5f, y = MEDIO + (float)(vaiven < 0 ? -vaiven : vaiven) * i - lado * 0.5f;
        s32 x0 = x < 0 ? 0 : (s32)(x + 0.5f), x1 = (s32)(x + lado + 0.5f), y0 = y < 0 ? 0 : (s32)(y + 0.5f), y1 = (s32)(y + lado + 0.5f), paso = (s32)(64 * UNO / lado);
        if (x1 > ANCHO) x1 = ANCHO;
        if (y1 > ALTO) y1 = ALTO;
        for (s32 a = x0, b; a < x1; a = b + 1) {                    // Las columnas seguidas donde no lo tapa una pared, de un golpe
            for (b = a; b < x1 && i > inv[b]; b++) {}
            if (a == b) continue;
            GPU_U = (s32)(((float)a + 0.5f - x) * (float)paso); GPU_DU = paso; GPU_DUY = 0;
            GPU_V = (s32)(((float)y0 + 0.5f - y) * (float)paso); GPU_DV = 0; GPU_DVY = paso;
            GPU_L = (s32)(z * 0.3f * UNO); GPU_DLY = 0;
            GPU_XI = 0; GPU_DXI = 0; GPU_XD = (b - a) << 16; GPU_DXD = 0;
            GPU_DESTINO = GPU_LUGAR(p, a, y0); GPU_TAMANO = (y1 - y0) << 16;
            GPU_TRIANGULO = GPU_TEXTURA(16, 64) | GPU_TRANSPARENTE(255);
        }
    }
}

int main(void) {
    grafico_esperar();
    pantalla_formato(80, 5, 1, 0);
    pantalla_lugar(0, 0);
    preparar();
    video_modo(1);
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
        dibujar(n & 1, n);
        u32 c1 = leer_csr(mcycle);
        gpu_esperar();
        u32 c2 = leer_csr(mcycle) - c0;
        nucleo += c1 - c0; total += c2;
        if (c2 > peor) peor = c2;
        grafico_ver(n & 1, 1);
        if (n == 1) inicio = leer_csr(mcycle);
    }
    u32 decimas = FRECUENCIA * 10u / ((leer_csr(mcycle) - inicio) / (CUADROS - 2));
    imprimir("laberinto: "); imprimir_num(CUADROS); imprimir(" cuadros de 1280x720 a ");
    imprimir_num(decimas / 10); imprimir_car('.'); imprimir_car('0' + decimas % 10); imprimir(" por segundo\n");
    imprimir("Un cuadro: el nucleo termina de mandarlo a los "); imprimir_tiempo(nucleo / CUADROS);
    imprimir("\ny gpu de pintarlo a los "); imprimir_tiempo(total / CUADROS); imprimir("; el peor, "); imprimir_tiempo(peor); imprimir_car('\n');
    return 0;
}
