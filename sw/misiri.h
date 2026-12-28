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

// ---- El reloj del núcleo en la placa: ciclos por segundo
#define FRECUENCIA 60000000
#define CUADRO_720 ((u32)(FRECUENCIA * 1237500ull / 74218750))   // Ciclos de un cuadro de 1280x720: 1/60 s

// ---- Aparatos del bus externo. Los cuatro primeros los simula tb/tb_programas.sv
#define CONSOLA (*(volatile u32 *)0x20000000)   // Escribir: imprime un carácter (en la placa, por la UART y en HDMI1)
#define FIN     (*(volatile u32 *)0x20000004)   // Escribir: termina el programa; 0 = todo bien
#define LINEAS  (*(volatile u32 *)0x20000008)   // Escribir: sube esas líneas de interrupción, 1 a 7
#define AZAR    (*(volatile u32 *)0x2000000C)   // Leer: un número al azar
#define LEDS    (*(volatile u32 *)0x20000010)   // En la placa AX7035B: bit k en 1 prende el LED k+1
#define DISPLAY (*(volatile u32 *)0x20000014)   // En la placa: seis dígitos hex (bits 23:0) y sus puntos (29:24)
#define UART_ESTADO (*(volatile u32 *)0x20000018) // En la placa: bit 0, la terminal o la salida escogida ocupadas; bit 1, hay bytes por leer
#define UART_DATO   (*(volatile u32 *)0x2000001C) // En la placa: leer saca el más viejo de una cola de 16 (primero la de la UART, luego la del USB). Interrupción 5: llegó uno
#define SALIDA      (*(volatile u32 *)0x2000003C) // En la placa: por dónde sale CONSOLA. Bit 0, la UART; bit 1, el USB 2.0. Al empezar, por donde se cargó el programa

// ---- HDMI1 en la placa: 1920x1080 a 30 Hz o 1280x720 a 60. Atrás, una imagen en la DDR3; encima, la terminal de texto
#define VIDEO_MODO       (*(volatile u32 *)0x20000038) // 0: 1920x1080 a 30 Hz; 1: 1280x720 a 60, con sw. Más 2: sin sonido, para un monitor DVI. Leído, el que ya se ve
#define PANTALLA         (*(volatile u32 *)0x20000020) // Escribir pone un carácter solo en la terminal; bit 0, ocupada
#define PANTALLA_CURSOR  (*(volatile u32 *)0x20000024) // fila << 8 | columna, con sw
#define PANTALLA_FORMATO (*(volatile u32 *)0x20000030) // columnas | renglones << 8 | tamaño << 16 | opaca << 20; la borra
#define PANTALLA_LUGAR   (*(volatile u32 *)0x20000034) // x | y << 16: su esquina de arriba a la izquierda, en pixeles
#define GRAFICO_ESCALA   (*(volatile u32 *)0x20000028) // 0: sin imagen; 1 a 15: pixeles por punto de la imagen. Leído, bit 8: DDR3 lista
#define GRAFICO_PAGINA   (*(volatile u32 *)0x2000002C) // La imagen que se ve, de 0 a 31; leído, la que ya se ve
#define GRAFICO_PALETA   ((volatile u32 *)0x20000400)  // 256 colores 0x00RRGGBB, con sw; no se leen
#define GRAFICO_IMAGEN(p) ((volatile u8 *)(0x28000000 + (p) * 0x400000)) // Solo se escribe: el punto (x, y) es [y * 2048 + x]
#define GRAFICO_RENGLON  2048                           // Bytes de un renglón de la imagen, use los que use
void pantalla_formato(u32 columnas, u32 renglones, u32 tamano, u32 opaca); // 1-240, 1-67, 0-2 (letras de 8x16 << tamaño)
void pantalla_lugar(u32 x, u32 y);
void grafico_esperar(void);                           // Hasta que la DDR3 esté lista (al encender tarda unos ms)
void grafico_ver(u32 pagina, u32 escala);             // Escoge la imagen y espera a que se vea
void video_modo(u32 modo);                            // 0 o 1 (VIDEO_MODO), y espera a que se vea
void grafico_renglon(u32 pagina, u32 y, const u8 *puntos, u32 n); // n puntos (múltiplo de 4) desde x = 0

