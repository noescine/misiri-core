// Pasos: una cuenta, de principio a fin, en las compuertas del chip. Pone los dos números en la memoria de datos, deja que el
// núcleo corra sus cinco instrucciones y apunta todo lo que se movió: qué, cuándo y por dónde.
using System;
using System.Collections.Generic;
using System.Linq;

class Paso { public int T, Seccion; public string Texto; public double X, Y, Lejos; }
class Ciclo
{
    public string Orden, Dice; public List<Cambio> Cambios; public List<Paso> Pasos = new List<Paso>(); public int Movidas, Dura = Cuenta.CICLO;
    public int[][] Actividad;                            // De cada sección, cuántos cables cambian en cada pedacito del ciclo
}
class Operacion { public string Nombre, Signo, Orden; public uint Codigo; public Func<uint, uint, uint> Da; }

static class Cuenta
{
    public const int CICLO = 4 * Red.MEDIO, PEDAZOS = 256;
    public static readonly Operacion[] Operaciones = {
        new Operacion { Nombre = "Suma", Signo = "+", Orden = "add a2, a0, a1", Codigo = 0x00B50633, Da = delegate(uint a, uint b) { return a + b; } },
        new Operacion { Nombre = "Resta", Signo = "-", Orden = "sub a2, a0, a1", Codigo = 0x40B50633, Da = delegate(uint a, uint b) { return a - b; } },
        new Operacion { Nombre = "Multiplicación", Signo = "×", Orden = "mul a2, a0, a1", Codigo = 0x02B50633, Da = delegate(uint a, uint b) { return a * b; } },
        new Operacion { Nombre = "División", Signo = "÷", Orden = "div a2, a0, a1", Codigo = 0x02B54633, Da = delegate(uint a, uint b) { int x = (int)a, y = (int)b; return y == 0 ? uint.MaxValue : a == 0x80000000 && y == -1 ? a : (uint)(x / y); } } };
    static readonly uint[] PROGRAMA = { 0x10000437, 0x00042503, 0x00442583, 0x00B50633, 0x00C42423, 0xFF1FF06F };   // lui s0; lw a0; lw a1; la cuenta; sw a2; y otra vez
    const string N = "u_completo.u_soc.u_core.", S = "u_completo.u_soc.";

    static Red red; static Memoria programa, datos; static int[] pc, instruccion; static int mitad; static int[][] entra, guarda;
    public static bool Lista { get { return red != null; } }
    static int[] Bus(string n) { var v = new int[32]; for (int i = 0; i < 32; i++) v[i] = red_.Cable(n + "[" + i + "]"); return v; }
    static Red red_;

    // Enciende el chip y le carga el programa. Tarda unos dos segundos
    public static void Encender(Action<string> dice)
    {
        red_ = new Red(); string r = red_.Cargar(PROGRAMA, dice); if (!r.EndsWith("RDY\r\n")) throw new Exception("el chip no contestó RDY: " + r);
        programa = red_.Memorias.First(delegate(Memoria m) { return m.Nombre.EndsWith("u_programa"); }); datos = red_.Memorias.First(delegate(Memoria m) { return m.Nombre.EndsWith("banco[0].u"); });
        pc = Bus(N + "pc"); instruccion = Bus(S + "i_rdata"); mitad = red_.Cable("mitad"); guarda = new int[32][]; entra = new int[32][];
        for (int x = 1; x < 32; x++)
        {
            guarda[x] = Bus(N + "u_regfile.regs[" + x + "]"); entra[x] = new int[32];
            for (int b = 0; b < 32; b++) { int c = Datos.QuienManda[guarda[x][b]]; entra[x][b] = Datos.PinRed[Datos.PrimerPin[c] + Array.IndexOf(Datos.Tipos[Datos.CeldaTipo[c]].Pines, "D")]; }
        }
        for (int i = 0; i < 200; i++) red_.Reloj();
        red = red_;
    }
    static uint Vale(int[] bus) { uint v = 0; for (int i = 0; i < bus.Length; i++) if (bus[i] >= 0 && red.V[bus[i]] != 0) v |= 1u << i; return v; }
    static void Medio(int[] pines, out double x, out double y) { double a = 0, b = 0; int n = 0; foreach (int r in pines) if (r >= 0 && Datos.QuienManda[r] >= 0) { int[] c = Escena.CajaDe(Datos.QuienManda[r]); a += (c[0] + c[2]) / 2.0; b += (c[1] + c[3]) / 2.0; n++; } x = a / Math.Max(1, n); y = b / Math.Max(1, n); }
    static int[] DePines(int[] pines) { return Array.ConvertAll(pines, delegate(int p) { return p < 0 ? -1 : Datos.PinRed[p]; }); }
    static string Ns(int t) { return (t / 1000.0).ToString("0.0") + " ns"; }
    static string Num(uint v) { return ((int)v).ToString("N0"); }

