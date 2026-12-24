// temperatura: lee por I2C el sensor LM75 de la placa y escribe y lee la EEPROM 24LC04, que guarda 512 bytes aunque
// se apague. Lo que había en la EEPROM queda como estaba.
#include "misiri.h"

enum { SENSOR = 0x48, EEPROM = 0x51, LUGAR = 0xF0 };             // La última página de 16 bytes

static void guardar(const u8 *datos) {
    u8 pagina[17] = { LUGAR };
    memcpy(pagina + 1, datos, 16);
    COMPROBAR(i2c(EEPROM, pagina, 17, 0, 0));
    u32 t = leer_csr(mcycle);                                    // Mientras graba, hasta 5 ms, no contesta
    while (!i2c(EEPROM, 0, 0, 0, 0)) COMPROBAR(leer_csr(mcycle) - t < FRECUENCIA / 50);
}

int main(void) {
    u8 lugar = 0, t[2], antes[16], nuevo[16], leido[16];
    i2c_abrir(1);
    COMPROBAR(i2c(SENSOR, &lugar, 1, t, 2));
    s32 decimos = (s16)(t[0] << 8 | t[1]) >> 7;                  // En medios grados
    decimos *= 5;
    imprimir("Temperatura: "); if (decimos < 0) { imprimir_car('-'); decimos = -decimos; }
    imprimir_num(decimos / 10); imprimir_car('.'); imprimir_num(decimos % 10); imprimir(" C\n");

    lugar = LUGAR;
    for (u32 vez = 0; vez < 2; vez++) {
        i2c_abrir(vez ? I2C_RAPIDO : 0);
        COMPROBAR(i2c(EEPROM, &lugar, 1, antes, 16));
        for (u32 k = 0; k < 16; k++) nuevo[k] = ~antes[k] + vez;
        guardar(nuevo);
        u32 c = leer_csr(mcycle);
        COMPROBAR(i2c(EEPROM, &lugar, 1, leido, 16));
        c = leer_csr(mcycle) - c;
        guardar(antes);
        COMPROBAR(memcmp(leido, nuevo, 16) == 0);
        COMPROBAR(i2c(EEPROM, &lugar, 1, leido, 16) && memcmp(leido, antes, 16) == 0);
        imprimir("EEPROM a "); imprimir_num(vez ? 375 : 100); imprimir(" kHz: 16 bytes escritos y leidos, en "); imprimir_tiempo(c); imprimir(" la lectura\n");
    }
    COMPROBAR(!i2c(0x23, 0, 0, 0, 0));                           // Aquí no hay nadie
    return 0;
}
