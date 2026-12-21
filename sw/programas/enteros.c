// enteros: Fibonacci, primos, CRC-32, productos de 64 bits y los casos raros de la división.
#include "misiri.h"

static u32 fibonacci(u32 n) {
    u32 a = 0, b = 1;
    while (n--) { u32 suma = a + b; a = b; b = suma; }
    return a;
}

static u32 mcd(u32 a, u32 b) {
    while (b) { u32 resto = a % b; a = b; b = resto; }
    return a;
}

static u32 contar_primos(u32 n) {                       // Criba de Eratóstenes
    static u8 compuesto[400];
    u32 cuantos = 0;
    for (u32 k = 2; k < n; k++) {
        if (compuesto[k]) continue;
        cuantos++;
        for (u32 j = k * k; j < n; j += k) compuesto[j] = 1;
    }
    return cuantos;
}

static u32 crc32(const char *texto) {
    u32 crc = ~0u;
    while (*texto) {
        crc ^= (u8)*texto++;
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return ~crc;
}

// Devuelve lo mismo, pero el compilador ya no sabe cuánto vale y no puede adelantar la cuenta
static s32 opaco(s32 x) { asm ("" : "+r"(x)); return x; }

#define OP(op, a, b) ({ s32 r_; asm volatile (#op " %0, %1, %2" : "=r"(r_) : "r"(a), "r"(b)); r_; })

int main(void) {
    u32 f = fibonacci(opaco(47));
    imprimir("fibonacci(47) = "); imprimir_num(f);
    COMPROBAR(f == 2971215073u);

    COMPROBAR(mcd(opaco(1071), opaco(462)) == 21);

    u32 primos = contar_primos(opaco(400));
    imprimir("\nprimos menores que 400: "); imprimir_num(primos);
    COMPROBAR(primos == 78);

    u32 crc = crc32("123456789");
    imprimir("\nCRC-32: "); imprimir_hex(crc); imprimir("\n");
    COMPROBAR(crc == 0xCBF43926);

    // Decimal para el display: de 1,234,567 se ven las últimas seis cifras
    COMPROBAR(bcd(opaco(0)) == 0 && bcd(opaco(907)) == 0x907 && bcd(opaco(1234567)) == 0x234567);

    // Productos de 64 bits
    COMPROBAR((s64)opaco(-123456789) * opaco(987654321) == -121932631112635269ll);   // MULH
    COMPROBAR((u64)(u32)opaco(-1) * (u32)opaco(-1) == 0xFFFFFFFE00000001ull);        // MULHU
    COMPROBAR(OP(mulhsu, -1, -1) == -1);

    // La división recorta hacia cero y el residuo lleva el signo del dividendo
    COMPROBAR(OP(div, -7, 2) == -3 && OP(rem, -7, 2) == -1);
    COMPROBAR(OP(div, 7, -2) == -3 && OP(rem, 7, -2) == 1);
    // Entre 0 y desbordada no hay trampa: el resultado está definido
    COMPROBAR(OP(div, 7, 0) == -1 && OP(rem, 7, 0) == 7);
    COMPROBAR(OP(divu, 7, 0) == -1 && OP(remu, 7, 0) == 7);
    COMPROBAR(OP(div, 0x80000000, -1) == (s32)0x80000000 && OP(rem, 0x80000000, -1) == 0);
    return 0;
}