    public static Ciclo[] Correr(Operacion op, uint a, uint b, out uint resultado)
    {
        // Primero una vuelta con ceros: así los registros empiezan en 0 y lo que se mueve después es por estos dos números
        datos.Dato[0] = 0; programa.Dato[3] = Operaciones[0].Codigo; do red.Reloj(); while (Vale(pc) != 16);
        while (Vale(pc) != 20 || red.V[mitad] != 0) red.Reloj();                       // Hasta el final del brinco, antes de volver a empezar
        datos.Dato[0] = (ulong)b << 32 | a; datos.Dato[1] = 0; programa.Dato[3] = op.Codigo;
        var l = new List<Ciclo>(); uint antes = 20;
        while (true)
        {
            int t0 = (int)red.Ahora; red.Graba = new List<Cambio>(); red.Reloj(); red.Reloj();
            uint va = Vale(pc); if (va == 20) break;
            var c = new Ciclo { Cambios = red.Graba, Orden = va == 4 ? "lw a0, 0(s0)" : va == 8 ? "lw a1, 4(s0)" : va == 12 ? op.Orden : "sw a2, 8(s0)" };
            for (int i = 0; i < c.Cambios.Count; i++) { Cambio q = c.Cambios[i]; q.Cuando -= t0; c.Cambios[i] = q; }
            Contar(c, va, va == antes, op, a, b); antes = va; l.Add(c);
        }
        red.Graba = null; resultado = (uint)datos.Dato[1]; return l.ToArray();
    }

