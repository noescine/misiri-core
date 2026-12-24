// plaza: la base de un juego en 3D. Se camina con las flechas entre cajas con textura, a 640 x 360 puntos y 60
// cuadros por segundo; q termina. El núcleo mueve la cámara y calcula dónde queda cada esquina; gpu pinta.
#include "misiri.h"

enum { ANCHO = 640, ALTO = 360, ESCALA = 2, MEDIO = ALTO / 2, DIBUJOS = 2, LADO = 12 };
#define CERCA 0.2f                                         // Lo que está más cerca no se dibuja
#define OJOS  0.8f                                         // A qué altura se mira
#define TONO(tinte, k) ((tinte) << 3 | (k))                // Un color: 8 tonos de cada tinte, 7 el más claro

// El mundo. En cada lugar, de 1 x 1, hay piso o una caja: la cifra son sus mitades de alto
static const char mapa[LADO][LADO + 1] = {
    "444444444444",
    "4..........4",
    "4..2....1..4",
    "4..........4",
    "4.....3....4",
    "4..1.......4",
    "4........2.4",
    "4..3.......4",
    "4......1...4",
    "4..2.......4",
    "4..........4",
    "444444444444" };
static float px = 5.5f, pz = 1.5f;                         // Dónde está la cámara
static float sen = 0, cosen = 1;                           // Hacia dónde mira: (sen, cosen), de largo 1
static u32 p;                                              // La imagen que no se ve: 0 o 1
static u8 t[32][32] __attribute__((aligned(4)));

static void preparar(void) {
    static const u32 tintes[] = { 0x182030, 0x80A070, 0x90B080, 0xE0A060, 0xA06030 };
    for (u32 i = 0; i < sizeof tintes / 4; i++) for (u32 k = 0; k < 8; k++) {
        u32 v = tintes[i];
        GRAFICO_PALETA[TONO(i, k)] = (v >> 16) * k / 7 << 16 | (v >> 8 & 255) * k / 7 << 8 | (v & 255) * k / 7;
    }
    for (u32 l = 0; l < 8; l++) {                          // La tabla de luz: con menos, tonos más oscuros
        for (u32 k = 0; k < 256; k++) t[k >> 5][k & 31] = (k & 7) > l ? (k & ~7u) | l : k;
        grafico_renglon(DIBUJOS, 64 + l, t[0], 256);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 64), GPU_LUCES, 256, 8);
    for (u32 y = 0; y < 32; y++) {                         // Dos texturas de 32 x 32: el piso y la madera
        for (u32 x = 0; x < 32; x++) t[y][x] = TONO((x ^ y) & 16 ? 1 : 2, 7);
        grafico_renglon(DIBUJOS, y, t[y], 32);
        for (u32 x = 0; x < 32; x++) t[y][x] = y < 2 || y > 29 || (x & 7) == 0 || x == 31 ? TONO(4, 7) : TONO(3, 7);
        grafico_renglon(DIBUJOS, 32 + y, t[y], 32);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 0), 0, 32, 64);       // La primera es la 0; la segunda, la 4
}

// El piso, renglón por renglón: en cada uno, todo está a la misma distancia
static void piso(void) {
    GPU_TAMANO = ANCHO;
    GPU_DL = 0;
    for (s32 y = 0; y < MEDIO; y++) {
        float z = OJOS * (ANCHO / 2) / ((float)y + 0.5f), e = (z > 30 ? 30 : z) * 32 * 65536;
        GPU_U  = (s32)(px * 32 * 65536 + (sen - cosen) * e);     // El mundo, en la orilla izquierda de la pantalla
        GPU_V  = (s32)(pz * 32 * 65536 + (cosen + sen) * e);
        GPU_DU = (s32)(cosen * e * (2.0f / ANCHO));            // Y lo que avanza por cada punto
        GPU_DV = (s32)(-sen * e * (2.0f / ANCHO));
        GPU_DESTINO = GPU_LUGAR(p, 0, MEDIO + y);
        GPU_TRAMO = GPU_TEXTURA(0, 32) | GPU_LUZ(z > 12 ? 1 : 7 - (s32)(z * 0.5f));
    }
}

