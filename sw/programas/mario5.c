// mario5: Super MISIRI Bros 3D (v5.1) para MISIRI Core (60 MHz y GPU de 100 MHz)
// 8 mundos, dos con jefe; un piloto que juega con tus mismas reglas y tus mismos saltos; 1280x720 a 60 cuadros por segundo.
//
// Flechas o WASD: andar      W, espacio o K: saltar      S: frenar y acortar el salto      F o X: fuego
// P: piloto si o no   N: otro mundo   R: desde el principio   C: camara   E: tamano de los puntos   V: 1080p o 720p
// M: con o sin musica
#pragma GCC optimize("Os", "no-tree-loop-im", "no-caller-saves")
#include "misiri.h"

#define PK(m, l) ((u8)(((m) << 3) | ((l) & 7)))     // Un material de la paleta, de 0 (oscuro) a 7

enum {
    IMG_SPR    = 3,      // Imagen de la DDR3 con los dibujos y las letras
    IMG_VER    = 4,      // Las dos que se ven: 4 y 5
    Y_LETRAS   = 600,    // Renglon de las letras: blancas, amarillas y su sombra
    TILE       = 12,
    MAP_W      = 160,
    MAP_H      = 14,
    MUNDO_H    = MAP_H * TILE,
    NUM_MUNDOS = 8,
    JEFE_COL   = 126,
    FLAG_COL   = 146,
    CAST_COL   = 151,
    TIEMPO     = 150,    // Segundos por mundo
    MAX_ENEM   = 18,
    MAX_PLANT  = 6,
    MAX_PODO   = 6,
    MAX_PLATS  = 8,
    MAX_BOLAS  = 2,
    MAX_PART   = 24,
    MAX_POPS   = 6,
    IA_PASOS   = 80,     // Hasta donde ve el piloto: 1.3 segundos
    IA_CUMPLE  = 16      // Pasos que sigue cada plan antes de cambiarlo
};

typedef struct { s16 w, h; u8 escala; } PerfilRes;
static const PerfilRes PERFILES[2][3] = {
    { { 1920, 1016, 1u }, { 960, 508, 2u }, { 640, 338, 3u } },   // 1920x1080 a 30 Hz
    { { 1280,  656, 1u }, { 640, 328, 2u }, { 428, 218, 3u } }    // 1280x720 a 60 Hz
};

enum {
    T_AIRE      = 0,  T_SUELO     = 1,  T_LADRILLO  = 2,  T_PREG_MON  = 3,
    T_PREG_POW  = 4,  T_PREG_STAR = 5,  T_USADO     = 6,  T_TUBO_TL   = 7,
    T_TUBO_TR   = 8,  T_TUBO_BL   = 9,  T_TUBO_BR   = 10, T_PIEDRA    = 11,
    T_CAST      = 12, T_PUENTE    = 13, T_MONEDA    = 14, T_MASTIL    = 15,
    T_MURO      = 16, T_PUERTA    = 17, T_LAVA      = 18
};

// Los dibujos, en el orden de DIBUJOS: 16x16, menos el jefe, de 32x32
enum {
    TX_SUELO,  TX_BORDE, TX_PASTO,    TX_LAD,     TX_PREG,   TX_USADO, TX_PIEDRA, TX_MADERA,
    TX_TUBO,   TX_BOCA,  TX_CAST,     TX_LAVA,    TX_MONEDA, TX_PIE,   TX_PASO,   TX_SALTO,
    TX_GOOMBA, TX_KOOPA, TX_CAPA,     TX_ALA,     TX_PLANTA, TX_FUEGO, TX_HONGO,  TX_FLOR,
    TX_STAR,   TX_BANDERA, TX_PUERTA, TX_ADORNO,  TX_JEFE,   NUM_TX
};

enum { J_JUGANDO, J_BANDERA, J_CASTILLO, J_MUERTE, J_PERDIO, J_FIN };
enum { E_GOOMBA, E_KOOPA, E_VOLADOR, E_CAPA, E_APLAST, E_LLAMA };
enum { POW_HONGO = 1, POW_FLOR, POW_STAR };
enum { PLT_VER, PLT_HOR, PLT_CAE };

enum {
    C_TRANSP = 0, C_BLANCO = 1, C_NEGRO = 2, C_FUEGO_H = 5,
    M_SUELO  = 1,  M_PASTO = 2,  M_LAD  = 3,  M_PREG = 4,  M_ROJO   = 5,  M_TUBO  = 6,
    M_MON    = 7,  M_ROPA  = 8,  M_PIEL = 9,  M_OVER = 10, M_CAFE   = 11, M_CAST  = 12,
    M_PLAT   = 13, M_BLAN  = 14, M_PIEDRA = 15, M_NEGRO = 16,
    M_LAVA   = 17, M_ARCO  = 18,                         // Estos dos cambian solos, y no les afecta la luz
    PAL_CIELO = 152,                                     // 64 colores
    C_NUBE   = 216, C_NUBE_S, C_LEJOS, C_LEJOS_L, C_CERCA, C_CERCA_L, C_NIEVE, C_NIEVE_L, C_SOL, C_VALLE,
    C_STAR1  = PK(M_ARCO, 7)
};

// Colores de cada mundo y su fondo: 0 pradera, 1 cueva o castillo, 2 desierto, 3 nieve
typedef struct { u32 cielo_a, cielo_b, suelo, pasto, lad, piedra, cast, tubo, lejos, cerca, nube; u8 fondo; } TemaMundo;
static const TemaMundo TEMAS[NUM_MUNDOS] = {
    { 0x2468F0u, 0xB4E0FFu, 0xC86428u, 0x34CC34u, 0xC04818u, 0xB07038u, 0xA44420u, 0x14C024u, 0x6C9CD8u, 0x24A83Cu, 0xFFFFFFu, 0u },
    { 0x040610u, 0x142850u, 0x2878A0u, 0x38C0DCu, 0x2C84B0u, 0x34648Cu, 0x54647Cu, 0x14B45Cu, 0x142C54u, 0x0C1C38u, 0x243C60u, 1u },
    { 0x241450u, 0xFC8848u, 0xA84C28u, 0x58B848u, 0xB84830u, 0xA06440u, 0x8C4838u, 0x1CAC38u, 0x84407Cu, 0x502858u, 0xFFC8A0u, 2u },
    { 0x100406u, 0x5C1414u, 0x686470u, 0x9C949Cu, 0x78686Cu, 0x746C78u, 0x847C88u, 0x4C9450u, 0x34161Cu, 0x1C0A10u, 0x502428u, 1u },
    { 0x1C74E0u, 0xFFE8A4u, 0xDCA04Cu, 0xFCD474u, 0xC87C30u, 0xE4B45Cu, 0xB87434u, 0x28AC44u, 0xDCA458u, 0xC48440u, 0xFFF8E0u, 2u },
    { 0x1C54D0u, 0xB8E8FFu, 0xC4D8F4u, 0xFFFFFFu, 0xD48C38u, 0x94B8E4u, 0x889CC0u, 0x20B848u, 0x7CB0ECu, 0xDCF0FFu, 0xFFFFFFu, 3u },
    { 0x04081Cu, 0x2858A0u, 0x5C9CD0u, 0xD0F4FFu, 0x5CA8DCu, 0x78C8F0u, 0x6890B8u, 0x189878u, 0x1C3C78u, 0x4C80B8u, 0x385890u, 3u },
    { 0x0C0214u, 0x641440u, 0x54385Cu, 0xA474B8u, 0x743C68u, 0x684478u, 0x7C548Cu, 0x309850u, 0x34123Cu, 0x1C0624u, 0x64244Cu, 1u }
};

// Letras de 5x5, de la 0 a la Z y el guion: 5 bits por renglon, el de arriba primero
static const u32 LETRAS[37] = {
    0x0E9D72Eu, 0x046108Eu, 0x1E0BA1Fu, 0x1E0B83Eu, 0x1297C42u, 0x1F8783Eu, 0x0E87A2Eu, 0x1F11108u,
    0x0E8BA2Eu, 0x0E8BC2Eu, 0x0E8FE31u, 0x1E8FA3Eu, 0x0F8420Fu, 0x1E8C63Eu, 0x1F87A1Fu, 0x1F87A10u,
    0x0F84E2Fu, 0x118FE31u, 0x0E2108Eu, 0x0710A4Cu, 0x12A6292u, 0x108421Fu, 0x11DD631u, 0x11CD671u,
    0x0E8C62Eu, 0x1E8FA10u, 0x0E8D64Du, 0x1E8FA51u, 0x0F8383Eu, 0x1F21084u, 0x118C62Eu, 0x118C544u,
    0x118D771u, 0x1151151u, 0x1151084u, 0x1F1111Fu, 0x0003800u
};