// ---- gpu, en la placa: dibuja en las imágenes de la DDR3 sin el núcleo. Las órdenes entran a una cola
// de 64 y se hacen en orden; con la cola llena, el núcleo espera. Se escriben con sw. Un lugar es GPU_LUGAR
#define GPU_ESTADO  (*(volatile u32 *)0x20001000)     // Bit 0: queda algo por hacer; 14:8: lugares libres en la cola. Escribir deja en 0 los registros, como al empezar
#define GPU_DESTINO (*(volatile u32 *)0x20001004)     // Lugar de la esquina de arriba a la izquierda
#define GPU_ORIGEN  (*(volatile u32 *)0x20001008)     // Lo mismo, de lo que se copia
#define GPU_TAMANO  (*(volatile u32 *)0x2000100C)     // ancho | alto << 16, en puntos, hasta 4095
#define GPU_LLENAR  (*(volatile u32 *)0x20001010)     // Llena el rectángulo con este color
#define GPU_COPIAR  (*(volatile u32 *)0x20001014)     // Copia, con las opciones de abajo; no debe encimarse con el origen
#define GPU_AVISO   (*(volatile u32 *)0x20001018)     // Interrupción 1 cuando termine todo lo anterior
#define GPU_CARGAR  (*(volatile u32 *)0x2000101C)     // Copia el rectángulo del origen a la memoria de gpu, desde este byte
#define GPU_U       (*(volatile u32 *)0x20001020)     // Punto de la textura donde empieza un tramo, en 16.16: da la vuelta en la orilla
#define GPU_V       (*(volatile u32 *)0x20001024)
#define GPU_DU      (*(volatile u32 *)0x20001028)     // Lo que avanza por cada punto, en 16.16, o por cada f en perspectiva
#define GPU_DV      (*(volatile u32 *)0x2000102C)
#define GPU_DL      (*(volatile u32 *)0x20001030)     // Lo que cambia el nivel de luz, en 16.16 con signo
#define GPU_TRAMO   (*(volatile u32 *)0x20001034)     // Pinta tantos puntos como el ancho, con las opciones de abajo
// Medio triángulo: usa también U, V, DU, DV y DL. gpu_triangulo los llena; al terminar quedan listos para la otra mitad
#define GPU_L         (*(volatile u32 *)0x20001038)   // Nivel de luz en el primer renglón, en 16.16 con signo
#define GPU_DLY       (*(volatile u32 *)0x2000103C)   // Lo que cambia por renglón la luz
#define GPU_XI        (*(volatile u32 *)0x20001040)   // Lado izquierdo, en 16.16 desde el destino, nunca negativo: el primer punto
#define GPU_DXI       (*(volatile u32 *)0x20001044)   // Lo que cambia por renglón
#define GPU_XD        (*(volatile u32 *)0x20001048)   // Lado derecho: el primer punto que ya no se pinta
#define GPU_DXD       (*(volatile u32 *)0x2000104C)
#define GPU_DUY       (*(volatile u32 *)0x20001050)   // Lo que cambian por renglón u y v
#define GPU_DVY       (*(volatile u32 *)0x20001054)
#define GPU_Z         (*(volatile u32 *)0x20001058)   // Z en 16.16: de 0 a 65535, menor es más cerca
#define GPU_DZ        (*(volatile u32 *)0x2000105C)   // Por punto
#define GPU_DZY       (*(volatile u32 *)0x20001060)   // Por renglón
#define GPU_IMAGEN_Z  (*(volatile u32 *)0x20001064)   // La imagen, de 0 a 31, que guarda la Z: 2 bytes por punto; se borra llenándola con 255
#define GPU_TRIANGULO (*(volatile u32 *)0x20001068)   // Pinta tantos renglones como el alto: medio triángulo
#define GPU_LUGAR(p, x, y)  ((p) * 0x400000 + (y) * 2048 + (x))   // El punto (x, y) de la imagen p
#define GPU_TRANSPARENTE(c) (0x100 | (c))             // Opciones de copiar: el color c del origen no se pinta
#define GPU_ESPEJO_X        0x200                     // De izquierda a derecha
#define GPU_ESPEJO_Y        0x400                     // De arriba a abajo
#define GPU_ESCALA(n)       ((n) << 12)               // Cada punto del origen, de n x n, de 1 a 15
#define GPU_ABAJO           0x200                     // Opciones de un tramo, además de GPU_TRANSPARENTE: hacia abajo, no a la derecha
#define GPU_PERSPECTIVA(d)  (0x400 | (d) << 23)       // f = 65536 / d; d, de 1 a 511, sube de uno en uno: un piso, desde el horizonte
#define GPU_D_BAJA          0x800                     // d baja: un techo, hacia el horizonte
#define GPU_TEXTURA(n, lado) ((n) << 12 | (lado) >> 5 << 17)      // Empieza en el byte n * 256, múltiplo de su tamaño; lado: 16, 32 o 64
#define GPU_LUZ(l)          (((l) & 15) << 19)        // Nivel de luz donde empieza, de -8 a 7; se recorta de 0 a 7
#define GPU_LUCES           8192                      // Para GPU_CARGAR: las texturas, del byte 0 al 8191; desde aquí, 8 niveles de 256 colores
#define GPU_CON_Z           (1 << 19)                 // Opción de un triángulo, además de GPU_TEXTURA y GPU_TRANSPARENTE: solo lo que no tape otro
typedef struct { float x, y, z, u, v, luz; } gpu_vertice;  // x, y: puntos de la imagen; z: de 0 a 32767; u, v: puntos de la textura; luz: de 0 a 7
void gpu_cargar(u32 origen, u32 interno, u32 ancho, u32 alto);
// El triángulo a, b, c, si va en el sentido del reloj (si no, está de espaldas). Se puede asomar por las orillas de
// una pantalla de ANCHO puntos: x, de -(2048 - ANCHO) a 2047, y con GPU_CON_Z, de -(1024 - ANCHO) a 1023
void gpu_triangulo(u32 imagen, const gpu_vertice *a, const gpu_vertice *b, const gpu_vertice *c, u32 opciones);
void gpu_llenar(u32 destino, u32 ancho, u32 alto, u32 color);
void gpu_copiar(u32 origen, u32 destino, u32 ancho, u32 alto, u32 opciones);  // El tamaño es el del origen
void gpu_esperar(void);                               // Hasta que no quede nada: antes de escribir encima de lo que dibuja

