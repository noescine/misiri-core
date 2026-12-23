// misiri.c: salida de texto por la consola del bus externo y manejo de la flash.
#include "misiri.h"

void pantalla_car(char c) {
    while (PANTALLA & 1) {}
    PANTALLA = (u8)c;
}

void pantalla_cursor(u32 fila, u32 columna) { PANTALLA_CURSOR = fila << 8 | columna; }

void pantalla_formato(u32 columnas, u32 renglones, u32 tamano, u32 opaca) {
    PANTALLA_FORMATO = columnas | renglones << 8 | tamano << 16 | opaca << 20;
}

void pantalla_lugar(u32 x, u32 y) { PANTALLA_LUGAR = x | y << 16; }

void grafico_esperar(void) {
    while (!(GRAFICO_ESCALA & 0x100)) {}
}

void grafico_ver(u32 pagina, u32 escala) {
    GRAFICO_ESCALA = escala;
    GRAFICO_PAGINA = pagina;
    while (GRAFICO_PAGINA != pagina) {}
}

void video_modo(u32 modo) {
    VIDEO_MODO = modo & 1;
    while (VIDEO_MODO != (modo & 1)) {}
}

void grafico_renglon(u32 pagina, u32 y, const u8 *puntos, u32 n) {
    volatile u32 *d = (volatile u32 *)(GRAFICO_IMAGEN(pagina) + y * GRAFICO_RENGLON);
    const u32 *s = (const u32 *)puntos;
    for (u32 k = 0; k < n / 4; k++) d[k] = s[k];
}

void gpu_llenar(u32 destino, u32 ancho, u32 alto, u32 color) {
    GPU_DESTINO = destino;
    GPU_TAMANO  = ancho | alto << 16;
    GPU_LLENAR  = color;
}

void gpu_copiar(u32 origen, u32 destino, u32 ancho, u32 alto, u32 opciones) {
    GPU_ORIGEN  = origen;
    GPU_DESTINO = destino;
    GPU_TAMANO  = ancho | alto << 16;
    GPU_COPIAR  = opciones;
}

void gpu_cargar(u32 origen, u32 interno, u32 ancho, u32 alto) {
    GPU_ORIGEN = origen;
    GPU_TAMANO = ancho | alto << 16;
    GPU_CARGAR = interno;
}

void gpu_esperar(void) {
    while (GPU_ESTADO & 1) {}
}

void imprimir_car(char c) {
    while (UART_ESTADO & 1) {}
    CONSOLA = (u8)c;
}

char leer_car(void) {
    while (!(UART_ESTADO & 2)) {}
    return UART_DATO;
}

void imprimir(const char *texto) {
    while (*texto) imprimir_car(*texto++);
}

void imprimir_num(u32 n) {
    if (n >= 10) imprimir_num(n / 10);
    imprimir_car('0' + n % 10);
}

void imprimir_tiempo(u32 ciclos) {                       // En centésimas de segundo, de milisegundo o de microsegundo
    u32 c = ciclos >= FRECUENCIA ? ciclos / (FRECUENCIA / 100)
          : ciclos >= FRECUENCIA / 1000 ? ciclos / (FRECUENCIA / 100000) : ciclos * 100 / (FRECUENCIA / 1000000);
    char cifra[10]; int k = 0;
    do { cifra[k++] = '0' + c % 10; c /= 10; } while (c || k < 3);
    while (k) { imprimir_car(cifra[--k]); if (k == 2) imprimir_car('.'); }
    imprimir(ciclos >= FRECUENCIA ? " s" : ciclos >= FRECUENCIA / 1000 ? " ms" : " us");
}

void imprimir_hex(u32 n) {
    for (int k = 28; k >= 0; k -= 4) imprimir_car("0123456789abcdef"[n >> k & 15]);
}

// Una cifra por cada 4 bits. Siempre seis vueltas: tarda lo mismo con cualquier n
u32 bcd(u32 n) {
    u32 r = 0;
    for (int k = 0; k < 24; k += 4) { r |= n % 10 << k; n /= 10; }
    return r;
}

// ---- Flash. Cada orden va con el chip seleccionado de principio a fin
static u32 spi(u32 byte) {
    SPI_BYTE = byte;
    return SPI_BYTE;                                     // Espera a que termine
}

static void orden(u32 codigo, u32 dir) {
    SPI_SELECCION = 1; spi(0x06); SPI_SELECCION = 0;     // Permitir una escritura
    SPI_SELECCION = 1; spi(codigo); spi(dir >> 16); spi(dir >> 8); spi(dir);
}

static void terminar(void) {
    SPI_SELECCION = 0;                                   // Aquí empieza a borrar o a grabar
    SPI_SELECCION = 1; spi(0x05);
    while (spi(0) & 1) ;                                 // Ocupada
    SPI_SELECCION = 0;
}

u32 flash_identificar(void) {
    SPI_SELECCION = 1; spi(0x9F);
    u32 id = spi(0) << 16;
    id |= spi(0) << 8;
    id |= spi(0);
    SPI_SELECCION = 0;
    return id;
}

// Antes de FLASH_LIBRE está el programa que la placa carga al encender
static void zona_libre(u32 dir) { if (dir < FLASH_LIBRE) fin(FLASH_PROTEGIDA); }

void flash_borrar(u32 dir) { zona_libre(dir); orden(0x20, dir); terminar(); }

// El chip graba hasta el final de una página de 256 bytes y luego da la vuelta: se parte por páginas
void flash_grabar(u32 dir, const void *datos, u32 n) {
    const u8 *d = datos;
    zona_libre(dir);
    while (n) {
        u32 tramo = 256 - (dir & 255);
        if (tramo > n) tramo = n;
        orden(0x02, dir);
        for (u32 k = 0; k < tramo; k++) spi(*d++);
        terminar();
        dir += tramo; n -= tramo;
    }
}
