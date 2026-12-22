// vida: el juego de la vida de Conway en HDMI1, en vivo, hasta que se estabiliza.
// Una célula viva sigue viva con 2 o 3 vecinas; una muerta nace con 3. El tablero, de 240 x 127
// células de 8 x 8 pixeles, da la vuelta por los bordes. El color dice la edad: la que nace sale
// blanca y se pone amarilla, naranja, roja y morada; la que muere deja un rastro azul que se apaga.
// Cada semilla da otro comienzo; el programa para cuando todo muere o cuando el tablero repite uno
// anterior, y dice desde cuándo y cada cuántas generaciones. Abajo, la terminal da la generación y
// lo que cuesta cada una: el cálculo del CPU y el dibujo, aparte. Se dibuja en una imagen mientras
// se ve la otra, y se cambia al empezar un cuadro: hasta 30 generaciones por segundo.
// En la placa, el display cuenta las generaciones en decimal.
#include "misiri.h"

enum { ANCHO = 240, ALTO = 127, ESCALA = 8,              // 1920 x 1016 pixeles; abajo, 2 renglones de letras
       MAXIMO = 5000, POR_DEFECTO = 382,                  // Con 382 queda oscilando desde la generación 927
       NACE = 1, VIEJA = 63, RASTRO = 64, APAGADO = 71 }; // Los colores: 1 a 63 por edad, 64 a 71 el rastro
typedef u8 Tablero[ALTO][ANCHO];

static Tablero t[2] __attribute__((aligned(4)));
static Tablero color __attribute__((aligned(4)));        // Lo que se ve: el color de cada célula
static u32 huella[MAXIMO + 1];                           // Un número por generación, para ver si se repite
static u8 izq[ANCHO], der[ANCHO], arr[ALTO], aba[ALTO];
static u32 vivas, semilla;

// La generación siguiente y su color; da un resumen del tablero nuevo
static u32 generacion(Tablero antes, Tablero despues) {
    u32 h = 0;
    vivas = 0;
    for (int f = 0; f < ALTO; f++) {
        const u8 *arriba = antes[arr[f]], *aqui = antes[f], *abajo = antes[aba[f]];
        u8 *nuevo = despues[f], *k = color[f];
        for (int c = 0; c < ANCHO; c++) {
            int i = izq[c], d = der[c];
            int n = arriba[i] + arriba[c] + arriba[d] + aqui[i] + aqui[d] + abajo[i] + abajo[c] + abajo[d];
            u32 v = n == 3 || (n == 2 && aqui[c]);
            nuevo[c] = v; vivas += v; h = h * 33 + v;
            if (v) k[c] = aqui[c] ? (k[c] < VIEJA ? k[c] + 1 : VIEJA) : NACE;
            else if (aqui[c]) k[c] = RASTRO;
            else if (k[c] >= RASTRO) k[c] = k[c] == APAGADO ? 0 : k[c] + 1;
        }
    }
    return h;
}

static u32 mezcla(u32 a, u32 b, s32 k, s32 n) {         // El color a k de n del camino de a a b
    u32 r = 0;
    for (int s = 0; s < 24; s += 8) {
        s32 x = a >> s & 255, y = b >> s & 255;
        r |= (u32)(x + (y - x) * k / n) << s;
    }
    return r;
}

static void paleta(void) {
    static const u32 tono[] = {0xFFFFFF, 0xFFE040, 0xFF8020, 0xE02040, 0x8020A0};
    static const u8 edad[] = {NACE, 6, 16, 32, VIEJA};  // La edad en que se llega a cada tono
    GRAFICO_PALETA[0] = 0x000000;
    for (u32 e = NACE; e <= VIEJA; e++) {
        u32 j = 0;
        while (edad[j + 1] < e) j++;
        GRAFICO_PALETA[e] = mezcla(tono[j], tono[j + 1], e - edad[j], edad[j + 1] - edad[j]);
    }
    for (u32 k = RASTRO; k <= APAGADO; k++) GRAFICO_PALETA[k] = mezcla(0x3070FF, 0, k - RASTRO + 1, APAGADO - RASTRO + 2);
}

static void limpiar(Tablero b) { u32 *w = (u32 *)b; for (u32 k = 0; k < sizeof(Tablero) / 4; k++) w[k] = 0; }

