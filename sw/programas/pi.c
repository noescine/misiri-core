// pi: los primeros dígitos de π con el algoritmo de la espita de Rabinowitz y Wagon.
// Solo usa enteros: cada dígito pasa por todo el arreglo con una división y un residuo.
#include "misiri.h"

enum { DIGITOS = 100, LARGO = DIGITOS * 10 / 3 + 1 };

static u32 a[LARGO];
static char pi[DIGITOS + 2];
static int puestos;

static void poner(u32 cifra, int veces) {
    while (veces--) pi[puestos++] = '0' + cifra;
}

int main(void) {
    u32 inicio = leer_csr(mcycle);
    u32 nueves = 0, previo = 0;
    for (int k = 0; k < LARGO; k++) a[k] = 2;
    for (int j = 0; j < DIGITOS; j++) {
        u32 q = 0;
        for (u32 i = LARGO; i > 0; i--) {
            u32 x = 10 * a[i - 1] + q * i;
            a[i - 1] = x % (2 * i - 1);
            q = x / (2 * i - 1);
        }
        a[0] = q % 10;
        q /= 10;
        // Un dígito sale hasta saber que el siguiente no lo hace subir: los 9 esperan
        if (q == 9) nueves++;
        else if (q == 10) { poner(previo + 1, 1); poner(0, nueves); previo = 0; nueves = 0; }
        else { poner(previo, 1); poner(9, nueves); previo = q; nueves = 0; }
    }
    poner(previo, 1);
    u32 ciclos = leer_csr(mcycle) - inicio;

    imprimir("pi = 3.");
    imprimir(pi + 2);                                    // El primero es un 0 de arranque
    imprimir("\n");
    imprimir_num(DIGITOS); imprimir(" dígitos en "); imprimir_num(ciclos); imprimir(" ciclos, ");
    imprimir_num(ciclos / 50000); imprimir(" ms a 50 MHz\n");
    const char *bien = "0314159265358979323846264338327950288419716939937510"
                       "58209749445923078164062862089986280348253421170679";
    for (int k = 0; k <= DIGITOS; k++) COMPROBAR(pi[k] == bien[k]);
    return 0;
}
