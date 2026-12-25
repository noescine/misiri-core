// misiri.c: texto, pantalla, imagen, copiar y llenar memoria, PWM, I2C, la red y manejo de la flash.
#include "misiri.h"

typedef u32 __attribute__((may_alias)) palabra;          // Cualquier dato, de a 4 bytes

void *memcpy(void *destino, const void *origen, u32 n) {
    u8 *d = destino;
    const u8 *o = origen;
    if (((u32)d | (u32)o) % 4 == 0)
        for (; n >= 4; n -= 4, d += 4, o += 4) *(palabra *)d = *(const palabra *)o;
    while (n--) *d++ = *o++;
    return destino;
}

void *memmove(void *destino, const void *origen, u32 n) {
    u8 *d = destino;
    const u8 *o = origen;
    if (d <= o || d >= o + n) return memcpy(d, o, n);
    while (n--) d[n] = o[n];                             // Del final al principio
    return destino;
}

void *memset(void *destino, int valor, u32 n) {
    u8 *d = destino;
    if ((u32)d % 4 == 0)
        for (; n >= 4; n -= 4, d += 4) *(palabra *)d = (u8)valor * 0x01010101u;
    while (n--) *d++ = valor;
    return destino;
}

int memcmp(const void *a, const void *b, u32 n) {
    const u8 *x = a, *y = b;
    for (; n; n--, x++, y++) if (*x != *y) return *x - *y;
    return 0;
}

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

static s32 fijo(float x) { return (s32)(x * 65536.0f); }

void gpu_triangulo(u32 imagen, const gpu_vertice *a, const gpu_vertice *b, const gpu_vertice *c, u32 opciones) {
    if ((b->x - a->x) * (c->y - a->y) <= (c->x - a->x) * (b->y - a->y)) return;
    const gpu_vertice *t;
    if (b->y < a->y) { t = a; a = b; b = t; }                 // De arriba a abajo
    if (c->y < b->y) { t = b; b = c; c = t; }
    if (b->y < a->y) { t = a; a = b; b = t; }
    // El punto (x, y) cubre el centro (x + 0.5, y + 0.5): el primer renglón y el que ya no
    s32 y0 = (s32)(a->y + 0.5f), y1 = (s32)(b->y + 0.5f), y2 = (s32)(c->y + 0.5f);
    if (y0 == y2) return;
    float xb = b->x - a->x, yb = b->y - a->y, xc = c->x - a->x, yc = c->y - a->y;
    float area = xb * yc - xc * yb, inv = 1.0f / area;
    float menor = a->x < b->x ? a->x : b->x;
    if (c->x < menor) menor = c->x;
    s32 x0 = (s32)menor - (menor < 0);                        // Hacia abajo también si se asoma por la izquierda: GPU_XI no puede ser negativo
    float fx = (float)x0 + 0.5f - a->x, fy = (float)y0 + 0.5f - a->y, base = (float)x0 - 0.5f;
#define PLANO(campo, V0, DX, DY) do { \
        float p_ = b->campo - a->campo, q_ = c->campo - a->campo, gx_ = (p_ * yc - q_ * yb) * inv, gy_ = (q_ * xb - p_ * xc) * inv; \
        V0 = fijo(a->campo + gx_ * fx + gy_ * fy); DX = fijo(gx_); DY = fijo(gy_); } while (0)
    PLANO(u, GPU_U, GPU_DU, GPU_DUY);
    PLANO(v, GPU_V, GPU_DV, GPU_DVY);
    PLANO(luz, GPU_L, GPU_DL, GPU_DLY);
    if (opciones & GPU_CON_Z) PLANO(z, GPU_Z, GPU_DZ, GPU_DZY);
#undef PLANO
    // El lado largo, de a a c, sirve para las dos mitades; b queda a su derecha si area > 0
    volatile u32 *largo = area > 0 ? &GPU_XI : &GPU_XD, *corto = area > 0 ? &GPU_XD : &GPU_XI;
    float d = xc / yc;
    largo[0] = fijo(a->x + d * fy - base); largo[1] = fijo(d);
    if (y1 > y0) {
        d = xb / yb;
        corto[0] = fijo(a->x + d * fy - base); corto[1] = fijo(d);
        GPU_DESTINO = GPU_LUGAR(imagen, x0, y0);
        GPU_TAMANO  = (y1 - y0) << 16;
        GPU_TRIANGULO = opciones;
    }
    if (y2 > y1) {
        d = (c->x - b->x) / (c->y - b->y);
        corto[0] = fijo(b->x + d * ((float)y1 + 0.5f - b->y) - base); corto[1] = fijo(d);
        GPU_DESTINO = GPU_LUGAR(imagen, x0, y1);
        GPU_TAMANO  = (y2 - y1) << 16;
        GPU_TRIANGULO = opciones;
    }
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

