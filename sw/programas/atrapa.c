// atrapa: caen frutas del árbol y hay que atraparlas con la canasta, que se mueve con a y d o con las flechas.
// La fruta tiembla antes de caer. Seis seguidas valen el doble, y luego el triple; cada 12 se sube de nivel y caen más
// aprisa. Una fruta en el suelo o una bomba en la canasta cuestan una vida; una estrella la regresa. m quita la música y q
// termina.
// Es el primer juego del manual (sección 6), ya crecido: varias cosas a la vez, dibujos, velocidad y otra partida.
//
// El fondo se calcula una vez y se guarda en otra imagen. Copiarlo entero se llevaría 62 % del cuadro, así que cada vez
// gpu nada más repone los pedazos donde había algo y dibuja encima: el núcleo casi no trabaja.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, DIBUJOS = 2, FONDO = 3, LADO = 48,      // Las imágenes 0 y 1 son las que se ven
       CESTA = 144, CESTA_ALTO = 76, CESTA_Y = 610, SUELO = 650,         // La canasta, y dónde se estrella lo que cae
       COSAS = 12, GOTAS = 48, VIDAS = 3 };
enum { MANZANA, NARANJA, CIRUELA, SANDIA, LIMON, BOMBA, ESTRELLA, TIPOS };
// Los colores, por gamas: de oscuro a claro
enum { CIELO = 1, CERRO = 33, LOMA = 41, PASTO = 49, HOJA = 61, TRONCO = 73, FRUTA = 81, MIMBRE = 193, BLANCO = 205 };

