// faro: un faro que gira de noche y, por cada ping que le llega a la placa, un barco que entra a la bahía. Usa todo a la
// vez: la red, el sonido por HDMI, la GPU a 60 cuadros por segundo, los LEDs, el display y un PWM. Con el cable de red en el
// módem, desde otra computadora de esa red: ping y la dirección que sale arriba; si en 7 segundos nadie llama, la placa le
// hace ping al módem, y su respuesta es la que trae el barco. Los cuatro LEDs dicen hacia dónde apunta la luz, un LED
// en A0 (pin 3 de J9, con su resistencia) se enciende cuando te da en la cara y el display cuenta los barcos.
// Con b sale un barco sin red, m quita la música y q termina.
//
// Cómo se reparte el núcleo, de lo que puede esperar a lo que no:
//   main           la red, que a veces espera segundos enteros (red_pedir), y las teclas
//   interrupción 0 el temporizador, que cuenta justo un cuadro del video: se dibuja el siguiente
//   interrupción 1 la GPU terminó de dibujarlo: que se vea en el próximo cuadro
//   interrupción 4 el sonido, que corta también al dibujo: su cola no puede vaciarse
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, FONDO = 2, DIBUJOS = 3, MAR = 448,          // Las imágenes 0 y 1 son las que se ven
       LX = 985, LY = 194, HALO = 150, VUELTA = 480, BARCOS = 12,            // Dónde está la lámpara; una vuelta cada 8 segundos
       TIRA1 = 40, TIRA1_ALTO = 306, TIRA2 = 500, TIRA2_ALTO = 220,
       TORRE_ALTO = LY + HALO + 2 - 136 };        // Lo que cambia: el cielo por donde pasa la luz, y la bahía
// Los colores. Los primeros 128 son el cielo: 16 tonos de arriba a abajo por 8 niveles de luz
enum { CIELO, AGUA = 128, CHISPA = 144, PIEDRA = 160, BLANCO = 168, ROJO = 176, MADERA = 184, VELA = 188, TEJA = 196, OSCURO = 200, VENTANA, FAROL, NADA = 255 };

