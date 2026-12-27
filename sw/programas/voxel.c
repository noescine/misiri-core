// voxel: una isla de cubos para recorrer, cavar y construir, a 1280x720 y 60 cuadros por segundo. Para MISIRI (60 MHz y GPU)
//
// W / S o flechas: caminar     A / D: girar     Q / Z: paso de lado     I / K: mirar arriba y abajo     Espacio: saltar (o subir)
// F: romper el bloque     B: poner uno     1 a 8: cual     T: volar     C: bajar     P: piloto (asi empieza)     N: otra isla     M: musica
//
// El mundo son 64 x 64 columnas de 32 bloques. De cada columna se guarda una palabra con un bit por bloque lleno: con ella se sabe
// en unas cuantas operaciones que caras quedan al aire, que tan encerrada esta cada esquina (su sombra) y que columnas tapan a otras.
// Se pinta de lejos a cerca, sin Z. Con la distancia todo se va perdiendo en el color del cielo: son cinco tablas de luz.
#pragma GCC optimize("Os", "no-tree-ch", "no-move-loop-invariants", "no-jump-tables", "no-tree-loop-im")
#include "misiri.h"

#define AQUI static inline __attribute__((always_inline))
#define RAPIDO __attribute__((noinline, optimize("O2", "tree-ch", "move-loop-invariants", "tree-loop-im")))
enum { ANCHO = 1280, ALTO = 720, N = 64, MAR = 8, ALCANCE = 29, DIBUJOS = 4 };             // MAR: hasta donde llega el agua. Las paginas 1, 2 y 3 se ven por turnos
enum { AIRE, PASTO, TIERRA, PIEDRA, LADRILLO, TRONCO, HOJAS, ARENA, NIEVE, MAGMA };
enum { M_PASTO = 1, M_TIERRA, M_PIEDRA, M_TRONCO, M_HOJAS, M_ARENA, M_NIEVE, MATERIALES };       // Cada uno, 8 tonos; y de lejos 5, 4, 3 y 2
enum { C_BLANCO = 1, C_NEGRO, C_PANEL, C_BORDE, C_ORO, C_ESPUMA, C_LEJOS = 64, C_MAGMA = 162, C_SOL = 164, C_NUBE = 168, C_MAR = 176, C_CIELO = 192 };
enum { X_PASTO, X_LADO = 4, X_TIERRA = 8, X_PIEDRA = 12, X_HOJAS = 16, X_NIEVE = 20, X_TRONCO = 24, X_MADERA, X_LADRILLO, X_ARENA, X_MAGMA, X_ESPUMA, X_MARCO };      // En la memoria de la GPU, de 256 en 256
#define FOCO 880.0f                                        // De lado a lado se ven 72 grados
#define CERCA 0.08f
#define T32 (1 << 17)

typedef struct { float x, y, u, v, luz, cx, cy, cz; s32 ix, iy; u32 o; } vert;    // En la pantalla, en la textura, y visto desde la camara
typedef struct { float cx, cz, f, x; s32 ix; u32 o; } esquina;                    // Una esquina de una columna: a cualquier altura cae en la misma x
static u8 bloque_[N][N][16], sombra[(N + 2) * (N + 2)];     // Que es cada bloque, en 4 bits; y hasta que altura no le da el sol a cada columna
static u32 lleno[(N + 2) * (N + 2)];                       // Un bit por bloque, con una orilla vacia alrededor
static s8 tabla[2700][2]; static u16 hasta[ALCANCE + 2], vistas[1400];     // Las columnas alrededor, de cerca a lejos
static u8 puntos[256] __attribute__((aligned(4)));
static u32 semilla = 3, rng, pag = 1, cuadros;
enum { ORDENES = 6000 };
static u32 ordenes[ORDENES]; static volatile u32 entra, sale;       // La lista de ordenes para la GPU

