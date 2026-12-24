// plaza: la base de un juego en 3D. Se camina con las flechas entre cajas con textura, a 1280 x 720 y 60 cuadros
// por segundo; q termina. El núcleo mueve la cámara y calcula dónde queda cada esquina; gpu pinta.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, MEDIO = ALTO / 2, DIBUJOS = 2, LADO = 12 };
#define CERCA 0.2f                                         // Lo que está más cerca no se dibuja
#define OJOS  0.8f                                         // A qué altura se mira
#define TONO(tinte, k) ((tinte) << 3 | (k))                // Un color: 32 tintes, cada uno con 8 niveles de luz; 7 es el más claro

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
static u8 t[64][64] __attribute__((aligned(4)));

static u32 ruido(u32 x, u32 y) { u32 h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static u32 mezcla(u32 a, u32 b, s32 k, s32 n) {            // El color a k de n del camino de a a b
    u32 r = 0;
    for (u32 s = 0; s < 24; s += 8) { s32 x = a >> s & 255, y = b >> s & 255; r |= (u32)(x + (y - x) * k / n) << s; }
    return r;
}
static void preparar(void) {
    // Los tintes: 0 a 3, el cielo del atardecer, de arriba a abajo; 4 a 9, madera; 10 a 14, pasto; 15 a 18, tierra
    static const u32 cielo[] = { 0x142048, 0x3C3C78, 0xA05878, 0xF09060, 0xFFD890 };
    static const struct { u32 tinte, n, de, a; } gamas[] = { { 4, 6, 0x5C3014, 0xE0A860 }, { 10, 5, 0x3C6428, 0x90B850 }, { 15, 4, 0x806040, 0xC8A878 } };
    for (u32 k = 0; k < 32; k++) GRAFICO_PALETA[k] = mezcla(cielo[k / 8], cielo[k / 8 + 1], k % 8, 8);
    for (u32 g = 0; g < 3; g++) for (u32 i = 0; i < gamas[g].n; i++) for (u32 k = 0; k < 8; k++)      // Con menos luz, hacia el morado
        GRAFICO_PALETA[TONO(gamas[g].tinte + i, k)] = mezcla(0x281C38, mezcla(gamas[g].de, gamas[g].a, i, gamas[g].n - 1), k + 1, 8);
    for (u32 l = 0; l < 8; l++) {                          // La tabla de luz: el mismo tinte, en su nivel
        for (u32 k = 0; k < 256; k++) t[k >> 6][k & 63] = (k & ~7u) | l;
        grafico_renglon(DIBUJOS, 128 + l, t[0], 256);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 128), GPU_LUCES, 256, 8);
    for (u32 y = 0; y < 64; y++) {                         // Dos texturas de 64 x 64: el piso y la madera
        for (u32 x = 0; x < 64; x++) {
            u32 r = ruido(x, y), q = ruido(x / 4, y / 4);  // Pasto con vereda de tierra en la orilla de cada lugar
            u32 orilla = x < 3 + (q & 3) || x > 60 - (q >> 2 & 3) || y < 3 + (q >> 4 & 3) || y > 60 - (q >> 6 & 3);
            t[0][x] = orilla ? TONO(15 + (r % 3 + (q >> 8 & 1)), 7) : TONO(10 + (r % 3 + (q >> 8) % 3), 7);
        }
        grafico_renglon(DIBUJOS, y, t[0], 64);
        for (u32 x = 0; x < 64; x++) {                     // Tablas de pie, con un marco y sus clavos. La veta va corrida: así no se nota que los triángulos doblan la textura
            u32 marco = y < 6 || y > 57 || x < 5 || x > 58, a = x % 16, claro = 2 + ruido(x / 16, 3) % 2 + ruido(x, 5) % 3 - (a == 15);
            if (marco) claro = y == 0 || x == 0 ? 5 : y == 5 || y == 63 || x == 63 || x == 58 ? 1 : 3 + ruido(y < 6 || y > 57 ? 0 : x, y < 6 || y > 57 ? y : 9) % 2;
            else if (a == 0 || y == 6) claro = 0;
            if ((x == 2 || x == 61) && (y == 3 || y == 60)) claro = 0;
            t[0][x] = TONO(4 + claro, 7);
        }
        grafico_renglon(DIBUJOS, 64 + y, t[0], 64);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 0), 0, 64, 128);      // La primera es la 0; la segunda, la 16
}

// El piso, renglón por renglón: en cada uno, todo está a la misma distancia
static void piso(void) {
    GPU_TAMANO = ANCHO;
    GPU_DL = 0;
    for (s32 y = OJOS * (ANCHO / 2) / (LADO * 1.42f); y < MEDIO; y++) {     // Más lejos que de esquina a esquina no hay nada
        float z = OJOS * (ANCHO / 2) / ((float)y + 0.5f), e = z * 64 * 65536;
        GPU_U  = (s32)(px * 64 * 65536 + (sen - cosen) * e);     // El mundo, en la orilla izquierda de la pantalla
        GPU_V  = (s32)(pz * 64 * 65536 + (cosen + sen) * e);
        GPU_DU = (s32)(cosen * e * (2.0f / ANCHO));            // Y lo que avanza por cada punto
        GPU_DV = (s32)(-sen * e * (2.0f / ANCHO));
        GPU_DESTINO = GPU_LUGAR(p, 0, MEDIO + y);
        GPU_TRAMO = GPU_TEXTURA(0, 64) | GPU_LUZ(z > 12 ? 1 : 7 - (s32)(z * 0.5f));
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
    for (u32 k = 2; k < n; k++) gpu_triangulo(p, &v[0], &v[k - 1], &v[k], GPU_TEXTURA(16, 64));
}

// Una cara: sus cuatro esquinas en el mundo, en el sentido del reloj vistas de frente
static void cara(const float q[4][3], float luz) {
    gpu_vertice v[10];
    for (u32 k = 0; k < 4; k++) {                          // Del mundo a la cámara
        float x = q[k][0] - px, z = q[k][2] - pz;
        v[k].x = x * cosen - z * sen;                      // A la derecha de quien mira
        v[k].y = OJOS - q[k][1];                           // Hacia abajo
        v[k].z = x * sen + z * cosen;                      // Al frente
        v[k].u = k == 1 || k == 2 ? 64 : 0;
        v[k].v = k >= 2 ? 64 : 0;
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
        for (u32 k = 0; k < 30; k++) gpu_llenar(GPU_LUGAR(p, 0, k * 12), ANCHO, 12, k);
        piso();
        cajas();
        u32 nucleo = leer_csr(mcycle) - inicio;
        gpu_esperar();
        u32 total = leer_csr(mcycle) - inicio;
        grafico_ver(p, 1);                                 // Mostrar
        p ^= 1;
        if (cuadro % 32 == 0) { imprimir("\fnucleo "); imprimir_num(nucleo); imprimir("  gpu "); imprimir_num(total); }
    }
}
