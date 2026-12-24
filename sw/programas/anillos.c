// anillos: dos anillos enlazados que giran, en 3D, a 1280 x 720 y 60 cuadros por segundo. El núcleo gira y
// proyecta los vértices, calcula su luz y manda los triángulos del más lejano al más cercano; gpu los pinta con
// textura y luz. Al final dice cuánto tardó cada parte.
// Con CON_Z en 1 no los ordena: gpu decide con la Z cuál se ve en cada punto. La imagen es la misma, pero cada
// punto cuesta más y baja de 60 a 42 cuadros por segundo: la Z es para formas que se atraviesan o no se pueden ordenar.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, CUADROS = 600, DIBUJOS = 2, FONDO_Z = 3, CON_Z = 0,      // Las imágenes 0 y 1 son las que se ven
       VUELTA = 48, TUBO = 16, TRIANGULOS = 2 * 2 * VUELTA * TUBO,
       X0 = ANCHO / 2 - 340, LADO_X = 680 };                        // Los anillos nunca salen de estas columnas, y la Z llega hasta la 1023
#define TONO(tinte, l) ((tinte) << 3 | (l))                         // Un color: 32 tintes, cada uno con 8 niveles de luz

static struct { float x, y, z, nx, ny, nz; } forma[2][VUELTA + 1][TUBO + 1];
static gpu_vertice visto[2][VUELTA + 1][TUBO + 1];
static u8 t[64][64] __attribute__((aligned(4)));

static u32 ruido(u32 x, u32 y) { u32 h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static u32 mezcla(u32 a, u32 b, float k) {                          // El color a k del camino de a a b
    u32 r = 0;
    for (u32 s = 0; s < 24; s += 8) { float x = (float)(a >> s & 255), y = (float)(b >> s & 255); r |= (u32)(x + (y - x) * k) << s; }
    return r;
}
static void fondo(u32 p, u32 x, u32 ancho) {                        // 16 franjas, cada vez menos oscuras
    for (u32 k = 0; k < 16; k++) gpu_llenar(GPU_LUGAR(p, x, k * ALTO / 16), ancho, ALTO / 16, k);
}

static void preparar(void) {
    // Los tintes 0 y 1 son el fondo. De cada anillo, 7 tonos de un color y 7 del otro, de la sombra de la orilla al filo claro
    static const u32 claros[4] = {0xF07818, 0xFFE8B0, 0x2070E8, 0xB8ECFF};
    static const float nivel[8] = {0.14f, 0.24f, 0.36f, 0.50f, 0.66f, 0.83f, 1, 1};
    for (u32 k = 0; k < 16; k++) GRAFICO_PALETA[k] = mezcla(0x04060C, 0x141C34, (float)k / 15);
    for (u32 c = 0; c < 28; c++) for (u32 l = 0; l < 8; l++) {
        u32 base = mezcla(0, claros[c / 7], 0.55f + 0.075f * (float)(c % 7));
        GRAFICO_PALETA[TONO(2 + c, l)] = l < 7 ? mezcla(0, base, nivel[l]) : mezcla(base, 0xFFFFFF, 0.6f);       // El último, el brillo
    }
    for (u32 l = 0; l < 8; l++) {                                   // La tabla de luz: el mismo tinte, en su nivel
        for (u32 c = 0; c < 256; c++) t[c >> 6][c & 63] = c < 16 ? c : (c & ~7u) | l;
        grafico_renglon(DIBUJOS, 128 + l, t[0], 256);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 128), GPU_LUCES, 256, 8);
    // Dos texturas de 64 x 64: placas de 32 con el filo claro arriba, oscuro abajo, un remache en cada esquina y metal cepillado
    for (u32 q = 0; q < 2; q++) {
        for (u32 y = 0; y < 64; y++) for (u32 x = 0; x < 64; x++) {
            s32 a = x & 31, b = y & 31, ex = a > 15 ? 31 - a : a, ey = b > 15 ? 31 - b : b, k = 3 + (s32)(ruido(q ? x : x >> 3, q ? y >> 3 : y) % 3);
            s32 r = (ex - 6) * (ex - 6) + (ey - 6) * (ey - 6);
            if (r <= 5) k = r <= 1 ? 6 : 1;                         // El remache
            if (a == 1 || b == 1) k = 6;
            if (a >= 30 || b >= 30) k = 1;
            if (a == 0 || b == 0) k = 0;
            t[y][x] = TONO(2 + 14 * q + 7 * ((x ^ y) >> 5 & 1) + k, 7);
        }
        for (u32 y = 0; y < 64; y++) grafico_renglon(DIBUJOS, 64 * q + y, t[y], 64);
        gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 64 * q), 4096 * q, 64, 64);
    }

    // Los anillos: el primero en el plano xy y el segundo en el xz, cada uno pasa por el centro del otro
    float c = 1, s = 0;
    for (u32 i = 0; i <= VUELTA; i++) {
        float ct = 1, st = 0;
        for (u32 j = 0; j <= TUBO; j++) {
            float r = 1.0f + 0.32f * ct, x = r * c, y = r * s, z = 0.32f * st;
            forma[0][i][j].x = x - 0.5f; forma[0][i][j].y = y; forma[0][i][j].z = z;
            forma[0][i][j].nx = ct * c;  forma[0][i][j].ny = ct * s; forma[0][i][j].nz = st;
            forma[1][i][j].x = x + 0.5f; forma[1][i][j].y = -z; forma[1][i][j].z = y;
            forma[1][i][j].nx = ct * c;  forma[1][i][j].ny = -st; forma[1][i][j].nz = ct * s;
            float n = ct * 0.92387953f - st * 0.38268343f; st = st * 0.92387953f + ct * 0.38268343f; ct = n;      // 360 / TUBO grados
        }
        float n = c * 0.99144486f - s * 0.13052619f; s = s * 0.99144486f + c * 0.13052619f; c = n;               // 360 / VUELTA
    }
}

