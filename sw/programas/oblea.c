// OBLEA: un juego en 3D para MISIRI (60 MHz y GPU), en un solo archivo.
// En la fábrica de chips todas las máquinas despertaron, y solo queda la técnica del turno de noche, con su remachadora.
// Son tres niveles: hay que hallar el fusible de cada puerta y llegar a la palanca de salida. Hay cuartos secretos.
//
// W A S D o flechas: andar y girar     Q Z: de lado          I K: mirar arriba y abajo    Espacio o F: disparar
// E: abrir puertas y mover palancas    C: golpear            M: mapa                      G: 640x360 (60 cuadros por segundo) o 1280x720 (menos)
// P: el piloto juega solo (así empieza; cualquier tecla de andar te da el control)        N: otro nivel     R: repetirlo     X: música
//
// Cómo funciona: el mundo son cuartos de hasta 8 lados, con las esquinas donde sea y el piso y el techo a cualquier altura. Desde el
// cuarto donde estás se sigue por cada hueco hasta el cuarto de al lado, y de cada columna de la pantalla se sabe qué renglones le
// tocan. Las paredes van por columnas y los pisos por renglones, que están a una sola distancia: por eso las
// texturas no se doblan. Texturas, máquinas y objetos se dibujan al arrancar, con recetas y con esferas; no hay ninguna imagen guardada.
// Todo cabe en 32 KiB: el programa va hecho para ocupar poco, y lo que pinta (RAPIDO), para ir rápido
#pragma GCC optimize("Os", "no-tree-loop-im", "no-caller-saves", "no-tree-scev-cprop", "inline-stringops", "no-tree-coalesce-vars", "no-gcse-lm", "no-tree-bit-ccp")
#include "misiri.h"
// Un número con decimales en una sola instrucción, con cuatro cifras buenas: el compilador gastaría tres
#define F(x) ({ float f_; asm ("lui %0, %1" : "=r" (f_) : "i" (((union { float f; u32 u; }){ x }).u >> 12)); f_; })
#define RAPIDO __attribute__((optimize("O2", "tree-ch", "move-loop-invariants", "caller-saves", "tree-scev-cprop", "tree-loop-im")))

// ---- Colores: 16 tintes de 16 tonos. BRASA y NEON brillan solos: la oscuridad no los apaga
enum { GRIS, COBRE, CERAMICA, PCB, ROJO, VIOLETA, AZUL, HIELO, LATON, LADRILLO, PIZARRA, NOCHE, ORO, TINTA, BRASA, NEON };
static const u8 TINTE[16][3] = {
    {200, 206, 216}, {216, 124, 76}, {232, 230, 214}, {50, 150, 112}, {224, 40, 48}, {150, 116, 206}, {76, 128, 224}, {70, 222, 236},
    {214, 176, 92}, {196, 92, 62}, {126, 132, 160}, {128, 84, 186}, {255, 214, 70}, {84, 80, 98}, {0, 0, 0}, {0, 0, 0} };
#define C(tinte, tono) ((tinte) << 4 | (tono))

// ---- Texturas de 64 x 64: cada una es una receta de pasos
enum { T_CERAMICA, T_PIZARRA, T_LADRILLO, T_CIRCUITO, T_METAL, T_PUERTA, T_ESCALON, T_COLUMNA, T_ESCORIA, T_OBLEA, T_CAJA, T_BOTON, T_TUBOS,
       T_LOSA, T_PLACA, T_TECHO, T_LAMPARA, T_REFRI, T_GRAVA, T_COBRE, T_ROJA, T_AZUL, T_AMARILLA, T_FIN, T_CIELO };
enum { FONDO = 100, PANEL, MURO, REMACHE, CHORRO, FOCO, PISTAS, GRIETA, LETRAS, TUBO, ONDAS, ROMBOS, DISCO, RISCO, ACABA };

enum { P_TEX = 2, P_CIELO = 3, P_FIGURAS = 4, P_BARRA = 5 };       // Las imágenes; la 0 y la 1 son las que se ven

// ---- Mundo
enum { VACIA, JUGADOR, M_VIGIA, M_SOLDADORA, M_TENAZA, M_CAPATAZ, TANQUE, FAROL, MECHERO, TERMO, REMACHES, CHALECO, F_ROJO, F_AZUL, F_AMARILLO, BOLA, BOLAV, ESTALLIDO, HUMO, CHISPA, TIPOS };
enum { NADA, PUERTA, ELEVADOR, DANA, PARPADEA };
typedef struct { u8 luz, pared, borde, piso, techo, tipo; } estilo;      // La luz, de 0 a 7, y las texturas; borde es lo que se ve de un escalón o de una puerta desde afuera
typedef struct { float x, y, nx, ny, largo; u8 v[2], tex; } arista;      // De esta esquina a la que sigue; (nx, ny) mira hacia adentro
typedef struct { float piso, techo, bajo, alto; const estilo *e; const u8 *c; u8 n, luz, estado, visto; s16 reloj; arista a[8]; } sector;   // De bajo a alto sube un elevador; una puerta, de piso a alto

typedef struct { float x, y, z, vx, vy, vz, ang; s16 vida, reloj; u8 tipo, sec, sec2, estado; } cosa;
typedef struct { s16 arriba, abajo, techo, piso; } columna; // Se ve de arriba a abajo; el techo llega hasta 'techo', y el piso empieza en 'piso'
typedef struct { columna *w; s16 x1, x2; u8 sec; } visita;
typedef struct dibujo { struct dibujo *sig; const s16 *a, *b; float iz, diz, uz, duz, ref; s16 x1, x2; u8 luz, plano; } dibujo;
// La memoria grande va junta y aquí: lo que se declara al final queda cerca de gp, y se lee con una sola instrucción
enum { CUARTOS = 64, VISITAS = 96, DIBUJOS_MAX = 240, COLUMNAS = 8192, COSAS = 80 };
static columna monton[COLUMNAS];
static visita vis[VISITAS];
static dibujo dib[DIBUJOS_MAX], *lista[T_CIELO + 1];
static float cerca[1024];                                   // foco / (d + 0.5): la distancia de un piso a un punto de altura, a d renglones del horizonte
static s16 empieza[720];                                    // Un piso, por renglones: en qué columna empieza cada uno
static u8 fila[2048] __attribute__((aligned(4))), t[64][64] __attribute__((aligned(4)));    // Un renglón, y la textura o la figura que se está haciendo
static s8 prof[64][64];                                     // Qué tan cerca quedó cada punto de una figura
static struct { float x, z; const cosa *c; } enfrente[COSAS];
static sector sec[CUARTOS];
static cosa cosas[COSAS];

// ---- Texturas: una receta por textura, paso por paso
static const s8 RECETAS[] = {
    // T_CERAMICA: losetas claras, una franja de cobre y el zócalo
    FONDO, CERAMICA, 9, 1, 2, 4,  MURO, 32, 16, -4,  PANEL, 0, 36, 64, 5, -1, 2, COBRE,  PANEL, 0, 54, 64, 10, -3, 2, PIZARRA,  CHORRO, 10, -1, ACABA,
    // T_PIZARRA: placas grandes
    FONDO, PIZARRA, 8, 1, 4, 3,  PANEL, 0, 0, 64, 40, 0, 2, -1,  PANEL, 0, 40, 40, 24, -1, 2, -1,  PANEL, 40, 40, 24, 24, 1, 2, -1,  GRIETA, 2,  CHORRO, 10, -1, ACABA,
    // T_LADRILLO: refractario, quemado
    FONDO, LADRILLO, 8, 1, 4, 4,  MURO, 21, 8, -4,  CHORRO, 16, -2, ACABA,
    // T_CIRCUITO: pistas de cobre, chips y luces
    FONDO, PCB, 6, 1, 2, 4,  PISTAS, 3,  PANEL, 6, 8, 22, 18, 0, 1, TINTA,  LETRAS, 9, 13, 16, 8, 8,  PANEL, 38, 6, 18, 28, 0, 1, TINTA,  LETRAS, 41, 10, 12, 20, 4,
    PANEL, 8, 40, 12, 14, 2, 1, LATON,  PANEL, 28, 44, 30, 10, 0, 1, TINTA,  FOCO, 24, 34, 3, 3, 2,  FOCO, 32, 34, 3, 3, 6, ACABA,
    // T_METAL: lámina acanalada
    FONDO, GRIS, 7, 1, 2, 4,  TUBO, 0, 0, 16, 64, 9,  TUBO, 16, 0, 16, 64, 9,  TUBO, 32, 0, 16, 64, 9,  TUBO, 48, 0, 16, 64, 9,  PANEL, 0, 58, 64, 6, -3, 1, COBRE,  CHORRO, 16, -2, ACABA,
    // T_PUERTA: cortina de láminas con su luz
    FONDO, LATON, 8, 1, 2, 4,  MURO, 64, 8, -5,  PANEL, 0, 0, 7, 64, -2, 2, COBRE,  PANEL, 57, 0, 7, 64, -2, 2, COBRE,  PANEL, 14, 26, 36, 11, -3, -2, TINTA,  FOCO, 17, 30, 30, 3, 10,  CHORRO, 8, -1, ACABA,
    // T_ESCALON: la orilla encendida
    FONDO, PIZARRA, 6, 1, 2, 4,  PANEL, 0, 0, 64, 3, 5, 1, -1,  FOCO, 0, 4, 64, 2, 9,  PANEL, 0, 7, 64, 2, -3, 0, -1,  CHORRO, 8, -2, ACABA,
    // T_COLUMNA
    FONDO, COBRE, 7, 1, 3, 4,  TUBO, 0, 0, 32, 64, 9,  TUBO, 32, 0, 32, 64, 9,  PANEL, 0, 0, 64, 7, 1, 2, -1,  PANEL, 0, 57, 64, 7, 0, 2, -1,  CHORRO, 14, -1, ACABA,
    // T_ESCORIA: afuera
    FONDO, VIOLETA, 5, 1, 9, 4,  RISCO, 4,  GRIETA, 6,  CHORRO, 16, -1, ACABA,
    // T_OBLEA: el disco, con sus chips
    FONDO, PIZARRA, 5, 1, 2, 4,  PANEL, 0, 0, 64, 64, 0, 2, -1,  DISCO, 27, ACABA,
    // T_CAJA: contenedor de plástico
    FONDO, AZUL, 8, 1, 2, 3,  TUBO, 8, 6, 16, 52, 9,  TUBO, 24, 6, 16, 52, 9,  TUBO, 40, 6, 16, 52, 9,  PANEL, 0, 0, 64, 64, 0, 2, -1,  PANEL, 18, 24, 28, 14, 3, 1, CERAMICA,  LETRAS, 21, 27, 22, 8, 0, ACABA,
    // T_BOTON: la palanca de salida
    FONDO, PIZARRA, 6, 1, 2, 4,  PANEL, 0, 0, 64, 64, 0, 2, -1,  PANEL, 16, 10, 32, 44, -3, -2, COBRE,  PANEL, 29, 16, 6, 32, -4, -1, TINTA,  PANEL, 22, 18, 20, 7, 4, 2, ORO,  FOCO, 20, 44, 6, 6, 6,  FOCO, 38, 44, 6, 6, 6, ACABA,
    // T_TUBOS
    FONDO, PIZARRA, 5, 1, 2, 4,  TUBO, 2, 0, 18, 64, 9,  TUBO, 24, 0, 10, 64, 8,  TUBO, 38, 0, 24, 64, 9,  PANEL, 0, 20, 64, 5, 1, 1, COBRE,  PANEL, 0, 48, 64, 5, 1, 1, COBRE,  CHORRO, 12, -2, ACABA,
    // T_LOSA: piso falso
    FONDO, PIZARRA, 7, 1, 2, 4,  PANEL, 0, 0, 32, 32, 0, 1, -1,  PANEL, 32, 0, 32, 32, -1, 1, -1,  PANEL, 0, 32, 32, 32, -1, 1, -1,  PANEL, 32, 32, 32, 32, 0, 1, -1,  GRIETA, 1, ACABA,
    // T_PLACA: rejilla
    FONDO, COBRE, 6, 1, 2, 4,  ROMBOS, 3,  PANEL, 0, 0, 64, 64, 0, 1, -1, ACABA,
    // T_TECHO
    FONDO, PIZARRA, 5, 1, 3, 4,  PANEL, 0, 0, 64, 32, 0, 1, -1,  PANEL, 0, 32, 64, 32, -1, 1, -1, ACABA,
    // T_LAMPARA: tubos de luz
    FONDO, PIZARRA, 5, 1, 2, 4,  PANEL, 0, 0, 64, 64, 0, 1, -1,  PANEL, 6, 10, 52, 14, -2, -2, -1,  FOCO, 9, 14, 46, 6, 15,  PANEL, 6, 42, 52, 14, -2, -2, -1,  FOCO, 9, 46, 46, 6, 15, ACABA,
    // T_REFRI, T_GRAVA, T_COBRE
    FONDO, HIELO, 6, 0, 0, 4,  ONDAS, 6, ACABA,
    FONDO, PIZARRA, 5, 3, 5, 3,  GRIETA, 3, ACABA,
    FONDO, BRASA, 7, 0, 0, 4,  ONDAS, 6, ACABA,
    // T_ROJA, T_AZUL, T_AMARILLA: puertas con fusible
#define CERRADA(tinte) FONDO, PIZARRA, 7, 1, 2, 4,  MURO, 64, 8, -4,  PANEL, 0, 0, 64, 9, 2, 2, tinte,  PANEL, 0, 55, 64, 9, 2, 2, tinte,  PANEL, 20, 18, 24, 28, -3, -2, TINTA,  TUBO, 26, 22, 12, 20, 12,  PANEL, 26, 27, 12, 10, 0, 0, tinte, ACABA
    CERRADA(ROJO), CERRADA(AZUL), CERRADA(ORO),
};

static u32 semilla = 1;
static u32 azar(void) { semilla ^= semilla << 13; semilla ^= semilla >> 17; semilla ^= semilla << 5; return semilla >> 8; }

static void mas(s32 x, s32 y, s32 d) {                      // Aclara u oscurece un punto, sin cambiarle el tinte
    u8 *p = &t[y & 63][x & 63];
    s32 k = (*p & 15) + d;
    *p = (*p & 0xF0) | (k < 1 ? 1 : k > 15 ? 15 : k);
}
static s32 nodo(s32 x, s32 y) {
    u32 h = (u32)x * 0x9E3779B1u ^ (u32)y * 0x85EBCA77u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du;
    return h >> 28;
}
static s32 nube(s32 x, s32 y, s32 p) {                      // Ruido suave de 0 a 15 que se repite cada 64
    s32 q = 1 << p, m = (64 >> p) - 1, fx = x & (q - 1), fy = y & (q - 1), a = x >> p & m, b = y >> p & m, c = (a + 1) & m, d = (b + 1) & m;
    return ((nodo(a, b) * (q - fx) + nodo(c, b) * fx) * (q - fy) + (nodo(a, d) * (q - fx) + nodo(c, d) * fx) * fy) >> 2 * p;
}

static const s8 *receta(const s8 *r) {                      // Pinta una textura en t y devuelve dónde empieza la que sigue
    for (;;) {
        s32 op = *r++, a = r[0], b = r[1], c = r[2], d = r[3], e = r[4], f = r[5];
        if (op == ACABA) return r;
        if (op == FONDO) { a = b = 0; c = d = 64; }
        if (op == CHORRO) {                                 // Escurrimientos: a rayas, de b tonos
            for (; a; a--) {
                u32 x = azar(), y = azar() & 63, n = azar() & 31;
                for (; n; n--, y++) if (y < 64) mas(x, y, azar() & 1 ? b : b + 1);
            }
            goto otro;
        }
        if (op == GRIETA) {
            for (; a; a--) {
                u32 x = azar(), y = azar(), s = azar();
                for (u32 n = 28; n; n--) { mas(x, y, -4); mas(x + 1, y + 1, 1); y += s & 1; x += azar() % 3 - 1; }
            }
            goto otro;
        }
        if (op == REMACHE) {
            for (s32 j = 0; j < f; j++) for (s32 i = 0; i < e; i++) {
                s32 x = a + i * c, y = b + j * d;
                mas(x, y, 5); mas(x + 1, y, 2); mas(x, y + 1, 1); mas(x + 1, y + 1, -4); mas(x + 2, y + 1, -3); mas(x + 1, y + 2, -3);
            }
            goto otro;
        }
        s32 w = c, h = d, x0 = a, y0 = b;
        if (op == MURO || op == ONDAS || op == ROMBOS || op == PISTAS || op == DISCO || op == RISCO) { x0 = y0 = 0; w = h = 64; }
        for (s32 y = y0; y < y0 + h; y++) for (s32 x = x0; x < x0 + w; x++) {
            u8 *p = &t[y & 63][x & 63];
            s32 i = x - x0, j = y - y0, orilla = (i == 0 || j == 0) - (i == w - 1 || j == h - 1), g = 0;
            switch (op) {
            case FONDO:  *p = C(r[0], r[1]); g = (s32)(azar() % (u32)(2 * r[2] + 1)) - r[2] + (nube(x, y, r[4]) - 7) * r[3] / 8; break;
            case PANEL:  if (r[6] >= 0) *p = C(r[6], *p & 15); g = e + orilla * f; break;
            case MURO: {
                s32 v = y / b, u = (x + (v & 1) * a / 2) & 63, k = u % a, l = y % b;
                g = k == 0 || l == 0 ? c : nodo(u / a + 7, v + 3) % 5 - 2 + (k == 1 || l == 1) - (k == a - 1 || l == b - 1);
                break; }
            case FOCO:   *p = C(NEON, e); g = 0; if (orilla) *p = C(NEON, e - 1); break;
            case PISTAS: g = nodo(x >> 3, y >> 3) & 1 ? ((x + y) & 7) == a || ((x - y) & 7) == a : (x & 7) == a || (y & 7) == a; if (g) *p = C(LATON, 7); break;   // Rectas o en diagonal, por cuadros
            case DISCO:  { s32 k = (x - 32) * (x - 32) + (y - 32) * (y - 32); if (k < a * a) { *p = k > (a - 2) * (a - 2) ? C(CERAMICA, 12) : x % 7 && y % 6 ? C("\5\6\7\5\6"[(x / 7 + y / 6 + nodo(x / 7, y / 6) / 8) % 5], 7 + (x + y) / 14) : C(LATON, 9); } g = 0; break; }   // Con visos
            case LETRAS: *p = (j & 1) || nodo(x * 3, y) < 6 ? *p : C(NEON, e + (nodo(x, y * 5) & 3)); g = 0; break;
            case TUBO:   { s32 k = 2 * i - w + 5; g = e - k * k * (e + 4) / (w * w); break; }
            case ONDAS:  { s32 k = nube(x, y, 4) + nube(x + 9, y + 5, 3) - 15; g = (k < 0 ? k : -k) + a; break; }
            case ROMBOS: g = ((x + y) & 7) == 0 && (y & 8) ? a : ((x - y) & 7) == 0 && !(y & 8) ? a : 0; break;
            case RISCO:  g = (nube(x, y, 3) - nube(x + 2, y + 2, 3)) / 1; break;
            }
            mas(x, y, g);
        }
    otro:
        r += "\5\7\3\6\2\5\1\1\5\5\1\1\1\1"[op - FONDO];
    }
}

