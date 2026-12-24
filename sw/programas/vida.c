// vida: el juego de la vida de Conway en HDMI1, en vivo, hasta que se estabiliza.
// Una célula viva sigue viva con 2 o 3 vecinas; una muerta nace con 3. El tablero llena la pantalla
// sobre 2 renglones de letras y da la vuelta por los bordes. El color dice la edad: la que nace sale
// blanca y se pone amarilla, naranja, roja y morada; la que muere deja un rastro azul que se apaga.
// Cada semilla da otro comienzo; el programa para cuando todo muere o cuando el tablero repite uno
// anterior, y dice desde cuándo y cada cuántas generaciones. Abajo, la terminal da la generación y
// lo que cuesta cada una: el cálculo del CPU y el dibujo, aparte. Se dibuja en una imagen mientras
// se ve la otra, y se cambia al empezar un cuadro: hasta 30 generaciones por segundo. gpu solo borra
// las dos al empezar: cada célula cambia por su cuenta, y eso lo decide y lo escribe el núcleo.
// En la placa, el display cuenta las generaciones en decimal.
//
// El tamaño se escoge con ANCHO: 480, 384, 320, 240, 192, 160 o 128 células de ancho (1920 / ANCHO
// es la escala); ALTO sale de él. Cada célula guarda en un byte si vive y su color, así que el
// tablero ocupa ANCHO x ALTO bytes de los 128 KiB de dmem: con 480 x 254 casi los llena.
#include "misiri.h"

enum { ANCHO = 240, ESCALA = 1920 / ANCHO, ALTO = (1080 - 64) / ESCALA,   // Abajo, 2 renglones de 16 x 32
       MAXIMO = 5000, POR_DEFECTO = 382,     // Con 240 de ancho, 382 queda oscilando desde la generación 927
       ANILLO = 64,                          // Las últimas huellas que se guardan: ve periodos de hasta 63
       NACE = 1, VIEJA = 63, RASTRO = 64, APAGADO = 71 };   // Los colores: 1 a 63 por edad, 64 a 71 el rastro
_Static_assert(1920 % ANCHO == 0 && ANCHO % 4 == 0 && ESCALA <= 15, "ANCHO: 1920 entre 1 a 15, y múltiplo de 4");
_Static_assert(ANCHO * ALTO <= 122000, "El tablero no cabe en dmem");

static u8 cel[ALTO][ANCHO] __attribute__((aligned(4)));  // El color de cada célula: también es lo que se ve
// Renglones de antes de cambiarlos
static u8 r1[ANCHO] __attribute__((aligned(4))), r2[ANCHO] __attribute__((aligned(4))), primera[ANCHO] __attribute__((aligned(4)));
static u8 suma[ANCHO + 2];                               // Vivas en cada columna de tres renglones, con las orillas
static u8 vive[256];                                     // 1 si ese color es de una célula viva
static u32 huella[ANILLO];                               // Un número por generación, para ver si se repite
static u32 vivas, semilla;

static void copiar(u8 *d, const u8 *s) { for (u32 k = 0; k < ANCHO / 4; k++) ((u32 *)d)[k] = ((const u32 *)s)[k]; }

// La generación siguiente, en el mismo tablero: guarda cada renglón antes de cambiarlo, porque el de
// abajo todavía lo necesita. Da un resumen del tablero nuevo
static u32 generacion(void) {
    u32 h = 0;
    u8 *arriba = r1, *aqui = r2;
    copiar(primera, cel[0]);
    copiar(arriba, cel[ALTO - 1]);
    vivas = 0;
    for (int f = 0; f < ALTO; f++) {
        u8 *fila = cel[f], *t;
        const u8 *abajo = f == ALTO - 1 ? primera : cel[f + 1];
        copiar(aqui, fila);
        for (int c = 0; c < ANCHO; c++) suma[c + 1] = vive[arriba[c]] + vive[aqui[c]] + vive[abajo[c]];
        suma[0] = suma[ANCHO]; suma[ANCHO + 1] = suma[1];
        for (int c = 0; c < ANCHO; c++) {
            u32 k = aqui[c], antes = vive[k], n = suma[c] + suma[c + 1] + suma[c + 2] - antes;
            u32 v = n == 3 || (n == 2 && antes);
            fila[c] = v ? (antes ? (k < VIEJA ? k + 1 : VIEJA) : NACE)
                        : antes ? RASTRO : k >= RASTRO && k < APAGADO ? k + 1 : 0;
            vivas += v; h = h * 33 + v;
        }
        t = arriba; arriba = aqui; aqui = t;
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
        vive[e] = 1;
    }
    for (u32 k = RASTRO; k <= APAGADO; k++) GRAFICO_PALETA[k] = mezcla(0x3070FF, 0, k - RASTRO + 1, APAGADO - RASTRO + 2);
}

