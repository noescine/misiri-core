// misiri.c: texto, pantalla, imagen, copiar y llenar memoria, PWM, efectos y música, I2C, la red, internet, manejo de la flash y GDB.
#include "misiri.h"

typedef u32 __attribute__((may_alias)) palabra;          // Cualquier dato, de a 4 bytes, o de a 2
typedef u16 __attribute__((may_alias)) media;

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

void imprimir_direccion(u32 a) {
    for (u32 k = 0; k < 32; k += 8) { if (k) imprimir_car('.'); imprimir_num(a >> k & 255); }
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

// Cada bloque son 64 muestras a 24 kHz; entre una y otra va su promedio, y así la cola recibe 128 a 48 kHz, 8/3 de ms
static struct {
    float paso, sube, fuerza, baja;                      // La fase da una vuelta cada 2^32; sube y baja, por lo que se multiplica en cada bloque
    u32 fase, forma;
    const char *notas, *sigue;                           // La música: la cadena y por dónde va
    u32 suena, volumen, ms;
    s32 octava, falta;                                   // falta: tercios de ms para la que sigue
} voces[8];
static void con_sonido(void);

void sonar(u32 voz, u32 forma, float nota, u32 volumen, u32 ms, float sube) {
    typeof(*voces) *v = &voces[voz];                     // Solo escribe: si la interrupción llega a la mitad, no se pierde nada
    u32 octava = nota / 12;
    float x = nota / 12 - octava, t = ms;
    v->paso = 1463116.0f * (1 << octava) * (1 + x * (0.6960656f + x * (0.2244943f + x * 0.0794402f)));   // 8.1758 Hz la nota 0, por 2 a la x
    v->forma = forma;
    v->fuerza = volumen;
    v->baja = ms ? t / (t + 14.7f) : 1;                  // Al terminar queda en un 1 %
    v->sube = ms ? 1 + sube * 0.154f / t : 1;
    con_sonido();
}

static u32 cuenta(const char **s) {                      // El número que sigue; 1 si no hay
    u32 n = 0;
    while (**s >= '0' && **s <= '9') n = n * 10 + *(*s)++ - '0';
    return n ? n : 1;
}

static void siguiente_nota(u32 voz) {
    static const u8 tono[] = { 9, 11, 0, 2, 4, 5, 7 };   // De a, el la, a g, el sol
    typeof(*voces) *v = &voces[voz];
    for (;;) {
        u32 c = *v->sigue++;
        if (c == 0) v->sigue = v->notas;
        else if (c == '.') { v->notas = 0; return; }
        else if (c == '<') v->octava -= 12;
        else if (c == '>') v->octava += 12;
        else if (c == 'o') v->octava = 12 + 12 * cuenta(&v->sigue);
        else if ((c >= 'a' && c <= 'g') || c == 'r') {
            s32 nota = c == 'r' ? -1 : v->octava + tono[c - 'a'];
            while (*v->sigue == '+' || *v->sigue == '-') nota += *v->sigue++ == '+' ? 1 : -1;
            u32 dura = cuenta(&v->sigue) * v->ms;
            v->falta += dura * 3;
            if (nota >= 0) sonar(voz, v->suena, nota, v->volumen, dura * 2, 0);
            return;
        }
    }
}

void sonido_atender(void) {
    static s32 antes;
    static u32 azar = 1;
    s32 suma[64];
    if (SONIDO < 128) return;                            // Mientras calculaba tocó otra muestra y volvió a avisar
    memset(suma, 0, sizeof suma);
    for (u32 k = 0; k < 8; k++) {
        typeof(*voces) *v = &voces[k];
        if (v->notas && (v->falta -= 8) < 0) siguiente_nota(k);
        s32 fuerza = v->fuerza, forma = v->forma;
        u32 a = v->fase, paso = v->paso;
        if (!fuerza) continue;
        for (s32 *p = suma; p < suma + 64; p++) {
            a += paso;
            s32 s = (s32)a >> 16;                        // La sierra
            if (forma == ONDA_CUADRADA) s = s < 0 ? -16384 : 16384;
            else if (forma == ONDA_PULSO) s = s < -16384 ? -24576 : 8192;
            else if (forma == ONDA_RUIDO) {                   // Un valor nuevo en cada vuelta
                if (a < paso) { azar ^= azar << 13; azar ^= azar >> 17; azar ^= azar << 5; }
                s = (s32)azar >> 17;
            } else if (forma != ONDA_SIERRA) {
                if (forma == ONDA_SENO) s = s * (32768 - (s < 0 ? -s : s)) >> 13;                                      // Dos parábolas
                else s = (s < 0 ? -s : s) * 2 - 32768;
            }
            *p += s * fuerza;
        }
        v->fase = a;
        v->fuerza *= v->baja; v->paso *= v->sube;
    }
    for (s32 *p = suma; p < suma + 64; p++) {
        s32 s = *p >> 9;
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        antes = (antes + s) >> 1;
        SONIDO = SONIDO_MUESTRA(antes, antes);
        SONIDO = SONIDO_MUESTRA(s, s);
        antes = s;
    }
}

void trampa_inesperada(void);
static void __attribute__((interrupt("machine"), aligned(4))) solo_sonido(void) {
    if (leer_csr(mcause) != 0x80000014) trampa_inesperada();
    sonido_atender();
}

static __attribute__((noinline)) void con_sonido(void) { // La primera vez arranca la cola
    if (leer_csr(mie) >> 20 & 1) return;
    if (leer_csr(mtvec) == (u32)trampa_inesperada) escribir_csr(mtvec, (u32)solo_sonido);
    poner_csr(mie, 1 << 20);
    SONIDO = 0;
    poner_csr(mstatus, 8);
}

void musica(u32 voz, const char *notas, u32 forma, u32 volumen, u32 ms) {
    typeof(*voces) *v = &voces[voz];
    v->notas = 0;                                        // La interrupción la deja en paz mientras cambia
    __asm__ volatile("" ::: "memory");
    v->sigue = notas; v->suena = forma; v->volumen = volumen; v->ms = ms;
    v->octava = 60; v->falta = 0;
    __asm__ volatile("" ::: "memory");
    v->notas = notas;
    con_sonido();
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
    media *d = trama;
    u32 estado = RED_ESTADO, n = estado & 0x7FF;
    if (!(estado >> 31)) return 0;
    if (n > 1514) n = 0;
    for (u32 k = 0; k < n; k += 4) { u32 w = RED_DATO; *d++ = w; *d++ = w >> 16; }
    RED_ESTADO = 0;
    return n;
}

void red_enviar(const void *trama, u32 n) {
    const media *s = trama;
    while (RED_ESTADO >> 30 & 1) {}
    for (u32 k = 0; k < n; k += 4, s += 2) RED_DATO = s[0] | s[1] << 16;
    for (u32 k = (n + 3) & ~3u; k < 60; k += 4) RED_DATO = 0;
    RED_ENVIA = n < 60 ? 60 : n;
}

// ---- Internet. La trama que llega o la que sale, corrida dos bytes para que lo de IP quede en múltiplos de 4. En la red va
// primero el byte alto: las direcciones se guardan como van, y los demás números se voltean
static struct {
    u16 nada; u8 para[6], de[6]; u16 tipo;               // Ethernet
    union {
        struct {                                         // IP, y lo que lleva: ICMP, TCP o UDP
            u16 version, largo; u32 pedazo; u8 vive, que; u16 suma; u32 origen, destino;
            union { u8 b[1484]; u16 h[742]; palabra w[371]; };
        };
        struct { u32 clases; u16 largos, op; u8 mac[6]; u16 ip[2]; u8 suya[6]; u32 quien; } arp;
    };
} m;
static const u8 YO[6] = { 0x02, 'M', 'I', 'S', 'I', 'R' }; // Con dos placas en la misma red, una lleva otro último byte
static u32 largo;                                        // Lo que lleva la que llegó, en m.b
static u32 busco, vecino;                                // ARP: de quién se quiere la mac, y de quién es la que hay
static u8 mac[6];
static u32 opcion[64], renueva;                          // DHCP: lo que contestó (la 50, la dirección), y cuándo renovarla, en mcycleh
red_datos red_placa;

static u32 v16(u32 n) { return (n << 8 & 0xFF00) | (n >> 8 & 0xFF); }
static u32 v32(u32 n) { return v16(n) << 16 | v16(n >> 16); }

// La suma de IP, ICMP, UDP y TCP, desde lo que ya llevaba s. Con la suma en su lugar y bien, da 0
static u32 suma(const void *de, u32 n, u32 s) {
    const media *p = de;
    for (; n > 1; n -= 2) s += *p++;
    if (n) s += *(const u8 *)p;
    s = (s & 0xFFFF) + (s >> 16);
    return ~(s + (s >> 16)) & 0xFFFF;
}

// Lo que está en m.b, n bytes, a la dirección a: que es 1, ICMP; 6, TCP; 17, UDP
static void ip_enviar(const u8 *para, u32 que, u32 a, u32 n) {
    memcpy(m.para, para, 6); memcpy(m.de, YO, 6); m.tipo = 0x0008;
    m.version = 0x0045; m.largo = v16(20 + n); m.pedazo = 0; m.vive = 64; m.que = que; m.suma = 0; m.origen = red_placa.direccion; m.destino = a;
    m.suma = suma(&m.version, 20, 0);
    u16 *lugar = &m.h[que == 1 ? 1 : que == 6 ? 8 : 3];
    *lugar = 0;
    *lugar = que == 1 ? suma(m.b, n, 0) : suma(&m.origen, 8 + n, v16(que + n));
    red_enviar(m.para, 34 + n);
}
static void udp_enviar(const u8 *para, u32 a, u32 puertos, u32 n) {
    m.w[0] = puertos; m.h[2] = v16(8 + n);
    ip_enviar(para, 17, a, 8 + n);
}
static void arp_enviar(u32 op) {
    m.arp.op = op << 8; memcpy(m.de, YO, 6); memcpy(m.arp.mac, YO, 6); memcpy(m.arp.ip, &red_placa.direccion, 4);
    red_enviar(m.para, 42);
}

// 1: ¿quién da direcciones?; 3: quiero la que ofreció, o seguir con la que tengo; 4: esa ya es de otro
static void dhcp_enviar(u32 tipo) {
    palabra *d = m.w + 2;
    memset(d, 0, 300);
    d[0] = 0x060101; d[1] = 0x4952534D; memcpy(d + 7, YO, 6);
    d[59] = 0x63538263; d[60] = tipo << 16 | 1 << 8 | 53;
    if (tipo != 1) { d[61] = 4 << 24 | 50 << 16; d[62] = opcion[50]; }
    if (tipo != 1 && !red_placa.direccion) { d[63] = 4 << 24 | 54 << 16; d[64] = opcion[54]; }   // Al renovar no se nombra al servidor
    d[65] = 255;
    if (tipo != 4) memcpy(d + 65, "\x37\3\1\3\6\x0C\6MISIRI\xFF", 14);
    udp_enviar((const u8 *)"\xFF\xFF\xFF\xFF\xFF\xFF", 0xFFFFFFFF, 0x43004400, 300);      // Del puerto 68 al 67
}
static void dhcp_leer(void) {
    if (largo < 8 + 240 || m.b[8] != 2 || m.w[3] != 0x4952534D || memcmp(m.w + 9, YO, 6)) return;
    memset(opcion, 0, sizeof opcion);
    for (const u8 *o = m.b + 248, *fin = m.b + largo; o + 6 <= fin && *o != 255; o += *o ? 2 + o[1] : 1)
        if (*o < 64) memcpy(&opcion[*o], o + 2, 4);
    opcion[50] = m.w[6]; opcion[53] &= 255;
    if (opcion[53] == 5) renueva = leer_csr(mcycleh) + v32(opcion[51]) / 143;    // A medio plazo: mcycleh sube cada 71.6 s
    if (opcion[53] == 6) red_placa.direccion = 0;
}

u32 red_atender(void) {
    if (red_placa.direccion && (s32)(leer_csr(mcycleh) - renueva) > 0) { renueva = leer_csr(mcycleh); dhcp_enviar(3); }
    u32 n = red_recibir(m.para), mia = red_placa.direccion;
    if (n < 42) return 0;
    if (m.tipo == 0x0608) {                              // ARP
        u32 de = m.arp.ip[0] | m.arp.ip[1] << 16;
        if (de == busco) { memcpy(mac, m.arp.mac, 6); vecino = de; }
        if (mia && m.arp.quien == mia && m.arp.op == 1 << 8) {
            memcpy(m.para, m.de, 6); memcpy(m.arp.suya, m.arp.mac, 6); m.arp.quien = de;
            arp_enviar(2);
        }
        return 0;
    }
    largo = v16(m.largo) - 20;                           // IP, sin opciones ni partida en pedazos
    if (m.tipo != 0x0008 || (m.version & 255) != 0x45 || m.pedazo & 0xFF3F0000 || largo > n - 34 || largo < 8 || suma(&m.version, 20, 0)) return 0;
    u32 que = m.que;
    if (que != 17 || m.h[3]) if (que == 1 ? suma(m.b, largo, 0) : suma(&m.origen, 8 + largo, v16(que + largo))) return 0;
    if (que == 17) { if (m.h[1] == 68 << 8) dhcp_leer(); }
    else if (!mia || m.destino != mia) return 0;
    if (que == 1 && m.b[0] == 8) { m.b[0] = 0; ip_enviar(m.de, 1, m.origen, largo); }
    return que;
}

// Deja en mac a quién mandarle lo que va a la dirección a: a ella, o al módem si está afuera. 0 si nadie contesta
static u32 alcanzar(u32 a) {
    if ((a ^ red_placa.direccion) & red_placa.mascara) a = red_placa.puerta;
    busco = a;
    for (u32 k = 0; k < 3 && vecino != a; k++) {
        memset(m.para, 0xFF, 6); m.tipo = 0x0608; m.arp.clases = 0x00080100; m.arp.largos = 0x0406; m.arp.quien = a;
        arp_enviar(1);
        for (u32 t = leer_csr(mcycle); vecino != a && leer_csr(mcycle) - t < FRECUENCIA * 3 / 10; ) red_atender();
    }
    return vecino == a;
}

static u32 dhcp(u32 tipo) {                              // Lo que contestaron: 2, esta te ofrezco; 5, es tuya; 6, no; 0, nadie
    dhcp_enviar(tipo); opcion[53] = 0;
    for (u32 t = leer_csr(mcycle); !opcion[53] && leer_csr(mcycle) - t < 3 * FRECUENCIA; ) red_atender();
    return opcion[53];
}

u32 red_pedir(void) {
    memset(&red_placa, 0, sizeof red_placa); vecino = 0;
    if (!red_abrir()) return 0;
    for (u32 k = 0; k < 4; k++) {
        if (dhcp(1) != 2 || dhcp(3) != 5) continue;
        if (!alcanzar(opcion[50])) { red_placa = (red_datos){ opcion[50], opcion[1], opcion[3], opcion[6] }; return 1; }
        dhcp_enviar(4);                                  // El módem prestó una que ya usa otro
        espera(10 * FRECUENCIA);
    }
    return 0;
}

static u32 de_nombre(u32 c) { return c - '0' < 10 || (c | 32) - 'a' < 26 || c - '-' < 2; }    // Letras, cifras, - y .

u32 red_buscar(const char *nombre) {
    u32 a = 0, v = 0, k = 0;
    const char *s;
    for (s = nombre; *s == '.' || (u32)*s - '0' < 10; s++)
        if (*s == '.') { a = a >> 8 | v << 24; v = 0; k++; } else v = v * 10 + *s - '0';
    if (k == 3 && !de_nombre(*s)) return a >> 8 | v << 24;    // Ya es una dirección
    if (!alcanzar(red_placa.nombres)) return 0;
    u32 yo = leer_csr(mcycle) >> 8 & 0xFFFF;             // El número de la pregunta, y el puerto
    for (k = 0; k < 3; k++) {
        u8 *l = m.b + 20, *o = l + 1;                    // l: donde va el largo de cada palabra
        m.w[2] = 1 << 16 | yo; m.w[3] = 1 << 8; m.w[4] = 0;
        for (s = nombre; ; s++) {
            if (o > m.b + 300) return 0;
            if (*s != '.' && de_nombre(*s)) { *o++ = *s; continue; }
            *l = o - l - 1; l = o++;
            if (*s != '.') break;
        }
        *l = 0; memcpy(o, "\0\1\0\1", 4); o += 4;        // Una dirección, de internet
        udp_enviar(mac, red_placa.nombres, 53 << 24 | (yo | 0xC0), o - m.b - 8);
        for (u32 t = leer_csr(mcycle); leer_csr(mcycle) - t < FRECUENCIA; )
            if (red_atender() == 17 && m.h[0] == 53 << 8 && m.h[4] == yo) {
                for (; o + 14 <= m.b + largo; o++) if (!memcmp(o, "\0\1\0\1", 4) && o[9] == 4) { memcpy(&a, o + 10, 4); return a; }
                return 0;                                // No existe
            }
    }
    return 0;
}

u32 red_ping(u32 a) {
    static u32 cuenta = 0x4D53;
    if (!alcanzar(a)) return 0;
    m.w[0] = 8; m.w[1] = cuenta += 1 << 16;
    ip_enviar(mac, 1, a, 8);
    for (u32 t = leer_csr(mcycle), va; (va = leer_csr(mcycle) - t) < FRECUENCIA; )
        if (red_atender() == 1 && m.w[1] == cuenta) return va;
    return 0;
}

// ---- Una página por HTTP. TCP de un segmento a la vez, que es lo que guarda el circuito: la ventana es de uno
enum { TERMINA = 1, SALUDA = 2, CORTA = 4, ENTERADO = 16, PIDE = 24 };
static u32 con, puertos, van, llegan;                    // Con quién, y los bytes que siguen de ida y de vuelta
static void tcp_enviar(u32 banderas, u32 n) {
    m.w[0] = puertos; m.w[1] = v32(van); m.w[2] = v32(llegan); m.w[3] = 0x78050050 | banderas << 8; m.w[4] = 0;
    if (banderas == SALUDA) { m.b[12] = 0x60; m.w[5] = 0x78050402; n = 4; }      // Segmentos de 1400
    ip_enviar(mac, 6, con, 20 + n);
}
static u8 *pega(u8 *o, const char *s, const char *hasta) {
    while (*s && s != hasta && o < m.b + 1400) *o++ = *s++;
    return o;
}

u32 red_web(const char *direccion, u32 (*recibe)(const u8 *datos, u32 n)) {
    if (!memcmp(direccion, "http://", 7)) direccion += 7;
    const char *ruta = direccion;
    u32 puerto = 80, n = 1, va = SALUDA, veces = 0;      // n: los números que ocupa lo que se mandó y no han contestado
    while (de_nombre(*ruta)) ruta++;
    if (*ruta == ':') for (puerto = 0; (u32)*++ruta - '0' < 10; ) puerto = puerto * 10 + *ruta - '0';
    con = red_buscar(direccion);
    if (!con || !alcanzar(con)) return 0;
    van = leer_csr(mcycle); llegan = 0;
    puertos = v16(puerto) << 16 | (van & 0xFFFF) | 0xC0;
    for (u32 t = van - FRECUENCIA; ; ) {
        if (recibe(0, 0)) { tcp_enviar(CORTA | ENTERADO, 0); return 0; }
        if (leer_csr(mcycle) - t >= FRECUENCIA) {        // Cada segundo sin que llegue nada, lo repite
            if (veces++ == 10) return 0;
            t = leer_csr(mcycle);
            if (va == PIDE) {
                u8 *o = pega(pega(m.b + 20, *ruta == '/' ? "GET " : "GET /", 0), ruta, 0);
                n = pega(pega(pega(o, " HTTP/1.0\r\nHost: ", 0), direccion, ruta), "\r\n\r\n", 0) - m.b - 20;
            }
            tcp_enviar(va, n);
        }
        if (red_atender() != 6 || m.origen != con || m.w[0] != (puertos << 16 | puertos >> 16)) continue;
        u32 b = m.b[13], cabeza = m.b[12] >> 4 << 2, sec = v32(m.w[1]), hay = largo - cabeza, ya = llegan - sec;
        if (cabeza > largo) continue;
        if (b & CORTA) return 0;
        if (va != ENTERADO && v32(m.w[2]) == van + n) {  // Llegó lo que se mandó
            van += n; n = 0;
            if (va == SALUDA) { llegan = sec + 1; va = PIDE; t -= FRECUENCIA; continue; }
            va = ENTERADO;
        }
        if (va == SALUDA) continue;
        b &= TERMINA;
        if (ya <= hay) {                                 // ya: lo que ya se tenía. Con un hueco en medio, un número enorme
            llegan += hay - ya + b;
            t = leer_csr(mcycle); veces = 0;
            if (hay > ya) recibe(m.b + cabeza + ya, hay - ya);
        } else b = 0;
        if (hay || ya || b) tcp_enviar(ENTERADO | b, 0);
        if (b) return 1;
    }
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

u32 flash_libre = FLASH_LIBRE;
static void zona_libre(u32 dir) { if (dir < flash_libre) fin(FLASH_PROTEGIDA); }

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

// ---- Depurar con GDB por la UART, sin nada en el circuito. Como cada instrucción tarda siempre lo mismo, el temporizador se
// pone para que avise justo cuando acaba la que sigue, y así se avanza de una en una; si no alcanzó a terminar, otra vez con
// un ciclo más. Un punto de paro es avanzar así hasta llegar a él: el programa está en una memoria que el núcleo no escribe
enum { GDB_NADA = 38, GDB_DEMORA = 31, GDB_TEXTO = 400, GDB_PUNTOS = 4, GDB_LIBRE = ~0 };  // GDB_NADA: lo que dice minstret si no terminó ninguna
static struct {
    u32 x[32], pc;                                       // Los registros del programa. x[0] no se usa
    u32 busca, *ojo, visto, punto[GDB_PUNTOS + 1];       // 132: avanza hasta un punto, o hasta que *ojo no diga lo que se vio
    u32 paso, demora, hechas, pila[160];                 // hechas: las instrucciones que van desde que regresó el programa
} gdb __attribute__((used, aligned(16)));
static char gdb_texto[GDB_TEXTO];
static const char gdb_hex[] = "0123456789abcdef";

static void gdb_car(char c) {                            // En la terminal, siempre en el mismo lugar, y se borra
    u32 lugar = PANTALLA_CURSOR;
    imprimir_car(c);
    while (UART_ESTADO & 1) ;
    PANTALLA_CURSOR = lugar; pantalla_car(' ');
    while (PANTALLA & 1) ;
    PANTALLA_CURSOR = lugar;
}
static u32 gdb_lee(void) { while (!(UART_ESTADO & 2)) ; return UART_DATO & 255; }

static u32 gdb_numero(const char **t, u32 cifras) {
    u32 n = 0;
    for (; cifras--; ++*t) {
        u32 c = (u8)**t, d = c <= '9' ? c - '0' : (c | 32) - 'a' + 10;
        if (d > 15) break;
        n = n << 4 | d;
    }
    return n;
}
static void gdb_mandar(const char *t) {
    u32 suma = 0;
    gdb_car('$');
    for (; *t; t++) { gdb_car(*t); suma += (u8)*t; }
    gdb_car('#'); gdb_car(gdb_hex[suma >> 4 & 15]); gdb_car(gdb_hex[suma & 15]);
}
static void gdb_recibir(void) {                          // Un paquete completo, en gdb_texto
    for (;;) {
        u32 n = 0, suma = 0, c;
        while (gdb_lee() != '$') ;
        while ((c = gdb_lee()) != '#') { suma += c; if (n < GDB_TEXTO - 1) gdb_texto[n++] = c; }
        gdb_texto[n] = 0;
        char dos[2]; const char *t = dos;
        dos[0] = gdb_lee(); dos[1] = gdb_lee();
        c = gdb_numero(&t, 2) == (suma & 255);
        gdb_car(c ? '+' : '-');
        if (c) return;
    }
}
// Los bytes de la memoria como los escribe GDB, del más bajo al más alto. Una palabra completa se lee y se escribe de una vez:
// así lo piden los aparatos
static void gdb_a_texto(u32 a, u32 n) {
    char *t = gdb_texto;
    for (u32 v = 0, k = 0; k < n; k++) {
        if ((a | n) % 4) v = *(volatile u8 *)(a + k); else if (k % 4 == 0) v = *(volatile u32 *)(a + k); else v >>= 8;
        *t++ = gdb_hex[v >> 4 & 15]; *t++ = gdb_hex[v & 15];
    }
    *t = 0;
}
static void gdb_de_texto(const char *t, u32 a, u32 n) {
    for (u32 v = 0, k = 0; k < n; k++) {
        u32 b = gdb_numero(&t, 2);
        v = v >> 8 | b << 24;
        if ((a | n) % 4) *(volatile u8 *)(a + k) = b; else if (k % 4 == 3) *(volatile u32 *)(a + k) = v;
    }
}
static u32 gdb_existe(u32 a, u32 n) {
    return n < GDB_TEXTO / 2 && (a + n <= 0x7FFC || (a >= 0x10000000 && a + n <= 0x10020000) || a >> 13 == 0x20000000 >> 13 || a >> 24 == 0x30);
}

static __attribute__((used)) u32 gdb_atender(void) {     // Devuelve en cuántos ciclos debe avisar el temporizador; 0: nunca
    u32 causa = leer_csr(mcause), pare = 0;
    const char *dice = "S05";
    if (gdb.pc - (u32)fin < 24) {                        // El programa terminó: W y su resultado
        gdb_texto[0] = 'W'; gdb_texto[1] = gdb_hex[gdb.x[10] >> 4 & 15]; gdb_texto[2] = gdb_hex[gdb.x[10] & 15]; gdb_texto[3] = 0;
        dice = gdb_texto;
    } else if (causa == 0x80000010) {
        if (UART_ESTADO & 2) pare = UART_DATO == 3;      // Ctrl-C
        if (gdb.paso | gdb.busca) {
            if (gdb.hechas == GDB_NADA) return ++gdb.demora;
            gdb.demora = GDB_DEMORA;
            for (u32 k = 0; k < GDB_PUNTOS; k++) pare |= gdb.punto[k] == gdb.pc;
            if (*gdb.ojo != gdb.visto) {
                gdb.visto = *gdb.ojo; pare = 1;
                u32 a = (u32)gdb.ojo;
                memcpy(gdb_texto, "T05watch:", 9);
                for (u32 k = 0; k < 8; k++) gdb_texto[9 + k] = gdb_hex[a >> (28 - 4 * k) & 15];
                memcpy(gdb_texto + 17, ";", 2);
                dice = gdb_texto;
            }
            if (gdb.busca && !pare) return GDB_DEMORA;
        } else if (!pare) return FRECUENCIA / 100;
    } else if (causa == 3) { if (*(u32 *)gdb.pc == 0x100073) gdb.pc += 4; }              // Un ebreak: se sigue después de él
    else dice = causa == 2 ? "S04" : causa == 5 || causa == 7 || causa == 1 ? "S0b" : "S0a";
    gdb_mandar(dice);
    if (*dice == 'W') FIN = gdb.x[10];                    // No alcanzó a escribirlo
    for (;;) {
        gdb_recibir();
        const char *t = gdb_texto;
        char c = *t++;
        u32 a = 0, n = 0, k = 0;
        dice = "";
        if (c == '?') dice = "S05";
        else if (!memcmp(gdb_texto, "qSupported", 10)) dice = "PacketSize=180";
        else if (c == 'g') { gdb_a_texto((u32)&gdb, 132); dice = gdb_texto; }
        else if (c == 'G') { gdb_de_texto(t, (u32)&gdb, 132); dice = "OK"; }
        else if (c == 'm' || c == 'M') {
            a = gdb_numero(&t, 8); t++; n = gdb_numero(&t, 8); t++;
            if (!gdb_existe(a, n) || (c == 'M' && a < 0x10000000)) dice = "E01";
            else if (c == 'm') { gdb_a_texto(a, n); dice = gdb_texto; }
            else { gdb_de_texto(t, a, n); dice = "OK"; }
        } else if ((c == 'Z' || c == 'z') && *t <= '2') {
            u32 cual = *t, pone = c == 'Z';
            t += 2; a = gdb_numero(&t, 8);
            dice = "OK";
            if (cual == '2') {                           // Una variable, de una palabra
                if (pone && (gdb.ojo != &gdb.visto || a % 4 || !gdb_existe(a, 4))) dice = "E01";
                else { gdb.ojo = pone ? (u32 *)a : &gdb.visto; gdb.visto = *gdb.ojo; }
            } else {
                while (k < GDB_PUNTOS && gdb.punto[k] != (pone ? (u32)GDB_LIBRE : a)) k++;
                if (k < GDB_PUNTOS) gdb.punto[k] = pone ? a : (u32)GDB_LIBRE;
                else if (pone) dice = "E01";
            }
        } else if (c == 's' || c == 'c' || c == 'D' || c == 'k') {
            gdb.paso = c == 's'; gdb.busca = 0; gdb.demora = GDB_DEMORA;
            escribir_csr(tdata1, 0);
            if (c == 'D') gdb_mandar("OK");
            if (c == 'D' || c == 'k') return 0;          // GDB se va, y el programa sigue solo
            if (c == 's') return GDB_DEMORA;
            for (; k < GDB_PUNTOS; k++) if (gdb.punto[k] != (u32)GDB_LIBRE) { n++; a = gdb.punto[k]; }
            gdb.busca = n > 1 || gdb.ojo != &gdb.visto;
            if (gdb.busca) return GDB_DEMORA;
            escribir_csr(tdata2, a);                     // Un solo punto: lo espera el circuito
            escribir_csr(tdata1, n ? 0x20000044 : 0);
            return FRECUENCIA / 100;
        }
        gdb_mandar(dice);
    }
}

// A donde llegan el temporizador y los errores. Mientras busca, casi siempre basta la primera parte: 38 ciclos por instrucción.
// Los dos regresos dejan en minstret lo mismo, y con la misma ventaja, para que la cuenta no dependa de por cuál se salió
#define GDB_TODOS ".irp r, 1,2,3,4,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
static void __attribute__((naked, aligned(4))) gdb_entrada(void) {
    __asm__ volatile (
        ".option push\n .option norelax\n"
        "csrw mscratch, t0\n la t0, gdb\n sw t1, 24(t0)\n sw t2, 28(t0)\n"
        "csrr t1, minstret\n sw t1, 172(t0)\n lw t2, 132(t0)\n beqz t2, 1f\n"
        "addi t2, t1, %[una]\n bnez t2, 1f\n"            // Terminó justo una
        "csrr t1, mepc\n"
        "lw t2, 144(t0)\n beq t1, t2, 1f\n lw t2, 148(t0)\n beq t1, t2, 1f\n lw t2, 152(t0)\n beq t1, t2, 1f\n"
        "lw t2, 156(t0)\n beq t1, t2, 1f\n lw t2, 160(t0)\n beq t1, t2, 1f\n"
        "lw t1, 136(t0)\n lw t2, 140(t0)\n lw t1, 0(t1)\n bne t1, t2, 1f\n"
        "lui t1, 0x20000\n lw t1, 0x18(t1)\n andi t1, t1, 2\n bnez t1, 1f\n"
        "lui t1, 0x40000\n li t2, %[corta]\n csrwi minstret, 28\n sw t2, 0(t1)\n"
        "lw t1, 24(t0)\n lw t2, 28(t0)\n csrr t0, mscratch\n mret\n"
        "1:\n" GDB_TODOS " sw x\\r, 4*\\r(t0)\n .endr\n"
        "csrr t1, mscratch\n sw t1, 20(t0)\n csrr t1, mepc\n sw t1, 128(t0)\n"
        "addi sp, t0, 816\n call gdb_atender\n"
        "la t0, gdb\n lw t1, 128(t0)\n csrw mepc, t1\n li t1, 0x80\n csrs mstatus, t1\n"
        "lui t1, 0x40000\n csrwi minstret, 0\n sw a0, 0(t1)\n"
        GDB_TODOS " lw x\\r, 4*\\r(t0)\n .endr\n"
        "lw t1, 24(t0)\n lw t2, 28(t0)\n lw t0, 20(t0)\n mret\n .option pop"
        :: [una] "i" (-(GDB_NADA + 1)), [corta] "i" (GDB_DEMORA - 28));
}
void depurar_empezar(void) {
    for (u32 k = 0; k < GDB_PUNTOS; k++) gdb.punto[k] = GDB_LIBRE;
    gdb.punto[GDB_PUNTOS] = (u32)fin;
    gdb.ojo = &gdb.visto;
    SALIDA = 1;                                          // La UART: es el puerto que GDB sabe abrir
    escribir_csr(mtvec, (u32)gdb_entrada);
    escribir_csr(mie, 1 << 16);
}