// Cada dibujo, de izquierda a derecha y de arriba a abajo: tinta << 4 | puntos seguidos - 1.
// Tintas: 0 nada; 1 a 7, el nivel de su material; 8 blanco, 9 negro, 10 piel, 11 gorra, 12 overol, 13 rojo, 14 amarillo, 15 cafe
static const u8 MATERIAL[] = {
    M_SUELO, M_SUELO, M_PASTO, M_LAD, M_PREG, M_CAFE, M_PIEDRA, M_PLAT, M_TUBO, M_TUBO,
    M_CAST, M_LAVA, M_MON, M_CAFE, M_CAFE, M_CAFE, M_CAFE, M_TUBO, M_TUBO, M_BLAN,
    M_TUBO, M_ROJO, M_ROJO, M_TUBO, M_ARCO, M_ROJO, M_CAFE, M_PASTO, M_NEGRO
};
static const u8 DIBUJOS[] = {
    0x5F,0x51,0x42,0x5B,0x40,0x62,0x40,0x54,0x42,0x52,0x40,0x62,0x40,0x53,0x40,0x62,0x40,0x52,0x42,0x54,0x40,0x62,0x40,0x5B,
    0x42,0x5F,0x57,0x41,0x57,0x40,0x53,0x40,0x61,0x40,0x55,0x40,0x54,0x40,0x61,0x40,0x5C,0x41,0x5F,0x58,0x42,0x57,0x41,0x52,
    0x40,0x61,0x40,0x55,0x40,0x61,0x40,0x51,0x40,0x61,0x40,0x55,0x40,0x61,0x40,0x52,0x41,0x57,0x41,0x51,0xEF,0xEF,0xE0,0xF0,
    0xE3,0xF0,0xE3,0xF0,0xE3,0xF2,0xE1,0xF2,0xE1,0xF2,0xE1,0xFF,0xF0,0x30,0xF1,0x31,0xF2,0x30,0xF2,0x31,0xF1,0x50,0x30,0xF0,
    0x51,0x31,0xF0,0x50,0x30,0xF0,0x52,0x30,0xF0,0x51,0x30,0x53,0x30,0x51,0x30,0x53,0x30,0x5F,0x5A,0x42,0x54,0x41,0x54,0x40,
    0x62,0x40,0x52,0x40,0x61,0x40,0x53,0x40,0x62,0x40,0x52,0x40,0x61,0x40,0x54,0x42,0x54,0x41,0x5F,0x5F,0x5A,0x6F,0x61,0x50,
    0x66,0x50,0x65,0x50,0x60,0x50,0x64,0x50,0x60,0x50,0x6F,0x69,0x50,0x66,0x50,0x65,0x50,0x60,0x50,0x64,0x50,0x60,0x50,0x6F,
    0x70,0x67,0x70,0x69,0x50,0x67,0x50,0x64,0x50,0x60,0x50,0x65,0x50,0x60,0x50,0x6F,0x67,0x70,0x66,0x70,0x60,0x50,0x67,0x50,
    0x64,0x50,0x60,0x50,0x65,0x50,0x60,0x50,0x6F,0x68,0x70,0x66,0x70,0x61,0x70,0x65,0x20,0x70,0x65,0x20,0x60,0x54,0x40,0x20,
    0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,
    0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x50,0x45,0x20,0x50,0x45,0x2F,0x20,0x62,0x20,0x70,0x65,0x20,
    0x70,0x62,0x51,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,
    0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x54,0x40,0x20,0x60,0x52,0x42,0x20,0x50,0x45,0x20,
    0x50,0x42,0x2F,0x7E,0x40,0x70,0x6D,0x30,0x70,0x60,0x20,0x69,0x20,0x60,0x30,0x70,0x62,0x85,0x64,0x30,0x70,0x61,0x87,0x63,
    0x30,0x70,0x61,0x81,0x23,0x81,0x20,0x62,0x30,0x70,0x62,0x21,0x61,0x82,0x20,0x62,0x30,0x70,0x64,0x83,0x21,0x62,0x30,0x70,
    0x64,0x81,0x22,0x63,0x30,0x70,0x64,0x81,0x20,0x65,0x30,0x70,0x65,0x21,0x65,0x30,0x70,0x64,0x81,0x66,0x30,0x70,0x64,0x81,
    0x20,0x65,0x30,0x70,0x60,0x20,0x63,0x21,0x63,0x20,0x60,0x30,0x70,0x6D,0x30,0x40,0x3D,0x20,0x6E,0x30,0x60,0x5D,0x20,0x60,
    0x50,0x20,0x59,0x20,0x50,0x20,0x60,0x5D,0x20,0x60,0x5D,0x20,0x60,0x5D,0x20,0x60,0x5D,0x20,0x60,0x5D,0x20,0x60,0x5D,0x20,
    0x60,0x5D,0x20,0x60,0x5D,0x20,0x60,0x5D,0x20,0x60,0x5D,0x20,0x60,0x50,0x20,0x59,0x20,0x50,0x20,0x60,0x5D,0x20,0x30,0x2E,
    0x7E,0x40,0x70,0x6C,0x40,0x30,0x70,0x60,0x5B,0x40,0x30,0x70,0x60,0x5B,0x40,0x30,0x70,0x60,0x51,0x66,0x52,0x40,0x30,0x70,
    0x60,0x51,0x60,0x54,0x40,0x52,0x40,0x30,0x70,0x60,0x51,0x60,0x54,0x40,0x52,0x40,0x30,0x70,0x60,0x51,0x60,0x54,0x40,0x52,
    0x40,0x30,0x70,0x60,0x51,0x60,0x54,0x40,0x52,0x40,0x30,0x70,0x60,0x51,0x60,0x54,0x40,0x52,0x40,0x30,0x70,0x60,0x51,0x60,
    0x45,0x52,0x40,0x30,0x70,0x60,0x5B,0x40,0x30,0x70,0x60,0x5B,0x40,0x30,0x70,0x60,0x5B,0x40,0x30,0x70,0x4C,0x31,0x40,0x3D,
    0x20,0x7F,0x7F,0x6F,0x3F,0x62,0x53,0x30,0x62,0x53,0x30,0x60,0x53,0x40,0x50,0x30,0x60,0x53,0x40,0x50,0x30,0x60,0x55,0x30,
    0x60,0x55,0x30,0x60,0x51,0x40,0x52,0x30,0x60,0x51,0x40,0x52,0x30,0x60,0x55,0x30,0x60,0x55,0x30,0x60,0x53,0x40,0x50,0x30,
    0x60,0x53,0x40,0x50,0x30,0x60,0x55,0x30,0x60,0x55,0x30,0x60,0x50,0x40,0x53,0x30,0x60,0x50,0x40,0x53,0x30,0x60,0x55,0x30,
    0x60,0x55,0x30,0x50,0x45,0x30,0x50,0x45,0x3F,0x30,0x2F,0x20,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,
    0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,
    0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,
    0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,
    0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,
    0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,0x41,0x30,0x21,0x30,0x40,0x50,0x73,0x61,0x51,
    0x41,0x30,0x2F,0x20,0x6F,0x63,0x77,0x65,0x72,0x25,0x72,0x62,0x71,0x21,0x15,0x21,0x71,0x61,0x70,0x20,0x19,0x20,0x70,0x61,
    0x70,0x1B,0x70,0x61,0x70,0x1B,0x70,0x61,0x70,0x1B,0x70,0x61,0x70,0x1B,0x70,0x61,0x70,0x1B,0x70,0x61,0x70,0x1B,0x70,0x61,
    0x70,0x20,0x19,0x20,0x70,0x61,0x71,0x21,0x15,0x21,0x71,0x62,0x72,0x25,0x72,0x65,0x77,0x6F,0x63,0x70,0x6D,0x30,0x60,0x5C,
    0x40,0x20,0x60,0x5C,0x40,0x20,0x60,0x5C,0x40,0x20,0x60,0x5C,0x40,0x20,0x60,0x5C,0x40,0x20,0x50,0x4D,0x2F,0x20,0x65,0x30,
    0x70,0x67,0x54,0x40,0x20,0x60,0x5C,0x40,0x20,0x60,0x5C,0x40,0x20,0x60,0x5C,0x40,0x20,0x60,0x5C,0x40,0x20,0x60,0x57,0x45,
    0x20,0x50,0x47,0x2F,0x13,0x23,0x33,0x23,0x12,0x22,0x33,0x23,0x13,0x22,0x32,0x23,0x13,0x23,0x32,0x22,0x14,0x23,0x32,0x22,
    0x13,0x24,0x32,0x22,0x12,0x23,0x34,0x22,0x12,0x22,0x35,0x22,0x12,0x22,0x35,0x23,0x11,0x22,0x33,0x24,0x12,0x22,0x32,0x25,
    0x12,0x22,0x32,0x22,0x10,0x21,0x12,0x22,0x32,0x22,0x15,0x22,0x32,0x22,0x15,0x22,0x32,0x22,0x14,0x22,0x33,0x22,0x14,0x22,
    0x33,0x22,0x13,0x21,0x0F,0x04,0x65,0x08,0x60,0x75,0x60,0x06,0x60,0x71,0x63,0x70,0x60,0x40,0x04,0x60,0x71,0x60,0x53,0x60,
    0x70,0x50,0x40,0x03,0x60,0x70,0x60,0x50,0x73,0x60,0x70,0x50,0x40,0x03,0x60,0x70,0x60,0x50,0x70,0x81,0x70,0x60,0x70,0x50,
    0x40,0x03,0x60,0x70,0x60,0x50,0x70,0x81,0x70,0x60,0x70,0x50,0x40,0x03,0x60,0x70,0x60,0x50,0x70,0x81,0x70,0x60,0x70,0x50,
    0x40,0x03,0x60,0x70,0x60,0x50,0x70,0x81,0x70,0x60,0x70,0x50,0x40,0x03,0x60,0x70,0x60,0x50,0x73,0x60,0x70,0x50,0x40,0x03,
    0x60,0x71,0x60,0x53,0x60,0x70,0x50,0x40,0x04,0x60,0x71,0x63,0x70,0x41,0x06,0x60,0x74,0x41,0x08,0x45,0x0F,0x04,0x04,0xB5,
    0x07,0xB8,0x06,0xB5,0x81,0xB1,0x05,0xBB,0x03,0x33,0xA6,0x04,0x31,0xA2,0x90,0xA1,0x90,0xA1,0x03,0xA0,0x31,0xA2,0x90,0xA1,
    0x90,0xA2,0x02,0xA0,0x31,0xA9,0x03,0x31,0xA2,0x35,0x06,0xA7,0x05,0xB2,0xC0,0xB2,0xC0,0xB1,0x04,0xB3,0xC4,0xB2,0x03,0x81,
    0xB0,0x00,0xC0,0xE0,0xC0,0xE0,0xC0,0x00,0xB0,0x81,0x02,0x81,0x00,0xC6,0x00,0x81,0x04,0xC3,0x00,0xC3,0x05,0x33,0x01,0x34,
    0x01,0x0F,0x04,0xB5,0x07,0xB8,0x06,0xB5,0x81,0xB1,0x05,0xBB,0x03,0x33,0xA6,0x04,0x31,0xA2,0x90,0xA1,0x90,0xA1,0x03,0xA0,
    0x31,0xA2,0x90,0xA1,0x90,0xA2,0x02,0xA0,0x31,0xA9,0x03,0x31,0xA2,0x35,0x02,0x81,0xB1,0xA7,0x03,0x81,0xB2,0xC4,0xB1,0x81,
    0x01,0x30,0x01,0xB0,0xC1,0xE0,0xC0,0xE0,0xC0,0xB1,0x81,0x00,0x31,0xCA,0x00,0x30,0x00,0x31,0xC3,0x02,0xC3,0x31,0x01,0x30,
    0x07,0xC1,0x31,0x01,0x04,0xB5,0x00,0x81,0x04,0xB8,0x82,0x03,0xB5,0x81,0xB3,0x03,0xBB,0x03,0x33,0xA6,0xB0,0x03,0x31,0xA2,
    0x90,0xA1,0x90,0xA1,0x03,0xA0,0x31,0xA2,0x90,0xA1,0x90,0xA2,0x02,0xA0,0x31,0xA9,0x03,0x31,0xA2,0x35,0x06,0xA7,0x03,0xB4,
    0xC0,0xB2,0xC0,0xB1,0x02,0x81,0xB3,0xC4,0xB0,0x03,0x81,0x01,0xC2,0xE0,0xC0,0xE0,0xC2,0x31,0x03,0xCA,0x31,0x00,0x31,0xC3,
    0x02,0xC3,0x31,0x00,0x33,0x07,0x30,0x01,0x04,0x65,0x07,0x63,0x73,0x61,0x04,0x66,0x72,0x61,0x02,0x69,0x71,0x61,0x01,0x60,
    0x91,0x67,0x91,0x60,0x00,0x61,0x80,0x92,0x63,0x92,0x80,0x63,0x82,0x91,0x61,0x91,0x82,0x63,0x81,0x91,0x80,0x61,0x80,0x91,
    0x81,0x63,0x81,0x91,0x80,0x61,0x80,0x91,0x81,0x61,0x50,0x61,0x82,0x63,0x82,0x61,0x50,0x00,0x5D,0x04,0xA7,0x06,0xA0,0x80,
    0xA5,0x80,0xA0,0x04,0x11,0xA7,0x12,0x01,0x14,0xA3,0x14,0x01,0x14,0x04,0x13,0x00,0x08,0xE3,0x0A,0xE5,0x09,0xE2,0x80,0x90,
    0xE0,0x09,0xE2,0x80,0x90,0xE1,0x08,0xE7,0x01,0x64,0x01,0xE2,0x92,0x01,0x61,0x73,0x60,0x01,0xE3,0x01,0x61,0x71,0x52,0x70,
    0x60,0x00,0xE2,0x02,0x61,0x70,0x50,0x61,0x51,0x70,0x60,0xE2,0x02,0x60,0x70,0x50,0x60,0x71,0x60,0x51,0x70,0x80,0xE1,0x02,
    0x61,0x50,0x60,0x71,0x60,0x51,0x60,0x80,0xE2,0x01,0x62,0x50,0x61,0x51,0x61,0x80,0xE2,0x02,0x62,0x52,0x61,0x81,0xE1,0x04,
    0x86,0xE1,0x06,0xE2,0x01,0xE3,0x05,0xE3,0x01,0xE4,0x03,0x0F,0x0F,0x04,0x65,0x07,0x61,0x75,0x61,0x04,0x60,0x72,0x53,0x72,
    0x60,0x02,0x60,0x71,0x51,0x63,0x51,0x71,0x60,0x01,0x60,0x70,0x51,0x60,0x71,0x61,0x52,0x70,0x60,0x00,0x61,0x70,0x50,0x60,
    0x73,0x61,0x51,0x70,0x63,0x70,0x50,0x60,0x73,0x61,0x51,0x70,0x63,0x70,0x51,0x60,0x71,0x62,0x51,0x70,0x64,0x70,0x57,0x70,
    0x62,0x00,0x62,0x72,0x51,0x72,0x62,0x01,0x84,0x63,0x84,0x02,0x8B,0x04,0x92,0x83,0x92,0x0F,0x02,0x0F,0x09,0x60,0x72,0x09,
    0x60,0x74,0x07,0x60,0x75,0x06,0x60,0x76,0x50,0x04,0x60,0x77,0x50,0x04,0x60,0x77,0x51,0x04,0x50,0x78,0x06,0x51,0x75,0x08,
    0x60,0x74,0x50,0x08,0x51,0x73,0x0B,0x50,0x71,0x50,0x0C,0x51,0x0F,0x0F,0x0F,0x07,0x02,0xD1,0x05,0xD1,0x04,0xD3,0x03,0xD3,
    0x02,0xD1,0x81,0xD0,0x80,0x01,0x80,0xD0,0x81,0xD1,0x01,0xD1,0x81,0xD0,0x80,0x01,0x80,0xD0,0x81,0xD1,0x00,0xD4,0x80,0x03,
    0x80,0xDA,0x80,0x01,0x80,0xD6,0x81,0xD2,0x80,0x01,0x80,0xD2,0x81,0xD1,0x81,0xD3,0x81,0xD3,0x81,0xDF,0xD0,0x00,0xD4,0x83,
    0xD4,0x02,0xD4,0x81,0xD4,0x04,0xD9,0x07,0x51,0x61,0x51,0x05,0x61,0x02,0x50,0x61,0x50,0x02,0x61,0x01,0x50,0x62,0x51,0x61,
    0x51,0x62,0x50,0x03,0x53,0x61,0x53,0x02,0x0F,0x0F,0x02,0x60,0x01,0x60,0x73,0x61,0x03,0x60,0x02,0x61,0x70,0xE3,0x70,0x61,
    0x02,0x62,0x71,0xE5,0x70,0x60,0x04,0x60,0x70,0xE2,0x82,0xE1,0x70,0x60,0x00,0x61,0x00,0x71,0xE1,0x84,0xE0,0x70,0x61,0x01,
    0x60,0x71,0xE1,0x84,0xE0,0x70,0x60,0x00,0x62,0x71,0xE1,0x84,0xE0,0x70,0x60,0x02,0x61,0x70,0xE1,0x84,0xE0,0x70,0x60,0x00,
    0x61,0x00,0x60,0x70,0xE2,0x82,0xE1,0x70,0x60,0x03,0x60,0x71,0xE5,0x70,0x60,0x01,0x61,0x01,0x61,0x70,0xE3,0x70,0x61,0x03,
    0x60,0x01,0x61,0x73,0x61,0x0F,0x0F,0x01,0x04,0x65,0x07,0x63,0x82,0x62,0x04,0x63,0x84,0x62,0x02,0x64,0x84,0x63,0x01,0x81,
    0x63,0x82,0x64,0x00,0x60,0x82,0x68,0x81,0x61,0x82,0x67,0x83,0x61,0x80,0x62,0x82,0x62,0x83,0x50,0x64,0x82,0x63,0x81,0x50,
    0x00,0x5D,0x04,0xA7,0x06,0xA2,0x90,0xA1,0x90,0xA2,0x05,0xA2,0x90,0xA1,0x90,0xA2,0x05,0xA9,0x06,0xA2,0x91,0xA2,0x08,0xA5,
    0x04,0x04,0xD5,0x07,0xD1,0xE5,0xD1,0x04,0xD1,0xE1,0x83,0xE1,0xD1,0x02,0xD1,0xE1,0x80,0x90,0x81,0x90,0x80,0xE1,0xD1,0x01,
    0xD1,0xE1,0x80,0x90,0x81,0x90,0x80,0xE1,0xD1,0x01,0xD1,0xE1,0x85,0xE1,0xD1,0x02,0xD1,0xE1,0x83,0xE1,0xD1,0x04,0xD1,0xE5,
    0xD1,0x07,0xD5,0x0B,0x61,0x07,0x71,0x03,0x61,0x03,0x71,0x01,0x60,0x71,0x02,0x61,0x02,0x71,0x60,0x02,0x60,0x72,0x00,0x61,
    0x00,0x72,0x60,0x04,0x61,0x71,0x61,0x71,0x61,0x07,0x65,0x0F,0x04,0x06,0x71,0x0C,0x73,0x0B,0x73,0x0A,0x75,0x09,0x75,0x04,
    0x7F,0x7F,0x00,0x74,0x90,0x71,0x90,0x74,0x03,0x72,0x90,0x71,0x90,0x72,0x05,0x72,0x90,0x71,0x90,0x72,0x05,0x79,0x04,0x7B,
    0x03,0x7B,0x03,0x74,0x01,0x74,0x02,0x73,0x05,0x73,0x01,0x71,0x09,0x71,0x00,0x05,0x69,0x02,0x6F,0x61,0x80,0x64,0x80,0x68,
    0x81,0x62,0x81,0x68,0x82,0x60,0x82,0x68,0x86,0x68,0x81,0x60,0x80,0x60,0x81,0x68,0x81,0x62,0x81,0x68,0x81,0x62,0x81,0x68,
    0x81,0x62,0x81,0x63,0x50,0x6E,0x00,0x52,0x6B,0x03,0x53,0x67,0x07,0x53,0x63,0x0B,0x53,0x0F,0x4F,0x40,0x33,0x40,0x33,0x40,
    0x33,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,
    0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,
    0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0xE1,0x21,0x30,0x41,
    0x30,0x22,0x40,0x30,0x21,0x40,0xE1,0x21,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,
    0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,
    0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x41,0x30,0x22,0x40,0x30,0x21,0x40,0x30,0x22,0x30,0x40,0x02,0xE1,
    0x0F,0x05,0xE1,0x06,0xE2,0x0F,0x01,0xE2,0x08,0xE2,0x0F,0xE2,0x09,0x77,0x15,0x77,0x09,0x60,0x57,0x13,0x57,0x20,0x09,0x60,
    0x5F,0x53,0x20,0x09,0x60,0x53,0x81,0x50,0x80,0x51,0x81,0x51,0x81,0x53,0x20,0x05,0x83,0x60,0x52,0x80,0x52,0x80,0x50,0x80,
    0x52,0x80,0x55,0x20,0x83,0x01,0x83,0x60,0x52,0x80,0x52,0x80,0x51,0x80,0x51,0x80,0x55,0x20,0x83,0x01,0x81,0x01,0x60,0x52,
    0x80,0x52,0x80,0x52,0x80,0x50,0x80,0x55,0x20,0x01,0x81,0x00,0x82,0x01,0x60,0x53,0x81,0x50,0x80,0x50,0x81,0x52,0x81,0x53,
    0x20,0x01,0x82,0x04,0x60,0x5F,0x53,0x20,0x05,0x83,0x60,0x50,0xD1,0x5D,0xD1,0x50,0x20,0x83,0x01,0x83,0x60,0x50,0xD3,0x59,
    0xD3,0x50,0x20,0x83,0x01,0x81,0x01,0x60,0x51,0x80,0xD3,0x55,0xD3,0x80,0x51,0x20,0x01,0x81,0x00,0x82,0x01,0x60,0x51,0x82,
    0xD2,0x53,0xD2,0x82,0x51,0x20,0x01,0x82,0x04,0x60,0x51,0x82,0x91,0xD0,0x53,0xD0,0x91,0x82,0x51,0x20,0x05,0x83,0x60,0x51,
    0x82,0x91,0x80,0x53,0x80,0x91,0x82,0x51,0x20,0x83,0x01,0x83,0x60,0x51,0x82,0x91,0x80,0x53,0x80,0x91,0x82,0x51,0x20,0x83,
    0x01,0x81,0x01,0x60,0x51,0x85,0x53,0x85,0x51,0x20,0x01,0x81,0x00,0x82,0x01,0x60,0x5F,0x53,0x20,0x01,0x82,0x04,0x60,0x51,
    0x81,0x90,0x81,0x90,0x81,0x90,0x81,0x90,0x81,0x90,0x80,0x51,0x20,0x05,0x83,0x60,0x51,0x90,0x80,0x91,0x80,0x91,0x80,0x91,
    0x80,0x91,0x80,0x91,0x51,0x20,0x83,0x01,0x83,0x60,0x51,0x91,0xDB,0x91,0x51,0x20,0x83,0x01,0x81,0x01,0x60,0x51,0x91,0xDB,
    0x91,0x51,0x20,0x01,0x81,0x00,0x82,0x01,0x60,0x51,0x81,0x90,0x81,0x90,0x81,0x90,0x81,0x90,0x81,0x90,0x80,0x51,0x20,0x01,
    0x82,0x04,0x60,0x5F,0x53,0x20,0x09,0x40,0x2F,0x24,0x0B,0xD6,0x03,0xD6,0x0C,0xD7,0x03,0xD7,0x0A,0xD8,0x03,0xD8,0x09,0x18,
    0x03,0x18,0x04
};
static const u8 ADORNOS[] = {                            // El adorno de cada fondo
    0x0F,0x0F,0x0F,0x05,0x63,0x09,0x61,0x73,0x61,0x06,0x61,0x74,0x62,0x04,0x61,0x73,0x65,0x03,0x60,0x72,0x63,0xD0,0x62,0x02,
    0x60,0x72,0x62,0xD1,0xE0,0xD1,0x61,0x50,0x00,0x60,0x71,0x65,0xD0,0x63,0x50,0x61,0x70,0x62,0xD0,0x66,0x51,0x60,0x70,0x61,
    0xD1,0xE0,0xD1,0x63,0x52,0x60,0x70,0x63,0xD0,0x65,0x52,0x6C,0x53,0x69,0x54,0x00,0x5D,0x00,0x06,0xD0,0x0D,0xD1,0x0D,0xD0,
    0xE0,0xD0,0x01,0xD0,0x07,0xD0,0x00,0xD0,0xE0,0xD2,0x08,0xD1,0xE2,0xD0,0x08,0xD1,0xE1,0x80,0xE0,0xD1,0x07,0xD0,0xE1,0x81,
    0xE1,0xD0,0x07,0xD0,0xE1,0x81,0xE1,0xD0,0x08,0xD0,0xE1,0x80,0xE0,0xD0,0x08,0x77,0x07,0x65,0x51,0x08,0x63,0x51,0x0A,0x61,
    0x51,0x0B,0x61,0x51,0x0B,0x61,0x51,0x0A,0x62,0x52,0x05,0x05,0x70,0x61,0x50,0x0A,0x71,0x61,0x51,0x09,0x70,0x60,0x90,0x60,
    0x51,0x09,0x71,0x61,0x51,0x01,0xD0,0x02,0x71,0x01,0x71,0x61,0x51,0x00,0x71,0x50,0x00,0x71,0x60,0x50,0x00,0x71,0x90,0x60,
    0x51,0x00,0x70,0x60,0x50,0x00,0x71,0x60,0x50,0x00,0x71,0x61,0x51,0x00,0x70,0x60,0x50,0x00,0x71,0x60,0x50,0x00,0x71,0x61,
    0x51,0x00,0x70,0x60,0x50,0x00,0x70,0x61,0x51,0x71,0x60,0x90,0x51,0x70,0x61,0x50,0x01,0x70,0x62,0x71,0x61,0x51,0x61,0x51,
    0x02,0x71,0x61,0x70,0x62,0x52,0x07,0x71,0x90,0x60,0x51,0x09,0x71,0x61,0x51,0x09,0x71,0x60,0x90,0x51,0x09,0x71,0x61,0x51,
    0x09,0x71,0x61,0x51,0x04,0x06,0x81,0x0C,0x83,0x0B,0x60,0x81,0x50,0x0A,0x61,0x81,0x51,0x08,0x81,0x62,0x50,0x80,0x50,0x06,
    0x83,0x61,0x82,0x50,0x05,0x61,0x81,0x60,0x82,0x51,0x07,0x63,0x51,0x07,0x81,0x63,0x52,0x05,0x83,0x62,0x82,0x50,0x03,0x85,
    0x60,0x84,0x50,0x02,0x61,0x82,0x63,0x81,0x52,0x03,0x65,0x53,0x08,0xF3,0x0B,0xF3,0x0B,0xF3,0x05
};

// ============================================================================
// LOS 8 MUNDOS: cada pieza, su letra y sus numeros
// ============================================================================
enum { OP_END, OP_BLK, OP_PIT, OP_TUB, OP_ESC, OP_PLT, OP_POD, OP_ENE, OP_JEF };
#define REC(r,c,w,h,t)   OP_BLK, r, c, w, (t) | ((h) - 1) << 5       // Bloques: renglon, columna, ancho y alto (hasta 8)
#define BLK(r,c,w,t)     REC(r,c,w,1,t)
#define PIT(c,w,lav)     OP_PIT, c, w, lav                           // Foso, vacio o con lava
#define TUB(c,h,pir)     OP_TUB, c, h, pir                           // Tubo, solo o con planta
#define ESC(c,h,baj)     OP_ESC, c, h, baj                           // Escalera que sube o que baja
#define PLT(r,c,a,b,t)   OP_PLT, r, c, a, b, t                       // Plataforma de 3: va de a a b (columna o renglon), o cae
#define POD(c)           OP_POD, c                                   // Bola de lava que brinca
#define ENE(c,tp)        OP_ENE, c, tp
#define JEF              OP_JEF                                      // El jefe y su reja

