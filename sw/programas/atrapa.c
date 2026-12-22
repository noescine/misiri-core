// atrapa: un juego mínimo, para partir de él. Caen bloques y hay que atraparlos con la paleta, que se
// mueve con a y d; al tercer bloque perdido se acaba. Muestra lo que necesita un juego: leer teclas sin
// esperar, calcular cada cuadro en la RAM y verlo a 30 cuadros por segundo sin que se vea a medias,
// azar distinto en cada partida, y los puntos en la terminal y en el display.
// Las teclas llegan por la UART: en la aplicación, con la pestaña Pantalla a la vista; en la placa,
// desde la pestaña Placa con la casilla "Cada tecla al momento".
#include "misiri.h"

enum { ANCHO = 160, ESCALA = 1920 / ANCHO, ALTO = (1080 - 64) / ESCALA,   // 160 x 84 puntos de 12 x 12 pixeles
       PALETA = 20, LADO = 4, PASO = 4, FALLAS = 3,
       NEGRO = 0, ROJO = 1, BLANCO = 2 };
_Static_assert(1920 % ANCHO == 0 && ANCHO % 4 == 0 && ESCALA <= 15 && ANCHO > PALETA, "ANCHO: 1920 entre 1 a 15, y múltiplo de 4");
_Static_assert(ANCHO * ALTO <= 122000, "El cuadro no cabe en dmem");

static u8 cuadro[ALTO][ANCHO] __attribute__((aligned(4)));   // El cuadro que se calcula, un byte por punto
static u32 azar;

static u32 siguiente(void) { azar ^= azar << 13; azar ^= azar >> 17; azar ^= azar << 5; return azar; }
static void rectangulo(int x, int y, int w, int h, u8 c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) cuadro[j][i] = c;
}

int main(void) {
    GRAFICO_PALETA[NEGRO] = 0x000000; GRAFICO_PALETA[ROJO] = 0xFF3030; GRAFICO_PALETA[BLANCO] = 0xFFFFFF;
    pantalla_formato(120, 2, 1, 1);                      // Abajo, opaca: 2 renglones de letras de 16 x 32
    pantalla_lugar(0, 1080 - 64);
    grafico_esperar();
    imprimir("Atrapa los bloques con a y d. Una tecla para empezar\n");
    leer_car();
    azar = leer_csr(mcycle) | 1;                         // Cuándo se apretó la tecla: otra partida cada vez

    int x = (ANCHO - PALETA) / 2, bx = siguiente() % (ANCHO - LADO), by = 0;
    u32 puntos = 0, fallas = 0, t = 0;
    DISPLAY = bcd(0);
    for (; fallas < FALLAS; t++) {
        while (UART_ESTADO & 2) {                        // Las teclas que llegaron, sin esperar a ninguna
            char k = UART_DATO;
            if (k == 'a') x = x > PASO ? x - PASO : 0;
            if (k == 'd') x = x < ANCHO - PALETA - PASO ? x + PASO : ANCHO - PALETA;
        }
        if (++by == ALTO - LADO) {                       // El bloque cae un punto por cuadro y llegó abajo
            if (bx + LADO > x && bx < x + PALETA) puntos++; else fallas++;
            bx = siguiente() % (ANCHO - LADO); by = 0;
            DISPLAY = bcd(puntos);
            imprimir("\fPuntos: "); imprimir_num(puntos); imprimir("   Fallas: "); imprimir_num(fallas);
        }
        rectangulo(0, 0, ANCHO, ALTO, NEGRO);            // El cuadro, en la RAM
        rectangulo(bx, by, LADO, LADO, ROJO);
        rectangulo(x, ALTO - 3, PALETA, 2, BLANCO);
        for (int y = 0; y < ALTO; y++) grafico_renglon(t & 1, y, cuadro[y], ANCHO);   // A la imagen que no se ve
        grafico_ver(t & 1, ESCALA);                      // Y se ve al empezar el cuadro siguiente
    }
    imprimir("\nFin: "); imprimir_num(puntos); imprimir(" puntos en "); imprimir_num(t); imprimir(" cuadros");
    return 0;
}