static void dibujar(u32 p) { for (u32 y = 0; y < ALTO; y++) grafico_renglon(p, y, color[y], ANCHO); }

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
    limpiar(t[1]);
    planeador(t[1], 2, 2);
    for (int f = 0; f < ALTO; f++)
        for (int c = 0; c < ANCHO; c++) COMPROBAR(t[0][f][c] == t[1][f][c]);
    limpiar(t[0]); limpiar(t[1]); limpiar(color);

    pantalla_formato(ANCHO / 2, 2, 1, 1);                // Abajo, opaca: 2 renglones de letras de 16 x 32
    pantalla_lugar(0, ALTO * ESCALA);
    paleta();
    grafico_esperar();
    dibujar(0); dibujar(1);                              // Las dos imágenes, en negro
    grafico_ver(0, ESCALA);

    imprimir("Semilla? (Enter = 382) ");
    semilla = leer_num();
    if (semilla == 0) semilla = POR_DEFECTO;
    imprimir_num(semilla);
    u32 x = semilla, h = 0;
    for (int f = 0; f < ALTO; f++)                       // Al azar, 3 de cada 8 vivas
        for (int c = 0; c < ANCHO; c++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            u32 v = (x & 7) < 3;
            t[0][f][c] = v; color[f][c] = v ? NACE : 0; vivas += v; h = h * 33 + v;
        }
    huella[0] = h;

    u32 g = 0, calculo = 0, dibujo = 0, c = 0, ultimo = leer_csr(mcycle);
    int desde = -1;
    for (;;) {
        u32 antes = leer_csr(mcycle);
        dibujar(g & 1);
        u32 d = leer_csr(mcycle) - antes;
        dibujo += d;
        grafico_ver(g & 1, ESCALA);                      // Se ve al empezar el cuadro siguiente
        u32 ahora = leer_csr(mcycle), vuelta = ahora - ultimo;
        ultimo = ahora;
        DISPLAY = bcd(g);
        imprimir("\fSemilla "); imprimir_num(semilla); imprimir(", generacion "); imprimir_num(g);
        imprimir(": "); imprimir_num(vivas); imprimir(" vivas\nCalculo (CPU): "); imprimir_num(c);
        imprimir(" ciclos | dibujo: "); imprimir_num(d); imprimir(" ciclos");
        if (g) { imprimir(" | "); imprimir_num(50000000 / vuelta); imprimir(" generaciones por segundo"); }
        if (vivas == 0) break;
        // shortcut: dos tableros con el mismo resumen se toman por iguales; para estar seguros, compararlos completos
        for (u32 k = 0; k < g && desde < 0; k++) if (huella[k] == huella[g]) desde = k;
        if (desde >= 0 || g == MAXIMO) break;
        antes = leer_csr(mcycle);
        huella[g + 1] = generacion(t[g % 2], t[(g + 1) % 2]);
        c = leer_csr(mcycle) - antes;
        calculo += c;
        g++;
    }

    imprimir_car('\f');
    if (vivas == 0) { imprimir("Todo murio en la generacion "); imprimir_num(g); }
    else if (desde < 0) { imprimir("No se estabilizo en "); imprimir_num(MAXIMO); imprimir(" generaciones"); }
    else if (g - desde == 1) { imprimir("Quedo quieta desde la generacion "); imprimir_num(desde); }
    else {
        imprimir("Desde la generacion "); imprimir_num(desde); imprimir(" se repite cada ");
        imprimir_num(g - desde); imprimir(" generaciones");
    }
    imprimir(" (semilla "); imprimir_num(semilla); imprimir(").\n");
    if (g) {
        imprimir_num(g); imprimir(" generaciones de "); imprimir_num(ANCHO * ALTO); imprimir(" celulas. Cada una: calculo (CPU) ");
        imprimir_num(calculo / g); imprimir(" ciclos ("); imprimir_tiempo(calculo / g); imprimir("), dibujo ");
        imprimir_num(dibujo / (g + 1)); imprimir(" ("); imprimir_tiempo(dibujo / (g + 1)); imprimir(")");
    }
    COMPROBAR(semilla != POR_DEFECTO || (g == 929 && desde == 927 && vivas == 953));   // Lo que da la semilla 382
    return 0;
}