static const u8 NIVELES[] = {
    // 1-1 Pradera: lo basico, y una estrella para correr entre enemigos
    BLK(8,13,1,T_PREG_MON), BLK(8,17,1,T_LADRILLO), BLK(8,18,1,T_PREG_POW), BLK(8,19,1,T_LADRILLO), BLK(4,18,1,T_PREG_MON),
    TUB(28,2,0), BLK(8,31,3,T_MONEDA), TUB(35,3,1), TUB(44,2,0),
    PIT(50,2,0), BLK(8,50,2,T_MONEDA), REC(10,57,9,2,T_SUELO), BLK(6,60,1,T_LADRILLO), BLK(6,61,1,T_PREG_POW), BLK(6,62,1,T_LADRILLO),
    BLK(8,72,1,T_LADRILLO), BLK(8,73,1,T_PREG_STAR), BLK(8,74,1,T_LADRILLO), BLK(10,80,3,T_MONEDA), BLK(10,88,3,T_MONEDA),
    PIT(97,3,0), BLK(7,97,3,T_MONEDA), BLK(8,103,6,T_LADRILLO), BLK(7,103,6,T_MONEDA), TUB(113,2,1),
    BLK(8,119,3,T_PREG_MON), BLK(5,120,1,T_PREG_POW), ESC(135,6,0),
    ENE(23,E_GOOMBA), ENE(33,E_GOOMBA), ENE(40,E_KOOPA), ENE(61,E_GOOMBA), ENE(64,E_GOOMBA), ENE(77,E_GOOMBA), ENE(80,E_GOOMBA),
    ENE(83,E_GOOMBA), ENE(87,E_KOOPA), ENE(91,E_GOOMBA), ENE(106,E_KOOPA), ENE(110,E_GOOMBA), ENE(123,E_GOOMBA), ENE(126,E_GOOMBA), ENE(130,E_KOOPA), OP_END,

    // 1-2 Cueva: techo bajo, tubos con plantas y una galeria arriba
    REC(0,0,132,2,T_PIEDRA), BLK(8,11,1,T_PREG_POW), BLK(8,12,2,T_PREG_MON), REC(2,21,13,5,T_PIEDRA), BLK(11,25,3,T_MONEDA),
    PIT(37,3,0), BLK(8,37,3,T_MONEDA), TUB(44,2,1), TUB(49,4,1), TUB(54,2,1),
    BLK(8,59,5,T_LADRILLO), BLK(8,64,1,T_PREG_POW), BLK(8,65,5,T_LADRILLO), BLK(7,60,4,T_MONEDA), BLK(7,65,4,T_MONEDA),
    PIT(74,6,0), PLT(9,75,6,11,PLT_VER), REC(2,85,2,5,T_PIEDRA), REC(11,88,2,1,T_PIEDRA), REC(2,91,2,6,T_PIEDRA), REC(11,94,2,1,T_PIEDRA), REC(2,97,2,5,T_PIEDRA),
    PIT(103,6,0), PLT(11,103,103,106,PLT_HOR), BLK(8,104,4,T_MONEDA), TUB(113,3,1), TUB(121,3,1), BLK(8,117,2,T_PREG_MON), ESC(135,6,0),
    ENE(18,E_GOOMBA), ENE(28,E_KOOPA), ENE(33,E_GOOMBA), ENE(47,E_GOOMBA), ENE(52,E_KOOPA), ENE(62,E_GOOMBA), ENE(66,E_GOOMBA), ENE(70,E_KOOPA),
    ENE(84,E_GOOMBA), ENE(90,E_KOOPA), ENE(100,E_GOOMBA), ENE(118,E_KOOPA), ENE(126,E_GOOMBA), ENE(129,E_GOOMBA), OP_END,

    // 1-3 Puentes: vacio abajo, tablas que se caen al pisarlas y koopas con alas
    PIT(19,109,0), BLK(8,11,1,T_PREG_POW), BLK(8,12,2,T_PREG_MON), BLK(11,19,9,T_PUENTE), BLK(8,22,3,T_MONEDA),
    PLT(10,30,0,0,PLT_CAE), PLT(9,35,0,0,PLT_CAE), REC(10,40,10,4,T_SUELO), BLK(6,43,1,T_PREG_POW), BLK(6,44,2,T_LADRILLO),
    BLK(8,53,5,T_PUENTE), BLK(6,61,6,T_PUENTE), BLK(4,62,4,T_MONEDA), PLT(8,69,69,74,PLT_HOR), REC(10,79,11,4,T_SUELO),
    BLK(6,82,1,T_LADRILLO), BLK(6,83,1,T_PREG_STAR), BLK(6,84,1,T_LADRILLO), BLK(11,92,15,T_PUENTE), BLK(8,96,6,T_MONEDA),
    PLT(10,109,0,0,PLT_CAE), PLT(9,114,0,0,PLT_CAE), PLT(8,119,0,0,PLT_CAE), BLK(10,124,6,T_PUENTE), ESC(136,5,0),
    ENE(16,E_GOOMBA), ENE(25,E_KOOPA), ENE(46,E_KOOPA), ENE(56,E_VOLADOR), ENE(65,E_VOLADOR), ENE(82,E_GOOMBA), ENE(87,E_KOOPA),
    ENE(95,E_KOOPA), ENE(98,E_GOOMBA), ENE(101,E_KOOPA), ENE(104,E_GOOMBA), ENE(127,E_VOLADOR), OP_END,

    // 1-4 Castillo: lava, bolas de fuego y el jefe
    REC(0,0,118,2,T_CAST), BLK(0,118,16,T_CAST), BLK(8,12,1,T_PREG_POW), BLK(8,13,2,T_PREG_MON), PIT(20,3,1), BLK(8,20,3,T_MONEDA), POD(21),
    REC(10,29,3,2,T_CAST), PIT(37,6,1), REC(10,39,2,4,T_CAST), POD(38), POD(41), REC(2,48,11,5,T_CAST), BLK(8,62,1,T_PREG_POW), BLK(8,63,2,T_LADRILLO),
    PIT(68,14,1), PLT(10,69,0,0,PLT_CAE), PLT(9,73,0,0,PLT_CAE), PLT(10,77,0,0,PLT_CAE), POD(72), POD(76), BLK(6,73,3,T_MONEDA), TUB(89,2,1),
    PIT(95,7,1), PLT(10,95,95,99,PLT_HOR), POD(98), BLK(8,108,1,T_PREG_MON), BLK(8,109,1,T_PREG_POW), BLK(8,110,1,T_PREG_MON), JEF, ESC(136,5,0),
    ENE(16,E_GOOMBA), ENE(26,E_KOOPA), ENE(34,E_GOOMBA), ENE(50,E_KOOPA), ENE(55,E_GOOMBA), ENE(65,E_KOOPA), ENE(85,E_KOOPA), ENE(105,E_GOOMBA), ENE(113,E_KOOPA), OP_END,

    // 2-1 Desierto: una piramide grande, con un tunel abajo y una estrella arriba
    BLK(8,11,1,T_PREG_POW), BLK(8,12,2,T_PREG_MON), ESC(18,4,0), ESC(22,4,1), BLK(6,21,2,T_MONEDA),
    REC(9,36,2,3,T_PIEDRA), REC(10,40,1,2,T_PIEDRA), REC(7,41,2,5,T_PIEDRA), BLK(5,41,2,T_MONEDA), REC(9,46,2,3,T_PIEDRA),
    ESC(54,8,0), REC(4,62,4,8,T_PIEDRA), ESC(66,8,1), REC(10,54,20,2,T_AIRE), BLK(11,58,10,T_MONEDA), BLK(1,63,1,T_PREG_MON), BLK(1,64,1,T_PREG_STAR),
    PIT(90,3,0), PIT(96,3,0), BLK(7,90,3,T_MONEDA), BLK(7,96,3,T_MONEDA), TUB(102,3,1), TUB(110,3,1), BLK(8,115,1,T_LADRILLO), BLK(8,116,1,T_PREG_POW), BLK(8,117,1,T_LADRILLO),
    PIT(121,7,0), PLT(10,121,121,125,PLT_HOR), ESC(134,4,0), ESC(138,4,1),
    ENE(16,E_GOOMBA), ENE(29,E_VOLADOR), ENE(33,E_KOOPA), ENE(39,E_GOOMBA), ENE(44,E_KOOPA), ENE(60,E_GOOMBA), ENE(65,E_KOOPA), ENE(76,E_GOOMBA),
    ENE(79,E_KOOPA), ENE(82,E_GOOMBA), ENE(85,E_VOLADOR), ENE(94,E_GOOMBA), ENE(106,E_KOOPA), ENE(118,E_VOLADOR), ENE(131,E_KOOPA), OP_END,

    // 2-2 Nieve: el hielo resbala
    BLK(8,11,1,T_PREG_POW), BLK(8,12,2,T_PREG_MON), PIT(21,2,0), BLK(8,21,2,T_MONEDA), PIT(29,3,0), BLK(8,29,3,T_MONEDA),
    REC(10,36,10,2,T_SUELO), REC(8,40,4,2,T_SUELO), BLK(4,41,1,T_PREG_POW), TUB(51,2,1), TUB(58,3,1),
    PIT(64,14,0), BLK(10,66,3,T_PUENTE), BLK(8,71,3,T_PUENTE), BLK(6,71,3,T_MONEDA), BLK(8,86,5,T_LADRILLO), BLK(7,86,5,T_MONEDA),
    PIT(95,2,0), PIT(100,2,0), PIT(105,3,0), BLK(8,105,3,T_MONEDA), BLK(8,111,1,T_PREG_MON), BLK(8,112,1,T_PREG_POW), PIT(119,7,0), PLT(9,121,6,11,PLT_VER), ESC(135,6,0),
    ENE(17,E_GOOMBA), ENE(26,E_KOOPA), ENE(38,E_GOOMBA), ENE(42,E_KOOPA), ENE(48,E_GOOMBA), ENE(55,E_KOOPA), ENE(67,E_VOLADOR), ENE(80,E_VOLADOR),
    ENE(84,E_KOOPA), ENE(88,E_GOOMBA), ENE(91,E_GOOMBA), ENE(110,E_KOOPA), ENE(114,E_GOOMBA), ENE(116,E_GOOMBA), ENE(130,E_VOLADOR), OP_END,

    // 2-3 Glaciar: islas de hielo de noche, a distintas alturas
    PIT(16,112,0), BLK(8,10,1,T_PREG_POW), BLK(8,11,2,T_PREG_MON), REC(11,19,6,3,T_SUELO), REC(9,28,5,5,T_SUELO), BLK(6,29,3,T_MONEDA),
    PLT(9,35,6,11,PLT_VER), REC(8,40,8,6,T_SUELO), BLK(4,43,1,T_PREG_POW), BLK(4,44,1,T_LADRILLO), PLT(8,50,50,55,PLT_HOR),
    REC(10,60,8,4,T_SUELO), TUB(63,2,1), PLT(9,70,0,0,PLT_CAE), PLT(8,75,0,0,PLT_CAE), PLT(9,80,0,0,PLT_CAE), REC(10,85,9,4,T_SUELO), BLK(6,88,1,T_PREG_POW), BLK(6,89,2,T_PREG_MON),
    BLK(8,96,4,T_PUENTE), BLK(6,102,4,T_PUENTE), BLK(4,102,4,T_MONEDA), PLT(7,108,5,10,PLT_VER), REC(10,114,6,4,T_SUELO), PLT(10,122,121,125,PLT_HOR), ESC(135,6,0),
    ENE(22,E_GOOMBA), ENE(31,E_KOOPA), ENE(45,E_VOLADOR), ENE(47,E_KOOPA), ENE(62,E_GOOMBA), ENE(66,E_VOLADOR), ENE(88,E_KOOPA), ENE(91,E_KOOPA),
    ENE(98,E_KOOPA), ENE(104,E_KOOPA), ENE(117,E_VOLADOR), ENE(131,E_KOOPA), OP_END,

    // 2-4 El ultimo castillo: todo lo anterior, y un jefe que aguanta mas
    REC(0,0,118,2,T_CAST), BLK(0,118,16,T_CAST), BLK(8,10,1,T_PREG_POW), BLK(8,11,2,T_PREG_MON), PIT(18,3,1), POD(19), REC(9,25,2,3,T_CAST), PIT(27,4,1), POD(28), REC(9,31,2,3,T_CAST),
    REC(2,37,12,5,T_CAST), PIT(42,2,1), PIT(53,11,1), PLT(10,54,0,0,PLT_CAE), PLT(9,59,0,0,PLT_CAE), POD(57), BLK(6,57,4,T_MONEDA), BLK(8,67,1,T_PREG_POW), BLK(8,68,2,T_LADRILLO),
    TUB(73,3,1), PIT(79,9,1), PLT(9,79,79,85,PLT_HOR), POD(83), TUB(92,2,1), PIT(98,8,1), REC(10,100,1,4,T_CAST), REC(9,103,1,5,T_CAST), POD(101),
    BLK(8,111,1,T_PREG_MON), BLK(8,112,1,T_PREG_POW), BLK(8,113,1,T_PREG_MON), JEF, ESC(136,5,0),
    ENE(15,E_KOOPA), ENE(23,E_GOOMBA), ENE(35,E_KOOPA), ENE(40,E_GOOMBA), ENE(47,E_KOOPA), ENE(65,E_VOLADOR), ENE(70,E_KOOPA), ENE(77,E_GOOMBA), ENE(90,E_KOOPA), ENE(108,E_KOOPA), ENE(116,E_GOOMBA), OP_END
};

// ============================================================================
// ESTADO
// ============================================================================
typedef struct { s32 x, y, vx, vy; s8 plat; u8 su, coy, hielo; } MState;
typedef struct { s32 x, y, vx, vy; u8 tipo, vivo, timer; } Enemigo;
typedef struct { s32 x, base_y, off_y; u8 act, vivo, fase, timer; } Planta;
typedef struct { s32 x, y, vy; u8 act, espera; } Podoboo;
typedef struct { s32 x, y, min_v, max_v, vel, dx, dy; u8 w_px, tipo, act; } Plat;
typedef struct { s32 x, y, vx, vy; u8 act, vida; } Bola;
typedef struct { s32 x, y, vx, vy; u8 vida, golpe, t; } Jefe;
typedef struct { s32 x, y, vx, vy; u8 vida, col; } Particula;
typedef struct { s32 x, y; u16 val; u8 vida; } Popup;

// Todo lo que decide la partida. El piloto lo copia, prueba en la copia y lo deja como estaba
typedef struct {
    MState  pl;
    Jefe    jefe;
    s32     cam_x, bandera_y, pow_x, pow_y, pow_vx, pow_vy, pop_x, pop_y, bonk_r, bonk_c;
    u32     puntos, monedas, vidas, mundo, tic, tiempo_seg, tiempo_tick;
    u16     star_t;
    u8      pl_dir, pl_estado, invuln_t, fire_cd, jbuf_t, combo, estado_j, pausa_t, pow_tipo, pop_t, bonk_t;
    Enemigo enem[MAX_ENEM];
    Planta  plantas[MAX_PLANT];
    Podoboo podos[MAX_PODO];
    Plat    plats[MAX_PLATS];
    Bola    bolas[MAX_BOLAS];
    u8      mapa[MAP_H][MAP_W];
} Juego;
static Juego J, ia_base, ia_real;

// Un plan: hacia d1 y, desde el paso "cambia", hacia d2; el paso en que salta, en el que suelta y en el que dispara
typedef struct { s8 d1, d2; u8 cambia, salta, suelta, fuego; } Plan;
static Plan ia_plan, ia_mejor;
static u8   ia_t, ia_mejor_t, ia_quedan, ia_prueba;      // ia_prueba: esto es un ensayo, sin chispas ni letreros
static s32  ia_nota;
static u32  ia_costo, ia_planes;                         // Lo que tarda en probar un plan, en ciclos, y cuantos lleva

static Particula part[MAX_PART];
static Popup     pops[MAX_POPS];
static u8  row_buf[256] __attribute__((aligned(4)));
static u32 rng, cuadro, pag_act, tri_frame, c_cuadro_real, t_ultimo_cuadro, hud_col;
static s32 ancho_act, alto_act, escala_act, hud_sc, g_hit_r, g_hit_c;
static float half_w, half_h, focal, orilla_x;
static u8  modo_auto, modo_vid, escala_idx, cam3d_modo, titulo, esc_st;
static u8  man_t, man_salta, man_sostiene, man_fuego;
static s8  man_dir;

static inline u8  es_solido(u8 t) { return (t >= T_SUELO && t <= T_PUENTE) ? 1u : 0u; }
static inline s32 iabs(s32 v)     { return (v < 0) ? -v : v; }
static inline s32 pl_alto(void)   { return (J.pl_estado > 0u) ? 16 : 12; }
static inline s32 div12(s32 x)    { return (x < 0) ? -1 : ((x * 2731) >> 15); }

static __attribute__((noinline)) u32 rand_u32(void) {
    u32 x = rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng = x;
    return x;
}

static __attribute__((noinline)) u8 mapa_en(s32 r, s32 c) {
    if ((u32)r >= (u32)MAP_H || (u32)c >= (u32)MAP_W) return T_AIRE;
    return J.mapa[r][c];
}

static __attribute__((noinline)) void emitir_chispas(s32 x_px, s32 y_px, u8 col1, u8 col2, u32 n) {
    if (ia_prueba) return;
    for (u32 i = 0u; n && i < MAX_PART; i++) {
        Particula *pt = &part[i];
        if (pt->vida) continue;
        u32 a = rand_u32();
        pt->x = x_px << 8; pt->y = y_px << 8;
        pt->vx = ((s32)(a & 15u) - 8) * 48;
        pt->vy = -((s32)((a >> 4) & 7u) + 4) * 70;
        pt->vida = (u8)(16u + ((a >> 7) & 15u));
        pt->col = (n-- & 1u) ? col2 : col1;
    }
}

static void ia_olvidar(void) {
    ia_plan.d1 = 1; ia_plan.d2 = 1; ia_plan.cambia = 0u; ia_plan.salta = 0u; ia_plan.suelta = 0u; ia_plan.fuego = 0u;
    ia_mejor = ia_plan; ia_t = 1u; ia_mejor_t = 1u; ia_quedan = 1u;
}

// ============================================================================
// COLORES, DIBUJOS Y LETRAS
// ============================================================================
static __attribute__((noinline)) u32 mezcla(u32 a, u32 b, u32 f) {      // f de 0 (a) a 256 (b)
    u32 r = 0u;
    for (u32 s = 0u; s < 24u; s += 8u) r |= ((((a >> s) & 255u) * (256u - f) + ((b >> s) & 255u) * f) >> 8) << s;
    return r;
}

static __attribute__((noinline)) void poner_mat_pal(u32 mat, u32 rgb) {
    for (u32 l = 0u; l < 8u; l++) GRAFICO_PALETA[(mat << 3) | l] = mezcla(0u, rgb, 39u + l * 31u);
}