// ---- Pines de J9, en la placa: el puerto A en los pines 3 a 18 del conector y el B en los 19 a 34. 3.3 V, no aguantan
// 5. Empiezan de entrada y, sin nada conectado, se leen en 1. Con las palabras completas, A es 15:0 y B 31:16
#define GPIO_SALIDA      (*(volatile u32 *)0x20000040) // Lo que saca cada pin de salida
#define GPIO_DIRECCION   (*(volatile u32 *)0x20000044) // 1: de salida
#define GPIO_ENTRADA     (*(volatile u32 *)0x20000048) // Lo que hay en cada pin, también en los de salida
#define GPIO_A_SALIDA    (*(volatile u16 *)0x20000040)
#define GPIO_B_SALIDA    (*(volatile u16 *)0x20000042)
#define GPIO_A_DIRECCION (*(volatile u16 *)0x20000044)
#define GPIO_B_DIRECCION (*(volatile u16 *)0x20000046)
#define GPIO_A_ENTRADA   (*(volatile u16 *)0x20000048)
#define GPIO_B_ENTRADA   (*(volatile u16 *)0x2000004A)
#define GPIO_FUNCION     (*(volatile u32 *)0x2000004C) // Con sw. Bit 0: A0 saca el PWM 1; 1: A1, el PWM 2; 2 y 3: A2 y A3, SONIDO, izquierdo y derecho

// ---- Dos temporizadores de 16 bits con PWM, en la placa: interrupciones 2 y 3. Se escriben con sw
#define T1_PREESCALA (*(volatile u32 *)0x20000050)    // La cuenta sube uno cada PREESCALA + 1 ciclos
#define T1_PERIODO   (*(volatile u32 *)0x20000054)    // Cuenta de 0 a PERIODO - 1 y avisa; 0 lo detiene
#define T1_COMPARA   (*(volatile u32 *)0x20000058)    // El PWM está en 1 mientras la cuenta es menor. Cambia al empezar un periodo
#define T1_CUENTA    (*(volatile u32 *)0x2000005C)    // Solo lectura
#define T2_PREESCALA (*(volatile u32 *)0x20000060)
#define T2_PERIODO   (*(volatile u32 *)0x20000064)
#define T2_COMPARA   (*(volatile u32 *)0x20000068)
#define T2_CUENTA    (*(volatile u32 *)0x2000006C)
void pwm(u32 cual, u32 frecuencia, u32 milesimas);     // El 1 en A0 o el 2 en A1, a esa frecuencia (Hz), en 1 esas milésimas del tiempo

