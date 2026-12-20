// temporizador: una tarea periódica que empieza siempre en su ciclo exacto.
#include "misiri.h"

static volatile u32 veces, peor, mejor = -1, anterior;

static void __attribute__((interrupt("machine"), aligned(4))) aviso(void) {
    u32 ahora = leer_csr(mcycle);
    u32 separacion = ahora - anterior;
    anterior = ahora;
    if (veces++ == 0) return;                            // El primero no tiene con quién compararse
    if (separacion > peor)  peor  = separacion;
    if (separacion < mejor) mejor = separacion;
}

int main(void) {
    escribir_csr(mtvec, (u32)aviso);
    escribir_csr(mie, 1 << 16);                          // Línea 0
    poner_csr(mstatus, 8);
    TIMER_PERIODO = 1000;

    // Mientras, el programa trabaja: divisiones, punto flotante y memoria
    volatile u32 basura = 12345;
    float suma = 0;
    while (veces < 20) {
        basura = basura * 1103515245 + 12345;
        suma += (float)(basura % 1000) / 7.0f;
    }
    TIMER_PERIODO = 0;
    COMPROBAR(suma > 0);
    COMPROBAR(mejor == 1000 && peor == 1000);            // Ni un ciclo de diferencia
    COMPROBAR(TIMER_CUENTA == 0 && leer_csr(mip) == 0);

    imprimir("avisos: "); imprimir_num(veces);
    imprimir(", separados entre "); imprimir_num(mejor);
    imprimir(" y "); imprimir_num(peor); imprimir(" ciclos\n");
    return 0;
}