static void cargar_paleta_mundo(const TemaMundo *tm) {
    for (u32 i = 0u; i < 64u; i++) GRAFICO_PALETA[PAL_CIELO + i] = mezcla(tm->cielo_a, tm->cielo_b, i << 2);
    poner_mat_pal(M_SUELO,  tm->suelo);
    poner_mat_pal(M_PASTO,  tm->pasto);
    poner_mat_pal(M_LAD,    tm->lad);
    poner_mat_pal(M_TUBO,   tm->tubo);
    poner_mat_pal(M_CAST,   tm->cast);
    poner_mat_pal(M_PIEDRA, tm->piedra);
    GRAFICO_PALETA[C_NUBE]    = tm->nube;
    GRAFICO_PALETA[C_NUBE_S]  = mezcla(tm->nube, tm->cielo_b, 110u);
    GRAFICO_PALETA[C_LEJOS]   = tm->lejos;
    GRAFICO_PALETA[C_LEJOS_L] = mezcla(tm->lejos, 0xFFFFFFu, 70u);
    GRAFICO_PALETA[C_CERCA]   = tm->cerca;
    GRAFICO_PALETA[C_CERCA_L] = mezcla(tm->cerca, 0xFFFFFFu, 60u);
    GRAFICO_PALETA[C_VALLE]   = mezcla(tm->cerca, 0u, 150u);
    GRAFICO_PALETA[C_NIEVE]   = mezcla(tm->lejos, 0xFFFFFFu, 170u);
    GRAFICO_PALETA[C_NIEVE_L] = 0xFFFFFFu;
    GRAFICO_PALETA[C_SOL]     = 0xFFF0A0u;
}

// Pasa un dibujo a la imagen de los dibujos y de ahi a la memoria de la GPU. Devuelve donde empieza el siguiente
static __attribute__((noinline)) const u8 *poner_dibujo(const u8 *p, u32 tid, u32 mat) {
    static const u8 FIJAS[8] = { C_BLANCO, C_NEGRO, PK(M_PIEL, 7), PK(M_ROPA, 6), PK(M_OVER, 6), PK(M_ROJO, 6), PK(M_MON, 7), PK(M_CAFE, 4) };
    u32 lado = (tid == TX_JEFE) ? 32u : 16u, y = tid * 16u, n = 0u, b = 0u;
    for (u32 r = 0u; r < lado; r++) {
        for (u32 x = 0u; x < lado; x++) {
            if (!n) { b = *p++; n = (b & 15u) + 1u; }
            n--;
            u32 t = b >> 4;
            row_buf[x] = (u8)(!t ? C_TRANSP : (t < 8u) ? PK(mat, t) : (tid == TX_BORDE && t >= 14u) ? PK(M_PASTO, 34u - 2u * t) : FIJAS[t - 8u]);
        }
        grafico_renglon(IMG_SPR, y + r, row_buf, lado);
    }
    gpu_cargar(GPU_LUGAR(IMG_SPR, 0, y), tid * 256u, lado, lado);
    return p;
}

static void iniciar_gpu(void) {
    static const u32 MAT_BASE[10] = { 0xFCA030u, 0xEC2418u, 0xFFD020u, 0xEC2418u, 0xFCB080u, 0x2850E8u, 0x9C5420u, 0xE88424u, 0xF4F4F8u, 0x3C4058u };
    static const u8  MAT_IDX[10]  = { M_PREG, M_ROJO, M_MON, M_ROPA, M_PIEL, M_OVER, M_CAFE, M_PLAT, M_BLAN, M_NEGRO };
    for (u32 i = 0u; i < 10u; i++) poner_mat_pal(MAT_IDX[i], MAT_BASE[i]);
    GRAFICO_PALETA[C_TRANSP]  = 0u;
    GRAFICO_PALETA[C_BLANCO]  = 0xFFFFFFu;
    GRAFICO_PALETA[C_NEGRO]   = 0x0A0C14u;
    GRAFICO_PALETA[C_FUEGO_H] = 0xFCA030u;

    for (u32 l = 0u; l < 8u; l++) {                      // La tabla de luz: cada nivel que falta, un tono menos del material
        for (u32 c = 0u; c < 256u; c++) {
            u32 t = c & 7u, q = 7u - l;
            row_buf[c] = (u8)((c < 8u || c >= 136u) ? c : (c & 0xF8u) | (t > q ? t - q : 0u));
        }
        grafico_renglon(IMG_SPR, 600u - 8u + l, row_buf, 256u);
    }
    gpu_cargar(GPU_LUGAR(IMG_SPR, 0, Y_LETRAS - 8), GPU_LUCES, 256u, 8u);

    const u8 *p = DIBUJOS;
    for (u32 t = 0u; t < NUM_TX; t++) if (t != TX_ADORNO) p = poner_dibujo(p, t, MATERIAL[t]);

    static const u8 COLOR[3] = { C_BLANCO, PK(M_MON, 7), C_NEGRO };
    for (u32 y = 0u; y < 24u; y++) {                     // Tres veces el alfabeto, una de cada color, cada 8 renglones
        for (u32 k = 0u; k < 37u * 6u; k++) {
            u32 bit = 24u - (y & 7u) * 5u - k % 6u;      // Se sale de 0 a 24 en los huecos entre letras y renglones
            row_buf[k] = (k % 6u < 5u && (y & 7u) < 5u && (LETRAS[k / 6u] >> bit & 1u)) ? COLOR[y >> 3] : C_TRANSP;
        }
        grafico_renglon(IMG_SPR, Y_LETRAS + y, row_buf, 224u);
    }
    gpu_esperar();
}

static void aplicar_video_y_escala(u8 m, u8 e_idx) {
    const PerfilRes *pf = &PERFILES[m][e_idx];
    if (m != modo_vid) video_modo(m);
    modo_vid = m; escala_idx = e_idx;
    ancho_act = pf->w; alto_act = pf->h; escala_act = pf->escala;
    hud_sc = ancho_act / 320;
    half_w = (float)ancho_act * 0.5f; half_h = (float)alto_act * 0.5f; focal = (float)alto_act * (1.0f / 14.0f);
    orilla_x = (float)ancho_act + 100.0f;
    pantalla_formato(modo_vid ? 80u : 120u, 2u, 1u, 1u);
    pantalla_lugar(0u, (modo_vid ? 720u : 1080u) - 64u);
    gpu_llenar(GPU_LUGAR(IMG_VER, 0, 0), 1920u, 1080u, C_NEGRO);
    gpu_llenar(GPU_LUGAR(IMG_VER + 1, 0, 0), 1920u, 1080u, C_NEGRO);
    gpu_esperar();
    t_ultimo_cuadro = leer_csr(mcycle);
}

// ============================================================================
// CARGAR UN MUNDO
// ============================================================================
static s32 piso_en(s32 c) {                              // Donde se para uno en esa columna, lo mas abajo
    s32 r = 12;
    while (r > 2 && !(es_solido(J.mapa[r][c]) && !es_solido(J.mapa[r - 1][c]))) r--;
    return r;
}

static __attribute__((noinline)) void rectangulo(s32 r, s32 c, s32 w, s32 h, u8 t) {
    for (; h > 0 && r < MAP_H; h--, r++) memset(&J.mapa[r][c], t, (u32)w);
}

static void cargar_nivel(void) {
    u32 puntos = J.puntos, monedas = J.monedas, vidas = J.vidas, mundo = J.mundo;
    u8 pl_estado = J.pl_estado;
    memset(&J, 0, sizeof J);
    memset(part, 0, sizeof part);
    memset(pops, 0, sizeof pops);
    J.puntos = puntos; J.monedas = monedas; J.vidas = vidas; J.mundo = mundo; J.pl_estado = pl_estado;

    u32 idx = mundo - 1u, n_pl = 0u, n_pt = 0u, n_pd = 0u, n_en = 0u;
    const TemaMundo *tm = &TEMAS[idx];
    cargar_paleta_mundo(tm);
    static const u8 MAT_ADORNO[4] = { M_PASTO, M_PIEDRA, M_TUBO, M_TUBO };
    const u8 *p = ADORNOS;
    for (u32 i = 0u; i <= tm->fondo; i++) p = poner_dibujo(p, TX_ADORNO, MAT_ADORNO[i]);

    rectangulo(12, 0, MAP_W, 2, T_SUELO);
    p = NIVELES;
    for (u32 i = 0u; i < idx; ) {                        // Salta los mundos anteriores
        static const u8 LARGO[9] = { 1u, 5u, 4u, 4u, 4u, 6u, 2u, 3u, 1u };
        if (*p == OP_END) i++;
        p += LARGO[*p];
    }
    s32 vel_en = 95 + (s32)idx * 10;
    for (; *p != OP_END; ) {
        u8 op = *p++;
        if (op == OP_JEF) {
            J.jefe.x = (JEFE_COL * TILE) << 8; J.jefe.y = (12 * TILE - 26) << 8;
            J.jefe.vida = (idx == NUM_MUNDOS - 1u) ? 8u : 5u;
            rectangulo(1, JEFE_COL + 7, 1, 11, T_PIEDRA);
            continue;
        }
        s32 a = *p++;
        if (op == OP_POD) {
            Podoboo *pd = &J.podos[n_pd];
            pd->x = a * TILE; pd->y = (14 * TILE) << 8; pd->act = 1u; pd->espera = (u8)(35u + n_pd++ * 28u);
            continue;
        }
        s32 b = *p++;
        if (op == OP_ENE) {
            Enemigo *e = &J.enem[n_en++];
            e->x = (a * TILE) << 8; e->y = ((piso_en(a) - 1) * TILE) << 8; e->vx = -vel_en; e->tipo = (u8)b; e->vivo = 1u;
            continue;
        }
        s32 c = *p++;
        if (op == OP_PIT) {
            rectangulo(12, a, b, 2, T_AIRE);
            if (c) rectangulo(13, a, b, 1, T_LAVA);
        } else if (op == OP_TUB) {
            s32 base = piso_en(a), arriba = base - b;
            for (s32 r = arriba; r < base; r++) {
                J.mapa[r][a] = (r == arriba) ? T_TUBO_TL : T_TUBO_BL;
                J.mapa[r][a + 1] = (r == arriba) ? T_TUBO_TR : T_TUBO_BR;
            }
            if (c) {
                Planta *pt = &J.plantas[n_pt];
                pt->x = a * TILE + 6; pt->base_y = arriba * TILE - 12; pt->off_y = 14;
                pt->act = 1u; pt->vivo = 1u; pt->timer = (u8)(40u + n_pt++ * 25u);
            }
        } else if (op == OP_ESC) {
            for (s32 k = 0; k < b; k++) {
                s32 h = c ? b - k : k + 1;
                rectangulo(12 - h, a + k, 1, h, T_PIEDRA);
            }
        } else if (op == OP_BLK) {
            s32 t = *p++;
            rectangulo(a, b, c, (t >> 5) + 1, (u8)(t & 31));
        } else {
            Plat *plt = &J.plats[n_pl++];
            plt->x = (b * TILE) << 8; plt->y = (a * TILE) << 8;
            plt->min_v = (c * TILE) << 8; plt->max_v = ((s32)*p++ * TILE) << 8;
            plt->tipo = *p++; plt->vel = 115; plt->w_px = 3 * TILE; plt->act = 1u;
            if (plt->tipo == PLT_CAE) plt->min_v = plt->y;
        }
    }

    rectangulo(3, FLAG_COL, 1, 1, T_MONEDA);
    rectangulo(4, FLAG_COL, 1, 7, T_MASTIL);
    rectangulo(11, FLAG_COL, 1, 1, T_PIEDRA);
    rectangulo(8, CAST_COL, 5, 4, T_MURO);
    for (s32 c = CAST_COL; c < CAST_COL + 5; c += 2) J.mapa[7][c] = T_MURO;
    rectangulo(10, CAST_COL + 2, 1, 2, T_PUERTA);

    J.pl.x = (3 * TILE) << 8; J.pl.y = (12 * TILE - pl_alto()) << 8; J.pl.su = 1u; J.pl.plat = -1;
    J.pl_dir = 1u; J.bandera_y = 4 * TILE; J.tiempo_seg = TIEMPO;
    ia_olvidar();
}

// ============================================================================
// REGLAS: PLATAFORMAS, MARIO, PREMIOS, ENEMIGOS Y JEFES
// ============================================================================
static __attribute__((noinline)) void paso_plat_coord(s32 *v, s32 *vel, s32 min_v, s32 max_v) {
    *v += *vel;
    if (*v <= min_v) { *v = min_v; *vel = iabs(*vel); }
    if (*v >= max_v) { *v = max_v; *vel = -iabs(*vel); }
}

static void mover_plataformas(void) {
    for (u32 i = 0u; i < MAX_PLATS; i++) {
        Plat *plt = &J.plats[i];
        if (!plt->act) continue;
        if (plt->tipo == PLT_CAE) {                      // Quieta hasta que la pisas: cae cada vez mas rapido, y luego vuelve
            if (J.pl.plat == (s8)i || plt->dy) plt->dy += 5;
            plt->y += plt->dy;
            if (plt->y > (MUNDO_H + 60) << 8) { plt->y = plt->min_v; plt->dy = 0; }
            continue;
        }
        s32 ox = plt->x, oy = plt->y;
        paso_plat_coord((plt->tipo == PLT_HOR) ? &plt->x : &plt->y, &plt->vel, plt->min_v, plt->max_v);
        plt->dx = plt->x - ox; plt->dy = plt->y - oy;
    }
}

// Enemigos y premios que andan: dan la vuelta en las paredes y, con evitar_foso, en las orillas; con rebote, botan
static __attribute__((noinline)) void mover_entidad_suelo(s32 *ex, s32 *ey, s32 *evx, s32 *evy, u8 evitar_foso, s32 rebote) {
    *ex += *evx;
    s32 x0 = (*ex >> 8) + 1, x1 = (*ex >> 8) + 10, ym = (*ey >> 8) + 6;
    if (*evx > 0 && es_solido(mapa_en(div12(ym), div12(x1)))) {
        *ex = (div12(x1) * TILE - 11) << 8; *evx = -*evx;
    } else if (*evx < 0 && es_solido(mapa_en(div12(ym), div12(x0)))) {
        *ex = ((div12(x0) + 1) * TILE - 1) << 8; *evx = -*evx;
    } else if (*ex < 0) {
        *ex = 0; *evx = -*evx;
    }
    *evy += 55;
    if (*evy > 900) *evy = 900;
    *ey += *evy;
    s32 br = div12((*ey >> 8) + 11);
    if (*evy > 0 && (es_solido(mapa_en(br, div12((*ex >> 8) + 2))) || es_solido(mapa_en(br, div12((*ex >> 8) + 9))))) {
        *ey = (br * TILE - 12) << 8;
        *evy = -rebote;
        if (evitar_foso && !es_solido(mapa_en(br, div12((*ex >> 8) + ((*evx > 0) ? 11 : 0))))) *evx = -*evx;
    }
}

// Un paso de Mario. Devuelve bits: 1 = cayo al vacio o a la lava, 2 = llego a la bandera, 4 = golpeo el bloque (g_hit_r, g_hit_c)
static u8 mover_mario(s8 dir, u8 sostiene, s32 h) {
    MState *m = &J.pl;
    u8 res = 0u;
    s32 max_v = (J.star_t > 0u) ? 510 : 440;

    if (m->plat >= 0 && J.plats[m->plat].act) { m->x += J.plats[m->plat].dx; m->y += J.plats[m->plat].dy; }

    if (dir != 0) {
        s32 v = m->vx * dir;                             // Que tan rapido va hacia donde quiere ir
        if (v < -60 && m->su) {
            v += m->hielo ? 26 : 85;
            if ((J.tic & 3u) == 0u) emitir_chispas((m->x >> 8) + 6, (m->y >> 8) + h, C_BLANCO, PK(M_SUELO, 7), 1u);
        } else {
            v += m->su ? (m->hielo ? 20 : 38) : 28;
        }
        m->vx = ((v > max_v) ? max_v : v) * dir;
    } else {
        s32 fr = m->su ? (m->hielo ? 4 : 36) : 8;
        if (m->vx > fr) m->vx -= fr;
        else if (m->vx < -fr) m->vx += fr;
        else m->vx = 0;
    }

    if (J.jbuf_t > 0u && (m->su || m->coy > 0u)) {
        m->vy = (iabs(m->vx) > 350) ? -1140 : -1100;     // Sube 4.6 cuadros corriendo y 4.3 parado
        m->su = 0u; m->plat = -1; m->coy = 0u; J.jbuf_t = 0u;
    }
    if (m->coy) m->coy--;

    s32 max_x = (MAP_W * TILE - 12) << 8;
    m->x += m->vx;
    if (m->x < 0) { m->x = 0; m->vx = 0; }
    if (m->x > max_x) { m->x = max_x; m->vx = 0; }

    s32 px = m->x >> 8, py = m->y >> 8;
    s32 x0 = px + 1, x1 = px + 10, y0 = py + 1, y1 = py + h - 2;
    if (m->vx != 0 && y1 >= 0) {
        s32 tc = div12(m->vx > 0 ? x1 : x0);
        s32 r0 = div12(y0 < 0 ? 0 : y0), r1 = div12(y1);
        for (s32 r = r0; r <= r1; r++) {
            if (es_solido(mapa_en(r, tc))) {
                m->x = (m->vx > 0 ? (tc * TILE - 11) : ((tc + 1) * TILE - 1)) << 8;
                m->vx = 0;
                break;
            }
        }
    }

    u8 era_su = m->su;
    s32 prev_pies = (m->y >> 8) + h;
    m->vy += (sostiene && m->vy < 0) ? 40 : 76;
    if (m->vy > 1100) m->vy = 1100;
    m->y += m->vy;
    m->su = 0u; m->plat = -1;

    px = m->x >> 8; py = m->y >> 8;
    if (py > MUNDO_H + 6) return 1u;

    x0 = px + 1; x1 = px + 10; y0 = py; y1 = py + h;     // y1: el punto de abajo de los pies, para que el suelo lo sostenga
    if (m->vy >= 0 && y1 > 0) {
        s32 tr = div12(y1), c0 = div12(x0), c1 = div12(x1);
        for (s32 c = c0; c <= c1; c++) {
            u8 mt = mapa_en(tr, c);
            if (mt == T_LAVA) return 1u;
            if (es_solido(mt)) {
                m->y = (tr * TILE - h) << 8; m->vy = 0; m->su = 1u;
                m->hielo = (mt == T_SUELO && TEMAS[J.mundo - 1u].fondo == 3u) ? 1u : 0u;
                break;
            }
        }
        for (u32 i = 0u; i < MAX_PLATS && !m->su; i++) {
            Plat *plt = &J.plats[i];
            s32 fpx = plt->x >> 8, fpy = plt->y >> 8;
            if (plt->act && x1 > fpx && x0 < fpx + plt->w_px && prev_pies <= fpy + 6 && y1 >= fpy) {
                m->y = (fpy - h) << 8; m->vy = 0; m->su = 1u; m->hielo = 0u; m->plat = (s8)i;
            }
        }
    } else if (m->vy < 0 && y0 >= 0) {
        s32 tr = div12(y0), cl = div12(x0), cm = div12((x0 + x1) >> 1), cr = div12(x1);
        u8 hl = es_solido(mapa_en(tr, cl)), hm = es_solido(mapa_en(tr, cm)), hr = es_solido(mapa_en(tr, cr));
        if (hl && !hm && !hr && (x0 - cl * TILE) >= 8) m->x = ((cl + 1) * TILE - 1) << 8;
        else if (hr && !hm && !hl && (x1 - cr * TILE) <= 3) m->x = (cr * TILE - 11) << 8;
        else if (hl || hm || hr) {
            m->y = ((tr + 1) * TILE) << 8; m->vy = 40;
            g_hit_r = tr; g_hit_c = hm ? cm : (hl ? cl : cr);
            res |= 4u;
        }
    }

    if (era_su && !m->su && m->vy >= 0) m->coy = 6u;
    if ((m->x >> 8) + 8 >= FLAG_COL * TILE + 4) res |= 2u;
    return res;
}

