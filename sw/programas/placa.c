// placa: el programa que trae el circuito. Dice MISIRI en el monitor y muestra el texto que le llega por la
// UART o por el USB; si es C o ensamblador, lo ejecuta y dice el resultado. No termina nunca.
// - El C lo interpreta: enteros, float, apuntadores, arreglos de una dimensión, funciones, if, while, do,
//   for, #define con un valor, printf y, de misiri.h, los nombres de la tabla api. No tiene struct, switch,
//   goto ni 64 bits. main se ejecuta al terminar de escribirla.
// - Del ensamblador ejecuta la instrucción de verdad, con registros que se quedan de un renglón al otro, y
//   dice cuántos ciclos tardó. Los saltos van a etiquetas del mismo bloque: el que llega sin pausas.
// - Cada renglón se parte en fichas y se recorre dos veces: la primera solo revisa, y si no es C ni
//   ensamblador, es texto y ahí queda. ESC o Ctrl+C detienen lo que esté corriendo.
// - Con el cable de red en el módem: red pide una dirección, ping llama a otra máquina y web trae el texto de
//   una página. Desde que hay dirección, mientras espera un renglón contesta a quien le haga ping.
// - El display muestra lo que contestó la flash de J10 al identificarse (EF4018, una W25Q128; FFFFFF si no
//   hay), y los LEDs cuentan hasta que se ejecuta algo: desde ahí son de quien escribe. Lo dice help.
#include "misiri.h"
#include <stdbool.h>

enum { FICHAS = 3000, NOMBRES = 500, SIMBOLOS = 400, MEMORIA = 44 << 10, COLA = 16 << 10, RENGLON = 1000 };
enum { NADA, S8, U8, S16, U16, S32, U32, REAL, APUNTADOR };            // Tipos; un apuntador suma 8 por cada *
enum { FIN_ = 0, NUMERO, SIN_SIGNO, FLOTANTE, TEXTO, NOMBRE, DEFINE, Y_Y, O_O, MAS_MAS, MENOS_MENOS, IZQ, DER,
       SI, SINO, MIENTRAS, HAZ, PARA, ROMPE, CONTINUA, REGRESA, TAMANO, RESERVADAS, IGUAL = 0x80 };   // Fichas; las demás, su letra. IGUAL: seguida de =
enum { VARIABLE, ARREGLO, CONSTANTE, FUNCION, API };

typedef struct { u32 v; u8 t; u16 renglon; } ficha;
typedef struct { u32 v; u8 t, l; } valor;                              // l: v es la dirección donde está
typedef struct { u32 valor; u16 nombre, tapa; u8 clase, tipo; u16 n; } simbolo;   // tapa: el que se veía antes con ese nombre

// Los arreglos grandes, antes que lo demás: así GCC deja lo chico junto, donde leerlo es una instrucción y no dos
static ficha f[FICHAS];
static simbolo simb[SIMBOLOS];                                         // El 0 no se usa: es "no hay"
static const char *nombre[NOMBRES];
static u16 visible[NOMBRES];                                           // El símbolo que hoy tiene ese nombre
static u8 cual[NOMBRES];                                               // En ensamblador: 0 a 31, un registro; 32 + k, la instrucción k
static u8 memoria[MEMORIA] __attribute__((aligned(4)));                // Nombres, textos y variables
static volatile u8 cola[COLA];                                         // Lo que llegó y no se ha leído

static u32 p, base, fin_f;                                             // La ficha que se lee, y las de esta entrada: [base, fin_f)
static u32 simbolos = 1, globales, nombres, usada;
static u32 x[32];                                                      // Los registros del ensamblador

static const char *volatile mal;                                       // Lo que falló; 0: nada
static u32 donde;
static bool corre, revisado, muestra, guarda, hay_funcion, hay_main;   // corre: 0, solo recorre
static u32 salto;                                                      // ROMPE, CONTINUA o REGRESA, mientras se sale
static valor retorno, ultimo;
static volatile bool alto;
static volatile u32 pone, saca, corta, causa, dato;                    // De la cola. corta: lo que llegó hasta el ESC, que se tira

static void falla(const char *que) { if (!mal) { mal = que; donde = p; } }

// ---------------------------------------------------------------- Lo que llega y lo que falla
// El temporizador saca lo que llega antes de que se llene la cola de 16 del circuito. Una instrucción que
// falla se salta, y quien la pidió ve mal. Una flecha es ESC [ A: solo detiene un ESC sin nada detrás
__attribute__((interrupt, aligned(4))) static void atender(void) {
    static u32 esc;                                                    // Avisos desde el ESC
    u32 c = leer_csr(mcause);
    if (c >> 31) {
        if (esc && ++esc > 20) { esc = 0; alto = 1; corta = pone; }    // 2 ms
        while ((UART_ESTADO & 2) && pone - saca < COLA) {
            u8 b = UART_DATO;
            cola[pone++ % COLA] = b;
            if (b == 3 || (esc && b != '[')) { alto = 1; corta = pone; }
            esc = b == 27;
        }
    } else {
        if (!mal) { mal = ""; donde = p; causa = c; dato = leer_csr(mtval); }
        escribir_csr(mepc, leer_csr(mepc) + 4);
    }
}

// La letra que sigue, o 0. La pantalla solo tiene ASCII: las letras con acento, en UTF-8 o Latin-1, quedan sin
// él. Una flecha son tres bytes, ESC [ A, y se ignora
static u32 en_ascii(u32 c, u8 *antes) {
    u32 a = *antes;
    *antes = 0;
    if (c == 27 || c == 0xC2 || c == 0xC3 || (a == 27 && c == '[')) { *antes = c; return 0; }
    if (a == '[') { if (c < 'A') *antes = a; return 0; }
    if (a == 0xC3 && c >= 0x80 && c < 0xC0) c += 0x40;
    if (c >= 0xC0) return "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy"[c - 0xC0];
    return c < 0x80 ? c : c == 0xA1 ? '!' : c == 0xBF ? '?' : ' ';
}
static u32 recibe(void) {
    static u8 antes;
    u32 c = 0;
    while (!c && saca != pone) c = en_ascii(cola[saca++ % COLA], &antes);
    return c;
}
static bool viene(void) {                                              // ¿Llega algo más sin pausa? Lo que se pega junto va junto
    u32 t = leer_csr(mcycle);
    while (saca == pone) if (leer_csr(mcycle) - t > FRECUENCIA / 32) return 0;
    return 1;
}
static u32 leer_tecla(void) {                                          // leer_car, para el programa que se escribe
    while (saca == pone) if (alto) { falla("detenido"); return 0; }
    return cola[saca++ % COLA];
}
static u32 ciclos(void) { return leer_csr(mcycle); }
static void termina(void) { falla("fin"); }                             // El de misiri.h detendría también a este
static float raiz(float a) { return __builtin_sqrtf(a); }

// ---------------------------------------------------------------- Escribir
static float real(u32 v) { union { u32 u; float f; } a = { v }; return a.f; }
static u32 bits(float v) { union { float f; u32 u; } a = { v }; return a.u; }
static void letra(char c) { if (c == '\n') imprimir_car('\r'); imprimir_car(c); }
static void texto(const char *s) { while (*s) letra(*s++); }
static void escribir(const char *s) { while (*s && !mal && !alto) letra(*s++); }     // imprimir: el apuntador puede ser malo
static void renglon_nuevo(void) { if (PANTALLA_CURSOR & 0xFF) letra('\n'); }        // Lo que imprimió el programa pudo quedar a la mitad

static void entero(u32 n, u32 en, s32 ancho, char relleno, bool negativo) {
    char c[33]; s32 k = 0;
    do { c[k++] = "0123456789abcdef"[n % en]; n /= en; } while (n);
    if (negativo && relleno == '0') { letra('-'); ancho--; }
    if (negativo && relleno == ' ') c[k++] = '-';
    while (ancho-- > k) letra(relleno);
    while (k) letra(c[--k]);
}
static void con_signo(s32 n, s32 ancho, char relleno) { entero(n < 0 ? -(u32)n : (u32)n, 10, ancho, relleno, n < 0); }
static void flotante(float v, s32 decimales) {                         // -1: los que hagan falta, hasta seis
    char c[8]; s32 e = 0, n = decimales < 0 ? 6 : decimales > 7 ? 7 : decimales, k;
    if (v != v) { texto("nan"); return; }
    if (bits(v) >> 31) { letra('-'); v = -v; }
    if (bits(v) == 0x7F800000) { texto("inf"); return; }
    if (v >= 4e9f) while (v >= 10) { v /= 10; e++; }                   // Muy grande o muy chico: con exponente
    if (v > 0 && v < 1e-4f) while (v < 1) { v *= 10; e--; }
    float medio = 0.5f;
    for (k = 0; k < n; k++) medio /= 10;
    v += medio;
    u32 u = (u32)v;
    v -= (float)u;
    entero(u, 10, 0, ' ', 0);
    for (k = 0; k < n; k++) { v *= 10; u = (u32)v; c[k] = '0' + (u > 9 ? 9 : u); v -= (float)u; }
    if (decimales < 0) while (k > 1 && c[k - 1] == '0') k--;
    if (k) letra('.');
    for (s32 i = 0; i < k; i++) letra(c[i]);
    if (e) { letra('e'); con_signo(e, 0, ' '); }
}

