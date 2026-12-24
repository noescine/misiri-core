// estirar: un dibujo a cualquier tamaño, con medio triángulo que tiene los dos lados derechos.
#include "misiri.h"

enum { ANCHO = 640, ALTO = 360, DIBUJOS = 2, LADO = 32 };
static u8 r[256] __attribute__((aligned(4)));

// Pinta la textura n, de LADO x LADO, en un rectángulo de cualquier tamaño: medio triángulo con los dos lados derechos
static void estirar(u32 p, s32 x, s32 y, u32 ancho, u32 alto, u32 n) {
    GPU_DESTINO = GPU_LUGAR(p, x, y);
    GPU_TAMANO  = alto << 16;                                // De un triángulo solo cuenta el alto
    GPU_XI = 0;            GPU_DXI = 0;                      // El lado izquierdo, y no se mueve al bajar
    GPU_XD = ancho << 16;  GPU_DXD = 0;                      // El derecho: el primer punto que ya no
    GPU_U  = 0;  GPU_DU  = (LADO << 16) / ancho;  GPU_DUY = 0;   // Toda la textura a lo ancho
    GPU_V  = 0;  GPU_DVY = (LADO << 16) / alto;   GPU_DV  = 0;   // Y a lo alto
    GPU_L  = 7 << 16;      GPU_DL = 0;            GPU_DLY = 0;
    GPU_TRIANGULO = GPU_TEXTURA(n, LADO) | GPU_TRANSPARENTE(0);
}

int main(void) {
    grafico_esperar();
    video_modo(1);
    static const u32 color[4] = {0x101830, 0xF0C030, 0x202020, 0xD03030};
    for (u32 k = 0; k < 4; k++) GRAFICO_PALETA[k] = color[k];
    for (u32 c = 0; c < 256; c++) r[c] = c;
    grafico_renglon(DIBUJOS, LADO, r, 256);
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, LADO), GPU_LUCES + 7 * 256, 256, 1);    // El nivel 7: cada color, igual
    for (s32 y = 0; y < LADO; y++) {                                         // Una cara
        for (s32 x = 0; x < LADO; x++) {
            s32 dx = 2 * x - 31, dy = 2 * y - 31, d = dx * dx + dy * dy;
            u32 ojo = (dx * dx - 240) * (dx * dx - 240) + (dy + 10) * (dy + 10) * 400 < 14000;
            r[x] = d > 960 ? 0 : ojo ? 2 : d > 380 && d < 560 && dy > 4 ? 3 : 1;
        }
        grafico_renglon(DIBUJOS, y, r, LADO);
    }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 0), 0, LADO, LADO);
    for (u32 t = 0; t < 160; t++) {
        u32 p = t & 1;
        gpu_llenar(GPU_LUGAR(p, 0, 0), ANCHO, ALTO, 0);
        for (u32 k = 1; k <= 4; k++)                                         // Del mismo alto, y cada una más ancha
            estirar(p, k * k * 20 + k * 30 - 20, 90, k * 40, 20 + t, 0);
        gpu_esperar();
        grafico_ver(p, 2);
    }
    return 0;
}
