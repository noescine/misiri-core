// Flotante: punto flotante de 32 bits como lo hace la FPU, con los cinco redondeos y las banderas.
// Cada resultado se calcula exacto con enteros grandes y se redondea una sola vez.
using System.Numerics;

static class Flotante
{
    public const int NX = 1, UF = 2, OF = 4, DZ = 8, NV = 16;
    const uint NAN = 0x7FC00000, INF = 0x7F800000, SIGNO = 0x80000000;

    static bool EsNaN(uint a)  { return (a & 0x7FFFFFFF) > INF; }
    static bool EsSNaN(uint a) { return EsNaN(a) && (a & 0x400000) == 0; }
    static bool EsInf(uint a)  { return (a & 0x7FFFFFFF) == INF; }
    static bool EsCero(uint a) { return (a & 0x7FFFFFFF) == 0; }

    // a = m x 2^e
    static void Abrir(uint a, out uint m, out int e)
    {
        int exp = (int)(a >> 23 & 255);
        m = a & 0x7FFFFF;
        if (exp != 0) m |= 0x800000; else exp = 1;
        e = exp - 150;
    }

    static int Largo(BigInteger m)
    {
        byte[] b = m.ToByteArray();
        int k = b.Length - 1;
        while (k > 0 && b[k] == 0) k--;
        int n = 8 * k;
        for (int v = b[k]; v != 0; v >>= 1) n++;
        return n;
    }

    static bool Subir(int rm, bool signo, bool impar, int mitad, bool inexacto)      // mitad: -1, 0 o 1 contra la mitad
    {
        switch (rm)
        {
            case 0: return mitad > 0 || (mitad == 0 && impar);
            case 2: return signo && inexacto;
            case 3: return !signo && inexacto;
            case 4: return mitad >= 0;
            default: return false;
        }
    }

    // Quita los bits bajos de m según el redondeo. resto: se perdió algo aún más chico
    static BigInteger Cortar(BigInteger m, int bits, bool resto, bool signo, int rm, out bool inexacto)
    {
        if (bits <= 0) { inexacto = resto; return m << -bits; }
        BigInteger q = m >> bits, sobra = m - (q << bits), mitad = BigInteger.One << (bits - 1);
        inexacto = !sobra.IsZero || resto;
        int cmp = sobra.CompareTo(mitad);
        if (cmp == 0 && resto) cmp = 1;
        if (!inexacto) cmp = -1;
        return Subir(rm, signo, !q.IsEven, cmp, inexacto) ? q + 1 : q;
    }

    // signo x m x 2^e, con m distinto de 0
    static uint Redondear(bool signo, BigInteger m, int e, bool resto, int rm, ref int banderas)
    {
        uint s = signo ? SIGNO : 0;
        int alto = e + Largo(m) - 1;
        int q = alto - 23 > -149 ? alto - 23 : -149;
        bool inexacto;
        uint corte = (uint)Cortar(m, q - e, resto, signo, rm, out inexacto);
        long bits = ((long)(q + 150) << 23) + corte - 0x800000;
        if (bits >= INF)
        {
            banderas |= OF | NX;
            bool infinito = rm == 0 || rm == 4 || (rm == 2 && signo) || (rm == 3 && !signo);
            return s | (infinito ? INF : INF - 1);
        }
        if (inexacto)
        {
            banderas |= NX;
            if (alto < -126)                             // ¿Sigue siendo chico con 24 bits de precisión?
            {
                bool x;
                if (alto < -127 || Cortar(m, alto - 23 - e, resto, signo, rm, out x) < 0x1000000) banderas |= UF;
            }
        }
        return s | (uint)bits;
    }

    static uint Invalida(ref int banderas) { banderas |= NV; return NAN; }

    public static uint MulSumar(uint a, uint b, uint c, int rm, ref int banderas)
    {
        if (EsSNaN(a) || EsSNaN(b) || EsSNaN(c)) banderas |= NV;
        if ((EsInf(a) && EsCero(b)) || (EsCero(a) && EsInf(b))) return Invalida(ref banderas);
        if (EsNaN(a) || EsNaN(b) || EsNaN(c)) return NAN;
        uint sp = (a ^ b) & SIGNO, sc = c & SIGNO;
        if (EsInf(a) || EsInf(b)) return EsInf(c) && sp != sc ? Invalida(ref banderas) : sp | INF;
        if (EsInf(c)) return c;
        if ((EsCero(a) || EsCero(b)) && EsCero(c)) return sp == sc ? sp : rm == 2 ? SIGNO : 0;
        uint ma, mb, mc; int ea, eb, ec;
        Abrir(a, out ma, out ea); Abrir(b, out mb, out eb); Abrir(c, out mc, out ec);
        int ep = ea + eb, e = ep < ec ? ep : ec;
        BigInteger p = new BigInteger((ulong)ma * mb) << (ep - e), t = new BigInteger(mc) << (ec - e);
        BigInteger suma = (sp != 0 ? -p : p) + (sc != 0 ? -t : t);
        if (suma.IsZero) return rm == 2 ? SIGNO : 0;
        return Redondear(suma.Sign < 0, BigInteger.Abs(suma), e, false, rm, ref banderas);
    }