// Puntos que se ven subir, con chispas
static __attribute__((noinline)) void premiar(s32 x, s32 y, u32 pts, u8 col) {
    J.puntos += pts;
    if (ia_prueba) return;
    for (u32 i = 0u; i < MAX_POPS; i++) {
        if (pops[i].vida == 0u) {
            pops[i].x = x; pops[i].y = y - 4; pops[i].val = (u16)pts; pops[i].vida = 34u;
            break;
        }
    }
    emitir_chispas(x + 6, y + 6, col, C_BLANCO, 6u);
}

static __attribute__((noinline)) void otra_vida(void) { if (J.vidas < 9u) J.vidas++; }
static __attribute__((noinline)) void otra_moneda(void) { if (++J.monedas >= 100u) { J.monedas = 0u; otra_vida(); } }

static void matar_jugador(void) { J.estado_j = J_MUERTE; J.pl.vy = -820; J.pl.vx = 0; J.pausa_t = 84u; }

static __attribute__((noinline)) void danar_jugador(void) {
    if (J.invuln_t > 0u || J.star_t > 0u) return;
    if (J.pl_estado > 0u) { J.pl_estado = 0u; J.pl.y += (4 << 8); J.invuln_t = 90u; }
    else matar_jugador();
}

static void lanzar_bola_fuego(void) {
    if (J.pl_estado != 2u || J.fire_cd > 0u) return;
    for (u32 i = 0u; i < MAX_BOLAS; i++) {
        Bola *b = &J.bolas[i];
        if (!b->act) {
            b->x = J.pl.x + (J.pl_dir ? (9 << 8) : (1 << 8)); b->y = J.pl.y + (5 << 8);
            b->vx = J.pl_dir ? 580 : -580; b->vy = 140; b->act = 1u; b->vida = 90u;
            J.fire_cd = 15u; break;
        }
    }
}

static void golpear_bloque(s32 r, s32 c) {
    u8 t = mapa_en(r, c);
    s32 x = c * TILE, y = (r - 1) * TILE;
    J.bonk_r = r; J.bonk_c = c; J.bonk_t = 10u;

    for (u32 i = 0u; i < MAX_ENEM; i++) {
        Enemigo *e = &J.enem[i];
        if (!e->vivo || e->tipo >= E_APLAST) continue;
        if (div12((e->x >> 8) + 6) == c && div12((e->y >> 8) + 11) == r - 1) { e->vivo = 0u; premiar(x, y, 200u, C_FUEGO_H); }
    }

    if (t == T_PREG_MON) {
        J.mapa[r][c] = T_USADO; otra_moneda(); premiar(x, y, 200u, PK(M_MON, 7));
        J.pop_x = x + 3; J.pop_y = y; J.pop_t = 22u;
    } else if (t == T_PREG_POW || t == T_PREG_STAR) {
        J.mapa[r][c] = T_USADO;
        J.pow_tipo = (t == T_PREG_STAR) ? POW_STAR : ((J.pl_estado == 0u) ? POW_HONGO : POW_FLOR);
        J.pow_x = x << 8; J.pow_y = y << 8;
        J.pow_vx = (J.pow_tipo == POW_FLOR) ? 0 : 150;
        J.pow_vy = (J.pow_tipo == POW_FLOR) ? 0 : -340;
    } else if (t == T_LADRILLO && J.pl_estado > 0u) {
        J.mapa[r][c] = T_AIRE; J.puntos += 50u;
        emitir_chispas(x + 6, y + 18, PK(M_LAD, 5), PK(M_LAD, 7), 6u);
    }
}

// Si Mario toca esa caja
static __attribute__((noinline)) u8 toca(s32 x0, s32 y0, s32 x1, s32 y1) {
    s32 px = J.pl.x >> 8, py = J.pl.y >> 8;
    return (px + 10 > x0 && px + 2 < x1 && py + pl_alto() > y0 && py < y1) ? 1u : 0u;
}

// Si le cae encima a algo que empieza en y
static __attribute__((noinline)) u8 pisa(s32 y) {
    return (J.pl.vy >= -60 && ((J.pl.y - J.pl.vy) >> 8) + pl_alto() <= y) ? 1u : 0u;
}

static __attribute__((noinline)) void herir_jefe(u8 cuanto) {
    Jefe *b = &J.jefe;
    s32 x = (b->x >> 8) + 7, y = b->y >> 8;
    b->golpe = 40u;
    if (b->vida > cuanto) { b->vida -= cuanto; premiar(x, y, 500u, C_FUEGO_H); return; }
    b->vida = 0u; premiar(x, y, 5000u, C_FUEGO_H);
    for (s32 r = 1; r < 12; r++) {                       // Se abre la reja
        J.mapa[r][JEFE_COL + 7] = T_AIRE;
        emitir_chispas((JEFE_COL + 7) * TILE + 6, r * TILE, C_FUEGO_H, C_BLANCO, 1u);
    }
}

// Los castillos: camina hacia Mario, brinca y escupe llamas, una por abajo y otra por arriba
static void mover_jefe(void) {
    Jefe *b = &J.jefe;
    s32 px = J.pl.x >> 8, bx = b->x >> 8, by = b->y >> 8;
    u8 dificil = (J.mundo % NUM_MUNDOS == 0u) ? 1u : 0u;
    if (!b->vida || (b->t == 0u && bx - px > 150)) return;   // Espera a que llegues
    if (++b->t >= 240u) b->t = 1u;
    if (b->golpe) b->golpe--;

    s8 dir = (px < bx + 8) ? -1 : 1;
    if ((b->t & 15u) == 0u) b->vx = dir * (dificil ? 110 : 75);
    b->x += b->vx;
    if (b->x < ((JEFE_COL - 7) * TILE) << 8) b->x = ((JEFE_COL - 7) * TILE) << 8;
    if (b->x > ((JEFE_COL + 4) * TILE) << 8) b->x = ((JEFE_COL + 4) * TILE) << 8;
    b->vy += 50; b->y += b->vy;
    if (b->y > (12 * TILE - 26) << 8) { b->y = (12 * TILE - 26) << 8; b->vy = 0; }
    if (b->t % 120u == 100u) b->vy = -1050;

    if (b->t % (dificil ? 48u : 80u) == 30u) {
        for (u32 i = 0u; i < MAX_ENEM; i++) {
            Enemigo *e = &J.enem[i];
            if (e->vivo) continue;
            e->x = b->x + (7 << 8); e->y = b->y + ((b->t & 16u) ? 0 : (14 << 8));
            e->vx = dir * (dificil ? 400 : 330); e->vy = 0; e->tipo = E_LLAMA; e->vivo = 1u;
            break;
        }
    }

    if (!b->golpe && toca(bx + 2, by + 3, bx + 24, by + 26)) {
        if (J.star_t > 0u) herir_jefe(1u);
        else if (pisa(by + 10)) { J.pl.vy = -900; herir_jefe(2u); }
        else danar_jugador();
    }
}

static void mover_premio(void) {
    if (J.pow_tipo == 0u) return;
    if (J.pow_tipo != POW_FLOR) mover_entidad_suelo(&J.pow_x, &J.pow_y, &J.pow_vx, &J.pow_vy, 0u, (J.pow_tipo == POW_STAR) ? 520 : 0);
    s32 x = J.pow_x >> 8, y = J.pow_y >> 8;
    if (y > MUNDO_H + 12) J.pow_tipo = 0u;
    else if (toca(x, y, x + 12, y + 12)) {
        premiar(J.pl.x >> 8, J.pl.y >> 8, 1000u, C_FUEGO_H);
        if (J.pow_tipo == POW_STAR) J.star_t = 360u;
        else {
            if (J.pl_estado == 0u) J.pl.y -= (4 << 8);
            J.pl_estado = (J.pow_tipo == POW_FLOR) ? 2u : ((J.pl_estado == 0u) ? 1u : J.pl_estado);
        }
        J.pow_tipo = 0u;
    }
}

static void mover_plantas_y_podos(void) {
    s32 px = J.pl.x >> 8;
    for (u32 i = 0u; i < MAX_PLANT; i++) {
        Planta *pt = &J.plantas[i];
        if (!pt->act || !pt->vivo) continue;
        if (pt->fase == 0u) {
            if (pt->timer > 0u) pt->timer--;
            else if (iabs(px - pt->x) > 20) pt->fase = 1u;
        } else if (pt->fase == 1u) {
            if ((J.tic & 1u) == 0u) pt->off_y--;
            if (pt->off_y <= 0) { pt->off_y = 0; pt->fase = 2u; pt->timer = 52u; }
        } else if (pt->fase == 2u) {
            if (pt->timer > 0u) pt->timer--;
            else pt->fase = 3u;
        } else {
            if ((J.tic & 1u) == 0u) pt->off_y++;
            if (pt->off_y >= 14) { pt->off_y = 14; pt->fase = 0u; pt->timer = 72u; }
        }
        s32 y = pt->base_y + pt->off_y;
        if (pt->off_y < 11 && toca(pt->x + 2, y + 2, pt->x + 10, pt->base_y + 12)) {
            if (J.star_t > 0u) { pt->vivo = 0u; premiar(pt->x, y, 200u, C_STAR1); }
            else danar_jugador();
        }
    }

    for (u32 i = 0u; i < MAX_PODO; i++) {
        Podoboo *pd = &J.podos[i];
        if (!pd->act) continue;
        if (pd->espera > 0u) {
            if (--pd->espera == 0u) { pd->y = (13 * TILE + 8) << 8; pd->vy = -900; }
        } else {
            pd->vy += 32; pd->y += pd->vy;
            s32 y = pd->y >> 8;
            if (y > 14 * TILE) pd->espera = 72u;
            else if (toca(pd->x + 2, y + 2, pd->x + 10, y + 10)) danar_jugador();
        }
    }
}

static void mover_bolas(void) {
    for (u32 b = 0u; b < MAX_BOLAS; b++) {
        Bola *bl = &J.bolas[b];
        if (!bl->act) continue;
        bl->x += bl->vx;
        s32 bx = bl->x >> 8, by = bl->y >> 8;
        if (--bl->vida == 0u || es_solido(mapa_en(div12(by + 2), div12(bx + 2)))) { emitir_chispas(bx, by, C_FUEGO_H, PK(M_ROJO, 7), 4u); bl->act = 0u; continue; }
        bl->vy += 58;
        if (bl->vy > 700) bl->vy = 700;
        bl->y += bl->vy; by = bl->y >> 8;
        if (by > MUNDO_H + 8) { bl->act = 0u; continue; }
        if (bl->vy > 0 && es_solido(mapa_en(div12(by + 4), div12(bx + 2)))) { bl->y = (div12(by + 4) * TILE - 4) << 8; bl->vy = -440; }

        s32 jx = J.jefe.x >> 8, jy = J.jefe.y >> 8;
        if (J.jefe.vida && bx + 4 > jx + 2 && bx < jx + 24 && by + 4 > jy && by < jy + 26) {
            bl->act = 0u;
            if (!J.jefe.golpe) herir_jefe(1u);
        }
        for (u32 i = 0u; bl->act && i < MAX_ENEM; i++) {
            Enemigo *e = &J.enem[i];
            if (!e->vivo || e->tipo >= E_APLAST) continue;
            if (iabs(bx - (e->x >> 8) - 4) < 9 && iabs(by - (e->y >> 8) - 4) < 9) { e->vivo = 0u; bl->act = 0u; premiar(bx, by, 200u, C_FUEGO_H); }
        }
        for (u32 i = 0u; bl->act && i < MAX_PLANT; i++) {
            Planta *pt = &J.plantas[i];
            if (!pt->act || !pt->vivo || pt->off_y >= 11) continue;
            if (iabs(bx - pt->x - 4) < 9 && iabs(by - (pt->base_y + pt->off_y) - 4) < 9) { pt->vivo = 0u; bl->act = 0u; premiar(bx, by, 200u, C_FUEGO_H); }
        }
    }
}

static void mover_enemigos(void) {
    static const u16 COMBO_PTS[6] = { 100u, 200u, 400u, 800u, 1000u, 1000u };
    for (u32 i = 0u; i < MAX_ENEM; i++) {
        Enemigo *e = &J.enem[i];
        if (!e->vivo) continue;
        if (e->tipo == E_APLAST) {
            if (e->timer > 0u) e->timer--;
            else e->vivo = 0u;
            continue;
        }
        s32 ex = e->x >> 8;
        if (ex > J.cam_x + 360 || ex < J.cam_x - 64) { if (e->tipo == E_LLAMA) e->vivo = 0u; continue; }
        if (e->tipo == E_LLAMA) {
            e->x += e->vx;
            if (es_solido(mapa_en(div12((e->y >> 8) + 6), div12((e->x >> 8) + 6)))) { e->vivo = 0u; continue; }
        } else {
            mover_entidad_suelo(&e->x, &e->y, &e->vx, &e->vy, (e->tipo == E_KOOPA || e->tipo == E_VOLADOR) ? 1u : 0u, (e->tipo == E_VOLADOR) ? 780 : 0);
            if ((e->y >> 8) > MUNDO_H + 16) { e->vivo = 0u; continue; }
        }

        if (e->tipo == E_CAPA && e->vx != 0) {
            for (u32 j = 0u; j < MAX_ENEM; j++) {
                Enemigo *ej = &J.enem[j];
                if (j == i || !ej->vivo || ej->tipo >= E_APLAST) continue;
                if (iabs(e->x - ej->x) < (10 << 8) && iabs(e->y - ej->y) < (10 << 8)) { ej->vivo = 0u; premiar(ej->x >> 8, ej->y >> 8, 200u, PK(M_MON, 7)); }
            }
        }

        ex = e->x >> 8;
        s32 ey = e->y >> 8;
        if (!toca(ex + 1, ey + 2, ex + 12, ey + 12)) continue;
        u8 izq = ((J.pl.x >> 8) <= ex) ? 1u : 0u;
        if (J.star_t > 0u) {
            e->vivo = 0u; premiar(ex, ey, 200u, C_STAR1);
        } else if (e->tipo != E_LLAMA && pisa(ey + 9)) {
            J.pl.vy = -740;
            if (e->tipo == E_CAPA) { e->vx = izq ? 480 : -480; continue; }   // Sin puntos: si no, brincar en un caparazon da para siempre
            premiar(ex, ey, COMBO_PTS[J.combo], PK(M_MON, 7));
            if (J.combo < 5u && ++J.combo == 5u) otra_vida();        // Cinco sin tocar el suelo valen una vida, y solo una
            if (e->tipo == E_GOOMBA)       { e->tipo = E_APLAST; e->vx = 0; e->timer = 28u; }
            else if (e->tipo == E_VOLADOR) e->tipo = E_KOOPA;        // Pierde las alas
            else                           { e->tipo = E_CAPA; e->vx = 0; }
        } else if (e->tipo == E_CAPA && e->vx == 0) {
            e->vx = izq ? 480 : -480;
            e->x += (e->vx > 0) ? (5 << 8) : -(5 << 8);
            J.puntos += 100u;
        } else {
            danar_jugador();
        }
    }
}

static void nuevo_juego(void) {
    J.mundo = 1u; J.vidas = 3u; J.puntos = 0u; J.monedas = 0u; J.pl_estado = 0u;
    cargar_nivel();
}