    static void Contar(Ciclo c, uint va, bool sigue, Operacion op, uint a, uint b)
    {
        var ultimo = new Dictionary<int, int>(); var movidas = new HashSet<int>(); c.Actividad = new int[Datos.Secciones.Length][]; var fin = new int[Datos.Secciones.Length]; for (int i = 0; i < fin.Length; i++) c.Actividad[i] = new int[PEDAZOS];
        foreach (Cambio q in c.Cambios)
        {
            ultimo[q.Red] = q.Cuando; int m = Datos.QuienManda[q.Red]; if (m < 0 || EsReloj(q.Red)) continue;
            movidas.Add(m); int s = Datos.CeldaSeccion[m]; if (s != 255) { c.Actividad[s][Math.Min(PEDAZOS - 1, q.Cuando * PEDAZOS / CICLO)]++; fin[s] = Math.Max(fin[s], q.Cuando); }
        }
        c.Movidas = movidas.Count;
        Action<string, int[], double, string> pon = delegate(string s, int[] bus, double lejos, string texto)
        {
            int t = -1; foreach (int r in bus) { int q; if (r >= 0 && ultimo.TryGetValue(r, out q)) t = Math.Max(t, q); }
            if (t < 0) return; var p = new Paso { T = t, Seccion = Array.IndexOf(Datos.Secciones, s), Lejos = lejos * 1000 }; Medio(bus, out p.X, out p.Y); p.Texto = Ns(t) + "  " + texto; c.Pasos.Add(p);
        };
        uint i32 = Vale(instruccion); string hexa = "0x" + i32.ToString("X8"); int destino = va == 4 ? 10 : va == 8 ? 11 : 12; int[] dir = DePines(datos.Puertos[0].Dir), da = DePines(datos.Puertos[0].Dout), mete = DePines(datos.Puertos[0].Din);
        if (!sigue)
        {
            pon("pc", pc, 260, "El contador del programa pasa a " + va + ": dónde está la instrucción que toca.");
            pon("memoria", instruccion, 700, "La memoria del programa la entrega: " + hexa + ". Son 32 ceros y unos, y ahí viene todo: qué hacer, con qué registros y dónde dejarlo.");
        }
        if (va == 4 || va == 8)
        {
            uint n = va == 4 ? a : b; c.Dice = va == 4 ? "Lee el primer número de la memoria de datos y lo deja en el registro a0." : "Lee el segundo número y lo deja en el registro a1. Está en el mismo renglón de la memoria que el primero, así que ella contesta lo mismo y solo cambia con cuál mitad se queda el núcleo.";
            pon("memoria", dir, 900, "La dirección, lo que hay en s0 más " + (va - 4) + ", ya llegó a la memoria de datos.");
            pon("memoria", va == 4 ? da.Take(32).ToArray() : da.Skip(32).ToArray(), 700, "La memoria de datos contesta: " + Num(n) + ".");
        }
        else if (va == 12)
        {
            string s = op.Signo == "×" ? "multiplicador" : op.Signo == "÷" ? "divisor" : "sumadora"; uint r = Vale(entra[12]);
            c.Dice = op.Signo == "÷" ? "Divide. Es la cuenta que más tarda: seis ciclos, siempre seis, y en cada uno saca unos cuantos bits del cociente." : op.Signo == "×" ? "Multiplica: suma, todo al mismo tiempo, 32 copias corridas de un número, una por cada bit del otro." : op.Signo == "-" ? "Resta: suma el segundo número volteado, más uno. Es la misma sumadora." : "Suma, de derecha a izquierda, como en la escuela: cada columna le pasa a la que sigue lo que lleva."; c.Dice += " Las demás secciones también se mueven: a todas les llegan los números, cada una hace su cuenta y el núcleo toma nada más la que pidió.";
            if (op.Signo == "+" || op.Signo == "-") pon(s, Bus(N + "u_alu.sum"), 260, "La sumadora termina: " + Num(op.Da(a, b)) + ". La última en saber es la columna que esperó a las demás.");
            else { int t = fin[Array.IndexOf(Datos.Secciones, s)]; if (t > 0) { var p = new Paso { T = t, Seccion = Array.IndexOf(Datos.Secciones, s), Lejos = 700000, Texto = Ns(t) + (op.Signo == "×" ? "  El multiplicador termina: " + Num(op.Da(a, b)) + "." : "  El divisor termina su parte de este ciclo.") }; EnSeccion(c, p); c.Pasos.Add(p); } }
            if (r == op.Da(a, b) && (op.Signo != "÷" || red.V[red.Cable(N + "last")] != 0)) pon("registros", entra[12], 500, "El resultado ya espera a la entrada del registro a2. Entra con el siguiente golpe del reloj.");
        }
        else
        {
            c.Dice = "Guarda el resultado, que está en a2, en la memoria de datos.";
            pon("registros", guarda[12], 500, "Con el golpe del reloj, " + Num(Vale(guarda[12])) + " quedó guardado en a2.");
            pon("memoria", dir, 900, "La dirección, s0 más 8, ya llegó a la memoria de datos."); pon("memoria", mete.Take(32).ToArray(), 900, "Y también el dato: " + Num(Vale(guarda[12])) + ". A media vuelta del reloj queda escrito.");
        }
        if (va == 4 || va == 8) pon("registros", entra[destino], 500, "El número ya espera a la entrada del registro " + (va == 4 ? "a0" : "a1") + ". Entra con el siguiente golpe del reloj.");
        c.Pasos.Sort(delegate(Paso x, Paso y) { return x.T.CompareTo(y.T); });
    }
    static void EnSeccion(Ciclo c, Paso p) { double x = 0, y = 0; int n = 0; foreach (Cambio q in c.Cambios) { int m = Datos.QuienManda[q.Red]; if (m >= 0 && Datos.CeldaSeccion[m] == p.Seccion) { x += Datos.CeldaX[m]; y += Datos.CeldaY[m]; n++; } } p.X = x / Math.Max(1, n); p.Y = y / Math.Max(1, n); }
    public static bool EsReloj(int r) { int m = Datos.QuienManda[r]; return Datos.NombreRed[r].StartsWith("clknet") || m >= 0 && (Datos.NombreCelda[m].StartsWith("clk") || Datos.NombreCelda[m].StartsWith("u_tarde") || Datos.NombreCelda[m] == "p_clk"); }
}

