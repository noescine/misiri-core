// jacaranda: un árbol que nace de un chip, en HDMI1 a 1280 x 720 y 60 Hz. Las raíces son pistas, derechas y a 45
// grados, porque alguien las diseñó; las ramas crecen solas hacia unos puntos al azar, y cada una es tan gruesa como lo
// que sostiene. Luego florece y suelta pétalos. Cualquier tecla siembra otro, y al minuto y medio sale solo; q termina.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, X = 800,             // X: el tronco
       ESCENA = 2, LIMPIA = 3, DIBUJOS = 4,           // La noche con el árbol, la noche sola, y las ramas, flores y pétalos sueltos
       PUNTOS = 1400, NODOS = 3000, FLORES = 700, PETALOS = 260,
       PASO = 8, VE = 240, LLEGA = 14,                // Lo que crece una rama cada vez, desde dónde la llama un punto y a qué distancia ya llegó
       CIELO = 1, VIA = 48, ESTRELLA = 49, LUNA = 53, CORTEZA = 69, PASTO = 101, TIERRA = 133, PULSO = 157, FLOR = 173, CHIP = 237 };
typedef struct { float x, y, r; u16 padre; u8 hijos, tam; } Nodo;        // tam: el radio con el que ya se pintó
typedef struct { float x, y, d; u16 cual, vivo; } Punto;                 // cual: la rama más cercana, a d puntos (al cuadrado)
typedef struct { s16 x, y; u8 tam, hasta, tono, forma; } Flor;
typedef struct { float x, y, vel, giro; s32 suelo; } Petalo;
static Nodo nodo[NODOS];
static Punto punto[PUNTOS];
static Flor flor[FLORES];
static Petalo petalo[PETALOS];
static float ax[NODOS], ay[NODOS];                    // Hacia dónde llaman a cada rama; después, cuántas puntas sostiene
static u32 nn, nf, antes[2][PETALOS];
static s16 loma[ANCHO];
static u8 fila[ANCHO] __attribute__((aligned(4)));