static void dibujar(u32 p, const float m[3][3]) {
    fondo(p, X0, LADO_X);
    if (CON_Z) gpu_llenar(GPU_LUGAR(FONDO_Z, 2 * X0, 0), 2 * LADO_X, ALTO, 255);    // La Z más lejana, en 2 bytes por punto
    GPU_IMAGEN_Z = FONDO_Z;
    // La luz viene de arriba, de la izquierda y del que mira; el brillo, de entre ella y el que mira
    // Se giran las dos direcciones al revés, y no las 1,666 normales
    float lx = -0.48f * m[0][0] - 0.64f * m[1][0] - 0.60f * m[2][0], bx = -0.27f * m[0][0] - 0.36f * m[1][0] - 0.89f * m[2][0];
    float ly = -0.48f * m[0][1] - 0.64f * m[1][1] - 0.60f * m[2][1], by = -0.27f * m[0][1] - 0.36f * m[1][1] - 0.89f * m[2][1];
    float lz = -0.48f * m[0][2] - 0.64f * m[1][2] - 0.60f * m[2][2], bz = -0.27f * m[0][2] - 0.36f * m[1][2] - 0.89f * m[2][2];
    static s16 primero[256], otro[TRIANGULOS / 2];                  // Los cuadros de cada distancia, en cadena; -1, no hay más
    for (u32 k = 0; k < 256; k++) primero[k] = -1;
    for (u32 k = 0; k < 2; k++) {
        for (u32 i = 0; i <= VUELTA; i++) for (u32 j = 0; j <= TUBO; j++) {
            float x = forma[k][i][j].x, y = forma[k][i][j].y, z = forma[k][i][j].z;
            float f = 1.0f / (m[2][0] * x + m[2][1] * y + m[2][2] * z + 4.0f);
            gpu_vertice *v = &visto[k][i][j];
            v->x = ANCHO / 2 + (m[0][0] * x + m[0][1] * y + m[0][2] * z) * f * 640.0f;
            v->y = ALTO / 2   + (m[1][0] * x + m[1][1] * y + m[1][2] * z) * f * 640.0f;
            v->z = (0.47f - f) * 100000.0f;                         // 1 / z sí es lineal en la pantalla
            v->u = i * (512.0f / VUELTA); v->v = j * (128.0f / TUBO);        // La textura, 8 veces a lo largo y 2 alrededor
            float nx = forma[k][i][j].nx, ny = forma[k][i][j].ny, nz = forma[k][i][j].nz;
            float luz = lx * nx + ly * ny + lz * nz, brillo = bx * nx + by * ny + bz * nz;
            luz = luz > 0 ? 1.2f + 5.0f * luz : 1.2f + luz;
            if (brillo > 0.86f) luz += (brillo - 0.86f) * 16.0f;
            v->luz = luz < 0 ? 0 : luz > 7.5f ? 7.5f : luz;
        }
        for (u32 i = 0; i < VUELTA; i++) for (u32 j = 0; j < TUBO; j++) {
            const gpu_vertice *a = &visto[k][i][j], *c = &visto[k][i + 1][j + 1], *b = a + TUBO + 1, *d = a + 1;
            if ((d->x - b->x) * (c->y - a->y) <= (c->x - a->x) * (d->y - b->y)) continue;       // De espaldas
            u32 n = (k * VUELTA + i) * TUBO + j, lejos = (u32)(a->z + c->z) >> 8;
            otro[n] = primero[lejos]; primero[lejos] = n;
        }
    }
    for (s32 lejos = 255; lejos >= 0; lejos--) for (s32 n = primero[lejos]; n >= 0; n = otro[n]) {
        u32 k = n / (VUELTA * TUBO), orden = GPU_TEXTURA(16 * k, 64) | (CON_Z ? GPU_CON_Z : 0);
        const gpu_vertice *a = &visto[k][n / TUBO % VUELTA][n % TUBO], *c = a + TUBO + 2;
        gpu_triangulo(p, a, c, a + TUBO + 1, orden);
        gpu_triangulo(p, a, a + 1, c, orden);
    }
}