// ---------------------------------------------------------------- Las instrucciones
// Cada una es una función de 8 bytes: toma sus operandos de a0, a1 y a2 y deja el resultado en a0; un salto, si
// salta. La forma, una letra, dice qué operandos se escriben; G, W y F dan un float
asm (".macro fila forma, nombre\n"
     "    .pushsection .rodata.nombres, \"a\"\n    .asciz \"\\nombre\"\n    .popsection\n"
     "    .pushsection .rodata.formas, \"a\"\n    .ascii \"\\forma\"\n    .popsection\n"
     "    .balign 8\n    .endm\n"
     "    .macro op forma, nombre, que:vararg\n"
     "    fila \\forma, \\nombre\n    \\que\n    ret\n    .endm\n"
     "    .macro salto forma, nombre, que:vararg\n"
     "    fila \\forma, \\nombre\n    \\nombre \\que, si\n    j no\n    .endm\n"
     "    .pushsection .rodata.nombres, \"a\"\ninstr:\n    .popsection\n"
     "    .pushsection .rodata.formas, \"a\"\nformas:\n    .popsection\n"
     "    .pushsection .text.tabla, \"ax\"\n    .balign 8\n"
     "no: li a0, 0\nvacia: ret\nsi: li a0, 1\n    ret\ncodigos:\n"
     "    .irp n, add,sub,sll,slt,sltu,xor,srl,sra,or,and,mul,mulh,mulhsu,mulhu,div,divu,rem,remu,feq.s,flt.s,fle.s\n"
     "    op R, \\n, \\n a0, a0, a1\n    .endr\n"
     "    .irp n, fadd.s,fsub.s,fmul.s,fdiv.s,fmin.s,fmax.s,fsgnj.s,fsgnjn.s,fsgnjx.s\n"
     "    op G, \\n, \\n a0, a0, a1\n    .endr\n"
     "    .irp n, add,sll,slt,xor,srl,sra,or,and\n    op I, \\n\\()i, \\n a0, a0, a1\n    .endr\n"
     "    op I, sltiu, sltu a0, a0, a1\n"
     "    .irp n, mv,not,neg,seqz,snez,sltz,sgtz,fcvt.w.s,fcvt.wu.s,fclass.s\n    op U, \\n, \\n a0, a0\n    .endr\n"
     "    .irp n, fsqrt.s,fcvt.s.w,fcvt.s.wu,fabs.s,fneg.s\n    op W, \\n, \\n a0, a0\n    .endr\n"
     "    .irp n, fmadd.s,fmsub.s,fnmadd.s,fnmsub.s\n    op F, \\n, \\n a0, a0, a1, a2\n    .endr\n"
     "    .irp n, lb,lh,lw,lbu,lhu\n    op L, \\n, \\n a0, 0(a0)\n    .endr\n"
     "    .irp n, sb,sh,sw\n    op S, \\n, \\n a1, 0(a0)\n    .endr\n"
     "    .irp n, beq,bne,blt,bge,bltu,bgeu,bgt,ble,bgtu,bleu\n    salto B, \\n, a0, a1\n    .endr\n"
     "    .irp n, beqz,bnez,blez,bgez,bltz,bgtz\n    salto Z, \\n, a0\n    .endr\n"
     "    .irp n, nop,fence,ecall,ebreak,wfi\n    op N, \\n, \\n\n    .endr\n"
     "    .irp n, mcycle,minstret,mstatus,mie,mip,mtvec,mepc,mcause,mtval,misa,fflags,frm,fcsr\n    op X, \\n, csrr a0, \\n\n    .endr\n"
     "    op i, li\n    op u, lui\n    op a, la\n    op c, csrr\n    op j, j\n    op J, jal\n    op J, call\n    op r, ret\n    op q, jr\n"
     "    .popsection\n"
     "    .pushsection .rodata.nombres, \"a\"\n    .byte 0\n    .popsection\n");
extern const char instr[], formas[];                                   // Los nombres, uno tras otro, y al final uno vacío
extern const u64 codigos[];
extern const u32 vacia[];
static u32 tardo, de_mas;                                              // Ciclos de la última, y los de llamarla

static u32 llama(const void *codigo, u32 a, u32 b, u32 c) {
    register u32 r0 asm("a0") = a, r1 asm("a1") = b, r2 asm("a2") = c;
    u32 t0, t1;
    quitar_csr(mstatus, 8);                                            // Un aviso a la mitad sumaría sus ciclos
    asm volatile ("csrr %1, mcycle\n    jalr %3\n    csrr %2, mcycle"
                  : "+r"(r0), "=&r"(t0), "=&r"(t1) : "r"(codigo), "r"(r1), "r"(r2) : "ra", "memory");
    poner_csr(mstatus, 8);
    tardo = t1 - t0 - de_mas;
    return r0;
}