static u32 ruido(u32 x, u32 y) { u32 h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static inline float raiz(float x) { asm ("fsqrt.s %0, %0" : "+r"(x)); return x; }
static float onda(float x) { x -= (float)(s32)x; x = x * 2 - 1; return 4 * x * ((x < 0 ? -x : x) - 1); }    // Casi un seno, con x en vueltas
static float modulo(float x) { return x < 0 ? -x : x; }
static u32 mezcla(u32 a, u32 b, float t) {
    u32 r = 0;
    for (u32 s = 0; s < 24; s += 8) { s32 p = a >> s & 255, q = b >> s & 255; r |= (u32)(p + (s32)((float)(q - p) * t)) << s; }
    return r;
}
static void gama(u32 lugar, u32 n, u32 de, u32 a) { for (u32 k = 0; k < n; k++) GRAFICO_PALETA[lugar + k] = mezcla(de, a, (float)k / (float)(n - 1)); }

// ---- El fondo, que se calcula una vez
static u32 tono(s32 y) { static const u8 trama[4] = { 0, 2, 3, 1 }; u32 k = (u32)y / 7, t = k * 15 * 4 / 63 + trama[k & 3]; return t / 4 > 15 ? 15 : t / 4; }

static u32 torre(s32 x, s32 y) {
    float dx = (float)(x - LX), a = modulo(dx);
    if (y < 152) return a < 2 && y > 137 ? OSCURO : a * a + (float)((y - 146) * (y - 146)) < 20 ? ROJO + 5 : NADA;       // Pararrayos y remate
    if (y < 174) { float w = 25 * raiz(1 - (float)((174 - y) * (174 - y)) / 520); return a < w ? ROJO + (u32)(3.5f - 3 * dx / w) : NADA; }
    if (y < 216) return a > 20 ? NADA : a > 17 || modulo(a - 6.5f) < 1.5f || y < 177 ? OSCURO : FAROL;
    if (y < 232) return a > 40 ? NADA : y > 226 ? BLANCO + (u32)(3.5f - dx / 12) : y < 219 || (x & 7) == 1 ? OSCURO : a < 24 ? BLANCO + 2 : NADA;
    float w = 24 + (float)(y - 232) * 0.085f, s = dx / w;
    if (y > 450 || s < -1 || s > 1) return NADA;
    if (modulo(dx + 6) < 5 && (y + 34) % 74 < 16) return VENTANA;
    s32 luz = (s32)(6.9f - 5.5f * modulo(s + 0.35f) - 0.5f * s);
    return ((y + (s32)(9 * (1 - s * s))) / 37 & 1 ? ROJO : BLANCO) + (luz < 0 ? 0 : luz);
}

static u32 punto(s32 x, s32 y) {
    static float monte, antes = -1;                                       // La isla: una loma de piedra con pasto arriba
    if ((float)x != antes) {
        float f = ((float)x - 1010) * (1.0f / 268);
        antes = (float)x;
        monte = f < -1 || f > 1 ? 0 : 74 * raiz(1 - f * f) + 7 * onda((float)x * 0.013f) + 4 * onda((float)x * 0.041f) - 8;
    }
    u32 c = torre(x, y);
    if (c != NADA) return c;
    s32 cx = x - 868, cy = y - 430;                                       // La casa del farero
    if (cy > -58 && cy < -30 && modulo((float)cx) < (float)(76 + cy)) return TEJA + (u32)((cx / 7 + cy / 5) & 1) + (cx > 0 ? 0 : 2);
    if (cy > -56 && cy < -30 && cx > 18 && cx < 28) return TEJA;
    if (cy >= -30 && cy < 6 && cx > -40 && cx < 40) {
        if (cx > -8 && cx < 8 && cy > -20) return OSCURO;
        return cy > -21 && cy < -8 && modulo(modulo((float)cx) - 24) < 7 ? VENTANA : BLANCO + (cx < 0 ? 5 : 3);
    }
    if (monte > 0 && y > 500 - (s32)monte && y < 506 + (s32)(ruido(x >> 3, 1) & 7)) {
        s32 bajo = y - 500 + (s32)monte, t = 5 - (x - 740) / 120 - bajo / 26 + (s32)(ruido(x / 9 + y / 14, y / 11) % 4);
        return bajo < 5 + (s32)(ruido(x >> 1, 3) & 3) ? PIEDRA + 7 : PIEDRA + (t < 0 ? 0 : t > 6 ? 6 : t);
    }
    float lx = (float)(x - 215), ly = (float)(y - 366), d = lx * lx + ly * ly;                                       // La luna
    if (y < MAR) {
        if (d < 2300) return BLANCO + 7 - (d > 1950) - ((lx + 14) * (lx + 14) + (ly + 12) * (ly + 12) < 110 || (lx - 15) * (lx - 15) + (ly - 6) * (ly - 6) < 50 || (lx + 6) * (lx + 6) + (ly - 22) * (ly - 22) < 40);
        if (d > 9000 && ruido(x, y) % 1400 < (u32)(3 - y / 170)) return CHISPA + (ruido(y, x) & 15);
        s32 l = d < 9000 ? (s32)(3.6f - 3.6f * raiz(d) / 95) : 0;
        return CIELO + tono(y) + 16 * (u32)(l < 0 ? 0 : l);
    }
    s32 hondo = y - MAR, largo = 5 + hondo / 5;                            // El mar: rayas cada vez más largas, y las que brillan
    u32 h = ruido((u32)(x + (s32)(ruido(y >> 1, 7) & 63)) / (u32)largo, y >> 1);
    s32 lejos = x - 215 < 0 ? 215 - x : x - 215, t = hondo / 19 + (s32)(h >> 9 & 1);
    if (h % 100 < (lejos < 24 + hondo / 4 ? 46 : 5)) return CHISPA + (h >> 12 & 15);
    return AGUA + (t > 15 ? 15 : t);
}

// Un barco, en un cuadro de -1 a 1
static u32 barco(float x, float y, u32 color) {
    if (y > 0.56f) { float w = 0.86f - (y - 0.56f) * 0.9f; return y < 0.9f && x > -w && x < w + 0.1f ? MADERA + (y < 0.62f ? 3 : y < 0.72f ? 1 : 2) : NADA; }
    if (modulo(x + 0.03f) < 0.025f && y > -0.95f) return MADERA;
    if (y < -0.82f && x > 0 && x < 0.3f && y > -0.96f) return ROJO + 5;
    if (y > -0.8f && y < 0.46f && x < -0.07f && x > -0.07f - (y + 0.8f) * 0.56f) return VELA + color * 2 + (x > -0.3f);
    if (y > -0.7f && y < 0.46f && x > 0.02f && x < 0.02f + (y + 0.7f) * 0.62f) return VELA + color * 2 + (x < 0.3f);
    return (x - 0.72f) * (x - 0.72f) + (y - 0.46f) * (y - 0.46f) < 0.007f ? FAROL : NADA;
}
static const u16 LADO[3] = { 72, 100, 140 }, ORILLA[3] = { 0, 80, 184 };     // Tres tamaños, según qué tan cerca pasa, en DIBUJOS

static void preparar(void) {
    static u8 fila[ANCHO] __attribute__((aligned(4)));
    static const u32 cielo[5] = { 0x040818, 0x0C1A44, 0x2C2C6C, 0x78487C, 0xE08A68 };
    for (u32 l = 0; l < 8; l++) for (u32 t = 0; t < 16; t++)
        GRAFICO_PALETA[CIELO + l * 16 + t] = mezcla(mezcla(cielo[t * 4 / 15], cielo[t < 15 ? t * 4 / 15 + 1 : 4], (float)(t * 4 % 15) / 15), 0xFFF2C0, (float)l * 0.115f);
    gama(AGUA, 16, 0x6C5480, 0x061028); gama(PIEDRA, 7, 0x14161F, 0x747088); GRAFICO_PALETA[PIEDRA + 7] = 0x2E4A34;
    gama(BLANCO, 8, 0x4A4E66, 0xFFF8E8); gama(ROJO, 8, 0x3C0F1C, 0xE84A3C); gama(MADERA, 4, 0x3A2018, 0xC08850); gama(TEJA, 4, 0x4E1C1E, 0x9C443A);
    static const u32 velas[4] = { 0xFFF0D8, 0xF0A040, 0xD8504C, 0x58A8C0 };
    for (u32 k = 0; k < 4; k++) { GRAFICO_PALETA[VELA + 2 * k + 1] = velas[k]; GRAFICO_PALETA[VELA + 2 * k] = mezcla(velas[k], 0x20183C, 0.35f); }
    GRAFICO_PALETA[OSCURO] = 0x10121C; GRAFICO_PALETA[VENTANA] = 0xFFC858; GRAFICO_PALETA[FAROL] = 0xFFF0A0;

    for (s32 y = 0; y < ALTO; y++) { for (s32 x = 0; x < ANCHO; x++) fila[x] = punto(x, y); grafico_renglon(FONDO, y, fila, ANCHO); }
    for (s32 y = 0; y < TORRE_ALTO; y++) { for (s32 x = 0; x < 96; x++) fila[x] = torre(LX - 48 + x, 136 + y); grafico_renglon(DIBUJOS, 720 + y, fila, 96); }
    for (u32 n = 0; n < 3; n++) for (u32 y = 0; y < LADO[n]; y++) {
        for (u32 x = 0; x < 4u * LADO[n]; x++) {
            float paso = 2.0f / (float)LADO[n];
            fila[x] = barco((float)(x % LADO[n]) * paso - 1, (float)y * paso - 1, x / LADO[n]);
        }
        grafico_renglon(DIBUJOS, ORILLA[n] + y, fila, (4u * LADO[n] + 3) & ~3u);
    }
    // Para la luz: una textura con el tono de cada altura, y la tabla que los aclara
    for (u32 y = 0; y < 64; y++) { for (u32 x = 0; x < 64; x++) fila[x] = tono(y * 7); grafico_renglon(DIBUJOS, 512 + y, fila, 64); }
    for (u32 l = 0; l < 8; l++) { for (u32 c = 0; c < 256; c++) fila[c] = l * 16 + (c & 15); grafico_renglon(DIBUJOS, 600 + l, fila, 256); }
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 512), 0, 64, 64);
    gpu_cargar(GPU_LUGAR(DIBUJOS, 0, 600), GPU_LUCES, 256, 8);
    for (u32 p = 0; p < 2; p++) gpu_copiar(GPU_LUGAR(FONDO, 0, 0), GPU_LUGAR(p, 0, 0), ANCHO, ALTO, 0);
    gpu_esperar();
}

