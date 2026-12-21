// placa: la primera prueba en la AX7035B. No termina nunca; se ve en el display, los LEDs y la UART.
// El display muestra lo que contestó la flash externa al identificarse (EF4017 una W25Q64, FFFFFF
// si no hay), y la UART lo escribe. Los LEDs cuentan en binario dos veces por segundo y lo que llega
// por la UART regresa igual.
#include "misiri.h"

int main(void) {
    u32 id = flash_identificar();
    DISPLAY = id;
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
