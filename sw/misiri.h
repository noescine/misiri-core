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

// ---- Aparatos del bus externo. Los simula tb/tb_programas.sv
#define CONSOLA (*(volatile u32 *)0x20000000)   // Escribir: imprime un carácter
#define FIN     (*(volatile u32 *)0x20000004)   // Escribir: termina el programa; 0 = todo bien
#define LINEAS  (*(volatile u32 *)0x20000008)   // Escribir: sube esas líneas de interrupción
#define AZAR    (*(volatile u32 *)0x2000000C)   // Leer: un número al azar

// ---- Registros de control
#define leer_csr(r)        ({ u32 v_; asm volatile ("csrr %0, " #r : "=r"(v_)); v_; })
#define escribir_csr(r, v) asm volatile ("csrw " #r ", %0" :: "rK"((u32)(v)))
#define poner_csr(r, v)    asm volatile ("csrs " #r ", %0" :: "rK"((u32)(v)))
#define quitar_csr(r, v)   asm volatile ("csrc " #r ", %0" :: "rK"((u32)(v)))

// ---- Resultado. Si algo no se cumple, el programa termina con el número de línea
void fin(u32 resultado) __attribute__((noreturn));
#define COMPROBAR(bien) do { if (!(bien)) fin(__LINE__); } while (0)

void imprimir(const char *texto);
void imprimir_num(u32 n);
void imprimir_hex(u32 n);

#endif
