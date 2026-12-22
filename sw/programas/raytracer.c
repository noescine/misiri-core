// raytracer: tres esferas (azul, verde y roja) sobre un piso de cuadros, con sombras, brillos y
// reflejos, a color en toda la imagen de HDMI1 (por omisión, 960 x 540 puntos), con la FPU (Zfinx).
// Se ve mientras se dibuja. Cada punto sale de un color de la paleta, que aquí son 6 x 7 x 6 tonos de
// rojo, verde y azul; un tramado de 4 x 4 reparte la diferencia para que no se vean escalones.
// Cuenta por separado los ciclos de cálculo (el núcleo trazando los rayos) y los de dibujo (el
// núcleo escribiendo esos puntos en la imagen de la DDR3). La terminal queda abajo, en 3 renglones.
#include "misiri.h"

enum { ANCHO = 960, REBOTES = 3, N_ESF = 3 };
enum { ALTO = ANCHO * 9 / 16, ESCALA = 1920 / ANCHO };
_Static_assert(1920 % ANCHO == 0 && ANCHO % 4 == 0 && ESCALA <= 15, "ANCHO: 1920 entre 1 a 15, y múltiplo de 4");

typedef struct { float x, y, z; } Vec3;
typedef struct { Vec3 centro; float radio, radio2; Vec3 color; float reflejo; } Esfera;

// Las tres tocan el piso (y = -1)
static const Esfera escena[N_ESF] = {
    { { -1.55f, -0.25f, 4.2f }, 0.75f, 0.5625f, { 0.10f, 0.25f, 0.95f }, 0.25f },  // Azul
    { {  0.10f, -0.05f, 5.4f }, 0.95f, 0.9025f, { 0.15f, 0.85f, 0.20f }, 0.25f },  // Verde
    { {  1.60f, -0.30f, 4.0f }, 0.70f, 0.4900f, { 0.95f, 0.12f, 0.10f }, 0.25f }   // Roja
};
static const Vec3 LUZ = { -4.0f, 6.0f, 1.0f }, HORIZONTE = { 0.45f, 0.62f, 0.95f };

static u32 renglon[ANCHO / 4];                       // Los puntos de un renglón, antes de dibujarlos
static u32 rayos, sombras;

