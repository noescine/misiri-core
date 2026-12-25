// red: con el cable de red de la placa en el módem, pide una dirección por DHCP y contesta ping. Desde otra computadora de
// la misma red: ping y la dirección que imprime. El display cuenta los contestados; en el módem la placa se llama MISIRI.
#include "misiri.h"

static const u8 YO[6] = { 0x02, 'M', 'I', 'S', 'I', 'R' };      // Con dos placas en la misma red, una lleva otro último byte
static const u32 SOLICITUD = 0x4952534D;                        // Un número que el servidor repite al contestar
static u32 trama[379];
static u8 *const t = (u8 *)trama;
static u8 ip[4], servidor[4];

static u32  lee16(const u8 *p)      { return p[0] << 8 | p[1]; }  // En la red va primero el byte alto
static void pon16(u8 *p, u32 v)     { p[0] = v >> 8; p[1] = v; }

// La suma de IP y de ICMP. Con la suma puesta en su lugar y bien, da 0
static u32 suma(const u8 *p, u32 n) {
    u32 s = 0;
    for (u32 k = 0; k < n; k++) s += k & 1 ? p[k] : p[k] << 8;
    while (s >> 16) s = (s & 0xFFFF) + (s >> 16);
    return s ^ 0xFFFF;
}

static void firmar(u8 *p, u32 n, u8 *lugar) { pon16(lugar, 0); pon16(lugar, suma(p, n)); }

// ARP: ¿alguien usa ya esta dirección? La propia va en 0, para que nadie apunte que es de la placa
static void arp_preguntar(void) {
    memset(t, 0, 42);
    memset(t, 0xFF, 6); memcpy(t + 6, YO, 6); memcpy(t + 12, "\x08\x06\0\1\x08\0\6\4\0\1", 10);
    memcpy(t + 22, YO, 6); memcpy(t + 38, ip, 4);
    red_enviar(t, 42);
}

// Trama: 14 bytes de Ethernet, 20 de IP, 8 de UDP y 300 de DHCP. tipo 1: ¿quién da direcciones?; 3: quiero esta; 4: ya es de otro
static void dhcp_pedir(u32 tipo) {
    u8 *d = t + 42, *o = d + 240;
    memset(t, 0, 342);
    memset(t, 0xFF, 6); memcpy(t + 6, YO, 6); t[12] = 0x08;
    t[14] = 0x45; pon16(t + 16, 328); t[22] = 64; t[23] = 17; memset(t + 30, 0xFF, 4);
    firmar(t + 14, 20, t + 24);
    pon16(t + 34, 68); pon16(t + 36, 67); pon16(t + 38, 308);
    d[0] = 1; d[1] = 1; d[2] = 6; memcpy(d + 4, &SOLICITUD, 4); memcpy(d + 28, YO, 6);
    memcpy(d + 236, "\x63\x82\x53\x63", 4);
    *o++ = 53; *o++ = 1; *o++ = tipo;
    if (tipo != 4) { *o++ = 12; *o++ = 6; memcpy(o, "MISIRI", 6); o += 6; }
    if (tipo != 1) {
        *o++ = 50; *o++ = 4; memcpy(o, ip, 4); o += 4;
        if (servidor[0]) { *o++ = 54; *o++ = 4; memcpy(o, servidor, 4); o += 4; }     // Al renovar no se nombra
    }
    *o = 255;
    red_enviar(t, 342);
}

// Lo que contesta el servidor: 2, ofrece una dirección; 5, es tuya, por *segundos; 6, no. 0 si no es para esta placa
static u32 dhcp_leer(u32 n, u32 *segundos) {
    const u8 *d = t + 42;
    u32 tipo = 0;
    if (n < 42 + 240 || t[23] != 17 || lee16(t + 36) != 68 || d[0] != 2 || memcmp(d + 4, &SOLICITUD, 4) || memcmp(d + 28, YO, 6)) return 0;
    *segundos = 3600;
    for (u32 k = 42 + 240; k + 1 < n && t[k] != 255; k += t[k] ? 2 + t[k + 1] : 1) {
        const u8 *v = t + k + 2;
        if (!t[k] || k + 2 + t[k + 1] > n) continue;
        if (t[k] == 53) tipo = v[0];
        if (t[k] == 54 && t[k + 1] == 4) memcpy(servidor, v, 4);
        if (t[k] == 51 && t[k + 1] == 4) *segundos = lee16(v) << 16 | lee16(v + 2);
    }
    return tipo;
}