static void paleta(u32 rojo, u32 oro) {                     // rojo y oro, de 0 a 255: el golpe y lo que se recoge
    static const u8 BRILLA[2][16][3] = {
        {{16,0,0},{44,4,0},{76,8,0},{108,14,0},{140,22,0},{172,34,0},{200,50,0},{224,72,0},{242,98,4},{252,126,12},{255,154,28},{255,182,50},{255,208,84},{255,228,124},{255,242,176},{255,252,226}},
        {{70,0,0},{130,8,4},{200,24,12},{255,70,40},{0,50,10},{10,110,24},{40,190,50},{130,255,120},{0,40,70},{16,100,140},{50,180,220},{150,240,255},{90,90,100},{160,160,170},{220,220,214},{255,252,236}} };
    for (u32 c = 0; c < 256; c++) {
        const u8 *q = c < 224 ? TINTE[c >> 4] : BRILLA[(c >> 4) - 14][c & 15];
        u32 k = c < 224 ? (c & 15) * 17 : 255, r = q[0] * k / 255, g = q[1] * k / 255, b = q[2] * k / 255;
        r += (255 - r) * (rojo + oro) >> 9; g += ((200 * oro) >> 9) - (g * (rojo + oro) >> 9); b -= b * (rojo + oro) >> 9;
        GRAFICO_PALETA[c] = r << 16 | g << 8 | b;
    }
}

// ---- Figuras de 64 x 64 puntos: modelos de esferas y bloques que se dibujan una vez, al arrancar, desde 8 lados
static float gx[3], gy[3], gz[3];                           // Hacia dónde quedan la derecha, arriba y quien mira, según el giro
static float recorre;                                       // Lo que baja el guardamano al cargar el arma
static s32 corrido;                                         // Para las figuras de más de 64 de ancho

static float seno(float a) {                                // Error menor de 0.0002
    a -= F(6.2831853) * (float)(s32)(a * F(0.15915494) + (a < 0 ? -F(0.5) : F(0.5)));
    if (a > F(1.5707963)) a = F(3.1415927) - a;
    if (a < -F(1.5707963)) a = -F(3.1415927) - a;
    float q = a * a;
    return a * (F(1.0) - q * (F(0.16666667) - q * (F(0.0083333) - q * F(0.000198))));
}
#define coseno(a) seno((a) + F(1.5707963))

static void girar(float lado, float picada) {
    float c = coseno(lado), s = seno(lado), d = coseno(picada), e = seno(picada);
    gx[0] = c;     gx[1] = 0; gx[2] = -s;
    gy[0] = -s * e; gy[1] = d; gy[2] = -c * e;
    gz[0] = s * d; gz[1] = e; gz[2] = c * d;
}
static float por(const float *g, float x, float y, float z) { return g[0] * x + g[1] * y + g[2] * z; }

static void punto(s32 x, s32 y, float d, u32 color, float luz) {   // luz, de -1 a 1
    if ((u32)x > 63 || (u32)y > 63 || (s32)d < prof[y][x]) return;
    prof[y][x] = (s32)d;
    s32 k = color & 15;
    if (color < 224) { k += (s32)(luz * F(7.0) + F(8.0)) - 10 + (s32)(nodo(x, y) & 1); k = k < 1 ? 1 : k > 15 ? 15 : k; }
    t[y][x] = (color & 0xF0) | k;
}
#define EN_X(x) (F(32.0) - (float)corrido + (x))
#define EN_Y(y) (F(62.0) - (y))

static void bola(float x, float y, float z, float r, u32 color) {
    float a = EN_X(por(gx, x, y, z)), b = EN_Y(por(gy, x, y, z)), d = por(gz, x, y, z), i = F(1.0) / r;
    for (s32 v = (s32)(b - r); v <= (s32)(b + r); v++) for (s32 u = (s32)(a - r); u <= (s32)(a + r); u++) {
        float p = ((float)u + F(0.5) - a) * i, q = (b - (float)v - F(0.5)) * i, w = F(1.0) - p * p - q * q;
        if (w <= 0) continue;
        w = __builtin_sqrtf(w);
        punto(u, v, d + w * r, color, F(0.6) * w + F(0.62) * q - F(0.5) * p);
    }
}
static void hueso(float x, float y, float z, float X, float Y, float Z, float r, float R, u32 color) {
    float l = __builtin_fabsf(X - x) + __builtin_fabsf(Y - y) + __builtin_fabsf(Z - z), m = r < R ? r : R;
    s32 n = 1 + (s32)(F(1.4) * l / (m + F(0.5)));
    for (s32 k = 0; k <= n; k++) { float q = (float)k / (float)n; bola(x + q * (X - x), y + q * (Y - y), z + q * (Z - z), r + q * (R - r), color); }
}
typedef struct { s8 grupo, x, y, z, X, Y, Z, r, R; u8 color; } parte;
static void cilindro(const parte *b) {                      // De y a Y, de radio r, visto un poco desde arriba; R, el tono de la tapa
    float r = b->r * F(0.5);
    for (s32 u = (s32)-r; u <= (s32)r; u++) {
        float p = (float)u / (r + F(0.5)), w = __builtin_sqrtf(F(1.0) - p * p);
        s32 c = (s32)(w * r * F(0.4)), y1 = 62 - b->Y / 2, y2 = 62 - b->y / 2 + c - (s32)(r * F(0.3));
        for (s32 v = y1 - c; v <= y2; v++) punto(32 - corrido + b->x / 2 + u, v, (float)b->z, v < y1 + c ? (u8)b->R : b->color, v < y1 + c ? F(0.3) : F(0.75) * w - F(0.6) * p - F(0.2));
    }
}
static void prisma(const parte *b) {                        // Una pieza de aristas rectas que se aleja: de lejos (x, y) a cerca (X, Y); r y R, medios anchos; z y Z, medios altos
    for (s32 k = 0; k <= 64; k++) {                         // Rebanadas, cada una encima de la anterior: de las de atrás solo quedan la orilla de arriba y las de los lados
        s32 x = 32 - corrido + (b->x * 64 + (b->X - b->x) * k) / 128, y = 62 - (b->y * 64 + (b->Y - b->y) * k) / 128, w = (b->r * 64 + (b->R - b->r) * k) / 128, h = (b->z * 64 + (b->Z - b->z) * k) / 128;
        for (s32 v = -h; v <= h; v++) for (s32 u = -w; u <= w; u++) punto(x + u, y + v, 0, b->color, v == -h ? F(0.75) : u == -w || u == w ? -F(0.3) : 0);
    }
}
static void limpiar(void) { memset(t, 0, sizeof t); memset(prof, -127, sizeof prof); }

// Una máquina: huesos en medios puntos (x a su izquierda, y arriba, z al frente). El grupo dice qué gira: 1, brazos; 2, piernas; +4, también del otro lado
enum { CUERPO, BRAZO, PIERNA, PAR = 4, CILINDRO = 8, PRISMA };
#define NO_MAS { 99, 0, 0, 0, 0, 0, 0, 0, 0, 0 }
static const parte MAQUINAS[] = {
    // El vigía: flaco, un solo ojo enorme y un cañón en cada brazo
    { CUERPO, 0, 85, 0, 0, 64, 0, 12, 8, C(CERAMICA, 9) }, { CUERPO, 0, 74, 9, 0, 74, 10, 4, 4, C(NEON, 2) }, { CUERPO, -5, 54, 0, 5, 54, 0, 6, 6, C(GRIS, 6) }, { CUERPO, 0, 88, 0, 0, 100, 0, 3, 3, C(GRIS, 6) },
    { CUERPO | PAR, 0, 107, 0, 9, 107, 0, 10, 9, C(CERAMICA, 10) }, { CUERPO, 0, 107, 7, 0, 107, 8, 7, 7, C(TINTA, 5) }, { CUERPO, 0, 107, 12, 0, 107, 12, 5, 5, C(NEON, 10) }, { CUERPO, 11, 114, -2, 13, 124, -4, 2, 1, C(GRIS, 8) },
    { PIERNA | PAR, 7, 52, 0, 11, 30, 6, 4, 4, C(GRIS, 7) }, { PIERNA | PAR, 11, 30, 6, 11, 8, -2, 5, 4, C(CERAMICA, 8) }, { PIERNA | PAR, 11, 4, -4, 11, 4, 8, 5, 4, C(COBRE, 7) },
    { CUERPO | PAR, 15, 84, 0, 18, 83, 0, 7, 6, C(COBRE, 9) }, { BRAZO | PAR, 19, 80, 0, 22, 62, 6, 4, 4, C(GRIS, 7) }, { BRAZO | PAR, 22, 62, 6, 20, 60, 26, 6, 3, C(GRIS, 5) }, NO_MAS,
    // La soldadora: careta con una rendija al rojo, tanque a la espalda y cuatro patas de insecto
    { CUERPO, 0, 80, 0, 0, 60, 2, 15, 12, C(COBRE, 9) }, { CUERPO | PAR, 9, 94, -13, 9, 66, -15, 8, 8, C(AZUL, 8) }, { CUERPO, 0, 99, 4, 0, 88, 9, 11, 9, C(LATON, 8) }, { CUERPO | PAR, 0, 97, 15, 6, 97, 13, 3, 3, C(BRASA, 13) },
    { PIERNA | PAR, 8, 56, 4, 30, 46, 8, 5, 4, C(GRIS, 7) }, { PIERNA | PAR, 30, 46, 8, 26, 4, 14, 4, 2, C(GRIS, 6) }, { PIERNA | PAR, 8, 56, -6, 30, 44, -18, 5, 4, C(GRIS, 6) }, { PIERNA | PAR, 30, 44, -18, 24, 6, -24, 4, 2, C(GRIS, 5) },
    { BRAZO | PAR, 15, 82, 4, 25, 68, 14, 6, 5, C(COBRE, 8) }, { BRAZO | PAR, 25, 68, 14, 17, 74, 32, 5, 2, C(GRIS, 6) }, { BRAZO | PAR, 17, 74, 34, 17, 75, 36, 3, 2, C(BRASA, 14) }, NO_MAS,
    // La tenaza: un caparazón bajo, seis patas y dos pinzas
    { CUERPO, -12, 40, -4, 12, 40, -4, 19, 19, C(ORO, 9) }, { CUERPO, 0, 56, -6, 0, 58, -10, 9, 6, C(TINTA, 7) }, { CUERPO | PAR, 0, 42, 13, 14, 42, 12, 5, 4, C(TINTA, 4) }, { CUERPO | PAR, 5, 43, 18, 12, 43, 16, 2, 2, C(NEON, 3) },
    { PIERNA | PAR, 18, 38, 6, 38, 36, 12, 4, 3, C(GRIS, 7) }, { PIERNA | PAR, 38, 36, 12, 44, 3, 16, 3, 2, C(GRIS, 6) }, { PIERNA | PAR, 18, 38, -6, 42, 38, -8, 4, 3, C(GRIS, 7) }, { PIERNA | PAR, 42, 38, -8, 50, 3, -10, 3, 2, C(GRIS, 6) },
    { PIERNA | PAR, 16, 38, -14, 34, 38, -26, 4, 3, C(GRIS, 7) }, { PIERNA | PAR, 34, 38, -26, 40, 3, -34, 3, 2, C(GRIS, 6) },
    { BRAZO | PAR, 16, 44, 14, 28, 48, 28, 6, 6, C(COBRE, 9) }, { BRAZO | PAR, 28, 50, 30, 20, 62, 46, 6, 1, C(ROJO, 9) }, { BRAZO | PAR, 28, 44, 30, 18, 42, 48, 6, 1, C(ROJO, 8) }, NO_MAS,
    // El capataz: una caldera que camina, con la boca del horno abierta y dos chimeneas
    { CUERPO, 0, 82, 0, 0, 62, 0, 25, 23, C(LADRILLO, 8) }, { CUERPO | PAR, 0, 66, 16, 9, 66, 14, 11, 10, C(TINTA, 4) }, { CUERPO | PAR, 0, 64, 22, 8, 64, 20, 7, 6, C(BRASA, 10) }, { CUERPO | PAR, 5, 74, 26, 5, 56, 26, 1, 1, C(GRIS, 3) },
    { CUERPO, 0, 108, 4, 0, 110, 4, 11, 9, C(GRIS, 8) }, { CUERPO | PAR, 5, 109, 14, 6, 109, 13, 3, 2, C(BRASA, 14) }, { CUERPO | PAR, 17, 98, -10, 20, 122, -12, 6, 5, C(COBRE, 7) }, { CUERPO | PAR, 0, 94, 14, 20, 92, 8, 4, 4, C(LATON, 9) },
    { PIERNA | PAR, 13, 50, 0, 17, 28, 3, 10, 8, C(GRIS, 6) }, { PIERNA | PAR, 17, 28, 3, 17, 7, 0, 9, 10, C(LADRILLO, 7) }, { BRAZO | PAR, 28, 86, 0, 37, 64, 2, 9, 7, C(LADRILLO, 9) }, { BRAZO | PAR, 37, 64, 2, 33, 52, 20, 9, 10, C(GRIS, 6) }, NO_MAS };

// La pose: ángulos en 1/32 de radián de brazos y piernas (izquierda y derecha), cuánto se inclina y cuánto se cae
typedef struct { s8 brazo[2], pierna[2], inclina, cae; } pose;
static const pose POSES[10] = { { { 9, -9 }, { -18, 18 }, 3, 0 }, { { 0, 0 }, { 0, 0 }, 2, 0 }, { { -9, 9 }, { 18, -18 }, 3, 0 },       // Camina
    { { -60, 0 }, { 6, -6 }, -6, 0 }, { { -24, 6 }, { -10, 10 }, 8, 0 }, { { 20, 20 }, { -8, 8 }, -12, 0 },                             // Ataca y le duele
    { { 24, 30 }, { -8, 10 }, -8, 14 }, { { 30, 40 }, { -10, 16 }, -4, 28 }, { { 30, 45 }, { -10, 20 }, 0, 42 }, { { 30, 45 }, { -6, 14 }, 0, 48 } };   // Muere

static void rotar(float *a, float *b, s32 giro) {           // Gira (a, b), en 1/32 de radián
    float g = (float)giro * F(0.03125), c = coseno(g), s = seno(g), h = *a * c + *b * s;
    *b = *b * c - *a * s; *a = h;
}
static const parte *partes(const parte *p, const pose *q) {   // Devuelve dónde empieza la lista que sigue
    for (; p->grupo != 99; p++) if (p->grupo == CILINDRO) cilindro(p); else if (p->grupo == PRISMA) prisma(p); else for (u32 lado = 0; lado <= (p->grupo & PAR) / 4u; lado++) {
        float v[2][3];
        u32 g = p->grupo & 3;
        for (u32 k = 0; k < 2; k++) {
            const s8 *e = k ? &p->X : &p->x;
            float x = lado ? -e[0] : e[0], y, z = e[2];
            if (g == BRAZO) { y = e[1] - 82; rotar(&y, &z, q->brazo[lado]); y += F(30.0) - recorre; }
            else { y = e[1] - 52; if (g) rotar(&y, &z, q->pierna[lado]); }
            if (g != PIERNA) rotar(&z, &y, q->inclina);
            y += F(52.0);
            rotar(&x, &y, q->cae);                          // De lado, hasta el piso
            y = y * F(0.5) + (float)q->cae * F(0.125);
            v[k][0] = (x - (float)q->cae) * F(0.5); v[k][1] = y < 2 && !recorre ? 2 : y; v[k][2] = z * F(0.5);
        }
        hueso(v[0][0], v[0][1], v[0][2], v[1][0], v[1][1], v[1][2], p->r * F(0.5), p->R * F(0.5), p->color);
    }
    return p + 1;
}
static const parte *monstruo(const parte *p, u32 cuadro_, float lado) {
    limpiar(); girar(lado, 0);
    if (cuadro_ >= 7) for (s32 y = -5; y < 6; y++) for (s32 x = -31; x < 32; x++)                                      // El aceite
        if (x * x + y * y * 30 + nube(x, y, 2) * 24 < ((s32)cuadro_ - 5) * 220) t[58 + y][32 + x] = C(TINTA, 2 + (nube(x, y, 2) >> 2));
    return partes(p, &POSES[cuadro_]);
}

