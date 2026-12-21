// misiri.h: lo que necesita un programa en C para correr en MISIRI.
#ifndef MISIRI_H
#define MISIRI_H

typedef unsigned char      u8;
typedef unsigned short     u16;
typedef unsigned int       u32;
typedef unsigned long long u64;
typedef signed char        s8;
typedef short              s16;
typedef int                s32;
typedef long long          s64;

// ---- Aparatos del bus externo. Los cuatro primeros los simula tb/tb_programas.sv
#define CONSOLA (*(volatile u32 *)0x20000000)   // Escribir: imprime un carácter (en la placa, por la UART)
#define FIN     (*(volatile u32 *)0x20000004)   // Escribir: termina el programa; 0 = todo bien
#define LINEAS  (*(volatile u32 *)0x20000008)   // Escribir: sube esas líneas de interrupción, 1 a 7
#define AZAR    (*(volatile u32 *)0x2000000C)   // Leer: un número al azar
#define LEDS    (*(volatile u32 *)0x20000010)   // En la placa AX7035B: bit k en 1 prende el LED k+1
#define DISPLAY (*(volatile u32 *)0x20000014)   // En la placa: seis dígitos hex (bits 23:0) y sus puntos (29:24)
#define UART_ESTADO (*(volatile u32 *)0x20000018) // En la placa: bit 0, la UART está mandando; bit 1, hay bytes por leer
#define UART_DATO   (*(volatile u32 *)0x2000001C) // En la placa: leer saca el más viejo de una cola de 16

// ---- Temporizador: una interrupción en la línea 0 cada PERIODO ciclos; 0 lo detiene
#define TIMER_PERIODO (*(volatile u32 *)0x40000000)
#define TIMER_CUENTA  (*(volatile u32 *)0x40000004)   // Ciclos desde el último aviso; solo lectura

// ---- Memoria flash W25Q o N25Q
#define FLASH         ((const volatile u32 *)0x30000000)   // Se lee como cualquier memoria
#define FLASH_LIBRE   0x20000                           // Antes de aquí, el programa guardado (128 KiB)
#define FLASH_PROTEGIDA 0xF1A5                        // Resultado si se borra o graba antes de FLASH_LIBRE
#define SPI_BYTE      (*(volatile u32 *)0x40000008)   // Escribir manda un byte; leer da el que llegó
#define SPI_SELECCION (*(volatile u32 *)0x4000000C)   // 1: hablar con el chip byte por byte
u32  flash_identificar(void);                         // EF4017: W25Q64; EF4018: W25Q128; FFFFFF: no hay
void flash_borrar(u32 dir);                           // Los 4 KiB del sector; quedan en 0xFF. dir >= FLASH_LIBRE
void flash_grabar(u32 dir, const void *datos, u32 n); // n bytes, ya borrados, desde dir >= FLASH_LIBRE

// ---- Registros de control
#define leer_csr(r)        ({ u32 v_; asm volatile ("csrr %0, " #r : "=r"(v_)); v_; })
#define escribir_csr(r, v) asm volatile ("csrw " #r ", %0" :: "rK"((u32)(v)))
#define poner_csr(r, v)    asm volatile ("csrs " #r ", %0" :: "rK"((u32)(v)))
#define quitar_csr(r, v)   asm volatile ("csrc " #r ", %0" :: "rK"((u32)(v)))

// ---- Resultado. Si algo no se cumple, el programa termina con el número de línea
void fin(u32 resultado) __attribute__((noreturn));
#define COMPROBAR(bien) do { if (!(bien)) fin(__LINE__); } while (0)

void imprimir_car(char c);                            // En la placa, espera a que la UART esté libre
char leer_car(void);                                  // Espera a que llegue un byte por la UART
void imprimir(const char *texto);
void imprimir_num(u32 n);
void imprimir_hex(u32 n);
void imprimir_tiempo(u32 ciclos);                     // Lo que tardan a 50 MHz: 879006 da "17.58 ms"
u32  bcd(u32 n);                                      // n en decimal para DISPLAY: 1234 da 0x1234; seis cifras

#endif
