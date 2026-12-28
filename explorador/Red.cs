// Red: las compuertas del chip, corriendo. Cada compuerta hace su función y tarda lo suyo, cada cable tarda lo suyo, y
// las memorias guardan lo que se les escribe: el resultado de una cuenta sale de aquí, no de la PC. El tiempo va en ps.
using System;
using System.Collections.Generic;

class Memoria { public int Palabras, Ancho, Tarda; public ulong[] Dato; public Puerto[] Puertos; public string Nombre; }
class Puerto { public int Clk, Men, Wen, Ren; public int[] Dir, Din, Bm, Dout; }
struct Cambio { public int Cuando, Red; public byte Vale; }

class Red
{
    const int RUEDA = 1 << 16, PATA = 700;               // Lo que tarda una pata
    public readonly byte[] V;                            // Lo que vale cada cable
    public readonly List<Memoria> Memorias = new List<Memoria>();
    public List<Cambio> Graba;                           // Si no es null, todo lo que cambia
    public long Ahora, Cambios;

    readonly byte[] pinV; readonly int[] pinCelda, tarda, baja, sale, sale2, estado, destinos, primero; readonly byte[] bit, clase; readonly ulong[] tabla;
    readonly long[] pendiente; readonly int[] cabeza = new int[RUEDA]; int[] sigue = new int[1 << 16], que = new int[1 << 16]; int libre = 0;
    readonly Dictionary<int, KeyValuePair<Memoria, Puerto>> relojMemoria = new Dictionary<int, KeyValuePair<Memoria, Puerto>>();
    readonly Dictionary<string, int> patas = new Dictionary<string, int>(), redes = new Dictionary<string, int>();
    // Lo que tarda cada memoria en contestar, en ps, según las tablas de IHP a 1.2 V y 25 °C. No da igual: la instrucción se guarda antes de que la memoria del programa dé la constante
    static readonly Dictionary<string, int> CONTESTA = new Dictionary<string, int> { { "1P_8192x32", 5650 }, { "1P_2048x64", 5450 }, { "1P_2048x32", 5430 }, { "1P_512x32", 3870 }, { "2P_512x32", 3970 }, { "2P_256x32", 3100 }, { "2P_64x22", 3080 } };
    const byte SOLA = 0, FLANCO = 1, LATCH = 2, NADA = 3;

    public Red()
    {
        int nc = Datos.Celdas, np = Datos.PinRed.Length; tarda = Datos.N("p_sube"); baja = Datos.N("p_baja");
        V = new byte[Datos.Redes]; pinV = new byte[np]; pinCelda = new int[np]; bit = new byte[np]; clase = new byte[nc]; tabla = new ulong[nc]; estado = new int[nc]; sale = new int[nc]; sale2 = new int[nc]; pendiente = new long[Datos.Redes];
        var tablas = new Dictionary<int, ulong>(); primero = new int[Datos.Redes + 1]; var esSalida = new bool[np];
        for (int r = 0; r < Datos.Redes; r++) { redes[Datos.NombreRed[r]] = r; pendiente[r] = -1; }
        for (int c = 0; c < nc; c++)
        {
            Tipo t = Datos.Tipos[Datos.CeldaTipo[c]]; int p0 = Datos.PrimerPin[c]; sale[c] = -1; clase[c] = NADA;
            bool ram = t.Nombre.StartsWith("RM_"), pata = t.Nombre.Contains("IOPad");
            if (pata) patas[Datos.NombreCelda[c]] = c;
            clase[c] = ram || pata || t.Pines.Length == 0 ? NADA : t.Clase == "ff" ? FLANCO : t.Clase == "latch" ? LATCH : SOLA;
            var entran = new List<string>();
            for (int i = 0; i < t.Pines.Length; i++)
            {
                string n = t.Pines[i]; int p = p0 + i; pinCelda[p] = c;
                esSalida[p] = Datos.Sale(t, n);
                if (esSalida[p] && !ram) sale[c] = p;
                else if (clase[c] == FLANCO || clase[c] == LATCH) bit[p] = (byte)(n == "D" ? 0 : n == "CLK" || n == "GATE" ? 1 : 2);
                else if (!ram && !pata) { bit[p] = (byte)entran.Count; if (n != "VDD" && n != "VSS") entran.Add(n); }
                if (!esSalida[p] && Datos.PinRed[p] >= 0) primero[Datos.PinRed[p] + 1]++;
            }
            if (clase[c] == SOLA && sale[c] >= 0)
            {
                ulong f; if (!tablas.TryGetValue(Datos.CeldaTipo[c], out f)) tablas[Datos.CeldaTipo[c]] = f = Tabla(t.Da[t.Pines[sale[c] - p0]], entran);
                tabla[c] = f;
            }
            if (ram) Memorias.Add(HacerMemoria(c, t));
        }
        for (int r = 0; r < Datos.Redes; r++) primero[r + 1] += primero[r];
        destinos = new int[primero[Datos.Redes]]; var va = (int[])primero.Clone();
        for (int p = 0; p < np; p++) if (!esSalida[p] && Datos.PinRed[p] >= 0) destinos[va[Datos.PinRed[p]]++] = p;
        for (int i = 0; i < RUEDA; i++) cabeza[i] = -1;
        for (int i = 0; i < sigue.Length; i++) sigue[i] = i + 1;
    }

