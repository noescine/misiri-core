// placa: la primera prueba en la AX7035B. No termina nunca; se ve en el display, los LEDs y la UART.
// El display muestra lo que contestó la flash al identificarse (20bA18 en la placa), y la UART lo
// escribe. Si es una flash conocida, los LEDs cuentan en binario dos veces por segundo y lo que
// llega por la UART regresa igual; si no, prenden los LEDs de las orillas.
#include "misiri.h"

int main(void) {
    u32 id = flash_identificar();
    DISPLAY = id;
    if (id != 0x20BA18 && id != 0xEF4018) {
        LEDS = 0x9;
        imprimir("MISIRI: la flash no contesta\r\n");
        for (;;) {}
    }
    LEDS = 1;
    imprimir("MISIRI ");
    imprimir_hex(id);
    imprimir("\r\n");
    u32 t = leer_csr(mcycle);
    for (u32 n = 2;;) {
        if (leer_csr(mcycle) - t >= 25000000) {        // Medio segundo a 50 MHz
            t += 25000000;
            LEDS = n++;
        }
        if (UART_ESTADO & 2) imprimir_car(UART_DATO);
    }
}
