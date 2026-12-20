// mandelbrot: dibuja el conjunto de Mandelbrot en la consola.
#include "misiri.h"

enum { FILAS = 13, COLUMNAS = 40, MAXIMO = 9 };

int main(void) {
    static char dibujo[FILAS][COLUMNAS + 2];
    for (int fila = 0; fila < FILAS; fila++) {
        float ci = (FILAS / 2 - fila) * 0.2f;
        for (int col = 0; col < COLUMNAS; col++) {
            float cr = -2.2f + col * 0.075f, zr = 0, zi = 0;
            int n = 0;
            while (n < MAXIMO && zr * zr + zi * zi < 4) {
                float t = zr * zr - zi * zi + cr;
                zi = 2 * zr * zi + ci;
                zr = t;
                n++;
            }
            dibujo[fila][col] = " .:-=+*o#@"[n];
        }
        dibujo[fila][COLUMNAS] = '\n';
        imprimir(dibujo[fila]);
    }
    // La mitad de abajo es el reflejo de la de arriba
    for (int fila = 0; fila < FILAS; fila++)
        for (int col = 0; col < COLUMNAS; col++)
            COMPROBAR(dibujo[fila][col] == dibujo[FILAS - 1 - fila][col]);
    COMPROBAR(dibujo[FILAS / 2][COLUMNAS / 2] == '@' && dibujo[0][0] == '.');
    return 0;
}
