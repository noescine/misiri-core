// raytracer: cinco esferas sobre un piso de cuadros, con sombras, brillos y reflejos, en 1920 x 1080 puntos.
//
// A y D o flechas: rodearlas     W y S: subir y bajar     E y R: acercarse y alejarse     L: mover la luz     Q: terminar
//
// Es 3D sin triángulos: de cada punto sale un rayo, y el núcleo (con su punto flotante) busca con qué choca, si ahí llega
// la luz y qué se refleja. Buscar es lo que más cuesta, así que antes de empezar se calcula en qué rectángulo de la
// pantalla cae cada esfera, en cuál su reflejo en el piso, y en cuál del piso su sombra: afuera de ellos no se busca.
// Primero sale en cuadros grandes, que llena gpu, y luego completa; una tecla interrumpe: así se puede mover la cámara
// aunque la imagen completa tarde. Y donde todo cambia suave se traza un rayo de cada 16: fina() dice cómo.
// La paleta son los 252 colores que más hacen falta en esta escena, que escoge al empezar con unos rayos de prueba.
#include "misiri.h"

enum { ANCHO = 1920, ALTO = 1080, REBOTES = 3, N_ESF = 5 };
#define FOCO 1067.0f                                 // De lado a lado se ven 84 grados
#define PISO (-1.0f)

typedef struct { float x, y, z; } Vec3;
typedef struct { Vec3 centro; float radio; Vec3 color; float reflejo; } Esfera;

static const Esfera escena[N_ESF] = {                // Todas tocan el piso
    { { -1.70f, -0.25f,  0.10f }, 0.75f, { 0.08f, 0.22f, 0.95f }, 0.25f },
    { {  0.05f, -0.05f,  0.90f }, 0.95f, { 0.85f, 0.88f, 0.92f }, 0.70f },  // Casi un espejo
    { {  1.65f, -0.30f, -0.10f }, 0.70f, { 0.95f, 0.10f, 0.08f }, 0.25f },
    { { -0.45f, -0.65f, -0.75f }, 0.35f, { 0.98f, 0.62f, 0.05f }, 0.20f },
    { {  0.60f, -0.72f, -1.05f }, 0.28f, { 0.10f, 0.80f, 0.22f }, 0.20f }
};
static Vec3 camara, luz, der, arr, fre;              // der, arr y fre: hacia la derecha, arriba y el frente de la cámara
typedef struct { s32 x0, x1, y0, y1; } Caja;
static Caja directa[N_ESF], espejo[N_ESF];           // Dónde cae cada esfera en la pantalla, y dónde su reflejo en el piso
static float sombra[N_ESF][4];                       // Y su sombra, en el piso
static Vec3 desde[N_ESF]; static float resto[N_ESF]; // De cada centro a la cámara, y esa distancia al cuadrado menos el radio al cuadrado
static u32 rayos;