// ---- PWM e I2C
void pwm(u32 cual, u32 frecuencia, u32 milesimas) {
    volatile u32 *t = cual == 2 ? &T2_PREESCALA : &T1_PREESCALA;
    u32 ciclos = FRECUENCIA / frecuencia, preescala = ciclos / 65536, periodo = ciclos / (preescala + 1);
    t[2] = periodo * milesimas / 1000;
    if (t[0] != preescala || t[1] != periodo) { t[0] = preescala; t[1] = periodo; }    // Solo cambió el ancho: que siga la cuenta
    GPIO_FUNCION |= cual == 2 ? 2 : 1;
}

static u32 i2c_byte(u32 orden) {                         // 1 si contestaron
    u32 r, t = leer_csr(mcycle);
    I2C_ORDEN = orden;
    while ((r = I2C_ORDEN) & 0x200)
        if (leer_csr(mcycle) - t > FRECUENCIA / 100) { I2C_MODO = I2C_MODO; return 0; }   // 10 ms: alguien sostiene el reloj
    return !(r & 0x100);
}

void i2c_abrir(u32 modo) {
    I2C_MODO = modo;
    i2c_byte(I2C_LEER | I2C_ULTIMO | I2C_FINAL);         // Nueve pulsos
}

u32 i2c(u32 direccion, const void *manda, u32 n, void *recibe, u32 m) {
    const u8 *s = manda;
    u8 *r = recibe;
    if (n || !m) {
        if (!i2c_byte(I2C_INICIO | direccion << 1 | (n ? 0 : I2C_FINAL))) return 0;
        while (n--) if (!i2c_byte(*s++ | (n || m ? 0 : I2C_FINAL))) return 0;
    }
    if (m && !i2c_byte(I2C_INICIO | direccion << 1 | 1)) return 0;
    while (m--) {
        if (!i2c_byte(I2C_LEER | (m ? 0 : I2C_ULTIMO | I2C_FINAL))) return 0;
        *r++ = I2C_ORDEN;
    }
    return 1;
}

// ---- Red
static void espera(u32 ciclos) {
    u32 t = leer_csr(mcycle);
    while (leer_csr(mcycle) - t < ciclos) {}
}

// Lee (lee = 1) o escribe un registro del chip, el 1, por MDIO: 32 unos, 01, la orden, el chip, el registro, dos bits de turno y el dato
static u32 mdio(u32 lee, u32 registro, u32 dato) {
    u32 sale = 1u << 30 | (lee ? 2 : 1) << 28 | 1 << 23 | registro << 18 | 2 << 16 | dato, entra = 0;
    for (s32 k = 63; k >= 0; k--) {
        u32 bit = k >= 32 || sale >> k & 1, chip = 8 | (lee && k < 18 ? 0 : 4 | bit << 1);  // Desde el turno, contesta el chip
        RED_CHIP = chip;     espera(FRECUENCIA / 5000000);
        entra = entra << 1 | (RED_CHIP >> 1 & 1);
        RED_CHIP = chip | 1; espera(FRECUENCIA / 5000000);
    }
    return entra & 0xFFFF;
}

u32 red_abrir(void) {
    RED_CHIP = 0; espera(FRECUENCIA / 100);
    RED_CHIP = 8;
    for (u32 k = 0, id = 0; id != 0x937C; k++) {         // Despierta a los 0.7 s, y al principio contesta a medias
        if (k == 20) return 0;
        id = mdio(1, 2, 0);
        espera(FRECUENCIA / 10);
    }
    mdio(0, 9, 0); mdio(0, 4, 0x101); mdio(0, 0, 0x1200);    // Solo ofrece 100 Mb en los dos sentidos, y vuelve a negociar
    for (u32 k = 0; k < 50; k++) {
        espera(FRECUENCIA / 10);
        if ((mdio(1, 1, 0) & 0x24) == 0x24) { RED_CHIP = 0x18; return 1; }    // Terminó de negociar y hay enlace
    }
    return 0;
}

u32 red_recibir(void *trama) {
    palabra *d = trama;
    u32 estado = RED_ESTADO, n = estado & 0x7FF;
    if (!(estado >> 31)) return 0;
    if (n > 1514) n = 0;
    for (u32 k = 0; k < n; k += 4) *d++ = RED_DATO;
    RED_ESTADO = 0;
    return n;
}

void red_enviar(const void *trama, u32 n) {
    const palabra *s = trama;
    while (RED_ESTADO >> 30 & 1) {}
    for (u32 k = 0; k < n; k += 4) RED_DATO = *s++;
    for (u32 k = (n + 3) & ~3u; k < 60; k += 4) RED_DATO = 0;
    RED_ENVIA = n < 60 ? 60 : n;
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
