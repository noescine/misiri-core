// red aprende.txt escoge.txt prueba.txt pesos.h segundos hilos: entrena la red de modelo.c, una GRU. En vez de mirar una ventana de letras,
// carga 160 números que cambia un poco con cada una. "escoge" dice cuándo parar; "prueba" se mira una sola vez, al final.
// Cada peso acaba en uno de cuatro valores (-3, -1, 1 o 3 veces la escala de su renglón): 2 bits, para que 96,000 quepan en 24 KB.
// Desde el 30 % del tiempo aprende ya con esos cuatro valores, no con los finos: así compensa lo que pierde al redondear. Con 2 bits por
// peso ya no alcanza a memorizar, y las neuronas que se apagan al azar mientras aprende, que lo evitan al principio, ahí estorban.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <omp.h>
enum { V = 30, H = 160, G = 3 * H, S = 48, T = 64, Q = V * G + G * H + V * H, P = Q + V + G };
// Lo que se aprende: por letra, un empujón a cada compuerta (W); de la memoria a las compuertas (U); y de la memoria a la letra (O, B)
#define W(w) (w)
#define U(w) ((w) + V * G)
#define O(w) ((w) + V * G + G * H)
#define BO(w) ((w) + Q)
#define BA(w) ((w) + Q + V)          // Lo que cada compuerta trae de por sí
static float w[P], fino[P], g[P], m1[P], m2[P], ema[P], mejor[P], gh[16][P];
typedef unsigned char u8; typedef signed char s8;
typedef struct { u8 *t; int n; } Texto;
static unsigned azar(unsigned *r) { *r ^= *r << 13; *r ^= *r >> 17; *r ^= *r << 5; return *r; }
static float normal(unsigned *r) { float s = 0; for (int i = 0; i < 12; i++) s += azar(r) / 4294967296.0f; return s - 6; }
static int num(int c) { return c == ' ' ? 26 : c == '.' ? 27 : c == ',' ? 28 : c == '\n' ? 29 : c - 'a'; }
static Texto lee(const char *a) { Texto x; FILE *f = fopen(a, "rb"); fseek(f, 0, 2); x.n = ftell(f); rewind(f); x.t = malloc(x.n); fread(x.t, 1, x.n, f); fclose(f); for (int i = 0; i < x.n; i++) x.t[i] = num(x.t[i]); return x; }
static inline float fi(float x) { return x / sqrtf(1 + x * x); }                 // Como la tangente hiperbólica, pero con una raíz: el chip la tiene
static inline float dfi(float x) { float q = 1 / (1 + x * x); return q * sqrtf(q); }
static inline float si(float x) { return 0.5f + 0.5f * fi(0.5f * x); }
static inline float dsi(float x) { return 0.25f * dfi(0.5f * x); }
static void cuatro(const float *a, float *b) {                                    // De finos a cuatro valores, renglón por renglón de H
    for (int i = 0; i < Q; i += H) { float s = 0; for (int j = 0; j < H; j++) s += a[i + j] * a[i + j]; s = 0.5f * sqrtf(s / H) + 1e-9f;
        for (int j = 0; j < H; j++) { float q = a[i + j] / s; b[i + j] = s * (q < -2 ? -3 : q < 0 ? -1 : q < 2 ? 1 : 3); } }
    memcpy(b + Q, a + Q, sizeof(float) * (P - Q));
}
static float salida(const float *w, const float *h, float *p, int y) {
    float mx = -1e9f, z = 0; const float *o = O(w), *b = BO(w);
    for (int k = 0; k < V; k++) { float s = b[k]; for (int j = 0; j < H; j++) s += o[k * H + j] * h[j]; p[k] = s; if (s > mx) mx = s; }
    for (int k = 0; k < V; k++) z += p[k] = expf(p[k] - mx);
    for (int k = 0; k < V; k++) p[k] /= z;
    return -logf(p[y] + 1e-12f);
}
static double mide(float *w, Texto x) {
    float h[H] = { 0 }, s[G], p[V]; double e = 0;
    for (int i = 0; i + 1 < x.n; i++) {
        for (int j = 0; j < G; j++) { float a = 0; for (int q = 0; q < H; q++) a += U(w)[j * H + q] * h[q]; s[j] = a; } float *ba = BA(w);
        const float *a0 = W(w) + x.t[i] * G; float a[G]; for (int j = 0; j < G; j++) a[j] = a0[j] + ba[j];
        for (int j = 0; j < H; j++) h[j] += si(a[j] + s[j]) * (fi(a[2 * H + j] + si(a[H + j] + s[H + j]) * s[2 * H + j]) - h[j]);
        e += salida(w, h, p, x.t[i + 1]);
    }
    return e / (x.n - 1);
}
typedef struct { float h[T + 1][H], u[T][G], z[T][H], r[T][H], n[T][H], sz[T][H], sr[T][H], sn[T][H], masc[T][H], p[T][V]; int pos; unsigned r0; } Hilo;
static Hilo hilo[S];
static double pasa(Hilo *q, Texto x, float *g, float tira) {                      // T letras de un renglón de texto, y de regreso
    double e = 0;
    if (q->pos + T + 1 >= x.n || azar(&q->r0) % 60 == 0) { q->pos = azar(&q->r0) % (x.n - T - 1); memset(q->h[0], 0, sizeof q->h[0]); }
    const u8 *t = x.t + q->pos;
    for (int i = 0; i < T; i++) {
        float *h = q->h[i], *u = q->u[i], a[G], d[H]; for (int j = 0; j < G; j++) a[j] = W(w)[t[i] * G + j] + BA(w)[j];
        for (int j = 0; j < G; j++) { float s = 0; for (int k = 0; k < H; k++) s += U(w)[j * H + k] * h[k]; u[j] = s; }
        for (int j = 0; j < H; j++) {
            q->sz[i][j] = a[j] + u[j]; q->sr[i][j] = a[H + j] + u[H + j]; q->z[i][j] = si(q->sz[i][j]); q->r[i][j] = si(q->sr[i][j]);
            q->sn[i][j] = a[2 * H + j] + q->r[i][j] * u[2 * H + j]; q->n[i][j] = fi(q->sn[i][j]); q->h[i + 1][j] = h[j] + q->z[i][j] * (q->n[i][j] - h[j]);
        }
        for (int j = 0; j < H; j++) { q->masc[i][j] = azar(&q->r0) / 4294967296.0f < tira ? 0 : 1 / (1 - tira); d[j] = q->h[i + 1][j] * q->masc[i][j]; }
        e += salida(w, d, q->p[i], t[i + 1]);
    }
    float dh[H] = { 0 };
    for (int i = T - 1; i >= 0; i--) {
        float *h = q->h[i], *ga = W(g) + t[i] * G, da[H] = { 0 }, du[G], ant[H];
        for (int k = 0; k < V; k++) { float d = q->p[i][k] - (k == t[i + 1]); BO(g)[k] += d; for (int j = 0; j < H; j++) { O(g)[k * H + j] += d * q->h[i + 1][j] * q->masc[i][j]; da[j] += d * O(w)[k * H + j]; } }
        for (int j = 0; j < H; j++) {
            float d = dh[j] + da[j] * q->masc[i][j], dn = d * q->z[i][j] * dfi(q->sn[i][j]);
            float dz = d * (q->n[i][j] - h[j]) * dsi(q->sz[i][j]), dr = dn * q->u[i][2 * H + j] * dsi(q->sr[i][j]);
            ant[j] = d * (1 - q->z[i][j]); du[j] = dz; du[H + j] = dr; du[2 * H + j] = dn * q->r[i][j];
            ga[j] += dz; ga[H + j] += dr; ga[2 * H + j] += dn; BA(g)[j] += dz; BA(g)[H + j] += dr; BA(g)[2 * H + j] += dn;
        }
        for (int j = 0; j < G; j++) { float d = du[j]; const float *f = U(w) + j * H; float *gu = U(g) + j * H; for (int k = 0; k < H; k++) { gu[k] += d * h[k]; ant[k] += d * f[k]; } }
        memcpy(dh, ant, sizeof dh);
    }
    memcpy(q->h[0], q->h[T], sizeof q->h[0]); q->pos += T;
    return e / T;
}
// La misma cuenta que hace el chip: pesos de 2 bits, memoria en 8, escalas en 8 y sumas en enteros
static s8 P8[Q]; static u8 E8[Q / H]; static s8 A8[G]; static float eS[3], eA, B8[V];     // eS: la escala mayor de W, de U y de O
static void empaca(const float *f) {
    static float b[P]; cuatro(f, b); int ini[4] = { 0, V * 3, V * 3 + G, Q / H };
    for (int c = 0; c < 3; c++) { float s[G], m = 0; for (int i = ini[c]; i < ini[c + 1]; i++) { float t = 9e9f; for (int j = 0; j < H; j++) t = fminf(t, fabsf(b[i * H + j])); s[i - ini[c]] = t; m = fmaxf(m, t); }
        eS[c] = m / 255; for (int i = ini[c]; i < ini[c + 1]; i++) { E8[i] = lrintf(s[i - ini[c]] / eS[c]); for (int j = 0; j < H; j++) P8[i * H + j] = lrintf(b[i * H + j] / s[i - ini[c]]); } }
    float m = 0; for (int i = 0; i < G; i++) m = fmaxf(m, fabsf(BA(b)[i])); eA = m / 127; for (int i = 0; i < G; i++) A8[i] = lrintf(BA(b)[i] / eA);
    memcpy(B8, BO(b), sizeof B8);
}
static void redondea(const float *h, int *x) { for (int j = 0; j < H; j++) x[j] = (int)(h[j] * 127.0f + 128.5f) - 128; }
static void paso8(float *h, int c) {
    int x[H]; float s[G], a[G]; redondea(h, x);
    for (int j = 0; j < G; j++) { int t = 0; for (int k = 0; k < H; k++) t += P8[V * G + j * H + k] * x[k]; s[j] = (t * E8[V * 3 + j]) * (eS[1] / 127); a[j] = (P8[c * G + j] * E8[c * 3 + j / H]) * eS[0] + A8[j] * eA; }
    for (int j = 0; j < H; j++) h[j] += si(a[j] + s[j]) * (fi(a[2 * H + j] + si(a[H + j] + s[H + j]) * s[2 * H + j]) - h[j]);
}
static void salida8(const float *h, float *p, float calor) {
    int x[H]; float mx = -1e9f, z = 0; redondea(h, x);
    for (int k = 0; k < V; k++) { int s = 0; for (int j = 0; j < H; j++) s += P8[V * G + G * H + k * H + j] * x[j]; p[k] = ((s * E8[V * 3 + G + k]) * (eS[2] / 127) + B8[k]) / calor; mx = fmaxf(mx, p[k]); }
    for (int k = 0; k < V; k++) z += p[k] = expf(p[k] - mx);
    for (int k = 0; k < V; k++) p[k] /= z;
}
int main(int argc, char **a) {
    Texto ap = lee(a[1]), es = lee(a[2]), pr = lee(a[3]); double seg = atof(a[5]); omp_set_num_threads(atoi(a[6])); unsigned r = 2026;
    float tira = argc > 7 ? atof(a[7]) : 0.35f;
    for (int i = 0; i < V * G; i++) W(w)[i] = normal(&r) * 0.3f;
    for (int i = 0; i < G * H; i++) U(w)[i] = normal(&r) * 0.08f;
    for (int i = 0; i < V * H; i++) O(w)[i] = normal(&r) * 0.05f;
    memcpy(fino, w, sizeof w); memcpy(ema, w, sizeof w); static float ve[P]; int dos = 0; for (int s = 0; s < S; s++) { hilo[s].r0 = 77 + s * 7919; hilo[s].pos = azar(&hilo[s].r0) % (ap.n - T - 1); }
    double t0 = omp_get_wtime(), med = 3.4, bien = 9; long paso = 0; float b1 = 1, b2 = 1;
    for (;; paso++) {
        double u = (omp_get_wtime() - t0) / seg; if (u >= 1) break;
        if (!dos && u > 0.3) { dos = 1; tira = 0.05f; if (bien < 9) { memcpy(fino, mejor, sizeof w); memcpy(ema, mejor, sizeof w); } bien = 9; } if (dos) cuatro(fino, w); else memcpy(w, fino, sizeof w);
        float lr = 0.004f * (u < 0.02 ? u / 0.02 : 0.5f * (1 + cosf(3.14159f * u))) + 2e-5f; double e = 0;
        #pragma omp parallel reduction(+:e)
        { float *mi = gh[omp_get_thread_num()]; memset(mi, 0, sizeof gh[0]);
          #pragma omp for schedule(static)
          for (int s = 0; s < S; s++) e += pasa(&hilo[s], ap, mi, tira);
          #pragma omp for schedule(static)
          for (int i = 0; i < P; i++) { float q = 0; for (int h = 0; h < omp_get_num_threads(); h++) q += gh[h][i]; g[i] = q / (S * T); } }
        med += (e / S - med) * 0.02; double n2 = 0; for (int i = 0; i < P; i++) n2 += g[i] * g[i]; float c = n2 > 0.25 ? 0.5 / sqrt(n2) : 1;
        b1 *= 0.9f; b2 *= 0.999f; float c1 = 1 / (1 - b1), c2 = 1 / (1 - b2), d = paso < 500 ? 0.9f : 0.995f;
        #pragma omp parallel for schedule(static)
        for (int i = 0; i < P; i++) { float q = g[i] * c; m1[i] += 0.1f * (q - m1[i]); m2[i] += 0.001f * (q * q - m2[i]); fino[i] -= lr * (m1[i] * c1 / (sqrtf(m2[i] * c2) + 1e-8f) + 0.01f * fino[i]); ema[i] = d * ema[i] + (1 - d) * fino[i]; }
        if (paso % 250 == 249) { if (dos) cuatro(ema, ve); else memcpy(ve, ema, sizeof ema); double v = mide(ve, es); if (v < bien) { bien = v; memcpy(mejor, ema, sizeof ema); } if (paso % 1000 == 999) { printf("%4.0f s, paso %ld, falla %.3f, en lo apartado %.3f (mejor %.3f)\n", u * seg, paso + 1, med, v, bien); fflush(stdout); } }
    }
    cuatro(mejor, ve); printf("%ld pasos. En la prueba, con pesos de 2 bits: %.4f nats por letra\n", paso, mide(ve, pr)); empaca(mejor);
    float h[H] = { 0 }, p[V]; double e = 0; for (int i = 0; i + 1 < pr.n; i++) { paso8(h, pr.t[i]); salida8(h, p, 1); e -= log(p[pr.t[i + 1]] + 1e-12); } printf("con la cuenta del chip: %.4f\n", e / (pr.n - 1));
    FILE *f = fopen(a[4], "wb"); fprintf(f, "#define EW %.9ff\n#define EU %.9ff\n#define EO %.9ff\n#define EA %.9ff\n", eS[0], eS[1] / 127, eS[2] / 127, eA);
    fprintf(f, "static const u32 PESOS[%d] = {", Q / 16); for (int i = 0; i < Q; i += 16) { unsigned v = 0; for (int j = 0; j < 16; j++) v |= (unsigned)((P8[i + j] + 3) / 2) << 2 * j; fprintf(f, "%s0x%08x,", i % 192 ? "" : "\n", v); } fprintf(f, "\n};\n");
    fprintf(f, "static const u8 ESCALA[%d] = {", Q / H); for (int i = 0; i < Q / H; i++) fprintf(f, "%s%d,", i % 40 ? "" : "\n", E8[i]); fprintf(f, "\n};\nstatic const s8 PROPIO[%d] = {", G);
    for (int i = 0; i < G; i++) fprintf(f, "%s%d,", i % 40 ? "" : "\n", A8[i]); fprintf(f, "\n};\nstatic const float B[%d] = {", V); for (int k = 0; k < V; k++) fprintf(f, "%.4ff,", B8[k]); fprintf(f, "};\n"); fclose(f);
    memset(h, 0, sizeof h); for (const char *s = "\nhola, soy "; *s; s++) paso8(h, num(*s));
    printf("hola, soy "); for (int l = 0; l < 700; l++) { salida8(h, p, 0.6f); float u = azar(&r) / 4294967296.0f; int k = 0; while (k < V - 1 && (u -= p[k]) > 0) k++; putchar("abcdefghijklmnopqrstuvwxyz .,\n"[k]); paso8(h, k); } putchar('\n');
}
