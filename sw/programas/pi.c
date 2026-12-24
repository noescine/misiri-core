// pi: los dígitos de π que pidas, con la fórmula de Machin: π = 16 atan(1/5) - 4 atan(1/239).
// Cada número es una fracción de miles de bits, en palabras de 32. La serie del arcotangente solo pide
// sumarlos y dividirlos entre números chicos, así que el tiempo crece con el cuadrado de los dígitos.
// La división se hace con multiplicaciones: mulhu tarda 1 ciclo y divu, 6.
// En la placa, el display cuenta en decimal los dígitos que van saliendo.
#include "misiri.h"

enum { MAXIMO = 20000, POR_DEFECTO = 1000, PALABRAS = MAXIMO * 10 / 96 + 4 };     // 32 bits son 9.6 dígitos; dos palabras de más

static u32 pi[PALABRAS], potencia[PALABRAS], termino[PALABRAS];       // La palabra 0 es la parte entera
static u32 largo;                                        // Palabras en uso
static const char *BIEN = "31415926535897932384626433832795028841971693993751"
                          "05820974944592307816406286208998628034825342117067";

// b = a / d, desde la palabra i, con d menor que 65536: (r * 2^32 + w) / d = r * (2^32 / d) + (r * resto + w) / d
static void dividir(u32 *b, const u32 *a, u32 d, u32 i) {
    u32 m = 0xFFFFFFFFu / d, resto = 0u - m * d, r = 0;  // 2^32 = m * d + resto
    const u32 *fin_ = a + largo;
    for (a += i, b += i; a != fin_; a++, b++) {
        u32 w = *a, q1 = (u32)((u64)w * m >> 32), t = r * resto + (w - q1 * d);   // Al cociente le puede faltar 1, o 2 al final
        u32 q2 = (u32)((u64)t * m >> 32), s = t - q2 * d;
        while (s >= d) { s -= d; q2++; }
        *b = r * m + q1 + q2;
        r = s;
    }
}
static void acumular(const u32 *a, u32 i, int resta) {   // pi += a, o pi -= a; a empieza en la palabra i
    u32 c = 0, k = largo;
    if (resta) while (k-- > i) { u32 x = pi[k], y = x - a[k], z = y - c; c = (x < a[k]) | (y < c); pi[k] = z; }
    else       while (k-- > i) { u32 y = pi[k] + a[k], z = y + c; c = (y < a[k]) | (z < c); pi[k] = z; }
    for (k = i; c && k--;) { if (resta) c = pi[k]-- == 0; else c = ++pi[k] == 0; }
}
static void arcotangente(u32 veces, u32 x, int resta) {  // pi += veces * atan(1/x) = veces * (1/x - 1/3x^3 + 1/5x^5 - ...)
    for (u32 k = 0; k < largo; k++) potencia[k] = 0;
    potencia[0] = veces;
    dividir(potencia, potencia, x, 0);
    acumular(potencia, 0, resta);
    for (u32 n = 3, i = 0; ; n += 2) {
        dividir(potencia, potencia, x * x, i);
        while (i < largo && potencia[i] == 0) i++;       // Los ceros del principio ya no se recorren
        if (i == largo) return;
        resta ^= 1;
        dividir(termino, potencia, n, i);
        acumular(termino, i, resta);
    }
}

static u32 leer_num(void) {
    u32 n = 0;
    for (char c; (c = leer_car()) != '\n';)
        if (c >= '0' && c <= '9' && n < 100000) n = n * 10 + c - '0';
    return n;
}

int main(void) {
    imprimir("Cuantos digitos de pi? (1 a 20000; Enter = 1000) ");
    u32 pedidos = leer_num();
    if (pedidos == 0) pedidos = POR_DEFECTO;
    if (pedidos > MAXIMO) pedidos = MAXIMO;
    imprimir_num(pedidos); imprimir("\n\n");

    u32 inicio = leer_csr(mcycle);
    largo = pedidos * 10 / 96 + 4;
    arcotangente(16, 5, 0);
    arcotangente(4, 239, 1);
    u32 ciclos = leer_csr(mcycle) - inicio;

    // A decimal: la parte entera es un dígito; por mil millones, salen nueve más
    u32 salidos = 0, grupo = pi[0], cifras = 1;
    for (;;) {
        for (u32 p = cifras == 9 ? 100000000 : 1; p && salidos < pedidos; p /= 10) {
            u32 c = grupo / p % 10;
            COMPROBAR(salidos >= 100 || c == (u32)(BIEN[salidos] - '0'));
            imprimir_car('0' + c);
            DISPLAY = bcd(++salidos);                    // En la placa, cuántos van
            if (salidos == 1) imprimir_car('.');
            else if ((salidos - 1) % 50 == 0 && salidos < pedidos) imprimir("\n  ");
        }
        if (salidos == pedidos) break;
        inicio = leer_csr(mcycle);
        u32 lleva = 0;                                   // Para los dígitos que faltan, basta el principio
        for (u32 k = (pedidos - salidos) * 10 / 96 + 4; --k > 0;) { u64 x = (u64)pi[k] * 1000000000 + lleva; pi[k] = (u32)x; lleva = x >> 32; }
        grupo = lleva; cifras = 9;
        ciclos += leer_csr(mcycle) - inicio;
    }

    imprimir("\n\n"); imprimir_num(pedidos); imprimir(" digitos en "); imprimir_num(ciclos);
    imprimir(" ciclos: "); imprimir_tiempo(ciclos); imprimir(" a "); imprimir_num(FRECUENCIA / 1000000); imprimir(" MHz\n");
    return 0;
}