// Un paso del juego, a 60 por segundo, con lo que se oprime: hacia donde, si acaba de saltar, si lo sostiene y si dispara
static __attribute__((noinline)) void paso(s8 dir, u8 salta, u8 sostiene, u8 fuego) {
    J.tic++;
    if (J.invuln_t) J.invuln_t--;
    if (J.star_t) J.star_t--;
    if (J.fire_cd) J.fire_cd--;
    if (J.bonk_t) J.bonk_t--;
    if (J.jbuf_t) J.jbuf_t--;
    if (J.pop_t && (--J.pop_t & 1u)) J.pop_y -= 2;

    if (J.estado_j == J_MUERTE) {
        J.pl.vy += 50; J.pl.y += J.pl.vy;
        if (J.pausa_t) { J.pausa_t--; return; }
        J.pl_estado = 0u;
        if (--J.vidas) cargar_nivel();
        else { J.estado_j = J_PERDIO; J.tiempo_tick = 0u; }
        return;
    }
    if (J.estado_j == J_BANDERA) {
        s32 by = (11 * TILE - pl_alto()) << 8;
        if (J.pl.y < by) J.pl.y += 280;
        if (J.pl.y > by) J.pl.y = by;
        if (J.bandera_y < 10 * TILE) J.bandera_y++;
        if (J.pl.y >= by && J.bandera_y >= 10 * TILE) { J.estado_j = J_CASTILLO; J.pl_dir = 1u; J.pausa_t = 76u; }
        return;
    }
    if (J.estado_j == J_CASTILLO) {
        if (J.pl.x < ((CAST_COL + 2) * TILE) << 8) { J.pl.x += 180; J.pl.vx = 180; J.pl.y = (12 * TILE - pl_alto()) << 8; }
        else if (J.pausa_t) {
            if (--J.pausa_t % 20u == 0u && J.pausa_t) premiar((CAST_COL + (s32)(J.pausa_t / 20u)) * TILE, 44 + (s32)(J.pausa_t & 15u), 300u, C_FUEGO_H);
        } else {
            J.puntos += J.tiempo_seg * 5u;
            if (J.mundo < NUM_MUNDOS) { J.mundo++; cargar_nivel(); }
            else { J.estado_j = J_FIN; J.tiempo_tick = 0u; }
        }
        return;
    }
    if (J.estado_j >= J_PERDIO) {                        // Se acabo, bien o mal: a los 12 o 4 segundos empieza otra vez
        if (J.estado_j == J_FIN && J.tiempo_tick % 24u == 0u) emitir_chispas((MAP_W - 22) * TILE + (s32)(rand_u32() % 260u), 20 + (s32)(rand_u32() % 70u), C_FUEGO_H, C_BLANCO, 9u);
        if (++J.tiempo_tick >= ((J.estado_j == J_FIN) ? 720u : 240u)) nuevo_juego();
        return;
    }

    if (++J.tiempo_tick >= 60u) {
        J.tiempo_tick = 0u;
        if (J.tiempo_seg > 0u) J.tiempo_seg--;
        else { matar_jugador(); return; }
    }

    mover_plataformas();
    if (dir > 0) J.pl_dir = 1u;
    else if (dir < 0) J.pl_dir = 0u;
    if (salta) J.jbuf_t = 8u;
    if (fuego) lanzar_bola_fuego();

    s32 h = pl_alto();
    u8 res = mover_mario(dir, sostiene, h);
    if (J.pl.su) J.combo = 0u;
    if (res & 4u) golpear_bloque(g_hit_r, g_hit_c);
    if (res & 1u) { matar_jugador(); return; }

    s32 x0 = (J.pl.x >> 8) + 1, y0 = J.pl.y >> 8;
    if (y0 + h > 0) {
        for (s32 r = div12(y0 < 0 ? 0 : y0); r <= div12(y0 + h - 1); r++) {
            for (s32 c = div12(x0); c <= div12(x0 + 9); c++) {
                u8 t = mapa_en(r, c);
                if (t == T_MONEDA) {
                    J.mapa[r][c] = T_AIRE; otra_moneda(); J.puntos += 100u;
                    emitir_chispas(c * TILE + 6, r * TILE + 6, C_BLANCO, PK(M_MON, 7), 3u);
                } else if (t == T_LAVA) { matar_jugador(); return; }
            }
        }
    }

    if (res & 2u) {
        J.estado_j = J_BANDERA; J.pl.x = (FLAG_COL * TILE - 4) << 8; J.pl.vx = 0; J.pl.vy = 0;
        if (J.pl.y < 3 * TILE << 8) J.pl.y = 3 * TILE << 8;
        s32 bh = 12 - div12(J.pl.y >> 8);
        premiar(FLAG_COL * TILE - 8, J.pl.y >> 8, (u32)(bh < 1 ? 1 : bh) * 400u, C_FUEGO_H);
        return;
    }

    mover_premio();
    mover_plantas_y_podos();
    mover_bolas();
    mover_enemigos();
    mover_jefe();

    s32 meta_cx = (J.pl.x >> 8) - 108;
    if (meta_cx < 0) meta_cx = 0;
    if (meta_cx > MAP_W * TILE - 280) meta_cx = MAP_W * TILE - 280;
    J.cam_x += (meta_cx - J.cam_x) >> 3;
    if (iabs(meta_cx - J.cam_x) < 4) J.cam_x = meta_cx;
}

// ============================================================================
// PILOTO: PRUEBA PLANES AL AZAR CON LAS REGLAS DE ARRIBA, EN UNA COPIA DEL JUEGO, Y SIGUE EL MEJOR
// ============================================================================
static void paso_plan(const Plan *p, u32 t) {
    paso((t < p->cambia) ? p->d1 : p->d2, (t == p->salta) ? 1u : 0u, (t >= p->salta && t < p->suelta) ? 1u : 0u, (t == p->fuego) ? 1u : 0u);
}

// Que tan bien le va a J si sigue ese plan desde su paso t0
static __attribute__((noinline)) s32 probar(const Plan *p, u32 t0) {
    s32 x0 = J.pl.x >> 8, nota = (s32)J.puntos * -8 - (s32)J.pl_estado * 15000;
    for (u32 t = 0u; t < IA_PASOS; t++) {
        paso_plan(p, t0 + t);
        if (J.estado_j == J_MUERTE) return -1000000 + (s32)t * 1000;
        if (J.estado_j != J_JUGANDO) { nota += (s32)(IA_PASOS - t) * 200; break; }
        nota += (J.pl.x >> 8) - x0;                      // Avanzar, y mientras antes, mejor
    }
    nota += (s32)J.puntos * 8 + (s32)J.pl_estado * 15000;
    if (J.pow_tipo) nota += 6000 - 25 * (iabs(J.pow_x - J.pl.x) + iabs(J.pow_y - J.pl.y)) / 256;
    if (!J.pl.su && J.estado_j == J_JUGANDO) {           // Si acaba en el aire, que haya donde caer
        s32 r = div12(J.pl.y >> 8), c = div12((J.pl.x >> 8) + 6);
        while (r < MAP_H && !es_solido(mapa_en(r, c))) r++;
        if (r >= MAP_H) nota -= 8000;
    }
    return nota;
}

// Un paso del juego con el plan que sigue. Cuando cumplio su parte cambia al mejor que encontro, y ve donde lo va a dejar
static void piloto(void) {
    paso_plan(&ia_plan, ia_t++);
    if (J.estado_j != J_JUGANDO || --ia_quedan) return;
    ia_real = J; ia_prueba = 1u;
    ia_plan = ia_mejor; ia_t = ia_mejor_t; ia_quedan = IA_CUMPLE;
    for (u32 t = 0u; t < IA_CUMPLE; t++) paso_plan(&ia_plan, ia_t + t);
    ia_base = J;
    ia_mejor_t = (u8)((ia_t < 200u) ? ia_t + IA_CUMPLE : ia_t);
    ia_nota = probar(&ia_mejor, ia_mejor_t);             // Lo primero que prueba es seguir igual
    J = ia_real; ia_prueba = 0u;
}

static __attribute__((noinline)) void ia_probar_otro(void) {
    static const s8 HACIA[8] = { 1, 1, 1, 1, 1, 0, 0, -1 };
    u32 a = rand_u32();
    Plan p = { HACIA[a & 7u], HACIA[(a >> 3) & 7u], (u8)((a >> 6) & 63u), (u8)((a >> 12) & 63u), 0u, (u8)((a >> 24) & 63u) };
    if (p.salta > 47u) p.salta = 0u;
    p.suelta = (u8)(p.salta + 1u + ((a >> 18) & 15u));
    J = ia_base;
    s32 nota = probar(&p, 0u);
    if (nota > ia_nota) { ia_nota = nota; ia_mejor = p; ia_mejor_t = 0u; }
}

// Mientras cumple un plan, y hasta que se acabe el cuadro, prueba otros desde donde aquel lo va a dejar
static void ia_pensar(u32 limite) {
    if (J.estado_j != J_JUGANDO) return;
    u32 t = leer_csr(mcycle);
    ia_real = J; ia_prueba = 1u;
    while ((s32)(limite - t - ia_costo) > 0) {
        ia_probar_otro(); ia_planes++;
        u32 d = leer_csr(mcycle) - t;
        if (d > ia_costo) ia_costo = d;
        t += d;
    }
    J = ia_real; ia_prueba = 0u;
}

// ============================================================================
// SONIDO. Compara el juego de antes con el de ahora: asi no suena lo que el piloto nada mas ensaya
// ============================================================================
static u8 sin_musica;
static void oir(void) {                                  // Voces: 0, la melodia; 1, el bajo; de la 4 a la 6, los efectos
    static const char *const MELODIA[4] = {              // Una por fondo: pradera, cueva o castillo, desierto y nieve
        "o5g2b>d<b2g2" "a2ge2ge2" "f+ga2f+2d2" "gab4r2" "e2gb2ge2" ">c2<bag2e2" "f+af+de2f+2" "g4r4",
        "d2rfra-2r" "g2rfrd2r" "c+2rerg2r" "f2rerd2r" "b-2rara-2r" "g2rfre2r" "a>c+e<a>c+e<a2" "d4r4",
        "o5e2fg+f2e2" "fedc<b2>d2" "c2defed2" "e6r2" "b2>c<ag+2b2" "a2g+fe2f2" "g+afedfg+2" "e6r2",
        "o5f+2a2>d2<" "b4a2" "g2b2>e2<" "a6" ">d2c+2<b2" "a2f+2d2" "e2f+2g2" "f+4r2"
    }, *const BAJO[4] = {
        "o2g2>d2<g2>d2" "c2g2c2g2" "d2a2d2a2" "<g2>d2<g2>d2" "<e2b2e2b2>" "c2g2c2g2" "d2a2d2f+2" "<g2>d2<g4",
        "o2d4r2d2" "d4r2d2" "<a4r2a2>" "d4r2d2" "<g4r2g2>" "c4r2c2" "<a4r2a2>" "d8",
        "o2e3be2b2" "e3be2b2" "a3>e<a2>e2<" "e3be2b2" "e3be2b2" "d3ad2a2" "e3be2b2" "e6r2",
        "o3d2a2a2" "<g2>d2d2" "<e2b2b2>" "<a2>e2e2" "<b2>f+2f+2" "d2a2a2" "<a2>e2e2" "d2a2r2"
    };
    static u32 monedas, vidas, puntos;
    static s32 vy;
    static u8  estado, forma, premio, va;
    u8 f = TEMAS[(J.mundo - 1u) % NUM_MUNDOS].fondo, toca = (sin_musica || J.estado_j != J_JUGANDO) ? 0u : (u8)(f + (J.star_t ? 5u : 1u));
    if (toca != va) {                                    // Con la estrella, la misma y mas aprisa
        u32 ms = (f == 3u ? 160u : 125u) >> (toca > 4u);
        va = toca;
        musica(0u, toca ? MELODIA[f] : 0, f == 3u ? ONDA_SENO : ONDA_PULSO, f == 3u ? 90u : 55u, ms);
        musica(1u, toca ? BAJO[f] : 0, ONDA_TRIANGULO, 120u, ms);
    }
    if (J.estado_j != estado) {
        if (J.estado_j == J_MUERTE)       musica(4u, "o5e-2d-2<b-2g2e-8.", ONDA_CUADRADA, 80u, 90u);
        else if (J.estado_j == J_BANDERA) musica(4u, "o5ceg>c<fa>cf<gb>dg8.", ONDA_CUADRADA, 70u, 85u);
        else if (J.estado_j == J_PERDIO)  musica(4u, "a-4g4f4d-4c12.", ONDA_PULSO, 80u, 120u);
        else if (J.estado_j == J_FIN)     musica(4u, "o5c2e2g2>c4<a2>f2e2d2<b2>c8r4", ONDA_CUADRADA, 70u, 110u);
    } else if (J.pl.vy < vy - 300) {                     // Un impulso hacia arriba: brinco, o piso a alguien
        if (J.puntos != puntos) sonar(4u, ONDA_TRIANGULO, 57, 200u, 100u, -16);
        else sonar(4u, ONDA_PULSO, forma ? 55 : 60, 60u, 170u, 13);
    } else if (J.monedas == monedas && J.puntos != puntos) sonar(4u, ONDA_RUIDO, 90, 110u, 120u, -20);
    if (J.vidas > vidas)        musica(5u, "o6cfa>c4.", ONDA_CUADRADA, 60u, 80u);
    else if (J.pl_estado > forma) musica(5u, "o5ceg+ce>c3.", ONDA_CUADRADA, 60u, 60u);
    else if (J.pl_estado < forma) musica(5u, "o5ec<a-e3.", ONDA_CUADRADA, 70u, 60u);
    else if (J.monedas != monedas) musica(5u, "o6da3.", ONDA_CUADRADA, 45u, 60u);
    if (J.pow_tipo > premio)    sonar(6u, ONDA_PULSO, 60, 60u, 400u, 14);
    else if (J.bonk_t == 10u) {
        if (mapa_en(J.bonk_r, J.bonk_c) == T_AIRE) sonar(6u, ONDA_RUIDO, 84, 170u, 260u, -24);
        else sonar(6u, ONDA_TRIANGULO, 45, 200u, 80u, -8);
    } else if (J.jefe.golpe == 40u) sonar(6u, ONDA_SIERRA, 48, 130u, 260u, -14);
    else if (J.fire_cd == 15u)  sonar(6u, ONDA_RUIDO, 100, 80u, 120u, -30);
    monedas = J.monedas; vidas = J.vidas; puntos = J.puntos; vy = J.pl.vy; estado = J.estado_j; forma = J.pl_estado; premio = J.pow_tipo;
}

// ============================================================================
// TECLAS. Una terminal no avisa cuando sueltas una tecla: cada una dura un rato
// ============================================================================
static void manual(void) {
    paso(man_t ? man_dir : 0, man_salta, man_sostiene ? 1u : 0u, man_fuego);
    man_salta = 0u; man_fuego = 0u;
    if (man_t) man_t--;
    if (man_sostiene) man_sostiene--;
}

static void leer_uart(void) {
    while (UART_ESTADO & 2u) {
        u8 c = (u8)UART_DATO;
        rng ^= leer_csr(mcycle) ^ ((u32)c << 5);
        if (esc_st == 1u) { esc_st = (c == '[') ? 2u : 0u; continue; }
        if (esc_st == 2u) {
            esc_st = 0u;
            if (c >= 'A' && c <= 'D') c = (u8)("wsda"[c - 'A']);
            else continue;
        }
        if (c == 0x1Bu) { esc_st = 1u; continue; }
        if (c >= 'A' && c <= 'Z') c = (u8)(c + 32u);

        if (c == 'p')      { modo_auto = titulo | (modo_auto ^ 1u); titulo = 0u; ia_olvidar(); }
        else if (c == 'v') aplicar_video_y_escala(modo_vid ^ 1u, escala_idx);
        else if (c == 'e') aplicar_video_y_escala(modo_vid, (u8)((escala_idx + 1u) % 3u));
        else if (c == 'c') cam3d_modo = (u8)((cam3d_modo + 1u) % 3u);
        else if (c == 'm') sin_musica ^= 1u;
        else if (c == 'n') { J.mundo = J.mundo % NUM_MUNDOS + 1u; cargar_nivel(); }
        else if (c == 'r' || titulo || J.estado_j >= J_PERDIO) { titulo = 0u; modo_auto = 0u; nuevo_juego(); }
        else {
            modo_auto = 0u;
            if (c == 'a' || c == 'd') {                  // Windows repite a los 250 ms: el primer toque dura casi eso
                s8 d = (c == 'd') ? 1 : -1;
                man_t = (man_t && man_dir == d) ? 8u : 12u; man_dir = d;
            }
            else if (c == 's') { man_t = 0u; man_sostiene = 0u; }
            else if (c == 'f' || c == 'x') man_fuego = 1u;
            else if (c == 'w' || c == ' ' || c == 'k') { // Al apretar otra tecla, Windows deja de repetir la de avanzar: el salto la sostiene
                man_salta = 1u; man_sostiene = 16u;
                if (man_t) man_t = 40u;
            }
        }
    }
}

// ============================================================================
// DIBUJO. La camara no gira, se corre: todo son cajas derechas, el frente es un rectangulo y las tapas, trapecios, y cada
// cara es un solo medio triangulo de la GPU. No usa Z: dibuja de lo mas lejos de los ojos a lo mas cerca, y cada punto
// cuesta la quinta parte
// ============================================================================
static float cam_x, ojo_x, ojo_y, lejos_inv, gira, fig_z, fig_ve;
static s32   g_x0, g_y;                                  // Donde empieza la cara que se pinta, y el renglon en que va
static u32   g_opt;
static u8    solo_frente;

#define CAM_Y 7.0f                                       // El renglon del mapa que queda a media pantalla: caben justo los 14
#define HONDO 2.6f                                       // El piso, del frente al fondo, en cuadros

typedef struct { float k, x, y; } Corte;                 // Una profundidad: el punto (x, y) del mapa se ve en (c.x + x * c.k, c.y + y * c.k)
static __attribute__((noinline)) void corte(Corte *c, float z) {
    c->k = focal / (z * lejos_inv + 1.0f);
    c->x = half_w + (z * ojo_x - cam_x) * c->k;
    c->y = half_h + (z * ojo_y - CAM_Y) * c->k;
}

static inline u32 fijo(float v) { return (u32)(s32)(v * 65536.0f); }
static inline s32 abajo(float v) { return (s32)(v + 1000.0f) - 1000; }       // Hacia abajo, tambien con negativos

// Los renglones de ya a yb, entre el lado que va de ia a ib y el que va de da a db. u, v y luz siguen de la banda anterior
static __attribute__((noinline)) void banda(float ya, float yb, float ia, float ib, float da, float db) {
    s32 y1 = abajo(yb + 0.5f);
    if (y1 <= g_y || (float)g_x0 >= orilla_x) return;
    float inv = 1.0f / (yb - ya), fy = (float)g_y + 0.5f - ya, base = (float)g_x0 - 0.5f;
    ia = __builtin_fmaxf(ia, -100.0f); ib = __builtin_fmaxf(ib, -100.0f);           // A lo mas 100 puntos fuera de la imagen:
    da = __builtin_fminf(da, orilla_x); db = __builtin_fminf(db, orilla_x);         // mas alla empieza el renglon de junto
    ib = (ib - ia) * inv; db = (db - da) * inv;
    GPU_XI = fijo(ia + ib * fy - base); GPU_DXI = fijo(ib);
    GPU_XD = fijo(da + db * fy - base); GPU_DXD = fijo(db);
    GPU_DESTINO = GPU_LUGAR(pag_act, g_x0, g_y);
    GPU_TAMANO = (u32)(y1 - g_y) << 16;
    GPU_TRIANGULO = g_opt;
    g_y = y1; tri_frame++;
}

// Una cara con las orillas de arriba (de xa a xb) y de abajo (de xc a xd) horizontales
static __attribute__((noinline)) void cara(
    float xa, float xb, float ya, float xc, float xd, float yc, float u, float v, float luz, u32 opt)
{
    float inv = 1.0f / (yc - ya), du = 2.0f * u / (xb - xa + xd - xc), m = (xc - xa + xd - xb) * 0.5f * inv;
    g_x0 = abajo((xa < xc) ? xa : xc); g_y = abajo(ya + 0.5f); g_opt = opt;
    float fy = (float)g_y + 0.5f - ya;
    GPU_U = fijo(((float)g_x0 + 0.5f - xa - m * fy) * du); GPU_DU = fijo(du); GPU_DUY = fijo(-du * m);
    v *= inv;
    GPU_V = fijo(v * fy); GPU_DV = 0u; GPU_DVY = fijo(v);
    GPU_L = fijo(luz); GPU_DL = 0u; GPU_DLY = 0u;
    banda(ya, yc, xa, xc, xb, xd);
}

