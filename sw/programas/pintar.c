// pintar: un lienzo en HDMI1, a 1280 x 720 y 60 Hz. Las flechas mueven el pincel; la barra
// espaciadora lo baja o lo sube; del 1 al 8 se escoge el color, b borra todo y q termina.
#include "misiri.h"

enum { ESCALA = 4, ANCHO = 1280 / ESCALA, ALTO = (720 - 64) / ESCALA,   // Abajo, 64 pixeles de texto
       VISTA = 0, LIENZO = 1,                                            // Lo que se ve, y lo pintado sin el pincel
       PINCEL = 9 };                                                     // Su color en la paleta
enum { ARRIBA = 'A' | 0x80, ABAJO, DERECHA, IZQUIERDA };                 // Las flechas, con el bit 7

static const u32 colores[10] = { 0x101820, 0xffffff, 0xff4040, 0x40d040, 0x4080ff,
                                 0xffd040, 0xd040ff, 0x40e0e0, 0xff9020, 0x909090 };

static void punto(u32 imagen, u32 x, u32 y, u32 c) { gpu_llenar(GPU_LUGAR(imagen, x, y), 1, 1, c); }
static void borrar(void) {
    gpu_llenar(GPU_LUGAR(VISTA, 0, 0), ANCHO, ALTO, 0);
    gpu_llenar(GPU_LUGAR(LIENZO, 0, 0), ANCHO, ALTO, 0);
}

// Una tecla. Las flechas llegan en tres bytes, ESC, '[' y A, B, C o D, y salen como una sola
static u32 tecla(void) {
    u32 k = leer_car();
    if (k != 27) return k;
    leer_car();
    return leer_car() | 0x80;
}
static u32 descansa(void) {                           // ¿Pasaron 10 ms sin que llegara otra?
    for (u32 t = leer_csr(mcycle); leer_csr(mcycle) - t < FRECUENCIA / 100; ) if (UART_ESTADO & 2) return 0;
    return 1;
}

int main(void) {
    video_modo(1);                                    // 1280 x 720 a 60 Hz
    grafico_esperar();
    for (u32 c = 0; c < 10; c++) GRAFICO_PALETA[c] = colores[c];
    borrar();
    gpu_esperar();                                    // Que ya esté limpia al verla
    grafico_ver(VISTA, ESCALA);
    pantalla_formato(80, 2, 1, 1);                    // 2 renglones de 80 letras de 16 x 32, opacos
    pantalla_lugar(0, 720 - 64);

    u32 x = ANCHO / 2, y = ALTO / 2, color = 1, baja = 0;
    for (;;) {
        punto(VISTA, x, y, PINCEL);
        if (descansa()) {                             // El texto tarda más de 1 ms: que no le quite el paso a las teclas
            DISPLAY = bcd(x * 1000 + y) | 1 << (24 + 3);   // x.y
            LEDS = color;
            imprimir("\fx "); imprimir_num(x); imprimir("  y "); imprimir_num(y);
            imprimir("  color "); imprimir_num(color); imprimir(baja ? "  pintando" : "  sin pintar");
            imprimir("\nFlechas: mover   Espacio: pintar   1 a 8: color   b: borrar   q: salir");
        }

        u32 k = tecla();                              // Espera la siguiente tecla
        gpu_copiar(GPU_LUGAR(LIENZO, x, y), GPU_LUGAR(VISTA, x, y), 1, 1, 0);   // Quita el pincel: vuelve lo pintado
        if (k == ARRIBA && y > 0) y--;
        if (k == ABAJO && y < ALTO - 1) y++;
        if (k == IZQUIERDA && x > 0) x--;
        if (k == DERECHA && x < ANCHO - 1) x++;
        if (k >= '1' && k <= '8') color = k - '0';
        if (k == ' ') baja = !baja;
        if (k == 'b') borrar();
        if (k == 'q') return 0;
        if (baja) punto(LIENZO, x, y, color);
    }
}
