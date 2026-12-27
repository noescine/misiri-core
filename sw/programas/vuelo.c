// VUELO: pasear en avioneta sobre un mapa de alturas, a 1280x720 y 60 cuadros por segundo. Para MISIRI (60 MHz y GPU).
//
// Flechas o WASD: girar, subir y bajar     Q / Z: mas y menos motor     C: camara     M: mapa
// N: otro paisaje     I: invertir subir y bajar     P: piloto automatico (asi empieza; cualquier tecla de vuelo te da el control)     K: callar
//
// Como funciona: el mundo son 256 x 256 alturas de 12 bits, y al salir por una orilla se entra por la otra. Se dibuja como un arbol
// de cuadros: el de lejos es grande y el de cerca se parte en cuatro, hasta 6 veces. Todos llevan 64 x 64 puntos de textura,
// asi que lo cercano tiene mas detalle. La textura se calcula una sola vez, con su sol y sus sombras, y se guarda en la DDR3: el
// nucleo hace las que faltan en el tiempo que le sobra de cada cuadro. Los cuadros se pintan de lejos a cerca, sin Z.
#pragma GCC optimize("Os", "no-tree-ch", "no-move-loop-invariants", "no-jump-tables", "no-tree-loop-im")
#include "misiri.h"

#define AQUI static inline __attribute__((always_inline))     // Tan chicas que llamarlas cuesta mas que hacerlas
#define RAPIDO __attribute__((noinline, optimize("O2", "tree-ch", "move-loop-invariants", "tree-loop-im")))
enum { ANCHO = 1280, ALTO = 720, N = 256, NIVELES = 6, LISTO = 262144 };
enum { AGUA, ARENA, PASTO, PRADO, BOSQUE, ROCA, ROCA2, NIEVE, SIEMBRA, CAMINO = 12, MATERIALES };
enum { P_CIELO = MATERIALES * 8, CIELOS = 24, P_AVION = P_CIELO + CIELOS, P_BLANCO = P_AVION + 32, P_NEGRO, P_NUBE, P_BRILLO = P_NUBE + 4, P_BRUMA = P_BRILLO + 4 };   // La paleta
#define FOCO 880.0f                                       // De lado a lado se ven 72 grados
#define CERCA 0.08f
#define LEJOS 125.0f                                      // Un cuadro del mapa mide unos 50 m: se ven 6 km

typedef struct { float x, y, z; } vec;
typedef struct { float x, y, u, v, luz, cx, cy, cz; s32 ix, iy; u32 o; } vert;    // En la pantalla, en la textura, y visto desde la camara
typedef struct {
    const char *nombre;
    float grande, cresta, alto, mar, terraza, nieve, bosque, campo;    // Forma y reparto del paisaje
    u32 color[MATERIALES + 1], arriba, bruma, sol, sombra;             // El primero y el ultimo color son el agua baja y la honda
} paisaje;
static const paisaje PAISAJES[4] = {
    { "ISLAS", 1.0f, 0.2f, 26.0f, 0.43f, 0, 99, 0.50f, 0.80f, { 0x58D8C4, 0xF4E0A8, 0x86B84C, 0x64A03C, 0x2E7034, 0x948A7C, 0xA08058, 0xF4F8FF, 0xC8C060, 0x98B850, 0x8C6C44, 0xB8C070, 0xD0C098, 0x083C80 }, 0x2060C8, 0xB8DCF0, 0xFFF0D0, 0x687CA0 },
    { "ONDA_SIERRA", 0.2f, 1.0f, 27.0f, 0.24f, 0, 11.0f, 0.42f, 0.84f, { 0x3C98A8, 0xB0A890, 0x8CA050, 0x6C8C44, 0x28503A, 0x868280, 0x6C645C, 0xF4F8FF, 0xC4B860, 0x88A448, 0x7C6444, 0xA8B460, 0xB8AC8C, 0x103C60 }, 0x2458B0, 0xC4DCF0, 0xFFF4E0, 0x687CA0 },
    { "BARRANCAS", 0.0f, 0.0f, 18.0f, 0.13f, 4.0f, 99, 0.86f, 2.0f, { 0x58A898, 0xE8B878, 0xD09858, 0xB08848, 0x788040, 0xD87840, 0xA84C2C, 0xF0C890, 0xC4B860, 0x88A448, 0x7C6444, 0xA8B460, 0xE0C090, 0x1C5870 }, 0x3070C0, 0xF0D8B8, 0xFFE8C0, 0x806090 },
    { "OTONO", 0.6f, 0.5f, 19.0f, 0.30f, 0, 99, 0.50f, 0.74f, { 0x6898A0, 0xC8B080, 0xB0A448, 0xC89840, 0xC05C20, 0x8C8078, 0x907050, 0xF4F8FF, 0xE8C858, 0xB4B048, 0x885838, 0xD8A848, 0xD8C8A0, 0x204868 }, 0x4868B0, 0xF8D0A8, 0xFFD8A0, 0x685C90 },
};
static const paisaje *aqui;

// ---- La memoria: 96 KiB de alturas; lo chico va al final
static u8 alto_[N * N], bajo_[N * N / 2];                   // 12 bits: los 8 de arriba y los 4 de abajo
static u32 listos[683];                                    // Un bit por textura ya hecha, de los 6 niveles
static u8 mini[1360], maxi[1360];                          // Lo mas bajo y lo mas alto de cada cuadro de 8, 16, 32 y 64
static vert red[9];
static float fila_a[66], fila_b[66], gris_a[66], gris_b[66], humedo[66], peso[32][4];
static u8 puntos[256] __attribute__((aligned(4)));
static u32 semilla, pag, nivel;
enum { ORDENES = 3000 };
static u32 ordenes[ORDENES]; static volatile u32 entra, sale;       // La lista de ordenes para la GPU

