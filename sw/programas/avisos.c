// avisos: dos interrupciones a la vez, la del temporizador y la de la GPU cuando termina. Mientras, el núcleo duerme.
#include "misiri.h"

static volatile u32 milis, dibujos;

static void __attribute__((interrupt("machine"), aligned(4))) atender(void) {
    u32 causa = leer_csr(mcause);
    if (causa == 0x80000010) milis++;              // Línea 0: el temporizador
    else if (causa == 0x80000011) dibujos++;       // Línea 1: la GPU terminó lo que iba antes de GPU_AVISO
    else fin(causa);                               // Un error del programa: que no pase en silencio
}

int main(void) {
    escribir_csr(mtvec, (u32)atender);
    escribir_csr(mie, 1 << 16 | 1 << 17);          // Aceptar las líneas 0 y 1
    poner_csr(mstatus, 1 << 3);                    // Permitir interrupciones
    TIMER_PERIODO = FRECUENCIA / 1000;             // Un aviso cada milisegundo
    for (u32 k = 0; k < 40; k++) {
        gpu_llenar(GPU_LUGAR(2, 0, 0), 1280, 720, k);
        GPU_AVISO = 0;
    }
    while (dibujos < 40) asm volatile ("wfi");     // Dormir: despierta con cualquiera de las dos
    TIMER_PERIODO = 0;
    imprimir_num(dibujos); imprimir(" rectangulos en "); imprimir_num(milis); imprimir(" ms\n");
    COMPROBAR(dibujos == 40 && milis > 20);
    return 0;
}