// Gira los renglones a y b de m un ángulo de coseno c y seno s
static void girar(float m[3][3], u32 a, u32 b, float c, float s) {
    for (u32 k = 0; k < 3; k++) { float x = m[a][k], y = m[b][k]; m[a][k] = x * c - y * s; m[b][k] = x * s + y * c; }
}

int main(void) {
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    grafico_esperar();
    pantalla_formato(80, 4, 1, 0);
    pantalla_lugar(0, 0);
    preparar();
    fondo(0, 0, ANCHO); fondo(1, 0, ANCHO);
    video_modo(1);
    u32 nucleo = 0, total = 0, peor = 0, inicio = 0;
    for (u32 n = 0; n < CUADROS; n++) {
        girar(m, 0, 2, 0.99985f, 0.01732f);                        // Un grado, y algo menos en el otro eje
        girar(m, 1, 2, 0.99993f, 0.01183f);
        u32 c0 = leer_csr(mcycle);
        dibujar(n & 1, m);
        u32 c1 = leer_csr(mcycle);
        gpu_esperar();
        u32 c2 = leer_csr(mcycle) - c0;
        nucleo += c1 - c0; total += c2;
        if (c2 > peor) peor = c2;
        grafico_ver(n & 1, 1);
        if (n == 1) inicio = leer_csr(mcycle);
    }
    u32 decimas = FRECUENCIA * 10u / ((leer_csr(mcycle) - inicio) / (CUADROS - 2));
    imprimir("anillos: "); imprimir_num(TRIANGULOS); imprimir(" triangulos a ");
    imprimir_num(decimas / 10); imprimir_car('.'); imprimir_car('0' + decimas % 10); imprimir(" cuadros por segundo\n");
    imprimir("Un cuadro: el nucleo termina de mandarlo a los "); imprimir_tiempo(nucleo / CUADROS);
    imprimir("\ny gpu de pintarlo a los "); imprimir_tiempo(total / CUADROS); imprimir("; el peor, "); imprimir_tiempo(peor); imprimir_car('\n');
    return 0;
}