    // La tabla de verdad de una función como !((A1*A2)+B1)
    static ulong Tabla(string f, List<string> entran)
    {
        ulong r = 0;
        for (int k = 0; k < 1 << entran.Count; k++) { int p = 0; if (Suma(f, ref p, entran, k)) r |= 1UL << k; }
        return r;
    }
    static bool Suma(string f, ref int p, List<string> e, int k) { bool v = Por(f, ref p, e, k); while (p < f.Length && f[p] == '+') { p++; v |= Por(f, ref p, e, k); } return v; }
    static bool Por(string f, ref int p, List<string> e, int k) { bool v = Oex(f, ref p, e, k); while (p < f.Length && f[p] == '*') { p++; v &= Oex(f, ref p, e, k); } return v; }
    static bool Oex(string f, ref int p, List<string> e, int k) { bool v = Uno(f, ref p, e, k); while (p < f.Length && f[p] == '^') { p++; v ^= Uno(f, ref p, e, k); } return v; }
    static bool Uno(string f, ref int p, List<string> e, int k)
    {
        if (f[p] == '!') { p++; return !Uno(f, ref p, e, k); }
        if (f[p] == '(') { p++; bool v = Suma(f, ref p, e, k); p++; return v; }
        int i = p; while (p < f.Length && (char.IsLetterOrDigit(f[p]) || f[p] == '_')) p++;
        string n = f.Substring(i, p - i); return n == "1" || n != "0" && (k >> e.IndexOf(n) & 1) != 0;
    }