static inline Vec3 suma(Vec3 a, Vec3 b) { return (Vec3){ a.x + b.x, a.y + b.y, a.z + b.z }; }
static inline Vec3 resta(Vec3 a, Vec3 b) { return (Vec3){ a.x - b.x, a.y - b.y, a.z - b.z }; }
static inline Vec3 por(Vec3 a, float s) { return (Vec3){ a.x * s, a.y * s, a.z * s }; }
static inline Vec3 mas(Vec3 a, Vec3 b, float s) { return (Vec3){ a.x + b.x * s, a.y + b.y * s, a.z + b.z * s }; }
static inline float punto(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec3 unitario(Vec3 v) { return por(v, 1.0f / __builtin_sqrtf(punto(v, v))); }

static inline Vec3 cielo(float dy) { float k = dy > 0.6f ? 1 : dy < 0 ? 0 : dy * (1 / 0.6f); return (Vec3){ 0.72f - 0.60f * k, 0.84f - 0.54f * k, 1.0f - 0.25f * k }; }

// La esfera más cercana, menos la "de", que toca el rayo (o, d); -1 si ninguna. Deja la distancia en choque
static float choque;
static __attribute__((noinline)) s32 buscar(Vec3 o, Vec3 d, s32 de) {
    s32 cual = -1; float t = 1e9f;
    for (s32 i = 0; i < N_ESF; i++) {
        if (i == de) continue;
        const Esfera *e = &escena[i]; Vec3 oc = resta(o, e->centro); float b = punto(oc, d);
        if (b >= 0) continue;                        // Queda atrás
        float disc = b * b - punto(oc, oc) + e->radio * e->radio;
        if (disc > 0) { float s = -b - __builtin_sqrtf(disc); if (s < t) { t = s; cual = i; } }
    }
    choque = t;
    return cual;
}

// El color que ve el rayo d de la cámara. cual: la esfera con la que choca, a t, o -1. solo_cielo: en el piso no se refleja ninguna
// La clave dice todo lo que tocó: dos puntos con la misma ven las mismas cosas. Si lo primero fue el piso, falta sumar
// el color del cuadro por mosaico: así la luz del piso se puede repartir, y cada punto escoge si es claro u oscuro
static const Vec3 CUADRO[2] = { { 0.16f, 0.12f, 0.14f }, { 0.90f, 0.84f, 0.74f } };
static u32 clave; static float mosaico;
static __attribute__((noinline)) Vec3 trazar(Vec3 d, s32 cual, float t, u32 solo_cielo) {
    Vec3 color = { 0, 0, 0 }, o = camara; float peso = 1; u32 k = 1; mosaico = 0;
    for (u32 r = 0; ; r++) {
        Vec3 p, n, u, base; float reflejo;
        rayos++;
        if (cual >= 0) {
            const Esfera *e = &escena[cual];
            p = mas(o, d, t); n = por(resta(p, e->centro), 1.0f / e->radio); u = mas(d, n, -2 * punto(d, n)); base = e->color; reflejo = e->reflejo; k = k * 512 + cual;
        } else if (d.y < -0.001f) {                  // El piso: cuadros de 1 x 1, que a lo lejos se pierden en el cielo
            t = (PISO - o.y) / d.y; p = mas(o, d, t); p.y = PISO; n = (Vec3){ 0, 1, 0 }; u = (Vec3){ d.x, -d.y, d.z };
            float lejos = 1.0f / (1.0f + 0.006f * t * t); u32 x = (s32)(p.x + 1000.0f), z = (s32)(p.z + 1000.0f);
            base = CUADRO[(x ^ z) & 1]; k = k * 512 + (r ? (x & 15) * 16 + (z & 15) + 16 : 16);
            color = mas(color, cielo(0), peso * (1 - lejos)); peso *= lejos; reflejo = 0.28f;
        } else { color = mas(color, cielo(d.y), peso); k *= 512; break; }

        Vec3 l = resta(luz, p); float d2 = punto(l, l), inv = 1.0f / __builtin_sqrtf(d2), nl = punto(n, l) * inv, brillo = 0, claro = 0.14f;
        if (nl > 0) {
            u32 tapa = cual >= 0;                    // En el piso solo hay que buscar adentro del rectángulo de alguna sombra
            for (u32 i = 0; i < N_ESF && !tapa; i++) tapa = p.x > sombra[i][0] && p.x < sombra[i][1] && p.z > sombra[i][2] && p.z < sombra[i][3];
            if (tapa) tapa = buscar(p, por(l, inv), cual) >= 0;
            if (!tapa) {
                claro += 0.9f * nl;
                float b = punto(u, l) * inv;         // El brillo: qué tan de frente rebota hacia la luz, a la 64
                if (b > 0.9f) { b *= b; b *= b; b *= b; b *= b; b *= b; brillo = b * b * 0.8f * peso; }
            } else k += 256;
        }
        float propio = peso * claro * (1 - reflejo);
        if (!r && cual < 0) { mosaico = propio; propio = 0; }
        color.x += base.x * propio + brillo; color.y += base.y * propio + brillo; color.z += base.z * propio + brillo;
        peso *= reflejo;
        if (peso < 0.08f || r == REBOTES - 1) { color = mas(color, cielo(u.y), peso); break; }       // Tan tenue, no se distingue del cielo
        cual = r == 0 && solo_cielo ? -1 : buscar(p, u, cual); t = choque;
        o = p; d = u;
    }
    clave = k;
    return color;
}

// Entre qué pendientes se ve un círculo de radio r, con el centro a x de lado y z de frente
static void tangentes(float x, float z, float r, float *a, float *b) {
    float q = 1.0f / (z * z - r * r), s = r * __builtin_sqrtf(x * x + z * z - r * r); *a = (x * z - s) * q; *b = (x * z + s) * q;
}
static Caja caja(Vec3 c, float r) {
    Vec3 v = resta(c, camara); float x = punto(v, der), y = punto(v, arr), z = punto(v, fre), a, b, e, f;
    if (z < r + 0.05f) return (Caja){ 0, ANCHO, 0, ALTO };
    tangentes(x, z, r, &a, &b); tangentes(y, z, r, &e, &f);
    return (Caja){ (s32)(ANCHO / 2 + a * FOCO) - 1, (s32)(ANCHO / 2 + b * FOCO) + 2, (s32)(ALTO / 2 - f * FOCO) - 1, (s32)(ALTO / 2 - e * FOCO) + 2 };
}

static u16 grados[1024];                             // De la luz de un canal a su nivel, de 0 a 31, en 1/256: con gama 2, la raíz
static union { u16 cuantos[32768]; u8 color[32768]; } cubo;             // Por cada rojo, verde y azul de 5 bits: cuántas veces salió, y luego su lugar en la paleta
typedef struct { s32 r, v, a; } Tono;
typedef struct { u32 clave, piso; Tono t[2]; } Muestra; // En el piso, el tono si el cuadro es oscuro y si es claro
static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static inline s32 grado(float v) { u32 k = (u32)(s32)(v * 1023.0f); return grados[k > 1023 ? 1023 : k]; }
static inline u32 paleta(s32 r, s32 v, s32 a, u32 t) { return cubo.color[((r + t) >> 12) << 10 | ((v + t) >> 12) << 5 | (a + t) >> 12]; }      // En 1/4096, con el tramado

static u32 m0, m1;                                   // Las esferas y los reflejos que pasan por este renglón
static void renglon(u32 y) {
    m0 = m1 = 0;
    for (u32 i = 0; i < N_ESF; i++) { m0 |= ((s32)y >= directa[i].y0 && (s32)y < directa[i].y1) << i; m1 |= ((s32)y >= espejo[i].y0 && (s32)y < espejo[i].y1) << i; }
}
static Muestra mirar(u32 x, u32 y) {
    Vec3 d = unitario(mas(mas(fre, arr, (ALTO / 2 - 0.5f - (float)(s32)y) * (1 / FOCO)), der, ((float)(s32)x - (ANCHO / 2 - 0.5f)) * (1 / FOCO))); float t = 1e9f; s32 cual = -1; u32 refleja = 0;
    for (u32 m = m0, i = 0; m; m >>= 1, i++) if (m & 1 && (s32)x >= directa[i].x0 && (s32)x < directa[i].x1) {
        float q = punto(desde[i], d), disc = q * q - resto[i];
        if (disc > 0) { float w = -q - __builtin_sqrtf(disc); if (w < t) { t = w; cual = i; } }
    }
    if (cual < 0) for (u32 m = m1, i = 0; m; m >>= 1, i++) refleja |= m & 1 && (s32)x >= espejo[i].x0 && (s32)x < espejo[i].x1;
    Vec3 c = trazar(d, cual, t, cual < 0 && !refleja);
    Muestra m; m.clave = clave; m.piso = mosaico != 0;
    for (u32 k = 0; k <= m.piso; k++) { Vec3 e = mas(c, CUADRO[k], mosaico); m.t[k] = (Tono){ grado(e.x), grado(e.y), grado(e.z) }; }
    return m;
}
// Por un renglón, el piso avanza parejo: dónde empieza y cuánto por punto, con 21 bits de fracción: si se pasa, se pierden vueltas pares
static s32 px, pz, dx, dz;
static void baldosas(u32 y) {
    float h = (ALTO / 2 - 0.5f - (float)(s32)y) * (1 / FOCO), t = fre.y + arr.y * h; if (t > -0.004f) return;       // Tan lejos ya es del color del cielo
    t = (PISO - camara.y) / t * (1 << 21); Vec3 d = mas(mas(fre, arr, h), der, -(ANCHO / 2 - 0.5f) * (1 / FOCO));
    px = (s32)(d.x * t) + (s32)(camara.x * (1 << 21)); pz = (s32)(d.z * t) + (s32)(camara.z * (1 << 21)); dx = (s32)(der.x * (1 / FOCO) * t); dz = (s32)(der.z * (1 / FOCO) * t);
}
#define CLARO(x) ((u32)((px + (s32)(x) * dx) ^ (pz + (s32)(x) * dz)) >> 21 & 1)
static inline u32 pinta(const Muestra *m, u32 x, u32 t) { const Tono *k = &m->t[m->piso ? CLARO(x) : 0]; return paleta(k->r << 4, k->v << 4, k->a << 4, t << 8); }

// De prisa: un rayo por cada cuadro de s x s. 0 si llegó una tecla
static u32 gruesa(u32 s) {
    for (u32 y = 0; y < ALTO; y += s) {
        if (UART_ESTADO & 2) return 0;
        renglon(y); baldosas(y);
        for (u32 x = 0; x < ANCHO; x += s) { Muestra m = mirar(x, y); gpu_llenar(GPU_LUGAR(0, x, y), s, s, pinta(&m, x, BAYER[(y / s & 3) * 4 + (x / s & 3)])); }
    }
    return 1;
}
// Completa: un rayo en cada esquina de una malla de 4 x 4. Si las cuatro ven lo mismo, el color de adentro se reparte entre ellas; si no, un rayo por punto
static u32 fina(void) {
    static Muestra malla[2][ANCHO / 4 + 1]; static u32 franja[4][ANCHO / 4];
    for (u32 y = 0; y <= ALTO; y += 4) {
        if (UART_ESTADO & 2) return 0;
        Muestra *a = malla[~(y / 4) & 1], *b = malla[y / 4 & 1];           // La de arriba, que ya estaba, y la de abajo
        renglon(y);
        for (u32 x = 0; x <= ANCHO / 4; x++) b[x] = mirar(x * 4, y);
        if (!y) continue;
        for (u32 j = 0; j < 4; j++) {
            renglon(y - 4 + j); baldosas(y - 4 + j); const u8 *t = &BAYER[j * 4];
            for (u32 x = 0; x < ANCHO / 4; x++) {
                const Muestra *p = &a[x], *q = &b[x]; u32 w = 0;
                if (p[0].clave == p[1].clave && p[0].clave == q[0].clave && p[0].clave == q[1].clave) {
                    s32 c[2][6];
                    for (u32 k = 0; k <= p->piso; k++) {
                        #define ENTRE(n, canal) c[k][n] = p[0].t[k].canal * (4 - j) + q[0].t[k].canal * j; c[k][n + 3] = p[1].t[k].canal * (4 - j) + q[1].t[k].canal * j - c[k][n]; c[k][n] *= 4
                        ENTRE(0, r); ENTRE(1, v); ENTRE(2, a);
                    }
                    for (u32 i = 0; i < 4; i++) { const s32 *e = c[p->piso ? CLARO(x * 4 + i) : 0]; w = w >> 8 | paleta(e[0] + (s32)i * e[3], e[1] + (s32)i * e[4], e[2] + (s32)i * e[5], t[i] << 8) << 24; }
                } else for (u32 i = 0; i < 4; i++) { Muestra m; if (i | j) m = mirar(x * 4 + i, y - 4 + j); w = w >> 8 | pinta(i | j ? &m : p, x * 4 + i, t[i]) << 24; }
                franja[j][x] = w;
            }
            grafico_renglon(0, y - 4 + j, (const u8 *)franja[j], ANCHO);
        }
    }
    return 1;
}

static float seno(float a) { a *= 0.15915494f; a -= (float)(s32)(a < 0 ? a - 0.5f : a + 0.5f); float y = a * (8 - 16 * __builtin_fabsf(a)); return y * (0.775f + 0.225f * __builtin_fabsf(y)); }

static void apuntar(float giro, float alto, float lejos, float hora) {       // Pone la cámara y la luz, y calcula los rectángulos
    camara = (Vec3){ lejos * seno(giro + 1.5708f), alto, lejos * seno(giro) }; luz = (Vec3){ 6 * seno(hora + 1.5708f), 6.0f, 6 * seno(hora) - 3 };
    fre = unitario(resta((Vec3){ 0, -0.45f, 0 }, camara)); der = unitario((Vec3){ fre.z, 0, -fre.x }); arr = (Vec3){ fre.y * der.z - fre.z * der.y, fre.z * der.x - fre.x * der.z, fre.x * der.y - fre.y * der.x };
    for (u32 i = 0; i < N_ESF; i++) {
        const Esfera *e = &escena[i]; Vec3 c = e->centro; float h = luz.y - c.y, D = luz.y - PISO, a, b;
        desde[i] = resta(camara, c); resto[i] = punto(desde[i], desde[i]) - e->radio * e->radio;
        directa[i] = caja(c, e->radio); c.y = 2 * PISO - c.y; espejo[i] = caja(c, e->radio);
        tangentes(c.x - luz.x, h, e->radio, &a, &b); sombra[i][0] = luz.x + a * D; sombra[i][1] = luz.x + b * D;
        tangentes(c.z - luz.z, h, e->radio, &a, &b); sombra[i][2] = luz.z + a * D; sombra[i][3] = luz.z + b * D;
    }
}

// La paleta, por mediana: el cubo de colores se parte por donde deja la mitad de los puntos de cada lado, y otra vez la parte que más lo necesita
typedef struct { u8 a[3], b[3], eje, corte; u32 n, suma[3]; float falta; } Bloque;
static void contar(Bloque *q) {
    u32 h[3][32] = { { 0 } }; q->n = 0; q->falta = 0;
    for (u32 r = q->a[0]; r <= q->b[0]; r++) for (u32 v = q->a[1]; v <= q->b[1]; v++) for (u32 a = q->a[2]; a <= q->b[2]; a++) {
        u32 c = cubo.cuantos[r << 10 | v << 5 | a]; h[0][r] += c; h[1][v] += c; h[2][a] += c; q->n += c;
    }
    for (u32 k = 0; k < 3; k++) {
        u32 lo = 32, hi = 0, m = 0; q->suma[k] = 0;
        for (u32 i = 0; i < 32; i++) if (h[k][i]) { if (lo == 32) lo = i; hi = i; q->suma[k] += h[k][i] * i; }
        float f = (float)((hi - lo) * (hi - lo)) * __builtin_sqrtf((float)q->n);
        if (hi > lo && f > q->falta) { q->falta = f; q->eje = k; while ((m += h[k][lo]) * 2 < q->n) lo++; q->corte = lo < hi ? lo : hi - 1; }
    }
}
static void escoger(void) {
    static Bloque b[252]; u32 n = 1;
    b[0] = (Bloque){ .b = { 31, 31, 31 } }; contar(&b[0]);
    while (n < 252) {
        Bloque *q = b, *p = &b[n]; for (u32 i = 1; i < n; i++) if (b[i].falta > q->falta) q = &b[i];
        if (q->falta == 0) break;
        *p = *q; q->b[q->eje] = q->corte; p->a[p->eje] = p->corte + 1; contar(q); contar(p); n++;
    }
    for (u32 i = 0; i < n; i++) {
        const Bloque *q = &b[i]; u32 c = 0;
        for (u32 k = 0; k < 3; k++) c = c << 8 | (q->suma[k] * 255 + q->n * 31 / 2) / (q->n * 31);
        GRAFICO_PALETA[i] = c;
        for (u32 r = q->a[0]; r <= q->b[0]; r++) for (u32 v = q->a[1]; v <= q->b[1]; v++) for (u32 a = q->a[2]; a <= q->b[2]; a++) cubo.color[r << 10 | v << 5 | a] = i;
    }
}

int main(void) {
    grafico_esperar();
    pantalla_formato(120, 2, 1, 1); pantalla_lugar(0, ALTO - 64);           // Abajo, opaca: 2 renglones de letras de 16 x 32
    for (u32 k = 0; k < 1024; k++) grados[k] = __builtin_sqrtf((float)k * (1 / 1023.0f)) * (31 * 256);
    gpu_llenar(GPU_LUGAR(0, 0, 0), ANCHO, ALTO, 0); gpu_esperar();
    grafico_ver(0, 1);

    float giro = -1.35f, alto = 0.75f, lejos = 4.4f, hora = 2.3f; u32 escape = 0;
    for (u32 k = 0; k < 4; k++) {                    // Los colores, desde cuatro lados
        apuntar(giro + (float)(s32)k * 1.57f, alto, lejos, hora);
        for (u32 y = 12; y < ALTO; y += 24) { renglon(y); for (u32 x = 12; x < ANCHO; x += 24) { Muestra m = mirar(x, y); cubo.cuantos[m.t[m.piso].r >> 8 << 10 | m.t[m.piso].v >> 8 << 5 | m.t[m.piso].a >> 8]++; if (m.piso) cubo.cuantos[m.t[0].r >> 8 << 10 | m.t[0].v >> 8 << 5 | m.t[0].a >> 8]++; } }
    }
    escoger();
    for (;;) {
        apuntar(giro, alto, lejos, hora);
        u32 listo, inicio = leer_csr(mcycle); rayos = 0; escribir_csr(fflags, 0);
        imprimir("\fRaytracer 1920x1080: 5 esferas, sombras y reflejos. AD rodear, WS subir y bajar, ER acercar y alejar, L luz, Q terminar\n");
        listo = gruesa(16) && gruesa(8) && fina();
        COMPROBAR((leer_csr(fflags) & 0x1C) == 0);   // Sin excepciones de IEEE 754 (NV, DZ, OF)
        if (listo) {
            u32 t = leer_csr(mcycle) - inicio;
            imprimir("Dibujo: "); imprimir_num(t); imprimir(" ciclos ("); imprimir_tiempo(t); imprimir("), "); imprimir_num(rayos); imprimir(" rayos sin contar los de sombra, "); imprimir_num(t / rayos); imprimir(" ciclos por rayo");
            DISPLAY = bcd(t / (FRECUENCIA / 1000));  // Milisegundos
        }
        while (!(UART_ESTADO & 2)) {}
        while (UART_ESTADO & 2) {
            u32 c = UART_DATO;
            if (escape == 1) { escape = c == '[' ? 2 : 0; continue; }
            if (escape == 2) { escape = 0; c = c == 'A' ? 'w' : c == 'B' ? 's' : c == 'C' ? 'd' : 'a'; }
            if (c == 27) { escape = 1; continue; }
            if (c >= 'A' && c <= 'Z') c += 32;
            if (c == 'a') giro -= 0.1f;
            if (c == 'd') giro += 0.1f;
            if (c == 'l') hora += 0.4f;
            if (c == 'w' && alto < 4) alto += 0.15f;
            if (c == 's' && alto > -0.7f) alto -= 0.15f;
            if (c == 'e' && lejos > 2.8f) lejos -= 0.2f;
            if (c == 'r' && lejos < 9) lejos += 0.2f;
            if (c == 'q') return 0;
        }
    }
}