AQUI float raiz(float x) { return __builtin_sqrtf(x); }
AQUI float mayor(float a, float b) { return __builtin_fmaxf(a, b); }
AQUI float menor(float a, float b) { return __builtin_fminf(a, b); }
AQUI float entre(float x, float a, float b) { return menor(mayor(x, a), b); }
AQUI s32 fijo(float x) { return (s32)(x * 65536.0f); }
static float seno(float a) {
    a *= 0.15915494f; a -= (float)(s32)(a < 0 ? a - 0.5f : a + 0.5f);
    float y = a * (8.0f - 16.0f * __builtin_fabsf(a));
    return y * (0.775f + 0.225f * __builtin_fabsf(y));
}
static float coseno(float a) { return seno(a + 1.5707963f); }
AQUI u32 revuelve(u32 x, u32 z) { u32 h = x * 374761393u + z * 668265263u + semilla; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
AQUI float azar2(u32 x, u32 z) { return (float)(s32)(revuelve(x, z) & 0xFFFF) * (1 / 65536.0f); }

AQUI float altura(u32 x, u32 z) {                 // En cuadros del mapa; 0 es el nivel del mar
    u32 i = (z & 255) << 8 | (x & 255);
    return (float)(s32)((u32)alto_[i] << 4 | (bajo_[i >> 1] >> (i & 1) * 4 & 15)) * (1 / 128.0f) - 4.0f;
}
static float suelo(float x, float z) {                     // Entre cuatro alturas
    s32 i = (s32)(x + 1024.0f), j = (s32)(z + 1024.0f); float u = x + 1024.0f - (float)i, v = z + 1024.0f - (float)j;
    float a = altura(i, j), b = altura(i + 1, j), c = altura(i, j + 1), d = altura(i + 1, j + 1);
    a += (b - a) * u; c += (d - c) * u;
    return mayor(a + (c - a) * v, 0);
}

// ---- El relieve: ruido que se suaviza donde ya esta empinado, como lo dejaria la lluvia
static RAPIDO float ruido(float x, float z, u32 mascara, u32 capa_, float *dx, float *dz) {
    static struct { s32 i, j; u32 de; float a, b, c, d; } vistas[16];    // Las cuatro esquinas de la ultima vez: casi siempre son las mismas
    s32 i = (s32)x, j = (s32)z; float u = x - (float)i, v = z - (float)j; typeof(vistas[0]) *w = &vistas[capa_ / 64 & 15];
    if (w->i != i || w->j != j || w->de != semilla + capa_) {
        w->i = i; w->j = j; w->de = semilla + capa_;
        w->a = azar2((i & mascara) + capa_, j & mascara); w->b = azar2(((i + 1) & mascara) + capa_, j & mascara);
        w->c = azar2((i & mascara) + capa_, (j + 1) & mascara); w->d = azar2(((i + 1) & mascara) + capa_, (j + 1) & mascara);
    }
    float a = w->a, b = w->b, c = w->c, d = w->d;
    float su = u * u * (3 - 2 * u), sv = v * v * (3 - 2 * v), k = a - b - c + d;
    *dx = 6 * u * (1 - u) * (b - a + k * sv); *dz = 6 * v * (1 - v) * (c - a + k * su);
    return a + (b - a) * su + (c - a) * sv + k * su * sv;
}
static RAPIDO void levantar(void) {
    for (u32 z = 0; z < N; z++) {
        for (u32 x = 0; x < N; x++) {
            float f = 4 / 256.0f, a = 0.5f, s = 0, dx = 0, dz = 0, p, q, m;
            // La primera capa tuerce a las demas, para que no se note la cuadricula
            float wx = (float)x + 14 * ruido(x * (8 / 256.0f), z * (8 / 256.0f), 7, 900, &p, &q), wz = (float)z + 14 * ruido(x * (8 / 256.0f), z * (8 / 256.0f), 7, 960, &p, &q);
            for (u32 o = 0; o < 6; o++) {
                float r = ruido(wx * f, wz * f, (4 << o) - 1, o * 64, &p, &q), c = 1 - __builtin_fabsf(2 * r - 1);
                if (o < 3) r += (c * c - r) * aqui->cresta;     // Donde el ruido cruza la mitad queda una cresta
                dx += p; dz += q;
                s += a * r / (1 + 0.6f * (dx * dx + dz * dz));
                a *= 0.5f; f *= 2;
            }
            m = ruido(x * (4 / 256.0f), z * (4 / 256.0f), 3, 700, &p, &q);
            s = (s * (1 - 0.45f * aqui->grande) + m * 0.45f * aqui->grande - aqui->mar) / (1 - aqui->mar);
            s = s > 0 ? s * (0.35f + s * 1.5f) : s * 0.4f;
            if (aqui->terraza > 0 && s > 0) {                  // Mesetas: casi todo el alto se sube en paredes
                float t = s * aqui->terraza * 2, e = (float)(s32)t, w = t - e;
                w = entre((w - 0.55f) * 3.2f, 0, 1); s = (e + w * w * (3 - 2 * w) + 0.12f * (t - e)) / (aqui->terraza * 2);
            }
            s32 h = (s32)((s * aqui->alto + 4.0f) * 128.0f); h = h < 0 ? 0 : h > 4095 ? 4095 : h;
            u32 i = z << 8 | x;
            alto_[i] = h >> 4; bajo_[i >> 1] = i & 1 ? (bajo_[i >> 1] & 15) | (h & 15) << 4 : h & 15;
        }
    }
    // Lo mas bajo y lo mas alto, para saber que cuadros se asoman a la pantalla
    u32 k = 0;
    for (u32 z = 0; z < N; z += 8) for (u32 x = 0; x < N; x += 8, k++) {
        u32 a = 255, b = 0;
        for (u32 j = 0; j <= 8; j++) for (u32 i = 0; i <= 8; i++) { u32 p = ((z + j) & 255) << 8 | ((x + i) & 255), h = alto_[p], t = h + ((bajo_[p >> 1] >> (p & 1) * 4 & 15) != 0); if (h < 32) h = t = 32; if (h < a) a = h; if (t > b) b = t; }
        mini[k] = a; maxi[k] = b;
    }
    for (u32 lado = 32, antes = 0; lado > 4; antes += lado * lado, lado /= 2)
        for (u32 z = 0; z < lado; z += 2) for (u32 x = 0; x < lado; x += 2, k++) {
            const u8 *p = &mini[antes + z * lado + x], *q = &maxi[antes + z * lado + x];
            u32 a = p[0] < p[1] ? p[0] : p[1], b = q[0] > q[1] ? q[0] : q[1];
            if (p[lado] < a) a = p[lado];
            if (p[lado + 1] < a) a = p[lado + 1];
            if (q[lado] > b) b = q[lado];
            if (q[lado + 1] > b) b = q[lado + 1];
            mini[k] = a; maxi[k] = b;
        }
}

// ---- La paleta: 13 materiales de 8 tonos, el cielo, la avioneta, y lo que se ve a traves de la bruma, repartido por promedios
static u32 mezcla(u32 a, u32 b, float t) {
    u32 r = 0, f = (u32)(t * 256.0f);
    for (u32 s = 0; s < 24; s += 8) r |= ((a >> s & 255) * (256 - f) + (b >> s & 255) * f) >> 8 << s;
    return r;
}
static u32 porluz(u32 c, u32 luz) {
    u32 r = 0;
    for (u32 s = 0; s < 24; s += 8) { u32 v = (c >> s & 255) * (luz >> s & 255) / 230; r |= (v > 255 ? 255 : v) << s; }
    return r;
}
static u32 pal[256];
static RAPIDO void renglon_en(u32 donde, u32 n) {          // De puntos a la DDR3
    volatile u32 *p = (volatile u32 *)(0x28000000 + donde); const u32 *o = (const u32 *)puntos;
    for (n /= 4; n; n -= 4, p += 4, o += 4) { p[0] = o[0]; p[1] = o[1]; p[2] = o[2]; p[3] = o[3]; }
}
static RAPIDO u32 parecido(u32 c, u32 desde, u32 hasta) {
    s32 r = c >> 16, g = c >> 8 & 255, b = c & 255; u32 mejor = desde, d0 = ~0u;
    for (u32 k = desde; k < hasta; k++) {
        s32 x = (s32)(pal[k] >> 16) - r, y = (s32)(pal[k] >> 8 & 255) - g, z = (s32)(pal[k] & 255) - b; u32 d = x * x * 3 + y * y * 4 + z * z * 2;
        if (d < d0) { d0 = d; mejor = k; }
    }
    return mejor;
}
static float bruma(u32 l) { return l >= 7 ? 0 : (7 - l) * (0.96f / 7); }
static RAPIDO void colores(void) {
    for (u32 k = 0; k < MATERIALES * 8; k++)
        pal[k] = k < 8 ? porluz(mezcla(aqui->color[MATERIALES], aqui->color[0], k / 7.0f), aqui->sol) : porluz(aqui->color[k / 8], mezcla(aqui->sombra, aqui->sol, (k & 7) / 7.0f));
    for (u32 k = 0; k < CIELOS; k++) { float t = 1 - (float)k / (CIELOS - 1); pal[P_CIELO + k] = mezcla(aqui->arriba, aqui->bruma, t * t); }
    static const u32 AVION[4] = { 0xE83020, 0xF8F4E8, 0x305078, 0x383C44 };
    for (u32 k = 0; k < 32; k++) pal[P_AVION + k] = porluz(AVION[k / 8], mezcla(0x606C88, 0xFFFAF0, (k & 7) / 7.0f));
    pal[P_BLANCO] = 0xFFFFFF; pal[P_NEGRO] = 0x101418;
    for (u32 k = 0; k < 4; k++) { pal[P_NUBE + k] = mezcla(aqui->bruma, porluz(0xF0F0F4, aqui->sol), 0.25f + k * 0.25f); pal[P_BRILLO + k] = pal[4]; }
    // Los colores que quedan se acomodan donde mas falta hacen
    for (u32 k = P_BRUMA; k < 256; k++) pal[k] = mezcla(pal[8 + revuelve(k, 5) % (P_CIELO - 8)], aqui->bruma, bruma(revuelve(k, 9) % 7));
    for (u32 vez = 0; vez < 5; vez++) {
        u32 (*suma)[4] = (u32 (*)[4])ordenes;                  // La lista de ordenes esta vacia: se presta
        memset(suma, 0, 4096);
        for (u32 l = 0; l < 7; l++) for (u32 k = 0; k < P_CIELO; k++) {
            u32 c = mezcla(pal[k], aqui->bruma, bruma(l)); u32 *s = suma[parecido(c, 0, 256)], w = k < 8 ? 5 : 1;       // El agua cuenta mas: es lo que mas se ve de lejos
            s[0] += (c >> 16) * w; s[1] += (c >> 8 & 255) * w; s[2] += (c & 255) * w; s[3] += w;
        }
        for (u32 k = P_BRUMA; k < 256; k++) { u32 *s = suma[k]; if (s[3]) pal[k] = s[0] / s[3] << 16 | s[1] / s[3] << 8 | s[2] / s[3]; }
    }
    for (u32 k = 0; k < 256; k++) GRAFICO_PALETA[k] = pal[k];
    for (u32 l = 0; l < 8; l++) {                              // Los 8 niveles de luz de la GPU son 8 de bruma
        for (u32 k = 0; k < 256; k++) puntos[k] = l == 7 || (k >= P_CIELO && (k < P_BRILLO || k >= P_BRUMA || l > 4)) ? k : parecido(mezcla(pal[k], aqui->bruma, bruma(l)), 0, 256);
        renglon_en(GPU_LUGAR(4, 1536, 1000 + l), 256);
    }
    for (u32 y = 0; y < 32; y++) {                             // Los colores de la avioneta: u es el tono y v, el color; abajo, la sombra
        for (u32 x = 0; x < 16; x++) puntos[x] = y < 4 && x < 8 ? P_AVION + y * 8 + x : (x ^ y) & 1 ? P_NEGRO : 0;
        renglon_en(GPU_LUGAR(4, 1800, 1000 + y), 16);
    }
    gpu_cargar(GPU_LUGAR(4, 1536, 1000), GPU_LUCES, 256, 8);
    for (u32 y = 0; y < 64; y++) {                             // Una nube: plana abajo y con bultos arriba
        for (u32 x = 0; x < 64; x++) {
            float p, q, u = (x - 31.5f) / 31.5f, w = (y - 50.0f) / (y < 50 ? 46.0f : 11.0f), g = 0.55f * ruido(x / 11.0f, y / 9.0f, 63, 300, &p, &q) + 0.3f * ruido(x / 5.0f, y / 4.0f, 63, 400, &p, &q) + 0.15f * ruido(x / 2.0f, y / 2.0f, 63, 500, &p, &q);
            float e = 1 - u * u - w * w + (g - 0.62f) * 1.3f, d = azar2(x, y);
            puntos[x] = e < 0.10f + d * 0.16f ? 0 : P_NUBE + (u32)entre(1.0f + (g - 0.5f) * 5 + (32 - (float)y) / 13 - u * 1.2f + d, 0, 3.9f);
        }
        renglon_en(GPU_LUGAR(4, 1536, 1030 + y), 64);
    }
}

// ---- Las texturas: el nivel n tiene 2^n puntos por cuadro del mapa. Cada una se hace por renglones, para no detener el vuelo
static u32 lugar(u32 n, u32 x, u32 z) {                    // Donde vive en la DDR3 la textura (x, z) del nivel n
    if (n < 3) return GPU_LUGAR(4, x * 64 + (n == 1 ? 1024 : n == 0 ? 1536 : 0), z * 64);
    if (n == 3) return GPU_LUGAR(5, x * 64, z * 64);
    return GPU_LUGAR((n == 4 ? 6 + (z >> 5) * 2 : 16 + (z >> 5) * 4) + (x >> 5), (x & 31) * 64, (z & 31) * 64);
}
AQUI u32 bit(u32 n, u32 x, u32 z) { return ((16u << 2 * n) - 16) / 3 + (z << (n + 2)) + x; }
AQUI u32 lista(u32 b) { return listos[b >> 5] >> (b & 31) & 1; }
static struct { u32 n, x, z, y, activa; } obra;
static struct { u32 n, x, z; float d; } falta;

static RAPIDO void capa(float *r, u32 gx, u32 gz, u32 lp, float amp) {   // Suma ruido de una altura al azar cada 2^lp puntos
    u32 p = 1u << lp, m = (256u << obra.n >> lp) - 1, zz = gz >> lp, xx = gx >> lp;
    float inv = 1.0f / (float)p, v = (float)(gz & (p - 1)) * inv; v = v * v * (3 - 2 * v);
    u32 sal = (lp + 8 - obra.n) * 1000;                    // El mismo ruido en todos los niveles
    float b = azar2((xx & m) + sal, zz & m); b += (azar2((xx & m) + sal, (zz + 1) & m) - b) * v;
    u32 k = gx & (p - 1);
    for (u32 x = 0; x < 65;) {
        float a = b; xx++;
        b = azar2((xx & m) + sal, zz & m); b += (azar2((xx & m) + sal, (zz + 1) & m) - b) * v;
        float paso = (b - a) * inv * amp, w = (a - 0.5f) * amp + paso * (float)k;
        for (; k < p && x < 65; k++, x++) { r[x] += w; w += paso; }
        k = 0;
    }
}
static RAPIDO void alturas(float *h, float *g, u32 gx, u32 gz) {         // Un renglon de alturas, y su ruido fino en g
    u32 n = obra.n, cx = (gx >> n) - 1, cz = (gz >> n) - 1; const float *w = peso[gz & ((1 << n) - 1)];
    float v[70];
    for (u32 i = 0; i < (64u >> n) + 4; i++) v[i] = w[0] * altura(cx + i, cz) + w[1] * altura(cx + i, cz + 1) + w[2] * altura(cx + i, cz + 2) + w[3] * altura(cx + i, cz + 3);
    for (u32 x = 0; x < 65; x++) g[x] = 0;
    for (u32 o = 0; o + 1 < n + 0u && o < 4; o++) capa(g, gx, gz, n - o, 0.22f / (float)(1 << o));
    u32 mk = (1 << n) - 1;
    for (u32 x = 0; x < 65; x++) {
        const float *q = &v[x >> n], *p = peso[x & mk];
        float a = p[0] * q[0] + p[1] * q[1] + p[2] * q[2] + p[3] * q[3];
        h[x] = a + g[x] * entre(a * 0.16f, 0.06f, 1.0f);
    }
}
static void empezar(u32 n, u32 x, u32 z) {
    obra.n = n; obra.x = x; obra.z = z; obra.y = 0; obra.activa = 1;
    for (u32 k = 0; k < 1u << n; k++) {                        // Los cuatro pesos de una curva que pasa por las alturas
        float t = (float)k / (float)(1 << n), t2 = t * t, t3 = t2 * t;
        peso[k][0] = 0.5f * (2 * t2 - t - t3); peso[k][1] = 0.5f * (3 * t3 - 5 * t2 + 2); peso[k][2] = 0.5f * (t + 4 * t2 - 3 * t3); peso[k][3] = 0.5f * (t3 - t2);
    }
    alturas(fila_a, gris_a, x * 64, z * 64);
}
#define SOL_X 0.78f                                       // El sol esta al oeste y a media altura: sus sombras corren hacia x
#define SOL_Y 0.52f
#define SOL_Z 0.35f
static RAPIDO void renglon_de_textura(void) {
    u32 n = obra.n, gx = obra.x * 64, gz = obra.z * 64 + obra.y; float uc = (float)(1 << n), q = 1 / uc;
    float *a = obra.y & 1 ? fila_b : fila_a, *b = obra.y & 1 ? fila_a : fila_b, *ga = obra.y & 1 ? gris_b : gris_a, *gb = obra.y & 1 ? gris_a : gris_b;
    alturas(b, gb, gx, gz + 1);
    for (u32 x = 0; x < 65; x++) humedo[x] = 0.5f;
    capa(humedo, gx, gz, n + 4, 0.7f); capa(humedo, gx, gz, n + 2, 0.4f);
    capa(humedo, gx, gz, n, 0.25f);
    if (n) capa(humedo, gx, gz, n - 1, 0.15f);
    // La sombra que ya viene de mas al oeste
    float s = -99, baja = 0.62f; u32 cx = gx >> n, cz = gz >> n;
    for (u32 k = 28; k; k--) s = mayor(s - baja, altura(cx - k, cz));
    s -= baja; baja *= q;
    float wz = (float)gz * q;
    for (u32 x = 0; x < 64; x++) {
        float h = a[x], t, dx = (a[x + 1] - h) * uc, dz = (b[x] - h) * uc, g = ga[x], w = humedo[x], d = azar2(gx + x, gz + 7777);          // d es el grano
        u32 m;
        s = mayor(s - baja, h);
        float claro = entre(1 - (s - h) * 2.2f, 0, 1);
        if (h <= 0) {
            m = AGUA; t = 5.4f + h * 3.0f + (w - 0.5f) * 1.2f + d * 0.5f;
            if (h > -0.05f - 0.05f * d) t = 7.9f;
        } else {
            float inv = 1 / raiz(1 + dx * dx + dz * dz), luz = (SOL_Y + SOL_X * dx + SOL_Z * dz) * inv, plano = inv + g * 0.5f + (d - 0.5f) * 0.05f;
            if (h > aqui->nieve + g * 6 + (w - 0.5f) * 6 && plano > 0.62f) m = NIEVE;
            else if (h < 0.22f + g + w * 0.2f) m = ARENA;
            else if (plano < 0.76f) m = aqui->terraza > 0 ? ((s32)(h * 2.6f + g * 2 + w) & 1 ? ROCA2 : ((s32)(h * 0.9f + 0.3f) & 1 ? ROCA : NIEVE)) : (w > 0.55f ? ROCA2 : ROCA);
            else if (w > aqui->campo - 0.25f && plano > 0.93f && h < 4.5f) {       // Parcelas chuecas, con sus caminos
                float px = (float)(gx + x) * q * 0.50f + wz * 0.25f + 64, pz = wz * 0.375f - (float)(gx + x) * q * 0.25f + 128;
                s32 i = (s32)px, j = (s32)pz; float fx = px - (float)i, fz = pz - (float)j; u32 r = revuelve(i & 127, j & 63);
                if (fx < 0.05f || fz < 0.06f) m = CAMINO;
                else { m = SIEMBRA + (r & 3); luz += (r & 4 ? fx : fz) * 0.12f; if (n > 3 && ((s32)((r & 4 ? fx : fz) * 24) & 1)) luz -= 0.10f; }
            }
            else if (w + (d - 0.5f) * 0.10f > aqui->bosque && h < aqui->nieve * 0.8f) { m = BOSQUE; luz += (d - 0.5f) * 0.5f; }
            else { m = w + (d - 0.5f) * 0.3f > 0.42f ? PASTO : PRADO; luz += g * 0.5f; }
            t = 1.2f + inv * 0.8f + entre(luz, 0, 1.1f) * claro * 5.4f;
        }
        puntos[x] = m == AGUA && d > 0.982f ? P_BRILLO + (x & 3) : m << 3 | (u32)entre(t + 0.2f + d * 0.6f, 0, 7);
    }
    renglon_en(lugar(n, obra.x, obra.z) + obra.y * 2048, 64);
    if (++obra.y == 64) { u32 i = bit(n, obra.x, obra.z); listos[i >> 5] |= 1u << (i & 31); obra.activa = 0; }
}

// ---- La camara
static vec ojo, der, arr, fre;                             // Donde esta, y hacia donde quedan su derecha, su arriba y su frente
static float detalle = 1.5f, sube2;                         // Que tan cerca se parte un cuadro: se ajusta solo, segun el tiempo que sobre
static u32 cargada[2], turno, cuadros_;

// ---- La lista de ordenes. En la cola de la GPU caben 3 triangulos: si el nucleo se los diera directo, esperaria mas de medio
// cuadro. Aqui caben mas de 100, y el temporizador se los pasa de a pocos; cuando se llena, el nucleo hace texturas
static u32 pedida, por_verse, vista_en, empezo, acabo; static volatile u32 hechos, tardes, tarda;      // tarda: lo que le tomo a la GPU el ultimo cuadro
__attribute__((interrupt("machine"), aligned(4))) static void pasar(void) {
    volatile u32 *const g = (volatile u32 *)0x20001000;
    if (leer_csr(mcause) == 0x80000014) { sonido_atender(); return; }
    if (!(leer_csr(mcause) >> 31)) fin(leer_csr(mepc));
    if (por_verse && GRAFICO_PAGINA == pedida) {            // Ya se ve: si paso mas de un cuadro desde la anterior, el vuelo debe esos pasos
        u32 t = leer_csr(mcycle), k = (t - vista_en + CUADRO_720 / 2) / CUADRO_720;
        por_verse = 0; vista_en = t; if (k > 1) tardes += k - 1;
    }
    for (u32 s = sale; s != entra; sale = s) {
        const u32 *p = &ordenes[s]; u32 que = *p;
        if (!que) { s = 0; continue; }                      // Aqui se acaba el arreglo: lo demas sigue al principio
        if ((g[0] >> 8 & 127) < 16) return;
        if (que == 1) {                                     // Un triangulo, o su mitad de arriba
            g[8] = p[1]; g[10] = p[2]; g[20] = p[3]; g[9] = p[4]; g[11] = p[5]; g[21] = p[6]; g[14] = p[7]; g[12] = p[8]; g[15] = p[9];
            g[16] = p[10]; g[17] = p[11]; g[18] = p[12]; g[19] = p[13]; g[1] = p[14]; g[3] = p[15]; g[26] = p[16]; s += 17;
        } else if (que < 8) { g[2] = p[1]; g[1] = p[2]; g[3] = p[3]; g[que] = p[4]; s += 5; }          // Llenar, copiar o cargar
        else if (que == 8) {                                // El cuadro esta completo: que se vea, y a pintar en la pagina que quedo libre
            if (g[0] & 1) return;
            if (!acabo) acabo = leer_csr(mcycle) | 1;
            if (por_verse) return;
            tarda = acabo - empezo; empezo = leer_csr(mcycle); acabo = 0; GRAFICO_PAGINA = pedida = p[1]; por_verse = 1; hechos++; s += 2;
        }
        else { volatile u32 *q = g + que; q[0] = p[1]; q[1] = p[2]; g[1] = p[3]; g[3] = p[4]; g[26] = p[5]; s += 6; }   // La mitad de abajo
    }
}
static void trabajar(void);
AQUI u32 *hueco(u32 n) {                          // Lugar para una orden de n palabras
    for (;;) {
        u32 e = entra, s = sale;
        if (e < s ? e + n < s : e + n < ORDENES) return &ordenes[e];
        if (e >= s && s > n) { ordenes[e] = 0; asm volatile ("" ::: "memory"); entra = 0; } else trabajar();
    }
}
AQUI void lista_ya(u32 *p) { asm volatile ("" ::: "memory"); entra = (u32)(p - ordenes); }
static RAPIDO void orden(u32 que, u32 origen, u32 destino, u32 ancho, u32 alto, u32 op) {
    u32 *p = hueco(5); p[0] = que; p[1] = origen; p[2] = destino; p[3] = ancho | alto << 16; p[4] = op; lista_ya(p + 5);
}
#define llenar(destino, ancho, alto, color) orden(4, 0, destino, ancho, alto, color)
#define copiar(origen, destino, ancho, alto, op) orden(5, origen, destino, ancho, alto, op)
#define cargar(origen, interno, ancho, alto) orden(7, origen, 0, ancho, alto, interno)

static RAPIDO void tri(const vert *a, const vert *b, const vert *c, u32 op) {   // gpu_triangulo, sin Z y con la luz solo si cambia
    const vert *t; float area = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
    if (area <= 0) return;
    float inv = 1.0f / area;
    if (b->y < a->y) { t = a; a = b; b = t; inv = -inv; }
    if (c->y < b->y) { t = b; b = c; c = t; inv = -inv; }
    if (b->y < a->y) { t = a; a = b; b = t; inv = -inv; }
    s32 y0 = a->iy, y1 = b->iy, y2 = c->iy, x0 = a->ix;
    if (y0 == y2) return;
    if (b->ix < x0) x0 = b->ix;
    if (c->ix < x0) x0 = c->ix;
    float xb = b->x - a->x, yb = b->y - a->y, xc = c->x - a->x, yc = c->y - a->y;
    float fx = (float)x0 + 0.5f - a->x, fy = (float)y0 + 0.5f - a->y, base = (float)x0 - 0.5f;
    float bx = xb * inv, by = yb * inv, cx = xc * inv, cy = yc * inv, p, q, gx, gy;
    u32 *o = hueco(23); o[0] = 1;
    p = b->u - a->u; q = c->u - a->u; gx = p * cy - q * by; gy = q * bx - p * cx; o[1] = fijo(a->u + gx * fx + gy * fy); o[2] = fijo(gx); o[3] = fijo(gy);
    p = b->v - a->v; q = c->v - a->v; gx = p * cy - q * by; gy = q * bx - p * cx; o[4] = fijo(a->v + gx * fx + gy * fy); o[5] = fijo(gx); o[6] = fijo(gy);
    p = b->luz - a->luz; q = c->luz - a->luz;
    if (p == 0 && q == 0) { o[7] = fijo(a->luz); o[8] = 0; o[9] = 0; }
    else { gx = p * cy - q * by; gy = q * bx - p * cx; o[7] = fijo(a->luz + gx * fx + gy * fy); o[8] = fijo(gx); o[9] = fijo(gy); }
    u32 l = inv > 0 ? 0 : 2, m = 2 - l, donde = GPU_LUGAR(pag, x0, y0);          // El lado largo, de a a c, sirve para las dos mitades
    float d = xc / yc, e = 0, f = 0;
    o[10 + l] = fijo(a->x + d * fy - base); o[11 + l] = fijo(d);
    if (y2 > y1) { e = (c->x - b->x) / (c->y - b->y); f = b->x + e * ((float)y1 + 0.5f - b->y) - base; }
    o[14] = donde; o[16] = op;
    if (y1 == y0) { o[10 + m] = fijo(f); o[11 + m] = fijo(e); o[15] = (y2 - y1) << 16; o += 17; }
    else {
        d = xb / yb; o[10 + m] = fijo(a->x + d * fy - base); o[11 + m] = fijo(d); o[15] = (y1 - y0) << 16; o += 17;
        if (y2 > y1) { o[0] = 16 + m; o[1] = fijo(f); o[2] = fijo(e); o[3] = donde + (u32)(y1 - y0) * 2048; o[4] = (y2 - y1) << 16; o[5] = op; o += 6; }
    }
    lista_ya(o);
}
enum { IZQ = 1, DER_ = 2, ARR = 4, ABA = 8, ATRAS = 16, LEJOS_ = 32 };         // Por donde se sale una esquina; LEJOS_: tanto que conviene recortar, porque la GPU pinta tambien lo que no se ve
AQUI void proyectar(vert *v) {
    u32 o = 0; float z = v->cz;
    if (z < CERCA) {
        o = ATRAS;
        if (v->cx * FOCO < -640 * z) o |= IZQ;
        if (v->cx * FOCO > 640 * z) o |= DER_;
        if (v->cy * FOCO > 360 * z) o |= ARR;
        if (v->cy * FOCO < -360 * z) o |= ABA;
    } else {
        float f = FOCO / z, x = 640 + v->cx * f, y = 360 - v->cy * f;
        v->x = x; v->y = y; v->ix = (s32)(x + 65536.0f) - 65536; v->iy = (s32)(y + 65536.5f) - 65536;
        if (x < 0) { o = IZQ; if (x < -48) o |= LEJOS_; }
        else if (x > 1280) { o = DER_; if (x > 1328) o |= LEJOS_; }
        if (y < 0) { o |= ARR; if (y < -32) o |= LEJOS_; }
        else if (y > 720) { o |= ABA; if (y > 752) o |= LEJOS_; }
    }
    v->o = o;
}
static RAPIDO void recortar(const vert *a, const vert *b, const vert *c, u32 op) {  // El triangulo que pasa por detras de la camara o se sale demasiado
    static const float PLANO[5][4] = { { 0, 0, 1, -CERCA }, { FOCO, 0, 640, 0 }, { -FOCO, 0, 640, 0 }, { 0, FOCO, 360, 0 }, { 0, -FOCO, 360, 0 } };
    vert p[2][9]; u32 n = 3, w = 0;
    p[0][0] = *a; p[0][1] = *b; p[0][2] = *c;
    for (u32 k = 0; k < 5; k++, w ^= 1) {
        const float *q = PLANO[k]; vert *r = p[w ^ 1]; const vert *v = p[w]; u32 m = 0;
        for (u32 i = 0; i < n; i++) {
            const vert *e = &v[i], *f = &v[i + 1 < n ? i + 1 : 0];
            float s = e->cx * q[0] + e->cy * q[1] + e->cz * q[2] + q[3], t = f->cx * q[0] + f->cy * q[1] + f->cz * q[2] + q[3];
            if (s >= 0) r[m++] = *e;
            if ((s < 0) != (t < 0)) {
                float g = s / (s - t); vert *z = &r[m++];
                z->cx = e->cx + (f->cx - e->cx) * g; z->cy = e->cy + (f->cy - e->cy) * g; z->cz = e->cz + (f->cz - e->cz) * g;
                z->u = e->u + (f->u - e->u) * g; z->v = e->v + (f->v - e->v) * g; z->luz = e->luz + (f->luz - e->luz) * g;
            }
        }
        n = m;
        if (n < 3) return;
    }
    vert *v = p[w];
    for (u32 i = 0; i < n; i++) { float f = FOCO / v[i].cz; v[i].x = 640 + v[i].cx * f; v[i].y = 360 - v[i].cy * f; v[i].ix = (s32)(v[i].x + 4096.0f) - 4096; v[i].iy = (s32)(v[i].y + 4096.5f) - 4096; }
    for (u32 i = 2; i < n; i++) tri(&v[0], &v[i - 1], &v[i], op);
}
static void trabajar(void) {                               // Un renglon de la textura que mas falta hace
    if (!obra.activa && falta.n < NIVELES) { empezar(falta.n, falta.x, falta.z); falta.n = 99; }
    if (obra.activa) renglon_de_textura();
}
static inline void cara(const vert *a, const vert *b, const vert *c, u32 op) {
    if (a->o & b->o & c->o & 31) return;                    // Las tres se salen por el mismo lado
    if ((a->o | b->o | c->o) & (ATRAS | LEJOS_)) recortar(a, b, c, op); else tri(a, b, c, op);
}

// ---- El terreno
// Lo que tapan los cerros: 44 rayos hacia adelante, y en cada uno la pendiente mas alta que se ha visto hasta cada distancia
enum { RAYOS = 44, PASOS = 24 };
static float tapa[RAYOS][PASOS], hx, hz;                   // hx, hz: hacia donde mira la camara, en el suelo
static RAPIDO void horizonte(void) {
    float l = 1 / raiz(fre.x * fre.x + fre.z * fre.z), inv[PASOS]; hx = fre.x * l; hz = fre.z * l;
    for (u32 k = 0; k < PASOS; k++) inv[k] = 0.5f / (float)(k + 1);
    for (u32 c = 0; c < RAYOS; c++) {
        float s = ((float)c - 21.5f) * 0.06f, dx = (hx + hz * s) * 2, dz = (hz - hx * s) * 2, x = ojo.x + 256, z = ojo.z + 256, m = -99;
        for (u32 k = 0; k < PASOS; k++) { x += dx; z += dz; m = mayor(m, (altura((u32)x, (u32)z) - ojo.y) * inv[k]); tapa[c][k] = m; }
    }
}
static RAPIDO u32 oculto(float dx, float dz, float r, float alto) {   // Algo de radio r y de esa altura, visto desde la camara
    float f = dx * hx + dz * hz, n = f - r;
    if (n < 2) return 0;
    s32 k = (s32)(n * 0.5f) - 1; if (k >= PASOS) k = PASOS - 1;
    float inv = 1 / n, m = (dx * hz - dz * hx) / f, w = r * (1 + __builtin_fabsf(m)) * inv, a = (m - w) * (1 / 0.06f) + 22, b = (m + w) * (1 / 0.06f) + 22;
    if (a < 0 || b >= RAYOS) return 0;
    alto = alto > 0 ? alto * inv : alto / (f + r);
    for (u32 c = (u32)a; c <= (u32)b; c++) if (tapa[c][k] <= alto) return 0;
    return 1;
}
static RAPIDO void pintar_cuadro(s32 x, s32 z, s32 lado, u32 n, u32 mar) {
    // Nueve esquinas. Al alejarse, las de en medio se acomodan en la linea del cuadro mas grande, y no quedan rendijas
    static const u8 ORDEN[4][4] = { { 4, 3, 1, 0 }, { 3, 4, 0, 1 }, { 1, 0, 4, 3 }, { 0, 1, 3, 4 } };
    s32 paso = lado / 2; u32 t = n, mx = (u32)x & 255, mz = (u32)z & 255, q, ven = 0;
    float bx = (float)x - ojo.x, bz = (float)z - ojo.z, hs[9], p = (float)paso, k0 = 2.5f / (detalle * (float)lado);
    q = (bx + p < 0) | (bz + p < 0) << 1;                    // El cuarto donde esta la camara va al final
    float recto = 0, cerca = __builtin_fabsf(bx + p) + __builtin_fabsf(bz + p) + ojo.y;       // recto: cuanto se apartan las de en medio de la linea
    if (mar) hs[0] = hs[2] = hs[6] = hs[8] = -ojo.y;
    else {
        for (s32 j = 0, k = 0; j < 3; j++) for (s32 i = 0; i < 3; i++, k++) hs[k] = mayor(altura(mx + i * paso, mz + j * paso), 0) - ojo.y;
        for (s32 k = 1; k < 9; k += k == 3 || k == 4 ? 1 : 2) {
            float wx = bx + (float)(k % 3) * p, wz = bz + (float)(k / 3) * p, f = raiz(wx * wx + wz * wz + sube2) * k0 - 4;
            float e = (k == 4 ? hs[0] + hs[8] : k == 1 ? hs[0] + hs[2] : k == 3 ? hs[0] + hs[6] : k == 5 ? hs[2] + hs[8] : hs[6] + hs[8]) * 0.5f - hs[k];
            if (f > 0 && n) { f = menor(f, 1); hs[k] += e * f; e -= e * f; }
            recto = mayor(recto, __builtin_fabsf(e));
        }
        mar = recto < cerca * 0.0009f;                       // Menos de un punto: bastan 2 triangulos en vez de 8
    }
    if (mar) { if (oculto(bx + p, bz + p, p * 1.42f, mayor(mayor(hs[0], hs[2]), mayor(hs[6], hs[8])))) return; }
    else {
        for (u32 k = 0; k < 4; k++) {
            u32 i = ORDEN[q][k]; float a = mayor(mayor(hs[i], hs[i + 1]), mayor(hs[i + 3], hs[i + 4]));
            if (!oculto(bx + ((float)(i % 3) + 0.5f) * p, bz + ((float)(i / 3) + 0.5f) * p, p * 0.71f, a)) ven |= 1 << k;
        }
        if (!ven) return;
    }
    // La textura mas fina que ya este hecha; la siguiente se manda hacer
    while (t && !lista(bit(t, mx >> (6 - t), mz >> (6 - t)))) t--;
    if (t < n) {
        float ex = bx + p, ez = bz + p, d = ex * ex + ez * ez;
        if (t + 1 < falta.n || (t + 1 == falta.n && d < falta.d)) { falta.n = t + 1; falta.d = d; falta.x = mx >> (5 - t); falta.z = mz >> (5 - t); }
    }
    u32 tx = mx >> (6 - t), tz = mz >> (6 - t), llave = 1 << 24 | t << 16 | tz << 8 | tx, s;
    if (cargada[0] == llave) s = 0; else if (cargada[1] == llave) s = 1;
    else { s = turno; cargada[s] = llave; cargar(lugar(t, tx, tz), s * 4096, 64, 64); }
    turno = s ^ 1;
    u32 op = GPU_TEXTURA(s * 16, 64); float borde = cerca * 0.0006f;       // Medio punto de mas, para que no se vea la union
    float uc = (float)(1 << t), u0 = (float)(s32)(mx - (tx << (6 - t))) * uc, v0 = (float)(s32)(mz - (tz << (6 - t))) * uc, up = p * uc;
    vert *v = red;
    for (s32 j = 0, k = 0; j < 3; j++) {
        float wz = bz + (float)j * p + (float)(j - 1) * borde, tv = v0 + (float)j * up; if (j == 2) tv -= 0.05f;
        for (s32 i = 0; i < 3; i++, k++, v++) {
            float wx = bx + (float)i * p + (float)(i - 1) * borde, h = hs[k];
            if (mar && (k & 1 || k == 4)) continue;
            v->cx = wx * der.x + h * der.y + wz * der.z;
            v->cy = wx * arr.x + h * arr.y + wz * arr.z;
            float cz = v->cz = wx * fre.x + h * fre.y + wz * fre.z;
            v->u = u0 + (float)i * up; if (i == 2) v->u -= 0.05f;
            v->v = tv;
            v->luz = entre(8.0f - cz * (8.0f / LEJOS), 0, 7);
            proyectar(v);
        }
    }
    if (mar) { cara(&red[0], &red[6], &red[8], op); cara(&red[0], &red[8], &red[2], op); return; }
    for (u32 k = 0; k < 4; k++) if (ven >> k & 1) {
        const vert *a = &red[ORDEN[q][k]];
        cara(a, a + 3, a + 4, op); cara(a, a + 4, a + 1, op);
    }
}
static RAPIDO void cuadro(s32 x, s32 z, s32 lado, u32 n) {
    static const u16 DONDE[4] = { 1344, 1280, 1024, 0 };       // De 64, 32, 16 y 8
    float m = (float)lado * 0.5f, dx = (float)x + m - ojo.x, dz = (float)z + m - ojo.z;
    u32 k = n < 3 ? n : 3, i = DONDE[k] + ((u32)z & 255) / (64 >> k) * (4 << k) + ((u32)x & 255) / (64 >> k);
    float ha = (float)mini[i] * 0.125f - 4, hb = (float)maxi[i] * 0.125f - 4, dy = (ha + hb) * 0.5f - ojo.y, r = raiz(m * m * 2 + (hb - ha) * (hb - ha) * 0.25f);
    float cx = dx * der.x + dy * der.y + dz * der.z, cy = dx * arr.x + dy * arr.y + dz * arr.z, cz = dx * fre.x + dy * fre.y + dz * fre.z;
    if (cz < -r || cz > LEJOS + r || __builtin_fabsf(cx) * 0.809f - cz * 0.588f > r || __builtin_fabsf(cy) * 0.9255f - cz * 0.3786f > r) return;
    u32 mar = maxi[i] == 32;
    if (oculto(dx, dz, m * 1.42f, hb - ojo.y)) return;
    if (lado > (mar ? 8 : 2)) {
        float ex = mayor(__builtin_fabsf(dx) - m, 0), ez = mayor(__builtin_fabsf(dz) - m, 0), w = detalle * (float)lado;
        if (ex * ex + ez * ez + sube2 < w * w) {
            s32 h = lado / 2, qx = dx > 0 ? h : 0, qz = dz > 0 ? h : 0;
            cuadro(x + qx, z + qz, h, n + 1); cuadro(x + (h - qx), z + qz, h, n + 1); cuadro(x + qx, z + (h - qz), h, n + 1); cuadro(x + (h - qx), z + (h - qz), h, n + 1);
            return;
        }
    }
    pintar_cuadro(x, z, lado, n, mar);
}
static void terreno(void) {
    s32 cx = (s32)(ojo.x + 1024) / 64 - 16, cz = (s32)(ojo.z + 1024) / 64 - 16;
    float a = ojo.y - suelo(ojo.x, ojo.z); sube2 = a * a;
    cargada[0] = cargada[1] = 0; falta.n = 99; horizonte();
    for (s32 q = 2; q >= 0; q--) for (s32 lz = 0; lz < 2; lz++) {
        if (lz && !q) continue;
        for (s32 r = 2; r >= 0; r--) for (s32 lx = 0; lx < 2; lx++) if (!lx || r) cuadro((cx + (lx ? -r : r)) * 64, (cz + (lz ? -q : q)) * 64, 64, 0);
    }
}
static void cielo(void) {                                  // Bandas que se inclinan con la camara, por columnas tan anchas como se pueda sin que se note
    float cae = der.y / arr.y, k = __builtin_fabsf(cae); u32 w = k < 0.002f ? 1280 : k < 0.02f ? 160 : k < 0.08f ? 64 : k < 0.25f ? 32 : 16;
    float alto = FOCO * 0.026f / arr.y;
    for (u32 x = 0; x < ANCHO; x += w) {
        float y = 360 + (fre.y * FOCO + ((float)(s32)(x + w / 2) - 640) * der.y) / arr.y;       // El horizonte en esta columna
        s32 abajo = (s32)entre(y + (40 + ojo.y * (FOCO / 100)) / arr.y, 0, ALTO);       // Mas abajo ya es terreno
        for (u32 c = 0; c < CIELOS && abajo > 0; c++, y -= alto) {
            s32 arriba = c == CIELOS - 1 ? 0 : (s32)entre(y - alto, 0, ALTO);
            if (arriba < abajo) { llenar(GPU_LUGAR(pag, x, arriba), w, abajo - arriba, P_CIELO + c); abajo = arriba; }
        }
    }
}

static void punto_lejano(vert *v, float x, float y, float z) {       // En el infinito: no importa donde este la camara
    v->cx = x * der.x + y * der.y + z * der.z; v->cy = x * arr.x + y * arr.y + z * arr.z; v->cz = x * fre.x + y * fre.y + z * fre.z;
    v->luz = 7; proyectar(v);
}
static void sol_y_nubes(void) {
    vert v[4]; punto_lejano(v, -SOL_X, SOL_Y, -SOL_Z);
    if (!(v->o & ATRAS)) for (s32 k = -13; k < 13; k++) {
        s32 w = (s32)(raiz(729.0f - (float)(4 * k * k)) + 0.5f), x = v->ix - w, y = v->iy + k * 2, z = v->ix + w;
        if (x < 0) x = 0;
        if (z > ANCHO) z = ANCHO;
        if (x < z && y >= 0 && y < ALTO) llenar(GPU_LUGAR(pag, x, y), z - x, 2, P_NUBE + 3);
    }
    cargar(GPU_LUGAR(4, 1536, 1030), 0, 64, 64);
    for (u32 k = 0; k < 9; k++) {
        float a = (float)k * 0.698f + (float)(k * k % 5) * 0.09f, e = 0.10f + (float)(k * 5 % 7) * 0.022f, w = 0.10f + (float)(k * 3 % 4) * 0.022f, h = w * 0.36f;
        for (u32 i = 0; i < 4; i++) {
            float b = a + (i == 1 || i == 2 ? w : -w);
            punto_lejano(&v[i], seno(b), e + (i < 2 ? h : -h * 0.45f), coseno(b)); v[i].u = (i == 1 || i == 2) != (k & 1) ? 63.9f : 0; v[i].v = i < 2 ? 0 : 63.9f;
        }
        cara(&v[0], &v[1], &v[2], GPU_TEXTURA(0, 64) | GPU_TRANSPARENTE(0)); cara(&v[0], &v[2], &v[3], GPU_TEXTURA(0, 64) | GPU_TRANSPARENTE(0));
    }
}

// ---- La avioneta: x a la derecha, y arriba, z al frente. Cada cara: 4 esquinas y su color
static const s8 PUNTA[][3] = {
    { -6, 5, 44 }, { 6, 5, 44 }, { 6, -6, 44 }, { -6, -6, 44 },         // 0: la nariz
    { -9, 8, 26 }, { 9, 8, 26 }, { 9, -9, 26 }, { -9, -9, 26 },         // 4: el motor
    { -9, 8, -8 }, { 9, 8, -8 }, { 8, -8, -8 }, { -8, -8, -8 },         // 8: la cabina
    { -2, 5, -58 }, { 2, 5, -58 }, { 2, 0, -58 }, { -2, 0, -58 },       // 12: la cola
    { -8, -5, 20 }, { -8, -5, -4 }, { -84, 4, 2 }, { -84, 4, 14 },      // 16: ala izquierda
    { 8, -5, 20 }, { 8, -5, -4 }, { 84, 4, 2 }, { 84, 4, 14 },          // 20: ala derecha
    { 0, 4, -42 }, { 0, 4, -60 }, { -28, 5, -60 }, { -28, 5, -52 }, { 28, 5, -60 }, { 28, 5, -52 }, // 24: el timon acostado
    { 0, 5, -38 }, { 0, 24, -56 }, { 0, 24, -64 }, { 0, 3, -60 },       // 30: el parado
    { -6, 8, 16 }, { 6, 8, 16 }, { -5, 17, 4 }, { 5, 17, 4 }, { -5, 16, -8 }, { 5, 16, -8 }, { 0, 7, -26 },  // 34: el vidrio
    { -60, 1, 16 }, { -60, 1, 0 }, { 60, 1, 16 }, { 60, 1, 0 },         // 41: donde el ala cambia de color
};
enum { ROJO, CREMA, VIDRIO, GRIS };
static const u8 CARAS[][5] = {
    { 0, 1, 2, 3, GRIS }, { 4, 5, 1, 0, ROJO }, { 5, 6, 2, 1, ROJO }, { 7, 4, 0, 3, ROJO }, { 6, 7, 3, 2, ROJO },
    { 8, 9, 5, 4, CREMA }, { 9, 10, 6, 5, CREMA }, { 11, 8, 4, 7, CREMA }, { 10, 11, 7, 6, ROJO },
    { 12, 13, 9, 8, CREMA }, { 13, 14, 10, 9, CREMA }, { 15, 12, 8, 11, CREMA }, { 14, 15, 11, 10, ROJO },
    { 16, 17, 42, 41, CREMA }, { 41, 42, 18, 19, ROJO }, { 20, 21, 44, 43, CREMA }, { 43, 44, 22, 23, ROJO },
    { 24, 25, 26, 27, CREMA }, { 24, 25, 28, 29, CREMA }, { 30, 31, 32, 33, ROJO },
    { 34, 35, 37, 36, VIDRIO }, { 36, 37, 39, 38, VIDRIO }, { 34, 36, 38, 40, VIDRIO }, { 35, 37, 39, 40, VIDRIO }, { 38, 39, 40, 40, VIDRIO },
};
static vec yo; static float rumbo, cabeceo, ladeo, vel, motor, palanca_x, palanca_y;     // La avioneta
static vec ad, aa, af;                                     // Su derecha, su arriba y su frente
static u32 automatico = 1, vista, mapa = 1, invertido, tic; static u8 tecla[6];

static void ejes(float r, float c, float l, vec *d, vec *a, vec *f) {   // Del rumbo, el cabeceo y el ladeo a tres direcciones
    float sr = seno(r), cr = coseno(r), sc = seno(c), cc = coseno(c), sl = seno(l), cl = coseno(l);
    f->x = sr * cc; f->y = sc; f->z = cr * cc;
    vec p = { cr, 0, -sr }, q = { -sr * sc, cc, -cr * sc };
    d->x = p.x * cl - q.x * sl; d->y = -q.y * sl; d->z = p.z * cl - q.z * sl;
    a->x = q.x * cl + p.x * sl; a->y = q.y * cl; a->z = q.z * cl + p.z * sl;
}
static void al_ojo(vert *v, float x, float y, float z) {
    x -= ojo.x; y -= ojo.y; z -= ojo.z;
    v->cx = x * der.x + y * der.y + z * der.z; v->cy = x * arr.x + y * arr.y + z * arr.z; v->cz = x * fre.x + y * fre.y + z * fre.z;
    v->luz = 7; proyectar(v);
}
static void dos_lados(vert *a, vert *b, vert *c, u32 op) { cara(a, b, c, op); cara(a, c, b, op); }
#define TAM 0.0042f
static void avioneta(void) {
    static vert v[sizeof PUNTA / sizeof *PUNTA]; enum { NC = sizeof CARAS / sizeof *CARAS };
    cargar(GPU_LUGAR(4, 1800, 1000), 0, 16, 32);
    u32 op = GPU_TEXTURA(0, 16);
    float bajo = suelo(yo.x, yo.z);
    if (yo.y - bajo < 8) {                                  // Su sombra en el suelo: las alas y el cuerpo, a cuadritos
        static const s8 S[7][2] = { { -84, 2 }, { 0, 20 }, { 84, 2 }, { 0, -10 }, { 0, 44 }, { 7, -58 }, { -7, -58 } }; vert s[7];
        for (u32 k = 0; k < 7; k++) {
            float a = S[k][0] * TAM, b = S[k][1] * TAM, x = yo.x + ad.x * a + af.x * b + (yo.y - bajo) * (SOL_X / SOL_Y) * 0.4f, z = yo.z + ad.z * a + af.z * b;
            al_ojo(&s[k], x, suelo(x, z) + 0.03f, z); s[k].u = S[k][0] * 0.5f + 64; s[k].v = S[k][1] * 0.5f + 64;
        }
        u32 os = GPU_TEXTURA(1, 16) | GPU_TRANSPARENTE(0);
        dos_lados(&s[0], &s[1], &s[2], os); dos_lados(&s[0], &s[2], &s[3], os); dos_lados(&s[4], &s[5], &s[6], os);
    }
    for (u32 k = 0; k < sizeof PUNTA / sizeof *PUNTA; k++) {
        float x = PUNTA[k][0] * TAM, y = PUNTA[k][1] * TAM, z = PUNTA[k][2] * TAM;
        al_ojo(&v[k], yo.x + ad.x * x + aa.x * y + af.x * z, yo.y + ad.y * x + aa.y * y + af.y * z, yo.z + ad.z * x + aa.z * y + af.z * z);
    }
    u8 orden[NC]; float lejos[NC];
    for (u32 k = 0; k < NC; k++) {                          // De lejos a cerca
        const u8 *c = CARAS[k]; float d = v[c[0]].cz + v[c[1]].cz + v[c[2]].cz + v[c[3]].cz; u32 j = k;
        for (; j && lejos[j - 1] < d; j--) { lejos[j] = lejos[j - 1]; orden[j] = orden[j - 1]; }
        lejos[j] = d; orden[j] = k;
    }
    for (u32 k = 0; k < NC; k++) {
        const u8 *c = CARAS[orden[k]]; const s8 *p = PUNTA[c[0]], *q = PUNTA[c[1]], *r = PUNTA[c[2]];
        float ax = q[0] - p[0], ay = q[1] - p[1], az = q[2] - p[2], bx = r[0] - p[0], by = r[1] - p[1], bz = r[2] - p[2];
        float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx, l = 1 / raiz(nx * nx + ny * ny + nz * nz);
        float wx = (ad.x * nx + aa.x * ny + af.x * nz) * l, wy = (ad.y * nx + aa.y * ny + af.y * nz) * l, wz = (ad.z * nx + aa.z * ny + af.z * nz) * l;
        vert e[4]; for (u32 i = 0; i < 4; i++) e[i] = v[c[i]];
        // Hacia donde mira la cara que se ve: si esta de espaldas, su luz es la del otro lado
        float s = (e[1].x - e[0].x) * (e[2].y - e[0].y) - (e[2].x - e[0].x) * (e[1].y - e[0].y);
        float luz = wx * -SOL_X + wy * SOL_Y + wz * -SOL_Z; if (s < 0) luz = -luz;
        u32 tono = (u32)entre(3.2f + luz * 4.5f, 0, 7);
        for (u32 i = 0; i < 4; i++) { e[i].u = (float)tono + 0.5f; e[i].v = (float)c[4] + 0.5f; }
        dos_lados(&e[0], &e[1], &e[2], op); if (c[2] != c[3]) dos_lados(&e[0], &e[2], &e[3], op);
    }
    // La helice: dos aspas que giran
    vert h[4]; float a = (float)(tic % 200) * 0.9f;
    for (u32 k = 0; k < 4; k++) {
        float an = a + (k < 2 ? 0 : 3.1416f) + (k & 1 ? 0.22f : -0.22f), x = coseno(an) * 20 * TAM, y = seno(an) * 20 * TAM, z = 46 * TAM;
        al_ojo(&h[k], yo.x + ad.x * x + aa.x * y + af.x * z, yo.y + ad.y * x + aa.y * y + af.y * z, yo.z + ad.z * x + aa.z * y + af.z * z);
        h[k].u = 2.5f; h[k].v = GRIS + 0.5f;
    }
    if (fre.x * af.x + fre.y * af.y + fre.z * af.z < 0) { dos_lados(&h[0], &h[1], &h[2], op); dos_lados(&h[0], &h[2], &h[3], op); }
}

// ---- Volar
enum { T_IZQ, T_DER, T_SUBE, T_BAJA, T_MAS, T_MENOS };
static void piloto(void) {                                 // Va serpenteando, y mira el suelo que viene
    float alto = 0;
    for (u32 k = 1; k < 9; k++) alto = mayor(alto, suelo(yo.x + af.x * k * 2.2f, yo.z + af.z * k * 2.2f) - (float)k * 0.25f);
    float t = (float)tic * 0.0035f;
    palanca_x = entre(seno(t) * 0.55f + seno(t * 2.3f + 1) * 0.35f, -1, 1);
    palanca_y = entre((alto + 2.4f + seno(t * 0.7f) * 1.1f - yo.y) * 0.35f - cabeceo * 0.8f, -0.8f, 1);
    motor = 0.55f;
}
static u8 callado;
static void volar(void) {
    tic++;
    if (automatico) piloto();
    else {
        float x = (float)((tecla[T_DER] != 0) - (tecla[T_IZQ] != 0)), y = (float)((tecla[T_SUBE] != 0) - (tecla[T_BAJA] != 0));
        palanca_x += (x - palanca_x) * 0.10f; palanca_y += ((invertido ? -y : y) - palanca_y) * 0.10f;
        motor = entre(motor + (float)((tecla[T_MAS] != 0) - (tecla[T_MENOS] != 0)) * 0.012f, 0, 1);
    }
    for (u32 k = 0; k < 6; k++) if (tecla[k]) tecla[k]--;
    ladeo += (palanca_x * 1.15f - ladeo) * 0.045f;
    cabeceo += (palanca_y * 0.75f - cabeceo) * 0.035f;
    rumbo += ladeo * 0.0115f;
    if (rumbo > 6.2831853f) rumbo -= 6.2831853f;
    if (rumbo < 0) rumbo += 6.2831853f;
    vel += (0.018f + motor * 0.055f - vel) * 0.012f - af.y * 0.00028f;         // Cuadros del mapa por 1/60 s
    vel = mayor(vel, 0.012f);
    ejes(rumbo, cabeceo, ladeo, &ad, &aa, &af);
    yo.x += af.x * vel; yo.y += af.y * vel; yo.z += af.z * vel;
    if (yo.x < 0) { yo.x += N; ojo.x += N; } else if (yo.x >= N) { yo.x -= N; ojo.x -= N; }
    if (yo.z < 0) { yo.z += N; ojo.z += N; } else if (yo.z >= N) { yo.z -= N; ojo.z -= N; }
    float s = suelo(yo.x, yo.z) + 0.22f;                    // No se estrella: rebota en un colchon de aire
    if (yo.y < s) { if (!callado && tic % 9 == 0) sonar(3, ONDA_RUIDO, 72, 150, 160, -10); yo.y += (s - yo.y) * 0.4f; if (cabeceo < 0.12f) cabeceo += 0.02f; }
    if (yo.y > 34) yo.y = 34;
}
static void sonido(void) {                                 // El motor, con su octava de abajo un poco desafinada, y el viento; adentro, el motor suena mas y el viento menos
    float t = (float)tic, nota = 33 + motor * 13 + cabeceo * -2 + seno(t * 0.9f) * 0.12f; u32 v = callado ? 0 : vista ? 70 : 50;
    sonar(0, ONDA_SIERRA, nota, v * (0.6f + motor * 0.4f), 0, 0); sonar(1, ONDA_PULSO, nota - 11.93f, v, 0, 0);
    sonar(2, ONDA_RUIDO, 92 + vel * 220, callado ? 0 : entre((vel - 0.02f) * (vista ? 500.0f : 900.0f), 4, 70), 0, 0);
}
// Encima, una tonada de planear: cada acorde sube despacio y la melodia lo cruza por arriba
#define FA "f2>c2f2a2<"
#define DO "c2g2>c2e2<"
#define REM "d2a2>d2f2<"
#define SIB "<b-2>f2b-2>d2<"
#define SOLM "g2>d2g2b-2<"
static void tocar_musica(u32 si) {
    musica(4, si ? "o5c4f4" "g6e2" "d4g2a2" "b-6a2" "a4>c4<" "a6f2" "g2f2e4" "f8" ">c6<a2" "g4e4" "f6a2" "d8" "g4b-4" "a2g2e4" "f8" "r8" : 0, ONDA_SENO, 60, 260);
    musica(5, si ? "o3" FA DO SOLM SIB FA REM "<b-2>f2c2g2" FA FA DO REM SIB SOLM DO FA FA : 0, ONDA_TRIANGULO, 45, 260);
}
static float cam_r, cam_c, cam_l;
static void camara(void) {
    float d = rumbo - cam_r; if (d > 3.14159f) d -= 6.2831853f; if (d < -3.14159f) d += 6.2831853f;
    cam_r += d * 0.09f; if (cam_r > 6.2831853f) cam_r -= 6.2831853f; if (cam_r < 0) cam_r += 6.2831853f;
    cam_c += (cabeceo * 0.75f - 0.10f - cam_c) * 0.10f; cam_l += (ladeo * 0.45f - cam_l) * 0.10f;
    if (vista) { ejes(rumbo, cabeceo - 0.05f, ladeo, &der, &arr, &fre); ojo.x = yo.x + af.x * 0.2f; ojo.y = yo.y + 0.08f; ojo.z = yo.z + af.z * 0.2f; }
    else { ejes(cam_r, cam_c, cam_l, &der, &arr, &fre); ojo.x = yo.x - fre.x * 0.95f + arr.x * 0.20f; ojo.y = yo.y - fre.y * 0.95f + arr.y * 0.20f; ojo.z = yo.z - fre.z * 0.95f + arr.z * 0.20f; }
    float s = suelo(ojo.x, ojo.z) + 0.16f; if (ojo.y < s) ojo.y = s;
}
static void mapita(void) {                                 // Media vuelta al mundo, con el norte arriba: es la textura del nivel 0
    enum { L = 128, X = ANCHO - L - 20, Y = 20 };
    s32 x = (s32)yo.x - L / 2, z = (s32)yo.z - L / 2;
    llenar(GPU_LUGAR(pag, X - 2, Y - 2), L + 4, L + 4, P_BLANCO);
    for (s32 j = 0; j < 2; j++) for (s32 i = 0; i < 2; i++) {      // Hasta 4 pedazos, porque el mundo da la vuelta
        u32 ox = i ? 0 : (u32)x & 255, oz = j ? 0 : (u32)z & 255, w0 = 256 - ((u32)x & 255), h0 = 256 - ((u32)z & 255);
        if (w0 > L) w0 = L;
        if (h0 > L) h0 = L;
        u32 w = i ? L - w0 : w0, h = j ? L - h0 : h0;
        if (w && h) copiar(GPU_LUGAR(4, 1536 + ox, oz), GPU_LUGAR(pag, X + (i ? w0 : 0), Y + (j ? L - h0 - h : L - h)), w, h, GPU_ESPEJO_Y);
    }
    for (u32 k = 0; k < 9; k++) llenar(GPU_LUGAR(pag, X + L / 2 - 1 + (s32)(af.x * k * 1.6f), Y + L / 2 - 1 - (s32)(af.z * k * 1.6f)), k ? 2 : 5, k ? 2 : 5, k ? P_BLANCO : P_AVION + 7);
}
static char renglon[84];
static void letrero(const char *a) { u32 k = 0; for (; a[k]; k++) renglon[k] = a[k]; for (; k < 78; k++) renglon[k] = ' '; }
static void cifra(u32 donde, u32 n, u32 d) { while (d--) { renglon[donde + d] = '0' + n % 10; n /= 10; } }
static void tablero(void) {
    if (cuadros_ % 6 == 0) {
        static const char R[] = "N NEE SES SOO NO";
        letrero("  VELOCIDAD     km/h    ALTURA      m    RUMBO        MOTOR    %   ");
        cifra(12, (u32)(vel * 60 * 50 * 3.6f), 3); cifra(31, (u32)(yo.y * 50), 4); cifra(47, (u32)(rumbo * 57.29578f), 3); cifra(61, (u32)(motor * 100), 3);
        u32 k = ((u32)(rumbo * 1.2732395f + 0.5f) & 7) * 2; renglon[51] = R[k]; renglon[52] = R[k + 1];
        if (automatico) { static const char A[] = "PILOTO"; for (u32 i = 0; i < 6; i++) renglon[69 + i] = A[i]; }
        pantalla_cursor(0, 0); for (u32 i = 0; i < 77; i++) pantalla_car(renglon[i]);
    }
}
static void teclas(void) {
    static u8 escape;
    while (UART_ESTADO & 2) {
        u32 c = UART_DATO;
        if (escape == 1) { escape = c == '[' ? 2 : 0; continue; }
        if (escape == 2) { escape = 0; if (c < 'A' || c > 'D') continue; c = "wsda"[c - 'A']; }
        if (c == 27) { escape = 1; continue; }
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == 'p') automatico ^= 1;
        else if (c == 'c') vista ^= 1;
        else if (c == 'm') mapa ^= 1;
        else if (c == 'i') invertido ^= 1;
        else if (c == 'k') { callado ^= 1; tocar_musica(!callado); }
        else if (c == 'n') nivel = LISTO;
        else for (u32 k = 0; k < 6; k++) if ("adwsqz"[k] == (char)c) {
            automatico = 0; tecla[k ^ 1] = 0;
            for (u32 j = 0; j < 6; j++) if (tecla[j]) tecla[j] = 14;            // Windows solo repite la ultima: las demas siguen mientras lleguen letras
            tecla[k] = tecla[k] ? 14 : 32;                      // La primera vez tarda medio segundo en repetir
        }
    }
}

