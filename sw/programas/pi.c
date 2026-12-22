// pi: los dígitos de π que pidas, con el algoritmo de la espita de Rabinowitz y Wagon.
// Solo usa enteros: cada dígito recorre todo el arreglo con una división y un residuo, así que
// el tiempo crece con el cuadrado de los dígitos: el triple de dígitos tarda unas nueve veces más.
// En la placa, el display cuenta en decimal los dígitos que van saliendo.
#include "misiri.h"

enum { MAXIMO = 5000, EXTRA = 10, LARGO = (MAXIMO + EXTRA) * 10 / 3 + 1, POR_DEFECTO = 1000 };

static u16 a[LARGO];                                     // Cada a[i] es menor que 2i + 1: cabe en 16 bits
static const char *bien = "31415926535897932384626433832795028841971693993751"
                          "05820974944592307816406286208998628034825342117067";
static u32 pedidos, salidos;

// Los dígitos salen conforme se confirman; el 3 va seguido del punto
static void sacar(u32 cifra, u32 veces) {
    while (veces-- && salidos < pedidos) {
        COMPROBAR(salidos >= 100 || cifra == (u32)(bien[salidos] - '0'));
        imprimir_car('0' + cifra);
        salidos++;
        DISPLAY = bcd(salidos);                          // En la placa, cuántos van
        if (salidos == 1) imprimir_car('.');
        else if ((salidos - 1) % 50 == 0) imprimir("\n  ");
    }
}

static u32 leer_num(void) {
    u32 n = 0;
    for (char c; (c = leer_car()) != '\n';)
        if (c >= '0' && c <= '9' && n < 100000) n = n * 10 + c - '0';
    return n;
}

int main(void) {
    imprimir("Cuantos digitos de pi? (1 a 5000; Enter = 1000) ");
    pedidos = leer_num();
    if (pedidos == 0) pedidos = POR_DEFECTO;
    if (pedidos > MAXIMO) pedidos = MAXIMO;
    imprimir_num(pedidos); imprimir("\n\n");

    // Unos dígitos de más: los últimos que se calculan pueden cambiar por un acarreo
    u32 largo = (pedidos + EXTRA) * 10 / 3 + 1, nueves = 0, previo = 0;
    u32 inicio = leer_csr(mcycle);
    for (u32 i = 0; i < largo; i++) a[i] = 2;
    for (int primero = 1; salidos < pedidos; primero = 0) {
        u32 q = 0;
        for (u32 i = largo; i > 0; i--) {
            u32 x = 10 * a[i - 1] + q * i;
            a[i - 1] = x % (2 * i - 1);
            q = x / (2 * i - 1);
        }
        a[0] = q % 10;
        q /= 10;
        // Un dígito espera hasta saber que el siguiente no lo hace subir; los 9 esperan juntos
        if (q == 9) nueves++;
        else if (q == 10) { sacar(previo + 1, 1); sacar(0, nueves); previo = 0; nueves = 0; }
        else { if (!primero) sacar(previo, 1); sacar(9, nueves); previo = q; nueves = 0; }
    }
    u32 ciclos = leer_csr(mcycle) - inicio;

    imprimir("\n\n"); imprimir_num(pedidos); imprimir(" digitos en "); imprimir_num(ciclos);
    imprimir(" ciclos: "); imprimir_tiempo(ciclos); imprimir(" a "); imprimir_num(FRECUENCIA / 1000000); imprimir(" MHz\n");
    return 0;
}