// ---- Objetos, en el orden de O_. Van en medios puntos, como los monstruos
enum { O_TERMO = 136, O_REMACHES, O_CHALECO, O_ROJO, O_AZUL, O_AMARILLO, O_TANQUE, O_FAROL, O_MECHERO, O_MECHERO2, O_ARMA, O_ROSTRO = O_ARMA + 4,
       O_FUEGO = O_ROSTRO + 13, O_VERDE = O_FUEGO + 2, O_ESTALLA = O_VERDE + 2, O_HUMO = O_ESTALLA + 3, O_CHISPA = O_HUMO + 2, FIGURAS = O_CHISPA + 2 };
#define FUSIBLE(tinte) { CILINDRO, 0, 4, 0, 0, 12, 0, 9, C(LATON, 11), C(LATON, 10) }, { CILINDRO, 0, 12, 1, 0, 30, 0, 7, C(tinte, 13), C(tinte, 12) }, { CILINDRO, 0, 30, 2, 0, 38, 0, 9, C(LATON, 12), C(LATON, 10) }, NO_MAS
static const parte OBJETOS[] = {
    { CILINDRO, 0, 4, 0, 0, 36, 0, 15, C(LATON, 11), C(PCB, 9) }, { CILINDRO, 0, 14, 1, 0, 24, 0, 16, C(CERAMICA, 12), C(CERAMICA, 11) }, { CILINDRO, 0, 36, 2, 0, 42, 0, 6, C(LATON, 12), C(LATON, 9) }, NO_MAS,
    { PRISMA, 6, 18, 8, 0, 8, 8, 20, 20, C(COBRE, 9) }, { CUERPO | PAR, 0, 20, 8, 12, 20, 6, 6, 6, C(GRIS, 11) }, { CUERPO | PAR, 6, 24, 2, 6, 24, 2, 6, 6, C(GRIS, 12) }, NO_MAS,
    { PRISMA, 3, 26, 19, 0, 22, 19, 16, 16, C(AZUL, 11) }, { CUERPO | PAR, 0, 30, 12, 9, 22, 12, 2, 2, C(NEON, 10) }, { CUERPO | PAR, 0, 20, 12, 9, 12, 12, 2, 2, C(NEON, 9) }, NO_MAS,
    FUSIBLE(ROJO), FUSIBLE(AZUL), FUSIBLE(ORO),
    { CILINDRO, 0, 4, 0, 0, 54, 0, 21, C(ROJO, 10), C(ROJO, 9) }, { CUERPO, 0, 54, 0, 0, 57, 0, 20, 16, C(ROJO, 9) }, { CUERPO, 0, 74, 0, 0, 82, 0, 4, 7, C(LATON, 10) }, { CILINDRO, 0, 26, 1, 0, 36, 0, 22, C(CERAMICA, 11), C(CERAMICA, 10) }, NO_MAS,
    { CILINDRO, 0, 2, 0, 0, 6, 0, 16, C(COBRE, 8), C(COBRE, 7) }, { CUERPO, 0, 8, 0, 0, 98, 0, 3, 3, C(GRIS, 7) }, { CUERPO, -18, 102, 0, 18, 102, 0, 6, 6, C(NEON, 11) }, NO_MAS,
#define TUBO_DE_GAS { CUERPO, 0, 4, 0, 0, 62, 0, 7, 5, C(COBRE, 8) }, { CILINDRO, 0, 62, 2, 0, 72, 0, 11, C(BRASA, 6), C(GRIS, 5) }
    TUBO_DE_GAS, { CUERPO, 0, 78, 4, 3, 104, 4, 9, 3, C(BRASA, 8) }, { CUERPO, 0, 78, 9, 1, 94, 9, 6, 2, C(BRASA, 12) }, NO_MAS,
    TUBO_DE_GAS, { CUERPO, 0, 78, 4, -5, 110, 4, 9, 2, C(BRASA, 8) }, { CUERPO, 0, 78, 9, -2, 98, 9, 6, 2, C(BRASA, 12) }, NO_MAS,
};
// La remachadora, vista por quien la lleva: mide 128 x 64. Lo del grupo BRAZO es lo que se recorre al cargar
static const parte REMACHADORA[] = {
    { PRISMA, 2, 106, 5, 3, 98, 6, 1, 2, C(ORO, 12) }, { PRISMA, 2, 96, 9, 6, 84, 11, 9, 11, C(GRIS, 5) }, { PRISMA, 6, 84, 6, 26, 42, 11, 7, 11, C(GRIS, 8) },                                 // Mira, boca y cañón
    { PRISMA, 9, 78, 10, 10, 75, 10, 11, 11, C(GRIS, 10) }, { PRISMA, 12, 70, 11, 13, 67, 11, 12, 12, C(GRIS, 10) }, { PRISMA, 15, 62, 12, 16, 59, 12, 13, 13, C(GRIS, 10) },                      // Aletas
    { CILINDRO, 6, 2, 2, 0, 32, 0, 24, C(LATON, 11), C(LATON, 8) }, { CUERPO, -8, 34, 20, -8, 34, 20, 4, 4, C(GRIS, 12) }, { CUERPO, 2, 39, 20, 2, 39, 20, 4, 4, C(GRIS, 12) }, { CUERPO, 5, 30, 20, 5, 30, 20, 4, 4, C(GRIS, 12) },   // Tambor de remaches
    { PRISMA, 23, 50, 14, 58, -30, 26, 17, 32, C(GRIS, 6) }, { PRISMA, 24, 64, 3, 54, -2, 5, 5, 10, C(GRIS, 4) }, { PRISMA, 34, 45, 1, 38, 36, 1, 13, 15, C(ORO, 10) },                       // Cuerpo, riel y placa
    { CUERPO, 122, -26, 30, 88, -2, 30, 24, 18, C(AZUL, 9) }, { CUERPO, 82, 0, 34, 66, 8, 34, 15, 12, C(LATON, 7) },
    { BRAZO, -86, -24, 26, -24, 40, 28, 18, 13, C(AZUL, 9) }, { BRAZO, -46, 17, 28, -39, 25, 28, 16, 15, C(CERAMICA, 14) }, { BRAZO, -24, 40, 30, -12, 52, 32, 14, 12, C(LATON, 7) },
    { BRAZO, -10, 64, 34, 8, 72, 36, 5, 5, C(LATON, 9) }, { BRAZO, -9, 56, 35, 12, 63, 38, 5, 5, C(LATON, 9) }, { BRAZO, -9, 48, 36, 14, 54, 39, 5, 5, C(LATON, 8) }, NO_MAS };
// La técnica, en la barra: cabello, cuello, overol, cara, casco con lámpara y mechones; luego, lo que le van dejando los golpes: tizne y un curita
static const parte ROSTRO[] = {
    { CUERPO | PAR, 11, 34, -12, 19, 4, -9, 13, 9, C(LADRILLO, 8) }, { CUERPO, 0, 2, -2, 0, 10, -2, 6, 6, C(COBRE, 10) }, { CUERPO | PAR, 0, -2, 3, 24, -8, -1, 9, 7, C(AZUL, 9) }, { CUERPO, 0, 12, 0, 0, 24, 0, 10, 15, C(COBRE, 13) },
    { CUERPO | PAR, 1, 34, 11, 12, 27, 9, 4, 3, C(LADRILLO, 9) }, { CUERPO | PAR, 15, 28, 5, 17, 6, 6, 4, 5, C(LADRILLO, 9) }, { CUERPO, 0, 39, -1, 0, 40, -1, 18, 15, C(ORO, 11) }, { CUERPO | PAR, 0, 35, 15, 14, 34, 10, 3, 3, C(ORO, 9) },
    { CUERPO, 0, 45, 14, 0, 45, 15, 4, 4, C(NEON, 15) }, NO_MAS,
    { CUERPO, 8, 15, 14, 10, 11, 12, 2, 3, C(TINTA, 4) }, { CUERPO, -9, 17, 14, -4, 13, 16, 2, 2, C(CERAMICA, 15) }, { CUERPO, -8, 50, 8, -4, 42, 16, 1, 1, C(TINTA, 1) }, { CUERPO, 4, 28, 15, 10, 27, 13, 2, 2, C(TINTA, 4) } };

static void guardar(u32 n) {                                // De la RAM a su lugar en la DDR3
    volatile u32 *d = (volatile u32 *)&GRAFICO_IMAGEN(P_FIGURAS)[(n >> 5) * 64 * 2048 + (n & 31) * 64];
    const u32 *s = (const u32 *)t;
    for (u32 y = 0; y < 64; y++, d += 512 - 16) for (u32 x = 0; x < 16; x++) *d++ = *s++;
}
static void fuego(u32 n, s32 r, u32 color, s32 tonos, s32 hoyo) { // Una bola de fuego o de humo, de radio r
    limpiar();
    for (s32 y = 0; y < 64; y++) for (s32 x = 0; x < 64; x++) {
        s32 a = 2 * x - 63, b = 2 * y - 63, d = (s32)__builtin_sqrtf((float)(a * a + b * b)) / 2 + nube(x + (s32)n * 9, y, 3) - 4;
        if (d < r && d >= hoyo) t[y][x] = color + (r - d) * tonos / r;
    }
    guardar(n);
}

// ---- Los niveles: estilos de cuarto y, de cada nivel, esquinas (en cuartos de unidad), cuartos (piso y techo en octavos, estilo, esquinas), adornos y cosas
enum { E_MUELLE, E_CONT, E_CANAL, E_PORTON, E_ALMACEN, E_CONT2, E_ESC, E_ALTO, E_VENTANA, E_CABINA, E_PUERTA_R, E_PUENTE, E_ABAJO, E_SUBE, E_SILO, E_TORRE, E_SALIDA, E_INICIO, E_OCULTA, E_ANDEN, E_COBRE, E_LANCHA, E_ISLA, E_MONTA, E_ALTA, E_PUERTA_A, E_FOSA, E_CRISOL, E_ESCLUSA, E_SALA, E_PLATO, E_PASILLOC, E_MUEBLE, E_ORILLA, E_TINA, E_LANCHA2, E_REPISA, E_PUERTA_Y, E_SUBE2, E_AZOTEA, E_TORRE2, E_FINAL, NINGUNO };
static const estilo ESTILO[] = {
    { 6, T_ESCORIA, T_ESCALON, T_GRAVA, T_CIELO, NADA },   // E_MUELLE
    { 6, T_CAJA, T_CAJA, T_CAJA, T_CIELO, NADA },   // E_CONT
    { 7, T_ESCORIA, T_COLUMNA, T_REFRI, T_CIELO, DANA },   // E_CANAL
    { 5, T_COLUMNA, T_PUERTA, T_PLACA, T_PLACA, PUERTA },   // E_PORTON
    { 5, T_METAL, T_ESCALON, T_LOSA, T_TECHO, NADA },   // E_ALMACEN
    { 6, T_CAJA, T_CAJA, T_CAJA, T_LAMPARA, NADA },   // E_CONT2
    { 5, T_METAL, T_ESCALON, T_PLACA, T_TECHO, NADA },   // E_ESC
    { 6, T_CERAMICA, T_ESCALON, T_LOSA, T_LAMPARA, NADA },   // E_ALTO
    { 6, T_COLUMNA, T_CERAMICA, T_PLACA, T_PLACA, NADA },   // E_VENTANA
    { 6, T_CIRCUITO, T_METAL, T_LOSA, T_LAMPARA, PARPADEA },   // E_CABINA
    { 5, T_COLUMNA, T_ROJA, T_PLACA, T_PLACA, PUERTA },   // E_PUERTA_R
    { 7, T_ESCORIA, T_METAL, T_PLACA, T_CIELO, NADA },   // E_PUENTE
    { 5, T_ESCORIA, T_COLUMNA, T_REFRI, T_METAL, DANA },   // E_ABAJO
    { 6, T_ESCORIA, T_ESCALON, T_PLACA, T_CIELO, NADA },   // E_SUBE
    { 6, T_TUBOS, T_TUBOS, T_PLACA, T_CIELO, NADA },   // E_SILO
    { 5, T_COLUMNA, T_ESCALON, T_PLACA, T_TECHO, NADA },   // E_TORRE
    { 6, T_OBLEA, T_METAL, T_LOSA, T_LAMPARA, NADA },   // E_SALIDA
    { 5, T_LADRILLO, T_ESCALON, T_LOSA, T_LAMPARA, NADA },   // E_INICIO
    { 5, T_COLUMNA, T_LADRILLO, T_PLACA, T_PLACA, PUERTA },   // E_OCULTA
    { 5, T_LADRILLO, T_ESCALON, T_PLACA, T_TECHO, NADA },   // E_ANDEN
    { 7, T_LADRILLO, T_COLUMNA, T_COBRE, T_TECHO, DANA },   // E_COBRE
    { 6, T_LADRILLO, T_METAL, T_PLACA, T_TECHO, ELEVADOR },   // E_LANCHA
    { 6, T_LADRILLO, T_COLUMNA, T_PLACA, T_LAMPARA, NADA },   // E_ISLA
    { 6, T_METAL, T_METAL, T_PLACA, T_LAMPARA, ELEVADOR },   // E_MONTA
    { 5, T_TUBOS, T_LADRILLO, T_LOSA, T_TECHO, NADA },   // E_ALTA
    { 5, T_COLUMNA, T_AZUL, T_PLACA, T_PLACA, PUERTA },   // E_PUERTA_A
    { 5, T_TUBOS, T_METAL, T_LOSA, T_TECHO, NADA },   // E_FOSA
    { 7, T_COLUMNA, T_COLUMNA, T_COBRE, T_LAMPARA, NADA },   // E_CRISOL
    { 5, T_OBLEA, T_ESCALON, T_LOSA, T_LAMPARA, NADA },   // E_ESCLUSA
    { 6, T_CERAMICA, T_ESCALON, T_LOSA, T_TECHO, NADA },   // E_SALA
    { 7, T_OBLEA, T_ESCALON, T_OBLEA, T_OBLEA, NADA },   // E_PLATO
    { 4, T_CIRCUITO, T_METAL, T_LOSA, T_TECHO, PARPADEA },   // E_PASILLOC
    { 5, T_CIRCUITO, T_CIRCUITO, T_PLACA, T_TECHO, NADA },   // E_MUEBLE
    { 5, T_TUBOS, T_ESCALON, T_PLACA, T_TECHO, NADA },   // E_ORILLA
    { 7, T_TUBOS, T_COLUMNA, T_REFRI, T_TECHO, DANA },   // E_TINA
    { 6, T_TUBOS, T_METAL, T_PLACA, T_TECHO, ELEVADOR },   // E_LANCHA2
    { 6, T_TUBOS, T_COLUMNA, T_LOSA, T_LAMPARA, NADA },   // E_REPISA
    { 5, T_COLUMNA, T_AMARILLA, T_PLACA, T_PLACA, PUERTA },   // E_PUERTA_Y
    { 5, T_CERAMICA, T_ESCALON, T_PLACA, T_LAMPARA, NADA },   // E_SUBE2
    { 6, T_METAL, T_ESCALON, T_GRAVA, T_CIELO, NADA },   // E_AZOTEA
    { 7, T_OBLEA, T_OBLEA, T_PLACA, T_CIELO, NADA },   // E_TORRE2
    { 6, T_OBLEA, T_ESCALON, T_LOSA, T_LAMPARA, NADA },   // E_FINAL
};
static const u8 ESQ1[][2] = {
    {8,0}, {8,8}, {8,32}, {8,33}, {8,72}, {8,73}, {8,96}, {8,120}, {20,32}, {20,33}, {24,44}, {24,56}, {28,32}, {28,33},
    {28,72}, {28,73}, {32,16}, {32,24}, {36,44}, {36,56}, {36,72}, {36,73}, {40,16}, {40,24}, {48,0}, {48,8}, {48,32}, {48,73},
    {48,92}, {48,96}, {48,100}, {48,108}, {48,120}, {56,33}, {56,36}, {56,44}, {56,72}, {56,108}, {56,120}, {60,36}, {60,44}, {64,36},
    {64,44}, {64,108}, {64,120}, {68,36}, {68,44}, {72,33}, {72,36}, {72,44}, {72,52}, {72,73}, {72,92}, {72,100}, {72,108}, {72,120},
    {76,32}, {76,33}, {88,32}, {88,33}, {88,88}, {88,104}, {96,0}, {96,8}, {96,32}, {96,33}, {96,52}, {104,108}, {108,60}, {108,84},
    {120,33}, {120,52}, {124,73}, {124,92}, {124,100}, {124,120}, {127,92}, {127,100}, {130,92}, {130,100}, {133,92}, {133,100}, {136,84}, {136,92},
    {136,100}, {136,108}, {152,84}, {152,108}, {160,96},
};
static const u8 CUA1[] = {
    0,60, E_MUELLE, 2,3,18,17, 0,   // 0 muelle0
    0,60, E_MUELLE, 3,9,13,27,24,18, 0,   // 1 muelle1
    0,60, E_MUELLE, 27,26,23,24, 0,   // 2 muelle2
    0,60, E_MUELLE, 26,2,17,23, 0,   // 3 muelle3
    12,60, E_CONT, 17,18,24,23, 0,   // 4 cont1
    0,60, E_MUELLE, 26,27,57,59,65,64, 0,   // 5 muelle2
    253,60, E_CANAL, 1,2,26,25, 0,   // 6 canal1
    253,60, E_CANAL, 25,26,64,63, 0,   // 7 canal2
    0,18, E_PORTON, 9,10,14,13, 0,   // 8 porton
    0,34, E_ALMACEN, 4,5,12,11, 0,   // 9 almacen0
    0,34, E_ALMACEN, 5,15,21,37,20,12, 0,   // 10 almacen1
    0,34, E_ALMACEN, 37,36,35,34,19,20, 0,   // 11 almacen2
    0,34, E_ALMACEN, 34,14,10,4,11,19, 0,   // 12 almacen3
    12,34, E_CONT2, 11,12,20,19, 0,   // 13 cont2
    3,34, E_ESC, 35,36,41,40, 0,   // 14 esc0
    6,34, E_ESC, 40,41,43,42, 0,   // 15 esc1
    9,34, E_ESC, 42,43,47,46, 0,   // 16 esc2
    12,34, E_ESC, 46,47,50,49, 0,   // 17 esc3
    12,34, E_ALTO, 48,49,50,51,67,66,60,58, 0,   // 18 alto
    19,30, E_VENTANA, 57,58,60,59, 0,   // 19 ventana
    12,34, E_CABINA, 66,67,69,72,71, 0,   // 20 cabina
    0,18, E_PUERTA_R, 15,16,22,21, 0,   // 21 puerta_r
    0,60, E_MUELLE, 6,7,30,29,28,22,16, 0,   // 22 patio1
    0,60, E_MUELLE, 7,8,33,32,31,30, 0,   // 23 patio3
    246,60, E_CANAL, 28,29,53,52, 0,   // 24 zanja1
    246,60, E_CANAL, 31,32,38,44,55,54, 0,   // 25 zanja2
    0,60, E_PUENTE, 29,30,31,54,53, 0,   // 26 puente
    246,-2, E_ABAJO, 29,30,31,54,53, 0,   // 27 abajo
    249,60, E_SUBE, 56,55,44,45, 0,   // 28 sube0
    252,60, E_SUBE, 45,44,38,39, 0,   // 29 sube1
    255,60, E_SUBE, 39,38,32,33, 0,   // 30 sube2
    0,60, E_MUELLE, 52,53,54,55,56,62,61, 0,   // 31 patio20
    0,60, E_MUELLE, 56,76,68,62, 0,   // 32 patio21
    0,60, E_MUELLE, 76,75,74,73,70,68, 0,   // 33 patio22
    0,60, E_MUELLE, 73,52,61,70, 0,   // 34 patio23
    24,60, E_SILO, 61,62,68,70, 0,   // 35 silo
    2,30, E_TORRE, 74,75,78,77, 0,   // 36 torre0
    4,30, E_TORRE, 77,78,80,79, 0,   // 37 torre1
    6,30, E_TORRE, 79,80,82,81, 0,   // 38 torre2
    8,30, E_TORRE, 81,82,85,84, 0,   // 39 torre3
    8,30, E_SALIDA, 83,84,85,86,88,89,87, 0,   // 40 salida
    0, 0, NINGUNO, 0};