    Memoria HacerMemoria(int c, Tipo t)
    {
        string[] q = t.Nombre.Split('_')[3].Split('x'); var m = new Memoria { Palabras = int.Parse(q[0]), Ancho = int.Parse(q[1]), Nombre = Datos.NombreCelda[c], Tarda = CONTESTA[t.Nombre.Substring(11, t.Nombre.IndexOf("_c") - 11)] }; m.Dato = new ulong[m.Palabras];
        var pin = new Dictionary<string, int>(); for (int i = 0; i < t.Pines.Length; i++) pin[t.Pines[i]] = Datos.PrimerPin[c] + i;
        Func<string, int> uno = delegate(string n) { int p; return pin.TryGetValue(n, out p) ? p : -1; };
        Func<string, int, int[]> varios = delegate(string n, int k) { var v = new int[k]; for (int i = 0; i < k; i++) v[i] = uno(n + "[" + i + "]"); return v; };
        int bits = 0; while (1 << bits < m.Palabras) bits++;
        var l = new List<Puerto>();
        foreach (string a in t.Nombre.Contains("_2P_") ? new[] { "A_", "B_" } : new[] { "A_" })
        {
            var p = new Puerto { Clk = uno(a + "CLK"), Men = uno(a + "MEN"), Wen = uno(a + "WEN"), Ren = uno(a + "REN"), Dir = varios(a + "ADDR", bits), Din = varios(a + "DIN", m.Ancho), Bm = varios(a + "BM", m.Ancho), Dout = varios(a + "DOUT", m.Ancho) };
            l.Add(p); relojMemoria[p.Clk] = new KeyValuePair<Memoria, Puerto>(m, p);
        }
        m.Puertos = l.ToArray(); return m;
    }
    ulong Junta(int[] pines) { ulong v = 0; for (int i = 0; i < pines.Length; i++) if (pines[i] < 0 || pinV[pines[i]] != 0) v |= 1UL << i; return v; }   // Lo que no tiene cable es la máscara de la que no la lleva: todo se escribe
    bool Uno(int pin) { return pin >= 0 && pinV[pin] != 0; }
    void Golpe(Memoria m, Puerto p)                      // La subida del reloj de una memoria
    {
        if (!Uno(p.Men)) return;
        int d = (int)Junta(p.Dir);
        if (Uno(p.Wen)) { ulong b = Junta(p.Bm); m.Dato[d] = m.Dato[d] & ~b | Junta(p.Din) & b; }
        if (Uno(p.Ren)) for (int i = 0; i < p.Dout.Length; i++) if (p.Dout[i] >= 0 && Datos.PinRed[p.Dout[i]] >= 0) Manda(Datos.PinRed[p.Dout[i]], (byte)(m.Dato[d] >> i & 1), m.Tarda);
    }

    void Apunta(long t, int dato)
    {
        if (libre >= sigue.Length) { int n = sigue.Length; Array.Resize(ref sigue, 2 * n); Array.Resize(ref que, 2 * n); for (int i = n; i < 2 * n; i++) sigue[i] = i + 1; }
        int k = libre; libre = sigue[k]; int s = (int)(t & (RUEDA - 1)); que[k] = dato; sigue[k] = cabeza[s]; cabeza[s] = k;
    }
    void Manda(int red, byte v, int en)                  // El cable va a valer v dentro de "en": si iba a cambiar y ya no, no cambia
    {
        if (pendiente[red] >= 0) { if (v == V[red]) pendiente[red] = -1; return; }
        if (v == V[red]) return;
        pendiente[red] = Ahora + Math.Max(1, en); Apunta(pendiente[red], ~red);
    }
    void Evalua(int c) { int p = sale[c]; if (p < 0 || Datos.PinRed[p] < 0) return; byte v = (byte)(tabla[c] >> estado[c] & 1); Manda(Datos.PinRed[p], v, v != 0 ? tarda[p] : baja[p]); }
    void Llega(int p, byte v)
    {
        if (pinV[p] == v) return;
        pinV[p] = v; int c = pinCelda[p], q = sale[c];
        if (clase[c] == SOLA) { estado[c] ^= 1 << bit[p]; Evalua(c); }
        else if (clase[c] != NADA)
        {
            estado[c] ^= 1 << bit[p]; int e = estado[c], r = -1;
            if (clase[c] == FLANCO) { if ((e & 4) == 0) r = 0; else if (bit[p] == 1 && v == 1) r = e & 1; }
            else if ((e & 2) != 0) r = e & 1;
            if (r >= 0 && q >= 0) Manda(Datos.PinRed[q], (byte)r, r != 0 ? tarda[q] : baja[q]);
        }
        else if (v == 1) { KeyValuePair<Memoria, Puerto> m; if (relojMemoria.TryGetValue(p, out m)) Golpe(m.Key, m.Value); }
    }
    public void Correr(int ps)
    {
        for (long fin = Ahora + ps; Ahora < fin; Ahora++)
        {
            int s = (int)(Ahora & (RUEDA - 1));
            while (cabeza[s] >= 0)
            {
                int k = cabeza[s], d = que[k]; cabeza[s] = sigue[k]; sigue[k] = libre; libre = k;
                if (d >= 0) { Llega(d >> 1, (byte)(d & 1)); continue; }
                int r = ~d; if (pendiente[r] != Ahora) continue;
                pendiente[r] = -1; V[r] ^= 1; Cambios++;
                if (Graba != null) Graba.Add(new Cambio { Cuando = (int)Ahora, Red = r, Vale = V[r] });
                for (int i = primero[r]; i < primero[r + 1]; i++) { int p = destinos[i]; Apunta(Ahora + Math.Max(1, tarda[p]), p << 1 | V[r]); }
            }
        }
    }
    // Al encender, todo vale 0 y cada compuerta contesta
    void Encender() { for (int c = 0; c < clase.Length; c++) if (clase[c] == SOLA) Evalua(c); }

