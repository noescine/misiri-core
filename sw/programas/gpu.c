// gpu: el acelerador gráfico de la placa. 512 pelotas de 32 x 32 puntos rebotan a 60 cuadros por segundo en
// 1280 x 720, sin agrandar los puntos: gpu llena el fondo y copia cada pelota, con su color transparente,
// y el núcleo solo calcula dónde va cada una. Cuando gpu termina un cuadro
// avisa con la interrupción 1, y entonces se pide verlo. Después mide lo mismo hecho por el núcleo
// y por gpu, y deja la tabla en la pantalla.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, CUADROS = 300,                      // 5 segundos
       PELOTAS = 512, LADO = 32, DIBUJOS = 2,                      // La imagen 2 guarda los dibujos
       COLORES = 8, TONOS = 20, FONDO = 192 };                     // 48 colores para el fondo, de arriba a abajo
static volatile u32 terminados;                                     // Avisos que han llegado

__attribute__((interrupt, aligned(4))) static void aviso(void) {
    if (leer_csr(mcause) != 0x80000011) fin(__LINE__);
    terminados++;
}

static void columna(u32 n, u32 ancho) {                             // Alineado a la derecha
    u32 cifras = 1;
    for (u32 v = n; v >= 10; v /= 10) cifras++;
    while (ancho-- > cifras) imprimir_car(' ');
    imprimir_num(n);
}
static void fila(const char *que, u32 nucleo, u32 gpu) {
    imprimir(que); columna(nucleo, 12); columna(gpu, 12); columna(nucleo / gpu, 8); imprimir("x\n");
}

static u8 dibujo[LADO][LADO] __attribute__((aligned(4)));
static inline float raiz(float x) { asm ("fsqrt.s %0, %0" : "+r"(x)); return x; }
static void fondo(u32 pagina) {
    for (u32 k = 0; k < 48; k++) gpu_llenar(GPU_LUGAR(pagina, 0, k * ALTO / 48), ANCHO, ALTO / 48, FONDO + k);
}

