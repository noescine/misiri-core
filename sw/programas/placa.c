// placa: la primera prueba en la AX7035B. No termina nunca; se ve en los cuatro LEDs.
// Si la flash contesta, cuentan en binario dos veces por segundo; si no, prenden los de las orillas.
#include "misiri.h"

static void esperar(u32 ciclos) {
    u32 t = leer_csr(mcycle);
    while (leer_csr(mcycle) - t < ciclos) {}
}

int main(void) {
    u32 id = flash_identificar();
    if (id != 0x20BA18 && id != 0xEF4018) {
        LEDS = 0x9;
        for (;;) {}
    }
    for (u32 n = 1;; n++) {
        LEDS = n;
        esperar(25000000);                 // Medio segundo a 50 MHz
    }
}
