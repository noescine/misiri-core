// gpu: el acelerador gráfico de la placa. 48 pelotas rebotan a 60 cuadros por segundo en 1280 x 720,
// sobre una imagen de 640 x 360 puntos de 2 x 2 pixeles: gpu llena el fondo y copia cada pelota, con
// su color transparente, y el núcleo solo calcula dónde va cada una. Cuando gpu termina un cuadro
// avisa con la interrupción 1, y entonces se pide verlo. Después mide lo mismo hecho por el núcleo
// y por gpu, y deja la tabla en la pantalla.
#include "misiri.h"

enum { ANCHO = 640, ALTO = 360, ESCALA = 2, CUADROS = 300,          // 5 segundos
       PELOTAS = 48, LADO = 32, DIBUJOS = 2, FONDO = 1 };          // La imagen 2 guarda los dibujos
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

int main(void) {
    grafico_esperar();
    COMPROBAR(GPU_ESTADO == 64 << 8);                               // Libre y con la cola vacía
    pantalla_formato(80, 6, 1, 0);
    pantalla_lugar(0, 0);

    // Cuatro pelotas con luz arriba a la izquierda: 8 tonos de 4 colores; el 0 es transparente
    static const u32 tinte[4] = {0xFF5030, 0x40C0FF, 0x60E050, 0xFFD030};
    GRAFICO_PALETA[0] = 0; GRAFICO_PALETA[FONDO] = 0x101830;
    for (u32 c = 0; c < 4; c++) for (u32 k = 0; k < 8; k++) {
        u32 r = tinte[c] >> 16, g = tinte[c] >> 8 & 255, b = tinte[c] & 255;
        GRAFICO_PALETA[16 + 8 * c + k] = (r * (k + 2) / 9) << 16 | (g * (k + 2) / 9) << 8 | b * (k + 2) / 9;
    }
    for (u32 c = 0; c < 4; c++) {
        for (s32 y = 0; y < LADO; y++) for (s32 x = 0; x < LADO; x++) {
            s32 dx = 2 * x - (LADO - 1), dy = 2 * y - (LADO - 1), luz = 7 - ((dx + 12) * (dx + 12) + (dy + 12) * (dy + 12)) / 260;
            dibujo[y][x] = dx * dx + dy * dy > LADO * LADO ? 0 : 16 + 8 * c + (luz < 0 ? 0 : luz);
        }
        for (u32 y = 0; y < LADO; y++) grafico_renglon(DIBUJOS, LADO * c + y, dibujo[y], LADO);
    }

    escribir_csr(mtvec, aviso);
    escribir_csr(mie, 1 << 17);                                     // Solo la línea 1
    poner_csr(mstatus, 8);

    static s32 x[PELOTAS], y[PELOTAS], vx[PELOTAS], vy[PELOTAS];    // En dieciseisavos de punto
    for (u32 k = 0; k < PELOTAS; k++) {
        x[k] = (k * 677 % (ANCHO - LADO)) << 4; y[k] = (k * 211 % (ALTO / 2)) << 4;
        vx[k] = (s32)(k * 13 % 97) - 48; vy[k] = 0;
    }
    video_modo(1);
    imprimir("\f48 pelotas a 60 cuadros por segundo: las dibuja gpu\n");
    u32 t0 = leer_csr(mcycle), calculo = 0;
    for (u32 t = 0; t < CUADROS; t++) {
        u32 p = t & 1, antes = terminados, c0 = leer_csr(mcycle);
        gpu_llenar(GPU_LUGAR(p, 0, 0), ANCHO, ALTO, FONDO);
        for (u32 k = 0; k < PELOTAS; k++) {
            x[k] += vx[k]; y[k] += vy[k] += 4;
            if (x[k] < 0 || x[k] > (ANCHO - LADO) << 4) { vx[k] = -vx[k]; x[k] += 2 * vx[k]; }
            if (y[k] > (ALTO - LADO) << 4) { y[k] = (ALTO - LADO) << 4; vy[k] = -vy[k]; }
            gpu_copiar(GPU_LUGAR(DIBUJOS, 0, LADO * (k & 3)), GPU_LUGAR(p, x[k] >> 4, y[k] >> 4), LADO, LADO, GPU_TRANSPARENTE(0));
        }
        GPU_AVISO = 0;
        calculo += leer_csr(mcycle) - c0;
        while (terminados == antes) {}
        grafico_ver(p, ESCALA);
    }
    u32 total = leer_csr(mcycle) - t0;
    COMPROBAR(terminados == CUADROS);

    // Lo mismo, hecho por los dos
    u32 c[4];
    c[0] = leer_csr(mcycle);
    for (u32 j = 0; j < ALTO; j++) {
        volatile u32 *d = (volatile u32 *)(GRAFICO_IMAGEN(3) + j * GRAFICO_RENGLON);
        for (u32 k = 0; k < ANCHO / 4; k++) d[k] = FONDO * 0x01010101u;
    }
    c[1] = leer_csr(mcycle);
    for (u32 k = 0; k < PELOTAS; k++) {
        volatile u8 *d = GRAFICO_IMAGEN(3) + (y[k] >> 4) * GRAFICO_RENGLON + (x[k] >> 4);
        for (u32 j = 0; j < LADO; j++, d += GRAFICO_RENGLON)
            for (u32 i = 0; i < LADO; i++) if (dibujo[j][i]) d[i] = dibujo[j][i];
    }
    c[2] = leer_csr(mcycle);
    u32 llenar = leer_csr(mcycle);
    gpu_llenar(GPU_LUGAR(3, 0, 0), ANCHO, ALTO, FONDO);
    gpu_esperar();
    llenar = leer_csr(mcycle) - llenar;
    c[3] = leer_csr(mcycle);
    for (u32 k = 0; k < PELOTAS; k++)
        gpu_copiar(GPU_LUGAR(DIBUJOS, 0, LADO * (k & 3)), GPU_LUGAR(3, x[k] >> 4, y[k] >> 4), LADO, LADO, GPU_TRANSPARENTE(0));
    gpu_esperar();
    u32 copiar = leer_csr(mcycle) - c[3];

    imprimir("ciclos de 54 MHz          nucleo         gpu\n");
    fila("llenar 640 x 360    ", c[1] - c[0], llenar);
    fila("copiar 48 de 32 x 32", c[2] - c[1], copiar);
    imprimir_num(CUADROS); imprimir(" cuadros en "); imprimir_tiempo(total);
    imprimir("; el nucleo tarda "); imprimir_num(calculo / CUADROS); imprimir(" ciclos en mandar cada uno\n");
    COMPROBAR(c[1] - c[0] > llenar && c[2] - c[1] > copiar);
    return 0;
}