static u32 semilla = 20261223;
static u32 azar(void) { semilla ^= semilla << 13; semilla ^= semilla >> 17; semilla ^= semilla << 5; return semilla >> 8; }
static float suerte(void) { return (float)(azar() & 0xFFFF) / 65536.0f; }
static inline float raiz(float x) { asm ("fsqrt.s %0, %0" : "+r"(x)); return x; }
static float limite(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float campana(float x) { x = 1 + x * x; return 1 / (x * x); }     // 1 en medio, y 0 de lejos
static float seno(float a) {                          // a en vueltas, de 0 en adelante
    a -= (float)(s32)a;
    float s = 1;
    if (a > 0.5f) { a -= 0.5f; s = -1; }
    float p = a * (0.5f - a);
    return s * 16 * p / (1.25f - 4 * p);
}
static float grano(s32 x, s32 y) { u32 h = (u32)x * 374761393u + (u32)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return (float)((h ^ h >> 16) & 0xFFFF) / 65536.0f; }
static float ruido(float x, float y) {                // Lomas al azar, sin orillas
    s32 i = (s32)x, j = (s32)y;
    float u = x - (float)i, v = y - (float)j;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    return (grano(i, j) * (1 - u) + grano(i + 1, j) * u) * (1 - v) + (grano(i, j + 1) * (1 - u) + grano(i + 1, j + 1) * u) * v;
}
static float nubes(float x, float y) { return 0.53f * ruido(x, y) + 0.27f * ruido(2 * x + 7, 2 * y) + 0.2f * ruido(4 * x, 4 * y + 3); }
static void degradado(u32 desde, u32 n, u32 a, u32 b) {                  // n colores en la paleta, de a hasta b
    for (u32 k = 0; k < n; k++) {
        u32 c = 0;
        for (u32 s = 0; s < 24; s += 8) c |= (((a >> s & 255) * (n - 1 - k) + (b >> s & 255) * k) / (n - 1)) << s;
        GRAFICO_PALETA[desde + k] = c;
    }
}

static void pintar_noche(void) {
    static const u8 trama[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    static float nube[ANCHO / 8 + 1], luz[ANCHO / 8 + 1];                // Lo que cambia poco a poco se calcula cada 8 puntos
    static s16 pasto[ANCHO];                          // La loma, con las puntas del pasto
    for (s32 i = 0; i < ANCHO; i++) {
        loma[i] = (s16)(516 - 54 * campana((float)(i - X) / 330) - 15 * campana((float)(i - 340) / 180) + 6 * seno((float)i / 580));
        pasto[i] = loma[i] - (s16)(16 * grano(i, 9) * grano(i >> 3, 5));
    }
    for (s32 j = 0; j < ALTO; j++) {
        float y = (float)j, claro = y * y * (38.0f / (480 * 480));
        for (u32 k = 0; k <= ANCHO / 8; k++) {
            float x = (float)(k * 8), n = j < 440 ? nubes(x * 0.011f, y * 0.015f) : nubes(x * 0.018f, y * 0.03f), dx = x - 160, dy = y - 130;
            if (j < 520) {                            // El cielo: la luz de la luna y de la copa, y qué tan cerca está la vía láctea
                luz[k] = limite(claro + 22 * campana(raiz(dx * dx + dy * dy) / 90) + 7 * campana(raiz((x - X) * (x - X) * 0.44f + (y - 180) * (y - 180)) / 260), 0, 46);
                nube[k] = j < 440 ? n * n * 32768 * campana((y - 400 + 0.42f * (x - 200)) / 120) * limite((440 - y) / 110, 0, 1) : n;
            } else {                                  // La tierra, caliente alrededor del chip
                nube[k] = n;
                luz[k] = 5 * n + 17 * campana(raiz((x - X) * (x - X) * 0.3f + (y - 594) * (y - 594)) / 110) * (0.35f + n);
            }
        }
        for (s32 i = 0; i < ANCHO; i++) {
            u32 k = i >> 3, c;
            float t = ((float)trama[(j & 3) * 4 + (i & 3)] + 0.5f) / 16, l = luz[k] + (luz[k + 1] - luz[k]) * (float)(i & 7) * 0.125f + t;
            s32 p = j - pasto[i];
            if (p < 0) {
                u32 a = azar() & 0xFFFF;
                c = j < 440 && (float)a < nube[k] ? VIA : a > 65500 ? ESTRELLA + (a & 3) : CIELO + (u32)l;
                if (i > 112 && i < 208 && j > 82 && j < 178) {                               // La luna, delgada
                    float dx = (float)(i - 160), dy = y - 130, m = 45.5f - raiz(dx * dx + dy * dy), s = raiz((dx - 21) * (dx - 21) + (dy + 14) * (dy + 14)) - 42;
                    if (m > 0) { m = limite(m, 0, 1) * limite(s, 0, 1); c = m > 0.06f ? LUNA + (u32)(m * 15) : CIELO + (u32)(l * 0.6f); }
                }
            } else if ((float)p < 42 - 14 * t) c = PASTO + (u32)limite(10 + 17 * campana((float)(i - X) / 330) - (float)p * 0.42f + 8 * grano(i, j >> 2) + t, 0, 31);
            else c = TIERRA + (u32)limite(j < 520 ? 5 * nube[k] + 17 * campana(raiz((float)((i - X) * (i - X)) * 0.3f + (y - 594) * (y - 594)) / 110) * (0.35f + nube[k]) + t : l, 0, 23);
            fila[i] = c;
        }
        grafico_renglon(ESCENA, j, fila, ANCHO);
        if ((j & 15) == 15 && (UART_ESTADO & 2)) return;                 // Con una tecla ya no la termina
    }
    for (u32 k = 0; k < 14; k++) {                    // Unas estrellas más grandes
        u32 x = 40 + azar() % 1200, y = 10 + azar() % 330, c = ESTRELLA + k % 4;
        if (x > 60 && x < 260 && y < 230) continue;
        gpu_llenar(GPU_LUGAR(ESCENA, x - 2, y), 5, 1, c); gpu_llenar(GPU_LUGAR(ESCENA, x, y - 2), 1, 5, c);
    }
}

// Las ramas son bolitas encimadas, con la luz de un lado; las flores, montones con la orilla deshecha
static void pintar_dibujos(void) {
    for (s32 j = 0; j < 64; j++) {                    // Una bolita de cada radio, del 1 al 32
        for (s32 i = 0; i < 2048 && i < ANCHO; i++) fila[i] = 0;
        for (u32 mitad = 0; mitad < 2; mitad++) {     // Son 2048 puntos de ancho, y fila tiene 1280: en dos partes
            for (s32 i = 0; i < 1024; i++) {
                s32 r = (i + (s32)mitad * 1024) / 64 + 1;
                float u = ((float)(i % 64) + 0.5f) / (float)r - 1, v = ((float)j + 0.5f) / (float)r - 1;
                float luz = limite(0.42f - 0.62f * u - 0.16f * v, 0, 1) * (0.72f + 0.5f * grano((s32)(u * (float)r * 0.6f + 40), r / 4));
                fila[i] = u * u + v * v > 1 + 0.2f / (float)r ? 0 : CORTEZA + (u32)limite(luz * 31, 0, 31);
            }
            for (u32 i = 0; i < 1024; i += 4) *(volatile u32 *)&GRAFICO_IMAGEN(DIBUJOS)[j * 2048 + mitad * 1024 + i] = *(u32 *)&fila[i];
        }
    }
    for (s32 j = 0; j < 128; j++) for (u32 mitad = 0; mitad < 2; mitad++) {                  // Flores: 4 tonos de 7 tamaños, y dos formas
        for (s32 i = 0; i < 1024; i++) {
            s32 cual = (i + (s32)mitad * 1024) / 64, tam = cual % 8, forma = j / 64;
            float r = (float)(5 + 4 * tam), u = ((float)(i % 64) - 31.5f) / r, v = ((float)(j % 64) - 31.5f) / (r * 0.84f);
            float g = grano((i + forma * 777) / 3 + cual * 31, j / 3) * 0.7f + grano(i + cual * 31, j + forma * 555) * 0.3f, q = u * u + v * v + 1.2f * (g - 0.35f);
            float luz = q < 1 ? limite(-0.46f * u - 0.62f * v + 0.55f * raiz(1 - limite(q, 0, 1)), 0, 1) : 0;
            fila[i] = tam > 6 || q >= 1 ? 0 : FLOR + (u32)limite((0.16f + 0.92f * luz) * (0.38f + 0.22f * (float)(cual / 8)) * 63 + 16 * (g - 0.5f), 0, 63);
        }
        for (u32 i = 0; i < 1024; i += 4) *(volatile u32 *)&GRAFICO_IMAGEN(DIBUJOS)[(64 + j) * 2048 + mitad * 1024 + i] = *(u32 *)&fila[i];
    }
    for (s32 j = 0; j < 8; j++) {                     // Pétalos de 8 x 8: ocho giros de tres tonos
        for (s32 i = 0; i < 8 * 24; i++) {
            float a = (float)(i / 8 % 8) / 16, u = (float)(i % 8) - 3.5f, v = (float)j - 3.5f, s = seno(a), c = seno(a + 0.25f), l = (u * c + v * s) / 3.9f, w = (v * c - u * s) / 2;
            fila[i] = l * l + w * w < 1 ? FLOR + 26 + 12 * (i / 64) + (u32)(6 - 6 * w) : 0;
        }
        grafico_renglon(DIBUJOS, 192 + j, fila, 8 * 24);
    }
}

// ---- El chip y sus pistas: puntos de cuatro en cuatro, desde su orilla hasta el agujero
static const u8 pistas[14][8] = {
    { 188,133, 176,133, 168,125, 150,125 }, { 188,136, 172,136, 166,130, 128,130 }, { 188,139, 156,139, 152,135, 118,135 }, { 188,142, 170,142, 164,148, 146,148 }, { 188,145, 176,145, 166,155, 152,155 },
    { 236,133, 248,133, 255,126, 255,126 }, { 236,136, 250,136, 255,131, 255,131 }, { 236,139, 252,139, 255,136, 255,136 }, { 236,142, 246,142, 252,148, 255,148 }, { 236,145, 244,145, 254,155, 255,155 },
    { 196,150, 196,153, 188,161, 172,161 }, { 206,150, 206,160, 206,160, 206,160 }, { 218,150, 218,160, 218,160, 218,160 }, { 228,150, 228,153, 236,161, 252,161 } };
static const u8 mas[14] = { 0, 0, 0, 0, 0, 20, 44, 58, 42, 26, 0, 0, 0, 0 };                 // Lo que sigue derecho, a la derecha de 255
static void pintar_pistas(u32 hasta) {                // Las primeras cuadritas de 4 x 4 de todas; el color corre con la paleta
    for (u32 k = 0; k < 14; k++) {
        s32 x = pistas[k][0], y = pistas[k][1];
        u32 n = 0;
        for (u32 i = 1; i < 5; i++) {
            s32 xf = i < 4 ? pistas[k][2 * i] : pistas[k][6] + mas[k], yf = pistas[k][i < 4 ? 2 * i + 1 : 7];
            while ((x != xf || y != yf) && n < hasta) {
                x += (xf > x) - (xf < x); y += (yf > y) - (yf < y);
                if (++n + 1 >= hasta) gpu_llenar(GPU_LUGAR(ESCENA, x * 4 - 48, y * 4 + 36), 4, 4, PULSO + (n & 15));
            }
        }
        if (n < hasta && n + 3 > hasta) {
            gpu_llenar(GPU_LUGAR(ESCENA, x * 4 - 52, y * 4 + 28), 12, 20, PULSO + (n & 15)); gpu_llenar(GPU_LUGAR(ESCENA, x * 4 - 56, y * 4 + 32), 20, 12, PULSO + (n & 15));
            gpu_llenar(GPU_LUGAR(ESCENA, x * 4 - 51, y * 4 + 33), 10, 10, TIERRA);
        }
    }
    s32 y = 556 - (s32)hasta * 2;                     // Y las seis que suben al tronco
    if (y > loma[X] - 4) for (s32 i = 0; i < 6; i++) gpu_llenar(GPU_LUGAR(ESCENA, X - 1 + (2 * i - 5) * (3 + (y - 440) / 36), y), 3, 3, PULSO + (-(hasta / 2) & 15));
}
static void pintar_chip(void) {
    gpu_llenar(GPU_LUGAR(ESCENA, X - 96, 556), 192, 80, CHIP); gpu_llenar(GPU_LUGAR(ESCENA, X - 92, 560), 184, 72, CHIP + 1);
    gpu_llenar(GPU_LUGAR(ESCENA, X - 82, 568), 8, 8, CHIP);
}

// ---- El árbol
static void bolita(float x, float y, u32 r) { gpu_copiar(GPU_LUGAR(DIBUJOS, (r - 1) * 64, 0), GPU_LUGAR(ESCENA, (u32)x - r, (u32)y - r), 2 * r, 2 * r, GPU_TRANSPARENTE(0)); }
static void rama(u32 j) {                             // De donde nace a donde llega
    const Nodo *b = &nodo[j], *a = &nodo[b->padre];
    for (u32 k = 1; k <= 4; k++) { float t = (float)k * 0.25f; bolita(a->x + (b->x - a->x) * t, a->y + (b->y - a->y) * t, (u32)limite(a->r + (b->r - a->r) * t, 1, 32)); }
}
static u32 crecer(float x, float y, u32 padre) {
    Nodo *n = &nodo[nn];
    n->x = x; n->y = y; n->r = 1; n->padre = padre; n->hijos = 0; n->tam = 0;
    if (nn) nodo[padre].hijos++;
    if (nn >= 8) for (u32 i = 0; i < PUNTOS; i++) if (punto[i].vivo) {   // ¿Les queda más cerca que la que tenían?
        float dx = punto[i].x - x, dy = punto[i].y - y, d = dx * dx + dy * dy;
        if (d < punto[i].d) { punto[i].d = d; punto[i].cual = nn; }
    }
    return nn++;
}
static void sembrar(void) {                           // Los puntos llenan una copa ancha y baja, de cinco lóbulos
    static const s16 l[5][4] = { { 0, 170, 232, 116 }, { -184, 216, 136, 76 }, { 184, 210, 152, 80 }, { -88, 134, 144, 84 }, { 112, 128, 144, 78 } };
    for (u32 i = 0; i < PUNTOS; i++) {
        const s16 *c = l[azar() % 5];
        float a = suerte(), q = raiz(suerte());
        punto[i].x = X + c[0] + seno(a + 0.25f) * q * c[2]; punto[i].y = c[1] + seno(a) * q * c[3]; punto[i].vivo = 1; punto[i].d = VE * VE;
    }
    nn = 0;
    float curva = suerte() * 24 - 12;
    u32 u = crecer(X, (float)loma[X] + 6, 0);
    for (u32 k = 1; k <= 13; k++) u = crecer(X + curva * seno((float)k * 0.035f), (float)loma[X] + 6 - (float)k * PASO, u);
}
static u32 paso_del_arbol(void) {                     // Cada punto llama a la rama que tiene más cerca. 0 cuando ya nadie llama
    u32 n = nn;
    for (u32 j = 0; j < n; j++) ax[j] = ay[j] = 0;
    for (u32 i = 0; i < PUNTOS; i++) if (punto[i].vivo && punto[i].d < VE * VE) {
        if (punto[i].d < LLEGA * LLEGA) { punto[i].vivo = 0; continue; }
        u32 j = punto[i].cual;
        float d = 1 / raiz(punto[i].d);
        ax[j] += (punto[i].x - nodo[j].x) * d; ay[j] += (punto[i].y - nodo[j].y) * d;
    }
    for (u32 j = 0; j < n && nn < NODOS; j++) if ((ax[j] != 0 || ay[j] != 0) && nodo[j].hijos < 4) {
        float d = 1 / raiz(ax[j] * ax[j] + ay[j] * ay[j] + 0.01f), dx = ax[j] * d + suerte() * 0.9f - 0.45f, dy = ay[j] * d + suerte() * 0.9f - 0.45f;
        d = PASO / raiz(dx * dx + dy * dy + 0.01f);
        crecer(nodo[j].x + dx * d, nodo[j].y + dy * d, j);
    }
    for (u32 j = 0; j < nn; j++) ax[j] = nodo[j].hijos ? 0 : 1;          // El grueso: el área de una rama es la suma de las que salen de ella
    for (u32 j = nn; j-- > 1; ) ax[nodo[j].padre] += ax[j];
    for (u32 j = 0; j < nn; j++) { nodo[j].r = 0.6f + 0.95f * raiz(ax[j]); if (j < 10) nodo[j].r *= 1 + 0.007f * (float)((10 - j) * (10 - j)); }
    for (u32 j = 1; j < nn; j++) if ((u32)nodo[j].r > nodo[j].tam) { rama(j); nodo[j].tam = (u32)nodo[j].r; }
    return nn > n && nn < NODOS;
}
static void brotes(void) {                            // En casi todas las puntas, y en algunas ramas delgadas
    nf = 0;
    for (u32 j = 14; j < nn && nf < FLORES; j++) if (nodo[j].hijos ? nodo[j].r < 2.6f && azar() % 8 < 5 : 1) {
        Flor *f = &flor[nf];
        f->x = (s16)limite(nodo[j].x + suerte() * 12 - 6, 34, ANCHO - 34); f->y = (s16)limite(nodo[j].y + suerte() * 12 - 6, 34, 420);
        u32 adelante = azar() & 1, tono = (u32)limite(2.6f - (float)(f->y - 40) / 150 + suerte() - 0.5f, 0, 2);
        f->tono = adelante ? tono + 1 : tono / 2; f->hasta = 1 + azar() % 5; f->forma = (azar() & 3) | adelante << 2; f->tam = 0; nf++;
    }
}
static void florecer(u32 k) {                         // Un tamaño más; las de atrás dejan ver las ramas
    Flor *f = &flor[k];
    if (f->tam > f->hasta) return;
    s32 r = 6 + 4 * f->tam;
    gpu_copiar(GPU_LUGAR(DIBUJOS, f->tono * 512 + f->tam * 64 + 32 - r, 64 + (f->forma & 1) * 64 + 32 - r), GPU_LUGAR(ESCENA, f->x - r, f->y - r), 2 * r, 2 * r,
               GPU_TRANSPARENTE(0) | (f->tono < 2 && f->forma & 2 ? GPU_ESPEJO_X : 0));
    if (!(f->forma & 4)) for (u32 j = 1; j < nn; j++) if (nodo[j].x > f->x - r - 4 && nodo[j].x < f->x + r + 4 && nodo[j].y > f->y - r - 4 && nodo[j].y < f->y + r + 4) rama(j);
    f->tam++;
}
static void soltar(Petalo *p) {                       // De una flor cualquiera
    const Flor *f = &flor[azar() % nf];
    p->x = f->x; p->y = f->y + 10; p->vel = 0.55f + suerte() * 0.7f; p->giro = suerte() * 8; p->suelo = 2 + azar() % 26;
}

// Un cuadro más. Las pistas y las estrellas solo cambian de color: moverlas no cuesta nada
static u32 reloj;
static void colores(void) {
    reloj++;
    for (u32 k = 0; k < 16; k++) { u32 b = (k + reloj / 3) & 15, f = b < 5 ? (5 - b) * 51 : 0; GRAFICO_PALETA[PULSO + k] = (190 + f * 65 / 255) << 16 | (104 + f * 140 / 255) << 8 | (24 + f * 170 / 255); }
    for (u32 k = 0; k < 4; k++) { u32 b = 170 + (s32)(80 * seno((float)(reloj % 240) / 240 + (float)k * 0.25f)); GRAFICO_PALETA[ESTRELLA + k] = b * 0x010101; }
}
static u32 cuadro(u32 pagina) {                       // Devuelve la tecla, si hay
    static u32 ultimo;
    colores();
    gpu_esperar();
    if (pagina == ESCENA) while (leer_csr(mcycle) - ultimo < FRECUENCIA / 60) ;              // La página no cambia: no hay a quién esperar
    ultimo = leer_csr(mcycle);
    grafico_ver(pagina, 1);
    return UART_ESTADO & 2 ? (u32)leer_car() : 0;
}
static void letrero(void) { pantalla_car('\f'); for (const char *s = "MISIRI"; *s; s++) pantalla_car(*s); }

static u32 vivir(void) {                              // Un árbol, desde la semilla; devuelve la tecla que lo termina, o 0
    u32 k;
    gpu_copiar(GPU_LUGAR(LIMPIA, 0, 0), GPU_LUGAR(ESCENA, 0, 0), ANCHO, ALTO, 0);
    for (u32 n = 2; n < 130; n++) { pintar_pistas(n); if ((k = cuadro(ESCENA))) return k; }
    sembrar();
    for (u32 sigue = 1; sigue; ) { sigue = paso_del_arbol(); for (u32 n = 0; n < 5; n++) if ((k = cuadro(ESCENA))) return k; }
    brotes();
    imprimir("jacaranda: "); imprimir_num(nn); imprimir(" ramas y "); imprimir_num(nf); imprimir(" flores\n");
    letrero();
    for (u32 vuelta = 0; vuelta < 2; vuelta++) for (u32 n = 0; n < nf + 64; n += 4) {        // Primero las de atrás; 16 tamaños a la vez, en ola
        for (u32 f = n < 63 ? 0 : n - 63; f <= n && f < nf; f++) if ((u32)flor[f].forma >> 2 == vuelta && ((n - f) & 7) < 4) florecer(f);
        if ((k = cuadro(ESCENA))) return k;
    }
    gpu_copiar(GPU_LUGAR(ESCENA, 0, 0), GPU_LUGAR(0, 0, 0), ANCHO, ALTO, 0);
    gpu_copiar(GPU_LUGAR(ESCENA, 0, 0), GPU_LUGAR(1, 0, 0), ANCHO, ALTO, 0);
    for (u32 i = 0; i < PETALOS; i++) { soltar(&petalo[i]); petalo[i].y -= (float)(i * 5); }
    for (u32 t = 0, pag = 0; t < 90 * 60; t++, pag ^= 1) {                                   // Pétalos: cada página borra solo lo suyo
        float viento = -0.35f - 0.55f * seno((float)t / 900) + 0.25f * seno((float)t / 370);
        if (t > 1) for (u32 i = 0; i < PETALOS; i++) if (antes[pag][i]) gpu_copiar(GPU_LUGAR(ESCENA, 0, 0) + antes[pag][i], GPU_LUGAR(pag, 0, 0) + antes[pag][i], 8, 8, 0);
        for (u32 i = 0; i < PETALOS; i++) {
            Petalo *p = &petalo[i];
            p->giro += 0.05f; p->y += p->vel; antes[pag][i] = 0;
            if (p->y < 30) continue;                  // Todavía no se suelta
            p->x += (viento + 0.9f * seno(p->giro * 0.31f)) * p->vel;
            if (p->x < 6 || p->x > ANCHO - 14) { soltar(p); continue; }
            u32 de = GPU_LUGAR(DIBUJOS, ((u32)p->giro & 7) * 8 + i % 3 * 64, 192), en = GPU_LUGAR(0, (u32)p->x, (u32)p->y);
            if ((s32)p->y > loma[(u32)p->x] + p->suelo - 8) {                                // Llegó al pasto: ahí se queda
                gpu_copiar(de, GPU_LUGAR(ESCENA, 0, 0) + en, 8, 8, GPU_TRANSPARENTE(0));
                gpu_copiar(de, GPU_LUGAR(pag ^ 1, 0, 0) + en, 8, 8, GPU_TRANSPARENTE(0));
                soltar(p);
            } else antes[pag][i] = en;
            gpu_copiar(de, GPU_LUGAR(pag, 0, 0) + en, 8, 8, GPU_TRANSPARENTE(0));
        }
        if ((k = cuadro(pag))) return k;
    }
    return 0;
}

int main(void) {
    video_modo(1);                                    // 1280 x 720 a 60 Hz
    grafico_esperar();
    GRAFICO_PALETA[0] = 0;
    degradado(CIELO, 47, 0x080D1C, 0x2A4C9C); GRAFICO_PALETA[VIA] = 0x6A62B4;
    degradado(LUNA, 16, 0x1C2A54, 0xFFFAE2);
    degradado(CORTEZA, 32, 0x1C1430, 0xBCA4D2);
    degradado(PASTO, 32, 0x0C2A28, 0x54B858);
    degradado(TIERRA, 24, 0x0C1016, 0xC8641E);
    degradado(FLOR, 16, 0x1E1850, 0x5C2CB2); degradado(FLOR + 15, 18, 0x5C2CB2, 0xA848E8); degradado(FLOR + 32, 18, 0xA848E8, 0xDC96FF); degradado(FLOR + 49, 15, 0xDC96FF, 0xFFF4FF);
    GRAFICO_PALETA[CHIP] = 0x40E0E0; GRAFICO_PALETA[CHIP + 1] = 0x0C141C;
    gpu_llenar(GPU_LUGAR(ESCENA, 0, 0), ANCHO, ALTO, 0);
    gpu_esperar();
    pantalla_formato(6, 1, 1, 0);                     // El letrero del chip
    pantalla_lugar(X - 48, 580);
    colores();
    grafico_ver(ESCENA, 1);
    pintar_dibujos();
    pintar_noche();
    pintar_chip();
    letrero();
    gpu_copiar(GPU_LUGAR(ESCENA, 0, 0), GPU_LUGAR(LIMPIA, 0, 0), ANCHO, ALTO, 0);
    while (vivir() != 'q') ;
    return 0;
}