// Por dónde va un cable: cada tramo, con lo que tarda la señal en llegar a sus dos puntas desde la compuerta que lo maneja
class Camino
{
    static int[] wIni, vIni, qIni, maximo; static readonly Dictionary<int, int[]> hechos = new Dictionary<int, int[]>();
    static int[] Inicios(int[] red) { var v = new int[Datos.Redes + 1]; foreach (int r in red) if (r >= 0) v[r + 1]++; for (int i = 0; i < Datos.Redes; i++) v[i + 1] += v[i]; return v; }
    public static int Tramos(int r) { Preparar(); return wIni[r + 1] - wIni[r]; }
    public static int Vias(int r) { Preparar(); return vIni[r + 1] - vIni[r]; }
    public static double Largo(int r) { Preparar(); double l = 0; int[] a = Datos.N("w_dx"), b = Datos.N("w_dy"); for (int i = wIni[r]; i < wIni[r + 1]; i++) l += Math.Abs(a[i]) + Math.Abs(b[i]); return l; }
    public static int Tarda(int r) { Preparar(); return maximo[r]; }
    static void Preparar() { lock (hechos) if (wIni == null) Contar(); }
    static void Contar()
    {
        vIni = Inicios(Datos.N("v_red")); qIni = Inicios(Datos.N("q_red")); maximo = new int[Datos.Redes]; int[] p = Datos.N("p_sube"), b = Datos.N("p_baja");
        for (int i = 0; i < p.Length; i++) if (Datos.PinRed[i] >= 0 && b[i] == 0) maximo[Datos.PinRed[i]] = Math.Max(maximo[Datos.PinRed[i]], p[i]);
        wIni = Inicios(Datos.N("w_red"));
    }
    // De siete en siete: x, y, ancho, alto, capa (y 2048 si es vía), y lo que tarda en llegar a cada punta
    public static int[] De(int r)
    {
        int[] v; lock (hechos) if (hechos.TryGetValue(r, out v)) return v;
        Preparar(); int[] wx = Datos.N("w_x"), wy = Datos.N("w_y"), wdx = Datos.N("w_dx"), wdy = Datos.N("w_dy"), vx = Datos.N("v_x"), vy = Datos.N("v_y"), vu = Datos.N("v_uni"), qr = Datos.N("q_red"), qx = Datos.N("q_x"), qy = Datos.N("q_y"), qw = Datos.N("q_w"), qh = Datos.N("q_h"); byte[] wc = Datos.B("w_capa"), qc = Datos.B("q_capa");
        int sinRed = 0; if (qr.Length > 0 && qr[0] < 0) while (sinRed < qr.Length && qr[sinRed] < 0) sinRed++;
        var c = new List<int[]>();                       // x0, y0, x1, y1, capa de abajo, capa de arriba
        for (int i = wIni[r]; i < wIni[r + 1]; i++) { int h = Medio(wc[i]), hx = wdx[i] == 0 ? h : 0, hy = wdy[i] == 0 ? h : 0; c.Add(new[] { Math.Min(wx[i], wx[i] + wdx[i]) - hx, Math.Min(wy[i], wy[i] + wdy[i]) - hy, Math.Max(wx[i], wx[i] + wdx[i]) + hx, Math.Max(wy[i], wy[i] + wdy[i]) + hy, wc[i], wc[i] }); }
        for (int i = sinRed + qIni[r]; i < sinRed + qIni[r + 1]; i++) c.Add(new[] { qx[i], qy[i], qx[i] + qw[i], qy[i] + qh[i], qc[i], qc[i] });
        for (int i = vIni[r]; i < vIni[r + 1]; i++) { int k = CapaVia(vu[i]); c.Add(new[] { vx[i] - 100, vy[i] - 100, vx[i] + 100, vy[i] + 100, k - 1, k + 1 }); }
        int n = c.Count; var o = new List<int>(7 * n); var lejos = new double[n]; var px = new int[n]; var py = new int[n]; var ya = new bool[n]; double mas = 1;
        for (int i = 0; i < n; i++) lejos[i] = double.MaxValue;
        int m = Datos.QuienManda[r];
        if (n > 0 && n < 600 && m >= 0)
        {
            int[] b = Escena.CajaDe(m); int mejor = 0, cx = (b[0] + b[2]) / 2, cy = (b[1] + b[3]) / 2; double d0 = double.MaxValue;
            for (int i = 0; i < n; i++) { double d = Math.Abs(Entre(c[i][0], cx, c[i][2]) - cx) + Math.Abs(Entre(c[i][1], cy, c[i][3]) - cy); if (d < d0) { d0 = d; mejor = i; } }
            lejos[mejor] = 0; px[mejor] = Entre(c[mejor][0], cx, c[mejor][2]); py[mejor] = Entre(c[mejor][1], cy, c[mejor][3]);
            for (int vuelta = 0; vuelta < n; vuelta++)
            {
                int i = -1; for (int j = 0; j < n; j++) if (!ya[j] && lejos[j] < double.MaxValue && (i < 0 || lejos[j] < lejos[i])) i = j;
                if (i < 0) break; ya[i] = true;
                for (int j = 0; j < n; j++)
                {
                    if (ya[j] || c[i][4] > c[j][5] || c[j][4] > c[i][5]) continue;
                    int x0 = Math.Max(c[i][0], c[j][0]), x1 = Math.Min(c[i][2], c[j][2]), y0 = Math.Max(c[i][1], c[j][1]), y1 = Math.Min(c[i][3], c[j][3]); if (x0 > x1 || y0 > y1) continue;
                    double d = lejos[i] + Math.Abs((x0 + x1) / 2 - px[i]) + Math.Abs((y0 + y1) / 2 - py[i]); if (d < lejos[j]) { lejos[j] = d; px[j] = (x0 + x1) / 2; py[j] = (y0 + y1) / 2; }
                }
            }
        }
        var salida = new List<double[]>();
        for (int i = 0; i < n; i++)
        {
            int[] q = c[i]; double d = lejos[i] == double.MaxValue ? 0 : lejos[i]; bool acostado = q[2] - q[0] > q[3] - q[1];
            if (q[4] != q[5]) { salida.Add(new[] { q[0], q[1], q[2] - q[0], q[3] - q[1], (q[4] + 1) | 2048, d, d }); mas = Math.Max(mas, d); continue; }
            int a = acostado ? q[0] : q[1], b = acostado ? q[2] : q[3], p = lejos[i] == double.MaxValue ? a : acostado ? px[i] : py[i];
            if (p > a) { salida.Add(acostado ? new[] { a, q[1], p - a, q[3] - q[1], q[4], d + p - a, d } : new[] { q[0], a, q[2] - q[0], p - a, q[4], d + p - a, d }); mas = Math.Max(mas, d + p - a); }
            if (b > p) { salida.Add(acostado ? new[] { p, q[1], b - p, q[3] - q[1], q[4], d, d + b - p } : new[] { q[0], p, q[2] - q[0], b - p, q[4], d, d + b - p }); mas = Math.Max(mas, d + b - p); }
        }
        double k2 = Math.Max(8, maximo[r]) / mas; foreach (double[] q in salida) { for (int j = 0; j < 5; j++) o.Add((int)q[j]); o.Add((int)(q[5] * k2)); o.Add((int)(q[6] * k2)); }
        v = o.ToArray(); lock (hechos) hechos[r] = v; return v;
    }
    static int Entre(int a, int x, int b) { return Math.Max(a, Math.Min(x, b)); }
    static int Medio(int capa) { foreach (Metal m in Datos.Metales) if (m.Capa == capa) return m.Ancho / 2; return 100; }
    static readonly Dictionary<int, int> capaVia = new Dictionary<int, int>();
    static int CapaVia(int u) { lock (capaVia) { int k; if (capaVia.TryGetValue(u, out k)) return k; string n = Datos.T("unidades")[u]; k = n.StartsWith("Top") ? 12 + 2 * (n[6] - '0') : 4 + 2 * (n[3] - '0'); capaVia[u] = k; return k; } }