static const u8 ADO1[][3] = {
    {40, 5, T_BOTON},
    {255, 0, 0}};
static const u8 COS1[][4] = {
    {JUGADOR, 16, 14, 42},
    {M_VIGIA, 72, 24, 128},
    {M_VIGIA, 16, 64, 212},
    {M_TENAZA, 48, 66, 156},
    {M_SOLDADORA, 84, 46, 128},
    {M_VIGIA, 112, 46, 128},
    {M_VIGIA, 16, 104, 212},
    {M_SOLDADORA, 40, 84, 176},
    {M_TENAZA, 98, 115, 128},
    {M_SOLDADORA, 80, 80, 128},
    {M_VIGIA, 118, 96, 128},
    {M_SOLDADORA, 144, 102, 128},
    {M_VIGIA, 148, 90, 128},
    {F_ROJO, 108, 54, 0},
    {TERMO, 90, 12, 0},
    {REMACHES, 80, 16, 0},
    {REMACHES, 46, 40, 0},
    {REMACHES, 115, 37, 0},
    {TERMO, 76, 48, 0},
    {CHALECO, 60, 104, 0},
    {REMACHES, 28, 116, 0},
    {REMACHES, 16, 80, 0},
    {REMACHES, 118, 114, 0},
    {TERMO, 118, 78, 0},
    {REMACHES, 30, 50, 0},
    {TANQUE, 52, 12, 0},
    {TANQUE, 50, 68, 0},
    {TANQUE, 52, 68, 0},
    {TANQUE, 44, 94, 0},
    {TANQUE, 80, 92, 0},
    {TANQUE, 120, 88, 0},
    {FAROL, 12, 28, 0},
    {FAROL, 92, 28, 0},
    {FAROL, 44, 116, 0},
    {FAROL, 76, 116, 0},
    {FAROL, 121, 103, 0},
    {MECHERO, 139, 88, 0},
    {MECHERO, 139, 104, 0},
    {0, 0, 0, 0}};
static const u8 ESQ2[][2] = {
    {0,52}, {0,68}, {7,52}, {7,58}, {7,62}, {7,68}, {8,48}, {8,58}, {8,62}, {8,72}, {32,48}, {32,56}, {32,64}, {32,72},
    {33,24}, {33,56}, {33,64}, {33,96}, {49,40}, {49,80}, {56,97}, {56,120}, {68,40}, {68,52}, {68,68}, {68,80}, {72,96}, {72,97},
    {80,96}, {80,97}, {84,40}, {84,52}, {84,68}, {84,80}, {88,97}, {88,106}, {88,112}, {88,120}, {96,97}, {96,106}, {96,112}, {96,120},
    {104,40}, {104,80}, {112,97}, {112,104}, {112,114}, {112,120}, {116,104}, {116,114}, {120,24}, {120,32}, {120,80}, {120,96}, {120,104}, {120,114},
    {124,104}, {124,114}, {128,97}, {128,104}, {128,114}, {128,136}, {132,80}, {132,96}, {144,32}, {144,48}, {144,56}, {144,80}, {145,40}, {145,48},
    {145,56}, {145,64}, {148,112}, {148,122}, {158,112}, {158,122}, {164,40}, {164,64}, {172,48}, {172,56}, {176,97}, {176,112}, {176,124}, {176,136},
    {184,112}, {184,124},
};
static const u8 CUA2[] = {
    0,20, E_INICIO, 7,8,9,10,14,13,12,11, 0,   // 0 inicio
    0,16, E_PORTON, 12,13,17,16, 0,   // 1 puerta1
    0,14, E_OCULTA, 4,5,9,8, 0,   // 2 oculta
    0,14, E_CABINA, 1,2,6,5,4,3, 0,   // 3 secreto
    0,40, E_ANDEN, 15,16,17,18,20,19, 0,   // 4 anden0
    0,40, E_ANDEN, 18,27,29,54,44,34,26,20, 0,   // 5 anden1
    0,40, E_ANDEN, 54,53,52,51,43,44, 0,   // 6 anden2
    0,40, E_ANDEN, 51,15,19,23,31,43, 0,   // 7 anden3
    253,40, E_COBRE, 19,20,26,25,24,23, 0,   // 8 cobre1
    253,40, E_COBRE, 31,32,33,34,44,43, 0,   // 9 cobre2
    253,40, E_COBRE, 25,26,34,33, 0,   // 10 cobre3
    4,40, E_LANCHA, 23,24,32,31, 0,   // 11 lancha
    4,40, E_ISLA, 24,25,33,32, 0,   // 12 isla
    20,40, E_MONTA, 53,54,64,63, 0,   // 13 monta
    20,40, E_ALTA, 52,53,63,68,67,66,65, 0,   // 14 alta
    20,36, E_PORTON, 66,67,71,70, 0,   // 15 puerta2
    20,40, E_CABINA, 69,70,71,72,78,80,79,77, 0,   // 16 mando
    0,18, E_PUERTA_A, 27,28,30,29, 0,   // 17 puerta_a
    0,40, E_ANDEN, 21,22,38,37,36,35,30,28, 0,   // 18 colada1
    253,40, E_COBRE, 35,36,40,39, 0,   // 19 canal1
    253,40, E_COBRE, 37,38,42,41, 0,   // 20 canal2
    0,40, E_ANDEN, 36,37,41,40, 0,   // 21 paso
    0,40, E_ANDEN, 39,40,41,42,48,47,46,45, 0,   // 22 colada2
    253,40, E_ANDEN, 46,47,50,49, 0,   // 23 baja0
    250,40, E_ANDEN, 49,50,56,55, 0,   // 24 baja1
    247,40, E_ANDEN, 55,56,58,57, 0,   // 25 baja2
    244,40, E_ANDEN, 57,58,61,60, 0,   // 26 baja3
    244,40, E_FOSA, 59,60,61,62,74,73, 0,   // 27 fosa0
    244,40, E_FOSA, 62,84,76,74, 0,   // 28 fosa1
    244,40, E_FOSA, 84,83,82,81,75,76, 0,   // 29 fosa2
    244,40, E_FOSA, 81,59,73,75, 0,   // 30 fosa3
    2,40, E_CRISOL, 73,74,76,75, 0,   // 31 crisol
    244,8, E_SALIDA, 82,83,86,85, 0,   // 32 salida
    0, 0, NINGUNO, 0};
static const u8 ADO2[][3] = {
    {32, 2, T_BOTON},
    {255, 0, 0}};
static const u8 COS2[][4] = {
    {JUGADOR, 14, 52, 0},
    {M_TENAZA, 48, 88, 192},
    {M_SOLDADORA, 80, 32, 128},
    {M_SOLDADORA, 112, 80, 128},
    {M_VIGIA, 76, 60, 128},
    {M_VIGIA, 96, 88, 128},
    {M_VIGIA, 136, 40, 128},
    {M_SOLDADORA, 132, 68, 128},
    {M_VIGIA, 160, 46, 128},
    {M_VIGIA, 156, 60, 128},
    {M_TENAZA, 64, 114, 212},
    {M_SOLDADORA, 104, 116, 128},
    {M_TENAZA, 136, 128, 128},
    {M_CAPATAZ, 168, 128, 142},
    {M_VIGIA, 164, 104, 128},
    {F_AZUL, 168, 52, 0},
    {REMACHES, 26, 68, 0},
    {REMACHES, 40, 28, 0},
    {TERMO, 116, 28, 0},
    {CHALECO, 76, 58, 0},
    {REMACHES, 72, 64, 0},
    {REMACHES, 124, 36, 0},
    {TERMO, 140, 76, 0},
    {REMACHES, 150, 60, 0},
    {TERMO, 4, 64, 0},
    {REMACHES, 4, 56, 0},
    {REMACHES, 60, 102, 0},
    {TERMO, 108, 100, 0},
    {REMACHES, 132, 100, 0},
    {REMACHES, 172, 100, 0},
    {TERMO, 132, 132, 0},
    {TANQUE, 36, 92, 0},
    {TANQUE, 115, 92, 0},
    {TANQUE, 140, 36, 0},
    {TANQUE, 84, 116, 0},
    {TANQUE, 162, 132, 0},
    {MECHERO, 46, 36, 0},
    {MECHERO, 107, 36, 0},
    {MECHERO, 46, 83, 0},
    {MECHERO, 107, 83, 0},
    {FAROL, 11, 68, 0},
    {MECHERO, 173, 108, 0},
    {MECHERO, 173, 127, 0},
    {0, 0, 0, 0}};
static const u8 ESQ3[][2] = {
    {28,40}, {28,88}, {44,40}, {44,52}, {44,88}, {50,40}, {50,52}, {50,88}, {64,40}, {64,76}, {64,88}, {70,40}, {70,76}, {70,88},
    {80,121}, {80,188}, {87,40}, {87,60}, {87,68}, {87,88}, {88,48}, {88,60}, {88,68}, {88,80}, {104,54}, {104,74}, {112,24}, {112,104},
    {116,59}, {116,69}, {116,144}, {116,164}, {118,40}, {118,88}, {120,4}, {120,23}, {120,105}, {120,109}, {120,113}, {120,117}, {120,121}, {122,188},
    {122,200}, {123,52}, {123,76}, {124,23}, {124,24}, {124,104}, {124,105}, {132,23}, {132,24}, {132,104}, {132,105}, {133,52}, {133,76}, {134,188},
    {134,200}, {136,4}, {136,23}, {136,105}, {136,109}, {136,113}, {136,117}, {136,121}, {138,40}, {138,88}, {140,59}, {140,69}, {140,144}, {140,164},
    {144,24}, {144,104}, {152,54}, {152,74}, {168,48}, {168,60}, {168,68}, {168,80}, {169,40}, {169,60}, {169,68}, {169,88}, {176,40}, {176,56},
    {176,72}, {176,88}, {176,121}, {176,188}, {196,40}, {196,56}, {196,72}, {196,88}, {212,40}, {212,88},
};
static const u8 CUA3[] = {
    0,18, E_ESCLUSA, 35,36,46,50,59,58, 0,   // 0 esclusa
    0,16, E_PORTON, 46,47,51,50, 0,   // 1 puerta1
    0,36, E_SALA, 33,65,71,51,47,27, 0,   // 2 sala0
    0,36, E_SALA, 65,73,75,71, 0,   // 3 sala1
    0,36, E_SALA, 73,74,78,77,76,75, 0,   // 4 sala2
    0,36, E_SALA, 74,66,72,78, 0,   // 5 sala3
    0,36, E_SALA, 66,34,28,48,52,72, 0,   // 6 sala4
    0,36, E_SALA, 34,26,24,28, 0,   // 7 sala5
    0,36, E_SALA, 26,25,21,22,23,24, 0,   // 8 sala6
    0,36, E_SALA, 25,33,27,21, 0,   // 9 sala7
    3,44, E_ALTO, 44,54,65,33, 0,   // 10 grada0
    3,44, E_ALTO, 54,67,73,65, 0,   // 11 grada1
    3,44, E_ALTO, 67,68,74,73, 0,   // 12 grada2
    3,44, E_ALTO, 68,55,66,74, 0,   // 13 grada3
    3,44, E_ALTO, 55,45,34,66, 0,   // 14 grada4
    3,44, E_ALTO, 45,30,26,34, 0,   // 15 grada5
    3,44, E_ALTO, 30,29,25,26, 0,   // 16 grada6
    3,44, E_ALTO, 29,44,33,25, 0,   // 17 grada7
    6,30, E_PLATO, 29,30,45,55,68,67,54,44, 0,   // 18 plato
    0,16, E_PORTON, 18,19,23,22, 0,   // 19 puerta_o
    0,26, E_PASILLOC, 12,13,14,20,19,18,17, 0,   // 20 pasilloC
    16,26, E_MUEBLE, 9,10,13,12, 0,   // 21 mueble2
    0,26, E_PASILLOC, 10,11,14,13, 0,   // 22 hueco2
    0,26, E_PASILLOC, 6,7,8,11,10,9, 0,   // 23 pasilloB
    16,26, E_MUEBLE, 4,5,8,7, 0,   // 24 mueble1
    0,26, E_PASILLOC, 3,4,7,6, 0,   // 25 hueco1
    0,26, E_PASILLOC, 1,2,5,4,3, 0,   // 26 pasilloA
    0,16, E_PORTON, 76,77,81,80, 0,   // 27 puerta_e
    0,36, E_ORILLA, 79,80,81,82,86,85,84,83, 0,   // 28 orilla
    253,36, E_TINA, 83,84,90,89, 0,   // 29 tina1
    253,36, E_TINA, 85,86,92,91, 0,   // 30 tina2
    12,36, E_LANCHA2, 84,85,91,90, 0,   // 31 lancha
    12,36, E_REPISA, 89,90,91,92,94,93, 0,   // 32 repisa
    0,18, E_PUERTA_Y, 48,49,53,52, 0,   // 33 puerta_y
    3,34, E_SUBE2, 38,61,60,53,49,37, 0,   // 34 sube0
    6,34, E_SUBE2, 39,62,61,38, 0,   // 35 sube1
    9,34, E_SUBE2, 40,63,62,39, 0,   // 36 sube2
    12,34, E_SUBE2, 41,64,63,40, 0,   // 37 sube3
    12,72, E_AZOTEA, 15,16,32,31, 0,   // 38 azotea0
    12,72, E_AZOTEA, 16,42,56,88,70,32, 0,   // 39 azotea1
    12,72, E_AZOTEA, 88,87,69,70, 0,   // 40 azotea2
    12,72, E_AZOTEA, 87,64,41,15,31,69, 0,   // 41 azotea3
    36,72, E_TORRE2, 31,32,70,69, 0,   // 42 torre
    12,30, E_FINAL, 42,43,57,56, 0,   // 43 final
    0, 0, NINGUNO, 0};