// Una cara de lado: la orilla izquierda va de ai a bi en xi; la derecha, de ad a bd en xd
static float orilla(float y, float a, float b, float x, float m, float n) {
    return (y < a) ? x + (y - a) * m : (y > b) ? x + (y - b) * n : x;
}
static __attribute__((noinline)) void lado(
    float xi, float ai, float bi, float xd, float ad, float bd, float u, float v, u32 opt)
{
    float ancho = xd - xi, e[4] = { ai, ad, bi, bd };
    if (ancho < 0.5f) return;
    if (ad < ai) { e[0] = ad; e[1] = ai; }
    if (bd < bi) { e[2] = bd; e[3] = bi; }
    if (e[2] < e[1]) { float t = e[1]; e[1] = e[2]; e[2] = t; }
    g_x0 = abajo(xi); g_y = abajo(e[0] + 0.5f); g_opt = opt;
    float fx = (float)g_x0 + 0.5f - xi, s = (ad - ai) / ancho;
    u /= ancho; v /= (bi - ai);
    GPU_U = fijo(u * fx); GPU_DU = fijo(u); GPU_DUY = 0u;
    GPU_V = fijo(((float)g_y + 0.5f - ai - s * fx) * v); GPU_DV = fijo(-s * v); GPU_DVY = fijo(v);
    GPU_L = 4u << 16; GPU_DL = 0u; GPU_DLY = 0u;
    float m = ancho / (ad - ai), n = ancho / (bd - bi);
    for (u32 k = 0u; k < 3u; k++) {
        banda(e[k], e[k + 1u], orilla(e[k], ai, bi, xi, m, n), orilla(e[k + 1u], ai, bi, xi, m, n),
                               orilla(e[k], ad, bd, xd, m, n), orilla(e[k + 1u], ad, bd, xd, m, n));
    }
}

enum { SIN_IZQ = 1, SIN_DER = 2, SIN_TAPA = 4, ESTIRA = 8 };         // Caras que tapa el vecino; ESTIRA: el dibujo, una sola vez a lo ancho
static __attribute__((noinline)) void caja(
    float x0, float y0, float x1, float y1, float z0, float z1, u32 tex, u32 tapa, u32 op)
{
    Corte a, b;
    corte(&a, z0); corte(&b, z1);
    float ax = a.x + x0 * a.k, bx = a.x + x1 * a.k, ay = a.y + y0 * a.k, by = a.y + y1 * a.k;
    float cx = b.x + x0 * b.k, dx = b.x + x1 * b.k, cy = b.y + y0 * b.k, dy = b.y + y1 * b.k;
    float u = (x1 - x0) * 16.0f, v = (y1 - y0) * 16.0f, w = (z1 - z0) * 16.0f;
    if (u < 16.0f || (op & ESTIRA)) u = 16.0f;
    if (v < 16.0f) v = 16.0f;
    if (w < 16.0f) w = 16.0f;
    tex = GPU_TEXTURA(tex, 16); tapa = GPU_TEXTURA(tapa, 16);
    if (solo_frente) { cx = ax; dx = bx; cy = ay; dy = by; }
    if (cy < ay && !(op & SIN_TAPA)) cara(cx, dx, cy, ax, bx, ay, u, w, 7.0f, tapa);
    if (dy > by)                     cara(ax, bx, by, cx, dx, dy, u, w, 2.0f, tex);
    if (cx < ax && !(op & SIN_IZQ))  lado(cx, cy, dy, ax, ay, by, w, v, tex);
    if (dx > bx && !(op & SIN_DER))  lado(bx, ay, by, dx, cy, dy, w, v, tex);
    cara(ax, bx, ay, ax, bx, by, u, v, 6.0f, tex);
}

// Un dibujo recortado y con grueso: varias copias, primero las de atras, en sombra. Se ve la parte fig_ve de arriba
static __attribute__((noinline)) void figura(float x, float y, float w, float h, u32 tex, u32 espejo) {
    u32 lado_t = (tex == TX_JEFE) ? 32u : 16u;
    float u = espejo ? -(float)lado_t : (float)lado_t;
    for (s32 i = (w < 0.8f) ? 1 : 3; i >= 0; i--) {
        Corte c;
        corte(&c, fig_z + (float)i * 0.1f);
        float xa = c.x + x * c.k, xb = xa + w * c.k, ya = c.y + y * c.k;
        cara(xa, xb, ya, xa, xb, ya + h * fig_ve * c.k, u, (float)lado_t * fig_ve, i ? 3.0f : 7.0f,
             GPU_TEXTURA(tex, lado_t) | GPU_TRANSPARENTE(C_TRANSP));
    }
}

#define INV12 (1.0f / 12.0f)

// Como se ve cada pieza del mapa, en 1/32 de cuadro
typedef struct { u8 tex, tapa; s8 dx, y0, y1, z0, z1; } Forma;
static const Forma FORMAS[19] = {
    { 0u, 0u, 0, 0, 0, 0, 0 },                      { TX_SUELO,  TX_PASTO,  0, 0, 32, 0, 83 },
    { TX_LAD,    TX_LAD,    0, 0, 32, 0, 32 },      { TX_PREG,   TX_PREG,   0, 0, 32, 0, 32 },
    { TX_PREG,   TX_PREG,   0, 0, 32, 0, 32 },      { TX_PREG,   TX_PREG,   0, 0, 32, 0, 32 },
    { TX_USADO,  TX_USADO,  0, 0, 32, 0, 32 },      { TX_TUBO,   TX_BOCA,  -3, 0, 32, 0, 48 },
    { TX_TUBO,   TX_TUBO,   0, 0, 0, 0, 0 },        { TX_TUBO,   TX_TUBO,   2, 0, 32, 3, 45 },
    { TX_TUBO,   TX_TUBO,   0, 0, 0, 0, 0 },        { TX_PIEDRA, TX_PIEDRA, 0, 0, 32, 0, 32 },
    { TX_CAST,   TX_CAST,   0, 0, 32, 0, 32 },      { TX_MADERA, TX_MADERA, 0, 0, 20, 2, 34 },
    { 0u, 0u, 0, 0, 0, 0, 0 },                      { TX_TUBO,   TX_TUBO,  14, 0, 32, 14, 18 },
    { TX_CAST,   TX_CAST,   0, 0, 32, 12, 60 },     { TX_PUERTA, TX_PUERTA, 0, 0, 32, 11, 13 },
    { TX_LAVA,   TX_LAVA,   0, 7, 32, 0, 83 }
};

static __attribute__((noinline)) void moneda(float x, float y) {
    figura(x - 0.36f * gira, y - 0.4f, 0.72f * gira, 0.8f, TX_MONEDA, 0u);
}

// La sombra de algo de w puntos de ancho: el piso que tiene abajo, con menos luz, en tres tiras
static __attribute__((noinline)) void sombra(s32 x, s32 y, s32 w) {
    s32 c = div12((x >> 8) + (w >> 1)), r = div12((y >> 8) + 8);
    while (r < MAP_H && !es_solido(mapa_en(r, c))) r++;
    if (r >= MAP_H) return;
    float xm = (float)x * (INV12 / 256.0f) + (float)w * (INV12 * 0.5f), fr = (float)r;
    for (u32 k = 0u; k < 3u; k++) {
        Corte p, q;
        float z = 0.3f + (float)k * 0.14f, a = (float)w * ((k == 1u) ? INV12 * 0.5f : INV12 * 0.36f);
        corte(&p, z); corte(&q, z + 0.14f);
        cara(q.x + (xm - a) * q.k, q.x + (xm + a) * q.k, q.y + fr * q.k,
             p.x + (xm - a) * p.k, p.x + (xm + a) * p.k, p.y + fr * p.k, a * 32.0f, 2.2f, 3.0f, GPU_TEXTURA(FORMAS[J.mapa[r][c]].tapa, 16));
    }
}

static inline u8 lleno(u8 t) { return ((t >= T_SUELO && t <= T_USADO) || t == T_PIEDRA || t == T_CAST) ? 1u : 0u; }
static u8 tapa_lado(u8 t, u8 vecino) { return (vecino == T_SUELO || (lleno(vecino) && t != T_SUELO)) ? 1u : 0u; }

static __attribute__((noinline)) void casilla(s32 r, s32 c, s32 e) {
    u8 t = J.mapa[r][c];
    const Forma *f = &FORMAS[t];
    float y = (float)r, d = (float)f->dx * 0.03125f;
    u32 tex = f->tex, op = 0u;
    if (J.bonk_t && r == J.bonk_r && c == J.bonk_c) y -= 0.25f;
    if (t == T_MONEDA) { fig_z = 0.45f; moneda((float)c + 0.5f, y + 0.5f); return; }
    if (tapa_lado(t, mapa_en(r, c - 1))) op |= SIN_IZQ;
    if (tapa_lado(t, mapa_en(r, e)))     op |= SIN_DER;
    if (tapa_lado(t, mapa_en(r - 1, c))) op |= SIN_TAPA;
    else if (t == T_SUELO) tex = TX_BORDE;
    if (t == T_TUBO_TL || t == T_TUBO_BL) op |= ESTIRA;
    caja((float)c + d, y + (float)f->y0 * 0.03125f, (float)e - d, y + (float)f->y1 * 0.03125f,
         (float)f->z0 * 0.03125f, (float)f->z1 * 0.03125f, tex, f->tapa, op);
}

// Una figura, con el lugar en puntos del mundo por 256 y el tamano en cuadros. No dibuja lo que queda fuera. Como la figura
// va mas al fondo que los frentes, la camara la corre encima de los de junto: esos se pintan otra vez
static __attribute__((noinline)) void figura_en(s32 x, s32 y, float dx, float dy, float w, float h, u32 tex, u32 espejo) {
    float fx = (float)x * (INV12 / 256.0f) + dx, fy = (float)y * (INV12 / 256.0f) + dy, z = fig_z + 0.3f;
    if (fx < cam_x - 18.0f || fx > cam_x + 16.0f) return;
    figura(fx, fy, w, h, tex, espejo);
    solo_frente = 1u;
    s32 c1 = abajo(fx + w + __builtin_fmaxf(z * ojo_x, 0.0f)), r1 = abajo(fy + h - 0.1f);
    for (s32 r = abajo(fy + z * ojo_y); r <= r1; r++) {
        for (s32 c = abajo(fx + __builtin_fminf(z * ojo_x, 0.0f)); c <= c1; c++) {
            u8 t = mapa_en(r, c);
            if (!es_solido(t)) continue;
            s32 ci = (t == T_TUBO_TR || t == T_TUBO_BR) ? c - 1 : c;
            casilla(r, ci, (t >= T_TUBO_TL && t <= T_TUBO_BR) ? ci + 2 : c + 1);
        }
    }
    solo_frente = 0u;
}

// Un renglon del mapa: junta las casillas iguales y las dibuja de las orillas hacia los ojos
static void renglon(s32 r, s32 c0, s32 c1, s32 ojo) {
    u8 ini[48], fin[48];
    u32 n = 0u, i = 0u;
    for (s32 c = c0, e; c < c1; c = e) {
        u8 t = J.mapa[r][c], arriba = mapa_en(r - 1, c);
        e = c + 1;
        if (t == T_AIRE || t == T_TUBO_TR || t == T_TUBO_BR) continue;
        if (t == T_TUBO_TL || t == T_TUBO_BL) e++;
        else while (e < c1 && J.mapa[r][e] == t && t != T_MONEDA && !(J.bonk_t && r == J.bonk_r && (e == J.bonk_c || c == J.bonk_c))
                    && tapa_lado(t, mapa_en(r - 1, e)) == tapa_lado(t, arriba)) e++;
        ini[n] = (u8)c; fin[n++] = (u8)e;
    }
    while (i < n && fin[i] <= ojo) { casilla(r, ini[i], fin[i]); i++; }
    while (n > i) { n--; casilla(r, ini[n], fin[n]); }
}

// ---- Fondo: rectangulos de pocos renglones, que a la GPU casi no le cuestan
static inline __attribute__((always_inline)) void raya(s32 x, s32 y, s32 w, s32 h, u32 col) {
    if (x < 0) { w += x; x = 0; }
    if (x + w > ancho_act) w = ancho_act - x;
    if (w <= 0) return;
    GPU_DESTINO = GPU_LUGAR(pag_act, x, y);
    GPU_TAMANO = (u32)w | (u32)h << 16;
    GPU_LLENAR = col;
}
static __attribute__((noinline)) void g_rect(s32 x, s32 y, s32 w, s32 h, u32 col) { raya(x, y, w, h, col); }
static __attribute__((noinline)) void g_box(s32 x, s32 y, s32 w, s32 h, u32 col) {
    g_rect(x * hud_sc, y * hud_sc, w * hud_sc, h * hud_sc, col);
}

// La punta en (x, y) y, h mas abajo (o mas arriba, si es negativo), w de cada lado. Redondo, o un pico con un lado al sol
static __attribute__((noinline)) void cerro(s32 x, s32 y, s32 w, s32 h, u32 redondo, u32 col) {
    s32 d = (hud_sc + 1) >> 1, dy = d;
    float fw = (float)w, dt = (float)d / (float)iabs(h);
    if (h < 0) { dy = -d; y -= d; }
    for (float t = dt * 0.5f; t < 1.0f; t += dt, y += dy) {
        if (redondo) { s32 a = (s32)(fw * __builtin_sqrtf(t * (2.0f - t))); raya(x - a, y, 2 * a, d, col); }
        else         { s32 a = (s32)(fw * t); raya(x - a, y, a, d, col + 1u); raya(x, y, a, d, col); }
    }
}

static s32 valle_y;                                      // Donde acaba el fondo: ahi empieza el piso
static void sierra(s32 despacio, s32 separa, s32 ancho, s32 alto, u32 redondo, u32 col, u32 nieve) {
    s32 corre = J.cam_x * hud_sc / despacio, paso_x = separa * hud_sc, k = corre / paso_x;
    for (s32 x = k * paso_x - corre; x < ancho_act + paso_x; x += paso_x, k++) {
        s32 q = 24 - ((k * 11) & 15), h = alto * hud_sc * q / 24, w = ancho * hud_sc * q / 24, y = valle_y - h;
        cerro(x, y, w, h, redondo, col);
        if (nieve) cerro(x, y, w >> 2, h >> 2, 0u, C_NIEVE);
    }
}

static void nube(s32 x, s32 y) {
    cerro(x - 11 * hud_sc, y + 5 * hud_sc, 9 * hud_sc, 8 * hud_sc, 1u, C_NUBE);
    cerro(x + 12 * hud_sc, y + 6 * hud_sc, 8 * hud_sc, 7 * hud_sc, 1u, C_NUBE);
    cerro(x, y, 13 * hud_sc, 13 * hud_sc, 1u, C_NUBE);
    g_rect(x - 20 * hud_sc, y + 13 * hud_sc, 40 * hud_sc, 2 * hud_sc, C_NUBE_S);
}

static void dibujar_fondo(u32 tipo) {
    s32 vw = ancho_act / hud_sc, prev = 0;
    for (s32 i = 1; i <= 64; i++) {
        s32 y = valle_y * i / 64;
        g_rect(0, prev, ancho_act, y - prev, PAL_CIELO + (u32)i - 1u);
        prev = y;
    }
    g_rect(0, prev, ancho_act, alto_act + 40 - prev, C_VALLE);

    if (tipo == 1u) {
        s32 corre = J.cam_x / 4, k = corre / 64;
        u8 castillo = ((J.mundo & 3u) == 0u) ? 1u : 0u;
        for (s32 x = k * 64 - corre; x < vw + 64; x += 64, k++) {
            if (castillo) {                              // Ventanas con el fuego de afuera, y columnas
                cerro((x + 36) * hud_sc, 34 * hud_sc, 13 * hud_sc, 16 * hud_sc, 1u, C_NUBE);
                g_box(x + 23, 50, 26, 44, C_NUBE);
                g_box(x + 35, 34, 2, 60, C_VALLE);
                g_rect(x * hud_sc, 0, 12 * hud_sc, prev, C_LEJOS); g_rect(x * hud_sc, 0, 3 * hud_sc, prev, C_LEJOS_L);
                g_box(x - 3, 18, 18, 5, C_LEJOS_L);
            } else {
                s32 h = 40 + (k * 23 & 31);
                cerro((x + 14) * hud_sc, (18 + h) * hud_sc, 13 * hud_sc, -(18 + h) * hud_sc, 0u, C_LEJOS);
                cerro((x + 46) * hud_sc, prev - h * hud_sc, 17 * hud_sc, h * hud_sc, 0u, C_LEJOS);
            }
        }
        return;
    }
    if (tipo == 2u) {
        cerro((vw - 60) * hud_sc, 18 * hud_sc, 17 * hud_sc, 17 * hud_sc, 1u, C_SOL);
        cerro((vw - 60) * hud_sc, 52 * hud_sc, 17 * hud_sc, -17 * hud_sc, 1u, C_SOL);
    }
    s32 w = (vw + 60) * hud_sc, c = (s32)(cuadro >> 2) * hud_sc / 4 + J.cam_x * hud_sc / 10;
    for (s32 i = 0; i < 3; i++) nube(w - 25 * hud_sc - (c + i * w / 3) % w, (18 + (i * 17 & 31)) * hud_sc);
    sierra(8, 92, 66, 78, 0u, C_LEJOS, tipo == 3u);
    sierra(4, 74, 46, 34, tipo != 2u, C_CERCA, 0u);
}