    // ---- Las patas, los cables por su nombre y el reloj
    public void Pata(string n, int v) { int c = patas[n]; Manda(Datos.PinRed[sale[c]], (byte)v, PATA); }
    public int Lee(string pata) { int c = patas[pata]; Tipo t = Datos.Tipos[Datos.CeldaTipo[c]]; return V[Datos.PinRed[Datos.PrimerPin[c] + Array.IndexOf(t.Pines, "c2p")]]; }
    public int Cable(string n) { int r; return redes.TryGetValue(n, out r) ? r : -1; }
    public const int MEDIO = 9042;                       // Medio periodo de clk, a 55.296 MHz; el núcleo va a la mitad: 36.2 ns
    public void Reloj() { Pata("p_clk", 1); Correr(MEDIO); Pata("p_clk", 0); Correr(MEDIO); }

    // ---- Prender el chip y mandarle un programa por el USB, como lo hace la PC
    public string Cargar(uint[] programa, Action<string> dice)
    {
        var cola = new Queue<byte>(); string dijo = ""; int rd = 1, wr = 1, espera = 0;
        Action<uint> manda = delegate(uint w) { for (int i = 0; i < 4; i++) cola.Enqueue((byte)(w >> 8 * i)); };
        Action ciclo = delegate
        {
            Reloj();
            int r = Lee("p_usb_rd_n"), w = Lee("p_usb_wr_n");
            if (rd == 1 && r == 0 && cola.Count > 0) for (int i = 0; i < 8; i++) Pata("p_usb_d[" + i + "]", cola.Peek() >> i & 1);
            if (rd == 0 && r == 1 && cola.Count > 0) { cola.Dequeue(); espera = 8; }
            if (wr == 1 && w == 0) { int v = 0; for (int i = 0; i < 8; i++) v |= Lee("p_usb_d[" + i + "]") << i; dijo += (char)v; }
            rd = r; wr = w; if (espera > 0) espera--;
            Pata("p_usb_rxf_n", espera == 0 && cola.Count > 0 ? 0 : 1);
        };
        Encender(); foreach (string p in new[] { "p_uart_rx", "p_flash_miso", "p_usb_rxf_n", "p_scl", "p_sda" }) Pata(p, 1);
        for (int i = 0; i < 20; i++) ciclo();
        Pata("p_rst_n", 1);
        for (int i = 0; i < 2 * 8300; i++) { ciclo(); if (i % 2000 == 0) dice("encendiendo " + i + ", " + Cambios + " cambios"); }
        manda(0x3CC35AA5);
        for (int i = 0; i < 40000 && !dijo.EndsWith("STRT\r\n"); i++) ciclo();
        dice("dijo " + dijo.Trim()); dijo = "";
        uint suma = 0; manda((uint)programa.Length); foreach (uint w in programa) { manda(w); suma += w; } manda(suma);
        for (int i = 0; i < 40000 && !dijo.EndsWith("RDY\r\n"); i++) ciclo();
        dice("dijo " + dijo.Trim()); return dijo;
    }
}
