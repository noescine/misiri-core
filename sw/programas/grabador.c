// grabador: guarda un programa en la flash de J10, para que la placa encienda con él. Lo carga la aplicación (Placa >
// Guardar el programa en la flash de J10) y le manda la trama que busca rtl/peripherals/arranque.v: marca, número de
// palabras, palabras y suma. Cada número llega en ocho letras hexadecimales y no en sus cuatro bytes: el cargador siempre
// está oyendo, y la marca tal cual le diría que empieza otra carga.
#include "misiri.h"

static u32 trama[3 + 8192];

static u32 numero(void) {                                // Los espacios y los renglones no cuentan
    u32 n = 0;
    for (u32 k = 0; k < 8; ) {
        char c = leer_car();
        if (c > ' ') { n = n << 4 | (u32)(c <= '9' ? c - '0' : c - 'a' + 10); k++; }
    }
    return n;
}

int main(void) {
    u32 id = flash_identificar(), suma = 0;
    imprimir("flash "); imprimir_hex(id); imprimir("\n");
    if (id == 0 || id == 0xFFFFFF) return 1;             // No hay nadie en J10

    // Primero llega todo a dmem y se revisa: si el cable se cortó, la flash queda como estaba
    trama[0] = numero();
    u32 n = trama[1] = numero();
    if (trama[0] == 0x3CC35AA5 && n - 1 < 8192) {
        for (u32 k = 0; k < n; k++) suma += trama[2 + k] = numero();
        trama[2 + n] = numero();
    }
    if (trama[0] != 0x3CC35AA5 || n - 1 >= 8192 || trama[2 + n] != suma) { imprimir("llegaron mal los datos\n"); return 2; }

    flash_libre = 0;                                     // Es justo la parte que los demás programas no pueden tocar
    n = 4 * (n + 3);
    for (u32 d = 0; d < n; d += 4096) flash_borrar(d);
    flash_grabar(0, trama, n);
    for (u32 k = 0; k < n / 4; k++) if (FLASH[k] != trama[k]) { imprimir("la flash no guarda lo que se le graba\n"); return 3; }
    imprimir("guardado\n");
    return 0;
}
