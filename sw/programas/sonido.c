// sonido: una caja de música de tres voces, con eco, que toca Noche de paz (F. X. Gruber, 1818). La toca una interrupción,
// que llena la cola cada vez que va a la mitad; el programa queda libre. Se oye en el monitor, por HDMI1, y sale también por A2
// (izquierdo) y A3 (derecho), pines 5 y 6 de J9: con una resistencia de 1 k y un condensador de 10 nF a tierra en cada uno, se le
// puede conectar una bocina con amplificador.
// Termina sola o con q.
#include "misiri.h"

enum { VOCES = 8, ECO = 11000, SEMICORCHEA = 7600 };             // En muestras: 0.23 y 0.16 s
typedef struct { u32 fase, paso; s32 fuerza, izquierda; } voz;   // izquierda: de 0 a 256, qué tanto va por ese lado
static voz voces[VOCES];
static s16 seno[256], eco[2][ECO];
static u32 tonos[12], cual, lleva, falta_melodia, nota, siguiente, lugar;
static volatile u32 tocadas, compas, vacia, trabajo;

// Nota (12 es do, 24 el do de arriba) y cuánto dura, en semicorcheas
static const u8 melodia[][2] = {
    {19, 3}, {21, 1}, {19, 2}, {16, 6}, {19, 3}, {21, 1}, {19, 2}, {16, 6}, {26, 4}, {26, 2}, {23, 6}, {24, 4}, {24, 2}, {19, 6},
    {21, 4}, {21, 2}, {24, 3}, {23, 1}, {21, 2}, {19, 3}, {21, 1}, {19, 2}, {16, 6}, {21, 4}, {21, 2}, {24, 3}, {23, 1}, {21, 2}, {19, 3}, {21, 1}, {19, 2}, {16, 6},
    {26, 4}, {26, 2}, {29, 3}, {26, 1}, {23, 2}, {24, 6}, {28, 6}, {24, 3}, {19, 1}, {16, 2}, {19, 3}, {17, 1}, {14, 2}, {12, 12} };
// El acorde de cada medio compás: tres notas que se tocan una por una
static const u8 acordes[24][3] = {
    {0, 7, 16}, {4, 7, 12}, {0, 7, 16}, {4, 7, 12}, {7, 14, 17}, {2, 11, 17}, {0, 7, 16}, {4, 7, 12},
    {5, 12, 17}, {9, 12, 17}, {0, 7, 16}, {4, 7, 12}, {5, 12, 17}, {9, 12, 17}, {0, 7, 16}, {4, 7, 12},
    {7, 14, 17}, {2, 11, 17}, {0, 7, 16}, {4, 7, 12}, {7, 12, 16}, {7, 11, 17}, {0, 7, 16}, {0, 7, 12} };

static void tocar(u32 n, s32 fuerza, s32 izquierda) {
    voz *v = &voces[cual++ % VOCES];
    v->fase = 0; v->paso = tonos[n % 12] << n / 12; v->fuerza = fuerza << 14; v->izquierda = izquierda;
}

static u32 muestra(void) {
    if (lleva == 0 && nota < 144) {                              // Empieza una semicorchea: 12 compases de 12
        if (falta_melodia == 0) {
            tocar(melodia[siguiente][0] + 12, 9000, 128);
            falta_melodia = melodia[siguiente++][1];
        }
        falta_melodia--;
        if (nota % 2 == 0) tocar(acordes[nota / 6][nota / 2 % 3], 5500, nota % 4 ? 60 : 196);
        compas = nota++ / 12;
    }
    if (++lleva == SEMICORCHEA) lleva = 0;
    s32 i = 0, d = 0;
    for (voz *v = voces; v < voces + VOCES; v++) {
        if (v->fuerza < 1 << 16) continue;
        s32 s = seno[v->fase >> 24] + (seno[(v->fase * 4) >> 24] >> 3);      // El tono y, bajito, dos octavas arriba
        s = s * (v->fuerza >> 14) >> 15;
        v->fase += v->paso;
        v->fuerza -= v->fuerza >> 14;
        i += s * v->izquierda >> 8; d += s * (256 - v->izquierda) >> 8;
    }
    i += eco[1][lugar] >> 2; d += eco[0][lugar] >> 2;            // El eco vuelve por el otro lado
    eco[0][lugar] = i; eco[1][lugar] = d;
    if (++lugar == ECO) lugar = 0;
    return SONIDO_MUESTRA(i, d);
}

static void __attribute__((interrupt("machine"), aligned(4))) atender(void) {
    if (leer_csr(mcause) != 0x80000014) fin(leer_csr(mcause));   // Línea 4: a la cola le quedan 128 o menos
    u32 t = leer_csr(mcycle), caben = SONIDO;
    if (caben == 256 && tocadas) vacia++;
    for (u32 k = caben; k; k--) SONIDO = muestra();
    tocadas += caben;
    trabajo += leer_csr(mcycle) - t;
}

int main(void) {
    // Un seno sin tabla: girar un punto 1/256 de vuelta cada vez
    float x = 32000, y = 0, c = 0.99969882f, s = 0.02454123f;
    for (u32 k = 0; k < 256; k++) { seno[k] = (s16)y; float z = x * c - y * s; y = x * s + y * c; x = z; }
    // Los doce semitonos desde el do de 65.41 Hz: cada uno, 1.0594631 veces el anterior
    float f = 65.40639f * (4294967296.0f / 48000.0f);
    for (u32 k = 0; k < 12; k++, f *= 1.0594631f) tonos[k] = (u32)f;

    imprimir("Noche de paz, a 48,000 muestras por segundo, por HDMI1 y por A2 y A3\n");
    GPIO_FUNCION = 0xC;
    escribir_csr(mtvec, (u32)atender);
    escribir_csr(mie, 1 << 20);
    u32 t = leer_csr(mcycle);
    poner_csr(mstatus, 1 << 3);
    SONIDO = 0;                                                  // Con la primera muestra empieza a pedir
    while (tocadas < 146 * SEMICORCHEA && !((UART_ESTADO & 2) && (UART_DATO & 0xFF) == 'q')) {
        DISPLAY = bcd(compas + 1);                               // El programa hace lo suyo: aquí, contar los compases
        LEDS = 1 << tocadas / SEMICORCHEA % 4;
    }
    quitar_csr(mstatus, 1 << 3);
    t = leer_csr(mcycle) - t;
    GPIO_FUNCION = 0;
    u32 decimos = trabajo / (t / 1000);
    imprimir_num(tocadas); imprimir(" muestras en "); imprimir_tiempo(t); imprimir(". El nucleo uso "); imprimir_num(decimos / 10); imprimir_car('.');
    imprimir_num(decimos % 10); imprimir(" % de su tiempo; la cola se vacio "); imprimir_num(vacia); imprimir(" veces\n");
    COMPROBAR(vacia == 0);
    u32 por_muestra = (t + tocadas / 2) / tocadas;               // La cola guarda 256: por eso no sale exacto si se corta
    COMPROBAR(tocadas < 100000 || (por_muestra > FRECUENCIA / 48000 - 2 && por_muestra < FRECUENCIA / 48000 + 2));
    return 0;
}