static const u8 ADO3[][3] = {
    {43, 1, T_BOTON},
    {255, 0, 0}};
static const u8 COS3[][4] = {
    {JUGADOR, 128, 8, 64},
    {M_VIGIA, 104, 36, 212},
    {M_VIGIA, 152, 36, 170},
    {M_SOLDADORA, 128, 68, 192},
    {M_SOLDADORA, 100, 88, 212},
    {M_TENAZA, 156, 88, 156},
    {M_TENAZA, 76, 46, 32},
    {M_VIGIA, 56, 44, 212},
    {M_SOLDADORA, 56, 80, 20},
    {M_TENAZA, 36, 48, 0},
    {M_VIGIA, 34, 68, 42},
    {M_VIGIA, 204, 48, 128},
    {M_VIGIA, 204, 80, 128},
    {M_SOLDADORA, 172, 44, 42},
    {M_CAPATAZ, 96, 176, 212},
    {M_CAPATAZ, 164, 168, 142},
    {M_SOLDADORA, 152, 132, 142},
    {M_TENAZA, 92, 132, 0},
    {M_VIGIA, 128, 180, 192},
    {F_AMARILLO, 36, 82, 0},
    {REMACHES, 132, 7, 0},
    {REMACHES, 123, 7, 0},
    {REMACHES, 96, 64, 0},
    {TERMO, 128, 98, 0},
    {REMACHES, 162, 72, 0},
    {REMACHES, 76, 84, 0},
    {TERMO, 58, 60, 0},
    {REMACHES, 32, 44, 0},
    {CHALECO, 208, 64, 0},
    {TERMO, 208, 56, 0},
    {REMACHES, 208, 72, 0},
    {REMACHES, 200, 84, 0},
    {REMACHES, 86, 126, 0},
    {REMACHES, 170, 126, 0},
    {TERMO, 86, 182, 0},
    {TERMO, 170, 182, 0},
    {REMACHES, 148, 182, 0},
    {TANQUE, 110, 98, 0},
    {TANQUE, 146, 98, 0},
    {TANQUE, 72, 64, 0},
    {TANQUE, 146, 152, 0},
    {TANQUE, 110, 156, 0},
    {TANQUE, 172, 84, 0},
    {FAROL, 84, 152, 0},
    {FAROL, 172, 152, 0},
    {FAROL, 118, 184, 0},
    {FAROL, 138, 184, 0},
    {FAROL, 114, 36, 0},
    {FAROL, 142, 36, 0},
    {0, 0, 0, 0}};

// ---- La cámara y el tamaño de la imagen. La vista son los primeros VISTA renglones; abajo va la barra de estado
static s32 ancho = 640, vista = 312, escala = 2, horizonte, pag;
static float camx, camy, ojo, dirx = 0, diry = 1, foco = 320, centro = 320;
static u32 cuadro, aumento = 2;                             // aumento: de cuánto son los puntos del cielo, del arma y de la barra
static float atan2f(float y, float x);
static s32 brillo;                                          // Lo que alumbra un disparo
static u32 cuartos;

static u32 nvis, ndib, ncol;

#define K64 F(4194304.0)                                    // 64 puntos por unidad, en 16.16

// La luz con la distancia, en cuartos de nivel; la trama de puntos disimula los escalones
#define CAIDA F(1.1)
static inline __attribute__((always_inline)) u32 nivel(s32 base, float z, u32 trama) {
    s32 n = (base - (s32)(z * CAIDA) + (s32)trama) >> 2;
    if (n < 0) n = 0;
    if (n > 7) n = 7;
    return (u32)n << 19;
}
// Los registros de la GPU desde una sola base: así cada escritura es una instrucción
static inline __attribute__((always_inline)) volatile u32 *gpu(void) { volatile u32 *g = (volatile u32 *)0x20001000; asm ("" : "+r" (g)); return g; }
enum { DESTINO = 1, TAMANO = 3, U = 8, V, DU, DV, DL, TRAMO, L, DLY, XI, DXI, XD, DXD, DUY, DVY, ORDEN = 26 };

static dibujo *anotar(u32 tex, const s16 *a, const s16 *b, s32 x1, s32 x2, float ref, u32 luz) {
    dibujo *d = &dib[ndib];
    if (ndib < DIBUJOS_MAX - 1) { ndib++; d->sig = lista[tex]; lista[tex] = d; }   // Si ya no caben, el último lugar se usa sin enlazarlo: no se pinta
    d->a = a; d->b = b; d->x1 = x1; d->x2 = x2; d->ref = ref; d->luz = luz; d->plano = 1;
    return d;
}

static void abrir(u32 s, columna *w, s32 x1, s32 x2) {
    if (nvis < VISITAS) vis[nvis++] = (visita){ w, x1, x2, s };
}

// Un cuarto, visto por una ventana: sus paredes parten cada columna en techo, pared y piso, y por cada hueco se ve otro
RAPIDO static void visitar(const visita *v) {
    sector *s = &sec[v->sec];
    s->visto = 1;
    float px[8], pz[8];
    for (u32 k = 0; k < s->n; k++) {
        float dx = s->a[k].x - camx, dy = s->a[k].y - camy;
        px[k] = dx * diry - dy * dirx; pz[k] = dx * dirx + dy * diry;
    }
    const float ft = (ojo - s->techo) * foco, fp = (ojo - s->piso) * foco, medio = (float)horizonte + F(0.5);
    for (u32 k = 0; k < s->n; k++) {
        const arista *a = &s->a[k];
        u32 j = k + 1 < s->n ? k + 1 : 0;
        float xa = px[k], za = pz[k], xb = px[j], zb = pz[j], ua = 0, ub = a->largo;
        const float Z0 = F(0.0005);
        if (za < Z0) {
            if (zb < Z0) continue;
            float q = (Z0 - za) / (zb - za);
            xa += q * (xb - xa); ua = q * ub; za = Z0;
        } else if (zb < Z0) {
            float q = (Z0 - za) / (zb - za);
            xb = xa + q * (xb - xa); ub *= q; zb = Z0;
        }
        float ia = F(1.0) / za, ib = F(1.0) / zb, sa = centro + foco * xa * ia, sb = centro + foco * xb * ib;
        if (sb <= sa) continue;                             // De espaldas
        s32 x1 = (s32)(sa + F(0.5)), x2 = (s32)(sb + F(0.5));
        if (x1 < v->x1) x1 = v->x1;
        if (x2 > v->x2) x2 = v->x2;
        if (x2 <= x1) continue;
        float inv = F(1.0) / (sb - sa), diz = (ib - ia) * inv, dx = (float)x1 + F(0.5) - sa, iz = ia + dx * diz;
        float duz = (ub * ib - ua * ia) * inv, uz = ua * ia + dx * duz;
        columna *w = v->w + x1;
        {
            float yt = medio + ft * iz, dt = ft * diz, yp = medio + fp * iz, dp = fp * diz;
            for (columna *c = w, *fin = v->w + x2; c < fin; c++, yt += dt, yp += dp) {
                s32 y = (s32)yt, z = (s32)yp, r = c->arriba, b = c->abajo;
                y = y < r ? r : y > b ? b : y;
                z = z < y ? y : z > b ? b : z;
                c->techo = y; c->piso = z;
            }
        }
        const s16 *desde = &w->techo;
        u32 luz = s->luz + (a->ny > F(0.9) || a->ny < -F(0.9)) - (a->nx > F(0.9) || a->nx < -F(0.9));   // Según a dónde mira, para que se noten las esquinas
        float peg = s->piso;
        u32 tex = a->tex;
        for (u32 m = 0; m < 2 && a->v[m] != 255; m++) {      // Lo que hay del otro lado, de arriba a abajo
            const sector *o = &sec[a->v[m]];
            if (ncol + (u32)(x2 - x1) > COLUMNAS) break;
            columna *h = &monton[ncol];
            ncol += x2 - x1;
            float f1 = (ojo - o->techo) * foco, f2 = (ojo - o->piso) * foco;
            float yt = medio + f1 * iz, dt = f1 * diz, yp = medio + f2 * iz, dp = f2 * diz;
            const s16 *r = desde;
            s32 n1 = x2, n2 = x1;
            columna *q = h;
            for (s32 x = x1; x < x2; x++, r += 4, q++, yt += dt, yp += dp) {
                s32 y = (s32)yt, z = (s32)yp, lim = w[x - x1].piso;
                y = y < *r ? *r : y > lim ? lim : y;
                z = z < y ? y : z > lim ? lim : z;
                q->arriba = q->techo = y; q->abajo = q->piso = z;
                if (z > y) { if (x < n1) n1 = x; n2 = x + 1; }
            }
            if (n2 > n1) abrir(a->v[m], h - x1, n1, n2);
            if (m || (o->techo < s->techo && (s->e->techo != T_CIELO || o->e->techo != T_CIELO))) {   // El tramo de arriba. Entre dos cielos no hay nada
                dibujo *d = anotar(m ? sec[a->v[0]].e->borde : o->e->tipo == PUERTA ? o->e->borde : tex, desde, &h->arriba, x1, x2, o->techo, luz);
                d->plano = 0; d->iz = iz; d->diz = diz; d->uz = uz; d->duz = duz;
            }
            desde = &h->abajo; tex = o->e->borde; peg = o->piso;
        }
        if (peg <= s->piso && a->v[0] != 255) continue;     // Ningún escalón
        dibujo *d = anotar(tex, desde, &w->piso, x1, x2, peg, luz);
        d->plano = 0; d->iz = iz; d->diz = diz; d->uz = uz; d->duz = duz;
    }
    anotar(s->e->piso, &v->w[v->x1].piso, &v->w[v->x1].abajo, v->x1, v->x2, s->piso, s->luz);
    anotar(s->e->techo, &v->w[v->x1].arriba, &v->w[v->x1].techo, v->x1, v->x2, s->techo, s->luz);
}

// Una pared, columna por columna: cada una está toda a la misma distancia, y la textura no se dobla
RAPIDO static void pared(const dibujo *d) {
    volatile u32 *g = gpu();
    float iz = d->iz, uz = d->uz, diz = d->diz, duz = d->duz, ref = (d->ref - ojo) * K64, paso = K64 / foco, alto = F(0.5) - (float)horizonte;
    const s16 *a = d->a, *b = d->b;
    u32 destino = GPU_LUGAR(pag, 0, 0);
    s32 luz = d->luz * 4 + brillo;
    g[DU] = 0;
    for (s32 x = d->x1, fin = d->x2; x < fin; x++, a += 4, b += 4, iz += diz, uz += duz) {
        s32 y = *a, n = *b - y;
        if (n <= 0) continue;
        float z = F(1.0) / iz, dv = z * paso;
        g[DESTINO] = destino + y * 2048 + x;
        g[TAMANO] = n;
        g[U] = (s32)(uz * z * K64);
        g[V] = (s32)(ref + ((float)y + alto) * dv);
        g[DV] = (s32)dv;
        g[TRAMO] = GPU_TEXTURA(0, 64) | GPU_ABAJO | nivel(luz, z, (x & 1) << 1);
    }
}

// Un piso o un techo, renglón por renglón: igual, cada uno está a una sola distancia
static float au, bu, av, bv, cu, cv;
typedef struct { float alto; s32 luz; u32 destino; } nivelado;
RAPIDO static void renglon(const nivelado *p, s32 y, s32 x2) {
    volatile u32 *g = gpu();
    s32 x1 = empieza[y], d = y - horizonte;
    d ^= d >> 31;                                           // Arriba del horizonte, -1 - d
    float z = p->alto * cerca[d], x = (float)x1, bu1 = bu, bv1 = bv;
    g[DESTINO] = p->destino + y * 2048 + x1;
    g[TAMANO] = x2 - x1;
    g[U] = (s32)(cu + z * (au + bu1 * x));
    g[V] = (s32)(cv + z * (av + bv1 * x));
    g[DU] = (s32)(z * bu1);
    g[DV] = (s32)(z * bv1);
    g[TRAMO] = GPU_TEXTURA(0, 64) | nivel(p->luz, z, (y & 1) << 1);
}
RAPIDO static void plano(const dibujo *d) {
    const s16 *a = d->a, *b = d->b;
    float h = d->ref - ojo;
    nivelado p = { h < 0 ? -h : h, d->luz * 4 + brillo, GPU_LUGAR(pag, 0, 0) };
    s32 t1 = 0, b1 = 0;
    for (s32 x = d->x1, fin = d->x2; x <= fin; x++, a += 4, b += 4) {
        s32 t2 = *a, b2 = *b;
        if (x == fin || b2 <= t2) t2 = b2 = 0;
        if (t1 == t2 && b1 == b2) continue;
        s32 t = t2, q = b2;
        while (t1 < t2 && t1 < b1) renglon(&p, t1++, x);
        while (b1 > b2 && b1 > t1) renglon(&p, --b1, x);
        while (t2 < t1 && t2 < b2) empieza[t2++] = x;
        while (b2 > b1 && b2 > t2) empieza[--b2] = x;
        t1 = t; b1 = q;
    }
}

static void escena(u32 donde) {
    ndib = nvis = 0; ncol = ancho;
    for (u32 k = 0; k <= T_CIELO; k++) lista[k] = 0;
    for (s32 x = 0; x < ancho; x++) monton[x] = (columna){ 0, vista, 0, vista };
    abrir(donde, monton, 0, ancho);
    for (u32 k = 0; k < nvis; k++) visitar(&vis[k]);
    // El cielo, de fondo
    GPU_DL = 0;
    if (lista[T_CIELO]) {
        s32 y = 0, p = ancho, q = 0, k = (s32)aumento;      // Solo el rectángulo en el que asoma
        for (dibujo *d = lista[T_CIELO]; d; d = d->sig) for (s32 x = d->x1; x < d->x2; x++) {
            const s16 *b = &d->b[(x - d->x1) * 4];
            if (*b <= d->a[(x - d->x1) * 4]) continue;
            if (*b > y) y = *b;
            if (x < p) p = x;
            if (x > q) q = x;
        }
        s32 g = (s32)((atan2f(dirx, diry) + F(6.2831853)) * (1280 / F(6.2831853))) % 1280;
        if (y > horizonte) y = horizonte;
        p /= k;
        if (y > 0) gpu_copiar(GPU_LUGAR(P_CIELO, g + p, 160 - horizonte / k), GPU_LUGAR(pag, p * k, 0), q / k + 1 - p, (y + k - 1) / k, GPU_ESCALA(k));
    }
    au = (dirx - diry * (centro - F(0.5)) / foco) * K64; bu = diry / foco * K64;
    av = (diry + dirx * (centro - F(0.5)) / foco) * K64; bv = -dirx / foco * K64;
    for (u32 k = 0; k < T_CIELO; k++) if (lista[k]) {        // Por textura: así se carga cada una una sola vez
        gpu_cargar(GPU_LUGAR(P_TEX, k * 64, 0), 0, 64, 64);
        cu = camx * K64; cv = camy * K64;
        if (k == T_REFRI || k == T_COBRE) { cu += (float)(cuadro & 1023) * F(4096.0); cv += (float)(cuadro & 1023) * F(2048.0); }
        for (dibujo *d = lista[k]; d; d = d->sig) if (d->plano) { plano(d); } else { pared(d); }
    }
}

// ---- Las cosas: el jugador (la 0), los monstruos, lo que se recoge y lo que vuela
enum { DUERME, SIGUE, ATACA, DUELE, MUERE };
static const struct { u8 radio, alto, vida, figura, tam; } TIPO[TIPOS] = {   // Medidas en puntos de textura: 64 son una unidad
    [JUGADOR] = { 16, 56, 100, 0, 64 }, [M_VIGIA] = { 18, 56, 20, 0, 64 }, [M_SOLDADORA] = { 18, 56, 60, 34, 66 }, [M_TENAZA] = { 24, 52, 120, 68, 74 }, [M_CAPATAZ] = { 24, 84, 250, 102, 96 },
    [TANQUE] = { 12, 34, 20, O_TANQUE, 64 }, [FAROL] = { 8, 56, 0, O_FAROL, 64 }, [MECHERO] = { 8, 56, 0, O_MECHERO, 64 }, [TERMO] = { 16, 16, 0, O_TERMO, 48 },
    [REMACHES] = { 16, 16, 0, O_REMACHES, 44 }, [CHALECO] = { 16, 16, 0, O_CHALECO, 60 }, [F_ROJO] = { 16, 16, 0, O_ROJO, 56 }, [F_AZUL] = { 16, 16, 0, O_AZUL, 56 }, [F_AMARILLO] = { 16, 16, 0, O_AMARILLO, 56 },
    [BOLA] = { 6, 8, 0, O_FUEGO, 40 }, [BOLAV] = { 6, 8, 0, O_VERDE, 44 }, [ESTALLIDO] = { 0, 0, 0, O_ESTALLA, 128 }, [HUMO] = { 0, 0, 0, O_HUMO, 24 }, [CHISPA] = { 0, 0, 0, O_CHISPA, 32 } };
#define yo (&cosas[0])
#define ES_MONSTRUO(t) ((t) >= M_VIGIA && (t) <= M_CAPATAZ)
static u32 vivos, muertos, municion, fusibles, blindaje, ganado, tic;
static s32 golpe, premio, reloj_arma;                       // Lo que le queda al destello rojo y al dorado, y a la escopeta para volver a disparar
static u8 pintar;                                            // Cuántas veces falta pintar la barra: una por imagen