// ---- Sonido, en la placa: 48,000 muestras por segundo (una cada 1,250 ciclos), de dos canales, por HDMI1; con GPIO_FUNCION, también en A2 y A3
#define SONIDO (*(volatile u32 *)0x20000070)          // Escribir mete una muestra a la cola de 256; llena, el núcleo espera. Leído, cuántas caben. Interrupción 4 con 128 o menos, desde que se escribe la primera
#define SONIDO_MUESTRA(izq, der) ((u32)(u16)(izq) | (u32)(der) << 16) // De -32768 a 32767 cada una

// ---- Efectos y música ya resueltos: ocho voces, de la 0 a la 7. Las toca la interrupción 4, y el programa solo dice qué suena
enum { ONDA_CUADRADA, ONDA_PULSO, ONDA_TRIANGULO, ONDA_SENO, ONDA_SIERRA, ONDA_RUIDO };
// nota: 60 es el do de en medio y cada semitono suma 1; sirve con fracción. volumen: hasta 255. Se apaga poco a poco en esos ms,
// y con 0 no se apaga. sube: los semitonos que cambia en ese tiempo, o que baja, si es negativo
void sonar(u32 voz, u32 forma, float nota, u32 volumen, u32 ms, float sube);
// Repite las notas en esa voz mientras el programa sigue: c d e f g a b son do re mi fa sol la si, con + o - si llevan sostenido o bemol;
// r, un silencio. El número de después dice cuántos tiempos dura, de esos ms. o4 escoge la octava, > sube una y < baja una. Con un
// punto al final no se repite. notas en 0 la calla
void musica(u32 voz, const char *notas, u32 forma, u32 volumen, u32 ms);
void sonido_atender(void);                            // Solo si el programa ya puso su manejador en mtvec: que la llame cuando mcause sea 0x80000014

// ---- I2C, en la placa: 0, la EEPROM (0x50 y 0x51, 256 bytes cada una); 1, el sensor de temperatura (0x48); 2, J9: SCL en el pin 35 y SDA en el 36
#define I2C_ORDEN  (*(volatile u32 *)0x20000078)      // Un byte, con las opciones de abajo. Leído: bit 9, ocupado; bit 8, nadie contestó; 7:0, el que llegó
#define I2C_MODO   (*(volatile u32 *)0x2000007C)      // Las líneas (0 a 2), a 100 kHz; más I2C_RAPIDO, a 375
#define I2C_RAPIDO 4
#define I2C_INICIO 0x100                              // Antes del byte, un inicio
#define I2C_FINAL  0x200                              // Después, un final
#define I2C_LEER   0x400                              // Leer un byte en vez de mandarlo
#define I2C_ULTIMO 0x800                              // Es el último que se lee
void i2c_abrir(u32 modo);                             // Escoge las líneas y saca del paso a quien se quedó a medias
u32  i2c(u32 direccion, const void *manda, u32 n, void *recibe, u32 m); // Manda n bytes y luego recibe m. 1 si contestaron; con n y m en 0, si está ahí

// ---- Red, en la placa: Ethernet a 100 Mb. Guarda una trama que llegó y una que sale. En las palabras, el primer byte es 7:0
#define RED_ESTADO (*(volatile u32 *)0x20000080)      // Bit 31, llegó una trama; 30, enviando; 10:0, sus bytes sin el CRC. Escribir la suelta: mientras, las demás se pierden
#define RED_DATO   (*(volatile u32 *)0x20000084)      // Leer da la palabra que sigue de la que llegó; escribir mete la que sigue de la que va a salir
#define RED_ENVIA  (*(volatile u32 *)0x20000088)      // Escribir sus bytes, de 60 a 1514, la manda con su CRC
#define RED_CHIP   (*(volatile u32 *)0x2000008C)      // El JL2121. Bit 0, MDC; 1, MDIO (leído, lo que hay); 2, manda en MDIO; 3, prendido; 4, activa RED_ENVIA y lo que llega
u32  red_abrir(void);                                 // Prende el chip y espera el enlace: tarda 3 segundos, y si no hay cable, 6. 1 si lo hay
u32  red_recibir(void *trama);                        // Si llegó una, la copia y da sus bytes; si no, 0. trama: 1516 bytes, desde un número par
void red_enviar(const void *trama, u32 n);            // n de 14 a 1514, desde un número par. Si no llega a 60, la completa