static u32 azar = 77;
static u32 siguiente(void) { azar ^= azar << 13; azar ^= azar >> 17; azar ^= azar << 5; return azar; }
static u32 ruido(u32 x, u32 y) { u32 h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static inline float raiz(float x) { asm ("fsqrt.s %0, %0" : "+r"(x)); return x; }
static float onda(float x) { x -= (float)(s32)x; x = x * 2 - 1; return 4 * x * (1 - (x < 0 ? -x : x)); }     // Un seno, con x en vueltas

static void gama(u32 lugar, u32 n, u32 de, u32 a) {
    for (u32 k = 0; k < n; k++) {
        u32 r = 0;
        for (u32 s = 0; s < 24; s += 8) { s32 x = de >> s & 255, y = a >> s & 255; r |= (u32)(x + (y - x) * (s32)k / (s32)(n - 1)) << s; }
        GRAFICO_PALETA[lugar + k] = r;
    }
}

// ---- El fondo: cielo, cerros, pasto y la copa del árbol de donde cae todo
static void fondo(void) {
    static u8 fila[ANCHO] __attribute__((aligned(4)));
    static s16 cerro[ANCHO], loma[ANCHO], copa[ANCHO];
    for (u32 x = 0; x < ANCHO; x++) {
        float f = (float)x * (1.0f / ANCHO);
        cerro[x] = (s32)(430 - 46 * onda(f * 1.3f + 0.1f) - 22 * onda(f * 3.7f + 0.4f));
        loma[x] = (s32)(540 - 24 * onda(f * 1.9f + 0.6f) - 9 * onda(f * 5.3f));
        copa[x] = (s32)(104 + 16 * onda(f * 5.0f) + 11 * onda(f * 13.0f + 0.3f) + 5 * onda(f * 31.0f));
    }
    for (s32 y = 0; y < ALTO; y++) {
        for (s32 x = 0; x < ANCHO; x++) {
            u32 r = ruido(x, y), c;
            if (y < cerro[x]) { c = (u32)(y * 31 * 4 / 470) + (r & 3); c = CIELO + (c / 4 > 31 ? 31 : c / 4); }      // El tramado borra los escalones
            else if (y < loma[x]) { s32 t = (26 - (y - cerro[x]) / 6 + (s32)(r & 3)) / 4; c = CERRO + (t < 0 ? 0 : t); }
            else if (y < 600) { s32 t = (26 - (y - loma[x]) / 4 + (s32)(r & 3)) / 4; c = LOMA + (t < 0 ? 0 : t); }
            else { u32 h = ruido(x >> 1, y >> 3); s32 t = 7 - (y - 600) / 24 + (s32)(h % 5) - 1; c = PASTO + (t < 0 ? 0 : t > 11 ? 11 : t); }       // Hierba: rayitas de pie
            fila[x] = c;
        }
        grafico_renglon(FONDO, y, fila, ANCHO);
    }
    gpu_llenar(GPU_LUGAR(FONDO, 0, 0), ANCHO, 70, HOJA);
    for (u32 n = 0; n < 3600; n++) {                        // Hojas sueltas: primero las de atrás, oscuras, y encima las de adelante
        u32 r = siguiente(); s32 cx = r % ANCHO, cy = (s32)((r >> 11 & 255) * (u32)copa[cx] / 255), giro = (s32)(r >> 19 & 15) - 8, tono = 2 + (s32)(n / 600) + (s32)(r >> 24 & 1);
        for (s32 b = -7; b <= 7; b++) for (s32 a = -13; a <= 13; a++) {
            s32 v = b * 8 - a * giro / 2, d = a * a * 3 + v * v / 8, t = tono + (v < 0 ? 2 : 0) - (v > -5 && v < 5 ? 2 : 0);       // Con luz arriba y su vena
            if (d < 400 && cy + b >= 0 && (u32)(cx + a) < ANCHO) GRAFICO_IMAGEN(FONDO)[(cy + b) * GRAFICO_RENGLON + cx + a] = HOJA + (t < 0 ? 0 : t > 11 ? 11 : t);
        }
    }
}

// ---- Los dibujos. Las frutas son esferas con luz de arriba a la izquierda, 16 tonos y un brillo; el 0 es transparente
static void dibujos(void) {
    static const u32 tinte[TIPOS] = { 0xE82020, 0xFF8A10, 0x8030A8, 0x38A038, 0xFFE030, 0x50586C, 0xFFC820 };
    for (u32 k = 0; k < TIPOS; k++) {
        gama(FRUTA + 16 * k, 13, 0x100810, tinte[k]); gama(FRUTA + 16 * k + 12, 4, tinte[k], 0xFFFFFF);
        for (u32 y = 0; y < LADO; y++) {
            static u8 fila[LADO] __attribute__((aligned(4)));
            for (u32 x = 0; x < LADO; x++) {
                float dx = ((float)x - 23.5f) / 21.0f, dy = ((float)y - 26.0f) / 20.0f, ax = dx < 0 ? -dx : dx;
                u32 c = 0;
                if (k == MANZANA) dy += 0.16f * (ax < 0.4f ? 1 - ax * 2.5f : 0) * (dy < 0 ? -1.0f : 0.5f);      // La hendidura
                if (k == LIMON) { dx *= 0.98f; dy *= 1.25f; if (ax > 0.86f) dy *= 1.7f; }
                float r = dx * dx + dy * dy;
                if (k == ESTRELLA) {                        // Cinco puntas: la distancia a cada una de cinco rectas
                    static const float n[5][2] = { { 0, 1 }, { 0.951f, 0.309f }, { 0.588f, -0.809f }, { -0.588f, -0.809f }, { -0.951f, 0.309f } };
                    u32 fuera = 0; float menor = 1;
                    for (u32 i = 0; i < 5; i++) { float d = 0.36f - n[i][0] * dx - n[i][1] * dy; fuera += d < 0; if (d < menor && d >= 0) menor = d; }
                    if (fuera < 2) c = FRUTA + 16 * k + (menor < 0.06f ? 8 : dx + dy < -0.1f ? 14 : 11);
                } else if (r < 1) {
                    float z = raiz(1 - r), luz = z * 0.70f - dx * 0.48f - dy * 0.53f;
                    s32 t = luz < 0.12f ? 2 : 2 + (s32)((luz - 0.12f) * 11.5f);
                    if (k == SANDIA && ((s32)(dx / (z + 0.35f) * 3.6f + 20 + 0.3f * onda(dy * 2 + 3)) & 1)) t -= t > 5 ? 4 : 1;      // Las rayas siguen la curva
                    if (k == NARANJA && ruido(x, y) % 6 == 0) t--;
                    if (k == CIRUELA && dx > 0.1f - 0.2f * dy * dy && dx < 0.18f - 0.2f * dy * dy) t -= 2;
                    if (k == BOMBA) t = t > 10 ? t : t * 3 / 4;
                    if (luz > 0.955f) t = 13 + (s32)((luz - 0.955f) * 65);
                    c = FRUTA + 16 * k + (t < 1 ? 1 : t > 15 ? 15 : t);
                }
                s32 tallo = 24 + (9 - (s32)y) / 3;          // El rabo, y una hoja; en la bomba, la mecha y su chispa
                if (y < 11 && k != ESTRELLA && k != LIMON && (s32)x >= tallo && (s32)x < tallo + 3) c = TRONCO + (y & 3);
                if ((k == MANZANA || k == NARANJA) && y >= 2 && y < 10) { s32 a = (s32)x - 34, b = (s32)y - 6; if (a * a + b * b * 6 < 50) c = HOJA + 6 + (b < 0 ? 3 : 0); }
                if (k == BOMBA && y < 8) { s32 a = (s32)x - 27, b = (s32)y - 3; if (a * a + b * b < 14) c = a * a + b * b < 5 ? BLANCO : FRUTA + 16 * ESTRELLA + 11; }
                fila[x] = c;
            }
            grafico_renglon(DIBUJOS, LADO * k + y, fila, LADO);
        }
    }
    for (s32 y = 0; y < CESTA_ALTO; y++) {                  // La canasta: mimbre trenzado, más angosta abajo, y su borde
        static u8 fila[CESTA] __attribute__((aligned(4)));
        s32 medio = CESTA / 2 - (y < 12 ? 0 : 4 + (y - 12) / 4);
        for (s32 x = 0; x < CESTA; x++) {
            s32 a = x - CESTA / 2, t; if (a < 0) a = -a - 1;
            if (a >= medio || (y > CESTA_ALTO - 8 && a > medio - (y - CESTA_ALTO + 8) * 2)) { fila[x] = 0; continue; }
            if (y < 12) t = 9 - (y > 6 ? (y - 6) : 0) - ((x + y) % 10 < 2 ? 3 : 0);                               // El borde, con sus vueltas
            else { u32 i = x / 12, j = (y - 12) / 8, u = x % 12, v = (y - 12) % 8; t = (i + j) & 1 ? 8 - (v < 1 || v > 6 ? 4 : 0) : 5 - (u < 2 || u > 9 ? 3 : 0) + (v == 3); }
            t -= a * a / 1300;                              // Redonda: más oscura en las orillas
            fila[x] = MIMBRE + (t < 0 ? 0 : t > 11 ? 11 : t);
        }
        grafico_renglon(DIBUJOS, 400 + y, fila, CESTA);
    }
}

// ---- Lo que se dibuja en cada cuadro, y lo que hay que reponer después en esa misma imagen
static struct { u32 lugar, tamano; } sucio[2][COSAS + GOTAS + 1];
static u32 sucios[2], p;                                    // p: la imagen que no se ve
static void ensuciar(s32 x, s32 y, u32 ancho, u32 alto) { sucio[p][sucios[p]].lugar = GPU_LUGAR(0, x, y); sucio[p][sucios[p]++].tamano = ancho | alto << 16; }
static void copiar(u32 v, s32 x, s32 y, u32 ancho, u32 alto) {
    ensuciar(x, y, ancho, alto);
    gpu_copiar(GPU_LUGAR(DIBUJOS, 0, v), GPU_LUGAR(p, x, y), ancho, alto, GPU_TRANSPARENTE(0));
}
static void limpiar(void) {
    for (u32 k = 0; k < sucios[p]; k++) {
        GPU_ORIGEN = GPU_LUGAR(FONDO, 0, 0) + sucio[p][k].lugar; GPU_DESTINO = GPU_LUGAR(p, 0, 0) + sucio[p][k].lugar;
        GPU_TAMANO = sucio[p][k].tamano; GPU_COPIAR = 0;
    }
    sucios[p] = 0;
}

static struct { u32 tipo, espera; float x, y, vy; } cosas[COSAS];       // espera: cuadros que falta que se suelte. tipo TIPOS: no hay
static struct { float x, y, vx, vy; u32 color, vida; } gotas[GOTAS];
static u32 gota;
static void salpicar(float x, float y, u32 color, u32 n) {
    while (n--) {
        u32 r = siguiente();
        gotas[gota].x = x; gotas[gota].y = y; gotas[gota].vx = (float)(r & 255) * 0.05f - 6.4f; gotas[gota].vy = -(float)(r >> 8 & 255) * 0.035f - 2;
        gotas[gota].color = color + (r >> 16) % 6; gotas[gota].vida = 26 + (r >> 20 & 15); gota = (gota + 1) % GOTAS;
    }
}

// Lo que se oye. Voces: 0, la melodía; 1, los acordes, nota por nota; 2, el bajo; de la 4 a la 6, los efectos
static u32 sin_musica;
static void tocar_musica(u32 si) {
    si = si && !sin_musica;
    musica(0, si ? "o5e2g2>c3<b" "a2e2c4" "f2a2>c2d2<" "b6r2" "g2e2g3a" "b2g2e4" "a2f2b2>d2<" ">c6<r2"
                   ">c2<a2f2a2" "b2g2d2g2" "g2b2e2g2" "a2>c2e4<" ">f2e2d2c2<" "b2>d2<g4" ">e2c2<g2>d2<" ">c6<r2" : 0, ONDA_SENO, 80, 170);
    musica(1, si ? "cgegcgeg" "<a>ece<a>ece" "<f>c<a>c<f>c<a>c" "<g>d<b>d<g>d<b>d" "cgegcgeg" "<ebgbebgb>" "<f>c<a>c<g>d<b>d" "cgegc4"
                   "<f>c<a>c<f>c<a>c" "<g>d<b>d<g>d<b>d" "<ebgbebgb>" "<a>ece<a>ece" "<f>c<a>c<f>c<a>c" "<g>d<b>d<g>d<b>d" "cgeg<g>d<b>d" "cgegc4" : 0, ONDA_TRIANGULO, 50, 170);
    musica(2, si ? "o3c8<a8f8g8>c8<e8f4g4>c8" "<f8g8e8a8f8g8>c4<g4>c8" : 0, ONDA_TRIANGULO, 100, 170);
}

static u32 partida(u32 record) {                            // Devuelve los puntos; con q, un uno y 31 ceros
    u32 puntos = 0, vidas = VIDAS, racha = 0, buenas = 0, nivel = 1, falta = 40, parte = 0, cambio = 1;
    float x = (ANCHO - CESTA) / 2, vx = 0;
    for (u32 k = 0; k < COSAS; k++) cosas[k].tipo = TIPOS;
    tocar_musica(1);
    for (u32 t = 0;; t++) {
        // Leer: cada letra empuja la canasta. Con la tecla apretada Windows la repite, y entre una y otra se desliza
        while (UART_ESTADO & 2) {
            u8 k = UART_DATO;
            if (k == 'q') return 1u << 31;
            if (k == 'm') { sin_musica ^= 1; tocar_musica(vidas); }
            if (k == 'a' || (parte == 2 && k == 'D')) vx = vx > 0 ? -7 : vx - 7;
            if (k == 'd' || (parte == 2 && k == 'C')) vx = vx < 0 ? 7 : vx + 7;
            parte = k == 27 ? 1 : parte == 1 && k == '[' ? 2 : 0;
        }
        // Mover
        vx = vx > 15 ? 15 : vx < -15 ? -15 : vx * 0.93f;
        x += vx;
        if (x < 0) { x = 0; vx = 0; }
        if (x > ANCHO - CESTA) { x = ANCHO - CESTA; vx = 0; }
        if (vidas && --falta == 0) {                        // Otra cosa más en el árbol
            u32 r = siguiente(), k = 0;
            falta = nivel > 8 ? 26 : 74 - 6 * nivel;
            while (k < COSAS && cosas[k].tipo != TIPOS) k++;
            if (k < COSAS) {
                u32 q = r % 100;
                cosas[k].tipo = q < 4 && vidas < VIDAS ? ESTRELLA : q < 12 + 2 * nivel && buenas > 4 ? BOMBA : (r >> 8) % 5;
                cosas[k].espera = 45; cosas[k].x = (float)(20 + (r >> 12) % (ANCHO - LADO - 40)); cosas[k].y = (float)(56 + (r >> 24) % 24);
                cosas[k].vy = 2.2f + 0.45f * (float)nivel;
            }
        }
        for (u32 k = 0; k < COSAS; k++) {
            u32 q = cosas[k].tipo;
            if (q == TIPOS || (cosas[k].espera && cosas[k].espera--)) continue;
            cosas[k].y += cosas[k].vy; cosas[k].vy += 0.035f;
            float medio = cosas[k].x + LADO / 2 - x, abajo = cosas[k].y + LADO;
            if (abajo > CESTA_Y + 14 && abajo < CESTA_Y + 50 && medio > 6 && medio < CESTA - 6) {      // Adentro
                if (q == BOMBA) { vidas -= vidas > 0; racha = 0; sonar(6, ONDA_RUIDO, 76, 200, 500, -36); sonar(4, ONDA_TRIANGULO, 45, 230, 300, -20); salpicar(x + CESTA / 2, CESTA_Y, FRUTA + 16 * NARANJA + 6, 24); }
                else if (q == ESTRELLA) { vidas += vidas < VIDAS; puntos += 50; musica(5, "o6ceg>ce4.", ONDA_CUADRADA, 55, 60); salpicar(cosas[k].x + LADO / 2, CESTA_Y, FRUTA + 16 * ESTRELLA + 9, 20); }
                else { racha++; puntos += 10 * (racha > 12 ? 3 : racha > 6 ? 2 : 1); if (++buenas % 12 == 0) { nivel++; musica(5, "o5g2>c2e2g4.", ONDA_CUADRADA, 60, 70); }
                       sonar(4, ONDA_PULSO, racha < 18 ? 67 + racha : 85, 70, 130, 5); salpicar(cosas[k].x + LADO / 2, CESTA_Y, FRUTA + 16 * q + 8, 7); }
                cosas[k].tipo = TIPOS; cambio = 1;
            } else if (abajo > SUELO) {                     // Al suelo: la bomba y la estrella no cuestan
                if (q < BOMBA) { vidas -= vidas > 0; racha = 0; cambio = 1; sonar(6, ONDA_RUIDO, 84, 140, 160, -26); }
                salpicar(cosas[k].x + LADO / 2, SUELO - 8, FRUTA + 16 * q + 7, 14);
                cosas[k].tipo = TIPOS;
            }
        }
        // Dibujar
        limpiar();
        for (u32 k = 0; k < COSAS; k++) if (cosas[k].tipo != TIPOS) {
            s32 tiembla = cosas[k].espera && cosas[k].espera < 30 ? (s32)(t >> 1 & 3) - ((t >> 1 & 3) == 3 ? 3 : 1) : 0;
            copiar(LADO * cosas[k].tipo, (s32)cosas[k].x + tiembla * 2, (s32)cosas[k].y, LADO, LADO);
        }
        copiar(400, (s32)x, CESTA_Y, CESTA, CESTA_ALTO);    // Después de las frutas: así caen adentro
        u32 vivas = 0;
        for (u32 k = 0; k < GOTAS; k++) if (gotas[k].vida) {
            gotas[k].vida--; vivas = 1;
            gotas[k].x += gotas[k].vx; gotas[k].y += gotas[k].vy; gotas[k].vy += 0.32f;
            s32 gx = (s32)gotas[k].x, gy = (s32)gotas[k].y, l = 3 + gotas[k].vida / 8;
            if (gx < 0 || gx > ANCHO - 8 || gy < 0 || gy > ALTO - 8) continue;
            ensuciar(gx, gy, l, l); gpu_llenar(GPU_LUGAR(p, gx, gy), l, l, gotas[k].color);
        }
        if (cambio) {                                       // El texto, solo cuando cambia
            cambio = 0;
            DISPLAY = bcd(puntos); LEDS = (1 << vidas) - 1;
            pantalla_cursor(0, 0); imprimir("Puntos "); imprimir_num(puntos); imprimir("   Vidas "); imprimir_num(vidas); imprimir("   Nivel "); imprimir_num(nivel);
            imprimir(racha > 12 ? "   Racha: triple" : racha > 6 ? "   Racha: doble " : "                "); imprimir("   Mejor "); imprimir_num(puntos > record ? puntos : record); imprimir("     ");
        }
        gpu_esperar();
        grafico_ver(p, 1);                                  // Mostrar, en cuanto empiece el cuadro siguiente
        p ^= 1;
        if (!vidas && !vivas) return puntos;                // Al terminar, que acaben de caer las gotas
    }
}

int main(void) {
    grafico_esperar();
    video_modo(1);                                          // 1280 x 720 a 60 cuadros por segundo
    pantalla_formato(80, 2, 1, 0); pantalla_lugar(0, 0);
    imprimir("Sembrando...\n");
    gama(CIELO, 32, 0x3080D8, 0xE8F8FF); gama(CERRO, 8, 0x7898B8, 0xB0C8E0); gama(LOMA, 8, 0x407048, 0x88B878);
    gama(PASTO, 12, 0x1C4818, 0x90D050); gama(HOJA, 12, 0x0C2C10, 0x78C048); gama(TRONCO, 8, 0x382010, 0xA07038); gama(MIMBRE, 12, 0x381C08, 0xF0C078);
    GRAFICO_PALETA[BLANCO] = 0xFFFFFF;
    fondo(); dibujos();
    for (u32 k = 0; k < 2; k++) gpu_copiar(GPU_LUGAR(FONDO, 0, 0), GPU_LUGAR(k, 0, 0), ANCHO, ALTO, 0);
    gpu_esperar(); grafico_ver(0, 1); p = 1;
    for (u32 record = 0;;) {
        imprimir("\fAtrapa las frutas con a y d o con las flechas, y deja pasar las bombas.\nUna tecla para empezar; m, la música; q para salir");
        if (leer_car() == 'q') return 0;
        azar = leer_csr(mcycle) | 1;                        // Cuándo se apretó la tecla: otra partida cada vez
        imprimir_car('\f');
        u32 puntos = partida(record);
        tocar_musica(0);
        if (puntos >> 31) return 0;
        musica(4, "o5g2e2c2<g6.", ONDA_PULSO, 80, 110);
        if (puntos > record) record = puntos;
        imprimir("\fFin: "); imprimir_num(puntos); imprimir(" puntos. El mejor, "); imprimir_num(record); imprimir_car('.');
        for (u32 t = leer_csr(mcycle); leer_csr(mcycle) - t < 2u * FRECUENCIA; ) {}                // Que se alcance a leer
        while (UART_ESTADO & 2) if (UART_DATO == 'q') return 0;
    }
}
