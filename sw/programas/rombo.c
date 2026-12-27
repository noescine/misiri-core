// rombo: qué queda en los registros. Tras medio triángulo, la otra mitad sigue donde quedó: entre las dos solo cambian los lados.
#include "misiri.h"
enum { P = 2 };
int main(void) {
    video_modo(1); grafico_ver(P, 4);
    GRAFICO_PALETA[3] = 0x182848; GRAFICO_PALETA[0xE0] = 0xE03030;
    static u8 r[256] __attribute__((aligned(4)));
    for (u32 c = 0; c < 256; c++) r[c] = c;
    for (u32 l = 0; l < 8; l++) grafico_renglon(3, l, r, 256);
    gpu_cargar(GPU_LUGAR(3, 0, 0), GPU_LUCES, 256, 8);
    for (u32 c = 0; c < 256; c++) r[c] = 0xE0;
    for (u32 l = 0; l < 16; l++) grafico_renglon(3, 16 + l, r, 16);
    gpu_cargar(GPU_LUGAR(3, 0, 16), 0, 16, 16);
    gpu_llenar(GPU_LUGAR(P, 0, 0), 320, 180, 3);
    // Un rombo: la primera mitad abre y la segunda cierra
    GPU_XI = 100 << 16; GPU_DXI = (u32)-(1 << 16); GPU_XD = 100 << 16; GPU_DXD = 1 << 16;
    GPU_DESTINO = GPU_LUGAR(P, 60, 10); GPU_TAMANO = 60 << 16; GPU_TRIANGULO = GPU_TEXTURA(0, 16);
    GPU_DESTINO = GPU_LUGAR(P, 60, 70); GPU_DXI = 1 << 16; GPU_DXD = (u32)-(1 << 16); GPU_TRIANGULO = GPU_TEXTURA(0, 16);
    gpu_esperar();
    return 0;
}
