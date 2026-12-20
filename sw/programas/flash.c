// flash: borra, graba y lee una memoria W25Q, y corre código desde ella.
#include "misiri.h"

static volatile u32 causa;
static void __attribute__((interrupt("machine"), aligned(4))) atender(void) {
    causa = leer_csr(mcause);
    escribir_csr(mepc, leer_csr(mepc) + 4);
}

// Suma de 1 a n. Se copia a la flash, así que no usa ninguna dirección fija
extern const u32 sumar[], sumar_fin[];
asm ("    .balign 4\nsumar:\n"
     "    li   a1, 0\n"
     "1:  add  a1, a1, a0\n"
     "    addi a0, a0, -1\n"
     "    bnez a0, 1b\n"
     "    mv   a0, a1\n"
     "    ret\nsumar_fin:\n");

int main(void) {
    COMPROBAR(flash_identificar() == 0xEF4018);

    // Un sector recién borrado son puros unos
    flash_borrar(0x1000);
    for (u32 k = 0; k < 4; k++) COMPROBAR(FLASH[0x1000 / 4 + 341 * k] == 0xFFFFFFFF);

    // Grabar 64 bytes y leerlos con un lw normal, y también de a un byte
    u32 datos[16];
    for (u32 k = 0; k < 16; k++) datos[k] = 0x01234567 * (k + 1);
    flash_grabar(0x1040, datos, sizeof datos);
    for (u32 k = 0; k < 16; k++) COMPROBAR(FLASH[0x1040 / 4 + k] == datos[k]);
    const volatile u8 *bytes = (const volatile u8 *)FLASH + 0x1040;
    for (u32 k = 0; k < 8; k++) COMPROBAR(bytes[k] == ((u8 *)datos)[k]);
    COMPROBAR(FLASH[0x103C / 4] == 0xFFFFFFFF && FLASH[0x1080 / 4] == 0xFFFFFFFF);

    // Cada lectura tarda siempre lo mismo
    u32 primero = 0;
    for (u32 k = 0; k < 4; k++) {
        u32 t0, t1, r;
        asm volatile ("csrr %0, mcycle\n lw %2, 0(%3)\n csrr %1, mcycle"
            : "=&r"(t0), "=&r"(t1), "=&r"(r) : "r"(FLASH + 1000 * k));
        if (k == 0) primero = t1 - t0 - 1;
        COMPROBAR(t1 - t0 - 1 == primero);
    }
    imprimir("leer una palabra: "); imprimir_num(primero); imprimir(" ciclos\n");

    // Correr desde la flash
    flash_borrar(0x2000);
    flash_grabar(0x2000, sumar, (u32)sumar_fin - (u32)sumar);
    u32 (*en_flash)(u32) = (u32 (*)(u32))((u32)FLASH + 0x2000);
    u32 antes = leer_csr(mcycle);
    u32 suma = en_flash(10);
    u32 ciclos = leer_csr(mcycle) - antes;
    COMPROBAR(suma == 55);
    imprimir("sumar de 1 a 10 desde la flash: "); imprimir_num(ciclos); imprimir(" ciclos\n");

    // Con el chip seleccionado no se puede leer como memoria: es un error, no un dato falso
    escribir_csr(mtvec, (u32)atender);
    SPI_SELECCION = 1;
    (void)FLASH[0];
    SPI_SELECCION = 0;
    COMPROBAR(causa == 5);
    return 0;
}
