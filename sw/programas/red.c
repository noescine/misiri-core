// red: con el cable de red de la placa en el módem, pide una dirección por DHCP y contesta ping. Desde otra computadora de
// la misma red: ping y la dirección que imprime. El display cuenta los contestados; en el módem la placa se llama MISIRI.
#include "misiri.h"

int main(void) {
    for (u32 pings = 0;;) {
        if (!red_placa.direccion) {                                   // Al empezar, y si el módem se la quita
            imprimir("Buscando el enlace y una direccion...\n");
            if (!red_pedir()) { imprimir("No hay: revisa el cable. El simulador no tiene red.\n"); return 0; }
            imprimir_direccion(red_placa.direccion); imprimir(" contesta ping\n");
        }
        if (red_atender() == 1) DISPLAY = bcd(++pings);
    }
}
