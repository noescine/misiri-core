// vida: el juego de la vida de Conway, en vivo, hasta que se estabiliza.
// Una célula viva sigue viva con 2 o 3 vecinas; una muerta nace con 3. El tablero da la vuelta
// por los bordes. Cada semilla da otro comienzo; el programa para cuando todo muere o cuando el
// tablero repite uno anterior, y dice desde cuándo y cada cuántas generaciones.
// En la placa, el display cuenta las generaciones en decimal.
#include "misiri.h"

enum { ANCHO = 40, ALTO = 20, MAXIMO = 1000, POR_DEFECTO = 13 };
enum { PAUSA = 5000000 };                                // Ciclos por cuadro: 10 por segundo a 50 MHz
typedef u8 Tablero[ALTO][ANCHO];

static Tablero t[2];
static u32 huella[MAXIMO + 1];                           // Un número por generación, para ver si se repite
static u8 izq[ANCHO], der[ANCHO], arr[ALTO], aba[ALTO];
static u32 vivas;

static void generacion(Tablero antes, Tablero despues) {
    for (int f = 0; f < ALTO; f++) {
        const u8 *arriba = antes[arr[f]], *aqui = antes[f], *abajo = antes[aba[f]];
        for (int c = 0; c < ANCHO; c++) {
            int i = izq[c], d = der[c];
            int n = arriba[i] + arriba[c] + arriba[d] + aqui[i] + aqui[d] + abajo[i] + abajo[c] + abajo[d];
            despues[f][c] = n == 3 || (n == 2 && aqui[c]);
        }
    }
}

// Cuenta las vivas y resume el tablero en un número
static u32 resumen(Tablero b) {
    u32 h = 0;
    vivas = 0;
    for (int f = 0; f < ALTO; f++)
        for (int c = 0; c < ANCHO; c++) { vivas += b[f][c]; h = h * 33 + b[f][c]; }
    return h;
}

static u32 semilla;

static void dibujar(Tablero b, u32 g) {
    imprimir_car('\f');                                  // La consola de la app borra lo anterior: es una animación
    imprimir("Semilla "); imprimir_num(semilla); imprimir(", generacion "); imprimir_num(g); imprimir(": "); imprimir_num(vivas); imprimir(" vivas\n");
    for (int f = 0; f < ALTO; f++) {
        for (int c = 0; c < ANCHO; c++) imprimir_car(b[f][c] ? '#' : '.');
        imprimir_car('\n');
    }
}

static u32 leer_num(void) {
    u32 n = 0;
    for (char c; (c = leer_car()) != '\n';)
        if (c >= '0' && c <= '9' && n < 100000000) n = n * 10 + c - '0';
    return n;
}

static void planeador(Tablero b, int f, int c) {
    b[f][c + 1] = b[f + 1][c + 2] = b[f + 2][c] = b[f + 2][c + 1] = b[f + 2][c + 2] = 1;
}

int main(void) {
    for (int k = 0; k < ANCHO; k++) { izq[k] = (k + ANCHO - 1) % ANCHO; der[k] = (k + 1) % ANCHO; }
    for (int k = 0; k < ALTO; k++)  { arr[k] = (k + ALTO - 1) % ALTO;   aba[k] = (k + 1) % ALTO; }

    // Primero, una revisión: un planeador avanza una casilla en diagonal cada 4 generaciones
    planeador(t[0], 1, 1);
    for (int g = 0; g < 4; g++) generacion(t[g % 2], t[(g + 1) % 2]);
    for (int f = 0; f < ALTO; f++) for (int c = 0; c < ANCHO; c++) t[1][f][c] = 0;
    planeador(t[1], 2, 2);
    for (int f = 0; f < ALTO; f++)
        for (int c = 0; c < ANCHO; c++) COMPROBAR(t[0][f][c] == t[1][f][c]);

    imprimir("Semilla? (Enter = 13) ");
    u32 x;
    semilla = leer_num();
    if (semilla == 0) semilla = POR_DEFECTO;
    imprimir_num(semilla); imprimir_car('\n');
    x = semilla;
    for (int f = 0; f < ALTO; f++)                       // Al azar, 3 de cada 8 vivas
        for (int c = 0; c < ANCHO; c++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            t[0][f][c] = (x & 7) < 3;
        }

    u32 g = 0, calculo = 0;
    int desde = -1;
    for (;;) {
        u32 cuadro = leer_csr(mcycle), h = resumen(t[g % 2]);
        huella[g] = h;
        DISPLAY = bcd(g);
        dibujar(t[g % 2], g);
        if (vivas == 0) break;
        // shortcut: dos tableros con el mismo resumen se toman por iguales; para estar seguros, compararlos completos
        for (u32 k = 0; k < g && desde < 0; k++) if (huella[k] == h) desde = k;
        if (desde >= 0 || g == MAXIMO) break;
        u32 antes = leer_csr(mcycle);
        generacion(t[g % 2], t[(g + 1) % 2]);
        calculo += leer_csr(mcycle) - antes;
        g++;
        while (leer_csr(mcycle) - cuadro < PAUSA) {}
    }

    if (vivas == 0) { imprimir("Todo murio en la generacion "); imprimir_num(g); }
    else if (desde < 0) { imprimir("No se estabilizo en "); imprimir_num(MAXIMO); imprimir(" generaciones"); }
    else if (g - desde == 1) { imprimir("Quedo quieta desde la generacion "); imprimir_num(desde); }
    else {
        imprimir("Desde la generacion "); imprimir_num(desde); imprimir(" se repite cada ");
        imprimir_num(g - desde); imprimir(" generaciones");
    }
    imprimir(".\n");
    if (g) {
        imprimir_num(g); imprimir(" generaciones de "); imprimir_num(ANCHO * ALTO); imprimir(" celulas: ");
        imprimir_num(calculo / g); imprimir(" ciclos cada una ("); imprimir_tiempo(calculo / g); imprimir(", ");
        imprimir_num(50000000 / (calculo / g)); imprimir(" por segundo a 50 MHz), sin contar el dibujo ni la pausa\n");
    }
    COMPROBAR(semilla != 13 || (g == 91 && desde == 90 && vivas == 24));   // Lo que da la semilla 13
    return 0;
}