// ---- Productos, en la placa: un renglón de pesos de 2 bits (0 a 3, que valen -3, -1, 1 y 3) por un vector de 8 bits con signo, 16 de una vez
#define PRODUCTO_VECTOR (*(volatile u32 *)0x20000090) // Escribir mete los cuatro valores que siguen
#define PRODUCTO_PESOS  (*(volatile u32 *)0x20000094) // Escribir multiplica los 16 pesos que siguen y los suma
#define PRODUCTO_SUMA   (*(volatile u32 *)0x20000098) // La del último renglón, un ciclo después de su último peso
#define PRODUCTO_LARGO  (*(volatile u32 *)0x2000009C) // De cuántos grupos de 16 es el vector, de 1 a 16. Escribirlo empieza uno nuevo
static inline void producto_vector(const s8 *v, u32 grupos) {   // v, alineado a 4
    PRODUCTO_LARGO = grupos;
    for (u32 i = 0; i < 4 * grupos; i++) PRODUCTO_VECTOR = ((const u32 *)v)[i];
}
static inline s32 producto_renglon(const u32 *pesos, u32 grupos) { // 2 ciclos por cada 16 pesos
    #pragma GCC unroll 16
    for (u32 i = 0; i < grupos; i++) PRODUCTO_PESOS = pesos[i];
    asm volatile("nop");
    return (s32)PRODUCTO_SUMA;
}

// ---- Internet, con el cable en el módem. Una dirección son sus cuatro bytes en orden: 192.168.1.50 es 0x3201A8C0
typedef struct { u32 direccion, mascara, puerta, nombres; } red_datos;
extern red_datos red_placa;                           // La de la placa, 0 si no tiene; la del módem es puerta
u32  red_pedir(void);                                 // Prende la red y pide una dirección (DHCP): de 4 a 10 segundos. 1 si se la dieron
u32  red_atender(void);                               // Contesta a quien pregunte por la placa o le haga ping, y conserva la dirección: hay que llamarla seguido. 1 si fue un ping
u32  red_buscar(const char *nombre);                  // La dirección de "google.com" o de "8.8.8.8"; 0 si no existe
u32  red_ping(u32 direccion);                         // Los ciclos que tardó en volver; 0 si no volvió en un segundo
u32  red_web(const char *direccion, u32 (*recibe)(const u8 *datos, u32 n)); // Pide "example.com/pagina", sin cifrar, y le da a recibe lo que va llegando, desde los encabezados; mientras espera, recibe(0, 0): con 1, la deja. 1 si llegó completa
void imprimir_direccion(u32 direccion);               // 192.168.1.50

// ---- Temporizador: una interrupción en la línea 0 cada PERIODO ciclos; 0 lo detiene
#define TIMER_PERIODO (*(volatile u32 *)0x40000000)
#define TIMER_CUENTA  (*(volatile u32 *)0x40000004)   // Ciclos desde el último aviso; solo lectura

// ---- Memoria flash W25Q o N25Q
#define FLASH         ((const volatile u32 *)0x30000000)   // Se lee como cualquier memoria
#define FLASH_LIBRE   0x20000                           // Antes de aquí, el programa guardado (128 KiB)
#define FLASH_PROTEGIDA 0xF1A5                        // Resultado si se borra o graba antes de FLASH_LIBRE
extern u32 flash_libre;                               // Vale FLASH_LIBRE. Solo grabador.c, que guarda ese programa, la baja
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

// ---- Paso a paso con GDB, por la UART: depurar() detiene ahí el programa hasta que GDB se conecte y diga. El temporizador y
// mtvec son suyos: un programa con interrupciones, o con musica, se depura sin ellas
void depurar_empezar(void);
#define depurar() do { depurar_empezar(); __asm__ volatile ("ebreak"); } while (0)

// ---- Copiar y llenar memoria. GCC también las llama por su cuenta, como al copiar una estructura grande
void *memcpy(void *destino, const void *origen, u32 n);   // Sin que se encimen
void *memmove(void *destino, const void *origen, u32 n);  // Aunque se encimen
void *memset(void *destino, int valor, u32 n);
int   memcmp(const void *a, const void *b, u32 n);

void imprimir_car(char c);                            // En la placa, espera a que la pantalla y la salida escogida estén libres
void pantalla_car(char c);                            // Solo en la terminal de HDMI1, sin esperar a la UART
void pantalla_cursor(u32 fila, u32 columna);
char leer_car(void);                                  // Espera a que llegue un byte por la UART o por el USB
void imprimir(const char *texto);
void imprimir_num(u32 n);
void imprimir_hex(u32 n);
void imprimir_tiempo(u32 ciclos);                     // Lo que tardan en la placa: 879006 da "14.65 ms"
u32  bcd(u32 n);                                      // n en decimal para DISPLAY: 1234 da 0x1234; seis cifras

#endif
