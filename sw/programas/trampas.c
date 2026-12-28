// trampas: provoca cada error a propósito y comprueba lo que informa el núcleo.
#include "misiri.h"

static volatile u32 cuantas, causa, dato, donde, estado;
static volatile u32 regreso;           // A dónde volver; 0 = a la instrucción siguiente

static void __attribute__((interrupt("machine"), aligned(4))) atender(void) {
    cuantas++;
    causa  = leer_csr(mcause);
    dato   = leer_csr(mtval);
    donde  = leer_csr(mepc);
    estado = leer_csr(mstatus);
    escribir_csr(mepc, regreso ? regreso : donde + 4);
    regreso = 0;
}

static u32 anterior;
static void revisar(u32 linea, u32 causa_bien, u32 dato_bien, u32 registro) {
    if (cuantas != ++anterior || causa != causa_bien || dato != dato_bien) fin(linea);
    if (registro != 0x5A5A5A5A) fin(linea);              // Una instrucción que falla no deja nada escrito
}
// Ejecuta una instrucción que debe fallar. Si tuviera destino, sería %0
#define FALLA(causa, dato, instr, ...) do {                         \
        u32 r_ = 0x5A5A5A5A;                                        \
        asm volatile (instr : "+r"(r_) : __VA_ARGS__ : "memory");   \
        revisar(__LINE__, causa, dato, r_); } while (0)

int main(void) {
    static u32 variable = 0xCAFE;
    u32 v = (u32)&variable, hueco = 0x50000000;
    u32 codigo = (u32)main, antes = *(volatile u32 *)codigo;
    escribir_csr(mtvec, (u32)atender);

    // Instrucciones que no existen. mtval trae la instrucción
    FALLA(2, 0xFFFFFFFF, ".word 0xFFFFFFFF", "r"(0));
    FALLA(2, 0x00000000, ".word 0x00000000", "r"(0));
    FALLA(2, *(u32 *)donde, "csrr %0, 0x7C0", "r"(0));          // Ese CSR no existe
    FALLA(2, *(u32 *)donde, "csrw mhartid, %1", "r"(0));        // Es de solo lectura
    FALLA(2, 0x0020D053, ".word 0x0020D053", "r"(0));           // FADD.S con un redondeo que no existe

    // Llamada al sistema y punto de parada
    FALLA(11, 0, "ecall", "r"(0));
    FALLA(3, donde, "ebreak", "r"(0));

    // Direcciones de datos que no son múltiplo del tamaño, o donde no hay nada. mtval trae la dirección
    FALLA(4, v + 2, "lw %0, 2(%1)", "r"(v));
    FALLA(4, v + 1, "lhu %0, 1(%1)", "r"(v));
    FALLA(5, hueco, "lw %0, 0(%1)", "r"(hueco));
    FALLA(6, v + 1, "sw %0, 1(%1)", "r"(v));
    FALLA(6, v + 3, "sh %0, 3(%1)", "r"(v));
    FALLA(7, hueco + 8, "sb %0, 8(%1)", "r"(hueco));
    FALLA(7, codigo, "sw %0, 0(%1)", "r"(codigo));              // La memoria de programa no se escribe
    FALLA(7, (u32)FLASH, "sw %0, 0(%1)", "r"(FLASH));           // Grabar la flash es por el SPI
    FALLA(5, 0x20002000, "lw %0, 0(%1)", "r"(0x20002000));      // Los aparatos caben en 8 KiB
    FALLA(7, 0x24000000, "sw %0, 0(%1)", "r"(0x24000000));
    FALLA(5, (u32)GRAFICO_IMAGEN(1), "lbu %0, 0(%1)", "r"(GRAFICO_IMAGEN(1)));     // La imagen solo se escribe
    FALLA(7, (u32)&TIMER_CUENTA, "sw %0, 0(%1)", "r"(&TIMER_CUENTA));      // Solo lectura
    FALLA(7, (u32)&TIMER_PERIODO, "sb %0, 0(%1)", "r"(&TIMER_PERIODO));    // Los registros van completos
    COMPROBAR(TIMER_PERIODO == 0);
    COMPROBAR(variable == 0xCAFE && *(volatile u32 *)codigo == antes);

    // Saltar a una dirección que no es múltiplo de 4 falla en el salto
    FALLA(0, v + 2, "jr 2(%1)", "r"(v));
    // Saltar a donde no hay memoria falla al llegar; ahí no hay instrucción siguiente
    asm volatile ("la t0, 1f\n sw t0, %0\n jr %1\n1:" : "=m"(regreso) : "r"(hueco) : "t0", "memory");
    revisar(__LINE__, 1, hueco, 0x5A5A5A5A);
    COMPROBAR(donde == hueco);

    // Dentro del manejador las interrupciones están apagadas; MRET las deja como estaban
    quitar_csr(mie, -1);
    poner_csr(mstatus, 8);
    FALLA(11, 0, "ecall", "r"(0));
    COMPROBAR((estado & 0x88) == 0x80 && (leer_csr(mstatus) & 0x88) == 0x88);

    imprimir("trampas atendidas: "); imprimir_num(cuantas); imprimir("\n");
    return 0;
}
