// pintar: un lienzo en HDMI1, a 1280 x 720 y 60 Hz. Las flechas mueven el pincel, y seguidas van más aprisa; la barra
// espaciadora lo baja o lo sube; del 1 al 0 se escoge el color, y el mismo otra vez lo aclara o lo oscurece; + y -, el
// grosor. l, r y c marcan donde empieza una línea, una caja o un círculo, y otra vez lo pintan (R y C, llenos); m, el
// espejo; z deshace, b borra todo y q termina. Todo lo pinta gpu; el núcleo no puede leer lo pintado, y no le hace falta.
#include "misiri.h"

enum { ANCHO = 1280, BARRA = 32, ALTO = 720 - 64 - BARRA,                // Abajo, los colores y 64 pixeles de texto
       VISTA = 0, LIENZO = 1, ANTES = 2, PASADOS = 28,                   // Lo que se ve, lo pintado sin el pincel, y cómo iba antes
       FONDO = 0, PINCEL = 31, GRIS = 32, MAYOR = 40 };                  // Lugares en la paleta: del 1 al 30, diez colores en tres tonos
enum { ARRIBA = 'A' | 0x80, ABAJO, DERECHA, IZQUIERDA };                 // Las flechas, con el bit 7

static const u32 colores[10] = { 0xffffff, 0xff4040, 0x40d040, 0x4080ff, 0xffd040, 0xd040ff, 0x40e0e0, 0xff9020, 0x909090, 0x905830 };
static u32 espejo, primero, guardados;                // primero y guardados: qué imágenes tienen algo que deshacer

static inline float raiz(float x) { asm ("fsqrt.s %0, %0" : "+r"(x)); return x; }
static void lleno(u32 imagen, s32 x0, s32 y0, s32 x1, s32 y1, u32 c) {   // De esquina a esquina, sin salirse; y del otro lado, si hay espejo
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > ANCHO - 1) x1 = ANCHO - 1;
    if (y1 > ALTO - 1) y1 = ALTO - 1;
    if (x0 > x1 || y0 > y1) return;
    gpu_llenar(GPU_LUGAR(imagen, x0, y0), x1 - x0 + 1, y1 - y0 + 1, c);
    if (espejo) gpu_llenar(GPU_LUGAR(imagen, ANCHO - 1 - x1, y0), x1 - x0 + 1, y1 - y0 + 1, c);
}
static void ovalo(u32 imagen, float cx, float cy, float rx, float ry, u32 c) {     // Lleno, renglón por renglón
    for (s32 y = (s32)(cy - ry); y <= (s32)(cy + ry); y++) {
        float d = ((float)y - cy) / ry;
        if (d * d < 1) { float a = rx * raiz(1 - d * d); lleno(imagen, (s32)(cx - a + 0.5f), y, (s32)(cx + a + 0.5f) - 1, y, c); }
    }
}
static void punto(u32 imagen, s32 x, s32 y, u32 grosor, u32 c) {
    if (grosor < 3) lleno(imagen, x, y, x + grosor - 1, y + grosor - 1, c);
    else ovalo(imagen, (float)x, (float)y, (float)grosor * 0.5f, (float)grosor * 0.5f, c);
}
static void linea(u32 imagen, s32 x0, s32 y0, s32 x1, s32 y1, u32 grosor, u32 c) { // Puntos seguidos, sin que quede hueco entre ellos
    s32 dx = x1 - x0, dy = y1 - y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, paso = grosor < 6 ? 1 : grosor / 5, n = ((ax > ay ? ax : ay) + paso - 1) / paso;
    for (s32 k = 0; k <= n; k++) punto(imagen, x0 + (n ? dx * k / n : 0), y0 + (n ? dy * k / n : 0), grosor, c);
}
static void figura(u32 imagen, char cual, s32 x0, s32 y0, s32 x1, s32 y1, u32 grosor, u32 c) {
    if (cual == 'l') linea(imagen, x0, y0, x1, y1, grosor, c);
    if (cual == 'R') lleno(imagen, x0 < x1 ? x0 : x1, y0 < y1 ? y0 : y1, x0 < x1 ? x1 : x0, y0 < y1 ? y1 : y0, c);
    if (cual == 'r') { linea(imagen, x0, y0, x1, y0, grosor, c); linea(imagen, x1, y0, x1, y1, grosor, c); linea(imagen, x1, y1, x0, y1, grosor, c); linea(imagen, x0, y1, x0, y0, grosor, c); }
    if (cual == 'c' || cual == 'C') {                 // Alrededor de donde empezó
        float dx = (float)(x1 - x0), dy = (float)(y1 - y0), r = raiz(dx * dx + dy * dy) + 0.5f;
        if (cual == 'C') { ovalo(imagen, (float)x0, (float)y0, r, r, c); return; }
        float a = r, b = 0;                           // Un ángulo tras otro, girando siempre lo mismo: 360 / 128 grados
        for (u32 k = 0; k < 128; k++) {
            float n = a * 0.99879546f - b * 0.04906767f, m = b * 0.99879546f + a * 0.04906767f;
            linea(imagen, x0 + (s32)a, y0 + (s32)b, x0 + (s32)n, y0 + (s32)m, grosor, c); a = n; b = m;
        }
    }
}