static gpu_vertice entre(const gpu_vertice *a, const gpu_vertice *b, float k) {        // k = 0 es a; k = 1, b
    return (gpu_vertice){ a->x + k * (b->x - a->x), a->y + k * (b->y - a->y), a->z + k * (b->z - a->z),
                          a->u + k * (b->u - a->u), a->v + k * (b->v - a->v), 0 };
}

// Deja del polígono lo que cumple a x + b y + c z >= d, y devuelve cuántas esquinas le quedaron
static u32 recortar(gpu_vertice *v, u32 n, float a, float b, float c, float d) {
    gpu_vertice r[10];
    float falta[10];
    u32 m = 0, fuera = 0;
    for (u32 k = 0; k < n; k++) { falta[k] = a * v[k].x + b * v[k].y + c * v[k].z - d; fuera += falta[k] < 0; }
    if (fuera == 0) return n;
    if (fuera == n) return 0;
    for (u32 i = n - 1, j = 0; j < n; i = j++) {           // El lado que va de i a j
        if ((falta[i] < 0) != (falta[j] < 0)) r[m++] = entre(&v[i], &v[j], falta[i] / (falta[i] - falta[j]));
        if (falta[j] >= 0) r[m++] = v[j];
    }
    memcpy(v, r, m * sizeof *v);
    return m;
}

// Un polígono visto desde la cámara: se recorta, pasa a la pantalla y se pinta en triángulos
static void poligono(gpu_vertice *v, u32 n, float luz) {
    n = recortar(v, n, 0, 0, 1, CERCA);                    // Lo de atrás, y lo que se sale por cada orilla
    n = recortar(v, n, 1, 0, 1, 0);  n = recortar(v, n, 0, ANCHO, ALTO, 0);
    n = recortar(v, n, -1, 0, 1, 0); n = recortar(v, n, 0, -ANCHO, ALTO, 0);
    for (u32 k = 0; k < n; k++) {
        float f = 1 / v[k].z;
        v[k].luz = luz - v[k].z * 0.5f;                    // Lo lejano, más oscuro
        v[k].x = ANCHO / 2 + v[k].x * f * (ANCHO / 2);     // Se ven 90 grados de lado a lado
        v[k].y = MEDIO + v[k].y * f * (ANCHO / 2);
    }
    for (u32 k = 2; k < n; k++) gpu_triangulo(p, &v[0], &v[k - 1], &v[k], GPU_TEXTURA(4, 32));
}

// Una cara: sus cuatro esquinas en el mundo, en el sentido del reloj vistas de frente
static void cara(const float q[4][3], float luz) {
    gpu_vertice v[10];
    for (u32 k = 0; k < 4; k++) {                          // Del mundo a la cámara
        float x = q[k][0] - px, z = q[k][2] - pz;
        v[k].x = x * cosen - z * sen;                      // A la derecha de quien mira
        v[k].y = OJOS - q[k][1];                           // Hacia abajo
        v[k].z = x * sen + z * cosen;                      // Al frente
        v[k].u = k == 1 || k == 2 ? 32 : 0;
        v[k].v = k >= 2 ? 32 : 0;
    }
    poligono(v, 4, luz);
}

