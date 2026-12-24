// pines: los 32 pines de J9 y los dos PWM, comprobados sin un solo cable: cada pin también se lee. Córrelo sin nada
// conectado en J9, porque los prende y los apaga todos.
#include "misiri.h"

static volatile u32 avisos[2];

static void __attribute__((interrupt("machine"), aligned(4))) atender(void) {
    u32 causa = leer_csr(mcause);
    if (causa == 0x80000012) avisos[0]++;          // Línea 2: el temporizador 1 dio una vuelta
    else if (causa == 0x80000013) avisos[1]++;     // Línea 3: el 2
    else fin(causa);
}

static void esperar(u32 ciclos) { for (u32 t = leer_csr(mcycle); leer_csr(mcycle) - t < ciclos; ) {} }

// Cuánto dura arriba y cuánto un periodo, en ciclos, de lo que saca un pin
static void medir(u32 pin, u32 *arriba, u32 *periodo) {
    u32 bit = 1u << pin, a, b, c;
    while (GPIO_ENTRADA & bit) {}
    while (!(GPIO_ENTRADA & bit)) {}
    a = leer_csr(mcycle);
    while (GPIO_ENTRADA & bit) {}
    b = leer_csr(mcycle);
    while (!(GPIO_ENTRADA & bit)) {}
    c = leer_csr(mcycle);
    *arriba = b - a; *periodo = c - a;
}

static void probar_pwm(u32 cual, u32 hz, u32 milesimas) {
    u32 arriba, periodo;
    pwm(cual, hz, milesimas);
    medir(cual - 1, &arriba, &periodo);
    imprimir("PWM "); imprimir_num(cual); imprimir(": "); imprimir_num(hz); imprimir(" Hz, en 1 ");
    imprimir_tiempo(arriba); imprimir(" de cada "); imprimir_tiempo(periodo); imprimir_car('\n');
    u32 debe = FRECUENCIA / hz, error = debe / 200 + 16;                          // Medio por ciento, más lo que tarda en leer
    COMPROBAR(periodo - debe + error < 2 * error);
    COMPROBAR(arriba - debe / 1000 * milesimas + error < 2 * error);
}

int main(void) {
    imprimir("Sueltos se leen "); imprimir_hex(GPIO_ENTRADA); imprimir_car('\n');    // Sin nada conectado, ffffffff

    // Uno por uno en 0, con los demás sueltos: si dos se tocan, se nota
    for (u32 k = 0; k < 32; k++) {
        GPIO_DIRECCION = 1u << k;
        esperar(200);                              // Lo que tardan en subir solos los demás
        COMPROBAR(GPIO_ENTRADA == ~(1u << k));
    }
    GPIO_DIRECCION = 0xFFFFFFFF;                   // Y todos juntos
    for (u32 k = 0, v = 0x55AA33CC; k < 100; k++, v = v * 1664525 + 1013904223) {
        GPIO_SALIDA = v;
        esperar(20);
        COMPROBAR(GPIO_ENTRADA == v);
    }
    GPIO_B_SALIDA = 0x1234;                        // El puerto B solo, sin tocar el A
    GPIO_A_SALIDA = 0xABCD;
    esperar(20);
    COMPROBAR(GPIO_B_ENTRADA == 0x1234 && GPIO_A_ENTRADA == 0xABCD);
    GPIO_DIRECCION = 0;
    imprimir("32 pines: cada uno por su lado, ninguno se toca con otro\n");

    probar_pwm(1, 1000, 250);                      // El brillo de un LED, a la cuarta parte
    probar_pwm(1, 440, 500);                       // Un la, en una bocina
    probar_pwm(2, 50, 75);                         // Un servo a la mitad: 1.5 ms cada 20

    escribir_csr(mtvec, (u32)atender);
    escribir_csr(mie, 1 << 18 | 1 << 19);
    pwm(1, 1000, 500); pwm(2, 2000, 500);          // De aquí en adelante, los dos avisan en cada vuelta
    poner_csr(mstatus, 1 << 3);
    esperar(FRECUENCIA / 20);
    quitar_csr(mstatus, 1 << 3);
    T1_PERIODO = 0; T2_PERIODO = 0; GPIO_FUNCION = 0;
    imprimir("Avisos en 50 ms: "); imprimir_num(avisos[0]); imprimir(" y "); imprimir_num(avisos[1]); imprimir_car('\n');
    COMPROBAR(avisos[0] - 49 < 3 && avisos[1] - 99 < 3);
    return 0;
}
