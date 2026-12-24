// sha256: calcula hashes SHA-256 y busca una prueba de trabajo, como las de una cadena de bloques.
// Las 64 vueltas van escritas de 16 en 16: así las ocho variables cambian de papel sin moverse de registro,
// y del mensaje extendido solo se guardan las últimas 16 palabras.
#include "misiri.h"

static const u32 K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

static inline u32 rot(u32 x, int n) { return x >> n | x << (32 - n); }
// Una vuelta: d y h cambian, y en la siguiente cada quien es la de al lado. El "o exclusivo" de a y b sirve dos veces
#define VUELTA(a, b, c, d, e, f, g, h, k) do { \
    u32 ab_ = a ^ b; h += (rot(e, 6) ^ rot(e, 11) ^ rot(e, 25)) + (g ^ (e & (f ^ g))) + K_[k] + w[k]; \
    d += h; h += (rot(a, 2) ^ rot(a, 13) ^ rot(a, 22)) + (b ^ (ab_ & bc)); bc = ab_; } while (0)
#define OCHO(k) do { \
    VUELTA(a, b, c, d, e, f, g, i, k);     VUELTA(i, a, b, c, d, e, f, g, k + 1); VUELTA(g, i, a, b, c, d, e, f, k + 2); VUELTA(f, g, i, a, b, c, d, e, k + 3); \
    VUELTA(e, f, g, i, a, b, c, d, k + 4); VUELTA(d, e, f, g, i, a, b, c, k + 5); VUELTA(c, d, e, f, g, i, a, b, k + 6); VUELTA(b, c, d, e, f, g, i, a, k + 7); } while (0)
// Las palabras que siguen, encima de las que ya se usaron
#define PALABRA(k) do { u32 x = w[(k + 1) & 15], y = w[(k + 14) & 15]; w[k] += (rot(x, 7) ^ rot(x, 18) ^ x >> 3) + w[(k + 9) & 15] + (rot(y, 17) ^ rot(y, 19) ^ y >> 10); } while (0)
#define PALABRAS(k) PALABRA(k); PALABRA(k + 1); PALABRA(k + 2); PALABRA(k + 3)

// shortcut: un solo bloque, mensajes de hasta 55 bytes; para más, repetir la compresión por bloque
static void sha256(const char *m, u32 n, u32 h[8]) {
    static const u32 H0[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                              0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    u32 w[16];
    for (int k = 0; k < 16; k++) w[k] = 0;
    for (u32 k = 0; k < n; k++) w[k / 4] |= (u8)m[k] << (24 - 8 * (k % 4));
    w[n / 4] |= 0x80u << (24 - 8 * (n % 4));            // Un 1 después del mensaje
    w[15] = n * 8;                                       // Y su largo en bits
    u32 a = H0[0], b = H0[1], c = H0[2], d = H0[3], e = H0[4], f = H0[5], g = H0[6], i = H0[7], bc = b ^ c;
    for (const u32 *K_ = K;;) {
        OCHO(0); OCHO(8);
        if ((K_ += 16) == K + 64) break;
        PALABRAS(0); PALABRAS(4); PALABRAS(8); PALABRAS(12);
    }
    h[0] = H0[0] + a; h[1] = H0[1] + b; h[2] = H0[2] + c; h[3] = H0[3] + d;
    h[4] = H0[4] + e; h[5] = H0[5] + f; h[6] = H0[6] + g; h[7] = H0[7] + i;
}

static void imprimir_hash(const u32 h[8]) {
    for (int k = 0; k < 8; k++) imprimir_hex(h[k]);
    imprimir_car('\n');
}

int main(void) {
    u32 h[8];
    sha256("abc", 3, h);                                 // El ejemplo del estándar (FIPS 180-4)
    imprimir("SHA-256\n\"abc\" = ");
    imprimir_hash(h);
    COMPROBAR(h[0] == 0xba7816bf && h[7] == 0xf20015ad);

    // Prueba de trabajo: el primer n tal que el hash de "MISIRI-n" empiece con tres ceros (12 bits)
    char texto[20] = "MISIRI-";
    u32 n = 0, inicio = leer_csr(mcycle);
    for (;; n++) {
        char cifras[10];
        int largo = 0, total = 7;
        u32 x = n;
        do { cifras[largo++] = '0' + x % 10; x /= 10; } while (x);
        while (largo) texto[total++] = cifras[--largo];
        texto[total] = 0;
        sha256(texto, total, h);
        DISPLAY = bcd(n);                                // En la placa, el número que prueba
        if (h[0] < 0x00100000) break;
    }
    u32 ciclos = leer_csr(mcycle) - inicio;
    imprimir("\""); imprimir(texto); imprimir("\" = ");
    imprimir_hash(h);
    imprimir_num(n + 1); imprimir(" hashes en "); imprimir_num(ciclos); imprimir(" ciclos ("); imprimir_tiempo(ciclos); imprimir("): ");
    imprimir_num(ciclos / (n + 1)); imprimir(" por hash, ");
    imprimir_num(FRECUENCIA / (ciclos / (n + 1))); imprimir(" por segundo\n");
    COMPROBAR(n == 13 && h[0] == 0x000882d7 && h[7] == 0x0a479eb2);
    return 0;
}