// ---------------------------------------------------------------- Las fichas
static bool igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static u32 cifra(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 99; }
static bool de_nombre(char c) { return c == '_' || (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z'); }

static u8 que_es(const char *s) {
    static const char abi[32][5] = { "zero", "ra", "sp", "gp", "tp", "t0", "t1", "t2", "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5",
        "a6", "a7", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6" };
    for (u32 k = 0; k < 32; k++) if (igual(abi[k], s)) return k;
    if (igual(s, "fp")) return 8;
    if (s[0] == 'x' && cifra(s[1]) < 10) {
        u32 n = cifra(s[1]);
        if (!s[2]) return n;
        if (n && !s[3] && 10 * n + cifra(s[2]) < 32) return 10 * n + cifra(s[2]);
    }
    u32 k = 32;
    for (const char *n = instr; *n; k++) { if (igual(n, s)) return k; while (*n++) {} }
    return 255;
}
static u32 nombrar(const char *s) {                                    // El número de un nombre
    for (u32 k = 0; k < nombres; k++) if (igual(nombre[k], s)) return k;
    if (nombres == NOMBRES) { falla("ya no caben mas nombres: RESET empieza de nuevo"); return 0; }
    nombre[nombres] = s; visible[nombres] = 0; cual[nombres] = que_es(s);
    return nombres++;
}
static void sin_memoria(void) { falla("no cabe en la memoria: RESET empieza de nuevo"); }
static void guardar_letra(char c) { if (usada < MEMORIA) memoria[usada++] = c; else sin_memoria(); }

static char escape(const char **s) {                                   // Una letra entre comillas
    char c = *(*s)++;
    if (c != '\\') return c;
    c = *(*s)++;
    return c == 'n' ? '\n' : c == 'r' ? '\r' : c == 't' ? '\t' : c == 'f' ? '\f' : c == 'b' ? '\b' : c == '0' ? 0 : c;
}
static const char *numero(const char *s, ficha *k) {
    u32 v = 0, en = 10, d;
    k->t = NUMERO;
    if (s[0] == '0' && (s[1] | 32) == 'x') { en = 16; s += 2; }
    else if (s[0] == '0' && (s[1] | 32) == 'b' && cifra(s[2]) < 2) { en = 2; s += 2; }
    float r = 0;
    for (; (d = cifra(*s)) < en; s++) { v = v * en + d; r = r * 10 + (float)d; }
    if (en == 10 && (*s == '.' || ((*s | 32) == 'e' && (cifra(s[1]) < 10 || s[1] == '-' || s[1] == '+')))) {
        s32 e = 0, n = 0;
        if (*s == '.') for (s++; (d = cifra(*s)) < 10; s++) { r = r * 10 + (float)d; e--; }
        if ((*s | 32) == 'e') {
            bool menos = *++s == '-';
            if (*s == '-' || *s == '+') s++;
            for (; (d = cifra(*s)) < 10; s++) if (n < 100) n = n * 10 + d;
            e += menos ? -n : n;
        }
        for (; e < 0; e++) r /= 10;
        for (; e > 0; e--) r *= 10;
        if ((*s | 32) == 'f') s++;
        k->t = FLOTANTE; v = bits(r);
    } else {
        if (en != 10 && v >> 31) k->t = SIN_SIGNO;
        for (; (*s | 32) == 'u' || (*s | 32) == 'l'; s++) if ((*s | 32) == 'u') k->t = SIN_SIGNO;
    }
    k->v = v;
    return s;
}

static u32 renglones, abiertas, abre[24];                              // De esta entrada: las { sin cerrar
static bool en_comentario;

// Agrega un renglón a las fichas de esta entrada. false: tiene algo que no es de C ni de ensamblador
static bool partir(const char *s) {
    renglones++;
    for (;;) {
        if (en_comentario) {
            while (*s && !(s[0] == '*' && s[1] == '/')) s++;
            if (!*s) break;
            s += 2; en_comentario = 0;
        }
        while (*s == ' ' || *s == '\t') s++;
        if (!*s || (s[0] == '/' && s[1] == '/')) break;
        if (s[0] == '/' && s[1] == '*') { s += 2; en_comentario = 1; continue; }
        if (fin_f >= FICHAS - 3) { falla("ya no caben mas programas: RESET empieza de nuevo"); return 0; }
        ficha *k = &f[fin_f];
        k->renglon = renglones; k->v = 0;
        char c = *s, d = s[1];
        if (c == '#') {                                                // #include y los comentarios de ensamblador se saltan
            for (u32 i = 0; i < 7; i++) if (s[i] != "#define"[i]) goto fin;
            s += 7; k->t = DEFINE;
        } else if (cifra(c) < 10 || (c == '.' && cifra(d) < 10)) {
            s = numero(s, k);
        } else if (de_nombre(c) || (c == '.' && de_nombre(d))) {       // Con puntos: fadd.s, .text
            u32 antes = usada, n = nombres;
            do guardar_letra(*s++); while (de_nombre(*s) || *s == '.');
            guardar_letra(0);
            if (mal) return 0;
            k->v = nombrar((char *)memoria + antes);
            if (nombres == n) usada = antes;                           // Ya estaba
            k->t = k->v < RESERVADAS - SI ? SI + k->v : NOMBRE;
        } else if (c == '"') {
            k->t = TEXTO; k->v = (u32)memoria + usada;
            for (s++; *s && *s != '"'; ) guardar_letra(escape(&s));
            if (!*s++) return 0;
            guardar_letra(0);
            if (mal) return 0;
        } else if (c == '\'') {
            s++; k->t = NUMERO; k->v = (u8)escape(&s);
            if (*s++ != '\'') return 0;
        } else {
            bool doble = c == d;
            k->t = c; s++;
            if (doble && c == '&') k->t = Y_Y;
            else if (doble && c == '|') k->t = O_O;
            else if (doble && c == '+') k->t = MAS_MAS;
            else if (doble && c == '-') k->t = MENOS_MENOS;
            else if (doble && c == '<') k->t = IZQ;
            else if (doble && c == '>') k->t = DER;
            else doble = 0;
            if (doble) s++;
            else {
                bool es = 0;
                for (const char *o = "+-*/%&|^=!<>~?:;,(){}[]"; *o; o++) es |= *o == c;
                if (!es) return 0;
            }
            bool puede = k->t == IZQ || k->t == DER;                   // Los que llevan =
            for (const char *o = "+-*/%&|^=!<>"; *o; o++) puede |= (u8)*o == k->t;
            if (puede && *s == '=') { k->t |= IGUAL; s++; }
            if (c == '{') { if (abiertas < 24) abre[abiertas] = fin_f; else { falla("demasiadas {"); return 0; } abiertas++; }
            if (c == '}' && abiertas) f[abre[--abiertas]].v = fin_f;   // Para saltarse un bloque sin recorrerlo
        }
        fin_f++;
    }
fin:
    f[fin_f].t = FIN_; f[fin_f].renglon = renglones;
    return 1;
}
#define T f[p].t
#define V f[p].v

static bool si_es(u32 t) { if (T != t) return 0; p++; return 1; }
static void pide(u32 t) {
    static char que[] = "falta ;";
    if (mal || si_es(t)) return;
    que[6] = t; falla(que);
}
static void cabe(void) {                                               // La pila no debe llegar a las variables
    extern const u32 _bss_fin[];
    if ((u32)__builtin_frame_address(0) < (u32)_bss_fin + 1500) falla("demasiado profundo");
}

// ---------------------------------------------------------------- C: los valores
static u32 ancho(u32 t) { return t >= APUNTADOR ? 4 : "\1\1\1\2\2\4\4\4"[t]; }
static u32 cargar(u32 d, u32 t) {
    switch (t) {
    case S8:  return *(volatile s8 *)d;
    case NADA: case U8: return *(volatile u8 *)d;
    case S16: return *(volatile s16 *)d;
    case U16: return *(volatile u16 *)d;
    default:  return *(volatile u32 *)d;
    }
}
static void guardar(u32 d, u32 t, u32 v) {
    if (ancho(t) == 1) *(volatile u8 *)d = v;
    else if (ancho(t) == 2) *(volatile u16 *)d = v;
    else *(volatile u32 *)d = v;
    guarda |= t >= APUNTADOR;                                          // Puede apuntar a un texto de esta entrada
}
static valor lee(valor a) {
    if (a.l) { a.v = corre ? cargar(a.v, a.t) : 0; a.l = 0; }
    return a;
}
static float como_real(valor a) { return a.t == REAL ? real(a.v) : a.t >= U32 ? (float)a.v : (float)(s32)a.v; }
static valor convertir(valor a, u32 t) {
    a = lee(a);
    if (t == REAL) a.v = bits(como_real(a));
    else if (a.t == REAL) a.v = t >= U32 ? (u32)real(a.v) : (u32)(s32)real(a.v);
    if (t == S8) a.v = (s8)a.v; else if (t == U8) a.v = (u8)a.v; else if (t == S16) a.v = (s16)a.v; else if (t == U16) a.v = (u16)a.v;
    a.t = t;
    return a;
}
static bool cierto(valor a) { a = lee(a); return a.t == REAL ? real(a.v) != 0 : a.v != 0; }

static valor operar(u32 op, valor a, valor b) {
    u32 u = a.v, w = b.v, r = 0;
    if (a.t == REAL || b.t == REAL) {
        float g = como_real(a), h = como_real(b), q = 0;
        switch (op) {
        case '+': q = g + h; break;            case '-': q = g - h; break;
        case '*': q = g * h; break;            case '/': q = g / h; break;
        case '<': return (valor){ g < h, S32, 0 };          case '>': return (valor){ g > h, S32, 0 };
        case '<' | IGUAL: return (valor){ g <= h, S32, 0 }; case '>' | IGUAL: return (valor){ g >= h, S32, 0 };
        case '=' | IGUAL: return (valor){ g == h, S32, 0 }; case '!' | IGUAL: return (valor){ g != h, S32, 0 };
        default: falla("esa operacion es de enteros");
        }
        return (valor){ bits(q), REAL, 0 };
    }
    bool ap = a.t >= APUNTADOR, bp = b.t >= APUNTADOR, s = a.t < U32 && b.t < U32;
    u32 t = s ? S32 : U32;
    if (op == '-' && ap && bp) return (valor){ (s32)(u - w) / (s32)ancho(a.t - 8), S32, 0 };
    if (op == '+' || op == '-') {                                      // Un apuntador avanza de elemento en elemento
        if (ap) { w *= ancho(a.t - 8); t = a.t; } else if (bp) { u *= ancho(b.t - 8); t = b.t; }
    }
    switch (op) {
    case '+': r = u + w; break;                case '-': r = u - w; break;
    case '*': r = u * w; break;
    case '/': r = s ? (u32)((s32)u / (s32)w) : u / w; break;           // Entre cero: lo que conteste el núcleo
    case '%': r = s ? (u32)((s32)u % (s32)w) : u % w; break;
    case '&': r = u & w; break;                case '|': r = u | w; break;       case '^': r = u ^ w; break;
    case IZQ: r = u << (w & 31); t = a.t < U32 ? S32 : U32; break;
    case DER: t = a.t < U32 ? S32 : U32; r = t == S32 ? (u32)((s32)u >> (w & 31)) : u >> (w & 31); break;
    default:
        t = S32;
        switch (op) {
        case '<': r = s ? (s32)u < (s32)w : u < w; break;              case '>': r = s ? (s32)u > (s32)w : u > w; break;
        case '<' | IGUAL: r = s ? (s32)u <= (s32)w : u <= w; break;    case '>' | IGUAL: r = s ? (s32)u >= (s32)w : u >= w; break;
        case '=' | IGUAL: r = u == w; break;                           case '!' | IGUAL: r = u != w; break;
        }
    }
    return (valor){ r, t, 0 };
}

// ---------------------------------------------------------------- C: los nombres
// Los tipos, en el orden en que empezar los nombra. 64: unsigned; 65: signed; 66: no cambia nada
static const char palabras[] = "if else while do for break continue return sizeof "
    "void char short int long unsigned signed float double const volatile static s8 u8 s16 u16 s32 u32 "
    "int8_t uint8_t int16_t uint16_t int32_t uint32_t main ";
static const u8 tipos[] = { NADA, U8, S16, S32, 66, 64, 65, REAL, REAL, 66, 66, 66, S8, U8, S16, U16, S32, U32, S8, U8, S16, U16, S32, U32 };
enum { TIPO0 = RESERVADAS - SI, MAIN = TIPO0 + sizeof tipos };

static u32 lugar(u32 i, u32 a, u32 b) { return GPU_LUGAR(i, a, b); }
static u32 transparente(u32 c) { return GPU_TRANSPARENTE(c); }
static u32 escala(u32 n) { return GPU_ESCALA(n); }
static void ver(u32 i, u32 n) { grafico_ver(i & 31, n); }                // Una imagen que no existe se esperaría para siempre
static void formato(const valor *a, u32 n);
static const struct { const char *nombre; u32 valor; u8 clase, tipo, n; } api[] = {     // n: cuántos valores pide
    { "printf", (u32)formato, API, NADA, 0 },
    { "imprimir", (u32)escribir, API, NADA, 1 },         { "imprimir_num", (u32)imprimir_num, API, NADA, 1 },
    { "imprimir_hex", (u32)imprimir_hex, API, NADA, 1 }, { "imprimir_car", (u32)letra, API, NADA, 1 },
    { "leer_car", (u32)leer_tecla, API, U8, 0 },         { "bcd", (u32)bcd, API, U32, 1 },
    { "raiz", (u32)raiz, API, REAL, 1 },                 { "ciclos", (u32)ciclos, API, U32, 0 },
    { "fin", (u32)termina, API, NADA, 1 },
    { "gpu_llenar", (u32)gpu_llenar, API, NADA, 4 },     { "gpu_copiar", (u32)gpu_copiar, API, NADA, 5 },
    { "gpu_esperar", (u32)gpu_esperar, API, NADA, 0 },   { "GPU_LUGAR", (u32)lugar, API, U32, 3 },
    { "GPU_TRANSPARENTE", (u32)transparente, API, U32, 1 }, { "GPU_ESCALA", (u32)escala, API, U32, 1 },
    { "GPU_ESPEJO_X", GPU_ESPEJO_X, CONSTANTE, S32, 0 }, { "GPU_ESPEJO_Y", GPU_ESPEJO_Y, CONSTANTE, S32, 0 },
    { "FRECUENCIA", FRECUENCIA, CONSTANTE, S32, 0 },
    { "grafico_ver", (u32)ver, API, NADA, 2 },   { "video_modo", (u32)video_modo, API, NADA, 1 },
    { "pantalla_formato", (u32)pantalla_formato, API, NADA, 4 }, { "pantalla_lugar", (u32)pantalla_lugar, API, NADA, 2 },
    { "pantalla_cursor", (u32)pantalla_cursor, API, NADA, 2 },
    { "LEDS", (u32)&LEDS, VARIABLE, U32, 0 },            { "DISPLAY", (u32)&DISPLAY, VARIABLE, U32, 0 },
    { "GRAFICO_PALETA", (u32)GRAFICO_PALETA, ARREGLO, U32, 0 },
};

static bool nuevo(u32 quien, u32 clase, u32 tipo, u32 v) {
    if (simbolos == SIMBOLOS) { falla("demasiadas variables"); return 0; }
    simb[simbolos] = (simbolo){ v, quien, visible[quien], clase, tipo, 0 };
    visible[quien] = simbolos++;
    return 1;
}
static void cerrar(u32 marca, u32 libre) {                             // Olvida lo que se declaró desde ahí
    while (simbolos > marca) { simbolos--; visible[simb[simbolos].nombre] = simb[simbolos].tapa; }
    usada = libre;
}
static u32 reservar(u32 n) {
    usada = (usada + 3) & ~3u;
    if (n > MEMORIA - usada) { sin_memoria(); return 0; }
    u32 d = (u32)memoria + usada;
    for (u32 k = 0; k < n; k++) memoria[usada++] = 0;
    return d;
}
static bool es_tipo(void) { return T == NOMBRE && V >= TIPO0 && V < MAIN; }
static u32 tipo_base(void) {
    u32 t = S32, signo = 0;
    for (; es_tipo(); p++) { u32 k = tipos[V - TIPO0]; if (k < 64) t = k; else if (k < 66) signo = k; }
    if (signo == 64) t = t == U8 ? U8 : t == S16 ? U16 : U32;
    if (signo == 65 && t == U8) t = S8;
    return t;
}

// ---------------------------------------------------------------- C: las expresiones
static valor expresion(void), asignacion(void);
static void sentencia(void);

static void formato(const valor *a, u32 n) {                           // printf
    if (!n || a[0].t < APUNTADOR) { falla("printf empieza con un texto"); return; }
    u32 k = 1;
    for (const char *s = (const char *)a[0].v; *s && !mal && !alto; s++) {
        if (*s != '%') { letra(*s); continue; }
        char relleno = *++s == '0' ? '0' : ' ';
        s32 largo = 0, decimales = 6;
        for (; cifra(*s) < 10; s++) largo = largo * 10 + cifra(*s);
        if (*s == '.') for (s++, decimales = 0; cifra(*s) < 10; s++) decimales = decimales * 10 + cifra(*s);
        while (*s == 'l') s++;
        if (*s == '%') { letra('%'); continue; }
        if (k == n) { falla("a printf le faltan valores"); return; }
        valor v = a[k++];
        switch (*s) {
        case 'd': case 'i': con_signo(convertir(v, S32).v, largo, relleno); break;
        case 'u': entero(convertir(v, U32).v, 10, largo, relleno, 0); break;
        case 'x': case 'X': case 'p': entero(convertir(v, U32).v, 16, largo, relleno, 0); break;
        case 'c': letra(convertir(v, S32).v); break;
        case 's': escribir((const char *)v.v); break;
        case 'f': case 'g': flotante(como_real(v), decimales); break;
        default: falla("printf solo tiene %d %u %x %c %s y %f"); return;
        }
    }
}

// Los parámetros de una función, desde su paréntesis. arg: 0 al definirla; al llamarla, sus n valores
static void parametros(const valor *arg, u32 n) {
    u32 k = 0;
    if (es_tipo() && !tipos[V - TIPO0] && f[p + 1].t == ')') p++;     // (void)
    while (T != ')' && !mal) {
        if (!es_tipo()) { falla("falta el tipo"); return; }
        u32 t = tipo_base(), quien = MAIN, d = 0;
        while (si_es('*')) t += 8;
        if (T == NOMBRE) { quien = V; p++; }
        if (si_es('[')) { if (T != ']') p++; pide(']'); t += 8; }
        if (arg && k < n && (d = reservar(4))) guardar(d, t, convertir(arg[k], t).v);
        nuevo(quien, VARIABLE, t, d);
        k++;
        if (T != ')') pide(',');
    }
    if (arg && k != n) falla("la funcion pide otra cantidad de valores");
    pide(')');
}

static valor llamar(u32 quien) {                                       // Desde lo que sigue al paréntesis
    const simbolo *s = &simb[visible[quien]];
    valor arg[8], r = { 0, s->tipo, 0 };
    u32 n = 0;
    while (T != ')' && !mal) {
        if (n == 8) { falla("caben ocho valores"); return r; }
        arg[n++] = lee(asignacion());
        if (T != ')') pide(',');
    }
    pide(')');
    if (!corre || mal) return r;
    if (s->clase == API) {
        if (s->valor == (u32)formato) { formato(arg, n); return r; }
        if (n != s->n) { falla("la funcion pide otra cantidad de valores"); return r; }
        if (s->valor == (u32)escribir && arg[0].t < APUNTADOR) { falla("imprimir pide un texto"); return r; }
        u32 a[5] = { 0 };
        for (u32 k = 0; k < n; k++) a[k] = convertir(arg[k], s->tipo == REAL ? REAL : arg[k].t == REAL ? S32 : arg[k].t).v;
        r.v = ((u32 (*)(u32, u32, u32, u32, u32))s->valor)(a[0], a[1], a[2], a[3], a[4]);
        if (ancho(s->tipo) == 1) r.v &= 255;
        return r;
    }
    if (!s->valor) { falla("esa funcion no tiene cuerpo"); return r; }
    // El cuerpo no ve las variables de quien la llama
    u32 vuelve = p, marca = simbolos, libre = usada, desde = globales;
    for (u32 k = marca; k-- > desde; ) visible[simb[k].nombre] = simb[k].tapa;
    p = s->valor;
    retorno = (valor){ 0, S32, 0 };
    parametros(arg, n);
    sentencia();
    if (s->tipo != NADA) r.v = convertir(retorno, s->tipo).v;
    salto = 0; corre = 1;
    cerrar(marca, libre);
    for (u32 k = desde; k < marca; k++) { simb[k].tapa = visible[simb[k].nombre]; visible[simb[k].nombre] = k; }
    p = vuelve;
    return r;
}

static valor unaria(void) {
    valor a = { 0, S32, 0 };
    const valor uno = { 1, S32, 0 };
    cabe();
    if (mal) return a;
    u32 t = T;
    a.v = V; p++;
    switch (t) {
    case NUMERO: break;
    case SIN_SIGNO: a.t = U32; break;
    case FLOTANTE: a.t = REAL; break;
    case TEXTO: a.t = U8 + APUNTADOR; break;
    case '-': a = lee(unaria()); return a.t == REAL ? (valor){ a.v ^ 1u << 31, REAL, 0 } : operar('-', (valor){ 0, S32, 0 }, a);
    case '+': return lee(unaria());
    case '!': return (valor){ !cierto(unaria()), S32, 0 };
    case '~': return operar('^', lee(unaria()), (valor){ -1u, S32, 0 });
    case '*':
        a = lee(unaria());
        if (a.t < APUNTADOR) falla("* pide un apuntador");
        a.t -= 8; a.l = 1;
        return a;
    case '&':
        a = unaria();
        if (!a.l) falla("& pide una variable");
        a.t += 8; a.l = 0;
        return a;
    case MAS_MAS: case MENOS_MENOS: {
        a = unaria();
        if (!a.l) falla("++ y -- piden una variable");
        valor b = convertir(operar(t == MAS_MAS ? '+' : '-', lee(a), uno), a.t);
        if (corre && !mal) guardar(a.v, a.t, b.v);
        return b;
    }
    case TAMANO: {
        bool par = si_es('('), antes = corre;
        const simbolo *s = T == NOMBRE ? &simb[visible[V]] : simb;
        if (es_tipo()) { u32 k = tipo_base(); while (si_es('*')) k += 8; a.v = ancho(k); }
        else if (s->clase == ARREGLO && f[p + 1].t != '[') { a.v = s->n; p++; }
        else { corre = 0; a = par ? expresion() : unaria(); corre = antes; a = (valor){ ancho(a.t), S32, 0 }; }
        if (par) pide(')');
        return a;
    }
    case '(':
        if (es_tipo()) {
            u32 k = tipo_base();
            while (si_es('*')) k += 8;
            pide(')');
            return convertir(unaria(), k);
        }
        a = expresion(); pide(')');
        break;
    case NOMBRE: {
        const simbolo *s = &simb[visible[a.v]];
        if (!visible[a.v]) { p--; falla("no conozco"); return a; }
        if (s->clase == FUNCION || s->clase == API) { pide('('); a = llamar(a.v); break; }
        a = (valor){ s->valor, s->tipo + (s->clase == ARREGLO ? 8 : 0), s->clase == VARIABLE };
        break;
    }
    default: p--; falla("falta un valor"); return a;
    }
    while (!mal) {
        if (si_es('[')) {
            a = operar('+', lee(a), lee(expresion())); pide(']');
            if (a.t < APUNTADOR) { falla("[ ] pide un arreglo"); break; }
            a.t -= 8; a.l = 1;
        } else if (T == MAS_MAS || T == MENOS_MENOS) {
            if (!a.l) falla("++ y -- piden una variable");
            valor b = lee(a), c = convertir(operar(T == MAS_MAS ? '+' : '-', b, uno), a.t);
            if (corre && !mal) guardar(a.v, a.t, c.v);
            p++; a = b;
        } else break;
    }
    return a;
}

static u32 nivel(u32 t) {
    switch (t) {
    case '*': case '/': case '%': return 10;
    case '+': case '-': return 9;
    case IZQ: case DER: return 8;
    case '<': case '>': case '<' | IGUAL: case '>' | IGUAL: return 7;
    case '=' | IGUAL: case '!' | IGUAL: return 6;
    case '&': return 5;
    case '^': return 4;
    case '|': return 3;
    case Y_Y: return 2;
    case O_O: return 1;
    default: return 0;
    }
}
static valor binaria(u32 menor) {
    valor a = unaria();
    for (u32 n, op; !mal && (n = nivel(op = T)) >= menor; ) {
        p++;
        if (op == Y_Y || op == O_O) {                                  // El segundo solo se calcula si hace falta
            bool antes = corre, c = cierto(a);
            corre = antes && c == (op == Y_Y);
            bool d = cierto(binaria(n + 1));
            corre = antes;
            a = (valor){ op == Y_Y ? c && d : c || d, S32, 0 };
        } else {
            a = lee(a);
            a = operar(op, a, lee(binaria(n + 1)));
        }
    }
    return a;
}
static valor asignacion(void) {
    valor a = binaria(1);
    u32 op = T;
    if (mal) return a;
    if (op == '?') {
        bool antes = corre, c = cierto(a);
        p++;
        corre = antes && c; valor b = lee(expresion()); pide(':');
        corre = antes && !c; a = lee(asignacion());
        corre = antes;
        if (b.t == REAL || a.t == REAL) { b = convertir(b, REAL); a = convertir(a, REAL); }
        return c ? b : a;
    }
    if (op != '=' && !(op & IGUAL)) return a;
    p++;
    if (!a.l) { falla("= pide una variable a la izquierda"); return a; }
    valor b = lee(asignacion());
    if (op != '=') b = operar(op & ~IGUAL, lee(a), b);
    b = convertir(b, a.t);
    if (corre && !mal) guardar(a.v, a.t, b.v);
    return b;
}
static valor expresion(void) {
    valor a = asignacion();
    while (!mal && si_es(',')) a = asignacion();
    return a;
}

// ---------------------------------------------------------------- C: las sentencias
static u32 cuantos(u32 k) {                                            // Los valores de un arreglo sin tamaño
    if (f[k].t == TEXTO) { u32 n = 1; for (const char *s = (const char *)f[k].v; *s; s++) n++; return n; }
    if (f[k].t != '{') return 0;
    u32 n = 0, hondo = 0;
    for (k++; f[k].t != FIN_ && (hondo || f[k].t != '}'); k++) {
        if (!n) n = 1;
        if (f[k].t == '(') hondo++;
        else if (f[k].t == ')') hondo--;
        else if (f[k].t == ',' && !hondo && f[k + 1].t != '}') n++;
    }
    return n;
}

static void funcion(u32 tipo, u32 quien) {
    u32 k = visible[quien];
    if (!k || simb[k].clase != FUNCION || (simb[k].valor && simb[k].valor < base)) { k = simbolos; if (!nuevo(quien, FUNCION, tipo, 0)) return; }
    u32 marca = simbolos, libre = usada, cuerpo = ++p;
    bool antes = corre;
    corre = 0;
    parametros(0, 0);
    if (!si_es(';')) {
        if (T == '{') sentencia(); else falla("falta {");
        simb[k].valor = cuerpo; hay_funcion = 1; hay_main |= quien == MAIN;
    }
    cerrar(marca, libre);
    corre = antes;
}

static void declarar(void) {
    u32 b = tipo_base();
    do {
        u32 t = b, n = 1, d = 0;
        while (si_es('*')) { t += 8; while (es_tipo()) p++; }
        if (T != NOMBRE || es_tipo()) { falla("falta un nombre"); return; }
        u32 quien = V;
        p++;
        if (T == '(') { funcion(t, quien); return; }
        if (t == NADA) falla("una variable no puede ser void");
        bool varios = si_es('[');
        if (varios) {
            if (T == ']') { p++; n = T == '=' ? cuantos(p + 1) : 0; if (!n) falla("falta el tamano"); }
            else { n = convertir(expresion(), U32).v; pide(']'); if (n > MEMORIA) n = MEMORIA; }
            if (T == '[') falla("los arreglos son de una dimension");
        }
        if (corre && !mal) d = reservar(n * ancho(t));
        if (mal || !nuevo(quien, varios ? ARREGLO : VARIABLE, t, d)) return;
        simb[simbolos - 1].n = n * ancho(t);
        if (si_es('=')) {
            if (!varios) { valor a = convertir(asignacion(), t); if (corre && !mal) guardar(d, t, a.v); }
            else if (T == TEXTO && ancho(t) == 1) {
                const char *s = (const char *)V;
                if (corre) for (u32 k = 0; k < n && s[k]; k++) guardar(d + k, t, s[k]);
                p++;
            } else {
                pide('{');
                for (u32 k = 0; T != '}' && !mal; k++) {
                    valor a = convertir(asignacion(), t);
                    if (corre && k >= n) falla("sobran valores");
                    if (corre && !mal) guardar(d + k * ancho(t), t, a.v);
                    if (T != '}') pide(',');
                }
                pide('}');
            }
        }
    } while (si_es(','));
    if (T != FIN_) pide(';');
}

static bool sigue(void) {                                              // Después de una vuelta: ¿falta otra?
    if (salto == CONTINUA) { salto = 0; corre = 1; }
    if (salto == ROMPE) { salto = 0; return 0; }
    if (alto) falla("detenido");
    return !salto && !mal;
}

static void sentencia(void) {
    cabe();
    if (mal) return;
    bool antes = corre, si, c;
    u32 t = T, marca = simbolos, libre = usada;
    if (t == '{') {
        if (!corre && revisado) { p = V + 1; return; }
        p++;
        while (T != '}' && !mal) { if (T == FIN_) falla("falta }"); else sentencia(); }
        p++;
        cerrar(marca, libre);
        return;
    }
    if (es_tipo()) { declarar(); return; }
    u32 inicio = ++p;
    switch (t) {
    case ';': return;
    case DEFINE: {
        u32 quien = V, r = f[p].renglon;
        valor a = { 1, S32, 0 };
        if (!si_es(NOMBRE)) { falla("falta un nombre"); return; }
        if (T != FIN_ && f[p].renglon == r) a = lee(asignacion());
        if (T != FIN_ && f[p].renglon == r) falla("#define solo con un valor");
        nuevo(quien, CONSTANTE, a.t, a.v);
        return;
    }
    case SI:
        pide('('); c = cierto(expresion()); pide(')');
        corre = antes && c; sentencia();
        corre = antes && !salto;
        if (si_es(SINO)) { corre = corre && !c; sentencia(); corre = antes && !salto; }
        return;
    case MIENTRAS:
        do {
            p = inicio;
            pide('('); c = cierto(expresion()); pide(')');
            si = corre = corre && c;
            sentencia();
        } while (si && sigue());
        corre = antes && !salto;
        return;
    case HAZ:
        do {
            p = inicio;
            si = corre;
            sentencia();
            si = si && sigue();
            corre = corre && si;
            if (!si_es(MIENTRAS)) falla("falta while");
            pide('('); c = cierto(expresion()); pide(')');
        } while (si && c && !mal);
        corre = antes && !salto;
        if (T != FIN_) pide(';');
        return;
    case PARA: {
        u32 paso = 0, cuerpo = 0, final;
        pide('(');
        if (es_tipo()) declarar(); else { if (T != ';') expresion(); pide(';'); }
        for (inicio = p;; ) {
            p = inicio;
            c = T == ';' || cierto(expresion());
            if (!cuerpo) {
                pide(';'); paso = p;
                corre = 0; if (T != ')') expresion(); pide(')');
                cuerpo = p;
            }
            p = cuerpo;
            si = corre = antes && c;
            sentencia();
            final = p;
            if (!si || !sigue()) break;
            p = paso; if (T != ')') expresion();
        }
        p = final;
        corre = antes && !salto;
        cerrar(marca, libre);
        return;
    }
    case REGRESA:
        if (T != ';' && T != FIN_) { valor a = lee(expresion()); if (corre) retorno = a; }
        // Sigue con lo mismo que break y continue
        __attribute__((fallthrough));
    case ROMPE: case CONTINUA:
        if (T != FIN_) pide(';');
        if (corre) { salto = t; corre = 0; }
        return;
    default: {
        p--;
        valor a = lee(expresion());
        if (T != FIN_) pide(';'); else if (corre) { ultimo = a; muestra = a.t != NADA; }   // Sin ;: se quiere ver
    }
    }
}

// ---------------------------------------------------------------- Ensamblador
static u32 reg(void) {
    if (T == NOMBRE && cual[V] < 32) return cual[f[p++].v];
    falla("falta un registro");
    return 0;
}
static u32 otro(void) { pide(','); return x[reg()]; }
static u32 inmediato(void) {                                           // Un número, con su signo, o el nombre de una constante
    bool menos = si_es('-');
    u32 v = V;
    if (T == NOMBRE && visible[V] && simb[visible[V]].clase == CONSTANTE) v = simb[visible[V]].valor;
    else if (T != NUMERO && T != SIN_SIGNO) falla("falta un numero");
    p++;
    return menos ? -v : v;
}
static u32 direccion(void) {                                           // 4(a0), o (a0)
    u32 v = T == '(' ? 0 : inmediato();
    pide('('); v += x[reg()]; pide(')');
    return v;
}
static u32 etiqueta(void) {                                            // La ficha a la que salta. 1b y 1f: la 1 de antes o la de después
    u32 t = T, v = V, aqui = p, k, va = 0;
    p++;
    bool atras = 0;
    if (t == NUMERO && T == NOMBRE && (igual(nombre[V], "b") || igual(nombre[V], "f"))) { atras = nombre[V][0] == 'b'; p++; }
    else if (t != NOMBRE || cual[v] < 32) { p = aqui; falla("falta una etiqueta"); return 0; }
    if (!corre) return 0;
    for (k = base; k < fin_f; k++)
        if (f[k].t == t && f[k].v == v && f[k + 1].t == ':' && (k == base || f[k].renglon != f[k - 1].renglon)) {
            if (t == NOMBRE || (atras && k < aqui) || (!atras && k > aqui)) va = k + 2;        // Después de sus :
            if (va && !atras) break;
        }
    if (!va) { p = aqui; falla("en este bloque no esta la etiqueta"); }
    return va;
}

// La instrucción de p, que queda en la que sigue. Con corre en 0 solo revisa cómo está escrita
static u32 instrucciones, escritos;                                    // escritos: un bit por cada registro que recibió algo
static char forma;
static void instruccion(void) {
    u32 renglon = f[p].renglon, d = 0, a = 0, b = 0, c = 0, va;
    if ((T == NOMBRE || T == NUMERO) && f[p + 1].t == ':') { p += 2; return; }           // Su etiqueta
    if (T == NOMBRE && nombre[V][0] == '.' && (nombre[V][1] == 't' || nombre[V][2] == 'l')) {     // .text, .globl, .align
        while (T != FIN_ && f[p].renglon == renglon) p++;
        return;
    }
    if (T != NOMBRE || cual[V] < 32 || cual[V] == 255) { falla("no conozco"); return; }
    u32 i = cual[V] - 32;
    p++;
    forma = formas[i];
    switch (forma) {
    case 'R': case 'G': d = reg(); a = otro(); b = otro(); break;
    case 'I': d = reg(); a = otro(); pide(','); b = inmediato(); break;
    case 'U': case 'W': d = reg(); a = otro(); break;
    case 'F': d = reg(); a = otro(); b = otro(); c = otro(); break;
    case 'L': d = reg(); pide(','); a = direccion(); break;
    case 'S': b = x[reg()]; pide(','); a = direccion(); break;
    case 'B': a = x[reg()]; b = otro(); pide(','); va = etiqueta(); if (corre && !mal && llama(&codigos[i], a, b, 0)) p = va; break;
    case 'Z': a = x[reg()]; pide(','); va = etiqueta(); if (corre && !mal && llama(&codigos[i], a, 0, 0)) p = va; break;
    case 'N': break;
    case 'i': d = reg(); pide(','); a = inmediato(); break;
    case 'u': d = reg(); pide(','); a = inmediato() << 12; break;
    case 'a':                                                          // La dirección de una variable de C
        d = reg(); pide(',');
        if (T == NOMBRE && visible[V] && simb[visible[V]].clase <= ARREGLO) a = simb[visible[V]].valor; else falla("no conozco");
        p++;
        break;
    case 'c':
        d = reg(); pide(',');
        if (T == NOMBRE && cual[V] < 255 && cual[V] >= 32 && formas[cual[V] - 32] == 'X') i = cual[V] - 32; else falla("no conozco");
        p++;
        break;
    case 'j': va = etiqueta(); if (corre && !mal) p = va; break;
    case 'J':
        d = 1;
        if (T == NOMBRE && cual[V] < 32) { d = reg(); pide(','); }
        va = etiqueta(); a = p; if (corre && !mal) p = va;
        break;
    case 'r': case 'q':
        va = x[forma == 'r' ? 1 : reg()];
        if (corre && !mal) { if (va && (va <= base || va > fin_f)) falla("no hay a donde regresar"); else p = va ? va : fin_f; }
        break;
    default: falla("no conozco");
    }
    bool salta = forma == 'B' || forma == 'Z' || forma == 'j' || forma == 'J' || forma == 'r' || forma == 'q';
    if (!mal && !salta) { while (T == ';') p++; if (T != FIN_ && f[p].renglon == renglon && f[p - 1].t != ';') falla("sobra algo en el renglon"); }
    if (!corre || mal) return;
    instrucciones++;
    if (forma == 'i' || forma == 'u' || forma == 'a' || forma == 'J') { x[d] = a; tardo = 0; }
    else if (!salta) { a = llama(&codigos[i], a, b, c); if (!mal && forma != 'S' && forma != 'N') x[d] = a; }
    else tardo = 0;                                                    // De un salto no se sabe: lleva lo de avisar si saltó
    x[0] = 0; escritos |= 1u << d;
}

// ---------------------------------------------------------------- Cada entrada
static char linea[RENGLON + 2];
static bool corrio;

static void leer(const char *aviso) {                                  // Un renglón, que se ve mientras llega; sin aviso, todavía no
    static u32 t, k = 1;
    u32 n = 0, c;
    if (aviso) texto(aviso);
    for (;;) {
        while (!(c = recibe())) {                                      // Mientras, la red, el cursor y los LEDs
            if (red_placa.direccion) red_atender();
            if (leer_csr(mcycle) - t < FRECUENCIA / 2) continue;
            t = leer_csr(mcycle); k++;
            if (!corrio) LEDS = k;
            pantalla_car(k & 1 ? '_' : ' '); pantalla_car('\b');
        }
        if (c == 3) { n = 0; if (aviso) texto(" ^C"); }
        if (c == 3 || c == '\r' || c == '\n') break;
        if (c == 8 || c == 127) { if (n) { n--; if (aviso) texto("\b \b"); } continue; }
        if (c == '\t') c = ' ';
        if (c >= ' ' && n < RENGLON) { linea[n++] = c; if (aviso) letra(c); }
    }
    linea[n] = 0;
    if (c == '\r' && viene() && cola[saca % COLA] == '\n') saca++;       // \r\n es un solo Enter
    if (aviso) { pantalla_car(' '); letra('\n'); }
}
static void repetir(const char *aviso) { texto(aviso); texto(linea); letra('\n'); }

static void decir_falla(void) {
    static const char *const causas[] = { "salto a una direccion mala", "no hay programa ahi", "instruccion que no existe", "ebreak", "lectura desalineada",
        "lectura donde no hay nada", "escritura desalineada", "escritura donde no se puede" };
    renglon_nuevo(); texto("  ! ");
    if (donde > fin_f) donde = fin_f;
    if (*mal) texto(mal); else { texto(causa < 8 ? causas[causa] : "ecall"); if (causa < 8) { texto(": 0x"); entero(dato, 16, 0, ' ', 0); } }
    if (f[donde].t == NOMBRE && igual(mal, "no conozco")) { letra(' '); texto(nombre[f[donde].v]); }
    if (renglones > 1) { texto(", en el renglon "); entero(f[donde].renglon, 10, 0, ' ', 0); }
    letra('\n');
}
static void mostrar(valor a) {
    if (a.t == REAL) flotante(real(a.v), -1);
    else if (a.t == U8 + APUNTADOR) { letra('"'); escribir((const char *)a.v); letra('"'); }
    else {
        if (a.t < U32) con_signo(a.v, 0, ' '); else entero(a.v, 10, 0, ' ', 0);
        if (a.v > 9) { texto(" (0x"); entero(a.v, 16, 0, ' ', 0); letra(')'); }
    }
}

// Las fichas de esta entrada, como ensamblador, desde la k. Con corre en 1, las ejecuta
static bool ensamblador(u32 k, bool hacer) {
    corre = hacer; instrucciones = escritos = 0;
    while (p = k, T != FIN_) {
        if (alto && hacer) falla("detenido"); else instruccion();
        if (mal) { if (hacer) donde = k; break; }                      // Ya leída completa: p va en la siguiente
        k = p;
    }
    if (!hacer) { bool bien = !mal; mal = 0; return bien; }
    corrio = 1;
    if (mal) { decir_falla(); return 0; }
    bool algo = 0;
    for (u32 i = 1; i < 32; i++) if (escritos >> i & 1) {
        static const char *const abi = "ra sp gp tp t0 t1 t2 s0 s1 a0 a1 a2 a3 a4 a5 a6 a7 s2 s3 s4 s5 s6 s7 s8 s9 s10s11t3 t4 t5 t6 ";
        const char *s = &abi[3 * (i - 1)];
        texto("  "); letra(s[0]); letra(s[1]); if (s[2] != ' ') letra(s[2]);
        texto(" = "); mostrar((valor){ x[i], S32, 0 });
        if (forma == 'G' || forma == 'W' || forma == 'F') { texto(", "); flotante(real(x[i]), -1); }
        algo = 1;
    }
    if (instrucciones == 1 && tardo) { texto("  "); entero(tardo, 10, 0, ' ', 0); texto(tardo == 1 ? " ciclo" : " ciclos"); algo = 1; }
    if (algo) letra('\n');
    return 1;
}

// Las fichas de esta entrada, como C. Con hacer en 0 solo se revisan, y queda como estaba
static void como_c(bool hacer) {
    u32 marca = simbolos, libre = usada;
    revisado = hacer; muestra = hay_funcion = hay_main = 0;
    for (p = base; T != FIN_ && !mal; ) { globales = simbolos; corre = hacer; salto = 0; sentencia(); }
    if (hay_main && hacer && !mal) {                                   // Como si dijera main() al final
        p = fin_f + 1; f[p].t = ')'; corre = 1; salto = 0; globales = simbolos;
        ultimo = llamar(MAIN); muestra = ultimo.t != NADA;
    }
    if (hacer && !mal) return;
    cerrar(marca, libre);
    hay_funcion = 0;
    for (u32 k = 1; k < simbolos; k++) if (simb[k].clase == FUNCION && simb[k].valor >= base) simb[k].valor = 0;
}

// No es C bien escrito. ¿Es un texto, o alguien quiso programar?
static bool parece_codigo(void) {
    u32 t = f[base].t, s = f[base + 1].t;
    if ((t >= SI && t < RESERVADAS && s != NOMBRE) || t == DEFINE || (p = base, es_tipo())) return 1;
    if (t == NOMBRE && cual[f[base].v] >= 32 && cual[f[base].v] < 255 && s == NOMBRE && cual[f[base + 1].v] < 32) {
        mal = 0; corre = 0; instruccion();                             // De ensamblador: que diga qué le falta
        return 1;
    }
    for (u32 k = base; k < fin_f; k++) {
        u32 u = f[k].t;
        if ((u == ';' && (f[k + 1].t == FIN_ || f[k + 1].renglon != f[k].renglon)) || u == '=' || u == '{' || u == '[' || u >= IGUAL || (u == NOMBRE && visible[f[k].v] && f[k + 1].t == '(')) return 1;
    }
    return nivel(s) && (t < TEXTO || (t == NOMBRE && visible[f[base].v]));
}

static void titulo(void) {
    // Un letrero de 79 x 9 focos: los que forman MISIRI, de color, y los demás casi apagados
    static const u8 letras[4][7] = { { 17, 27, 21, 21, 17, 17, 17 }, { 14, 4, 4, 4, 4, 4, 14 }, { 15, 16, 16, 14, 1, 1, 30 }, { 30, 17, 17, 30, 20, 18, 17 } };
    static const u32 tonos[] = { 0x0A0E16, 0x141C2A, 0x40E0FF, 0x38C8FF, 0x38A8FF, 0x4888FF, 0x6470FF, 0x8060FF, 0xA050F8, 0x203048 };
    for (u32 t = leer_csr(mcycle); !(GRAFICO_ESCALA & 0x100); ) if (leer_csr(mcycle) - t > FRECUENCIA / 10) return;   // Sin DDR3 no hay letrero
    for (u32 k = 0; k < 10; k++) GRAFICO_PALETA[k] = tonos[k];
    gpu_llenar(GPU_LUGAR(0, 0, 0), 480, 270, 0);
    for (u32 y = 0; y < 9; y++) for (u32 c = 0; c < 79; c++) {
        u32 n = (c - 22) / 6, d = (c - 22) % 6;
        bool es = c >= 22 && n < 6 && d < 5 && y && y < 8 && letras[(u8)"\0\1\2\1\3\1"[n]][y - 1] >> (4 - d) & 1;
        gpu_llenar(GPU_LUGAR(0, 4 + 6 * c, 4 + 6 * y), 5, 5, es ? 1 + y : 1);
    }
    gpu_llenar(GPU_LUGAR(0, 0, 60), 480, 1, 9);
    GRAFICO_ESCALA = 4;                                                // La imagen 0 ya es la que se ve
}

// Un texto que empieza con esa palabra, en minúsculas o mayúsculas
static bool dice(const char *s) {
    const char *l = linea;
    while (*s && (*l | 32) == *s) { s++; l++; }
    return !*s && (u32)((*l | 32) - 'a') > 25;
}
static void ayuda(void) {                                              // Los renglones, de menos de 116 letras
    texto("  NUCLEO    60 MHz. Interpreta tu C; el ensamblador lo corre de verdad y cuenta sus ciclos. Prueba: mul a2, a0, a0\n"
          "  MONITOR   HDMI1. La GPU pinto el letrero en la DDR3 y el texto va encima.\n"
          "            Prueba: gpu_llenar(GPU_LUGAR(0, 380, 150), 90, 90, 6);\n"
          "  DISPLAY   Los 7 segmentos dicen que memoria flash hay en J10; FFFFFF: ninguna. Prueba: DISPLAY = bcd(1234);\n"
          "  LEDS      Cuentan en binario hasta que ejecutas algo; desde ahi son tuyos. Prueba: LEDS = 10;\n"
          "  CABLES    Escucha y contesta por la UART, a 921600 baudios, y por el USB.\n"
          "  INTERNET  Con el cable de red en el modem. Prueba: red, ping google.com y web example.com\n"
          "  TIEMPO    Cada 5000 ciclos una interrupcion guarda lo que llego. ESC detiene lo que este corriendo.\n"
          "  RESET     El boton empieza de nuevo y olvida lo que escribiste.\n");
}

// ---------------------------------------------------------------- Internet
static bool conectar(void) {
    texto("  Buscando el cable y una direccion...\n");
    if (!red_pedir()) { texto("  ! no hay: revisa el cable de red\n"); return 0; }
    texto("  Esta placa es la "); imprimir_direccion(red_placa.direccion); texto(" y contesta ping\n");
    return 1;
}

// Lo que va llegando de una página: el primer renglón, que dice si la hay, y después de los encabezados, el texto. Si
// empieza con <, es HTML: sin etiquetas, sin lo que va dentro de script y style, y con los espacios de uno en uno
static struct { u8 va, acento, hueco, html, calla, n; char e[4]; } pag; // hueco: 1, lo último fue un espacio; 2, un renglón nuevo
static u32 pagina(const u8 *s, u32 n) {
    for (; n-- && !alto; s++) {
        u32 c = en_ascii(*s, &pag.acento);
        if (!c || c == '\r') continue;
        if (pag.va < 2) {                                              // 0, el primer renglón; 1, hasta uno vacío
            if (!pag.va) letra(c);
            if (c == '\n') pag.va = pag.hueco ? 2 : 1;
            pag.hueco = c == '\n';
            continue;
        }
        if (pag.va == 2 && c > ' ') { pag.va = 3; pag.html = c == '<'; }
        if (c < ' ' && c != '\n') c = ' ';
        if (!pag.html) { letra(c); continue; }
        if (c == '<') { memset(&pag.n, 0, 5); pag.va = 4; continue; }
        if (pag.va == 4) {                                             // Una etiqueta: sus primeras letras
            if (c != '>') { if (pag.n < 4) pag.e[pag.n++] = c | 32; continue; }
            pag.va = 3;
            const char *e = pag.e + (pag.e[0] == '/');
            if (e[0] == 's' && (e[1] == 'c' || e[2] == 'y')) pag.calla = e == pag.e;
            if (e[0] != 'p' && e[0] != 'h' && e[0] != 'd' && e[0] != 'l' && e[0] != 't' && (e[0] != 'b' || e[1] != 'r')) continue;
            c = 0;                                                     // Estas empiezan un renglón
        }
        if (pag.calla) continue;
        if (c > ' ') { letra(c); pag.hueco = 0; }
        else if (c ? !pag.hueco : pag.hueco < 2) { letra(c ? ' ' : '\n'); pag.hueco = c ? 1 : 2; }
    }
    return alto;
}

// Un renglón que no es C: una orden. 0 si no lo es
static bool comando(void) {
    char *a = linea;
    bool ping = dice("ping"), punto = 0;
    if (dice("help") || dice("ayuda")) { ayuda(); return 1; }
    while (*a && *a != ' ') a++;
    while (*a == ' ') a++;
    if (dice("red") && !*a) { conectar(); return 1; }
    if (!ping && !dice("web")) return 0;
    for (char *b = a; *b; b++) { if (*b == ' ') *b = 0; else punto |= *b == '.'; }
    if (!punto) { texto("  Falta de quien: ping google.com, web example.com\n"); return 1; }
    if (!memcmp(a, "https", 5)) { texto("  ! solo paginas sin cifrar: http, no https\n"); return 1; }
    if (!red_placa.direccion && !conectar()) return 1;
    bool bien = 0;
    if (ping) {
        u32 quien = red_buscar(a);
        for (u32 k = 0; quien && k < 4 && !alto; k++) {
            u32 t = red_ping(quien);
            texto("  "); imprimir_direccion(quien);
            if (t) { letra(' '); flotante((float)t / (FRECUENCIA / 1000), 2); texto(" ms\n"); } else texto(" no contesto\n");
        }
        bien = quien;
    } else {
        memset(&pag, 0, sizeof pag);
        texto("  "); bien = red_web(a, pagina); renglon_nuevo();
    }
    if (!bien || alto) texto(alto ? "  ! detenido\n" : "  ! no existe o no contesta\n");
    return 1;
}

int main(void) {
    SALIDA = 3;                                                        // Contesta por la UART y por el USB
    LEDS = 1;
    DISPLAY = flash_identificar();
    escribir_csr(mtvec, atender);
    escribir_csr(mie, 1 << 16);
    poner_csr(mstatus, 8);
    TIMER_PERIODO = 5000;                                              // La UART trae a lo más 8 bytes en ese tiempo
    pantalla_formato(116, 25, 1, 0);
    pantalla_lugar(32, 256);
    titulo();
    const char *s = palabras;
    while (*s) {                                                       // Los nombres que ya existen
        u32 antes = usada;
        while (*s != ' ') guardar_letra(*s++);
        guardar_letra(0); s++;
        nombrar((char *)memoria + antes);
    }
    for (u32 k = 0; k < sizeof api / sizeof api[0]; k++) { nuevo(nombrar(api[k].nombre), api[k].clase, api[k].tipo, api[k].valor); simb[simbolos - 1].n = api[k].n; }
    x[2] = (u32)memoria + MEMORIA;                                     // sp: la orilla de la memoria
    llama(vacia, 0, 0, 0); de_mas = tardo;
    texto("MISIRI. Lo que escribas se ve en la pantalla; si es C o ensamblador, se ejecuta. Por ejemplo:\n"
          "  2 + 3 * 4\n  LEDS = 5;\n  li a0, 7\n  for (int i = 0; i < 5; i++) printf(\"%d \", i * i);\n"
          "Escribe help para ver que hace cada parte de la placa.\n");

    for (bool leido = 0;; ) {
        u32 libre = usada, hay = nombres, marca = simbolos;
        renglon_nuevo();
        if (leido) repetir("> "); else leer("> ");
        leido = 0; mal = 0; alto = 0; guarda = 0;
        fin_f = base; renglones = abiertas = 0; en_comentario = 0;
        bool bien = partir(linea);
        if (fin_f > base && f[base].t == NOMBRE && !visible[f[base].v] && comando()) mal = 0;
        else if (bien && fin_f > base && ensamblador(base, 0)) {       // Un bloque de ensamblador, hasta el primer renglón que no lo sea
            while (viene()) {
                u32 k = fin_f, r = renglones;
                leer(0);
                if (partir(linea) && ensamblador(k, 0)) { repetir("  "); continue; }
                mal = 0; fin_f = k; f[k].t = FIN_; renglones = r; leido = 1;
                break;
            }
            alto = 0;                                                  // Una flecha empieza con un ESC
            ensamblador(base, 1);
        } else if (bien && fin_f > base) {                             // C: hasta que esté completo, o un renglón vacío
            for (;;) {
                if (!abiertas && !en_comentario) {
                    como_c(0);
                    if (!mal || donde < fin_f) {
                        if (mal || f[base].t != SI || !viene()) break;
                        leer(0);                                       // Un if ya completo: puede venir su else
                        const char *e = linea;
                        while (*e == ' ' || *e == '}') e++;
                        if (e[0] != 'e' || e[1] != 'l' || e[2] != 's' || e[3] != 'e') { leido = 1; break; }
                        repetir("  ");
                        if (!partir(linea)) break;
                        continue;
                    }
                }
                mal = 0;
                leer("  ");
                if (!linea[0] && !viene()) { if (abiertas) { p = fin_f; falla("falta }"); } else como_c(0); break; }
                if (!partir(linea)) break;
            }
            if (mal) { if (parece_codigo()) decir_falla(); }
            else {
                corrio = 1; alto = 0;
                como_c(1);
                if (mal) decir_falla();
                else if (muestra) { renglon_nuevo(); texto(hay_main ? "  main = " : "  = "); mostrar(ultimo); letra('\n'); }
            }
        } else if (mal) decir_falla();
        // Se queda lo que declaró esta entrada; si no declaró nada, se olvidan también sus nombres y sus textos
        if (simbolos > marca || guarda) { if (hay_funcion) base = fin_f + 2; }
        else { usada = libre; nombres = hay; }
        if (alto && (s32)(corta - saca) > 0) saca = corta;
    }
}
