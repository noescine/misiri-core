// mandelbrot: dibuja el conjunto de Mandelbrot en la consola y dice cuánto tardó el cálculo.
// Cada vuelta hace 8 operaciones de float: dos cuadrados, su suma, la resta, dos productos y dos sumas.
#include "misiri.h"

enum { FILAS = 13, COLUMNAS = 40, MAXIMO = 9 };

int main(void) {
    static char dibujo[FILAS][COLUMNAS + 2];
    u32 vueltas = 0, inicio = leer_csr(mcycle);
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
            vueltas += n;
            dibujo[fila][col] = " .:-=+*o#@"[n];
        }
        dibujo[fila][COLUMNAS] = '\n';
    }
    u32 ciclos = leer_csr(mcycle) - inicio;
    for (int fila = 0; fila < FILAS; fila++) imprimir(dibujo[fila]);
    imprimir_num(vueltas); imprimir(" vueltas en "); imprimir_num(ciclos); imprimir(" ciclos ("); imprimir_tiempo(ciclos);
    u32 mflops = vueltas * 8 * (FRECUENCIA / 100000) / ciclos;   // En décimos
    imprimir(" a "); imprimir_num(FRECUENCIA / 1000000); imprimir(" MHz): "); imprimir_num(mflops / 10); imprimir_car('.'); imprimir_car('0' + mflops % 10); imprimir(" MFLOPS\n");
    // La mitad de abajo es el reflejo de la de arriba
    for (int fila = 0; fila < FILAS; fila++)
        for (int col = 0; col < COLUMNAS; col++)
            COMPROBAR(dibujo[fila][col] == dibujo[FILAS - 1 - fila][col]);
    COMPROBAR(dibujo[FILAS / 2][COLUMNAS / 2] == '@' && dibujo[0][0] == '.');
    return 0;
}