// ---- Un cuadro
static struct { float x; u32 hay, linea, color; } barcos[BARCOS];
static volatile u32 pedidos, cuadros, tarde, lista = 1;                    // lista: la imagen que se acaba de dibujar
static u32 salieron;

// Un triángulo de luz sobre el cielo. La textura pone en cada renglón el tono que ya tenía: con luz 0 no se nota dónde acaba
static void luz(u32 p, float ax, float ay, float al, float bx, float by, float cx, float cy, float orilla) {
    gpu_vertice a = { ax, ay, 0, 0, ay / 7, al }, b = { bx, by, 0, 0, by / 7, orilla }, c = { cx, cy, 0, 0, cy / 7, orilla };
    if ((bx - ax) * (cy - ay) > (cx - ax) * (by - ay)) gpu_triangulo(p, &a, &b, &c, GPU_TEXTURA(0, 64));
    else gpu_triangulo(p, &a, &c, &b, GPU_TEXTURA(0, 64));
}

static void cuadro(void) {
    // Un cuadro mide 1,000,421.05 ciclos y el temporizador cuenta 1,000,421: con las horas llega antes de que se vea el
    // anterior, y hay que esperar ese poco. Si la espera es larga, el dibujo no acabó a tiempo
    u32 p = lista, antes = leer_csr(mcycle);
    while (GRAFICO_PAGINA != p) ;
    tarde += leer_csr(mcycle) - antes > FRECUENCIA / 1000;
    p ^= 1;
    u32 t = ++cuadros;
    float vuelta = (float)(t % VUELTA) * (1.0f / VUELTA), de_lado = onda(vuelta + 0.25f), de_frente = onda(vuelta);

    for (u32 k = 0; k < 16; k++) {                                         // El mar y las estrellas brillan cambiando la paleta
        float b = onda((float)(t % 256) * (1.0f / 256) + (float)(k * 7 % 16) * (1.0f / 16));
        GRAFICO_PALETA[CHISPA + k] = mezcla(0x282C50, 0xF8E8D0, b < 0 ? 0 : b * b);
    }
    gpu_copiar(GPU_LUGAR(FONDO, 0, TIRA1), GPU_LUGAR(p, 0, TIRA1), ANCHO, TIRA1_ALTO, 0);
    gpu_copiar(GPU_LUGAR(FONDO, 0, TIRA2), GPU_LUGAR(p, 0, TIRA2), ANCHO, TIRA2_ALTO, 0);

    float brillo = modulo(de_frente);                                      // El resplandor, cuando un rayo apunta para acá
    brillo = brillo > 0.6f ? (brillo - 0.6f) * 2.5f : 0;
    if (brillo > 0) for (u32 k = 0; k < 16; k++) {
        float a = (float)k * (1.0f / 16), b = a + 1.0f / 16, r = HALO * (0.4f + 0.6f * brillo);
        luz(p, LX, LY, 7.9f * brillo, LX + r * onda(a + 0.25f), LY + r * onda(a), LX + r * onda(b + 0.25f), LY + r * onda(b), 0);
    }
    for (s32 lado = -1; lado < 2; lado += 2) {                             // Y los dos rayos: el que viene hacia acá se ve más ancho y más claro
        float x = de_lado * (float)lado * 1000, cerca = de_frente * (float)lado, alto = 52 + 30 * cerca;
        luz(p, LX, LY, 5.6f + 2 * cerca, LX + x, LY - alto, LX + x, LY + alto, 0);
    }
    gpu_copiar(GPU_LUGAR(DIBUJOS, 0, 720), GPU_LUGAR(p, LX - 48, 136), 96, TORRE_ALTO, GPU_TRANSPARENTE(NADA));      // La torre va encima de su luz

    while (salieron != pedidos) {                                          // Un barco nuevo, si hay lugar
        u32 k = 0, r = ruido(++salieron, 5);
        while (k < BARCOS && barcos[k].hay) k++;
        if (k < BARCOS) { barcos[k].linea = r % 3; barcos[k].color = r >> 8 & 3; barcos[k].x = -(float)LADO[r % 3]; barcos[k].hay = 1; }
        sonar(4, ONDA_SENO, 76, 110, 900, 0); sonar(5, ONDA_SENO, 88.1f, 50, 500, 0);          // La campana de la boya
        DISPLAY = bcd(salieron);
    }
    for (u32 n = 0; n < 3; n++) for (u32 k = 0; k < BARCOS; k++) if (barcos[k].hay && barcos[k].linea == n) {      // Primero los de atrás
        s32 x = (s32)barcos[k].x, a = LADO[n], y = 578 + 44 * (s32)n - a + (s32)(3.5f * onda((float)(t % 200) * 0.005f + (float)k * 0.3f)) + (s32)n * 22;
        s32 corta = x < 0 ? -x : 0;                                        // Entra por la izquierda, y sale por la parte de la imagen que no se ve
        if (corta < a) gpu_copiar(GPU_LUGAR(DIBUJOS, barcos[k].color * (u32)a + (u32)corta, ORILLA[n]), GPU_LUGAR(p, x + corta, y), a - corta, a, GPU_TRANSPARENTE(NADA));
        if (x > 0) gpu_llenar(GPU_LUGAR(p, x + a / 12, y + a * 19 / 20), a * 4 / 5 + ((t / 8 + k) & 7), 2, BLANCO + 5);
        barcos[k].x += 1.1f + 0.45f * (float)n;
        if (barcos[k].x > ANCHO) barcos[k].hay = 0;
    }
    lista = p;
    GPU_AVISO = 0;

    LEDS = 1u << (t % VUELTA * 4 / VUELTA);
    T1_COMPARA = (u32)((float)T1_PERIODO * brillo * brillo);
    if (t % 400 == 1) sonar(7, ONDA_RUIDO, 58, 16, 5000, -14);             // Una ola
}