static float raiz(float x) { return __builtin_sqrtf(x); }
static float atan2f(float y, float x) {                     // Error menor de 0.005
    float a = __builtin_fabsf(y), b = __builtin_fabsf(x), m = a < b ? a : b, n = a < b ? b : a, q = n > 0 ? m / n : 0, r = q * (F(1.0584) - F(0.273) * q);
    if (a > b) r = F(1.5707963) - r;
    if (x < 0) r = F(3.1415927) - r;
    return y < 0 ? -r : r;
}
static float al_azar(float a) { return ((float)(azar() & 1023) - F(511.5)) * a * (F(1.0) / F(512.0)); }   // De -a a a

static cosa *nueva(u32 tipo, float x, float y, float z, u32 s) {
    cosa *c = &cosas[1];
    while (c->tipo && c < &cosas[COSAS - 1]) c++;
    *c = (cosa){ x, y, z, 0, 0, 0, 0, TIPO[tipo].vida, 0, tipo, s, s, DUERME };
    return c;
}

// ---- Moverse. Un círculo contra las paredes de su cuarto y las de los cuartos que alcanza a tocar
static float soporte;                                       // El piso más alto que toca
static const arista *choco;
static s32 cabe(const sector *o, float z, float alto) { return o->piso <= z + F(0.4) && o->techo - (z > o->piso ? z : o->piso) >= alto; }
static void empujar(cosa *c, u32 s, u32 desde, float r, float alto) {
    const sector *q = &sec[s];
    for (u32 k = 0; k < q->n; k++) {
        const arista *a = &q->a[k];
        float dx = c->x - a->x, dy = c->y - a->y, u = dy * a->nx - dx * a->ny, d;
        if (dx * a->nx + dy * a->ny >= r) continue;
        s32 dentro = u > 0 && u < a->largo;
        u = u < 0 ? 0 : u > a->largo ? a->largo : u;
        dx += u * a->ny; dy -= u * a->nx;                   // Del punto más cercano de la pared a la cosa
        d = dx * dx + dy * dy;
        if (d >= r * r) continue;
        u32 pasa = 0;
        for (u32 m = 0; m < 2 && a->v[m] != 255; m++) if (a->v[m] == desde) pasa = 1; else if (cabe(&sec[a->v[m]], c->z, alto)) {
            pasa = 1; c->sec2 = a->v[m];
            if (sec[a->v[m]].piso > soporte) soporte = sec[a->v[m]].piso;
            if (desde == 255) empujar(c, a->v[m], s, r, alto);
        }
        if (pasa) continue;
        choco = a;
        if (dentro && desde == 255) { d = r - (dx * a->nx + dy * a->ny); c->x += a->nx * d; c->y += a->ny * d; }
        else { d = raiz(d) + F(0.0001); c->x += dx * (r / d - F(1.0)); c->y += dy * (r / d - F(1.0)); }
    }
}
static u32 mover(cosa *c) {
    float r = TIPO[c->tipo].radio * F(0.015625), alto = TIPO[c->tipo].alto * F(0.015625);
    c->x += c->vx; c->y += c->vy;
    choco = 0; c->sec2 = c->sec; soporte = sec[c->sec].piso;
    for (u32 i = 0; i < 2; i++) empujar(c, c->sec, 255, r, alto);
    for (u32 i = 0; i < 4; i++) {                           // ¿Ya pasó a otro cuarto?
        const sector *q = &sec[c->sec];
        u32 k = 0;
        for (; k < q->n; k++) {
            const arista *a = &q->a[k];
            float x = c->x - a->x, y = c->y - a->y, u = y * a->nx - x * a->ny;
            if (x * a->nx + y * a->ny >= 0 || u < -F(0.05) || u > a->largo + F(0.05)) continue;
            u32 m = a->v[1] != 255 && !cabe(&sec[a->v[0]], c->z, alto) ? a->v[1] : a->v[0];
            if (m == 255) continue;
            if (c->sec2 == m) c->sec2 = c->sec;
            c->sec = m; break;
        }
        if (k == q->n) break;
    }
    return choco != 0;
}

// ---- Un rayo por los cuartos: hasta dónde llega, como fracción de (dx, dy, dz)
static const arista *rayo_en;
static u32 rayo_sec;
static float rayo(const cosa *c, float z, float dx, float dy, float dz) {
    u32 s = c->sec;
    for (u32 n = 0; n < 48; n++) {
        const sector *q = &sec[s];
        float t = F(1e9);
        rayo_en = 0; rayo_sec = s;
        for (u32 k = 0; k < q->n; k++) {
            const arista *a = &q->a[k];
            float v = dx * a->nx + dy * a->ny, x = a->x - c->x, y = a->y - c->y;
            if (v > -F(1e-6)) continue;
            float w = (x * a->nx + y * a->ny) / v, u = (w * dy - y) * a->nx - (w * dx - x) * a->ny;
            if (w < t - F(1e-4) || (w < t + F(1e-4) && u >= 0 && u <= a->largo)) { t = w; rayo_en = a; }   // Puede haber varias sobre la misma recta
        }
        float h = z + dz * t;
        if (h <= q->piso) { rayo_en = 0; return (q->piso - z) / dz; }
        if (h >= q->techo) { rayo_en = 0; return (q->techo - z) / dz; }
        if (t >= F(1.0) || !rayo_en) return F(1.0);
        u32 v = 255;
        for (u32 m = 0; m < 2 && rayo_en->v[m] != 255; m++) if (h > sec[rayo_en->v[m]].piso && h < sec[rayo_en->v[m]].techo) v = rayo_en->v[m];
        if (v == 255) return t;
        s = v;
    }
    return 0;
}
#define MEDIO(c) ((c)->z + TIPO[(c)->tipo].alto * F(0.0117))  // A tres cuartos de su altura
static s32 ve(const cosa *a, const cosa *b) { float z = MEDIO(a); return rayo(a, z, b->x - a->x, b->y - a->y, MEDIO(b) - z) >= F(1.0); }

// ---- Golpes
static void lastimar(cosa *c, s32 n);
// Lo que se oye. Voces: 0, el bajo; 1, la melodía; de la 4 a la 7, los efectos
static void estallar(cosa *c) {
    sonar(5, ONDA_RUIDO, 68, 250, 900, -26);
    c->tipo = ESTALLIDO; c->reloj = 0; c->z += F(0.1); c->estado = 0;
    for (cosa *o = cosas; o < &cosas[COSAS]; o++) if (o->tipo && o->tipo <= TANQUE) {
        float dx = o->x - c->x, dy = o->y - c->y, d = dx * dx + dy * dy;
        if (d < F(4.0) && ve(c, o)) lastimar(o, 80 - (s32)(d * F(18.0)));
    }
}
static void lastimar(cosa *c, s32 n) {
    if (c->vida <= 0) return;
    if (c == yo) {
        u32 a = (u32)n / 2 < blindaje ? (u32)n / 2 : blindaje;
        blindaje -= a; n -= a; golpe += n * 4 + 30; pintar = 2;
    }
    c->vida -= n;
    sonar(7, c == yo ? ONDA_CUADRADA : ONDA_SIERRA, 62 - c->tipo * 3, 100, c->vida > 0 ? 160 : 600, -12);
    if (c->tipo == TANQUE) { if (c->vida <= 0) estallar(c); return; }
    if (c->vida <= 0) { c->vida = 0; c->estado = MUERE; c->reloj = 0; if (c != yo) { muertos++; pintar = 2; } }
    else if (c != yo && (c->estado == DUERME || (azar() & 255) < 170 - TIPO[c->tipo].vida / 2u)) { c->estado = DUELE; c->reloj = 14; }
}
static void bala(const cosa *de, float ang, s32 n, float alcance) {
    float dx = coseno(ang), dy = seno(ang), lejos = alcance;
    sonar(4, ONDA_RUIDO, 74 + n, 200, 260, -30);
    cosa *b = 0;
    for (cosa *o = cosas; o < &cosas[COSAS]; o++) if (o != de && o->tipo && o->tipo <= TANQUE && o->vida > 0) {
        float x = o->x - de->x, y = o->y - de->y, l = x * dx + y * dy, w = x * dy - y * dx, r = TIPO[o->tipo].radio * F(0.018);
        if (l > 0 && l < lejos && w < r && w > -r && ve(de, o)) { lejos = l; b = o; }
    }
    if (b) {
        lastimar(b, n);
        if (b->tipo <= M_CAPATAZ && b != yo) nueva(CHISPA, b->x - dx * F(0.3), b->y - dy * F(0.3), MEDIO(b) + al_azar(F(0.15)) - F(0.25), b->sec);
    } else {
        float z = MEDIO(de), dz = de == yo ? (float)(horizonte - vista / 2) / foco * alcance : 0, l = rayo(de, z, dx * alcance, dy * alcance, dz) - F(0.1) / alcance;
        if (l < F(0.99) && l > 0) nueva(HUMO, de->x + dx * alcance * l, de->y + dy * alcance * l, z + dz * l - F(0.15), rayo_sec);
    }
}
static void lanzar(const cosa *c, u32 tipo) {
    float dx = yo->x - c->x, dy = yo->y - c->y, d = raiz(dx * dx + dy * dy) + F(0.01), v = F(0.11) / d;
    cosa *b = nueva(tipo, c->x + dx / d * F(0.35), c->y + dy / d * F(0.35), MEDIO(c) - F(0.2), c->sec);
    sonar(6, ONDA_SENO, 76, 90, 400, -20);
    b->vx = dx * v; b->vy = dy * v; b->vz = (yo->z + F(0.3) - b->z) * v;
}

// ---- Letreros, en la terminal de HDMI1: letras de 16 x 32
static s32 reloj_letrero;
static void letrero(u32 fila_, const char *s) {
    pantalla_cursor(fila_, 1);
    for (u32 k = 0; k < 78; k++) pantalla_car(*s ? *s++ : ' ');
}
static void decir(const char *s) { letrero(0, s); reloj_letrero = 180; }

// ---- Puertas, elevadores y luces
static const char *const FALTA[3] = { "Falta el fusible rojo", "Falta el fusible azul", "Falta el fusible amarillo" };
static void abrir_puerta(u32 s) {
    u32 k = sec[s].e->borde - T_ROJA;
    if (k < 3 && !(fusibles >> k & 1)) { decir(FALTA[k]); return; }
    if (!sec[s].estado) sonar(6, ONDA_SIERRA, 36, 60, 800, 9);
    if (sec[s].estado != 2) sec[s].estado = 1;
}
static void mecanismos(void) {
    for (u32 i = 0; i < cuartos; i++) {
        sector *s = &sec[i];
        if (s->e->tipo == PARPADEA) s->luz = s->e->luz - ((tic >> 2) * 7 % 13 < 3 ? 3 : 0);
        if (s->e->tipo == ELEVADOR) {
            s32 f = (s32)(tic + i * 37) & 511;              // Abajo, sube, arriba, baja
            f = f < 128 ? 0 : f < 256 ? f - 128 : f < 384 ? 128 : 512 - f;
            s->piso = s->bajo + (s->alto - s->bajo) * (float)f * F(0.0078125);
        }
        if (s->e->tipo != PUERTA || !s->estado) continue;
        if (s->estado == 1) { s->techo += F(0.04); if (s->techo >= s->alto) { s->estado = 2; s->reloj = 200; } }
        else if (s->estado == 2) { if (!--s->reloj) s->estado = 3; }
        else {
            for (cosa *c = cosas; c < &cosas[COSAS]; c++) if (c->tipo && c->tipo <= TANQUE && c->vida > 0 && (c->sec == i || c->sec2 == i)) s->estado = 1;
            s->techo -= F(0.03);
            if (s->techo <= s->piso) { s->techo = s->piso; s->estado = 0; }
        }
    }
}

// ---- Los monstruos: duermen hasta que te ven o te oyen, te siguen, se detienen a atacar y les duele
static void pensar(cosa *c) {
    static const u8 PASO[4] = { 22, 24, 52, 28 }, SUERTE[4] = { 100, 120, 255, 150 };
    u32 m = c->tipo - M_VIGIA;
    float dx = yo->x - c->x, dy = yo->y - c->y, d = raiz(dx * dx + dy * dy), gira = atan2f(dy, dx);
    c->reloj--;
    if (c->estado == MUERE) { if (c->reloj < -120) c->reloj = -120; return; }
    if (c->estado == DUERME) {
        if (((tic ^ (u32)c >> 3) & 15) == 0 && d < F(16.0) && yo->vida > 0 && (d < F(3.0) || dx * coseno(c->ang) + dy * seno(c->ang) > 0) && ve(c, yo)) { c->estado = SIGUE; c->reloj = 0; }
        return;
    }
    if (c->estado == SIGUE) {
        float v = PASO[m] * F(0.001);
        c->vx = coseno(c->ang) * v; c->vy = seno(c->ang) * v;
        if (d > TIPO[c->tipo].radio * F(0.016) + F(0.3) && mover(c)) {
            if (choco->v[0] != 255 && sec[choco->v[0]].e->tipo == PUERTA && sec[choco->v[0]].e->borde < T_ROJA) abrir_puerta(choco->v[0]);
            c->ang = gira + (azar() & 1 ? F(1.0) : -F(1.0)) * (F(0.8) + (float)(azar() & 7) * F(0.2)); c->reloj = 24;
        }
        if (c->reloj <= 0) {
            c->ang = gira + al_azar(F(0.5)); c->reloj = 12 + (azar() & 31);
            if (yo->vida > 0 && (azar() & 255) < SUERTE[m] && (m == 2 ? d < F(1.1) : d < F(14.0)) && ve(c, yo)) { c->estado = ATACA; c->reloj = 34; c->ang = gira; }
        }
        if (m == 2 && d < F(0.95) && yo->vida > 0) { c->estado = ATACA; c->reloj = 24; }
    } else if (c->estado == ATACA && c->reloj == 12 && yo->vida > 0) {
        c->ang = gira;
        if (d < F(1.1) && m) { if (__builtin_fabsf(yo->z - c->z) < F(1.0)) lastimar(yo, m == 1 ? 9 : 14); }
        else if (m == 0) { bala(c, gira + al_azar(F(0.09)), 6, F(20.0)); }
        else if (m != 2) lanzar(c, m == 1 ? BOLA : BOLAV);
    } else if (c->reloj <= 0) { c->estado = SIGUE; c->reloj = 0; }
}

static void caer(cosa *c) {
    if (c->z > soporte) { c->vz -= F(0.0045); c->z += c->vz; }
    if (c->z <= soporte) { c->z = soporte; c->vz = 0; }
}

static void vivir(void) {                                   // Todo lo que se mueve, menos el jugador
    for (cosa *c = &cosas[1]; c < &cosas[COSAS]; c++) {
        u32 t0 = c->tipo;
        if (ES_MONSTRUO(t0)) {
            soporte = sec[c->sec].piso; pensar(c);
            if (c->z != soporte) caer(c);
        } else if (t0 == BOLA || t0 == BOLAV) {
            float dx = c->x - yo->x, dy = c->y - yo->y;
            c->z += c->vz;
            u32 fin_ = mover(c) || c->z < soporte - F(0.1) || c->z > sec[c->sec].techo - F(0.2) || ++c->reloj > 400;
            if (dx * dx + dy * dy < F(0.13) && c->z > yo->z - F(0.4) && c->z < yo->z + F(0.8) && yo->vida > 0) { lastimar(yo, t0 == BOLA ? 8 : 16); fin_ = 1; }
            if (fin_) { c->tipo = HUMO; c->reloj = 0; }
        } else if (t0 >= ESTALLIDO) { c->reloj++; if (t0 != ESTALLIDO) c->z += t0 == HUMO ? F(0.004) : -F(0.006); if (c->reloj >= (t0 == ESTALLIDO ? 24 : 16)) c->tipo = VACIA; }
    }
}