// Lo pintado se copia entero antes de cada cosa que se pueda deshacer: gpu tarda 9 ms
static void copiar(u32 de, u32 a) { gpu_copiar(GPU_LUGAR(de, 0, 0), GPU_LUGAR(a, 0, 0), ANCHO, ALTO, 0); }
static void guardar(void) {
    if (guardados == PASADOS) { primero = (primero + 1) % PASADOS; guardados--; }          // Se olvida la más vieja
    copiar(LIENZO, ANTES + (primero + guardados++) % PASADOS);
}
static void barra(u32 color, u32 tono, u32 grosor) {  // Los diez colores, con el escogido más alto, y el pincel
    gpu_llenar(GPU_LUGAR(VISTA, 0, ALTO), ANCHO, BARRA, GRIS);
    for (u32 k = 0; k < 10; k++) gpu_llenar(GPU_LUGAR(VISTA, 16 + 60 * k, ALTO + (k == color ? 4 : 12)), 52, k == color ? 24 : 12, 1 + 3 * k + (k == color ? tono : 0));
    gpu_llenar(GPU_LUGAR(VISTA, 640, ALTO + 16 - (grosor + 1) / 3), grosor * 4, 1 + grosor * 2 / 3, 1 + 3 * color + tono);
}

// Las teclas se guardan solas, cada 0.1 ms: mientras gpu pinta algo grande caben 65,535, y no se pierde ninguna
static volatile u8 cola[65536];
static volatile u16 pone, saca;                       // Dan la vuelta solos
static void __attribute__((interrupt("machine"), aligned(4))) guardar_teclas(void) {
    while (UART_ESTADO & 2 && (u16)(pone + 1) != saca) { cola[pone] = UART_DATO; pone++; }
}
static u32 siguiente(void) { while (pone == saca) {} u32 k = cola[saca]; saca++; return k; }
// Una tecla. Las flechas llegan en tres bytes, ESC, '[' y A, B, C o D, y salen como una sola
static u32 tecla(void) {
    u32 k = siguiente();
    if (k != 27) return k;
    siguiente();
    return siguiente() | 0x80;
}
static u32 descansa(void) {                           // ¿Pasaron 10 ms sin que llegara otra?
    for (u32 t = leer_csr(mcycle); leer_csr(mcycle) - t < FRECUENCIA / 100; ) if (pone != saca) return 0;
    return 1;
}