// De una caja, solo las caras que miran a la cámara y no están pegadas a otra caja igual de alta
static void caja(s32 i, s32 j) {
    char m = mapa[j][i];
    float x = i, z = j, X = x + 1, Z = z + 1, a = (m - '0') * 0.5f;
    if (pz < z && mapa[j - 1][i] < m) cara((float[4][3]){{x, a, z}, {X, a, z}, {X, 0, z}, {x, 0, z}}, 8);
    if (pz > Z && mapa[j + 1][i] < m) cara((float[4][3]){{X, a, Z}, {x, a, Z}, {x, 0, Z}, {X, 0, Z}}, 8);
    if (px < x && mapa[j][i - 1] < m) cara((float[4][3]){{x, a, Z}, {x, a, z}, {x, 0, z}, {x, 0, Z}}, 6);
    if (px > X && mapa[j][i + 1] < m) cara((float[4][3]){{X, a, z}, {X, a, Z}, {X, 0, Z}, {X, 0, z}}, 6);
    if (a < OJOS) cara((float[4][3]){{x, a, Z}, {X, a, Z}, {X, a, z}, {x, a, z}}, 9);
}

// De la más lejana a la más cercana, así que la de adelante tapa a la de atrás y no hace falta la Z
static void cajas(void) {
    s32 ci = (s32)px, cj = (s32)pz;                        // El lugar donde está la cámara
    for (s32 b = LADO; b >= 0; b--) for (s32 a = LADO; a >= 0; a--) for (u32 k = 0; k < 4; k++) {
        s32 i = k & 1 ? ci + a : ci - a, j = k & 2 ? cj + b : cj - b;
        if ((k & 1 && a == 0) || (k & 2 && b == 0)) continue;                              // Ya se dibujó
        if (i >= 0 && i < LADO && j >= 0 && j < LADO && mapa[j][i] != '.') caja(i, j);
    }
}

// Si en (x, z) cabe alguien de 0.6 de ancho
static u32 libre(float x, float z) {
    for (u32 k = 0; k < 4; k++)
        if (mapa[(s32)(z + (k & 1 ? 0.3f : -0.3f))][(s32)(x + (k & 2 ? 0.3f : -0.3f))] != '.') return 0;
    return 1;
}

int main(void) {
    u32 parte = 0, quedan[4] = {0};                        // Por cuántos cuadros sigue apretada cada flecha
    grafico_esperar();
    video_modo(1);
    preparar();
    pantalla_formato(80, 1, 1, 0);
    pantalla_lugar(0, 0);
    for (u32 cuadro = 0;; cuadro++) {
        // Leer: una flecha son ESC, [ y de A a D
        while (UART_ESTADO & 2) {
            u8 k = UART_DATO;
            if (k == 'q') return 0;
            if (parte == 2 && k >= 'A' && k <= 'D') quedan[k - 'A'] = 6;
            parte = k == 27 ? 1 : parte == 1 && k == '[' ? 2 : 0;
        }
        float paso = quedan[0] ? 0.05f : quedan[1] ? -0.05f : 0;
        float giro = quedan[2] ? 0.03f : quedan[3] ? -0.03f : 0;
        for (u32 k = 0; k < 4; k++) if (quedan[k]) quedan[k]--;

        // Mover: girar, y avanzar si se puede
        float antes = cosen, largo;
        cosen -= sen * giro; sen += antes * giro;
        largo = 1.5f - 0.5f * (cosen * cosen + sen * sen);  // Para que siga midiendo 1
        cosen *= largo; sen *= largo;
        if (libre(px + sen * paso, pz)) px += sen * paso;
        if (libre(px, pz + cosen * paso)) pz += cosen * paso;

        u32 inicio = leer_csr(mcycle);                     // Dibujar: el cielo, el piso y las cajas
        gpu_llenar(GPU_LUGAR(p, 0, 0), ANCHO, MEDIO, TONO(0, 7));
        piso();
        cajas();
        u32 nucleo = leer_csr(mcycle) - inicio;
        gpu_esperar();
        u32 total = leer_csr(mcycle) - inicio;
        grafico_ver(p, ESCALA);                            // Mostrar
        p ^= 1;
        if (cuadro % 32 == 0) { imprimir("\fnucleo "); imprimir_num(nucleo); imprimir("  gpu "); imprimir_num(total); }
    }
}