// ---- Dibujar las cosas: cada una es una figura que siempre mira de frente, recortada a las ventanas por las que se ve su cuarto
#define FIGURA(n) GPU_LUGAR(P_FIGURAS, ((n) & 31) * 64, ((n) >> 5) * 64)      // Dónde está guardada
static u32 cargada;
RAPIDO static void tira(volatile u32 *g, s32 x, s32 x2, s32 y, s32 y2, s32 u, s32 v, s32 du, s32 dv, s32 luz) {   // Las columnas x a x2, con los mismos renglones
    u32 op = GPU_TEXTURA(16, 64) | GPU_TRANSPARENTE(0);
    g[V] = v; g[DV] = 0; g[DUY] = 0; g[DVY] = dv;
    if (x2 - x >= 5) {
        g[U] = u; g[DU] = du; g[L] = luz << 14; g[XI] = 0; g[XD] = (x2 - x) << 16;
        g[DESTINO] = GPU_LUGAR(pag, x, y); g[TAMANO] = (y2 - y) << 16; g[ORDEN] = op;
    } else {
        luz = luz < 0 ? 0 : luz > 31 ? 31 : luz;
        g[DU] = 0; g[DV] = dv; g[TAMANO] = y2 - y;
        for (; x < x2; x++, u += du) { g[U] = u; g[DESTINO] = GPU_LUGAR(pag, x, y); g[TRAMO] = op | GPU_ABAJO | (u32)(luz >> 2) << 19; }
    }
}
static void figura(const visita *v, u32 n, s32 espejo, float x, float z, float pies, float tam, s32 luz) {
    float w = tam * foco / z, a = centro + x * foco / z - w * F(0.5), b = (float)horizonte - (pies - tam * F(0.03125) - ojo) * foco / z - w;
    s32 x1 = (s32)(a + F(0.5)), x2 = (s32)(a + w + F(0.5)), y1 = (s32)(b + F(0.5)), y2 = (s32)(b + w + F(0.5)), dt = (s32)(K64 / w), u0, dv = dt;
    if (a < 0) x1 = 0;
    if (b < 0) y1 = 0;
    if (x1 < v->x1) x1 = v->x1;
    if (x2 > v->x2) x2 = v->x2;
    if (x2 <= x1 || y2 <= y1) return;
    if (cargada != n) { gpu_cargar(FIGURA(n), 4096, 64, 64); cargada = n; }
    volatile u32 *g = gpu();
    g[DL] = 0; g[DLY] = 0; g[DXI] = 0; g[DXD] = 0;
    u0 = (s32)(((float)x1 + F(0.5) - a) * (K64 / w));
    if (espejo) { u0 = (64 << 16) - 1 - u0; dt = -dt; }
    s32 t = 0, q = 0, p = x1;
    for (s32 k = x1; k <= x2; k++) {
        s32 r = 0, e = 0;
        if (k < x2) { r = v->w[k].arriba; e = v->w[k].abajo; if (r < y1) r = y1; if (e > y2) e = y2; }
        if (r == t && e == q) continue;
        if (q > t) tira(g, p, k, t, q, u0 + (p - x1) * dt, (s32)(((float)t + F(0.5) - b) * (K64 / w)), dt, dv, luz);
        t = r; q = e; p = k;
    }
}
static void dibujar_cosas(void) {
    u32 n = 0;
    for (const cosa *c = &cosas[1]; c < &cosas[COSAS]; c++) if (c->tipo) {
        float dx = c->x - camx, dy = c->y - camy, z = dx * dirx + dy * diry, x = dx * diry - dy * dirx;
        if (z < F(0.25) || z > F(26.0) || x > z * F(1.1) + F(1.0) || -x > z * F(1.1) + F(1.0)) continue;
        u32 k = n++;
        for (; k && enfrente[k - 1].z < z; k--) enfrente[k] = enfrente[k - 1];   // De la más lejana a la más cercana
        enfrente[k].x = x; enfrente[k].z = z; enfrente[k].c = c;
    }
    cargada = 999;
    for (s32 i = nvis - 1; i >= 0; i--) for (u32 k = 0; k < n; k++) {
        const cosa *c = enfrente[k].c;
        if (c->sec != vis[i].sec && c->sec2 != vis[i].sec) continue;
        u32 g = TIPO[c->tipo].figura, espejo = 0, m = c->tipo;
        if (ES_MONSTRUO(m)) {
            static const u8 ANDA[4] = { 0, 1, 2, 1 };
            u32 q = c->estado == SIGUE ? ANDA[tic >> 3 & 3] : c->estado == ATACA ? c->reloj > 12 ? 3 : 4 : c->estado == DUELE ? 5 : 1;
            if (c->estado == MUERE) { s32 h = -c->reloj >> 3; g += 30 + (h > 3 ? 3 : h); }
            else {
                u32 lado = (u32)((atan2f(camy - c->y, camx - c->x) - c->ang) * F(1.2732395) + F(32.5)) & 7;   // Desde dónde se le ve
                if (lado > 4) { lado = 8 - lado; espejo = 1; }
                g += q * 5 + lado;
            }
        } else if (m == MECHERO || m == BOLA || m == BOLAV) g += tic >> 3 & 1;
        else if (m >= ESTALLIDO) g += c->reloj >> 3;
        figura(&vis[i], g, espejo, enfrente[k].x, enfrente[k].z, c->z, TIPO[m].tam * F(0.015625), sec[c->sec].luz * 4 + brillo + 2 - (s32)(enfrente[k].z * CAIDA));
    }
}

// ---- El arma y la barra de estado. Se copian de la DDR3, agrandadas
static void dibujar_arma(float paso) {
    if (yo->vida <= 0) return;
    s32 lado = (s32)(seno((float)tic * F(0.11)) * paso * F(160.0)), baja = (s32)(__builtin_fabsf(coseno((float)tic * F(0.11))) * paso * F(90.0)), r = reloj_arma;
    s32 patea = r > 40 ? (r - 40) * 2 : 0, x = ancho / 2 + (lado - 64) * (s32)aumento, y = vista - (56 - baja - patea) * (s32)aumento, n = r > 12 && r < 32 ? 2 : 0;
    if (r > 41) gpu_copiar(FIGURA(O_ESTALLA), GPU_LUGAR(pag, x + 32 * (s32)aumento, y - 34 * (s32)aumento), 64, 64, GPU_ESCALA(aumento) | GPU_TRANSPARENTE(0));
    for (s32 k = 0; k < 2; k++) gpu_copiar(FIGURA(O_ARMA + n + (u32)k), GPU_LUGAR(pag, x + k * 64 * (s32)aumento, y), 64, (vista - y) / (s32)aumento, GPU_ESCALA(aumento) | GPU_TRANSPARENTE(0));
}
static void numero(s32 n, u32 x) {                          // Tres cifras grandes
    for (s32 k = 2; k >= 0; k--, n /= 10) {
        if (n || k == 2) gpu_copiar(GPU_LUGAR(P_BARRA, (u32)n % 10 * 16, 32), GPU_LUGAR(pag, (x + (u32)k * 13) * aumento, vista + 3 * aumento), 12, 11, GPU_ESCALA(aumento) | GPU_TRANSPARENTE(0));
    }
}
static void barra(void) {
    static u32 antes;
    u32 g = yo->vida <= 0 ? 12 : (yo->vida > 66 ? 0u : yo->vida > 33 ? 4u : 8u) + (golpe > 20 ? 3 : tic / 90 % 3);
    if (g != antes) { antes = g; pintar = 2; }
    if (!pintar) return;
    pintar--;
    gpu_copiar(GPU_LUGAR(P_BARRA, 0, 0), GPU_LUGAR(pag, 0, vista), 320, 24, GPU_ESCALA(aumento));
    numero(yo->vida, 13); numero(municion, 77); numero(blindaje, 205); numero(vivos - muertos, 269);
    gpu_copiar(FIGURA(O_ROSTRO + g) + 36 * 2048 + 14, GPU_LUGAR(pag, 142 * aumento, vista), 36, 24, GPU_ESCALA(aumento) | GPU_TRANSPARENTE(0));
    for (u32 k = 0; k < 3; k++) if (fusibles >> k & 1) gpu_llenar(GPU_LUGAR(pag, 182 * aumento, vista + (4 + k * 6) * aumento), 5 * aumento, 5 * aumento, C(k == 0 ? ROJO : k == 1 ? AZUL : ORO, 13));
}

// ---- El mapa: lo que ya se vio, con el norte arriba. Claro, las paredes; oscuro, los escalones
static void dibujar_mapa(void) {
    s32 q = 4 * (s32)aumento;                               // Puntos por unidad
    for (const sector *s = sec; s < &sec[cuartos]; s++) if (s->visto) for (u32 k = 0; k < s->n; k++) {
        const arista *a = &s->a[k];
        u32 c = a->v[0] == 255 ? C(CERAMICA, 14) : sec[a->v[0]].e->tipo == PUERTA ? C(ORO, 14) : sec[a->v[0]].piso != s->piso ? C(HIELO, 7) : 0;
        if (c) for (float l = 0; l <= a->largo; l += F(0.25)) {
            s32 x = ancho / 2 + (s32)((a->x - l * a->ny - camx) * (float)q), y = vista / 2 - (s32)((a->y + l * a->nx - camy) * (float)q);
            if (x > 0 && x < ancho - 4 && y > 0 && y < vista - 4) gpu_llenar(GPU_LUGAR(pag, x, y), aumento, aumento, c);
        }
    }
    for (s32 k = 0; k < 4; k++) gpu_llenar(GPU_LUGAR(pag, ancho / 2 + (s32)(dirx * (float)(k * q / 2)), vista / 2 - (s32)(diry * (float)(k * q / 2))), aumento * 2, aumento * 2, C(NEON, 2));
}

// ---- El jugador. Una terminal no avisa cuando se suelta una tecla: cada una cuenta como apretada 9 cuadros
enum { ADELANTE, ATRAS, IZQUIERDA, DERECHA, PASO_IZQ, PASO_DER, MIRA_ARRIBA, MIRA_ABAJO, FUEGO_, USAR, PUNO, TECLAS };
static u8 tecla[TECLAS];
static u8 automatico = 1, mapa, pide;                       // pide: 1, otro nivel; 2, este otra vez; 3, cambiar la resolución
static float altura;                                        // De los ojos, que suben y bajan suave
static void usar(void) {
    float t = rayo(yo, yo->z + F(0.5), coseno(yo->ang) * F(1.3), seno(yo->ang) * F(1.3), 0);
    const arista *a = rayo_en;
    if (t >= F(1.0) || !a) return;
    if (a->tex == T_BOTON) { ganado = 1; return; }
    if (a->v[0] != 255 && sec[a->v[0]].e->tipo == PUERTA) abrir_puerta(a->v[0]);
}
static void disparar(void) {
    if (reloj_arma > 0) return;
    if (!municion) { if (!reloj_letrero) decir("Sin remaches: golpea con C"); return; }
    municion--; reloj_arma = 46; pintar = 2;
    for (u32 k = 0; k < 7; k++) bala(yo, yo->ang + al_azar(F(0.09)), 7 + (azar() & 7), F(24.0));
    for (cosa *c = &cosas[1]; c < &cosas[COSAS]; c++) if (ES_MONSTRUO(c->tipo) && c->estado == DUERME) {
        float dx = c->x - yo->x, dy = c->y - yo->y;
        if (dx * dx + dy * dy < F(64.0)) { c->estado = SIGUE; c->reloj = 0; }
    }
}
static void recoger(cosa *c) {
    static const char *const DICE[3] = { "Un termo de cafe: +25 de salud", "Ocho remaches", "Un chaleco" };
    u32 k = c->tipo - TERMO;
    if (k == 0) { if (yo->vida >= 100) return; yo->vida = yo->vida > 75 ? 100 : yo->vida + 25; }
    else if (k == 1) { if (municion >= 99) return; municion = municion > 91 ? 99 : municion + 8; }
    else if (k == 2) { if (blindaje >= 100) return; blindaje = 100; }
    else fusibles |= 1u << (k - 3);
    decir(k < 3 ? DICE[k] : FALTA[k - 3] + 6); c->tipo = VACIA; premio = 90; pintar = 2; musica(6, "o6c+f+.", ONDA_CUADRADA, 50, 70);
}
static void jugar(void) {
    float c = coseno(yo->ang), s = seno(yo->ang);
    if (yo->vida > 0) {
        float a = (tecla[ADELANTE] != 0) - (tecla[ATRAS] != 0), b = (tecla[PASO_DER] != 0) - (tecla[PASO_IZQ] != 0);
        static float giro;
        giro += (((tecla[IZQUIERDA] != 0) - (tecla[DERECHA] != 0)) * F(0.05) - giro) * F(0.25);
        yo->ang += giro;
        yo->vx += (c * a + s * b) * F(0.016); yo->vy += (s * a - c * b) * F(0.016);
        s32 h = horizonte + ((tecla[MIRA_ARRIBA] != 0) - (tecla[MIRA_ABAJO] != 0)) * 4 * (s32)(aumento / 2);
        if (h > vista / 5 && h < vista * 4 / 5) horizonte = h;
        if (tecla[FUEGO_]) disparar();
        if (tecla[USAR]) { usar(); tecla[USAR] = 0; }
        if (tecla[PUNO] && reloj_arma <= 0) { bala(yo, yo->ang, 20, F(1.2)); reloj_arma = 20; }
    }
    for (u32 k = 0; k < TECLAS; k++) if (tecla[k]) tecla[k]--;
    yo->vx *= F(0.84); yo->vy *= F(0.84);
    mover(yo); caer(yo);
    for (cosa *o = &cosas[1]; o < &cosas[COSAS]; o++) {     // Lo que estorba y lo que se recoge
        u32 q = o->tipo;
        if (!q || q >= BOLA || o->estado == MUERE) continue;
        float dx = yo->x - o->x, dy = yo->y - o->y, d = dx * dx + dy * dy, r = (TIPO[q].radio + 16) * F(0.015625);
        if (d >= r * r || yo->z - o->z > F(1.2) || o->z - yo->z > F(1.0)) continue;
        if (q >= TERMO) recoger(o);
        else { d = raiz(d) + F(0.001); yo->x += dx * (r / d - F(1.0)); yo->y += dy * (r / d - F(1.0)); }
    }
    if (sec[yo->sec].e->tipo == DANA && yo->z <= sec[yo->sec].piso + F(0.02) && (tic & 31) == 0) lastimar(yo, 4);
    float ojos = yo->z + (yo->vida > 0 ? F(0.64) : F(0.15));
    altura += (ojos - altura) * F(0.25);
    if (reloj_arma > 0) reloj_arma--;
    if (reloj_letrero && !--reloj_letrero) letrero(0, "");
}

// ---- El piloto: busca el fusible que falta o el botón de salida, cuarto por cuarto, y pelea con lo que ve
static u32 se_puede(u32 a, u32 b) {                         // ¿De a se pasa a b?
    const sector *o = &sec[b];
    u32 k = o->e->borde - T_ROJA;
    if (o->e->tipo == DANA && sec[a].e->tipo != DANA) return 0;
    if (o->e->tipo == PUERTA) return k > 2 || (fusibles >> k & 1);
    return o->e->tipo == ELEVADOR || sec[a].e->tipo == ELEVADOR || cabe(o, sec[a].piso, F(0.875));
}
static void piloto(void) {
    static u32 atorado; static float ax, ay;
    if (yo->vida <= 0) { if (tic % 120 == 0) pide = 2; return; }
    cosa *e = 0; float d = F(100.0), tx = 0, ty = 0;
    for (cosa *c = &cosas[1]; c < &cosas[COSAS]; c++) if (ES_MONSTRUO(c->tipo) && c->vida > 0) {
        float x = c->x - yo->x, y = c->y - yo->y, q = x * x + y * y;
        if (q < d && ve(yo, c)) { d = q; e = c; }
    }
    u32 directo = 0;
    if (sec[yo->sec].e->tipo == DANA) e = 0;                // Primero, salir de ahí
    if (e) { tx = e->x; ty = e->y; }
    else {                                                  // Cuarto por cuarto, a lo ancho, hasta lo primero que sirva
        static u8 cola[CUARTOS], padre[CUARTOS];
        u32 n = 0, m = 1, s = 0;
        memset(padre, 255, sizeof padre);
        padre[yo->sec] = cola[0] = yo->sec;
        while (n < m && !directo) {
            s = cola[n++];
            for (const cosa *c = &cosas[1]; c < &cosas[COSAS]; c++) if (c->sec == s && ((c->tipo >= F_ROJO && c->tipo <= F_AMARILLO) || (c->tipo == TERMO && yo->vida < 60) || (c->tipo == REMACHES && municion < 20))) { tx = c->x; ty = c->y; directo = 1; }
            for (u32 k = 0; k < sec[s].n; k++) {
                const arista *a = &sec[s].a[k];
                if (a->tex == T_BOTON) { tx = a->x - a->ny * a->largo * F(0.5); ty = a->y + a->nx * a->largo * F(0.5); directo = 2; }
                for (u32 j = 0; j < 2; j++) { u32 v = a->v[j]; if (v != 255 && padre[v] == 255 && se_puede(s, v)) { padre[v] = s; cola[m++] = v; } }
            }
        }
        if (s == yo->sec) { if (directo == 2 && (tic & 15) == 0) tecla[USAR] = 2; }
        else {                                              // Falta camino: hacia el cuarto que sigue
            while (padre[s] != yo->sec) s = padre[s];
            directo = 0;
            for (const arista *a = sec[yo->sec].a; a < &sec[yo->sec].a[sec[yo->sec].n]; a++) if (a->v[0] == s || a->v[1] == s) {
                tx = a->x - a->ny * a->largo * F(0.5); ty = a->y + a->nx * a->largo * F(0.5);
                float w = (yo->y - ty) * a->nx - (yo->x - tx) * a->ny, q = w > F(0.4) || w < -F(0.4) ? F(0.7) : -F(0.6);   // Primero, derecho frente al paso; luego, a cruzarlo
                tx += a->nx * q; ty += a->ny * q;
            }
            if (sec[s].e->tipo == PUERTA && sec[s].estado != 2 && (tic & 15) == 0) tecla[USAR] = 2;
        }
    }
    float x = tx - yo->x, y = ty - yo->y, g = atan2f(y, x) - yo->ang;
    while (g > F(3.1415927)) g -= F(6.2831853);
    while (g < -F(3.1415927)) g += F(6.2831853);
    if (g > F(0.06)) tecla[IZQUIERDA] = 1; else if (g < -F(0.06)) tecla[DERECHA] = 1;
    float l = x * x + y * y, cerca_ = __builtin_fabsf(g);
    if (e) {
        if (cerca_ < F(0.12)) tecla[municion ? FUEGO_ : PUNO] = 1;
        if (!municion || l > F(30.0)) tecla[ADELANTE] = 1; else if (l < F(5.0)) tecla[ATRAS] = 1;
        tecla[tic >> 6 & 1 ? PASO_IZQ : PASO_DER] = 1;
    } else if (cerca_ < F(0.6) && (l > F(0.1) || !directo)) tecla[ADELANTE] = 1;
    if ((tic & 31) == 0) { float vx = yo->x - ax, vy = yo->y - ay; atorado = vx * vx + vy * vy < F(0.01) ? atorado + 1 : 0; ax = yo->x; ay = yo->y; }
    if (atorado > 3) tecla[tic >> 5 & 1 ? PASO_IZQ : ATRAS] = 1;
    static const u8 PASOS[4] = { ADELANTE, PASO_IZQ, ATRAS, PASO_DER };
    if (sec[yo->sec].e->tipo != DANA) for (u32 k = 0; k < 4; k++) if (tecla[PASOS[k]]) {   // Que no camine hacia el refrigerante ni hacia el cobre
        rayo(yo, yo->z + F(0.5), coseno(yo->ang + (float)k * F(1.5707963)), seno(yo->ang + (float)k * F(1.5707963)), 0);
        if (sec[rayo_sec].e->tipo == DANA) tecla[PASOS[k]] = 0;
    }
}