    public static uint Multiplicar(uint a, uint b, int rm, ref int banderas)
    {
        uint cero = (a ^ b) & SIGNO;                     // Sumar un cero del mismo signo no cambia nada
        return MulSumar(a, b, cero, rm, ref banderas);
    }

    public static uint Dividir(uint a, uint b, int rm, ref int banderas)
    {
        uint s = (a ^ b) & SIGNO;
        if (EsSNaN(a) || EsSNaN(b)) banderas |= NV;
        if (EsNaN(a) || EsNaN(b)) return NAN;
        if ((EsInf(a) && EsInf(b)) || (EsCero(a) && EsCero(b))) return Invalida(ref banderas);
        if (EsInf(a)) return s | INF;
        if (EsCero(b)) { banderas |= DZ; return s | INF; }
        if (EsCero(a) || EsInf(b)) return s;
        uint ma, mb; int ea, eb;
        Abrir(a, out ma, out ea); Abrir(b, out mb, out eb);
        BigInteger r, q = BigInteger.DivRem(new BigInteger(ma) << 64, mb, out r);
        return Redondear(s != 0, q, ea - eb - 64, !r.IsZero, rm, ref banderas);
    }

    public static uint Raiz(uint a, int rm, ref int banderas)
    {
        if (EsSNaN(a)) banderas |= NV;
        if (EsNaN(a)) return NAN;
        if (EsCero(a)) return a;
        if ((a & SIGNO) != 0) return Invalida(ref banderas);
        if (EsInf(a)) return a;
        uint m; int e;
        Abrir(a, out m, out e);
        ulong v = m;
        while (v < 1UL << 60 || (e & 1) != 0) { v <<= 1; e--; }                     // v < 2^62
        ulong r = (ulong)System.Math.Sqrt((double)v);
        while (r * r > v) r--;
        while ((r + 1) * (r + 1) <= v) r++;
        return Redondear(false, r, e / 2, r * r != v, rm, ref banderas);
    }

    public static uint DeEntero(uint a, bool conSigno, int rm, ref int banderas)
    {
        if (a == 0) return 0;
        bool signo = conSigno && (int)a < 0;
        return Redondear(signo, signo ? (uint)-(int)a : a, 0, false, rm, ref banderas);
    }

    public static uint AEntero(uint a, bool conSigno, int rm, ref int banderas)
    {
        uint max = conSigno ? 0x7FFFFFFF : 0xFFFFFFFF, min = conSigno ? SIGNO : 0;
        bool signo = (a & SIGNO) != 0;
        if (EsNaN(a)) { banderas |= NV; return max; }
        if (EsInf(a)) { banderas |= NV; return signo ? min : max; }
        uint m; int e; bool inexacto;
        Abrir(a, out m, out e);
        if (e > 40) e = 40;                              // De todos modos no cabe
        BigInteger v = Cortar(m, -e, false, signo, rm, out inexacto);
        if (signo) v = -v;
        if (v > (conSigno ? (BigInteger)int.MaxValue : uint.MaxValue)) { banderas |= NV; return max; }
        if (v < (conSigno ? (BigInteger)int.MinValue : 0)) { banderas |= NV; return min; }
        if (inexacto) banderas |= NX;
        return conSigno ? (uint)(int)v : (uint)v;
    }

    static bool Menor(uint a, uint b)                    // Sin NaN; -0 es menor que +0
    {
        bool sa = (a & SIGNO) != 0, sb = (b & SIGNO) != 0;
        return sa != sb ? sa : sa ? a > b : a < b;
    }

    public static uint Extremo(uint a, uint b, bool mayor, ref int banderas)
    {
        if (EsSNaN(a) || EsSNaN(b)) banderas |= NV;
        if (EsNaN(a)) return EsNaN(b) ? NAN : b;
        if (EsNaN(b)) return a;
        return Menor(a, b) != mayor ? a : b;
    }

    public static uint Comparar(uint a, uint b, int cual, ref int banderas)          // 0: a <= b, 1: a < b, 2: a == b
    {
        if (EsNaN(a) || EsNaN(b))
        {
            if (cual != 2 || EsSNaN(a) || EsSNaN(b)) banderas |= NV;
            return 0;
        }
        bool igual = a == b || (EsCero(a) && EsCero(b));
        bool si = cual == 2 ? igual : cual == 1 ? !igual && Menor(a, b) : igual || Menor(a, b);
        return si ? 1u : 0;
    }

    public static uint Clase(uint a)
    {
        bool s = (a & SIGNO) != 0;
        if (EsNaN(a))  return EsSNaN(a) ? 1u << 8 : 1u << 9;
        if (EsInf(a))  return s ? 1u : 1u << 7;
        if (EsCero(a)) return s ? 1u << 3 : 1u << 4;
        bool chico = (a & INF) == 0;
        return s ? (chico ? 1u << 2 : 1u << 1) : (chico ? 1u << 5 : 1u << 6);
    }
}