static void __attribute__((interrupt("machine"), aligned(4))) manejador(void) {
    u32 causa = leer_csr(mcause);
    if (causa == 0x80000014) sonido_atender();
    else if (causa == 0x80000011) GRAFICO_PAGINA = lista;
    else {                                                                 // El dibujo deja pasar a las otras dos: guarda a dónde volver y abre
        u32 pc = leer_csr(mepc), estado = leer_csr(mstatus);
        quitar_csr(mie, 1 << 16); poner_csr(mstatus, 8);
        cuadro();
        quitar_csr(mstatus, 8); poner_csr(mie, 1 << 16);
        escribir_csr(mepc, pc); escribir_csr(mstatus, estado);
    }
}

// ---- Una barcarola en la menor, de seis tiempos
static const char canto[] =
    "o5e2dc3 c2o4b a3 g2a o5c3 d4r2 f2e d3 e2d c3 o4b2o5co4b g+2 a4r2 o5a3g2f e4g2 f3e2d c4e2 a3g2f e3dc2 o4b2o5dco4b2 a6",
    remo[] =
    "o3ao4eao5co4ae o3fo4cfafc o3cgo4eceo3g o3go4dgbgd o3dao4dfdo3a o3ao4eao5co4ae o3ebo4eg+eo3b o3ao4eao5co4ae"
    "o3fo4cfafc o3cgo4eceo3g o3dao4dfdo3a o3ao4eao5co4ae o3fo4cfafc o3cgo4eceo3g o3ebo4eg+eo3b o3ao4eao5co4ae";