static inline Vec3 suma(Vec3 a, Vec3 b) { return (Vec3){ a.x + b.x, a.y + b.y, a.z + b.z }; }
static inline Vec3 resta(Vec3 a, Vec3 b) { return (Vec3){ a.x - b.x, a.y - b.y, a.z - b.z }; }
static inline Vec3 por(Vec3 a, float s) { return (Vec3){ a.x * s, a.y * s, a.z * s }; }
static inline float punto(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec3 unitario(Vec3 v) { return por(v, 1.0f / __builtin_sqrtf(punto(v, v))); }

// La esfera más cercana que toca el rayo (o, d) antes de t; -1 si ninguna
static s32 esfera(Vec3 o, Vec3 d, float *t) {
    s32 cual = -1;
    for (s32 i = 0; i < N_ESF; i++) {
        Vec3 oc = resta(o, escena[i].centro);
        float b = punto(oc, d), disc = b * b - punto(oc, oc) + escena[i].radio2;
        if (disc > 0.0f) {
            float s = -b - __builtin_sqrtf(disc);
            if (s > 0.001f && s < *t) { *t = s; cual = i; }
        }
    }
    return cual;
}

// El color que ve un rayo, con hasta REBOTES reflejos
static Vec3 trazar(Vec3 o, Vec3 d) {
    Vec3 color = { 0, 0, 0 };
    float peso = 1.0f;
    for (u32 r = 0; r < REBOTES; r++) {
        rayos++;
        float t = 100.0f;
        s32 cual = esfera(o, d, &t);
        Vec3 base, n;
        float reflejo;
        if (cual < 0 && d.y < 0.0f) {                // El piso: cuadros de 1 x 1, que a lo lejos se pierden en el cielo
            t = (-1.0f - o.y) / d.y;
            Vec3 p = suma(o, por(d, t));
            s32 cx = (s32)(p.x + 1000.0f), cz = (s32)(p.z + 1000.0f);
            float g = (cx ^ cz) & 1 ? 0.85f : 0.12f, lejos = 1.0f / (1.0f + 0.004f * t * t);
            base = suma(por((Vec3){ g, g, g }, lejos), por(HORIZONTE, 1.0f - lejos));
            n = (Vec3){ 0, 1, 0 };
            reflejo = 0.25f * lejos;
        } else if (cual < 0) {                       // El cielo: más claro abajo
            return suma(color, por(HORIZONTE, peso * (1.0f - 0.5f * d.y)));
        } else {
            n = por(resta(suma(o, por(d, t)), escena[cual].centro), 1.0f / escena[cual].radio);
            base = escena[cual].color;
            reflejo = escena[cual].reflejo;
        }
        Vec3 p = suma(suma(o, por(d, t)), por(n, 0.002f));
        Vec3 aluz = resta(LUZ, p);
        float dist = __builtin_sqrtf(punto(aluz, aluz));
        Vec3 l = por(aluz, 1.0f / dist);
        float luz = 0.12f, brillo = 0.0f, nl = punto(n, l);
        if (nl > 0.0f) {
            sombras++;
            float tapa = dist;
            if (esfera(p, l, &tapa) < 0) {
                luz += 0.88f * nl;
                float nh = punto(n, unitario(resta(l, d)));      // Blinn-Phong: (N . H)^32
                if (nh > 0.5f) { nh *= nh; nh *= nh; nh *= nh; nh *= nh; brillo = nh * nh; }
            }
        }
        float propio = peso * (1.0f - reflejo);
        color = suma(color, por(base, propio * luz));
        color = suma(color, por((Vec3){ 1, 1, 1 }, peso * 0.6f * brillo));
        peso *= reflejo;
        if (peso < 0.02f) break;
        o = p;
        d = resta(d, por(n, 2.0f * punto(d, n)));
    }
    return color;
}

// El nivel de 0 a n - 1 de un canal: con gama 2 (la raíz) y el umbral del tramado
static inline u32 nivel(float v, u32 n, float umbral) {
    if (v <= 0.0f) return 0;
    float k = __builtin_sqrtf(v) * (float)(n - 1) + umbral;
    return k >= (float)(n - 1) ? n - 1 : (u32)k;
}

int main(void) {
    grafico_esperar();
    pantalla_formato(120, 3, 1, 1);                  // Abajo, opaca: 3 renglones de letras de 16x32
    pantalla_lugar(0, 1080 - 96);
    for (u32 r = 0; r < 6; r++)                      // El color r * 42 + v * 6 + a
        for (u32 v = 0; v < 7; v++)
            for (u32 a = 0; a < 6; a++) GRAFICO_PALETA[r * 42 + v * 6 + a] = (r * 51) << 16 | (v * 255 / 6) << 8 | a * 51;

    u32 t0 = leer_csr(mcycle);
    for (u32 k = 0; k < ANCHO / 4; k++) renglon[k] = 0;
    for (u32 y = 0; y < ALTO; y++) grafico_renglon(0, y, (const u8 *)renglon, ANCHO);
    u32 borrar = leer_csr(mcycle) - t0;
    grafico_ver(0, ESCALA);
    imprimir("Raytracer "); imprimir_num(ANCHO); imprimir_car('x'); imprimir_num(ALTO);
    imprimir(" a color: "); imprimir_num(N_ESF); imprimir(" esferas, sombras y reflejos\n");

    static const u8 BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    const Vec3 camara = { 0.0f, 0.55f, 0.0f };
    const float paso = 1.8f / ANCHO;                 // 1.8 de ancho a distancia 1
    u32 calculo = 0, dibujo = borrar;
    escribir_csr(fflags, 0);
    for (u32 y = 0; y < ALTO; y++) {
        u32 t1 = leer_csr(mcycle);
        u8 *q = (u8 *)renglon;
        float vy = paso * (float)(ALTO / 2 - (s32)y) - 0.12f;
        for (u32 x = 0; x < ANCHO; x++) {
            Vec3 c = trazar(camara, unitario((Vec3){ paso * (float)((s32)x - ANCHO / 2), vy, 1.0f }));
            float u = ((float)BAYER[(y & 3) * 4 + (x & 3)] + 0.5f) / 16.0f;
            q[x] = nivel(c.x, 6, u) * 42 + nivel(c.y, 7, u) * 6 + nivel(c.z, 6, u);
        }
        u32 t2 = leer_csr(mcycle);
        grafico_renglon(0, y, (const u8 *)renglon, ANCHO);
        u32 t3 = leer_csr(mcycle);
        calculo += t2 - t1;
        dibujo += t3 - t2;
    }
    COMPROBAR((leer_csr(fflags) & 0x1E) == 0);       // Sin excepciones de IEEE 754 (NV, DZ, OF, UF)

    imprimir("Calculo (CPU): "); imprimir_num(calculo); imprimir(" ciclos ("); imprimir_tiempo(calculo);
    imprimir(") | "); imprimir_num(rayos); imprimir(" rayos y "); imprimir_num(sombras); imprimir(" de sombra\n");
    imprimir("Dibujo (escribir la imagen): "); imprimir_num(dibujo); imprimir(" ciclos ("); imprimir_tiempo(dibujo);
    imprimir("), "); imprimir_num(ANCHO * ALTO); imprimir(" puntos");
    DISPLAY = bcd((calculo + dibujo) / (FRECUENCIA / 1000));       // Milisegundos
    return 0;
}
