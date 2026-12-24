// ensamblador: una función completa y una sola instrucción, llamadas desde C. El manual las explica en la sección del núcleo.
#include "misiri.h"

// Una función completa en ensamblador: a0 y a1 traen los argumentos, y a0 lleva el resultado
u32 sumar(const u32 *v, u32 n);
asm (".text\n"
     "sumar:  mv   a2, a0\n"           // a2, dónde va; a0, la suma
     "        li   a0, 0\n"
     "        beqz a1, 2f\n"
     "1:      lw   a3, 0(a2)\n"
     "        addi a2, a2, 4\n"
     "        addi a1, a1, -1\n"
     "        add  a0, a0, a3\n"
     "        bnez a1, 1b\n"
     "2:      ret\n");

// Una sola instrucción que C no tiene. "r": en cualquier registro; el float también va ahí
static inline float raiz(float x) { float r; asm ("fsqrt.s %0, %1" : "=r"(r) : "r"(x)); return r; }

int main(void) {
    static const u32 v[] = {10, 20, 30, 40};
    u32 t = leer_csr(mcycle), s = sumar(v, 4);
    t = leer_csr(mcycle) - t;
    imprimir("suma "); imprimir_num(s); imprimir(", en "); imprimir_num(t); imprimir(" ciclos\n");
    imprimir("raiz de 2, por 1000: "); imprimir_num((u32)(raiz(2.0f) * 1000)); imprimir("\n");
    COMPROBAR(s == 100 && t == 29);                      // 7 de entrar y salir, 5 por vuelta y 2 de medir: siempre los mismos
    return 0;
}