int main(void) {
    escribir_csr(mtvec, (u32)guardar_teclas);
    escribir_csr(mie, 1 << 16);                       // El temporizador es la línea 0
    poner_csr(mstatus, 1 << 3);
    TIMER_PERIODO = FRECUENCIA / 10000;
    video_modo(1);                                    // 1280 x 720 a 60 Hz
    grafico_esperar();
    GRAFICO_PALETA[FONDO] = 0x101820; GRAFICO_PALETA[PINCEL] = 0xFFFFFF; GRAFICO_PALETA[GRIS] = 0x283038;
    for (u32 k = 0; k < 30; k++) {                    // El color, más claro y más oscuro
        u32 v = colores[k / 3], r = 0;
        for (u32 s = 0; s < 24; s += 8) { u32 x = v >> s & 255; r |= (k % 3 == 0 ? x : k % 3 == 1 ? (k < 3 ? x * 3 / 4 : (x + 255) / 2) : x / 2) << s; }
        GRAFICO_PALETA[1 + k] = r;
    }
    gpu_llenar(GPU_LUGAR(LIENZO, 0, 0), ANCHO, ALTO, FONDO);
    copiar(LIENZO, VISTA); barra(0, 0, 6);
    gpu_esperar();                                    // Que ya esté limpia al verla
    grafico_ver(VISTA, 1);
    pantalla_formato(160, 4, 0, 1);                   // 4 renglones de 160 letras de 8 x 16, opacos
    pantalla_lugar(0, 720 - 64);

    s32 x = ANCHO / 2, y = ALTO / 2, x0 = 0, y0 = 0;
    u32 color = 0, tono = 0, grosor = 6, baja = 0, otra = 0, seguidas = 0, antes = 0;
    char forma = 0;                                   // La figura que se está poniendo, desde (x0, y0)
    for (;;) {
        u32 c = 1 + 3 * color + tono;
        if (forma) figura(VISTA, forma, x0, y0, x, y, grosor, c);        // Cómo quedaría
        punto(VISTA, x, y, grosor, c);
        u32 e = espejo; espejo = 0;                   // El pincel es uno: una cruz, con hueco en medio
        s32 h = grosor / 2 + 4;
        lleno(VISTA, x - h - 8, y, x - h, y, PINCEL); lleno(VISTA, x + h, y, x + h + 8, y, PINCEL);
        lleno(VISTA, x, y - h - 8, x, y - h, PINCEL); lleno(VISTA, x, y + h, x, y + h + 8, PINCEL);
        espejo = e;
        if (descansa()) {                             // El texto tarda varios ms: que no le quite el paso a las teclas
            DISPLAY = bcd(x % 1000 * 1000 + y) | 1 << (24 + 3);          // x.y, con las últimas tres cifras de x
            LEDS = color;
            imprimir("\fx "); imprimir_num(x); imprimir("  y "); imprimir_num(y); imprimir("  grosor "); imprimir_num(grosor);
            imprimir(forma ? "  figura: la misma tecla la pinta" : baja ? "  pintando" : "  sin pintar"); imprimir(espejo ? "  con espejo" : "");
            imprimir("\nFlechas: mover   Espacio: bajar o subir el pincel   1 a 0: color, y otra vez, su tono   + y -: grosor");
            imprimir("\nl: linea   r: caja   c: circulo   R y C: llenos (una vez marca donde empieza, la segunda lo pinta)   m: espejo");
            imprimir("\nz: deshacer   b: borrar   q: salir");
        }

        u32 k = tecla();                              // Espera la siguiente tecla
        u32 ahora = leer_csr(mcycle);                 // La misma flecha en menos de 0.1 s: cada vez más aprisa
        seguidas = k == otra && ahora - antes < FRECUENCIA / 10 ? seguidas + 1 : 0; otra = k; antes = ahora;
        s32 paso = seguidas < 3 ? 1 : seguidas < 12 ? 4 : 10, ax = x, ay = y;
        // Quita el pincel y la figura: vuelve lo pintado, pero solo donde estaban
        s32 izq = x, der = x, arr = y, aba = y, orilla = h + 9 + (s32)grosor;
        if (forma) {
            s32 r = forma == 'c' || forma == 'C' ? (x > x0 ? x - x0 : x0 - x) + (y > y0 ? y - y0 : y0 - y) : 0;    // El radio no pasa de esta suma
            if (x0 - r < izq) izq = x0 - r;
            if (x0 + r > der) der = x0 + r;
            if (y0 - r < arr) arr = y0 - r;
            if (y0 + r > aba) aba = y0 + r;
        }
        for (u32 q = 0; q <= espejo; q++) {
            s32 i = (q ? ANCHO - 1 - der : izq) - orilla, d = (q ? ANCHO - 1 - izq : der) + orilla, j = arr - orilla, f = aba + orilla;
            if (i < 0) i = 0;
            if (d > ANCHO) d = ANCHO;
            if (j < 0) j = 0;
            if (f > ALTO) f = ALTO;
            gpu_copiar(GPU_LUGAR(LIENZO, i, j), GPU_LUGAR(VISTA, i, j), d - i, f - j, 0);
        }
        if (k == ARRIBA) y = y > paso ? y - paso : 0;
        if (k == ABAJO) y = y < ALTO - 1 - paso ? y + paso : ALTO - 1;
        if (k == IZQUIERDA) x = x > paso ? x - paso : 0;
        if (k == DERECHA) x = x < ANCHO - 1 - paso ? x + paso : ANCHO - 1;
        if (k >= '0' && k <= '9') { u32 q = (k + 9 - '0') % 10; tono = q == color ? (tono + 1) % 3 : 0; color = q; }
        if (k == '+' && grosor < MAYOR) grosor += grosor < 8 ? 1 : 2;
        if (k == '-' && grosor > 1) grosor -= grosor <= 8 ? 1 : 2;
        if (k == 'm') espejo = !espejo;
        if (k == ' ') { baja = !baja; forma = 0; if (baja) guardar(); }  // Un trazo, desde que baja hasta que sube, se deshace junto
        if (k == 'l' || k == 'r' || k == 'c' || k == 'R' || k == 'C') {
            if (forma == (char)k) { guardar(); figura(LIENZO, forma, x0, y0, x, y, grosor, c); figura(VISTA, forma, x0, y0, x, y, grosor, c); forma = 0; }
            else { forma = k; x0 = x; y0 = y; }
            baja = 0;
        }
        if (k == 'z' && guardados) { copiar(ANTES + (primero + --guardados) % PASADOS, LIENZO); copiar(LIENZO, VISTA); baja = 0; forma = 0; }
        if (k == 'b') { guardar(); gpu_llenar(GPU_LUGAR(LIENZO, 0, 0), ANCHO, ALTO, FONDO); copiar(LIENZO, VISTA); forma = 0; }
        if (k == 'q') { TIMER_PERIODO = 0; return 0; }
        if (baja) { u32 n = 1 + 3 * color + tono; linea(LIENZO, ax, ay, x, y, grosor, n); linea(VISTA, ax, ay, x, y, grosor, n); }
        if (k < 0x80) barra(color, tono, grosor);
    }
}
