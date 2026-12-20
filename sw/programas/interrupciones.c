// interrupciones: el temporizador y las siete líneas externas, su prioridad, WFI y el tiempo
// de respuesta.
#include "misiri.h"

static volatile u32 orden[8], cuantas, momento;

// Cada línea tiene su propio manejador: mtvec[0] = 1 y una tabla de saltos
#define MANEJADOR(n)                                                                \
    __attribute__((interrupt("machine"), used)) static void linea##n(void) {        \
        momento = leer_csr(mcycle);                                                 \
        if (cuantas < 8) orden[cuantas] = n;                                        \
        cuantas++;                                                                  \
    }
MANEJADOR(1) MANEJADOR(2) MANEJADOR(3)
MANEJADOR(4) MANEJADOR(5) MANEJADOR(6) MANEJADOR(7)
__attribute__((interrupt("machine"), used)) static void linea0(void) {
    TIMER_PERIODO = 0;                                   // Un solo aviso
    if (cuantas < 8) orden[cuantas] = 0;
    cuantas++;
}
asm ("    .balign 128\n"
     "tabla:\n"
     "    .rept 16\n    j trampa_inesperada\n    .endr\n"        // Causas 0 a 15
     "    .irp n, 0, 1, 2, 3, 4, 5, 6, 7\n    j linea\\n\n    .endr\n");
extern const u32 tabla[];

// Sube una línea mientras se repite una instrucción y cuenta los ciclos hasta el manejador
#define RESPUESTA(instr) ({                                                         \
        u32 t_, r_; cuantas = 0;                                                    \
        asm volatile ("sw %2, 0(%3)\n csrr %0, mcycle\n .rept 12\n" instr "\n .endr" \
            : "=&r"(t_), "=&r"(r_) : "r"(1 << 5), "r"(&LINEAS), "r"(7), "r"(3) : "memory"); \
        COMPROBAR(cuantas == 1);                                                    \
        momento - t_; })

int main(void) {
    escribir_csr(mtvec, (u32)tabla | 1);
    escribir_csr(mie, 0xFF0000);

    // Con las interrupciones apagadas, WFI despierta y el programa sigue de largo
    LINEAS = 1 << 3;
    asm volatile ("wfi");
    COMPROBAR(leer_csr(mip) == 0x080000 && cuantas == 0);

    // Todas a la vez: se atienden una por una, de la 0 a la 7
    LINEAS = 0xFE;
    TIMER_PERIODO = 10;
    while (leer_csr(mip) != 0xFF0000) ;
    poner_csr(mstatus, 8);
    while (cuantas < 8) ;
    for (u32 k = 0; k < 8; k++) COMPROBAR(orden[k] == k);
    COMPROBAR(leer_csr(mip) == 0);                       // irq_ack bajó cada línea

    // Una línea que no está habilitada espera
    quitar_csr(mie, 1 << 18);
    LINEAS = 1 << 2 | 1 << 6;
    asm volatile ("wfi");
    COMPROBAR(cuantas == 9 && leer_csr(mip) == 1 << 18);
    poner_csr(mie, 1 << 18);
    while (cuantas < 10) ;

    // La respuesta tarda lo mismo sin importar qué se esté ejecutando
    u32 suma  = RESPUESTA("add %1, %4, %5");
    u32 carga = RESPUESTA("lw %1, 0(sp)");
    u32 cociente = RESPUESTA("div %1, %4, %5");
    u32 flotante = RESPUESTA("fmul.s %1, %4, %5");
    COMPROBAR(suma == carga && suma == cociente && suma == flotante);

    imprimir("interrupciones atendidas en orden: ");
    for (u32 k = 0; k < 8; k++) imprimir_num(k);
    imprimir("\n");
    return 0;
}