// ---- Los niveles
static const struct { const u8 *c, (*e)[2], (*ad)[3], (*co)[4]; const char *nombre; } NIVELES[] = {
    { CUA1, ESQ1, ADO1, COS1, "1: EL MUELLE DE CARGA" }, { CUA2, ESQ2, ADO2, COS2, "2: LOS HORNOS" }, { CUA3, ESQ3, ADO3, COS3, "3: EL CUARTO LIMPIO" },
};
#define NIVELES_N (sizeof NIVELES / sizeof *NIVELES)
static u32 nivel_;
static u32 sigue_a(const sector *s, u32 k) { return s->c[k + 1] ? s->c[k + 1] : s->c[0]; }
static void empezar(u32 nuevo) {
    const u8 *c = NIVELES[nivel_].c, (*e)[2] = NIVELES[nivel_].e, (*ad)[3] = NIVELES[nivel_].ad, (*co)[4] = NIVELES[nivel_].co;
    sector *s = sec;
    for (cuartos = 0; c[2] != NINGUNO; c++, s++, cuartos++) {
        s->e = &ESTILO[c[2]]; s->luz = s->e->luz; s->estado = s->visto = 0;
        s->piso = s->bajo = (float)(s8)c[0] * F(0.125); s->techo = s->alto = (float)(s8)c[1] * F(0.125);
        if (s->e->tipo == PUERTA) s->techo = s->piso;
        if (s->e->tipo == ELEVADOR) s->alto = s->piso;
        s->c = c += 3;
        for (s->n = 0; *c; c++) s->n++;
    }
    for (u32 i = 0; i < cuartos; i++) for (u32 k = 0; k < sec[i].n; k++) {
        s = &sec[i];
        arista *a = &s->a[k];
        u32 p = s->c[k], q = sigue_a(s, k);
        a->x = e[p - 1][0] * F(0.25); a->y = e[p - 1][1] * F(0.25);
        float dx = e[q - 1][0] * F(0.25) - a->x, dy = e[q - 1][1] * F(0.25) - a->y, l = raiz(dx * dx + dy * dy);
        a->largo = l; a->nx = dy / l; a->ny = -dx / l; a->tex = s->e->pared; a->v[0] = a->v[1] = 255;
        for (u32 j = 0; j < cuartos; j++) for (u32 m = 0; m < sec[j].n; m++) if (sec[j].c[m] == q && sigue_a(&sec[j], m) == p) {   // El cuarto que tiene este lado, al revés
            u32 o = a->v[0], u = o != 255 && sec[o].piso > sec[j].piso;                     // Si son dos, primero el de arriba
            a->v[1] = o; a->v[u] = j;
            if (sec[j].bajo < s->bajo) s->bajo = sec[j].bajo;
        }
    }
    for (; (*ad)[0] != 255; ad++) sec[(*ad)[0]].a[(*ad)[1]].tex = (*ad)[2];
    if (nuevo) { yo->vida = 100; municion = 30; blindaje = 0; }
    s32 v = yo->vida;
    memset(cosas, 0, sizeof cosas);
    vivos = muertos = fusibles = ganado = tic = golpe = reloj_arma = 0;
    for (; (*co)[0]; co++) {
        cosa *o = (*co)[0] == JUGADOR ? yo : nueva((*co)[0], 0, 0, 0, 0);
        o->z = -F(99.0);
        o->x = (*co)[1] * F(0.25); o->y = (*co)[2] * F(0.25); o->ang = (float)(*co)[3] * F(0.0245437);
        for (u32 i = 0; i < cuartos; i++) {                 // En el cuarto más alto que tenga ese punto o, con un ángulo impar, en el primero
            u32 k = 0;
            for (s = &sec[i]; k < s->n; k++) if ((o->x - s->a[k].x) * s->a[k].nx + (o->y - s->a[k].y) * s->a[k].ny < 0) break;
            if (k == s->n && (o->z < -F(90.0) || (s->piso > o->z && !((*co)[3] & 1)))) { o->z = s->piso; o->sec = o->sec2 = i; }
        }
        if (ES_MONSTRUO(o->tipo)) vivos++;
    }
    yo->tipo = JUGADOR; yo->vida = v;
    altura = yo->z; horizonte = vista / 2; pintar = 2;
    decir(NIVELES[nivel_].nombre);
}

// ---- Dibujar todo lo que se usa, una sola vez
static void avance(u32 k) { gpu_llenar(GPU_LUGAR(0, 160, 200), 320, 6, C(GRIS, 4)); gpu_llenar(GPU_LUGAR(0, 160, 200), k, 6, C(ROJO, 12)); }
static void preparar(void) {
    static const pose QUIETO;
    static const s8 PANEL_BARRA[] = { FONDO, PIZARRA, 6, 1, 2, 4, PANEL, 0, 0, 64, 2, 1, 1, COBRE, PANEL, 3, 4, 58, 19, -3, -2, TINTA, ACABA };
    for (u32 l = 0; l < 8; l++) {                           // La luz: con el nivel l, cada tono baja a (l + 1) octavos; BRASA y NEON, no
        for (u32 c = 0; c < 256; c++) fila[c] = c < 224 ? (c & 0xF0) | ((c & 15) * (l + 1) + 4) >> 3 : c;
        grafico_renglon(P_TEX, 64 + l, fila, 256);
    }
    gpu_cargar(GPU_LUGAR(P_TEX, 0, 64), GPU_LUCES, 256, 8);
    const s8 *r = RECETAS;
    for (u32 k = 0; k < T_FIN; k++) {
        r = receta(r);
        for (u32 y = 0; y < 64; y++) for (u32 x = 0; x < 64; x += 4) *(volatile u32 *)&GRAFICO_IMAGEN(P_TEX)[y * 2048 + k * 64 + x] = *(u32 *)&t[y][x];
    }
    receta(PANEL_BARRA);
    for (u32 y = 0; y < 24; y++) { for (u32 x = 0; x < 320; x++) fila[x] = t[y][x & 63]; grafico_renglon(P_BARRA, y, fila, 320); }
    for (u32 y = 0; y < 16; y++) {                          // Cifras de siete segmentos, como las del display de la placa
        for (u32 x = 0; x < 160; x++) {
            u32 i = x & 15, m = y / 5, k = y % 5, s = i > 9 || y > 10 ? 7 : k == 0 && i > 1 && i < 8 ? m * 3 : k && (i < 2 || i > 7) ? (i > 7) + 1 + m * 3 : 7;   // 0, arriba; 3, en medio; 6, abajo
            fila[x] = s == 7 ? 0 : "\x77\x24\x5D\x6D\x2E\x6B\x7B\x25\x7F\x6F"[x >> 4] >> s & 1 ? C(NEON, 10) : C(TINTA, 4);
        }
        grafico_renglon(P_BARRA, 32 + y, fila, 160);
    }
    avance(40);
    for (u32 y = 0; y < 168; y++) {                         // El cielo: de noche, y abajo la fábrica encendida. Da la vuelta en 1280
        for (u32 x = 0; x < 1600; x++) {
            if (x >= 1280) { fila[x] = fila[x - 1280]; continue; }
            s32 a = x / 40, cima = 150 - nodo(a, 5) * 3 - (x % 40 < 9 ? nodo(a, 6) * 4 : 0), luz = y / 20 + (nube(x / 5, y / 2, 4) >> 2);   // Cada 40, un edificio y su chimenea
            fila[x] = (s32)y > cima ? (x & 7) > 4 && (y & 7) > 4 && nodo(x >> 3, y >> 3) < 4 ? (u32)C(BRASA, 11) : (u32)C(TINTA, 3 + ((s32)y == cima + 1) * 3) : nodo(x, y * 7) + nodo(y, x) > 29 ? (u32)C(NEON, 14) : (u32)C(NOCHE, 2 + luz);
        }
        grafico_renglon(P_CIELO, y, fila, 1600);
    }
    avance(80);
    const parte *p = OBJETOS;
    for (u32 k = O_TERMO; k < O_ARMA; k++) { limpiar(); girar(k < O_ROJO ? F(0.5) : F(0.3), k < O_TANQUE ? F(0.5) : 0); p = partes(p, &QUIETO); guardar(k); }
    girar(0, 0);
    for (u32 k = 0; k < 4; k++) { corrido = k & 1 ? 32 : -32; recorre = k & 2 ? F(9.0) : 0; limpiar(); partes(REMACHADORA, &QUIETO); guardar(O_ARMA + k); }
    corrido = 0; recorre = 0;
    for (u32 k = 0; k < 13; k++) {                          // La técnica: mira a tres lados o aprieta los ojos, con tres tantos de golpes; la última, sin sentido
        limpiar(); p = partes(ROSTRO, &QUIETO);
        for (u32 q = 0; q < (k >> 2) * 2 && q < 4; q++) hueso(p[q].x * F(0.5), p[q].y * F(0.5), p[q].z * F(0.5), p[q].X * F(0.5), p[q].Y * F(0.5), p[q].Z * F(0.5), 1, p[q].R * F(0.5), p[q].color);
        for (s32 q = -3; q < 4; q += 6) {
            float x = (float)q;
            if ((k & 3) != 3 && k != 12) { bola(x, 11, 9, F(1.8), C(CERAMICA, 15)); bola(x + (float)(k & 3) - 1, F(10.8), 11, 1, C(PCB, 6)); }
            hueso(x * F(0.6), F(12.2), 12, x * F(1.9), F(12.8), 12, F(0.6), F(0.6), C(TINTA, 1));   // Las pestañas
        }
        hueso(-F(1.5), F(6.2), 9, F(1.5), F(6.2), 9, (k & 3) == 3 ? F(1.4) : F(0.8), F(0.8), C(ROJO, 9));
        guardar(O_ROSTRO + k);
    }
    for (u32 k = 0; k < 2; k++) { fuego(O_FUEGO + k, 18 + k, C(BRASA, 5), 11, 0); fuego(O_VERDE + k, 18 + k, C(NEON, 4), 4, 0); fuego(O_HUMO + k, 10 + 4 * k, C(GRIS, 6), 6, 0); fuego(O_CHISPA + k, 9 + 4 * k, C(BRASA, 7), 8, 3 + k * 5); }
    for (u32 k = 0; k < 3; k++) fuego(O_ESTALLA + k, 18 + 6 * k, C(BRASA, 6 - k * 2), 10, k * 8);
    p = MAQUINAS;
    for (u32 k = 0; k < 136; k++) {                         // Cada máquina: 6 poses vistas desde 5 lados (los otros 3 son su espejo) y 4 de cuando se cae
        u32 q = k % 34;
        const parte *sigue = monstruo(p, q < 30 ? q / 5 : q - 24, q < 30 ? (float)(q % 5) * -F(0.7853982) : 0);
        if (q == 33) p = sigue;
        guardar(k); avance(100 + k * 220 / 136);
    }
    for (u32 d = 0; d < 1024; d++) cerca[d] = F(320.0) / ((float)d + F(0.5));
}

static void resolucion(u32 fina) {
    escala = fina ? 1 : 2; aumento = fina ? 4 : 2; ancho = 320 * aumento; vista = 156 * aumento; foco = centro = F(160.0) * aumento; horizonte = vista / 2; pintar = 2;
    for (u32 d = 0; d < 1024; d++) cerca[d] = foco / ((float)d + F(0.5));
}

static u32 sin_musica;
static void tonada(void) {
    musica(0, sin_musica ? 0 : "o2d3dd2f2" "d3da-2g2" "d3dd2f2" "<b-3b->c2c+2", ONDA_TRIANGULO, 120, 170);
    musica(1, sin_musica ? 0 : "a6g+2" "f4e4" "d8" "r8" "b-6a2" "f4a-4" "g8" "r4c+4", ONDA_SENO, 60, 170);
}
static void leer_teclas(void) {
    static const char LETRAS[] = "wsadqzikf e  c";         // En el orden de las teclas
    static u8 escape;
    while (UART_ESTADO & 2) {
        u32 c = UART_DATO;
        semilla ^= leer_csr(mcycle) | 1;
        if (escape == 1) { escape = c == '[' ? 2 : 0; continue; }
        if (escape == 2) { escape = 0; if (c < 'A' || c > 'D') continue; c = "wsda"[c - 'A']; }
        if (c == 27) { escape = 1; continue; }
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == 'p') { automatico ^= 1; decir(automatico ? "Piloto automatico" : "Tu juegas"); continue; }
        if (c == 'g') { pide = 3; continue; }
        if (c == 'm') { mapa ^= 1; continue; }
        if (c == 'x') { sin_musica ^= 1; tonada(); continue; }
        if (c == 'n') { pide = 1; continue; }
        if (c == 'r') { pide = 2; continue; }
        if (c == 'o') c = 'e';
        if (c == ' ') c = 'f';
        if (yo->vida <= 0) { pide = 2; continue; }
        for (u32 k = 0; k < sizeof LETRAS - 1; k++) if (LETRAS[k] == (char)c && c != ' ') {
            u32 q = k == 8 ? FUEGO_ : k == 10 ? USAR : k == 13 ? PUNO : k;
            if (automatico) { automatico = 0; memset(tecla, 0, sizeof tecla); decir("Tu juegas. P: piloto"); }
            if (q < FUEGO_) tecla[q ^ 1] = 0;               // La contraria se suelta
            for (u32 j = 0; j < FUEGO_; j++) if (tecla[j]) tecla[j] = 9;   // Windows solo repite la última: las demás siguen mientras lleguen letras
            tecla[q] = 9;
        }
    }
}

static void cuadro_nuevo(void) {
    float paso = raiz(yo->vx * yo->vx + yo->vy * yo->vy);
    camx = yo->x; camy = yo->y; dirx = coseno(yo->ang); diry = seno(yo->ang);
    ojo = altura + seno((float)tic * F(0.22)) * paso * F(0.35);
    float alto = sec[yo->sec].techo - F(0.05), bajo = sec[yo->sec].piso + F(0.05);
    if (ojo > alto) ojo = alto;
    if (ojo < bajo) ojo = bajo;
    brillo = reloj_arma > 41 ? 8 : 0;
    escena(yo->sec);
    dibujar_cosas();
    dibujar_arma(paso);
    if (mapa) dibujar_mapa();
    barra();
}

int main(void) {
    grafico_esperar(); video_modo(1);
    paleta(0, 0);
    gpu_llenar(GPU_LUGAR(0, 0, 0), 640, 360, 0); gpu_llenar(GPU_LUGAR(1, 0, 0), 640, 360, 0);
    pantalla_formato(80, 22, 1, 0); pantalla_lugar(0, 16);
    grafico_ver(0, 2);
    letrero(9, "                              O B L E A   -   ENCENDIENDO");
    preparar();
    letrero(9, "");
    letrero(21, "     SALUD         REMACHES                        BLINDAJE        MAQUINAS");
    empezar(1); tonada();
    u32 antes = leer_csr(mcycle), color = 0;
    for (pag = 0;; pag ^= 1) {
        u32 ahora = leer_csr(mcycle), n = (ahora - antes + CUADRO_720 / 2) / CUADRO_720;                 // Los cuadros que pasaron: el juego va igual de rápido aunque se dibuje menos
        n = n < 1 ? 1 : n > 4 ? 4 : n; antes = ahora;
        leer_teclas();
        while (n--) { tic++; if (automatico) piloto(); jugar(); vivir(); mecanismos(); if (golpe > 0) golpe -= golpe > 120 ? 8 : 4; if (premio > 0) premio -= 6; }
        cuadro++;
        if (golpe < 0) golpe = 0;
        if (premio < 0) premio = 0;
        u32 k = (u32)(golpe > 200 ? 200 : golpe) << 8 | (u32)premio;
        cuadro_nuevo();
        gpu_esperar();
        if (k != color) { color = k; paleta(k >> 8, k & 255); }
        grafico_ver(pag, escala);
        if (ganado || pide) {
            u32 q = pide; pide = 0;
            if (q == 3) { gpu_esperar(); resolucion(escala == 2); continue; }
            if (ganado) { letrero(9, "                               NIVEL TERMINADO"); musica(6, "o5dfa>d2<a>f8.", ONDA_CUADRADA, 60, 110); while (leer_csr(mcycle) - ahora < 2 * FRECUENCIA); letrero(9, ""); }
            nivel_ = q == 2 ? nivel_ : (nivel_ + 1) % NIVELES_N;
            empezar(q == 2);
        }
    }
}