static void tocar(u32 si) { musica(0, si ? canto : 0, ONDA_TRIANGULO, 70, 230); musica(1, si ? remo : 0, ONDA_SENO, 55, 230); }

int main(void) {
    video_modo(1);
    pantalla_formato(80, 1, 1, 0); pantalla_lugar(0, 4);
    grafico_esperar();
    preparar();
    pwm(1, 1000, 0);
    grafico_ver(1, 1);                                                     // Regresa al empezar un cuadro: desde ahí cuenta el temporizador
    escribir_csr(mtvec, (u32)manejador);
    TIMER_PERIODO = CUADRO_720;
    poner_csr(mie, 1 << 16 | 1 << 17); poner_csr(mstatus, 8);
    tocar(1);

    imprimir(" faro: buscando la red...");
    u32 hay = red_pedir(), con_musica = 1;
    imprimir("\f");
    if (hay) { imprimir(" faro: ping a "); imprimir_direccion(red_placa.direccion); imprimir(" y sale un barco"); }
    else imprimir(" faro: sin red; con b sale un barco");
    for (u32 ultimo = cuadros;;) {
        if (hay && red_atender() == 1) { pedidos++; ultimo = cuadros; }
        if (cuadros - ultimo > 420) {                                      // Nadie llama: que conteste el módem. Sin red, salen solos
            if (!hay || red_ping(red_placa.puerta)) pedidos++;
            ultimo = cuadros;
        }
        if (UART_ESTADO & 2) {
            u32 k = UART_DATO & 255;
            if (k == 'b') pedidos++;
            if (k == 'm') tocar(con_musica ^= 1);
            if (k == 'q') break;
        }
    }
    quitar_csr(mstatus, 8); TIMER_PERIODO = 0;
    imprimir("\n"); imprimir_num(cuadros); imprimir(" cuadros, "); imprimir_num(tarde); imprimir(" tarde, "); imprimir_num(salieron); imprimir(" barcos\n");
    return 0;
}
