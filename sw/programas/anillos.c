// anillos: dos anillos enlazados que giran, en 3D, a 640 x 360 puntos de 2 x 2 pixeles y 60 cuadros por
// segundo. El núcleo gira y proyecta los vértices y prepara los triángulos; gpu los pinta con textura y
// luz, y con la Z decide qué anillo pasa por delante en cada punto. Al final dice cuánto tardó cada parte.
#include "misiri.h"

enum { ANCHO = 640, ALTO = 360, ESCALA = 2, CUADROS = 600, DIBUJOS = 2, FONDO_Z = 3,   // Las imágenes 0 y 1 son las que se ven
       VUELTA = 32, TUBO = 12, TRIANGULOS = 2 * 2 * VUELTA * TUBO,
       X0 = ANCHO / 2 - 176, LADO_X = 352 };                        // Los anillos nunca salen de estas columnas
#define TONO(tinte, k) ((tinte) << 3 | (k))                         // Un color: 8 tonos de cada tinte, 7 el más claro

static struct { float x, y, z, nx, ny, nz; } forma[2][VUELTA + 1][TUBO + 1];
static gpu_vertice visto[VUELTA + 1][TUBO + 1];
static u8 t[32][64] __attribute__((aligned(4)));

static void preparar(void) {
    static const u32 tintes[] = {0x000000, 0xFF9030, 0xFFF0A0, 0x3090FF, 0xB0F0FF};
    for (u32 c = 0; c < sizeof tintes / 4; c++) for (u32 k = 0; k < 8; k++) {
        u32 v = tintes[c];
        GRAFICO_PALETA[TONO(c, k)] = (v >> 16) * (k + 1) / 8 << 16 | (v >> 8 & 255) * (k + 1) / 8 << 8 | (v & 255) * (k + 1) / 8;
    }
    GRAFICO_PALETA[0] = 0x080C18;                                   // El fondo
    // La tabla de luz: cada nivel quita un tono
    for (u32 l = 0; l < 8; l++) {
        for (u32 c = 0; c < 256; c++) t[c >> 6][c & 63] = (c & 7) > l ? c - l : c & ~7u;
        grafico_renglon(DIBUJOS, 32 + l, t[0], 256);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 32), GPU_LUCES, 256, 8);
    // Dos texturas de 32 x 32: cuadros con una orilla clara
    for (u32 y = 0; y < 32; y++) {
        for (u32 x = 0; x < 64; x++) t[y][x] = TONO((x & 32 ? 3 : 1) + ((x ^ y) >> 3 & 1), (x & 7) == 0 || (y & 7) == 0 ? 5 : 7);
        grafico_renglon(DIBUJOS, y, t[y], 64);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 0), 0, 32, 32);
    gpu_cargar(GPU_LUGAR(DIBUJOS, 32, 0), 1024, 32, 32);

    // Los anillos: el primero en el plano xy y el segundo en el xz, cada uno pasa por el centro del otro
    float c = 1, s = 0;
    for (u32 i = 0; i <= VUELTA; i++) {
        float ct = 1, st = 0;
        for (u32 j = 0; j <= TUBO; j++) {
            float r = 1.0f + 0.3f * ct, x = r * c, y = r * s, z = 0.3f * st;
            forma[0][i][j].x = x - 0.5f; forma[0][i][j].y = y; forma[0][i][j].z = z;
            forma[0][i][j].nx = ct * c;  forma[0][i][j].ny = ct * s; forma[0][i][j].nz = st;
            forma[1][i][j].x = x + 0.5f; forma[1][i][j].y = -z; forma[1][i][j].z = y;
            forma[1][i][j].nx = ct * c;  forma[1][i][j].ny = -st; forma[1][i][j].nz = ct * s;
            float n = ct * 0.8660254f - st * 0.5f; st = st * 0.8660254f + ct * 0.5f; ct = n;            // 360 / TUBO grados
        }
        float n = c * 0.98078528f - s * 0.19509032f; s = s * 0.98078528f + c * 0.19509032f; c = n;     // 360 / VUELTA
    }
}

static void dibujar(u32 p, const float m[3][3]) {
    gpu_llenar(GPU_LUGAR(p, X0, 0), LADO_X, ALTO, 0);
    gpu_llenar(GPU_LUGAR(FONDO_Z, 2 * X0, 0), 2 * LADO_X, ALTO, 255);   // La Z más lejana, en 2 bytes por punto
    GPU_IMAGEN_Z = FONDO_Z;
    for (u32 k = 0; k < 2; k++) {
        for (u32 i = 0; i <= VUELTA; i++) for (u32 j = 0; j <= TUBO; j++) {
            float x = forma[k][i][j].x, y = forma[k][i][j].y, z = forma[k][i][j].z;
            float f = 1.0f / (m[2][0] * x + m[2][1] * y + m[2][2] * z + 4.0f);
            gpu_vertice *v = &visto[i][j];
            v->x = ANCHO / 2 + (m[0][0] * x + m[0][1] * y + m[0][2] * z) * f * 330.0f;
            v->y = ALTO / 2  + (m[1][0] * x + m[1][1] * y + m[1][2] * z) * f * 330.0f;
            v->z = (0.47f - f) * 100000.0f;                         // 1 / z sí es lineal en la pantalla
            v->u = i * 4.0f; v->v = j * (32.0f / TUBO);
            // La luz viene de arriba, de la izquierda y del que mira
            float nx = forma[k][i][j].nx, ny = forma[k][i][j].ny, nz = forma[k][i][j].nz;
            v->luz = 3.5f + 2.2f * ((m[0][0] + m[1][0] + m[2][0]) * nx + (m[0][1] + m[1][1] + m[2][1]) * ny + (m[0][2] + m[1][2] + m[2][2]) * nz);
        }
        for (u32 i = 0; i < VUELTA; i++) for (u32 j = 0; j < TUBO; j++) {
            const gpu_vertice *a = &visto[i][j], *b = &visto[i + 1][j], *c = &visto[i + 1][j + 1], *d = &visto[i][j + 1];
            gpu_triangulo(p, a, c, b, GPU_CON_Z | GPU_TEXTURA(4 * k, 32));
            gpu_triangulo(p, a, d, c, GPU_CON_Z | GPU_TEXTURA(4 * k, 32));
        }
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
    gpu_llenar(GPU_LUGAR(0, 0, 0), ANCHO, ALTO, 0);
    gpu_llenar(GPU_LUGAR(1, 0, 0), ANCHO, ALTO, 0);
    preparar();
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
        grafico_ver(n & 1, ESCALA);
        if (n == 1) inicio = leer_csr(mcycle);
    }
    u32 decimas = FRECUENCIA * 10u / ((leer_csr(mcycle) - inicio) / (CUADROS - 2));
    imprimir("anillos: "); imprimir_num(TRIANGULOS); imprimir(" triangulos con Z a ");
    imprimir_num(decimas / 10); imprimir_car('.'); imprimir_car('0' + decimas % 10); imprimir(" cuadros por segundo\n");
    imprimir("Un cuadro: el nucleo termina de mandarlo a los "); imprimir_tiempo(nucleo / CUADROS);
    imprimir("\ny gpu de pintarlo a los "); imprimir_tiempo(total / CUADROS); imprimir("; el peor, "); imprimir_tiempo(peor); imprimir_car('\n');
    return 0;
}