static void barra(u32 k) { gpu_llenar(GPU_LUGAR(0, 440, 380), k * 4, 6, P_BLANCO); }   // De 0 a 100
static void preparar(u32 cual) {
    aqui = &PAISAJES[cual]; semilla = 77 + cual * 1013;
    gpu_esperar(); GRAFICO_PALETA[P_BLANCO] = 0xFFFFFF; GRAFICO_PALETA[P_NEGRO] = 0x101418;
    gpu_llenar(GPU_LUGAR(0, 0, 0), ANCHO, ALTO, P_NEGRO); grafico_ver(0, 1); pedida = 0;
    letrero("                                  V U E L O"); u32 j = 0; for (const char *s = aqui->nombre; *s; s++) renglon[46 + j++] = *s;
    pantalla_cursor(0, 0); for (u32 i = 0; i < 77; i++) pantalla_car(renglon[i]);
    levantar(); barra(65);
    memset(listos, 0, sizeof listos);
    colores(); barra(82);
    for (u32 k = 0; k < 16; k++) { empezar(0, k & 3, k >> 2); while (obra.activa) renglon_de_textura(); barra(82 + k); }    // Lo minimo: las demas se hacen volando
    yo.x = 60; yo.z = 60; yo.y = suelo(60, 60) + 5; rumbo = cam_r = 0.7f; cabeceo = ladeo = cam_c = cam_l = 0; vel = 0.045f; motor = 0.55f;
    ejes(rumbo, 0, 0, &ad, &aa, &af); vista_en = empezo = leer_csr(mcycle);
}