static void dibujar(u32 p) { for (u32 y = 0; y < ALTO; y++) grafico_renglon(p, y, cel[y], ANCHO); }

static u32 leer_num(void) {
    u32 n = 0;
    for (char c; (c = leer_car()) != '\n';)
        if (c >= '0' && c <= '9' && n < 100000000) n = n * 10 + c - '0';
    return n;
}

static void planeador(int f, int c) { cel[f][c + 1] = cel[f + 1][c + 2] = cel[f + 2][c] = cel[f + 2][c + 1] = cel[f + 2][c + 2] = NACE; }
static void limpiar(void) { u32 *w = (u32 *)cel; for (u32 k = 0; k < sizeof cel / 4; k++) w[k] = 0; }

int main(void) {
    paleta();
    // Primero, una revisión: un planeador avanza una casilla en diagonal cada 4 generaciones
    planeador(1, 1);
    for (int g = 0; g < 4; g++) generacion();
    for (int f = 0; f < ALTO; f++)
        for (int c = 0; c < ANCHO; c++) {
            int va = (f == 2 && c == 3) || (f == 3 && c == 4) || (f == 4 && (c >= 2 && c <= 4));
            COMPROBAR(vive[cel[f][c]] == va);
        }
    limpiar();

    pantalla_formato(120, 2, 1, 1);                      // Abajo, opaca: 2 renglones de letras de 16 x 32
    pantalla_lugar(0, 1080 - 64);
    grafico_esperar();
    gpu_llenar(GPU_LUGAR(0, 0, 0), ANCHO, ALTO, 0);      // Las dos imágenes, en negro
    gpu_llenar(GPU_LUGAR(1, 0, 0), ANCHO, ALTO, 0);
    gpu_esperar();
    grafico_ver(0, ESCALA);

    imprimir("Juego de la vida de "); imprimir_num(ANCHO); imprimir_car('x'); imprimir_num(ALTO);
    imprimir(". Semilla? (Enter = "); imprimir_num(POR_DEFECTO); imprimir(") ");
    semilla = leer_num();
    if (semilla == 0) semilla = POR_DEFECTO;
    imprimir_num(semilla);
    u32 x = semilla, h = 0;
    for (int f = 0; f < ALTO; f++)                       // Al azar, 3 de cada 8 vivas
        for (int c = 0; c < ANCHO; c++) {
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            u32 v = (x & 7) < 3;
            cel[f][c] = v ? NACE : 0; vivas += v; h = h * 33 + v;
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
        imprimir(": "); imprimir_num(vivas); imprimir(" vivas de "); imprimir_num(ANCHO * ALTO);
        imprimir("\nCalculo (CPU): "); imprimir_num(c); imprimir(" ciclos | dibujo: "); imprimir_num(d); imprimir(" ciclos");
        if (g) { imprimir(" | "); imprimir_num(FRECUENCIA / vuelta); imprimir(" generaciones por segundo"); }
        if (vivas == 0) break;
        // shortcut: dos tableros con el mismo resumen se toman por iguales; para estar seguros, compararlos completos.
        // Y solo se ven periodos de hasta ANILLO - 1; uno más largo llega a MAXIMO
        for (u32 k = 1; k < ANILLO && k <= g && desde < 0; k++)
            if (huella[(g - k) % ANILLO] == huella[g % ANILLO]) desde = g - k;
        if (desde >= 0 || g == MAXIMO) break;
        antes = leer_csr(mcycle);
        h = generacion();
        c = leer_csr(mcycle) - antes;
        calculo += c;
        g++;
        huella[g % ANILLO] = h;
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
    COMPROBAR(ANCHO != 240 || semilla != POR_DEFECTO || (g == 929 && desde == 927 && vivas == 953));   // Lo de la semilla 382
    return 0;
}