AQUI float mayor(float a, float b) { return __builtin_fmaxf(a, b); }
AQUI float menor(float a, float b) { return __builtin_fminf(a, b); }
AQUI float entre(float x, float a, float b) { return menor(mayor(x, a), b); }
AQUI s32 fijo(float x) { return (s32)(x * 65536.0f); }
AQUI float absf(float x) { return __builtin_fabsf(x); }
static float seno(float a) {
    a *= 0.15915494f; a -= (float)(s32)(a < 0 ? a - 0.5f : a + 0.5f);
    float y = a * (8.0f - 16.0f * absf(a));
    return y * (0.775f + 0.225f * absf(y));
}
static float coseno(float a) { return seno(a + 1.5707963f); }
static u32 rand_u32(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static float azar(void) { return (float)(s32)(rand_u32() & 0xFFFF) * (1 / 65536.0f); }
static u32 revuelve(u32 x, u32 z) { u32 h = x * 374761393u + z * 668265263u + semilla * 1442695041u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static u32 mezcla(u32 a, u32 b, float t) {
    u32 r = 0, f = (u32)(t * 256);
    for (u32 s = 0; s < 24; s += 8) r |= ((a >> s & 255) * (256 - f) + (b >> s & 255) * f) >> 8 << s;
    return r;
}
AQUI s32 alto_bit(u32 x) { union { float f; u32 u; } a = { (float)(x & ~(x >> 1)) }; return (s32)(a.u >> 23) - 127; }      // El 1 mas alto y el mas bajo, del exponente de un float: el nucleo no trae clz ni ctz
AQUI s32 bajo_bit(u32 x) { return alto_bit(x & -x); }
#define COL(x, z) (((x) + 1) * (N + 2) + (z) + 1)
AQUI u32 dentro(s32 x, s32 z) { return (u32)x < N && (u32)z < N; }
static u32 ver(s32 x, s32 y, s32 z) { return !dentro(x, z) || (u32)y > 31 ? AIRE : bloque_[x][z][y >> 1] >> (y & 1) * 4 & 15; }
static void poner(s32 x, s32 y, s32 z, u32 que) {
    if (!dentro(x, z) || (u32)y > 30) return;
    u8 *p = &bloque_[x][z][y >> 1]; u32 s = (y & 1) * 4; *p = (*p & ~(15 << s)) | que << s;
    if (que) lleno[COL(x, z)] |= 1u << y; else lleno[COL(x, z)] &= ~(1u << y);
}
static const u8 LETRAS[59][5] = {                          // De ' ' a 'Z', por columnas; el bit 0 es el de arriba
    { 0, 0, 0, 0, 0 }, { 0, 0, 0x5F, 0, 0 }, { 0, 7, 0, 7, 0 }, { 0x14, 0x7F, 0x14, 0x7F, 0x14 }, { 0x24, 0x2A, 0x7F, 0x2A, 0x12 }, { 0x23, 0x13, 8, 0x64, 0x62 }, { 0x36, 0x49, 0x56, 0x20, 0x50 }, { 0, 8, 7, 3, 0 },
    { 0, 0x1C, 0x22, 0x41, 0 }, { 0, 0x41, 0x22, 0x1C, 0 }, { 0x2A, 0x1C, 0x7F, 0x1C, 0x2A }, { 8, 8, 0x3E, 8, 8 }, { 0, 0x40, 0x30, 0, 0 }, { 8, 8, 8, 8, 8 }, { 0, 0, 0x60, 0x60, 0 }, { 0x20, 0x10, 8, 4, 2 },
    { 0x3E, 0x51, 0x49, 0x45, 0x3E }, { 0, 0x42, 0x7F, 0x40, 0 }, { 0x72, 0x49, 0x49, 0x49, 0x46 }, { 0x21, 0x41, 0x49, 0x4D, 0x33 }, { 0x18, 0x14, 0x12, 0x7F, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 }, { 0x3C, 0x4A, 0x49, 0x49, 0x31 }, { 0x41, 0x21, 0x11, 9, 7 },
    { 0x36, 0x49, 0x49, 0x49, 0x36 }, { 0x46, 0x49, 0x49, 0x29, 0x1E }, { 0, 0, 0x14, 0, 0 }, { 0, 0x40, 0x34, 0, 0 }, { 0, 8, 0x14, 0x22, 0x41 }, { 0x14, 0x14, 0x14, 0x14, 0x14 }, { 0, 0x41, 0x22, 0x14, 8 }, { 2, 1, 0x59, 9, 6 },
    { 0x3E, 0x41, 0x5D, 0x59, 0x4E }, { 0x7C, 0x12, 0x11, 0x12, 0x7C }, { 0x7F, 0x49, 0x49, 0x49, 0x36 }, { 0x3E, 0x41, 0x41, 0x41, 0x22 }, { 0x7F, 0x41, 0x41, 0x41, 0x3E }, { 0x7F, 0x49, 0x49, 0x49, 0x41 }, { 0x7F, 9, 9, 9, 1 }, { 0x3E, 0x41, 0x41, 0x51, 0x73 },
    { 0x7F, 8, 8, 8, 0x7F }, { 0, 0x41, 0x7F, 0x41, 0 }, { 0x20, 0x40, 0x41, 0x3F, 1 }, { 0x7F, 8, 0x14, 0x22, 0x41 }, { 0x7F, 0x40, 0x40, 0x40, 0x40 }, { 0x7F, 2, 0x1C, 2, 0x7F }, { 0x7F, 4, 8, 0x10, 0x7F }, { 0x3E, 0x41, 0x41, 0x41, 0x3E },
    { 0x7F, 9, 9, 9, 6 }, { 0x3E, 0x41, 0x51, 0x21, 0x5E }, { 0x7F, 9, 0x19, 0x29, 0x46 }, { 0x26, 0x49, 0x49, 0x49, 0x32 }, { 3, 1, 0x7F, 1, 3 }, { 0x3F, 0x40, 0x40, 0x40, 0x3F }, { 0x1F, 0x20, 0x40, 0x20, 0x1F }, { 0x3F, 0x40, 0x38, 0x40, 0x3F },
    { 0x63, 0x14, 8, 0x14, 0x63 }, { 3, 4, 0x78, 4, 3 }, { 0x61, 0x59, 0x49, 0x4D, 0x43 },
};


// ---- La lista de ordenes. En la cola de la GPU caben 3 triangulos: si el nucleo se los diera directo, esperaria mas de medio
// cuadro. Aqui caben mas de 100, y el temporizador se los pasa de a pocos; cuando se llena, el nucleo espera
static u32 pedida, por_verse, vista_en, empezo, acabo; static volatile u32 hechos, tardes, tarda;      // tarda: lo que le tomo a la GPU el ultimo cuadro
__attribute__((interrupt("machine"), aligned(4))) static void pasar(void) {
    volatile u32 *const g = (volatile u32 *)0x20001000;
    if (leer_csr(mcause) == 0x80000014) { sonido_atender(); return; }
    if (!(leer_csr(mcause) >> 31)) fin(leer_csr(mepc));
    if (por_verse && GRAFICO_PAGINA == pedida) {            // Ya se ve: si paso mas de un cuadro desde la anterior, el juego debe esos pasos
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
AQUI u32 *hueco(u32 n) {                          // Lugar para una orden de n palabras
    for (;;) {
        u32 e = entra, s = sale;
        if (e < s ? e + n < s : e + n < ORDENES) return &ordenes[e];
        if (e >= s && s > n) { ordenes[e] = 0; asm volatile ("" ::: "memory"); entra = 0; } 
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
AQUI void cara(const vert *a, const vert *b, const vert *c, u32 op) {
    if (a->o & b->o & c->o & 31) return;                    // Las tres se salen por el mismo lado
    if ((a->o | b->o | c->o) & (ATRAS | LEJOS_)) recortar(a, b, c, op); else tri(a, b, c, op);
}

// ---- La isla
static float ruido(float x, float z) {                     // Cerros suaves, de 0 a 1
    s32 i = (s32)x, j = (s32)z; float u = x - (float)i, v = z - (float)j; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
#define H(a, b) ((float)(s32)(revuelve(a, b) & 0xFFFF) * (1 / 65536.0f))
    float a = H(i, j), b = H(i + 1, j), c = H(i, j + 1), d = H(i + 1, j + 1);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}
static u32 alto(s32 x, s32 z) { return dentro(x, z) && lleno[COL(x, z)] ? 1 + alto_bit(lleno[COL(x, z)]) : 0; }        // El primer hueco arriba de todo
static void sombrear(void) {                               // El sol viene de la esquina de x y z mas grandes: la sombra baja un bloque por columna
    for (s32 x = N - 1; x >= 0; x--) for (s32 z = N - 1; z >= 0; z--) {
        s32 a = sombra[COL(x + 1, z + 1)], b = alto(x + 1, z + 1); if (b > a) a = b;
        sombra[COL(x, z)] = a ? a - 1 : 0;
    }
}
static void arbol(s32 x, s32 z) {
    s32 y = alto(x, z), h = 4 + (revuelve(x, z + 99) & 1); if (y + h > 28) return;
    for (s32 k = h - 2; k < h + 2; k++) { s32 r = k < h ? 2 : 1; for (s32 i = -r; i <= r; i++) for (s32 j = -r; j <= r; j++) if (i * i + j * j < r * r * 2 - (k > h) || (k < h && revuelve(x + i * 5 + k, z + j) & 1 && i * i + j * j < 8)) if (!ver(x + i, y + k, z + j)) poner(x + i, y + k, z + j, HOJAS); }
    for (s32 k = 0; k < h; k++) poner(x, y + k, z, TRONCO);
}
static float ojo_x, ojo_y, ojo_z, pie_y, sube, giro, mira, v_giro, v_mira, v_ade, v_lado; static u8 suelo, vuela;
static void nueva_isla(void) {
    semilla++; memset(bloque_, 0, sizeof bloque_); memset(lleno, 0, sizeof lleno);
    for (s32 x = 0; x < N; x++) for (s32 z = 0; z < N; z++) {
        float dx = (float)x - 31.5f, dz = (float)z - 31.5f, orilla = 1 - (dx * dx + dz * dz) * (1 / 1000.0f), fx = (float)x, fz = (float)z;
        float h = ruido(fx * 0.055f + 9, fz * 0.055f + 9), c = ruido(fx * 0.13f, fz * 0.13f + 50), e = 1 - absf(2 * ruido(fx * 0.07f + 80, fz * 0.07f) - 1);
        h = MAR - 5 + (h * 9 + c * 4 + e * e * e * 13) * entre(orilla * 1.7f, 0, 1) + 2.5f * orilla; s32 y = (s32)entre(h, 2, 26);
        for (s32 k = 0; k <= y; k++) poner(x, k, z, y <= MAR ? ARENA : k < y - 3 || (y > 17 && k < y) ? PIEDRA : k < y ? TIERRA : y > 20 ? NIEVE : y > 17 ? PIEDRA : PASTO);
    }
    for (s32 x = 3; x < N - 3; x += 4) for (s32 z = 3; z < N - 3; z += 4) {
        u32 h = revuelve(x, z); s32 i = x + (h & 1), j = z + (h >> 1 & 1), y = alto(i, j);
        if (h >> 4 & 1 && ruido(x * 0.1f + 30, z * 0.1f) > 0.42f && y > MAR + 1 && y < 19 && ver(i, y - 1, j) == PASTO) arbol(i, j);
    }
    s32 b = MAR + 1; for (s32 i = 29; i < 36; i++) for (s32 j = 29; j < 36; j++) { s32 y = alto(i, j); while (y && ver(i, y - 1, j) >= TRONCO && ver(i, y - 1, j) <= HOJAS) y--; if (y > b) b = y; }       // El templo de magma, en medio
    if (b > 20) b = 20;
    for (s32 i = 29; i < 36; i++) for (s32 j = 29; j < 36; j++) {
        u32 lado = i == 29 || i == 35 || j == 29 || j == 35, pilar = (i == 30 || i == 34) && (j == 30 || j == 34);
        for (s32 k = MAR; k < b; k++) if (!ver(i, k, j)) poner(i, k, j, LADRILLO);
        for (s32 k = b; k < 30; k++) poner(i, k, j, AIRE);
        poner(i, b - 1, j, LADRILLO); if (pilar) for (s32 k = 0; k < 5; k++) poner(i, b + k, j, LADRILLO);
        if (!lado) poner(i, b + 5, j, LADRILLO);
        if (i > 30 && i < 34 && j > 30 && j < 34) poner(i, b + 6, j, LADRILLO);
        if (i == 32 && j == 32) { poner(i, b, j, LADRILLO); poner(i, b + 1, j, MAGMA); poner(i, b + 7, j, MAGMA); }
    }
    sombrear(); ojo_x = ojo_z = 20.5f;
    for (s32 k = 0; k < 400; k++) { s32 x = 12 + k % 20, z = 12 + k / 20; if (alto(x, z) > MAR + 1 && alto(x, z) < 16 && ver(x, alto(x, z) - 1, z) == PASTO) { ojo_x = (float)x + 0.5f; ojo_z = (float)z + 0.5f; break; } }
    pie_y = (float)alto((s32)ojo_x, (s32)ojo_z); sube = 0; giro = 0.785f; mira = -0.1f;
}

// ---- Texturas, letras y tablas de luz: se calculan una vez
static u32 cual(u32 t, s32 x, s32 y) {                     // El color de cada punto. Las primeras seis son de 32 x 32; las demas, de 16 x 16
    static const u8 GRUESO[6] = { M_PASTO, M_TIERRA, M_TIERRA, M_PIEDRA, M_HOJAS, M_NIEVE };
    s32 g = t < 6 ? 2 : 1, n = revuelve(x / g + t * 40, y / g) & 3, f = revuelve(x + t * 90, y + 70) & 7;
    #define P(m, k) ((m) * 8 + (k))
    switch (t) {
    case 0: return P(M_PASTO, 4 + (n > 0) + (f < 2) + (f == 7 && n == 3));
    case 1: { s32 l = 8 + (revuelve(x / 2, 5) & 7); if (y < l) return P(M_PASTO, (y < 2 ? 6 : 4 + (n > 1)) + (f < 2)); if (y < l + 2) return P(M_TIERRA, 2); }        // El pasto cuelga sobre la tierra
    /* fallthrough */
    case 2: return f == 0 && n == 0 ? P(M_PIEDRA, 5) : P(M_TIERRA, 4 + (n > 0) + (f < 2) - (n == 3 && f > 5) * 2);
    case 3: { s32 a = (y + (revuelve(x / 4, 1) & 3)) & 15, b = (x + (y / 16) * 13 + (revuelve(1, y / 3) & 1)) & 31; return P(M_PIEDRA, a == 0 || b == 0 ? 2 : a == 1 || b == 1 ? 7 : 5 + (n > 1) - (f == 0)); }
    case 4: return f == 0 && n < 2 ? 0 : P(M_HOJAS, 3 + n + (f > 5));
    case 5: return P(GRUESO[t], 6 + (n > 0) - (f == 0));
    case 6: return P(M_TRONCO, (x & 3) == 0 ? 2 : 4 + (n > 1) + ((x & 3) == 1));
    case 7: { s32 dx = x * 2 - 15, dy = y * 2 - 15, r = dx * dx + dy * dy; return r > 200 ? P(M_TRONCO, 3) : P(M_ARENA, (r / 30 & 1) + 3); }
    case 8: { s32 b = (x + (y / 4 & 1) * 4) & 7; return (y & 3) == 3 || b == 7 ? P(M_PIEDRA, 2) : P(M_PIEDRA, 5 + (n > 1) + ((y & 3) == 0)); }
    case 9: return P(M_ARENA, 6 + (n > 0) - (f == 0) * 2);
    case 10: return C_MAGMA + ((s32)(seno(x * 0.785f + 2 * seno(y * 0.393f)) * 3 + seno(y * 0.785f) * 2) > 0);
    case 11: { s32 k = y + (s32)(2.4f * seno(x * 0.393f)); return (k & 7) == 2 && f < 6 ? C_ESPUMA + (k >> 3 & 1) : 0; }
    default: return x == 0 || y == 0 || x == 15 || y == 15 ? C_BLANCO : 0;
    }
}
static const u8 TONOS[5] = { 0, 0, 5, 9, 12 }, CUANTOS[5] = { 8, 5, 4, 3, 2 };
static float neblina[5] = { 0, 0.12f, 0.28f, 0.48f, 0.72f };
static void preparar(void) {
    for (u32 b = 0; b < 5; b++) for (u32 l = 0; l < 8; l++) {          // Por distancia: cada color con cada luz
        for (u32 c = 0; c < 256; c++) {
            u32 m = c >> 3, t = c & 7; t = t * (l + 4) / 11;
            puntos[c] = c < 8 || c > 63 ? c : b ? C_LEJOS + (m - 1) * 14 + TONOS[b] + t * CUANTOS[b] / 8 : m * 8 + t;
        }
        grafico_renglon(DIBUJOS, b * 8 + l, puntos, 256);
    }
    for (u32 t = 0; t < 13; t++) {
        s32 lado = t < 6 ? 32 : 16;
        for (s32 y = 0; y < lado; y++) { for (s32 x = 0; x < lado; x++) puntos[x] = cual(t, x, y); grafico_renglon(DIBUJOS, 64 + t * 32 + y, puntos, lado); }
        gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 64 + t * 32), (t < 6 ? t * 4 : t + 18) * 256, lado, lado);
    }
    for (u32 t = 0; t < 3; t++) for (u32 y = 0; y < 8; y++) for (u32 k = 0; k < 64; k += 32) {        // Las letras: blancas, doradas y su sombra
        for (u32 i = 0; i < 256; i++) { u32 l = k + i / 8; puntos[i] = l < 59 && (i & 7) < 5 && LETRAS[l][i & 7] >> y & 1 ? (t == 0 ? C_BLANCO : t == 1 ? C_ORO : C_NEGRO) : 0; }
        volatile u32 *d = (volatile u32 *)(0x28000000 + GPU_LUGAR(DIBUJOS, k * 8, 520 + t * 8 + y)); for (u32 i = 0; i < 64; i++) d[i] = ((u32 *)puntos)[i];
    }
    for (s32 y = 0; y < 128; y++) { for (s32 x = 0; x < 128; x++) { float d = __builtin_sqrtf((x - 63.5f) * (x - 63.5f) + (y - 63.5f) * (y - 63.5f)); puntos[x] = d < 38 ? C_SOL : d < 43 ? C_SOL + 1 : azar() * 22 > d - 42 ? C_SOL + (d < 52 ? 2 : 3) : 0; } grafico_renglon(DIBUJOS, 560 + y, puntos, 128); }
    for (u32 k = 0; k < 2; k++) for (s32 y = 0; y < 56; y++) {         // Dos nubes, planas abajo
        static const u8 B[2][6][3] = { { { 60, 34, 22 }, { 92, 26, 25 }, { 124, 36, 18 }, { 34, 42, 13 }, { 148, 44, 11 }, { 90, 44, 14 } }, { { 40, 40, 15 }, { 68, 32, 21 }, { 100, 36, 17 }, { 126, 42, 12 }, { 20, 46, 9 }, { 84, 44, 14 } } };
        for (s32 x = 0; x < 160; x++) {
            float l = -1; for (u32 b = 0; b < 6; b++) { s32 dx = x - B[k][b][0], dy = y - B[k][b][1], r = B[k][b][2]; float q = 1 - (float)(dx * dx + dy * dy) / (float)(r * r); if (q > 0) l = mayor(l, 0.5f + q * 0.35f - (float)dy / (float)r * 0.4f); }
            puntos[x] = l < 0 || y > 48 ? 0 : C_NUBE + (u32)entre(l * 8 + azar() - 0.5f, 0, 7);
        }
        grafico_renglon(DIBUJOS, 700 + k * 64 + y, puntos, 160);
    }
    u32 n = 0; for (s32 d = 0; d <= ALCANCE * ALCANCE; d++) {          // Las columnas alrededor, ordenadas por distancia
        s32 r = 0; while (r * r < d) r++;
        for (s32 x = -r; x <= r; x++) for (s32 z = -r; z <= r; z++) if (x * x + z * z == d && n < 2700) { tabla[n][0] = x; tabla[n++][1] = z; }
        if (r * r == d) hasta[r] = n;
    }
}
static float noche;
static void colorear(void) {                               // La hora: de dia, atardecer, noche y amanecer. Solo cambia la paleta
    static const u32 HORA[4][4] = { { 0x1C5CD0, 0x68B4F4, 0xC4E8FC, 0xFFFFFF }, { 0x2C2C78, 0xC86078, 0xFFC888, 0xFFC8A0 }, { 0x030818, 0x0C1838, 0x203058, 0x7484BC }, { 0x3060B0, 0xE09CB0, 0xFFE4C8, 0xFFE4D8 } };     // Arriba, en medio, el horizonte y la luz
    static const u32 MAT[7] = { 0x74D048, 0xAC7444, 0xA8B0B8, 0x8C6038, 0x3CA83C, 0xF4DC98, 0xF4FAFF };
    float t = (float)(cuadros % 10800) / 2700.0f; u32 a = (u32)t, b = (a + 1) & 3, h[4]; t = entre((t - (float)a) * 3 - 2, 0, 1);
    for (u32 k = 0; k < 4; k++) h[k] = mezcla(HORA[a][k], HORA[b][k], t);
    noche = a == 2 ? 1 - t : b == 2 ? t : 0;
    for (u32 k = 0; k < 64; k++) GRAFICO_PALETA[C_CIELO + k] = k < 28 ? mezcla(h[2], h[1], k / 28.0f) : mezcla(h[1], h[0], (k - 28) / 35.0f);
    for (u32 m = 0; m < 7; m++) { u32 c = 0; for (u32 s = 0; s < 24; s += 8) c |= (MAT[m] >> s & 255) * (h[3] >> s & 255) / 255 << s;
        for (u32 g = 0; g < 5; g++) for (u32 k = 0; k < CUANTOS[g]; k++) GRAFICO_PALETA[g ? C_LEJOS + m * 14 + TONOS[g] + k : m * 8 + 8 + k] = mezcla(mezcla(mezcla(0x182048, c, 0.22f), c, ((float)k + (g ? 0.5f : 0)) / ((float)CUANTOS[g] - (g ? 0 : 1.0f))), h[2], neblina[g]); }
    for (u32 k = 0; k < 16; k++) { u32 c = mezcla(0x0C4C94, 0x38A8D8, k / 15.0f), l = 0; for (u32 s = 0; s < 24; s += 8) l |= (c >> s & 255) * (h[3] >> s & 255) / 255 << s; GRAFICO_PALETA[C_MAR + k] = mezcla(l, h[2], (float)(k * k) / 270.0f); }
    for (u32 k = 0; k < 8; k++) GRAFICO_PALETA[C_NUBE + k] = mezcla(mezcla(h[2], h[1], 0.4f), mezcla(h[3], 0xFFFFFF, 0.3f), k / 7.0f);
    for (u32 k = 0; k < 4; k++) GRAFICO_PALETA[C_SOL + k] = mezcla(mezcla(0xFFF4B0, 0xE8F0FF, noche), h[1], k * 0.22f);
    static const u32 FIJOS[8] = { 0, 0xFFFFFF, 0x080A10, 0x141C2C, 0x5088D8, 0xFFD840 }; for (u32 k = 0; k < 6; k++) GRAFICO_PALETA[k] = FIJOS[k];
    GRAFICO_PALETA[C_ESPUMA] = mezcla(0x58C0E8, h[2], 0.3f + noche * 0.4f); GRAFICO_PALETA[C_ESPUMA + 1] = mezcla(0x2C88C8, h[1], 0.3f + noche * 0.4f);
    float p = 0.5f + 0.5f * seno((float)cuadros * 0.05f); GRAFICO_PALETA[C_MAGMA] = mezcla(0xC82808, 0xF05010, p); GRAFICO_PALETA[C_MAGMA + 1] = mezcla(0xFFF080, 0xFFA020, p);
}

// ---- Pintar el mundo
static float dx_, dz_, inc, hor, alcance = 22; static s32 sel_x, sel_y, sel_z, put_x, put_y, put_z; static u32 nb[3][3], hay, op_luz; static s32 c_x, c_z;       // Hacia donde mira, su inclinacion y donde queda el horizonte
AQUI void punta(vert *v, const esquina *e, float h) {      // Una esquina de la columna, a esa altura
    h -= ojo_y; v->cx = e->cx; v->cz = e->cz; v->cy = h - inc * e->cz;
    if (e->cz < CERCA) { proyectar(v); return; }
    float y = hor - h * e->f; u32 o = e->o; v->x = e->x; v->y = y; v->ix = e->ix; v->iy = (s32)(y + 65536.5f) - 65536;
    if (y < 0) { o |= ARR; if (y < -32) o |= LEJOS_; } else if (y > 720) { o |= ABA; if (y > 752) o |= LEJOS_; }
    v->o = o;
}
AQUI void rincon(esquina *e, float cx, float cz) {
    e->cx = cx; e->cz = cz; if (cz < CERCA) return;
    float f = FOCO / cz, x = 640 + cx * f; u32 o = 0; e->f = f; e->x = x; e->ix = (s32)(x + 65536.0f) - 65536;
    if (x < 0) { o = IZQ; if (x < -48) o |= LEJOS_; } else if (x > 1280) { o = DER_; if (x > 1328) o |= LEJOS_; }
    e->o = o;
}
static void medio(vert *m, const vert *a, const vert *b) {
    m->cx = (a->cx + b->cx) * 0.5f; m->cy = (a->cy + b->cy) * 0.5f; m->cz = (a->cz + b->cz) * 0.5f; m->u = (a->u + b->u) * 0.5f; m->v = (a->v + b->v) * 0.5f; m->luz = (a->luz + b->luz) * 0.5f; proyectar(m);
}
static void cuadro(const vert *v, u32 op, u32 parte) {     // De cerca se parte: la textura se dobla menos
    if (v[0].o & v[1].o & v[2].o & v[3].o & 31) return;
    if (parte) {
        vert m[5], q[4]; for (u32 k = 0; k < 4; k++) medio(&m[k], &v[k], &v[(k + 1) & 3]); medio(&m[4], &v[0], &v[2]);
        for (u32 k = 0; k < 4; k++) { q[k] = v[k]; q[(k + 1) & 3] = m[k]; q[(k + 2) & 3] = m[4]; q[(k + 3) & 3] = m[(k + 3) & 3]; cuadro(q, op, parte - 1); }
    } else { cara(&v[0], &v[1], &v[2], op); cara(&v[0], &v[2], &v[3], op); }
}
static const u8 FACE_V[6][4] = { { 3, 7, 6, 2 }, { 0, 4, 5, 1 }, { 2, 6, 4, 0 }, { 7, 3, 1, 5 }, { 3, 2, 0, 1 }, { 6, 7, 5, 4 } };      // Arriba, abajo, -x, +x, -z, +z. Bits de cada esquina: x, y, z
static RAPIDO void lado(const esquina *e, s32 y, u32 f, u32 que, u32 lejos) {
    static const u8 TEX[10][3] = { { 0, 0, 0 }, { X_PASTO, X_TIERRA, X_LADO }, { X_TIERRA, X_TIERRA, X_TIERRA }, { X_PIEDRA, X_PIEDRA, X_PIEDRA }, { X_LADRILLO, X_LADRILLO, X_LADRILLO }, { X_MADERA, X_MADERA, X_TRONCO }, { X_HOJAS, X_HOJAS, X_HOJAS }, { X_ARENA, X_ARENA, X_ARENA }, { X_NIEVE, X_NIEVE, X_NIEVE }, { X_MAGMA, X_MAGMA, X_MAGMA } };
    static const float LUZ[6] = { 6.9f, 3.2f, 4.5f, 6.0f, 4.9f, 5.5f };
    u32 tx = TEX[que][f < 2 ? f : 2]; float t = tx < 24 ? 31.95f : 15.95f, luz = LUZ[f]; vert v[4];
    u32 s = f < 2 ? 1 : f == 2 || f == 4 ? 0 : 2; s32 h = sombra[COL(f == 2 || f == 3 ? c_x + (s32)s - 1 : c_x, f > 3 ? c_z + (s32)s - 1 : c_z)];
    if (f != 1 && y + (f == 0) < h) luz -= 1.7f;
    if (que == MAGMA) luz = 7;
    for (u32 k = 0; k < 4; k++) {
        u32 b = FACE_V[f][k], i = b & 1, j = b >> 2, a, c, d; punta(&v[k], &e[i | j << 1], (float)(y + (s32)(b >> 1 & 1)));
        float l = luz;
        if (lejos < 200 && que != MAGMA) {                 // Que tan encerrada esta la esquina: los tres bloques que la rodean
            s32 w = y + (s32)(b & 2) - 1; i *= 2; j *= 2;
            if (f < 2) { w = f ? y - 1 : y + 1; a = nb[i][1] >> w; c = nb[1][j] >> w; d = nb[i][j] >> w; }
            else if (f < 4) { a = nb[s][1] >> w; c = nb[s][j] >> y; d = nb[s][j] >> w; }
            else { a = nb[i][s] >> y; c = nb[1][s] >> w; d = nb[i][s] >> w; }
            l -= (float)(s32)(a & c & 1 ? 3 : (a & 1) + (c & 1) + (d & 1)) * 0.85f;
        }
        v[k].luz = l < 0.4f ? 0.4f : l; v[k].u = k == 1 || k == 2 ? t : 0.05f; v[k].v = k > 1 ? t : 0.05f;
    }
    u32 op = GPU_TEXTURA(tx, 32) - (tx < 24 ? 0 : T32) + (que == HOJAS ? GPU_TRANSPARENTE(0) : 0), parte = lejos < 3 ? 2 : lejos < 14;
    cuadro(v, op, parte);
    if (hay && y == sel_y && c_x == sel_x && c_z == sel_z) { for (u32 k = 0; k < 4; k++) { v[k].u = k == 1 || k == 2 ? 15.45f : 0.55f; v[k].v = k > 1 ? 15.45f : 0.55f; v[k].luz = 7; } cuadro(v, GPU_TEXTURA(X_MARCO, 32) - T32 + GPU_TRANSPARENTE(0), parte); }
}
static float tapa[161]; static u8 piso[1400]; static u32 vistas_n;
static RAPIDO void buscar(void) {                          // De cerca a lejos: cuales columnas se ven. tapa: hasta que renglon llega lo de enfrente, cada 8 puntos. piso: de ahi para abajo, la columna esta tapada
    u32 n = 0, fin_ = hasta[(u32)alcance]; s32 px = (s32)ojo_x, pz = (s32)ojo_z; float fx = (float)px - ojo_x, fz = (float)pz - ojo_z, lx = -dz_, lz = dx_;
    for (u32 k = 0; k < 161; k++) tapa[k] = 9999;
    u32 mar = (1u << MAR) - 1;
    for (u32 i = 0; i < fin_ && n < 1400; i++) {
        s32 x = px + tabla[i][0], z = pz + tabla[i][1]; if (!dentro(x, z)) continue;
        u32 m = lleno[COL(x, z)]; if (!(m >> (MAR - 1))) continue;
        float X = fx + (float)tabla[i][0], Z = fz + (float)tabla[i][1], cz = X * dx_ + Z * dz_, cx = X * lx + Z * lz, mz = cz + (dx_ + dz_) * 0.5f, mx = cx + (lx + lz) * 0.5f;
        if (mz < -0.8f || absf(mx) > mz * 0.7273f + 0.9f) continue;
        s32 p = 0;
        if (cz + menor(dx_, 0) + menor(dz_, 0) > 0.15f) {
            float xa = 9999, xb = -9999, fa = 9999, fb = 0;
            for (u32 k = 0; k < 4; k++) { float f = FOCO / (cz + (k & 1 ? dx_ : 0) + (k & 2 ? dz_ : 0)), sx = 640 + (cx + (k & 1 ? lx : 0) + (k & 2 ? lz : 0)) * f; xa = menor(xa, sx); xb = mayor(xb, sx); fa = menor(fa, f); fb = mayor(fb, f); }
            float h = (float)(1 + alto_bit(m)) - ojo_y, y = hor - h * (h > 0 ? fb : fa); if (y > 720) continue;
            s32 a = (s32)(mayor(xa, 0) * 0.125f), b = (s32)(menor(xb, 1279) * 0.125f), k = a;
            float fondo = 0; for (; k <= b; k++) fondo = mayor(fondo, tapa[k]);
            if (fondo <= y) continue;
            if (fondo < 720) { h = hor - fondo; p = (s32)(ojo_y + h / (h > 0 ? fb : fa)); if (p < 0) p = 0; }
            h = (float)bajo_bit(~(m | mar)) - ojo_y; y = hor - h * (h > 0 ? fa : fb);         // Lo que esta columna tapa: hasta donde es maciza
            if (xa > 0) a++;
            if (xb < 1279) b--;
            for (; a <= b; a++) tapa[a] = menor(tapa[a], y);
        }
        piso[n] = p; vistas[n++] = i;
    }
    vistas_n = n;
}
static RAPIDO void columnas(void) {                        // Y luego se pintan, de lejos a cerca
    esquina e[4]; s32 px = (s32)ojo_x, pz = (s32)ojo_z; float fx = (float)px - ojo_x, fz = (float)pz - ojo_z, lx = -dz_, lz = dx_;
    u32 n = vistas_n, banda = 5; float r2 = alcance * alcance; s32 ojo = (s32)ojo_y; u32 abajo = (2u << (ojo > 30 ? 30 : ojo)) - 1;
    while (n--) {
        u32 i = vistas[n]; s32 a = tabla[i][0], c = tabla[i][1]; u32 d2 = (u32)(a * a + c * c);
        float q = (float)(s32)d2 / r2; u32 b = q < 0.22f ? 0 : q < 0.38f ? 1 : q < 0.56f ? 2 : q < 0.78f ? 3 : 4;
        if (b != banda) { banda = b; cargar(GPU_LUGAR(DIBUJOS, 0, b * 8), GPU_LUCES, 256, 8); }
        c_x = px + a; c_z = pz + c; const u32 *l = &lleno[COL(c_x, c_z)]; u32 m = *l;
        for (u32 k = 0; k < 3; k++) for (u32 j = 0; j < 3; j++) nb[k][j] = l[((s32)k - 1) * (N + 2) + (s32)j - 1];
        float X = fx + (float)a, Z = fz + (float)c, cz = X * dx_ + Z * dz_, cx = X * lx + Z * lz;
        rincon(&e[0], cx, cz); rincon(&e[1], cx + lx, cz + dx_); rincon(&e[2], cx + lz, cz + dz_); rincon(&e[3], cx + lx + lz, cz + dx_ + dz_);
        u32 no = ~((1u << (piso[n] > MAR - 1 ? piso[n] : MAR - 1)) - 1), top = m & ~(m >> 1) & (abajo >> 1) & no, bot = m & ~(m << 1) & ~abajo & no, sx = a > 0 ? m & ~nb[0][1] & no : a < 0 ? m & ~nb[2][1] & no : 0, sz = c > 0 ? m & ~nb[1][0] & no : c < 0 ? m & ~nb[1][2] & no : 0;
        for (u32 r = (top | bot | sx | sz) & abajo, alta = (top | bot | sx | sz) & ~abajo; r | alta;) {        // Los de abajo del ojo, subiendo; luego los de arriba, bajando
            u32 y; if (r) { y = bajo_bit(r); r &= r - 1; } else { y = alto_bit(alta); alta &= ~(1u << y); }
            u32 que = bloque_[c_x][c_z][y >> 1] >> (y & 1) * 4 & 15;
            if (bot >> y & 1) lado(e, y, 1, que, d2);
            if (sx >> y & 1) lado(e, y, a > 0 ? 2 : 3, que, d2);
            if (sz >> y & 1) lado(e, y, c > 0 ? 4 : 5, que, d2);
            if (top >> y & 1) lado(e, y, 0, que, d2);
        }
    }
    if (banda) cargar(GPU_LUGAR(DIBUJOS, 0, 0), GPU_LUCES, 256, 8);
}
static RAPIDO void agua(s32 i, s32 j, s32 n, float s) {    // El brillo del agua en un cuadro de n x n, si ahi hay agua
    static const u8 Q[4] = { 1, 3, 2, 0 }; float X = (float)i - ojo_x, Z = (float)j - ojo_z, h = MAR - 0.15f - ojo_y; vert v[4]; u32 fuera = 31;
    for (u32 k = 0; k < 4; k++) {
        float x = X + (Q[k] & 1 ? n : 0), z = Z + (Q[k] & 2 ? n : 0); vert *w = &v[k];
        w->cx = z * dx_ - x * dz_; w->cz = x * dx_ + z * dz_; w->cy = h - inc * w->cz; w->u = (float)((i & 3) + (Q[k] & 1 ? n : 0)) * 8 + s; w->v = (float)((j & 3) + (Q[k] & 2 ? n : 0)) * 8 + s; w->luz = 7; proyectar(w); fuera &= w->o;
    }
    if (fuera) return;
    for (s32 x = i; x < i + n; x++) for (s32 z = j; z < j + n; z++) if (!dentro(x, z) || !(lleno[COL(x, z)] >> (MAR - 1) & 1)) { cuadro(v, GPU_TEXTURA(X_ESPUMA, 32) - T32 + GPU_TRANSPARENTE(0), 0); return; }
}
static void olas(void) {                                   // De lejos, de 4 en 4; de cerca, de uno en uno: la textura se dobla menos y no se pinta debajo de la playa
    s32 px = (s32)ojo_x >> 2, pz = (s32)ojo_z >> 2; float s = (float)(cuadros & 1023) * (1 / 32.0f);
    for (s32 i = px - 4; i <= px + 4; i++) for (s32 j = pz - 4; j <= pz + 4; j++) {
        if (i < px - 1 || i > px + 1 || j < pz - 1 || j > pz + 1) agua(i * 4, j * 4, 4, s);
        else for (s32 k = 0; k < 16; k++) agua(i * 4 + (k & 3), j * 4 + (k >> 2), 1, s);
    }
}
static void pega(u32 o, s32 x, s32 y, s32 w, s32 h, u32 n) {          // Una copia que puede asomarse, con cada punto de n x n
    s32 a = x < 0 ? (-x + (s32)n - 1) / (s32)n : 0, c = y < 0 ? (-y + (s32)n - 1) / (s32)n : 0; x += a * n; y += c * n; w -= a; h -= c;
    if (x + w * (s32)n > ANCHO) w = (ANCHO - x) / (s32)n;
    if (w > 0 && h > 0 && y < ALTO) copiar(o + a + c * 2048, GPU_LUGAR(pag, x, y), w, h, GPU_TRANSPARENTE(0) | GPU_ESCALA(n));
}
static void cielo(void) {
    s32 h = (s32)hor; if (h > ALTO) h = ALTO;
    for (s32 k = 0, y = (s32)hor; y > 0; k++, y -= 14) { s32 a = y - 14 < 0 || k > 62 ? 0 : y - 14, b = y > h ? h : y; if (b > a) llenar(GPU_LUGAR(pag, 0, a), ANCHO, b - a, C_CIELO + (k > 63 ? 63 : k)); if (!a) break; }
    if (noche > 0.3f) for (u32 k = 0; k < 90; k++) {        // Estrellas, a lo lejos
        u32 r = revuelve(k, 7); s32 x = (s32)(r % 5529) - (s32)(giro * FOCO) % 5529, y = (s32)hor - 40 - (s32)(r >> 16) % 900; if (x < 0) x += 5529;
        if (x < ANCHO - 2 && y > 0 && y < ALTO && ((cuadros >> 4) + k) % 9) llenar(GPU_LUGAR(pag, x, y), 2, 2, C_BLANCO);
    }
    for (u32 k = 0; k < 8; k++) {                          // El sol (o la luna) y siete nubes, cada quien en su rumbo
        float r = k ? (float)k * 0.9f + (float)(cuadros & 0xFFFF) * 0.00006f : 0.785f, d = coseno(r) * dx_ + seno(r) * dz_, l = seno(r) * dx_ - coseno(r) * dz_;
        if (d < 0.4f) continue;
        s32 x = 640 + (s32)(l / d * FOCO), y = (s32)(hor - FOCO * (k ? 0.24f + 0.09f * (float)(k & 3) : 0.55f) / d);
        s32 w = k ? 160 : 64, i = x - w < 0 ? 0 : (x - w) >> 3, f = x + w > ANCHO ? ANCHO / 8 : (x + w) >> 3, h_ = y + (k ? 50 : 64); while (i < f && tapa[i] <= (float)(h_ - 2 * (k ? 50 : 64))) i++;
        if (i >= f) continue;                              // La tapan los cerros
        if (!k) pega(GPU_LUGAR(DIBUJOS, 0, 560), x - 64, y - 64, 128, 128, 1); else pega(GPU_LUGAR(DIBUJOS, 0, 700 + (k & 1) * 64), x - 160, y - 50, 160, 50, 2);
    }
    float d = 140; for (u32 k = 0; k < 16 && h < ALTO; k++, d *= 0.79f) {      // El mar: de lejos es del color del horizonte
        s32 y = k == 15 ? ALTO : (s32)(hor + (ojo_y - MAR) * FOCO / d); if (y > ALTO) y = ALTO;
        if (y > h) { llenar(GPU_LUGAR(pag, 0, h), ANCHO, y - h, C_MAR + 15 - k); h = y; }
    }
}

// ---- El juego
enum { TROZOS = 40 };
static struct { float x, y, z, vx, vy, vz; u8 color, vida; } trozo[TROZOS];
static const u8 CUAL[8] = { PASTO, TIERRA, PIEDRA, LADRILLO, TRONCO, HOJAS, ARENA, MAGMA }, ICONO[8] = { 1, 2, 3, 8, 6, 4, 9, 10 };
static u32 elegido = 3, rotos, puestos; static u8 piloto = 1, k_ade, k_lado, k_giro, k_mira, k_sube; static s8 s_ade, s_lado, s_giro, s_mira, s_sube;
static void camara(void) {
    mira = entre(mira, -1.0f, 0.75f); dx_ = coseno(giro); dz_ = seno(giro); inc = seno(mira) / coseno(mira); hor = 360 + inc * FOCO; ojo_y = pie_y + 1.6f; op_luz = 0;
    float px = ojo_x, py = ojo_y, pz = ojo_z, c = coseno(mira) * 0.05f, sy = seno(mira) * 0.05f; s32 lx = (s32)px, ly = (s32)py, lz = (s32)pz; hay = 0;      // A que bloque le apunta, hasta 6 de distancia
    for (u32 k = 0; k < 120; k++) {
        px += dx_ * c; py += sy; pz += dz_ * c; s32 x = (s32)px, y = (s32)py, z = (s32)pz; if (x == lx && y == ly && z == lz) continue;
        if (y < MAR) break;
        if (ver(x, y, z)) { sel_x = x; sel_y = y; sel_z = z; put_x = lx; put_y = ly; put_z = lz; hay = 1; break; }
        lx = x; ly = y; lz = z;
    }
}
// Lo que se oye. Voces: 0, la melodia; 1, los acordes, nota por nota; de la 4 a la 6, los efectos
static void tocar_musica(u32 si) {
    musica(0, si ? "o5f+6a2" "e4d4" "f+8" "r4<a2b2>" "d4f+4" "b6a2" "g4f+2e2" "e8" "a6f+2" "d4g4" "f+6e2" "c+4e4" "d4<b4>" "g4e4" "e4f+2e2" "d8" : 0, ONDA_SENO, 80, 330);
#define RE  "d2a2>f+4<"
#define SOL "<g2>d2b4"
#define SIM "<b2>f+2>d4<"
#define LA  "<a2>e2>c+4<"
#define MIM "e2b2>g4<"
    musica(1, si ? "o3" RE SOL SIM LA RE SOL MIM LA RE SOL SIM LA SOL MIM LA RE : 0, ONDA_TRIANGULO, 50, 330);
}
static void romper(void) {
    if (!hay) return;
    sonar(5, ONDA_RUIDO, 88, 130, 190, -20); sonar(6, ONDA_TRIANGULO, 50, 130, 110, -12);
    u32 q = ver(sel_x, sel_y, sel_z); static const u8 COLOR[10] = { 0, 8, 16, 24, 24, 32, 40, 48, 56, 154 };
    for (u32 k = 0; k < 12; k++) { typeof(trozo[0]) *t = &trozo[(rotos * 12 + k) % TROZOS]; t->x = (float)sel_x + azar(); t->y = (float)sel_y + azar(); t->z = (float)sel_z + azar(); t->vx = (azar() - 0.5f) * 0.1f; t->vz = (azar() - 0.5f) * 0.1f; t->vy = azar() * 0.13f; t->vida = 30 + (rand_u32() & 15); t->color = q == MAGMA ? C_MAGMA + (k & 1) : COLOR[q] + 3 + (k & 3); }
    poner(sel_x, sel_y, sel_z, AIRE); rotos++; sombrear();
}
static void colocar(void) {
    if (!hay || !dentro(put_x, put_z) || put_y > 30 || (absf((float)put_x + 0.5f - ojo_x) < 0.75f && absf((float)put_z + 0.5f - ojo_z) < 0.75f && (float)put_y < pie_y + 1.7f && (float)put_y > pie_y - 1)) return;
    sonar(5, ONDA_RUIDO, 76, 60, 50, 0); sonar(6, ONDA_TRIANGULO, 57, 190, 80, -8); poner(put_x, put_y, put_z, CUAL[elegido]); puestos++; sombrear();
}
static u32 libre(float x, float y, float z) {
    for (u32 k = 0; k < 12; k++) { s32 i = (s32)(x + (k & 1 ? 0.26f : -0.26f)), j = (s32)(z + (k & 2 ? 0.26f : -0.26f)), h = (s32)(y + (float)(k >> 2) * 0.8f); if (h > 31) continue; if (!dentro(i, j) || lleno[COL(i, j)] >> h & 1) return 0; }
    return 1;
}
static void guiar(void) {                                  // El piloto: de siete rumbos toma el que tenga mas camino por delante, y salta los escalones
    static float rumbo; static s32 espera;
    if (--espera < 0) {
        float mejor = -99; espera = 25;
        for (s32 k = -4; k < 5; k++) {
            float a = giro + (float)k * 0.42f, x = ojo_x, z = ojo_z, p = -absf((float)k) * 0.7f + azar(); s32 h = (s32)(pie_y + 0.1f);
            for (u32 i = 0; i < 9; i++) { x += coseno(a) * 0.8f; z += seno(a) * 0.8f; s32 y = alto((s32)x, (s32)z); if (!dentro((s32)x - 1, (s32)z - 1) || !dentro((s32)x + 1, (s32)z + 1) || y <= MAR) break; if (!vuela && (y > h + 1 || y < h - 4)) break; h = y; p += 1; }
            if (p > mejor) { mejor = p; rumbo = a; }
        }
        if (mejor < 1.5f) rumbo = giro + 2.4f;
    }
    float d = rumbo - giro; if (absf(d) > 0.02f) giro += entre(d, -0.035f, 0.035f);
    mira += (-0.16f + 0.10f * seno((float)cuadros * 0.012f) - (vuela ? 0.25f : 0) - mira) * 0.05f; v_ade += ((absf(d) < 0.5f ? 0.07f : 0.02f) - v_ade) * 0.1f;
    s32 x = (s32)(ojo_x + dx_ * 0.7f), z = (s32)(ojo_z + dz_ * 0.7f);
    if (vuela) pie_y += ((float)alto(x, z) + 5 - pie_y) * 0.03f; else if (suelo && !libre(ojo_x + dx_ * 0.5f, pie_y + 0.05f, ojo_z + dz_ * 0.5f)) { sube = 0.2f; suelo = 0; }
}
static void mover(void) {
    float a = 0, l = 0, g = 0, m = 0;
    if (piloto) guiar();
    else {
        if (k_ade) { k_ade--; a = s_ade; } if (k_lado) { k_lado--; l = s_lado; } if (k_giro) { k_giro--; g = s_giro; } if (k_mira) { k_mira--; m = s_mira; }
        v_ade += (a * 0.09f - v_ade) * 0.2f;
    }
    v_lado += (l * 0.08f - v_lado) * 0.2f; v_giro += (g * 0.034f - v_giro) * 0.25f; v_mira += (m * 0.022f - v_mira) * 0.25f; giro += v_giro; mira += v_mira;
    if (giro > 3.1416f) giro -= 6.2832f;
    if (giro < -3.1416f) giro += 6.2832f;
    float vx = dx_ * v_ade - dz_ * v_lado, vz = dz_ * v_ade + dx_ * v_lado;
    if (vuela) { vx *= 1.8f; vz *= 1.8f; }
    static float anda; if (suelo && !vuela) anda += absf(vx) + absf(vz);
    if (anda > 1.7f) { anda = 0; if (pie_y < MAR) sonar(4, ONDA_RUIDO, 96, 40, 260, -14); else sonar(4, ONDA_RUIDO, 76 + azar() * 6, 46, 70, -8); }     // Los pasos; en el agua, chapotea
    if (libre(ojo_x + vx, pie_y, ojo_z)) ojo_x += vx;
    if (libre(ojo_x, pie_y, ojo_z + vz)) ojo_z += vz;
    if (vuela) { if (k_sube) { k_sube--; float y = pie_y + (float)s_sube * 0.1f; if (y < 34 && libre(ojo_x, y, ojo_z)) pie_y = y; } }
    else {
        sube = mayor(sube - 0.0125f, -0.5f); float y = pie_y + sube;
        if (libre(ojo_x, y, ojo_z)) { pie_y = y; suelo = 0; } else { if (sube < -0.1f) sonar(4, ONDA_TRIANGULO, 45, 150, 100, -10); if (sube < 0) { pie_y = (float)(s32)(y + 1) + 0.001f; suelo = 1; } sube = 0; }
    }
    if (pie_y < MAR - 1.1f) { pie_y = MAR - 1.1f; sube = 0; suelo = 1; }                // Flota: los ojos nunca quedan bajo el agua
    for (u32 k = 0; k < TROZOS; k++) if (trozo[k].vida) { trozo[k].vida--; trozo[k].x += trozo[k].vx; trozo[k].y += trozo[k].vy; trozo[k].z += trozo[k].vz; trozo[k].vy -= 0.008f; }
}
static void teclas(void) {                                 // Una terminal no avisa cuando sueltas una tecla: cada una dura un rato
    static u8 escape;
    while (UART_ESTADO & 2) {
        u32 c = UART_DATO; rng ^= c << 9 ^ leer_csr(mcycle); if (!rng) rng = 1;
        if (escape == 1) { escape = c == '[' ? 2 : 0; continue; }
        if (escape == 2) { escape = 0; if (c < 'A' || c > 'D') continue; c = "wsda"[c - 'A']; }
        if (c == 27) { escape = 1; continue; }
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == 'p') { piloto ^= 1; continue; }
        if (c == 't') { vuela ^= 1; sube = 0; continue; }
        if (c == 'n') { while (entra != sale) {} gpu_esperar(); nueva_isla(); continue; }
        if (c >= '1' && c <= '8') { elegido = c - '1'; sonar(6, ONDA_SENO, 79, 60, 50, 0); continue; }
        if (c == 'm') { static u8 sin; sin ^= 1; tocar_musica(!sin); continue; }
        if (c == 'w' || c == 's') { s_ade = c == 'w' ? 1 : -1; k_ade = k_ade ? 9 : 16; }
        else if (c == 'a' || c == 'd') { s_giro = c == 'd' ? 1 : -1; k_giro = k_giro ? 6 : 8; if (k_ade) k_ade = 24; }
        else if (c == 'q' || c == 'z') { s_lado = c == 'z' ? 1 : -1; k_lado = k_lado ? 9 : 14; }
        else if (c == 'i' || c == 'k') { s_mira = c == 'i' ? 1 : -1; k_mira = k_mira ? 6 : 8; if (k_ade) k_ade = 24; }
        else if (c == ' ') { if (vuela) { s_sube = 1; k_sube = 9; } else if (suelo) { sube = 0.2f; suelo = 0; } if (k_ade) k_ade = 45; }        // Al apretar otra tecla, Windows deja de repetir la de caminar
        else if (c == 'c') { s_sube = -1; k_sube = 9; }
        else if (c == 'f') romper(); else if (c == 'b') colocar(); else continue;
        piloto = 0;
    }
}
static void texto(s32 x, s32 y, const char *s, u32 tam, u32 t) { for (; *s; s++, x += 6 * tam) if (*s > ' ') for (u32 k = 0; k < 2; k++) copiar(GPU_LUGAR(DIBUJOS, (*s - 32) * 8, 520 + (k ? t : 2) * 8), GPU_LUGAR(pag, x + (k ? 0 : 2), y + (k ? 0 : 2)), 5, 8, GPU_TRANSPARENTE(0) | GPU_ESCALA(tam)); }
static void numero(s32 x, s32 y, u32 n) { char b[5]; b[4] = 0; for (u32 k = 4; k--; n /= 10) b[k] = '0' + n % 10; texto(x, y, b, 3, 0); }
static void encima(void) {
    for (u32 k = 0; k < TROZOS; k++) if (trozo[k].vida) {
        float x = trozo[k].x - ojo_x, z = trozo[k].z - ojo_z, cz = x * dx_ + z * dz_; if (cz < 0.3f) continue;
        float f = FOCO / cz; s32 sx = (s32)(640 + (z * dx_ - x * dz_) * f), sy = (s32)(hor - (trozo[k].y - ojo_y) * f), w = (s32)(f * 0.09f) + 1; if (sx > 0 && sy > 0 && sx + w < ANCHO && sy + w < ALTO) llenar(GPU_LUGAR(pag, sx, sy), w, w, trozo[k].color);
    }
    u32 c = hay ? C_ORO : C_BLANCO; llenar(GPU_LUGAR(pag, 629, 359), 23, 3, C_NEGRO); llenar(GPU_LUGAR(pag, 639, 349), 3, 23, C_NEGRO); llenar(GPU_LUGAR(pag, 630, 360), 21, 1, c); llenar(GPU_LUGAR(pag, 640, 350), 1, 21, c);
    llenar(GPU_LUGAR(pag, 352, 622), 576, 76, C_PANEL); llenar(GPU_LUGAR(pag, 352, 622), 576, 2, C_BORDE); llenar(GPU_LUGAR(pag, 354 + elegido * 72, 624), 68, 72, C_ORO);
    for (u32 k = 0; k < 8; k++) { u32 t = ICONO[k]; copiar(GPU_LUGAR(DIBUJOS, 0, 64 + t * 32), GPU_LUGAR(pag, 356 + k * 72, 628), t < 6 ? 32 : 16, t < 6 ? 32 : 16, GPU_ESCALA(t < 6 ? 2 : 4)); }
    texto(24, 20, "VOXEL", 4, 1); if (piloto) texto(160, 28, "PILOTO", 3, 0); if (vuela) texto(290, 28, "VUELO", 3, 0);
    texto(960, 28, "ROTOS", 3, 1); numero(1060, 28, rotos); texto(1140, 28, "+", 3, 1); numero(1170, 28, puestos);
}
int main(void) {
    grafico_esperar(); video_modo(1); rng = AZAR | 1; preparar(); nueva_isla();
    escribir_csr(mtvec, (u32)pasar); escribir_csr(mie, 1 << 16); poner_csr(mstatus, 8); TIMER_PERIODO = 1200; GRAFICO_ESCALA = 1; tocar_musica(1);
    pantalla_formato(90, 1, 0, 0); pantalla_lugar(280, ALTO - 18); pantalla_cursor(0, 0);
    for (const char *s = "WASD andar  I/K mirar  F romper  B poner  1-8 cual  T volar  P piloto  N isla  M musica"; *s; s++) pantalla_car(*s);
    for (u32 pasos = 1, pedidos = 0, pagados = 0;;) {
        teclas(); for (u32 k = 0; k < pasos; k++) { camara(); mover(); } camara();
        if (cuadros % 6 == 0) colorear();
        buscar(); cielo(); olas(); columnas(); encima();
        DISPLAY = bcd(rotos * 1000 + puestos); LEDS = 1u << (elegido & 3);
        u32 *p = hueco(2); p[0] = 8; p[1] = pag; lista_ya(p + 2); pag = pag % 3 + 1; pedidos++; cuadros++;
        while (pedidos - hechos > 1) {}                    // A lo mas un cuadro adelantado
        pasos = 1 + tardes - pagados; pagados += pasos - 1; if (pasos > 5) pasos = 5;
        if (tarda > 850000) alcance -= tarda > 900000 ? 0.4f : 0.1f; else if (tarda < 800000) alcance += 0.04f;       // Si va justo, se ve menos lejos; si sobra, mas
        alcance = entre(alcance, 15, ALCANCE);
    }
}
