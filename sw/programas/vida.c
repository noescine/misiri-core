// vida: el juego de la vida de Conway en un tablero de 32 x 16 que da la vuelta por los bordes.
// Una célula viva sigue viva con 2 o 3 vecinas; una muerta nace con 3.
#include "misiri.h"

enum { ANCHO = 32, ALTO = 16, GENERACIONES = 24 };
typedef u8 Tablero[ALTO][ANCHO];

static Tablero tablero[2], esperado;

static void poner(Tablero t, const char *figura, int fila, int col) {
    for (int f = fila, c = col; *figura; figura++)
        if (*figura == '/') { f++; c = col; }
        else t[f][c++] = *figura == '#';
}

static void dibujar(Tablero t) {
    for (int f = 0; f < ALTO; f++) {
        for (int c = 0; c < ANCHO; c++) imprimir_car(t[f][c] ? '#' : '.');
        imprimir_car('\n');
    }
}

static void generacion(Tablero antes, Tablero despues) {
    for (int f = 0; f < ALTO; f++) {
        const u8 *arriba = antes[(f + ALTO - 1) % ALTO], *aqui = antes[f], *abajo = antes[(f + 1) % ALTO];
        for (int c = 0; c < ANCHO; c++) {
            int i = (c + ANCHO - 1) % ANCHO, d = (c + 1) % ANCHO;
            int vecinas = arriba[i] + arriba[c] + arriba[d] + aqui[i] + aqui[d] + abajo[i] + abajo[c] + abajo[d];
            despues[f][c] = vecinas == 3 || (vecinas == 2 && aqui[c]);
        }
    }
}

int main(void) {
    // Un planeador, que avanza una casilla en diagonal cada 4 generaciones, y tres osciladores
    const char *planeador = ".#./..#/###", *parpadeo = "#/#/#", *bloque = "##/##", *sapo = ".###/###.";
    poner(tablero[0], planeador, 1, 1);
    poner(tablero[0], parpadeo, 2, 24);
    poner(tablero[0], bloque, 12, 4);
    poner(tablero[0], sapo, 11, 20);
    dibujar(tablero[0]);

    u32 inicio = leer_csr(mcycle);
    for (int g = 0; g < GENERACIONES; g++) generacion(tablero[g % 2], tablero[(g + 1) % 2]);
    u32 ciclos = leer_csr(mcycle) - inicio;

    imprimir("\nDespués de "); imprimir_num(GENERACIONES); imprimir(" generaciones:\n");
    dibujar(tablero[GENERACIONES % 2]);
    imprimir_num(GENERACIONES * ANCHO * ALTO); imprimir(" células en "); imprimir_num(ciclos);
    imprimir(" ciclos: "); imprimir_num(ciclos / GENERACIONES); imprimir(" por generación\n");

    // Los osciladores vuelven a ser lo que eran y el planeador se movió
    poner(esperado, planeador, 1 + GENERACIONES / 4, 1 + GENERACIONES / 4);
    poner(esperado, parpadeo, 2, 24);
    poner(esperado, bloque, 12, 4);
    poner(esperado, sapo, 11, 20);
    for (int f = 0; f < ALTO; f++)
        for (int c = 0; c < ANCHO; c++) COMPROBAR(tablero[GENERACIONES % 2][f][c] == esperado[f][c]);
    return 0;
}
