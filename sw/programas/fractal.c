// fractal: el conjunto de Mandelbrot a color en toda la imagen de HDMI1, por omisión de 960 x 540
// puntos, con hasta 255 vueltas por punto en punto flotante (Zfinx). Los puntos del cardioide y del
// círculo grande, que nunca escapan, se reconocen sin dar vueltas. El conjunto es igual arriba y abajo:
// el núcleo calcula la mitad de los renglones y gpu copia cada uno a su lugar en la otra mitad, así
// que se ve dibujarse de las orillas al centro.
// Cuenta por separado los ciclos de cálculo (el núcleo decidiendo cada color) y los de dibujo (el
// núcleo escribiendo esos puntos en la imagen de la DDR3 y pidiéndole la copia a gpu). La terminal
// queda abajo, en 3 renglones.
// El tamaño se escoge con ANCHO: 1920, 960, 640, 480, 384, 320... (1920 / ANCHO es la escala, de 1
// a 15, y ANCHO tiene que ser múltiplo de 4); ALTO y la escala salen de él y la imagen llena HDMI1.
#include "misiri.h"

enum { ANCHO = 960, VUELTAS = 255 };
enum { ALTO = ANCHO * 9 / 16, ESCALA = 1920 / ANCHO };
_Static_assert(1920 % ANCHO == 0 && ANCHO % 4 == 0 && ESCALA <= 15, "ANCHO: 1920 entre 1 a 15, y múltiplo de 4");

static u32 renglon[ANCHO / 4];                       // Los puntos de un renglón, antes de dibujarlos

// Una vuelta de colores: negro, azul, cian, blanco, amarillo, rojo y de vuelta. El 0 es el negro
// de los puntos que no escapan
static u32 tono(u32 k) {
    static const u32 PASOS[] = { 0x000010, 0x1030C0, 0x20C0F0, 0xF0F0F0, 0xF0D020, 0xD03010, 0x400010 };
    u32 t = (k % 96) * 6, i = t / 96, f = t % 96;
    u32 a = PASOS[i], b = PASOS[i + 1], c = 0;
    for (u32 s = 0; s < 24; s += 8) {
        u32 x = (a >> s) & 255, y = (b >> s) & 255;
        c |= ((x * (96 - f) + y * f) / 96) << s;
    }
    return c;
}

int main(void) {
    grafico_esperar();
    pantalla_formato(120, 3, 1, 1);                  // Abajo, opaca: 3 renglones de letras de 16x32
    pantalla_lugar(0, 1080 - 96);
    for (u32 k = 1; k < 256; k++) GRAFICO_PALETA[k] = tono(k);
    GRAFICO_PALETA[0] = 0;

    gpu_llenar(GPU_LUGAR(0, 0, 0), ANCHO, ALTO, 0);
    gpu_esperar();
    grafico_ver(0, ESCALA);
    imprimir("Mandelbrot "); imprimir_num(ANCHO); imprimir_car('x'); imprimir_num(ALTO);
    imprimir(" a color, hasta "); imprimir_num(VUELTAS); imprimir(" vueltas por punto\n");

    // De -2.2 a 1.0 en x; el alto sale de la misma proporción, centrado en 0: el renglón ALTO / 2
    const float paso = 3.2f / ANCHO, x0 = -2.2f, y0 = -paso * (ALTO / 2);
    u32 calculo = 0, dibujo = 0, vueltas = 0;
    for (u32 y = 0; y <= ALTO / 2; y++) {
        u32 t1 = leer_csr(mcycle);
        u8 *p = (u8 *)renglon;
        float ci = y0 + paso * (float)y, ci2 = ci * ci;
        for (u32 x = 0; x < ANCHO; x++) {
            float cr = x0 + paso * (float)x, zr = 0, zi = 0;
            float q = (cr - 0.25f) * (cr - 0.25f) + ci2;
            u32 k = VUELTAS;
            if (q * (q + cr - 0.25f) > 0.25f * ci2 && (cr + 1) * (cr + 1) + ci2 > 0.0625f) {
                for (k = 0; k < VUELTAS; k++) {
                    float r2 = zr * zr, i2 = zi * zi;
                    if (r2 + i2 > 4.0f) break;
                    zi = 2 * zr * zi + ci;
                    zr = r2 - i2 + cr;
                }
                vueltas += k;
            }
            p[x] = k == VUELTAS ? 0 : 1 + k % 255;
        }
        u32 t2 = leer_csr(mcycle);
        grafico_renglon(0, y, (const u8 *)renglon, ANCHO);
        if (y > 0 && y < ALTO / 2) gpu_copiar(GPU_LUGAR(0, 0, y), GPU_LUGAR(0, 0, ALTO - y), ANCHO, 1, 0);
        u32 t3 = leer_csr(mcycle);
        calculo += t2 - t1;
        dibujo += t3 - t2;
    }
    gpu_esperar();

    imprimir("Calculo (CPU): "); imprimir_num(calculo); imprimir(" ciclos ("); imprimir_tiempo(calculo);
    imprimir(") | "); imprimir_num(vueltas); imprimir(" vueltas\n");
    imprimir("Dibujo (escribir y copiar): "); imprimir_num(dibujo); imprimir(" ciclos ("); imprimir_tiempo(dibujo);
    imprimir("), "); imprimir_num(ANCHO * ALTO); imprimir(" puntos");
    DISPLAY = bcd((calculo + dibujo) / (FRECUENCIA / 1000));       // Milisegundos
    return 0;
}
