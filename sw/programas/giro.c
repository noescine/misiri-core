// giro: un programa como los de la PC, que dibuja en un arreglo de 320 x 200 y no sabe en qué máquina
// corre, y la capa que lo lleva a MISIRI. q termina.
#include "misiri.h"

// ==== La capa: lo único que cambia de una máquina a otra
enum { ANCHO = 320, ALTO = 200, X0 = 52, Y0 = 20 };              // En el centro de los 426 x 240 puntos
static u8 pantalla[ALTO][ANCHO] __attribute__((aligned(4)));     // 64,000 de los 131,072 bytes de RAM
static u32 p;                                                    // La imagen que no se ve: 0 o 1

static void iniciar(const u8 *vga) {                             // La paleta de la VGA: 768 bytes, de 0 a 63
    grafico_esperar();
    video_modo(1);                                               // 1280 x 720 a 60 cuadros por segundo
    for (u32 k = 0; k < 256; k++, vga += 3)
        GRAFICO_PALETA[k] = (vga[0] << 16 | vga[1] << 8 | vga[2]) * 4;
    gpu_llenar(GPU_LUGAR(0, 0, 0), 427, 240, 0);                 // Las dos imágenes, del color 0
    gpu_llenar(GPU_LUGAR(1, 0, 0), 427, 240, 0);
    pantalla_formato(80, 1, 0, 0);                               // Un renglón de texto, arriba
    pantalla_lugar(320, 20);
}
static void presentar(void) {                                    // Lo que hay en pantalla, con puntos de 3 x 3
    for (u32 y = 0; y < ALTO; y++)
        memcpy((u8 *)&GRAFICO_IMAGEN(p)[(Y0 + y) * GRAFICO_RENGLON + X0], pantalla[y], ANCHO);
    grafico_ver(p, 3);                                           // Espera al cuadro siguiente
    p ^= 1;
}
static u32 milisegundos(void) {                                  // Desde que arrancó; se llama seguido
    static u32 ms, resto, antes;
    u32 ahora = leer_csr(mcycle);
    resto += ahora - antes; antes = ahora;                       // mcycle da la vuelta cada 71 s; la resta, no
    ms += resto / (FRECUENCIA / 1000); resto %= FRECUENCIA / 1000;
    return ms;
}
static s32 tecla(void) { return (UART_ESTADO & 2) ? (s32)UART_DATO : -1; }       // -1: no hay
static float seno(float x) {                                     // x en radianes; se equivoca en 0.001 a lo más
    x *= 0.15915494f;                                            // En vueltas, y de -0.5 a 0.5
    x -= (float)(s32)(x < 0 ? x - 0.5f : x + 0.5f);
    float y = x * (8 - 16 * __builtin_fabsf(x));
    return y * (0.775f + 0.225f * __builtin_fabsf(y));
}

// ==== El programa: de aquí para abajo no hay nada de MISIRI, más que medir e imprimir
static u8 textura[64][64], paleta[768];

static void dibujar(s32 u, s32 v, s32 du, s32 dv) {              // En 16.16, como se hacía sin punto flotante
    for (s32 y = 0; y < ALTO; y++, u -= dv, v += du) {
        s32 a = u, b = v;
        for (s32 x = 0; x < ANCHO; x++, a += du, b += dv)
            pantalla[y][x] = textura[b >> 16 & 63][a >> 16 & 63];
    }
}

int main(void) {
    for (u32 k = 0; k < 64; k++) {                               // De azul oscuro a amarillo
        paleta[3 * k] = k; paleta[3 * k + 1] = k * k / 80; paleta[3 * k + 2] = 24 - k / 3;
    }
    for (u32 y = 0; y < 64; y++) for (u32 x = 0; x < 64; x++) textura[y][x] = x ^ y;
    iniciar(paleta);

    for (u32 cuadro = 0; tecla() != 'q'; cuadro++) {
        float t = milisegundos() * 0.001f, acerca = 0.7f + 0.5f * seno(t * 0.8f);
        s32 du = (s32)(seno(t * 0.5f + 1.5707963f) * acerca * 65536), dv = (s32)(seno(t * 0.5f) * acerca * 65536);
        u32 antes = leer_csr(mcycle);
        dibujar(-160 * du + 100 * dv, -160 * dv - 100 * du, du, dv);   // Gira alrededor del centro
        u32 ciclos = leer_csr(mcycle) - antes;
        presentar();
        if (cuadro % 64 == 0) { imprimir("\fdibujar: "); imprimir_num(ciclos); imprimir(" ciclos"); }
    }
    return 0;
}
