# Manual del programador

Cómo escribir un programa para MISIRI, correrlo en la PC y pasarlo a Vivado. Los ejemplos están completos: se pueden copiar y correr tal cual.

1. [Preparar la PC](#1-preparar-la-pc)
2. [El primer programa](#2-el-primer-programa)
3. [La aplicación](#3-la-aplicación)
4. [Qué ofrece `misiri.h`](#4-qué-ofrece-misirih)
5. [La memoria](#5-la-memoria)
6. [Cuánto tarda](#6-cuánto-tarda)
7. [Hacer algo cada cierto tiempo](#7-hacer-algo-cada-cierto-tiempo)
8. [Guardar datos en la flash](#8-guardar-datos-en-la-flash)
9. [En ensamblador](#9-en-ensamblador)
10. [Pasar el programa a Vivado](#10-pasar-el-programa-a-vivado)
11. [Si algo falla](#11-si-algo-falla)

---

## 1. Preparar la PC

Hacen falta dos cosas, en Windows. No se necesita Vivado ni una placa.

1. **`MISIRI.exe`**, que se descarga de la [página de versiones](https://github.com/noescine/misiri-core/releases). Es un solo archivo y no se instala. Como no está firmado, Windows puede mostrar un aviso la primera vez. También se puede construir desde el código, con `ide\compilar.cmd`; usa el compilador que ya trae Windows.
2. **Un compilador GCC para RISC-V.** En la aplicación, *Ayuda > Descargar un compilador* abre la página de [xPack GNU RISC-V Embedded GCC](https://github.com/xpack-dev-tools/riscv-none-elf-gcc-xpack/releases). Se descarga el `.zip` para `win32-x64` y se descomprime. Si la aplicación no lo encuentra sola, se elige `riscv-none-elf-gcc.exe` en *Programa > Elegir compilador*. Si la PC ya tiene ESP-IDF, usa el suyo.

## 2. El primer programa

Abrir `MISIRI.exe`, escribir esto y presionar **F5**:

```c
#include "misiri.h"

int main(void) {
    u32 suma = 0;
    for (u32 k = 1; k <= 100; k++) suma += k;

    imprimir("La suma de 1 a 100 es ");
    imprimir_num(suma);
    imprimir("\n");
    return 0;               // 0 quiere decir que todo salió bien
}
```

En la consola aparece `La suma de 1 a 100 es 5050`. Abajo, cuántos ciclos tardó, y cuánto tiempo sería con un reloj de 50 MHz.

![La aplicación con el ejemplo mandelbrot ya ejecutado](img/aplicacion.png)

El menú *Ejemplos* trae los once programas del repo: son un buen punto de partida.

## 3. La aplicación

| Tecla | Qué hace |
|---|---|
| **F5** | Compila y ejecuta |
| **F6** | Solo compila |
| **F10** | Ejecuta una instrucción y se detiene |
| **Shift+F5** | Detiene el programa |
| **Ctrl+E** | Exporta el `.hex` para Vivado |
| **Ctrl+N**, **Ctrl+O**, **Ctrl+S** | Nuevo en C, abrir y guardar |
| **F1** | Abre este manual |

| Pestaña | Qué muestra |
|---|---|
| Consola | Lo que imprime el programa |
| Mensajes | Errores y avisos del compilador |
| Registros | Los 32 registros en hexadecimal, como entero y como punto flotante |
| Instrucciones | Lo que generó el compilador; con **F10** marca la que sigue |

![Los registros durante una ejecución paso a paso](img/registros.png)

La aplicación no solo da el mismo resultado que el procesador: cuenta los mismos ciclos, incluidas las esperas de la flash.

También funciona desde la terminal:

```
MISIRI.exe --compilar programa.c      Deja programa.hex junto al código
MISIRI.exe --correr programa.hex      Lo ejecuta
```

## 4. Qué ofrece `misiri.h`

| Nombre | Para qué |
|---|---|
| `u8 u16 u32 u64`, `s8 s16 s32 s64` | Enteros sin y con signo, según sus bits |
| `imprimir(texto)`, `imprimir_num(n)`, `imprimir_hex(n)` | Escribir en la consola |
| `COMPROBAR(condición)` | Si no se cumple, termina el programa con el número de línea |
| `fin(resultado)` | Termina el programa desde cualquier parte; 0 es que todo salió bien |
| `leer_csr(r)`, `escribir_csr(r, v)`, `poner_csr(r, bits)`, `quitar_csr(r, bits)` | Registros de control, como `mcycle` o `mstatus` |
| `TIMER_PERIODO`, `TIMER_CUENTA` | El [temporizador](#7-hacer-algo-cada-cierto-tiempo) |
| `FLASH`, `flash_borrar`, `flash_grabar`, `flash_identificar` | La [memoria flash](#8-guardar-datos-en-la-flash) |
| `LINEAS`, `AZAR` | Subir líneas de interrupción y leer un número al azar, para pruebas |

No hay biblioteca estándar de C: no existen `printf` ni `malloc`.

`CONSOLA`, `FIN`, `LINEAS` y `AZAR` los simulan la aplicación y las pruebas. En el circuito, lo que responde en esas direcciones es lo que se conecte al bus externo.

## 5. La memoria

| Dirección | Qué hay | Tamaño |
|---|---|---|
| `0x00000000` | El programa y sus constantes; solo lectura | 64 KiB |
| `0x10000000` | Las variables y la pila | 64 KiB |
| `0x20000000` | Bus externo: consola y lo que se conecte | 256 MiB |
| `0x30000000` | La flash; se lee como memoria | 16 MiB |
| `0x40000000` | Temporizador y SPI | 4 registros |

Cualquier otra dirección causa una trampa. El compilador reparte el programa solo; hay que cuidar tres cosas:

- **Un `const` grande va en la memoria del programa** y no ocupa la de datos.
- **La pila comparte los 64 KiB con las variables** y nadie avisa si se encima con ellas: los arreglos grandes conviene declararlos `static`.
- **Los datos van alineados.** Leer un `u32` en una dirección que no sea múltiplo de 4 es una trampa.

## 6. Cuánto tarda

Cada instrucción tarda siempre lo mismo, sin importar los datos:

| Ciclos | Qué |
|---|---|
| 1 | Casi todo: sumar, multiplicar, comparar, saltar, leer y escribir variables |
| 2 | Sumar, restar y multiplicar `float`; convertir de entero a `float` |
| 6 | Dividir, enteros o `float`; raíz cuadrada |
| 134 | Leer un dato de la flash |

Con un reloj de 50 MHz, un ciclo son 20 ns. Para medir un tramo se lee el contador `mcycle` antes y después:

```c
#include "misiri.h"

int main(void) {
    volatile float a = 1.5f, b = 2.25f;

    u32 antes = leer_csr(mcycle);
    float c = a * b + 0.5f;
    u32 ciclos = leer_csr(mcycle) - antes - 1;      // 1: lo que tarda la primera lectura

    imprimir_num(ciclos); imprimir(" ciclos, resultado x1000 = ");
    imprimir_num((u32)(c * 1000)); imprimir("\n");
    return 0;
}
```

Imprime `5 ciclos, resultado x1000 = 3875`. Cada vez que se corra dará 5, y con otros números también.

**`float` sí, `double` no.** El procesador calcula `float` directamente. Con `double` cada operación se vuelve una función de cientos de instrucciones: multiplicar dos tarda unos 500 ciclos en lugar de 2. Las constantes llevan `f`: `0.5f`, porque `0.5` es `double`.

## 7. Hacer algo cada cierto tiempo

El temporizador interrumpe el programa cada `TIMER_PERIODO` ciclos y sigue contando solo, así que los avisos no se atrasan aunque la tarea tarde.

```c
#include "misiri.h"

static volatile u32 avisos;

static void __attribute__((interrupt("machine"), aligned(4))) cada_milisegundo(void) {
    avisos++;
}

int main(void) {
    escribir_csr(mtvec, (u32)cada_milisegundo);   // A dónde ir
    escribir_csr(mie, 1 << 16);                   // Aceptar la línea 0, la del temporizador
    poner_csr(mstatus, 1 << 3);                   // Permitir interrupciones
    TIMER_PERIODO = 50000;                        // 1 ms con un reloj de 50 MHz

    while (avisos < 10) asm volatile ("wfi");     // Dormir hasta el siguiente aviso
    TIMER_PERIODO = 0;

    imprimir("pasaron 10 ms: "); imprimir_num(leer_csr(mcycle)); imprimir(" ciclos\n");
    return 0;
}
```

- Hay ocho líneas de interrupción. La 0 es la del temporizador; de la 1 a la 7 llegan de afuera. La línea *n* se acepta con el bit 16 + *n* de `mie`.
- La función no recibe ni devuelve nada, y lleva `interrupt("machine")`: así el compilador guarda y recupera los registros.
- Las variables que comparte con el resto del programa se declaran `volatile`.
- Desde el aviso del temporizador hasta la primera instrucción de la función pasan siempre 3 ciclos, si las interrupciones están permitidas. Ni una lectura de la flash a medias lo cambia: se abandona y se repite al volver.

## 8. Guardar datos en la flash

La flash es una W25Q128 de Winbond: conserva los datos sin energía. Leer es inmediato en el código, porque aparece en `0x30000000` como cualquier memoria. Para escribir hay que borrar primero.

```c
#include "misiri.h"

int main(void) {
    u32 medidas[4] = { 10, 20, 30, 40 };

    flash_borrar(0x10000);                              // Un sector: 4 KiB, quedan en unos
    flash_grabar(0x10000, medidas, sizeof medidas);     // Hasta 256 bytes

    u32 suma = 0;
    for (u32 k = 0; k < 4; k++) suma += FLASH[0x10000 / 4 + k];   // Se lee como memoria
    COMPROBAR(suma == 100);
    return 0;
}
```

- Las direcciones de `flash_borrar` y `flash_grabar` cuentan desde el inicio del chip. `FLASH[n]` cuenta palabras de 4 bytes.
- Se borra por sectores de 4 KiB, aunque solo se quiera cambiar un byte.
- Se graban hasta 256 bytes a la vez, sin cruzar un múltiplo de 256.
- Borrar y grabar tardan lo que el chip necesite, y la función espera a que termine. Es lo único que no tiene un tiempo fijo.

## 9. En ensamblador

*Archivo > Nuevo en ensamblador*. Un archivo `.S` que define `_start` corre solo, sin `misiri.h` ni código de arranque:

```asm
    .section .init, "ax"
    .globl _start
_start:
    li   t0, 10             # Cuántos faltan
    li   a0, 0              # La suma
1:  add  a0, a0, t0
    addi t0, t0, -1
    bnez t0, 1b

    addi a0, a0, -55        # 0 si la suma es 55
    li   t1, 0x20000004     # FIN
    sw   a0, 0(t1)
2:  wfi
    j    2b
```

Las instrucciones y lo que hace cada una están en el [documento de arquitectura](arquitectura/arquitectura.pdf), sección 5. El punto flotante usa los registros de siempre: se escribe `fadd.s a0, a1, a2`, y no hay `f0` a `f31`.

## 10. Pasar el programa a Vivado

El programa entra al circuito como un archivo `.hex`: texto con una instrucción de 32 bits por renglón. Vivado lo lee al sintetizar y deja la memoria de programa ya llena.

1. Exportarlo con **Ctrl+E**.
2. Darle ese archivo a Vivado, de una de estas dos maneras:

   **Con el script del repo**, desde la raíz y con Vivado cerrado:

   ```
   vivado -mode batch -source scripts/vivado/build.tcl -tclargs synth ruta/programa.hex
   ```

   En lugar de `synth`, `impl` también coloca y rutea. Sin ruta, usa `sw/hex/basico.hex`.

   **En un diseño propio**, con el parámetro `IMEM_FILE` de `misiri_soc`:

   ```verilog
   misiri_soc #(.IMEM_FILE("C:/ruta/programa.hex")) soc ( /* puertos */ );
   ```

Al cambiar el programa hay que volver a sintetizar.

## 11. Si algo falla

| Qué aparece | Qué significa |
|---|---|
| *No encontré un compilador de RISC-V* | Falta el [paso 2 de la preparación](#1-preparar-la-pc) |
| *Terminó con resultado* y un número | Falló el `COMPROBAR` de esa línea, o `main` no devolvió 0 |
| *Trampa inesperada, causa* y un número | El programa hizo algo que no se puede. La tabla siguiente dice qué |
| `undefined reference to 'printf'` | No hay biblioteca estándar; usar `imprimir` |
| `region 'dmem' overflowed` | Las variables no caben en 64 KiB |
| El programa no termina | **Shift+F5** y luego **F10**: muestra en qué instrucción está |

| Causa | Qué pasó |
|---|---|
| 0 | Saltó a una dirección que no es múltiplo de 4 |
| 1 | Quiso ejecutar donde no hay memoria |
| 2 | La instrucción no existe, o ese registro de control no existe o es de solo lectura |
| 3 | Llegó a un `ebreak` |
| 4 y 6 | Leyó o escribió un dato sin alinear |
| 5 y 7 | Leyó o escribió donde no hay nada, o donde no se puede |
| 11 | Llegó a un `ecall` sin haber puesto quién lo atienda |

Si un programa da un resultado en la aplicación y otro en la simulación de Vivado, es un error del proyecto: [repórtalo](https://github.com/noescine/misiri-core/issues) con el código.