// ---- Letras
static u32 largo(u32 n) { return (n < 1000u) ? 3u : 4u; }
static __attribute__((noinline)) char *num(char *p, u32 n, u32 cifras) {
    for (u32 k = cifras; k--; n /= 10u) p[k] = (char)('0' + n % 10u);
    p[cifras] = 0;
    return p + cifras;
}
static __attribute__((noinline)) void g_txt(s32 x, s32 y, const char *s, s32 e, u32 color) {
    for (; *s; s++, x += 6 * e) {
        if (*s == ' ') continue;
        u32 n = (*s >= 'A') ? (u32)(*s - 'A') + 10u : (*s == '-') ? 36u : (u32)(*s - '0');
        for (u32 k = 0u; k < 2u; k++) {                  // Primero la sombra
            s32 d = k ? 0 : (e + 1) >> 1;
            gpu_copiar(GPU_LUGAR(IMG_SPR, n * 6u, Y_LETRAS + (k ? color : 2u) * 8u), GPU_LUGAR(pag_act, x + d, y + d),
                       5u, 5u, GPU_TRANSPARENTE(C_TRANSP) | GPU_ESCALA((u32)e));
        }
    }
}
static __attribute__((noinline)) void letrero(s32 y, const char *s, s32 e, u32 color) {      // Centrado; y en puntos del letrero
    s32 n = 0;
    while (s[n]) n++;
    e *= hud_sc;
    if (e > 15) e = 15;                                  // Lo mas que agranda la GPU
    g_txt((ancho_act - 6 * e * n + e) / 2, y * hud_sc, s, e, color);
}
static __attribute__((noinline)) void icono(s32 x, u32 tex) {        // Acaba en x, a la altura de las letras de arriba
    s32 e = (hud_sc + 1) >> 1;
    gpu_copiar(GPU_LUGAR(IMG_SPR, 0, tex * 16u), GPU_LUGAR(pag_act, x * hud_sc - 16 * e, hud_sc * 17 / 2 - 8 * e), 16u, 16u, GPU_TRANSPARENTE(C_TRANSP) | GPU_ESCALA((u32)e));
}

// ---- Un cuadro completo
static void dibujar_actores(void) {
    u32 aleteo = (J.tic >> 3) & 1u;
    fig_z = 0.35f;
    for (u32 i = 0u; i < MAX_PLATS; i++) {
        Plat *plt = &J.plats[i];
        if (!plt->act) continue;
        float x = (float)(plt->x >> 8) * INV12, y = (float)(plt->y >> 8) * INV12;
        if (x < cam_x - 18.0f || x > cam_x + 16.0f) continue;
        u32 tex = (plt->tipo == PLT_CAE) ? TX_LAD : TX_MADERA;
        if (plt->tipo == PLT_CAE && plt->dy && (J.tic & 2u)) x += 0.05f;
        caja(x, y, x + 3.0f, y + 0.45f, 0.05f, 0.95f, tex, tex, 0u);
    }
    figura_en(FLAG_COL * TILE << 8, J.bandera_y << 8, -0.95f, 0.0f, 1.45f, 1.2f, TX_BANDERA, 0u);
    if (J.pop_t) moneda((float)J.pop_x * INV12 + 0.25f, (float)J.pop_y * INV12 + 0.4f);

    for (u32 i = 0u; i < MAX_PLANT; i++) {
        Planta *pt = &J.plantas[i];
        if (!pt->act || !pt->vivo || pt->off_y >= 13) continue;
        fig_ve = (float)(12 - pt->off_y) * INV12;
        if (pt->off_y < 12) figura_en(pt->x << 8, (pt->base_y + pt->off_y) << 8, aleteo ? 0.0f : 0.08f, 0.0f, aleteo ? 1.0f : 0.84f, 1.0f, TX_PLANTA, 0u);
    }
    for (u32 i = 0u; i < MAX_PODO; i++) {
        Podoboo *pd = &J.podos[i];
        s32 tapa = (13 * TILE + 3) - (pd->y >> 8);       // Lo que asoma de la lava
        if (!pd->act || pd->espera || tapa <= 0) continue;
        fig_ve = (tapa < TILE) ? (float)tapa * INV12 : 1.0f;
        figura_en(pd->x << 8, pd->y, 0.0f, 0.0f, 1.0f, 1.0f, TX_FUEGO, aleteo);
    }
    fig_ve = 1.0f;
    u8 se_ve = (J.estado_j != J_PERDIO && !(J.estado_j >= J_CASTILLO && J.estado_j != J_MUERTE && (J.pl.x >> 8) >= (CAST_COL + 2) * TILE)) ? 1u : 0u;
    if (se_ve && J.estado_j != J_MUERTE) sombra(J.pl.x, J.pl.y, 12);
    if (J.pow_tipo) {
        sombra(J.pow_x, J.pow_y, 11);
        figura_en(J.pow_x, J.pow_y, 0.0f, 0.0f, 1.0f, 1.0f, (J.pow_tipo == POW_HONGO) ? TX_HONGO : (J.pow_tipo == POW_FLOR) ? TX_FLOR : TX_STAR, 0u);
    }
    for (u32 i = 0u; i < MAX_BOLAS; i++) {
        if (J.bolas[i].act) figura_en(J.bolas[i].x, J.bolas[i].y, -0.05f, -0.05f, 0.5f, 0.5f, TX_FUEGO, J.bolas[i].vx < 0);
    }
    for (u32 i = 0u; i < MAX_ENEM; i++) {
        Enemigo *e = &J.enem[i];
        s32 ex = e->x >> 8;
        if (!e->vivo || ex < J.cam_x - 40 || ex > J.cam_x + 320) continue;
        u32 izq = (e->vx < 0) ? 1u : 0u;
        if (e->tipo != E_LLAMA) sombra(e->x, e->y, 12);
        if (e->tipo == E_GOOMBA)      figura_en(e->x, e->y, 0.0f, 0.0f, 1.0f, 1.0f, TX_GOOMBA, aleteo);
        else if (e->tipo == E_APLAST) figura_en(e->x, e->y, 0.0f, 0.65f, 1.0f, 0.35f, TX_GOOMBA, 0u);
        else if (e->tipo == E_LLAMA)  figura_en(e->x, e->y, 0.0f, 0.0f, 1.0f, 1.0f, TX_FUEGO, izq);
        else if (e->tipo == E_CAPA)   figura_en(e->x, e->y, 0.0f, 0.0f, 1.0f, 1.0f, TX_CAPA, e->vx ? (J.tic >> 2) & 1u : 0u);
        else {
            if (e->tipo == E_VOLADOR) figura_en(e->x, e->y, izq ? 0.45f : -0.2f, aleteo ? -0.45f : -0.2f, 0.75f, aleteo ? 0.75f : 0.5f, TX_ALA, izq ^ 1u);
            figura_en(e->x, e->y, -0.1f, aleteo ? -0.3f : -0.25f, 1.25f, 1.3f, TX_KOOPA, izq);
        }
    }
    if (J.jefe.vida && !(J.jefe.golpe & 4u)) {
        sombra(J.jefe.x, J.jefe.y, 26);
        figura_en(J.jefe.x, J.jefe.y, -0.1f, aleteo ? -0.1f : 0.0f, 2.35f, aleteo ? 2.27f : 2.17f, TX_JEFE, 0u);
    }

    if (se_ve && !(J.invuln_t & 4u)) {
        float a = (float)pl_alto() * INV12;
        figura_en(J.pl.x, J.pl.y, 0.5f - a * 0.5f, 0.0f, a, a,
                  (!J.pl.su && J.estado_j != J_BANDERA) ? TX_SALTO : (iabs(J.pl.vx) > 40 && (J.pl.x >> 11 & 1)) ? TX_PASO : TX_PIE, J.pl_dir ^ 1u);
    }

    Corte c;
    corte(&c, 0.4f);
    s32 lado_p = (s32)(c.k * 0.16f) + 1;
    for (u32 i = 0u; i < MAX_PART; i++) {
        Particula *pt = &part[i];
        if (!pt->vida) continue;
        pt->vida--; pt->x += pt->vx; pt->y += pt->vy; pt->vy += 45;
        s32 y = (s32)(c.y + (float)pt->y * (INV12 / 256.0f) * c.k);
        if (y >= 0 && y < alto_act) g_rect((s32)(c.x + (float)pt->x * (INV12 / 256.0f) * c.k), y, lado_p, lado_p, pt->col);
    }
    for (u32 i = 0u; i < MAX_POPS; i++) {
        Popup *po = &pops[i];
        if (!po->vida) continue;
        if ((--po->vida & 1u) == 0u) po->y--;
        s32 x = (s32)(c.x + (float)po->x * INV12 * c.k), y = (s32)(c.y + (float)po->y * INV12 * c.k);
        char s[8];
        num(s, po->val, largo(po->val));
        if (x >= 0 && x < ancho_act && y >= 0) g_txt(x, y, s, hud_sc, 0u);
    }
}

static void dibujar_letreros(void) {
    s32 vw = ancho_act / hud_sc, sc = hud_sc;
    char s[12];
    num(s, J.puntos > 999999u ? 999999u : J.puntos, 6u);     g_txt(8 * sc, 6 * sc, s, sc, 0u);
    icono(62, TX_MONEDA);  num(s, J.monedas, 2u);            g_txt(64 * sc, 6 * sc, s, sc, 1u);
    static const char MUNDO[] = "MUNDO 1-1";
    memcpy(s, MUNDO, sizeof MUNDO);
    s[6] = (char)('1' + ((J.mundo - 1u) >> 2)); s[8] = (char)('1' + ((J.mundo - 1u) & 3u));
    letrero(6, s, 1, 0u);
    if (J.tic < 100u && !titulo && J.estado_j == J_JUGANDO) letrero(50, s, 3, 1u);
    icono(vw - 68, TX_PIE); num(s, J.vidas, 1u);             g_txt((vw - 66) * sc, 6 * sc, s, sc, 0u);
    num(s, J.tiempo_seg, 3u);                                g_txt((vw - 26) * sc, 6 * sc, s, sc, J.tiempo_seg < 30u ? 1u : 0u);

    if (J.jefe.vida && J.jefe.t) {                           // La vida del jefe
        letrero(18, "CISC", 1, 1u);
        for (s32 i = 0; i < (s32)J.jefe.vida; i++) {
            g_box(vw / 2 - 5 * (s32)J.jefe.vida + i * 10, 26, 9, 5, C_NEGRO);
            g_box(vw / 2 - 5 * (s32)J.jefe.vida + i * 10 + 1, 27, 7, 3, PK(M_ROJO, 7));
        }
    }
    if (titulo) {
        letrero(26, "SUPER MISIRI BROS", 3, 1u);
        letrero(45, "3D", 3, 0u);
        if (cuadro & 32u) letrero(80, "PULSA UNA TECLA PARA JUGAR", 1, 0u);
    }
    if (J.estado_j == J_PERDIO) letrero(60, "FIN DEL JUEGO", 3, 0u);
    if (J.estado_j == J_FIN) {
        letrero(40, "LO LOGRASTE", 3, 1u);
        letrero(64, "RISC LE GANO A CISC", 2, 0u);
    }
}

static void dibujar_escena(void) {
    u32 tipo = TEMAS[J.mundo - 1u].fondo;
    cam_x = (float)J.cam_x * INV12 + 11.2f;
    // La camara: 0, en diagonal, hacia donde corres; 1, la otra diagonal; 2, de frente. Llega de a poco
    static const float OJO_X[3] = { -0.9f, 0.9f, 0.0f };
    ojo_x += (OJO_X[cam3d_modo] - ojo_x) * 0.12f;
    ojo_y += (((cam3d_modo < 2u) ? -0.72f : -0.2f) - ojo_y) * 0.12f;
    lejos_inv += (((cam3d_modo < 2u) ? 0.04f : 0.074f) - lejos_inv) * 0.12f;
    s32 ojo_c = (s32)(cam_x + ojo_x / lejos_inv), ojo_r = (s32)(CAM_Y + 10.0f + ojo_y / lejos_inv) - 9;    // Desde ese renglon para arriba se ve lo de abajo
    Corte fondo;
    corte(&fondo, HONDO);
    valle_y = (s32)(fondo.y + 12.0f * fondo.k) + 3;
    float t = (float)((s32)(cuadro & 63u) - 32) * 0.03125f;
    gira = 1.05f - t * t;
    fig_ve = 1.0f;

    dibujar_fondo(tipo);
    s32 c0 = (s32)cam_x - 17, c1 = (s32)cam_x + 18;
    if (c0 < 0) c0 = 0;
    if (c1 > MAP_W) c1 = MAP_W;
    renglon(13, c0, c1, ojo_c);
    renglon(12, c0, c1, ojo_c);
    fig_z = 1.7f;
    for (s32 c = (c0 > 5) ? c0 : 5; c < c1; c++) {           // Adornos, detras de por donde se camina
        u32 a = (u32)(c + 160 * (s32)J.mundo) * 2654435761u >> 24;
        if (a > 40u || J.mapa[12][c] != T_SUELO || J.mapa[12][c + 1] != T_SUELO || J.mapa[11][c] == T_SUELO) continue;
        float m = 1.1f + (float)(a & 3u) * 0.22f;
        figura((float)c, 12.0f - m, m, m, TX_ADORNO, (tipo == 1u) ? (cuadro >> 2) & 1u : a >> 2 & 1u);
    }
    if (ojo_r < 0) ojo_r = 0;
    for (s32 r = 11; r >= ojo_r; r--) renglon(r, c0, c1, ojo_c);
    for (s32 r = 0; r < ojo_r; r++) renglon(r, c0, c1, ojo_c);
    dibujar_actores();

    if (tipo == 3u || (J.mundo & 3u) == 0u) {                // Nieve que cae, o brasas que suben
        for (u32 i = 0u; i < 40u; i++) {
            u32 a = i * 2654435761u, y = (a >> 8) + cuadro * (1u + (i & 1u)) * (u32)hud_sc / 2u, x = (a >> 16) - (u32)(J.cam_x * hud_sc) + ((cuadro + i * 9u) >> 3 & 15u);
            u32 h = (u32)alto_act;
            g_rect((s32)(x % (u32)ancho_act), (s32)(tipo == 3u ? y % h : h - 1u - y % h), hud_sc, hud_sc, tipo == 3u ? C_BLANCO : C_FUEGO_H);
        }
    }
    dibujar_letreros();
}

// ============================================================================
// FRANJA DE ABAJO: LO QUE ESTA HACIENDO LA MAQUINA
// ============================================================================
static __attribute__((noinline)) void hud_str(const char *s) { for (; *s; s++) { pantalla_car(*s); hud_col++; } }
static __attribute__((noinline)) void hud_kv(const char *s, u32 n, u32 cifras) { char b[8]; hud_str(s); num(b, n, cifras); hud_str(b); }
static __attribute__((noinline)) void hud_ms(const char *s, u32 ciclos) {
    u32 cent = ciclos / (FRECUENCIA / 100000u);
    hud_kv(s, cent / 100u, 2u); hud_kv(".", cent % 100u, 2u);
}
static __attribute__((noinline)) void hud_fin(void) { while (hud_col < (modo_vid ? 79u : 119u)) hud_str(" "); }

static void estado_maquina(u32 c_cpu, u32 c_gpu) {
    u32 fps = FRECUENCIA * 10u / c_cuadro_real;
    pantalla_cursor(0u, 0u); hud_col = 0u;
    hud_kv(" FPS ", fps / 10u, 2u); hud_kv(".", fps % 10u, 1u);
    hud_ms("  CPU ", c_cpu); hud_ms(" ms  GPU ", c_gpu);
    hud_kv(" ms  CARAS ", tri_frame, 3u);
    hud_kv("  ", (u32)ancho_act, largo((u32)ancho_act)); hud_kv("x", (u32)alto_act, largo((u32)alto_act));
    if (modo_auto) { hud_kv("  PILOTO ", ia_planes, 3u); hud_str(" PLANES"); ia_planes = 0u; }
    else hud_str("  JUEGAS TU");
    hud_fin();
    pantalla_cursor(1u, 0u); hud_col = 0u;
    hud_str(" FLECHAS  F FUEGO  P PILOTO  N MUNDO  C CAMARA  E PUNTOS  V VIDEO  M MUSICA");
    hud_fin();
}

int main(void) {
    grafico_esperar();
    iniciar_gpu();
    rng = 0x50A41093u ^ leer_csr(mcycle);
    if (rng == 0u) rng = 0x19850913u;
    cuadro = 0u; modo_auto = 1u; titulo = 1u; cam3d_modo = 0u; esc_st = 0u;
    man_t = 0u; man_salta = 0u; man_sostiene = 0u; man_fuego = 0u; ia_prueba = 0u;
    modo_vid = 255u; pag_act = IMG_VER;
    aplicar_video_y_escala(1u, 0u);
    nuevo_juego();

    for (;;) {
        leer_uart();
        u32 t0 = leer_csr(mcycle);

        // Lo que brilla: los premios, la estrella, la lava y la ropa de Mario
        u32 pul = (cuadro & 16u) ? (31u - (cuadro & 31u)) : (cuadro & 15u);
        poner_mat_pal(M_PREG, mezcla(0xF09020u, 0xFFD850u, pul << 4));
        static const u32 ARCO[4] = { 0xFFE840u, 0x40F8FFu, 0xFF50C0u, 0x60FF60u };
        static const u32 LAVA_C[3] = { 0xFFE848u, 0xFF5818u, 0xB81C08u };
        u32 arco = ARCO[(cuadro >> 2) & 3u];
        poner_mat_pal(M_ARCO, arco);
        poner_mat_pal(M_ROPA, J.star_t ? arco : (J.pl_estado == 2u) ? 0xF8F8FFu : 0xEC2418u);
        poner_mat_pal(M_OVER, J.star_t ? ARCO[((cuadro >> 2) + 2u) & 3u] : (J.pl_estado == 2u) ? 0xEC2418u : 0x2850E8u);
        for (u32 k = 0u; k < 3u; k++) GRAFICO_PALETA[PK(M_LAVA, k + 1u)] = LAVA_C[((cuadro >> 3) + k) % 3u];

        for (u32 s = modo_vid ? 1u : 2u; s; s--) {
            if (modo_auto) piloto(); else manual();
            oir();
        }

        tri_frame = 0u;
        u32 tg = leer_csr(mcycle);
        dibujar_escena();
        u32 t1 = leer_csr(mcycle);
        gpu_esperar();
        u32 t2 = leer_csr(mcycle);
        if ((cuadro & 7u) == 0u) estado_maquina(t1 - t0, t2 - tg);

        DISPLAY = bcd(J.puntos > 999999u ? 999999u : J.puntos);
        LEDS = (J.star_t || J.estado_j == J_BANDERA || J.estado_j == J_CASTILLO || J.estado_j == J_FIN)
            ? ((cuadro & 4u) ? 15u : 0u) : ((J.vidas >= 4u) ? 15u : (1u << J.vidas) - 1u);

        if (modo_auto) ia_pensar(t_ultimo_cuadro + (modo_vid ? FRECUENCIA / 60u : FRECUENCIA / 30u) - FRECUENCIA / 3000u);
        grafico_ver(pag_act, (u32)escala_act);
        u32 ahora = leer_csr(mcycle);
        c_cuadro_real = ahora - t_ultimo_cuadro;
        t_ultimo_cuadro = ahora;
        pag_act ^= 1u;
        cuadro++;
    }
}