int main(void) {
    grafico_esperar();
    COMPROBAR(GPU_ESTADO == 64 << 8);                               // Libre y con la cola vacía
    pantalla_formato(80, 6, 1, 0);
    pantalla_lugar(0, 0);

    // Ocho pelotas con luz arriba a la izquierda y un brillo: 20 tonos de cada color; el 0 es transparente
    static const u32 tinte[COLORES] = {0xFF4828, 0x30A8FF, 0x50D848, 0xFFC820, 0xE050C0, 0x30D8C8, 0xF0F0F0, 0x8060FF};
    for (u32 k = 0; k < 48; k++) GRAFICO_PALETA[FONDO + k] = (6 + k / 3) << 16 | (8 + k / 2) << 8 | (22 + k);
    for (u32 c = 0; c < COLORES; c++) for (u32 k = 0; k < TONOS; k++) {
        u32 color = 0;                                              // 15 tonos, de oscuro al color entero, y 5 hacia el blanco
        for (u32 b = 0; b < 24; b += 8) { u32 v = tinte[c] >> b & 255; color |= (k < 15 ? v * (k + 3) / 17 : v + (255 - v) * (k - 14) / 6) << b; }
        GRAFICO_PALETA[1 + TONOS * c + k] = color;
    }
    for (s32 y = 0; y < LADO; y++) for (s32 x = 0; x < LADO; x++) {
        float dx = ((float)x - 15.5f) / 16.0f, dy = ((float)y - 15.5f) / 16.0f, r = dx * dx + dy * dy;
        if (r > 1.0f) continue;                                     // Fuera de la pelota
        float n = raiz(1.0f - r), luz = n * 0.70f - dx * 0.48f - dy * 0.53f;       // Qué tanto mira hacia la luz
        s32 tono = luz < 0 ? 0 : (s32)(luz * 15.0f);
        if (luz > 0.93f) tono = 14 + (s32)((luz - 0.93f) * 75.0f);
        dibujo[y][x] = 1 + (tono > TONOS - 1 ? TONOS - 1 : tono);
    }
    for (u32 c = 0; c < COLORES; c++) for (u32 y = 0; y < LADO; y++) {
        static u8 renglon[LADO] __attribute__((aligned(4)));
        for (u32 x = 0; x < LADO; x++) renglon[x] = dibujo[y][x] ? dibujo[y][x] + TONOS * c : 0;
        grafico_renglon(DIBUJOS, LADO * c + y, renglon, LADO);
    }

    escribir_csr(mtvec, aviso);
    escribir_csr(mie, 1 << 17);                                     // Solo la línea 1
    poner_csr(mstatus, 8);

    static s32 x[PELOTAS], y[PELOTAS], vx[PELOTAS], vy[PELOTAS];    // En dieciseisavos de punto
    static u32 lugar[PELOTAS];
    for (u32 k = 0; k < PELOTAS; k++) {
        x[k] = (k * 677 % (ANCHO - LADO)) << 4; y[k] = (k * 211 % (ALTO - LADO)) << 4;
        vx[k] = (s32)(k * 13 % 97) - 48; vy[k] = 0;
    }
    video_modo(1);
    imprimir("\f512 pelotas a 60 cuadros por segundo: las dibuja gpu\n");
    u32 t0 = leer_csr(mcycle), calculo = 0;
    for (u32 t = 0; t < CUADROS; t++) {
        u32 p = t & 1, antes = terminados;
        fondo(p);                                                   // Mientras gpu lo pinta, el núcleo mueve las pelotas
        u32 c0 = leer_csr(mcycle);
        for (u32 k = 0; k < PELOTAS; k++) {
            x[k] += vx[k]; y[k] += vy[k] += 6;
            if (x[k] < 0 || x[k] > (ANCHO - LADO) << 4) { vx[k] = -vx[k]; x[k] += 2 * vx[k]; }
            if (y[k] > (ALTO - LADO) << 4) { y[k] = (ALTO - LADO) << 4; vy[k] = -vy[k]; }
            lugar[k] = GPU_LUGAR(p, x[k] >> 4, y[k] >> 4);
        }
        calculo += leer_csr(mcycle) - c0;
        for (u32 k = 0; k < PELOTAS; k++) gpu_copiar(GPU_LUGAR(DIBUJOS, 0, LADO * (k % COLORES)), lugar[k], LADO, LADO, GPU_TRANSPARENTE(0));
        GPU_AVISO = 0;
        while (terminados == antes) {}
        grafico_ver(p, 1);
    }
    u32 total = leer_csr(mcycle) - t0;
    COMPROBAR(terminados == CUADROS);

    // Lo mismo, hecho por los dos
    u32 c[4];
    c[0] = leer_csr(mcycle);
    for (u32 j = 0; j < ALTO; j++) {
        volatile u32 *d = (volatile u32 *)(GRAFICO_IMAGEN(3) + j * GRAFICO_RENGLON);
        for (u32 k = 0; k < ANCHO / 4; k++) d[k] = (FONDO + j / 15) * 0x01010101u;
    }
    c[1] = leer_csr(mcycle);
    for (u32 k = 0; k < PELOTAS; k++) {
        volatile u8 *d = GRAFICO_IMAGEN(3) + (y[k] >> 4) * GRAFICO_RENGLON + (x[k] >> 4);
        for (u32 j = 0; j < LADO; j++, d += GRAFICO_RENGLON)
            for (u32 i = 0; i < LADO; i++) if (dibujo[j][i]) d[i] = dibujo[j][i];
    }
    c[2] = leer_csr(mcycle);
    u32 llenar = leer_csr(mcycle);
    fondo(3);
    gpu_esperar();
    llenar = leer_csr(mcycle) - llenar;
    c[3] = leer_csr(mcycle);
    for (u32 k = 0; k < PELOTAS; k++)
        gpu_copiar(GPU_LUGAR(DIBUJOS, 0, LADO * (k % COLORES)), GPU_LUGAR(3, x[k] >> 4, y[k] >> 4), LADO, LADO, GPU_TRANSPARENTE(0));
    gpu_esperar();
    u32 copiar = leer_csr(mcycle) - c[3];

    imprimir("ciclos de 54 MHz           nucleo         gpu\n");
    fila("llenar 1280 x 720    ", c[1] - c[0], llenar);
    fila("copiar 512 de 32 x 32", c[2] - c[1], copiar);
    imprimir_num(CUADROS); imprimir(" cuadros en "); imprimir_tiempo(total);
    imprimir("; el nucleo mueve las pelotas en "); imprimir_num(calculo / CUADROS); imprimir(" ciclos\n");
    COMPROBAR(c[1] - c[0] > llenar && c[2] - c[1] > copiar);
    return 0;
}