    // Las luces de un ciclo: cada cable que cambió, desde que cambió hasta que vuelve a cambiar, y la compuerta que lo movió
    public static int[] Luces(Ciclo c, bool conReloj)
    {
        var fin = new int[c.Cambios.Count]; var sigue = new Dictionary<int, int>(); for (int i = fin.Length - 1; i >= 0; i--) { int f; fin[i] = sigue.TryGetValue(c.Cambios[i].Red, out f) ? f : 1 << 24; sigue[c.Cambios[i].Red] = c.Cambios[i].Cuando; }
        var l = new List<int>(1 << 20);
        for (int i = 0; i < fin.Length; i++)
        {
            Cambio q = c.Cambios[i]; if (!conReloj && Cuenta.EsReloj(q.Red)) continue; int v = q.Vale != 0 ? 256 : 0, m = Datos.QuienManda[q.Red]; v |= (m < 0 || Datos.CeldaSeccion[m] == 255 ? 9 : Datos.CeldaSeccion[m]) << 12; int[] t = De(q.Red);
            for (int j = 0; j < t.Length; j += 7) { l.Add(t[j]); l.Add(t[j + 1]); l.Add(t[j + 2]); l.Add(t[j + 3]); l.Add(t[j + 4] | v); l.Add(q.Cuando); l.Add(fin[i]); l.Add(t[j + 5]); l.Add(t[j + 6]); }
            if (m >= 0 && Datos.Tipos[Datos.CeldaTipo[m]].Unidad >= 0) { int[] b = Escena.CajaDe(m); l.AddRange(new[] { b[0], b[1], b[2] - b[0], b[3] - b[1], Escena.BLOQUE | v | 1024, q.Cuando, fin[i], 0, 0 }); }
        }
        return l.ToArray();
    }
    public static void Fija(List<int> l, int r) { int[] t = De(r); for (int j = 0; j < t.Length; j += 7) { for (int k = 0; k < 4; k++) l.Add(t[j + k]); l.Add(t[j + 4] | 512); l.AddRange(new[] { 0, 0, 0, 0 }); } }
}