int main(void) {
    grafico_esperar(); video_modo(1);
    escribir_csr(mtvec, (u32)pasar); escribir_csr(mie, 1 << 16); poner_csr(mstatus, 8); TIMER_PERIODO = 1200;
    pantalla_formato(80, 1, 1, 0); pantalla_lugar(0, ALTO - 44);
    u32 cual = 0; preparar(cual); tocar_musica(1);
    u32 pasos = 1, pedidos = 0, pagados = 0; pag = 1;
    for (;;) {
        teclas();
        if (nivel == LISTO) { nivel = 0; cual = (cual + 1) & 3; while (entra != sale) {} preparar(cual); pagados = tardes; }
        for (u32 k = 0; k < pasos; k++) { volar(); camara(); }
        sonido();
        cielo(); sol_y_nubes(); terreno();
        if (cuadros_ % 7 == 0) for (u32 k = 0; k < 4; k++) GRAFICO_PALETA[P_BRILLO + k] = (cuadros_ / 7 & 3) == k ? 0xF8FCFF : pal[4 + (k & 1)];
        if (!vista) avioneta();
        if (mapa) mapita();
        tablero();
        u32 *p = hueco(2); p[0] = 8; p[1] = pag; lista_ya(p + 2); pag = pag % 3 + 1; pedidos++; cuadros_++;
        while (pedidos - hechos > 1) trabajar();                // A lo mas un cuadro adelantado; mientras, las texturas que faltan
        pasos = 1 + tardes - pagados; pagados += pasos - 1; if (pasos > 5) pasos = 5;
        // Si la GPU va justa, menos detalle; si le sobra, mas
        if (tarda > 850000) detalle *= tarda > 900000 ? 0.96f : 0.985f; else if (tarda < 815000) detalle += 0.004f;
        detalle = entre(detalle, 1.0f, 4.0f);
    }
}