static void responder(u32 n) { memcpy(t, t + 6, 6); memcpy(t + 6, YO, 6); red_enviar(t, n); }

int main(void) {
    enum { BUSCA, PIDE, PRUEBA, TIENE } va = BUSCA;             // La dirección
    u32 falta = 0, medio = 0, pings = 0, reloj = leer_csr(mcycle) - FRECUENCIA, segundos;
    imprimir("Buscando el enlace...\n");
    if (!red_abrir()) { imprimir("No hay: revisa el cable. El simulador no tiene red.\n"); return 0; }
    imprimir("Pidiendo una direccion...\n");
    for (;;) {
        if (leer_csr(mcycle) - reloj >= FRECUENCIA) {           // Cada segundo
            reloj += FRECUENCIA;
            if (falta) {
                falta--;
                if (va == PRUEBA) arp_preguntar();
            } else if (va == PRUEBA) {                          // Nadie más la usa
                va = TIENE;
                falta = medio;
                for (u32 k = 0; k < 4; k++) { if (k) imprimir_car('.'); imprimir_num(ip[k]); }
                imprimir(" contesta ping\n");
            } else {                                            // Nadie contestó, o ya pasó medio plazo y toca renovar
                if (va == PIDE) va = BUSCA;
                servidor[0] = 0;
                dhcp_pedir(va == TIENE ? 3 : 1);
                falta = 3;
            }
        }
        u32 n = red_recibir(trama);
        if (n < 42 || (memcmp(t, YO, 6) && !(t[0] & 1))) continue;
        u32 que = lee16(t + 12);
        if (que == 0x0806 && va >= PRUEBA && !memcmp(t + 28, ip, 4) && memcmp(t + 22, YO, 6)) {     // El módem prestó una que ya usa otro
            imprimir("Esa direccion ya es de otro. Pidiendo una distinta...\n");
            dhcp_pedir(4);
            va = BUSCA; falta = 10;
            continue;
        }
        if (que == 0x0806 && va == TIENE && lee16(t + 20) == 1 && !memcmp(t + 38, ip, 4)) {     // ARP: ¿quién tiene esta dirección?
            t[21] = 2;
            memcpy(t + 32, t + 22, 10); memcpy(t + 22, YO, 6); memcpy(t + 28, ip, 4);
            responder(42);
        }
        u32 largo = lee16(t + 16);                              // IP, sin opciones ni partida en pedazos
        if (que != 0x0800 || t[14] != 0x45 || lee16(t + 20) & 0x3FFF || largo < 28 || largo + 14 > n || suma(t + 14, 20)) continue;
        if (t[23] == 1 && va == TIENE && t[34] == 8 && !memcmp(t + 30, ip, 4) && !suma(t + 34, largo - 20)) {     // ICMP: un ping
            memcpy(t + 30, t + 26, 4); memcpy(t + 26, ip, 4); t[22] = 64; t[34] = 0;
            firmar(t + 14, 20, t + 24); firmar(t + 34, largo - 20, t + 36);
            responder(largo + 14);
            DISPLAY = bcd(++pings);
        }
        u32 dice = dhcp_leer(n, &segundos);
        if (dice == 2 && va == BUSCA) { memcpy(ip, t + 58, 4); dhcp_pedir(3); va = PIDE; falta = 3; }
        if (dice == 6 && va != BUSCA) { va = BUSCA; falta = 0; }
        if (dice == 5 && va != BUSCA) {
            medio = segundos / 2;
            if (va == TIENE) falta = medio;
            if (va == PIDE) { memcpy(ip, t + 58, 4); va = PRUEBA; falta = 2; }
        }
    }
}
