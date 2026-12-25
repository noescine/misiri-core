// cuadro: lo que cuesta un cuadro de un juego: el fondo completo, 150 personajes de 32 x 32 y un letrero de 40 letras.
// A 60 cuadros por segundo hay 1,000,421 ciclos para el núcleo y otros tantos para la GPU.
#include "misiri.h"
int main(void) {
    video_modo(1); grafico_ver(0, 1);
    for (u32 v = 0; v < 2; v++) {
        gpu_esperar();
        u32 t = leer_csr(mcycle);
        gpu_copiar(GPU_LUGAR(3, 0, 0), GPU_LUGAR(1, 0, 0), 1280, 720, 0);
        for (u32 k = 0; k < 150; k++)
            gpu_copiar(GPU_LUGAR(2, (k & 7) * 32, 0), GPU_LUGAR(1, k * 8, k * 4), 32, 32, GPU_TRANSPARENTE(0));
        for (u32 k = 0; k < 40; k++)
            gpu_copiar(GPU_LUGAR(2, k * 8, 64), GPU_LUGAR(1, 16 + k * 24, 16), 5, 8, GPU_TRANSPARENTE(0) | GPU_ESCALA(4));
        u32 nucleo = leer_csr(mcycle) - t;
        gpu_esperar();
        u32 todo = leer_csr(mcycle) - t;
        imprimir("mandarlo: "); imprimir_num(nucleo); imprimir(", pintarlo: "); imprimir_num(todo); imprimir("\n");
    }
    return 0;
}
