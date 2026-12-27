// depurar: un programa con un error, para encontrarlo con GDB en la placa. La suma sale bien y, después de llenar la semana,
// dice otra cosa. ¿Quién la cambió? Se carga por la UART, se suelta el puerto y, con el .elf que dejó el compilador:
//
//   riscv32-esp-elf-gdb -ex "set serial baud 921600" -ex "target remote \\.\COM3" programa.elf
//   break llenar         un punto de paro al empezar esa función
//   continue             sigue hasta ahí
//   watch todo.suma      y ahora, hasta que esta variable cambie
//   continue             se detiene justo después de la instrucción que la cambió
//   bt                   dónde está y quién la llamó
//   print todo           la semana, y la suma que ya no es
#include "misiri.h"

static struct { u32 dias[7], suma; } todo;

static __attribute__((noinline)) void llenar(u32 *dias, u32 cuantos) {
    for (u32 k = 0; k <= cuantos; k++)                       // El error: debe ser <
        dias[k] = 10 * k;
}

int main(void) {
    depurar();                                               // Aquí espera a GDB
    for (u32 k = 1; k <= 100; k++) todo.suma += k;
    imprimir("suma: "); imprimir_num(todo.suma); imprimir("\n");
    llenar(todo.dias, 7);
    imprimir("suma: "); imprimir_num(todo.suma); imprimir(todo.suma == 5050 ? "\n" : ", y nadie la toco\n");
    return 0;
}
