// costos: lo que tarda cada orden de la GPU, en ciclos de 60 MHz, con HDMI1 mostrando una imagen a 1280 x 720 y 60 Hz.
// Lo compara con lo que se midió en la placa: si algo se sale más de 12 %, lo marca y termina con error.
#include "misiri.h"
#define M(p) GPU_LUGAR(p, 0, 0)
static u32 malos;
static void mide(const char *que, u32 t, u32 n, u32 puntos, u32 debe) {
    u32 c = (t + n / 2) / n, k = (u32)((float)t * 1000.0f / (float)n / (float)puntos);
    imprimir(que); imprimir(": "); imprimir_num(c); imprimir("  ("); imprimir_num(k / 1000); imprimir(".");
    if (k % 1000 < 100) imprimir("0");
    if (k % 1000 < 10) imprimir("0");
    imprimir_num(k % 1000); imprimir(" por punto)");
    if (c * 100 > debe * 112 || c * 112 < debe * 100) { malos++; imprimir("  <- esperaba "); imprimir_num(debe); }
    imprimir("\n");
}
#define MIDE(que, n, puntos, debe, orden) do { gpu_esperar(); u32 t = leer_csr(mcycle); for (u32 k = 0; k < (n); k++) { orden; } gpu_esperar(); mide(que, leer_csr(mcycle) - t, n, puntos, debe); } while (0)
static void tri(float w, float h, u32 op) {
    gpu_vertice a = {0, 0, 100, 0, 0, 3}, b = {w, 0, 100, 63, 0, 3}, c = {0, h, 100, 0, 63, 3};
    gpu_triangulo(2, &a, &b, &c, op);
}
static void cuadro(u32 w, u32 h, u32 op) {   // Medio triángulo de w x h: todos los renglones iguales
    GPU_DESTINO = GPU_LUGAR(2, 0, 0); GPU_TAMANO = h << 16; GPU_XI = 0; GPU_DXI = 0; GPU_XD = w << 16; GPU_DXD = 0;
    GPU_Z = 100 << 16; GPU_DZ = 0; GPU_DZY = 0; GPU_TRIANGULO = op;
}
int main(void) {
    video_modo(1); grafico_ver(0, 1);
    imprimir("\fcostos\n");
    gpu_llenar(M(0), 1280, 720, 1); gpu_llenar(M(1), 1280, 720, 5); gpu_esperar();
    GPU_IMAGEN_Z = 3;
    MIDE("llenar 320x180", 8, 57600, 2825, gpu_llenar(M(2), 320, 180, 7));
    MIDE("llenar 640x360", 8, 230400, 10600, gpu_llenar(M(2), 640, 360, 7));
    MIDE("llenar 1280x720", 8, 921600, 41009, gpu_llenar(M(2), 1280, 720, 7));
    MIDE("copiar 320x180", 8, 57600, 40722, gpu_copiar(M(1), M(2), 320, 180, 0));
    MIDE("copiar 640x360", 8, 230400, 156960, gpu_copiar(M(1), M(2), 640, 360, 0));
    MIDE("copiar 1280x720", 8, 921600, 616798, gpu_copiar(M(1), M(2), 1280, 720, 0));
    MIDE("copiar 320x180 a escala 2", 8, 230400, 152046, gpu_copiar(M(1), M(2), 320, 180, GPU_ESCALA(2)));
    MIDE("copiar 640x360 a escala 2", 8, 921600, 597289, gpu_copiar(M(1), M(2), 640, 360, GPU_ESCALA(2)));
    MIDE("copiar 8x8", 64, 64, 182, gpu_copiar(M(1), M(2) + 16 * k, 8, 8, 0));
    MIDE("copiar 16x16", 64, 256, 436, gpu_copiar(M(1), M(2) + 16 * k, 16, 16, 0));
    MIDE("copiar 32x32", 64, 1024, 1206, gpu_copiar(M(1), M(2) + 16 * k, 32, 32, 0));
    MIDE("copiar 64x64", 64, 4096, 3713, gpu_copiar(M(1), M(2) + 16 * k, 64, 64, 0));
    MIDE("copiar 64x64 en espejo", 64, 4096, 3712, gpu_copiar(M(1), M(2) + 16 * k, 64, 64, GPU_ESPEJO_X | GPU_TRANSPARENTE(0)));
    MIDE("copiar 8x8 a escala 2", 64, 256, 306, gpu_copiar(M(1), M(2) + 16 * k, 8, 8, GPU_ESCALA(2)));
    MIDE("copiar 16x16 a escala 2", 64, 1024, 928, gpu_copiar(M(1), M(2) + 16 * k, 16, 16, GPU_ESCALA(2)));
    MIDE("copiar 5x8 a escala 4", 64, 640, 560, gpu_copiar(M(1), M(2) + 16 * k, 5, 8, GPU_ESCALA(4)));
    MIDE("cargar 64x64", 64, 4096, 3712, gpu_cargar(M(1), 0, 64, 64));
    MIDE("cargar 128x64", 64, 8192, 6315, gpu_cargar(M(1), 0, 128, 64));
    MIDE("tramo de 640 a la derecha", 64, 640, 405, GPU_DESTINO = M(2); GPU_TAMANO = 640; GPU_TRAMO = GPU_TEXTURA(0, 64));
    MIDE("tramo de 360 hacia abajo", 64, 360, 671, GPU_DESTINO = M(2); GPU_TAMANO = 360; GPU_TRAMO = GPU_TEXTURA(0, 64) | GPU_ABAJO);
    MIDE("triangulo de 20,000", 32, 20000, 13538, tri(200, 200, GPU_TEXTURA(0, 64)));
    gpu_llenar(M(3), 2048, 720, 255);
    MIDE("el mismo con Z, pintado", 1, 20000, 21910, tri(200, 200, GPU_TEXTURA(0, 64) | GPU_CON_Z));
    MIDE("el mismo con Z, tapado", 32, 20000, 17154, tri(200, 200, GPU_TEXTURA(0, 64) | GPU_CON_Z));
    static const u16 W[] = {8, 24, 64, 200, 500, 1000};
    static const u32 SIN[] = {731, 1343, 2909, 8279, 20126, 39881}, PINTADO[] = {1439, 2309, 4286, 13691, 33974, 67679}, TAPADO[] = {1442, 2093, 3917, 9881, 23270, 45239};
    for (u32 i = 0; i < 6; i++) {
        imprimir_num(W[i]); imprimir(" de ancho, 64 renglones\n");
        MIDE("  sin Z", 1, W[i] * 64u, SIN[i], cuadro(W[i], 64, GPU_TEXTURA(0, 64)));
        gpu_llenar(M(3), 2048, 720, 255);
        MIDE("  con Z, pintado", 1, W[i] * 64u, PINTADO[i], cuadro(W[i], 64, GPU_TEXTURA(0, 64) | GPU_CON_Z));
        MIDE("  con Z, tapado", 1, W[i] * 64u, TAPADO[i], cuadro(W[i], 64, GPU_TEXTURA(0, 64) | GPU_CON_Z));
    }
    MIDE("borrar la Z de 640x360", 8, 230400, 20506, gpu_llenar(M(3), 1280, 360, 255));
    MIDE("borrar la Z de 1024x720", 8, 737280, 64965, gpu_llenar(M(3), 2048, 720, 255));
    imprimir(malos ? "Hay tiempos que no cuadran\n" : "todo como debe\n");
    return malos != 0;
}
