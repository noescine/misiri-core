// cola: la GPU trabaja sola. Cuánto tarda pedirle algo, cuánto hacerlo, y qué pasa cuando la cola se llena.
#include "misiri.h"

enum { ANCHO = 640, ALTO = 360, IMAGEN = 2 };

int main(void) {
    grafico_esperar();
    u32 t[4];
    t[0] = leer_csr(mcycle);
    gpu_llenar(GPU_LUGAR(IMAGEN, 0, 0), ANCHO, ALTO, 1);            // 230,400 puntos
    t[1] = leer_csr(mcycle);
    u32 libres = GPU_ESTADO >> 8 & 127, cuentas = 0;
    while (GPU_ESTADO & 1) cuentas++;                               // Aquí iría algo útil
    t[2] = leer_csr(mcycle);
    for (u32 k = 0; k < 100; k++) gpu_llenar(GPU_LUGAR(IMAGEN, 0, 0), ANCHO, 1, k);
    t[3] = leer_csr(mcycle);
    imprimir("pedir un cuadro    "); imprimir_num(t[1] - t[0]); imprimir(" ciclos del nucleo\n");
    imprimir("lugares libres     "); imprimir_num(libres); imprimir(" de 64\n");
    imprimir("la GPU lo termino  "); imprimir_num(t[2] - t[0]); imprimir(" ciclos despues\n");
    imprimir("pedir 100 renglones "); imprimir_num(t[3] - t[2]); imprimir(" ciclos: con la cola llena, espera\n");
    return 0;
}
