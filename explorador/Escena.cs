// Escena: dibuja el chip. De lejos, cada capa es una foto de qué tan llena está; de cerca, sus figuras de verdad, una por una, y nada más las que se ven.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

struct Camara
{
    public double X, Y, Z, Lejos, Giro, Alza;            // A dónde mira, en nm; desde qué tan lejos; con qué giro y qué tan de arriba (pi/2: a plomo)
    public Camara(double x, double y, double z, double lejos, double giro, double alza) { X = x; Y = y; Z = z; Lejos = lejos; Giro = giro; Alza = alza; }
}

class Escena
{
    public const int POZO = 0, ACTIV = 1, ACTIV_P = 2, POLY = 3, CONT = 4, M1 = 5, M2 = 7, M3 = 9, M4 = 11, M5 = 13, TM1 = 15, TM2 = 17, BLOQUE = 18, SILICIO = 19, CAPAS = 20;
    const int CUADRO = 64000, PASO = 1500, ARREGLO = 0x8892, INDIRECTO = 0x8F3F, SSBO = 0x90D2, FIJO = 0x88E4, SEGUIDO = 0x88E8, TRI = 4, FB = 0x8D40, RB = 0x8D41, T2D = 0x0DE1;
    static readonly int[] TINTA = { 0x20402A, 0x4C9A3A, 0xB08A3A, 0xE8443C, 0xF4E4A0, 0x5C84FF, 0xC8D0E8, 0xFF5FA2, 0xC8D0E8, 0x46DE84, 0xC8D0E8, 0xFFC247, 0xC8D0E8, 0xB07CFF, 0xF0E8E0, 0xFF8A4C, 0xF0E8E0, 0xFFB48A, 0xFFFFFF, 0x161C2A };
    public static readonly Color[] ColorParte = Colores(0xC85AE1, 0x468CFF, 0xFF821E, 0x28C8B4, 0xE6BE3C, 0x82D750, 0xFF5A8C, 0x96B4C3, 0xE8E8F0, 0x70788C),
                                   ColorSeccion = Colores(0xFFFFFF, 0xFFD23C, 0x468CFF, 0xFF463C, 0x3CE678, 0xFF821E, 0xC85AE1, 0x28C8DC, 0x969696, 0x2C3040);
    static Color[] Colores(params int[] v) { return Array.ConvertAll(v, delegate(int c) { return Color.FromArgb(255, c >> 16, c >> 8 & 255, c & 255); }); }
    public static Color ColorCapa(int c) { return Color.FromArgb(255, TINTA[c] >> 16, TINTA[c] >> 8 & 255, TINTA[c] & 255); }

    public Camara C = new Camara(2045000, 1830500, 0, 6500000, 0, Math.PI / 2);
    public readonly float[] Ver = new float[CAPAS];      // De 0 a 1, qué tanto se ve cada capa
    public readonly float[] Brillo = new float[CAPAS];   // Y qué tan clara: de 0 a 1
    public double Separa, Alzado = 1; public float Apaga = 1, T, Cola = 900, Fuerza = 1; public bool PorSeccion;
    public int Ancho = 1, Alto = 1, Pintadas; public double Tardo;

    int pCajas, pUnidades, pBloques, pPlano, pLuz, pLetras, pCajasId, pUnidadesId, pBloquesId, bCajas, bFiguras, bLuz, bOrdenes, vVacio, vUnidades, vVias, vBloques, bBloques, luces;
    int fbo, fboColor, fboFondo, fboId, idColor, idFondo, fw, fh;
    readonly int[] foto = new int[CAPAS]; int[] uIni, uCuantas; Lote cajas, unidades, vias, bloques;
    readonly Dictionary<int, Dictionary<string, int>> nombres = new Dictionary<int, Dictionary<string, int>>();
    float[] vp; readonly float[] pisos = new float[4 * CAPAS], adentro = new float[4 * CAPAS], tinta = new float[4 * CAPAS]; double k; readonly double[] ojo = new double[3], frente = new double[3];

    // Lo que se dibuja junto: por cuadros de 64 micras y, en cada uno, por capa o por celda
    class Lote { public int[] Cuadro, Que, Ini, N, Caja; public int Grupos; }

    int U(int p, string n) { Dictionary<string, int> d; if (!nombres.TryGetValue(p, out d)) nombres[p] = d = new Dictionary<string, int>(); int u; if (!d.TryGetValue(n, out u)) d[n] = u = GL.glGetUniformLocation(p, n); return u; }

    public void Preparar(Action<string> dice)
    {
        pCajas = GL.Programa(Sombras.CAJAS, Sombras.COLOR); pUnidades = GL.Programa(Sombras.UNIDADES, Sombras.COLOR); pBloques = GL.Programa(Sombras.BLOQUES, Sombras.COLOR);
        pCajasId = GL.Programa(Sombras.CAJAS, Sombras.CUAL); pUnidadesId = GL.Programa(Sombras.UNIDADES, Sombras.CUAL); pBloquesId = GL.Programa(Sombras.BLOQUES, Sombras.CUAL);
        pPlano = GL.Programa(Sombras.PLANO, Sombras.PLANO_COLOR); pLuz = GL.Programa(Sombras.LUZ, Sombras.LUZ_COLOR); pLetras = GL.Programa(Sombras.LETRAS, Sombras.LETRAS_COLOR);
        dice("Acomodando las figuras");
        int[] fx = Datos.N("f_x"), fy = Datos.N("f_y"), fw = Datos.N("f_w"), fh = Datos.N("f_h"); byte[] fc = Datos.B("f_capa"); var f = new int[5 * fx.Length];
        uCuantas = Datos.N("u_cuantas"); uIni = new int[uCuantas.Length + 1]; for (int i = 0; i < uCuantas.Length; i++) uIni[i + 1] = uIni[i] + uCuantas[i];
        figuraCapa = new byte[fx.Length]; desdeUnidad = new float[uCuantas.Length];
        for (int u = 0; u < uCuantas.Length; u++)        // En cada unidad, al final lo que se ve desde más lejos: así, lo que toca dibujar siempre va junto
        {
            var orden = new int[uCuantas[u]]; var llave = new float[orden.Length]; for (int i = 0; i < orden.Length; i++) { orden[i] = uIni[u] + i; llave[i] = -De(fc[orden[i]])[0] * 1e4f + i * 0.01f; }
            Array.Sort(llave, orden);
            for (int i = 0; i < orden.Length; i++) { int j = orden[i], q0 = 5 * (uIni[u] + i); f[q0] = fx[j]; f[q0 + 1] = fy[j]; f[q0 + 2] = fw[j]; f[q0 + 3] = fh[j]; f[q0 + 4] = figuraCapa[uIni[u] + i] = fc[j]; }
        }
        var uCaja = new int[4 * uCuantas.Length];
        for (int u = 0; u < uCuantas.Length; u++)
        {
            int a = int.MaxValue, b = a, c = int.MinValue, d = c; for (int i = uIni[u]; i < uIni[u + 1]; i++) { a = Math.Min(a, fx[i]); b = Math.Min(b, fy[i]); c = Math.Max(c, fx[i] + fw[i]); d = Math.Max(d, fy[i] + fh[i]); }
            uCaja[4 * u] = a; uCaja[4 * u + 1] = b; uCaja[4 * u + 2] = c; uCaja[4 * u + 3] = d;
        }

        // Los cables, los parches y las tiras de corriente: cajas
        int[] wr = Datos.N("w_red"), wx = Datos.N("w_x"), wy = Datos.N("w_y"), wdx = Datos.N("w_dx"), wdy = Datos.N("w_dy"); byte[] wc = Datos.B("w_capa"); int n = wr.Length, nt = n + Datos.N("q_x").Length + Datos.N("t_x").Length, q = n; var caja = new int[5 * nt]; var medio = new int[CAPAS];
        foreach (Metal m in Datos.Metales) medio[m.Capa] = m.Ancho / 2;
        for (int i = 0; i < n; i++)
        {
            int h = medio[wc[i]], hx = wdx[i] == 0 ? h : 0, hy = wdy[i] == 0 ? h : 0;
            Pon(caja, i, Math.Min(wx[i], wx[i] + wdx[i]) - hx, Math.Min(wy[i], wy[i] + wdy[i]) - hy, Math.Abs(wdx[i]) + 2 * hx, Math.Abs(wdy[i]) + 2 * hy, wc[i], wr[i]);
        }
        foreach (string s in new[] { "q", "t" })
        {
            int[] x = Datos.N(s + "_x"), y = Datos.N(s + "_y"), w = Datos.N(s + "_w"), h = Datos.N(s + "_h"), r = Datos.N(s + "_red"); byte[] c = Datos.B(s + "_capa");
            for (int i = 0; i < x.Length; i++) Pon(caja, q++, x[i], y[i], w[i], h[i], c[i], r[i]);
        }
        cajas = Agrupa(nt, delegate(int i) { return caja[5 * i + 4] & 31; }, delegate(int i, int[] b) { b[0] = caja[5 * i]; b[1] = caja[5 * i + 1]; b[2] = b[0] + caja[5 * i + 2]; b[3] = b[1] + caja[5 * i + 3]; });
        bCajas = Ordenada(SSBO, caja, 5, cajas); bFiguras = GL.Uno1(GL.glGenBuffers); GL.Sube(SSBO, bFiguras, f, 4 * f.Length, FIJO); bLuz = GL.Uno1(GL.glGenBuffers); bOrdenes = GL.Uno1(GL.glGenBuffers); GL.glBindBuffer(INDIRECTO, bOrdenes); GL.glBufferData(INDIRECTO, (IntPtr)ORDENES, IntPtr.Zero, SEGUIDO);

        // Las celdas y los pedazos de las memorias; las vías
        int nc = Datos.Celdas; int[] mc = Datos.N("m_celda"), mu = Datos.N("m_uni"), mo = Datos.N("m_ori"), mx = Datos.N("m_x"), my = Datos.N("m_y"); var son = new List<int>(5 * (nc + mc.Length)); var deU = new List<int>();
        for (int i = 0; i < nc; i++) { int u = Datos.Tipos[Datos.CeldaTipo[i]].Unidad; if (u < 0) continue; son.Add(Datos.CeldaX[i]); son.Add(Datos.CeldaY[i]); son.Add(Datos.CeldaOri[i]); son.Add(0); son.Add(i); deU.Add(u); }
        for (int i = 0; i < mc.Length; i++) { son.Add(mx[i]); son.Add(my[i]); son.Add(mo[i]); son.Add(0); son.Add(mc[i]); deU.Add(mu[i]); }
        vUnidades = Puestas(son.ToArray(), deU.ToArray(), uCaja, out unidades);
        int[] vr = Datos.N("v_red"), vu = Datos.N("v_uni"), vx = Datos.N("v_x"), vy = Datos.N("v_y"), sr = Datos.N("s_red"), su = Datos.N("s_uni"), sx = Datos.N("s_x"), sy = Datos.N("s_y"); var va = new int[5 * (vr.Length + sr.Length)]; var vde = new int[vr.Length + sr.Length];
        for (int i = 0; i < vde.Length; i++) { bool s = i >= vr.Length; int j = s ? i - vr.Length : i; va[5 * i] = s ? sx[j] : vx[j]; va[5 * i + 1] = s ? sy[j] : vy[j]; va[5 * i + 4] = (s ? sr[j] : vr[j]) + 2; vde[i] = s ? su[j] : vu[j]; }
        vVias = Puestas(va, vde, uCaja, out vias);
        HacerBloques(); vVacio = GL.Uno1(GL.glGenVertexArrays);

        dice("Tomando la foto de cada capa");
        var fotos = new byte[CAPAS][]; int[] cuales = { ACTIV, POLY, M1, M2, M3, M4, M5, TM1, TM2 };
        Parallel.ForEach(cuales, delegate(int c)
        {
            int an = Datos.Ancho / PASO + 1, al = Datos.Alto / PASO + 1; byte[] g = new byte[an * al], todo = new byte[2 * an * al]; for (int i = 0; i < nt; i++) if ((caja[5 * i + 4] & 31) == c) Suma(g, an, al, caja[5 * i], caja[5 * i + 1], caja[5 * i] + caja[5 * i + 2], caja[5 * i + 1] + caja[5 * i + 3], 255);
            for (int i = 0; i < g.Length; i++) { todo[2 * i] = g[i]; g[i] = 0; }
            var llena = new Dictionary<int, int>();      // De un pedazo de memoria basta qué tan lleno está
            for (int i = 0; i < deU.Count; i++)
            {
                int u = deU[i], x = son[5 * i], y = son[5 * i + 1], o = son[5 * i + 2];
                if (Datos.Tipos[Datos.CeldaTipo[son[5 * i + 4]]].Unidad < 0)
                {
                    int v; double area = (double)(uCaja[4 * u + 2] - uCaja[4 * u]) * (uCaja[4 * u + 3] - uCaja[4 * u + 1]);
                    if (!llena.TryGetValue(u, out v)) { double s = 0; for (int j = uIni[u]; j < uIni[u + 1]; j++) if (fc[j] == c || c == ACTIV && fc[j] == ACTIV_P) s += (double)fw[j] * fh[j]; llena[u] = v = (int)(255 * Math.Min(1, s / area)); }
                    if (v > 0) { int[] b = Girada(o, x, y, uCaja[4 * u], uCaja[4 * u + 1], uCaja[4 * u + 2], uCaja[4 * u + 3]); Suma(g, an, al, b[0], b[1], b[2], b[3], v); }
                }
                else for (int j = uIni[u]; j < uIni[u + 1]; j++) if (fc[j] == c || c == ACTIV && fc[j] == ACTIV_P)
                {
                    int ax = fx[j], ay = fy[j], bx = ax + fw[j], by = ay + fh[j]; Datos.Poner(o, ref ax, ref ay); Datos.Poner(o, ref bx, ref by);
                    Suma(g, an, al, x + Math.Min(ax, bx), y + Math.Min(ay, by), x + Math.Max(ax, bx), y + Math.Max(ay, by), 255);
                }
            }
            for (int i = 0; i < g.Length; i++) { todo[2 * i] = (byte)Math.Min(255, todo[2 * i] + g[i]); todo[2 * i + 1] = g[i]; }
            fotos[c] = todo;
        });
        foreach (int c in cuales) foto[c] = Foto(fotos[c], Datos.Ancho / PASO + 1, Datos.Alto / PASO + 1, 0x822B, 0x8227);
        FotoBloques(); for (int i = 0; i < CAPAS; i++) Ver[i] = Brillo[i] = 1;
    }

    static void Pon(int[] d, int i, int x, int y, int w, int h, int capa, int red) { d[5 * i] = x; d[5 * i + 1] = y; d[5 * i + 2] = w; d[5 * i + 3] = h; d[5 * i + 4] = capa | (red + 2) << 5; }
    public static int[] Girada(int o, int x, int y, int a, int b, int c, int d) { Datos.Poner(o, ref a, ref b); Datos.Poner(o, ref c, ref d); return new[] { x + Math.Min(a, c), y + Math.Min(b, d), x + Math.Max(a, c), y + Math.Max(b, d) }; }
    static void Suma(byte[] g, int an, int al, int x0, int y0, int x1, int y1, int lleno)
    {
        int a = Math.Max(0, x0 / PASO), b = Math.Min(an - 1, (x1 - 1) / PASO), c = Math.Max(0, y0 / PASO), d = Math.Min(al - 1, (y1 - 1) / PASO);
        for (int j = c; j <= d; j++)
        {
            int h = Math.Min(y1, PASO * j + PASO) - Math.Max(y0, PASO * j);
            for (int i = a; i <= b; i++) { int k = j * an + i, v = g[k] + (int)((long)h * (Math.Min(x1, PASO * i + PASO) - Math.Max(x0, PASO * i)) * lleno / (PASO * PASO)); g[k] = (byte)(v > 255 ? 255 : v); }
        }
    }
    static int Foto(byte[] v, int an, int al, int guarda, int trae)
    {
        int t = GL.Textura(); GL.glBindTexture(T2D, t); GL.glPixelStorei(0x0CF5, 1); GL.glTexStorage2D(T2D, 11, guarda, an, al); GL.glTexSubImage2D(T2D, 0, 0, 0, an, al, trae, 0x1401, v); GL.glGenerateMipmap(T2D);
        GL.glTexParameteri(T2D, 0x2801, 0x2703); GL.glTexParameteri(T2D, 0x2800, 0x2601); GL.glTexParameteri(T2D, 0x2802, 0x812F); GL.glTexParameteri(T2D, 0x2803, 0x812F); GL.glTexParameteri(T2D, 0x84FE, 4); return t;
    }

    // ---- Los lotes
    delegate void Mide(int i, int[] b);
    static Lote Agrupa(int n, Func<int, int> que, Mide mide)
    {
        int an = Datos.Ancho / CUADRO + 1, al = Datos.Alto / CUADRO + 1; var b = new int[4]; var llave = new int[n]; var orden = new int[n];
        for (int i = 0; i < n; i++) { mide(i, b); llave[i] = (Math.Max(0, Math.Min(al - 1, (b[1] + b[3]) / 2 / CUADRO)) * an + Math.Max(0, Math.Min(an - 1, (b[0] + b[2]) / 2 / CUADRO))) << 10 | que(i); orden[i] = i; }
        Array.Sort(llave, orden);
        var l = new Lote { Que = orden }; var c = new List<int>(); var ini = new List<int>(); var cuantos = new List<int>(); var caja = new List<int>();
        for (int i = 0; i < n; )
        {
            int j = i, x0 = int.MaxValue, y0 = x0, x1 = int.MinValue, y1 = x1;
            for (; j < n && llave[j] == llave[i]; j++) { mide(orden[j], b); x0 = Math.Min(x0, b[0]); y0 = Math.Min(y0, b[1]); x1 = Math.Max(x1, b[2]); y1 = Math.Max(y1, b[3]); }
            c.Add(llave[i] & 1023); ini.Add(i); cuantos.Add(j - i); caja.AddRange(new[] { x0, y0, x1, y1 }); i = j;
        }
        l.Cuadro = c.ToArray(); l.Ini = ini.ToArray(); l.N = cuantos.ToArray(); l.Caja = caja.ToArray(); l.Grupos = c.Count; return l;
    }
    static int Ordenada(int que, int[] v, int paso, Lote l)
    {
        var o = new int[v.Length]; for (int i = 0; i < l.Que.Length; i++) Array.Copy(v, paso * l.Que[i], o, paso * i, paso);
        l.Que = null; int b = GL.Uno1(GL.glGenBuffers); GL.Sube(que, b, o, 4 * o.Length, FIJO); return b;
    }
    int Puestas(int[] v, int[] de, int[] uCaja, out Lote l)
    {
        l = Agrupa(de.Length, delegate(int i) { return de[i]; }, delegate(int i, int[] b) { int u = 4 * de[i]; Array.Copy(Girada(v[5 * i + 2], v[5 * i], v[5 * i + 1], uCaja[u], uCaja[u + 1], uCaja[u + 2], uCaja[u + 3]), b, 4); });
        return Arreglo(Ordenada(ARREGLO, v, 5, l));
    }
    static int Arreglo(int b)
    {
        int a = GL.Uno1(GL.glGenVertexArrays); GL.glBindVertexArray(a); GL.glBindBuffer(ARREGLO, b);
        for (int i = 0; i < 2; i++) { GL.glVertexAttribIPointer(i, i == 0 ? 4 : 1, 0x1404, 20, (IntPtr)(16 * i)); GL.glEnableVertexAttribArray(i); GL.glVertexAttribDivisor(i, 1); }
        return a;
    }
    static bool DeAdorno(string t) { return t.Contains("fill") || t.Contains("decap") || t.Contains("Filler") || t == "sealring"; }
    public static int[] CajaDe(int c) { Tipo t = Datos.Tipos[Datos.CeldaTipo[c]]; return Girada(Datos.CeldaOri[c], Datos.CeldaX[c], Datos.CeldaY[c], 0, 0, t.Ancho, t.Alto); }
    int ColorDe(int c) { return PorSeccion ? 12 + (Datos.CeldaSeccion[c] == 255 ? 9 : Datos.CeldaSeccion[c]) : Datos.CeldaParte[c] == 255 ? 9 : Datos.CeldaParte[c]; }
    void HacerBloques()
    {
        var v = new List<int>();
        for (int c = 0; c < Datos.Celdas; c++) { Tipo t = Datos.Tipos[Datos.CeldaTipo[c]]; if (t.Unidad < 0 || DeAdorno(t.Nombre)) continue; int[] b = CajaDe(c); v.AddRange(new[] { b[0], b[1], b[2] - b[0], b[3] - b[1], c | ColorDe(c) << 20 }); }
        int[] a = v.ToArray(); bloques = Agrupa(a.Length / 5, delegate { return 0; }, delegate(int i, int[] b) { b[0] = a[5 * i]; b[1] = a[5 * i + 1]; b[2] = b[0] + a[5 * i + 2]; b[3] = b[1] + a[5 * i + 3]; });
        if (bBloques != 0) GL.glDeleteBuffers(1, new[] { bBloques }); bBloques = Ordenada(ARREGLO, a, 5, bloques); vBloques = Arreglo(bBloques);
    }
    void FotoBloques()                                   // Cada compuerta con el color de su parte; las memorias, más apagadas
    {
        int an = Datos.Ancho / 2000 + 1, al = Datos.Alto / 2000 + 1; var g = new float[4 * an * al];
        for (int c = 0; c < Datos.Celdas; c++)
        {
            Tipo t = Datos.Tipos[Datos.CeldaTipo[c]]; if (DeAdorno(t.Nombre)) continue; int[] b = CajaDe(c); int q = ColorDe(c); Color k = q >= 12 ? ColorSeccion[q - 12] : ColorParte[q]; float fza = (t.Unidad < 0 ? 0.42f : 1) * Fuerte(q);
            for (int j = b[1] / 2000; j <= (b[3] - 1) / 2000 && j < al; j++) for (int i = b[0] / 2000; i <= (b[2] - 1) / 2000 && i < an; i++)
            {
                float a = (Math.Min(b[2], 2000 * i + 2000) - Math.Max(b[0], 2000 * i)) / 2000f * (Math.Min(b[3], 2000 * j + 2000) - Math.Max(b[1], 2000 * j)) / 2000f; int p = 4 * (j * an + i);
                g[p] += a * fza * k.R; g[p + 1] += a * fza * k.G; g[p + 2] += a * fza * k.B; g[p + 3] += a * 255;
            }
        }
        var v = new byte[g.Length]; for (int i = 0; i < v.Length; i++) v[i] = (byte)Math.Min(255, g[i]);
        if (foto[BLOQUE] != 0) GL.glDeleteTextures(1, new[] { foto[BLOQUE] }); foto[BLOQUE] = Foto(v, an, al, 0x8058, 0x1908);
    }
    // Con el color de la parte de cada compuerta o con el de su sección del núcleo; si resalta no es -1, las demás se apagan
    public void Colorear(bool porSeccion, int resalta)
    {
        if (PorSeccion == porSeccion && Resalta == resalta) return; bool otros = PorSeccion != porSeccion; PorSeccion = porSeccion; Resalta = resalta; if (otros) HacerBloques(); FotoBloques();
    }
    public int Resalta = -1;
    float Fuerte(int q) { return Resalta < 0 || q == Resalta + (PorSeccion ? 12 : 0) ? 1 : 0.2f; }
    float[] Colores(bool todas)
    {
        var v = new float[96]; for (int i = 0; i < 24; i++) { Color k = i < 12 ? ColorParte[Math.Min(i, 9)] : ColorSeccion[Math.Min(i - 12, 9)]; float f = todas ? 1 : Fuerte(i); v[4 * i] = k.R * f / 255; v[4 * i + 1] = k.G * f / 255; v[4 * i + 2] = k.B * f / 255; v[4 * i + 3] = 1; }
        return v;
    }

    // ---- De qué altura a qué altura va cada capa, en nm, ya con las capas separadas
    static int Nivel(int c) { return c <= POLY || c >= BLOQUE ? 0 : c < TM1 ? (c - M1) / 2 + 1 : (c - TM1) / 2 + 6; }
    public double Piso(int c) { double[] v = Pisos(c); return v[0]; }
    public double Techo(int c) { double[] v = Pisos(c); return v[1]; }
    double[] Pisos(int c)
    {
        switch (c) { case POZO: return Alzadas(-700, -260, 0, 0); case ACTIV: case ACTIV_P: return Alzadas(-250, 0, 0, 0); case POLY: return Alzadas(4, 165, 0, 0); case BLOQUE: return Alzadas(0, 900, 0, 0); case SILICIO: return Alzadas(-30000, -720, 0, 0); }
        if (c == CONT) return Alzadas(0, 930, 0, 1);
        for (int i = 0; i < Datos.Metales.Length; i++)
        {
            Metal m = Datos.Metales[i];
            if (m.Capa == c) return Alzadas(m.Base, m.Base + m.Grueso, i + 1, i + 1);
            if (m.Capa == c - 1) return Alzadas(m.Base + m.Grueso, Datos.Metales[i + 1].Base, i + 1, i + 2);
        }
        throw new Exception("capa " + c);
    }
    double[] Alzadas(double a, double b, int na, int nb) { return new[] { a * Alzado + na * Separa, b * Alzado + nb * Separa }; }

    // Desde y hasta cuántos puntos por micra aparece cada capa como figuras, y su foto se va
    static float[] Aparece(int c) { return c <= POLY ? new[] { 7f, 12 } : c == CONT ? new[] { 10f, 16 } : c == M1 ? new[] { 1.5f, 3 } : c == TM1 || c == TM2 ? new[] { 0.12f, 0.25f } : c == BLOQUE ? new[] { 0.7f, 1.4f } : c == SILICIO ? new[] { 0f, 1e-6f } : c == 14 || c == 16 ? new[] { 1.5f, 3 } : (c & 1) == 0 ? new[] { 4f, 7 } : new[] { 1.2f, 2.4f }; }

    // Lo mismo, para lo que va adentro de una celda o de una memoria: son tantas figuras que se espera a verlas de más cerca
    static float[] De(int c) { return c >= M1 && c <= M5 && (c & 1) == 1 ? new[] { 4f, 8 } : Aparece(c); }
    // A cuántos puntos por micra se ve lo más lejano de una altura, en la pantalla
    double Lejana(double z)
    {
        double m = 1e9, x, y;
        for (int i = 0; i < 4; i++) { if (!AlChip((i & 1) * Ancho, (i >> 1) * Alto, z, out x, out y)) return 0; m = Math.Min(m, 1000 * k / Math.Max(1, APantalla(x, y, z)[2])); }
        return m;
    }

    void Mirar()
    {
        double sg = Math.Sin(C.Giro), cg = Math.Cos(C.Giro), sa = Math.Sin(C.Alza), ca = Math.Cos(C.Alza), l = C.Lejos, f = 1 / Math.Tan(20 * Math.PI / 180), cerca = Math.Max(10, l * 0.02), lejos = l + 1.4e7;
        double[] r = { cg, sg, 0 }, d = { -sg * ca, cg * ca, -sa }, u = { r[1] * d[2] - r[2] * d[1], r[2] * d[0] - r[0] * d[2], r[0] * d[1] - r[1] * d[0] };
        double z = C.Z; for (int i = 0; i < 3; i++) { frente[i] = d[i]; ojo[i] = -l * d[i]; } ojo[2] += z; k = f * Alto / 2;
        double fx = f * Alto / Ancho, a = (lejos + cerca) / (cerca - lejos), b = 2 * lejos * cerca / (cerca - lejos); vp = new float[16];
        for (int i = 0; i < 3; i++) { vp[4 * i] = (float)(fx * r[i]); vp[4 * i + 1] = (float)(f * u[i]); vp[4 * i + 2] = (float)(-a * d[i]); vp[4 * i + 3] = (float)d[i]; }
        double pr = ojo[0] * r[0] + ojo[1] * r[1] + ojo[2] * r[2], pu = ojo[0] * u[0] + ojo[1] * u[1] + ojo[2] * u[2], pd = ojo[0] * d[0] + ojo[1] * d[1] + ojo[2] * d[2];
        vp[12] = (float)(-fx * pr); vp[13] = (float)(-f * pu); vp[14] = (float)(a * pd + b); vp[15] = (float)-pd;
        for (int c = 0; c < CAPAS; c++)
        {
            double[] p = Pisos(c); float[] q = Aparece(c); pisos[4 * c] = (float)p[0]; pisos[4 * c + 1] = (float)p[1]; pisos[4 * c + 2] = q[0]; pisos[4 * c + 3] = q[1];
            float[] w = De(c); Array.Copy(pisos, 4 * c, adentro, 4 * c, 2); adentro[4 * c + 2] = w[0]; adentro[4 * c + 3] = w[1];
            float o = Brillo[c] / 255; tinta[4 * c] = (TINTA[c] >> 16) * o; tinta[4 * c + 1] = (TINTA[c] >> 8 & 255) * o; tinta[4 * c + 2] = (TINTA[c] & 255) * o; tinta[4 * c + 3] = Ver[c];
        }
    }
    // De un punto del chip a la pantalla; en z, a qué distancia queda (negativa, atrás)
    public double[] APantalla(double x, double y, double z)
    {
        double a = x - Math.Round(C.X), b = y - Math.Round(C.Y), w = vp[3] * a + vp[7] * b + vp[11] * z + vp[15];
        return new[] { (0.5 + 0.5 * (vp[0] * a + vp[4] * b + vp[8] * z + vp[12]) / w) * Ancho, (0.5 - 0.5 * (vp[1] * a + vp[5] * b + vp[9] * z + vp[13]) / w) * Alto, w };
    }
    public double PuntosPorMicra(double w) { return 1000 * k / w; }
    // Lo que hay bajo un punto de la pantalla, a la altura z
    public bool AlChip(double px, double py, double z, out double x, out double y)
    {
        double sg = Math.Sin(C.Giro), cg = Math.Cos(C.Giro), sa = Math.Sin(C.Alza), ca = Math.Cos(C.Alza), t = Math.Tan(20 * Math.PI / 180), a = (2 * px / Ancho - 1) * t * Ancho / Alto, b = (1 - 2 * py / Alto) * t;
        double dx = -sg * ca + a * cg - b * sg * sa, dy = cg * ca + a * sg + b * cg * sa, dz = -sa + b * ca, ez = C.Z + C.Lejos * sa, s = (z - ez) / dz;
        x = C.X + C.Lejos * sg * ca + s * dx; y = C.Y - C.Lejos * cg * ca + s * dy; return s > 0;
    }

    void Comun(int p)
    {
        GL.glUseProgram(p); GL.glUniformMatrix4fv(U(p, "VP"), 1, false, vp); GL.glUniform3i(U(p, "centro"), (int)Math.Round(C.X), (int)Math.Round(C.Y), 0); GL.glUniform3f(U(p, "ojo"), (float)ojo[0], (float)ojo[1], (float)ojo[2]); GL.glUniform3f(U(p, "frente"), (float)frente[0], (float)frente[1], (float)frente[2]);
        GL.glUniform1f(U(p, "K"), (float)k); GL.glUniform2f(U(p, "pantalla"), Ancho, Alto); GL.glUniform4fv(U(p, "pisos"), CAPAS, pisos); GL.glUniform4fv(U(p, "tinta"), CAPAS, tinta); GL.glUniform1f(U(p, "apaga"), Apaga);
    }
    double mas;                                          // A cuántos puntos por micra se ve, cuando mucho, el grupo que se está mandando
    const int ORDENES = 1 << 22; int vaOrden; int[] ordenes = new int[1 << 16];
    // Manda a dibujar los grupos que se ven y están bastante cerca; de cada uno, lo que "orden" diga
    void Manda(Lote l, Func<int, float> desde, Func<int, double> alto, Action<int, int[], int> orden)
    {
        int n = 0; double cx = Math.Round(C.X), cy = Math.Round(C.Y);
        for (int g = 0; g < l.Grupos; g++)
        {
            float hace = desde(l.Cuadro[g]); if (hace < 0) continue;
            double x0 = l.Caja[4 * g] - cx, y0 = l.Caja[4 * g + 1] - cy, x1 = l.Caja[4 * g + 2] - cx, y1 = l.Caja[4 * g + 3] - cy, z = alto(l.Cuadro[g]);
            double mx = Math.Max(x0, Math.Min(ojo[0], x1)) - ojo[0], my = Math.Max(y0, Math.Min(ojo[1], y1)) - ojo[1], mz = Math.Min(z - ojo[2], 0), lejos = Math.Sqrt(mx * mx + my * my + mz * mz);
            mas = 1000 * k / Math.Max(1, lejos) * 1.45; if (mas < hace) continue;   // 1.45: a la orilla de la pantalla la profundidad es menor que la distancia
            if (Afuera(x0, y0, x1, y1, Math.Min(-1000, z), z)) continue;
            if (4 * n + 4 > ordenes.Length) Array.Resize(ref ordenes, 2 * ordenes.Length);
            orden(g, ordenes, 4 * n); if (ordenes[4 * n] > 0 && ordenes[4 * n + 1] > 0) { Pintadas += ordenes[4 * n] / 18 * ordenes[4 * n + 1]; n++; }
        }
        if (n == 0) return;
        if (vaOrden + 16 * n > ORDENES) vaOrden = 0;     // Una detrás de otra en el mismo lugar: si se cambia el arreglo completo cada vez, la gráfica de Intel ya no dibuja
        GCHandle h = GCHandle.Alloc(ordenes, GCHandleType.Pinned); GL.glBindBuffer(INDIRECTO, bOrdenes); GL.glBufferSubData(INDIRECTO, (IntPtr)vaOrden, (IntPtr)(16 * n), h.AddrOfPinnedObject()); h.Free();
        GL.glMultiDrawArraysIndirect(TRI, (IntPtr)vaOrden, n, 16); vaOrden += 16 * n;
    }
    bool Afuera(double x0, double y0, double x1, double y1, double z0, double z1)
    {
        int a = 0, b = 0, c = 0, d = 0, e = 0;
        for (int i = 0; i < 8; i++)
        {
            double x = (i & 1) == 0 ? x0 : x1, y = (i & 2) == 0 ? y0 : y1, z = (i & 4) == 0 ? z0 : z1, X = vp[0] * x + vp[4] * y + vp[8] * z + vp[12], Y = vp[1] * x + vp[5] * y + vp[9] * z + vp[13], W = vp[3] * x + vp[7] * y + vp[11] * z + vp[15];
            if (X < -W) a++; if (X > W) b++; if (Y < -W) c++; if (Y > W) d++; if (W < 0) e++;
        }
        return a == 8 || b == 8 || c == 8 || d == 8 || e == 8;
    }

    float Ultima(int u) { float m = 1e9f; for (int i = uIni[u]; i < uIni[u + 1]; i++) { int c = figuraCapa[i]; if (Ver[c] > 0.02f) m = Math.Min(m, De(c)[0]); } return m == 1e9f ? -1 : m; }
    byte[] figuraCapa; float[] desdeUnidad;

    void Solidos(int pc, int pu, int pb, bool abajo)
    {
        if (abajo)
        {
            if (Ver[BLOQUE] > 0.02f)
            {
                Comun(pb); GL.glUniform2f(U(pb, "sale"), 7, 12); GL.glUniform4fv(U(pb, "colores"), 24, Colores(false)); GL.glBindVertexArray(vBloques);
                Manda(bloques, delegate { return 0.7f; }, delegate { return pisos[4 * BLOQUE + 1]; }, delegate(int g, int[] o, int i) { o[i] = 18; o[i + 1] = bloques.N[g]; o[i + 2] = 0; o[i + 3] = bloques.Ini[g]; });
            }
            Comun(pu); GL.glUniform4fv(U(pu, "pisos"), CAPAS, adentro); GL.glUniform1ui(U(pu, "clase"), 0x40000000); GL.glBindBufferBase(SSBO, 1, bFiguras); GL.glBindVertexArray(vUnidades); Unidad(unidades);
            return;
        }
        Comun(pc); GL.glBindBufferBase(SSBO, 0, bCajas); GL.glBindVertexArray(vVacio);
        Manda(cajas, delegate(int c) { return Ver[c] > 0.02f ? Aparece(c)[0] : -1; }, delegate(int c) { return pisos[4 * c + 1]; }, delegate(int g, int[] o, int i) { o[i] = 18 * cajas.N[g]; o[i + 1] = 1; o[i + 2] = 18 * cajas.Ini[g]; o[i + 3] = 0; });
        Comun(pu); GL.glUniform4fv(U(pu, "pisos"), CAPAS, adentro); GL.glUniform1ui(U(pu, "clase"), 0xC0000000); GL.glBindBufferBase(SSBO, 1, bFiguras); GL.glBindVertexArray(vVias); Unidad(vias);
    }
    // De una unidad, desde la primera hasta la última que se ven a esa distancia
    void Cuales(int u, double mas, out int a, out int b)
    {
        a = uIni[u]; b = uIni[u + 1]; while (a < b && !Toca(figuraCapa[a], mas)) a++; while (b > a && !Toca(figuraCapa[b - 1], mas)) b--;
    }
    bool Toca(int c, double mas) { return tinta[4 * c + 3] > 0.02f && adentro[4 * c + 2] < mas; }
    void Unidad(Lote l)
    {
        double alto = pisos[4 * TM2 + 1];
        Manda(l, delegate(int u) { return desdeUnidad[u]; }, delegate { return alto; }, delegate(int g, int[] o, int i) { int u = l.Cuadro[g], a, b; Cuales(u, mas, out a, out b); o[i] = 18 * (b - a); o[i + 1] = l.N[g]; o[i + 2] = 18 * a; o[i + 3] = l.Ini[g]; });
    }
    void Planos(int[] cuales)
    {
        Comun(pPlano);  GL.glBindVertexArray(vVacio); GL.glEnable(0x0BE2); GL.glBlendFunc(1, 0x0303); GL.glDepthMask(false);
        foreach (int c in cuales)
        {
            if (Ver[c] < 0.02f) continue; float[] q = Aparece(c), r = c == BLOQUE ? new[] { 0.7f, 1.4f } : De(c); if (Lejana(pisos[4 * c + 1]) > Math.Max(q[1], r[1])) continue;
            Color t = ColorCapa(c); float s = c <= POLY ? 0.75f : 0.9f; int lado = c == BLOQUE ? 2000 : PASO; GL.glUniform2f(U(pPlano, "dado"), (Datos.Ancho / lado + 1) * lado, (Datos.Alto / lado + 1) * lado);
            GL.glBindTexture(T2D, foto[c]); GL.glUniform4f(U(pPlano, "tono"), t.R * Brillo[c] / 255, t.G * Brillo[c] / 255, t.B * Brillo[c] / 255, Ver[c] * s); GL.glUniform4f(U(pPlano, "sale"), q[0], q[1], r[0], r[1]); GL.glUniform1i(U(pPlano, "entera"), c == BLOQUE ? 1 : 0); GL.glUniform1f(U(pPlano, "alto"), pisos[4 * c + 1]); GL.glDrawArrays(5, 0, 4);
        }
        GL.glDepthMask(true); GL.glDisable(0x0BE2);
    }

    void Lienzos()
    {
        if (fw == Ancho && fh == Alto) return;
        if (fbo != 0) { GL.glDeleteFramebuffers(2, new[] { fbo, fboId }); GL.glDeleteRenderbuffers(4, new[] { fboColor, fboFondo, idColor, idFondo }); }
        fw = Ancho; fh = Alto; fbo = GL.Uno1(GL.glGenFramebuffers); fboId = GL.Uno1(GL.glGenFramebuffers); fboColor = GL.Uno1(GL.glGenRenderbuffers); fboFondo = GL.Uno1(GL.glGenRenderbuffers); idColor = GL.Uno1(GL.glGenRenderbuffers); idFondo = GL.Uno1(GL.glGenRenderbuffers);
        GL.glBindRenderbuffer(RB, fboColor); GL.glRenderbufferStorageMultisample(RB, 4, 0x8058, fw, fh); GL.glBindRenderbuffer(RB, fboFondo); GL.glRenderbufferStorageMultisample(RB, 4, 0x8CAC, fw, fh);
        GL.glBindRenderbuffer(RB, idColor); GL.glRenderbufferStorage(RB, 0x8236, fw, fh); GL.glBindRenderbuffer(RB, idFondo); GL.glRenderbufferStorage(RB, 0x8CAC, fw, fh);
        GL.glBindFramebuffer(FB, fbo); GL.glFramebufferRenderbuffer(FB, 0x8CE0, RB, fboColor); GL.glFramebufferRenderbuffer(FB, 0x8D00, RB, fboFondo); GL.glBindFramebuffer(FB, fboId); GL.glFramebufferRenderbuffer(FB, 0x8CE0, RB, idColor); GL.glFramebufferRenderbuffer(FB, 0x8D00, RB, idFondo);
    }
    void Antes()
    {
        Mirar(); Lienzos(); Pintadas = 0;
        for (int u = 0; u < desdeUnidad.Length; u++) desdeUnidad[u] = Ultima(u);
        GL.glViewport(0, 0, Ancho, Alto);
    }

    public void Dibujar()
    {
        Antes(); GL.glBindFramebuffer(FB, fbo); GL.glClearColor(0.031f, 0.039f, 0.063f, 1); GL.glClear(0x4100); GL.glEnable(0x0B71); GL.glEnable(0x809D); GL.glEnable(0x809E);
        GL.glDisable(0x809E); GL.glDisable(0x0B71); Silicio(); GL.glEnable(0x0B71);
        Planos(new[] { BLOQUE, ACTIV, POLY }); GL.glEnable(0x809E); Solidos(pCajas, pUnidades, pBloques, true); GL.glDisable(0x809E);
        Planos(new[] { M1, M2, M3, M4, M5, TM1, TM2 }); GL.glEnable(0x809E); Solidos(pCajas, pUnidades, pBloques, false); GL.glDisable(0x809E);
        if (luces > 0)
        {
            Comun(pLuz); GL.glUniform1f(U(pLuz, "T"), T); double ppm = PuntosPorMicra(C.Lejos), cerca = Math.Max(0, Math.Min(1, Math.Log(ppm / 0.9) / Math.Log(6))); GL.glUniform1f(U(pLuz, "halo"), (float)(1.4 + 3.6 * cerca)); GL.glUniform1f(U(pLuz, "lejos"), (float)(1 - cerca)); GL.glUniform4fv(U(pLuz, "colores"), 24, Colores(true)); GL.glUniform1f(U(pLuz, "cola"), Cola); GL.glUniform1f(U(pLuz, "fuerza"), Fuerza); GL.glBindBufferBase(SSBO, 2, bLuz); GL.glBindVertexArray(vVacio);
            GL.glDisable(0x0B71); GL.glEnable(0x0BE2); GL.glBlendEquation(0x8008); GL.glDrawArrays(TRI, 0, 6 * luces); GL.glBlendEquation(0x8006); GL.glDisable(0x0BE2); GL.glEnable(0x0B71);
        }
    }
    void Silicio()                                       // El pedazo de silicio, debajo de todo
    {
        Comun(pCajas); int b = GL.Uno1(GL.glGenBuffers); GL.Sube(SSBO, b, new[] { 0, 0, Datos.Ancho, Datos.Alto, SILICIO }, 20, FIJO); GL.glBindBufferBase(SSBO, 0, b); GL.glBindVertexArray(vVacio); GL.glDrawArrays(TRI, 6, 12); GL.glDrawArrays(TRI, 0, 6); GL.glDeleteBuffers(1, new[] { b });
    }

    // Las letras van al final, ya sobre la imagen terminada. Cada letrero se pinta una vez y se guarda
    class Letrero { public int Foto, W, H; }
    readonly Dictionary<string, Letrero> letreros = new Dictionary<string, Letrero>();
    public void AlMonitor(int destino) { GL.glBindFramebuffer(0x8CA8, fbo); GL.glBindFramebuffer(0x8CA9, destino); GL.glBlitFramebuffer(0, 0, Ancho, Alto, 0, 0, Ancho, Alto, 0x4000, 0x2600); GL.glBindFramebuffer(FB, destino); }
    public void Letras(string s, double x, double y, float fuerza, Color c, float tam, bool caja)
    {
        string llave = tam + "|" + c.ToArgb() + "|" + caja + "|" + s; Letrero l;
        if (!letreros.TryGetValue(llave, out l))
        {
            if (letreros.Count > 600) { foreach (Letrero v in letreros.Values) GL.glDeleteTextures(1, new[] { v.Foto }); letreros.Clear(); }
            using (var fu = new Font("Segoe UI Semibold", tam, GraphicsUnit.Pixel)) using (var m = new Bitmap(1, 1)) using (var gm = Graphics.FromImage(m))
            {
                SizeF t = gm.MeasureString(s, fu); l = new Letrero { W = (int)t.Width + 10, H = (int)t.Height + 6 };
                using (var b = new Bitmap(l.W, l.H, PixelFormat.Format32bppPArgb)) using (var g = Graphics.FromImage(b)) using (var p = new SolidBrush(c))
                {
                    g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit; g.SmoothingMode = SmoothingMode.AntiAlias;
                    if (caja) using (var f = new SolidBrush(Color.FromArgb(200, 12, 16, 26))) g.FillRectangle(f, 0, 0, l.W, l.H);
                    g.DrawString(s, fu, p, 5, 3); BitmapData d = b.LockBits(new Rectangle(0, 0, l.W, l.H), ImageLockMode.ReadOnly, PixelFormat.Format32bppPArgb);
                    l.Foto = GL.Textura(); GL.glBindTexture(T2D, l.Foto); GL.glTexStorage2D(T2D, 1, 0x8058, l.W, l.H); GL.glTexSubImage2D(T2D, 0, 0, 0, l.W, l.H, 0x80E1, 0x1401, d.Scan0); GL.glTexParameteri(T2D, 0x2801, 0x2600); GL.glTexParameteri(T2D, 0x2800, 0x2600); b.UnlockBits(d);
                }
            }
            letreros[llave] = l;
        }
        double x0 = Math.Round(x - l.W / 2.0), y0 = Math.Round(y - l.H / 2.0); GL.glUseProgram(pLetras); GL.glBindVertexArray(vVacio); GL.glDisable(0x0B71); GL.glEnable(0x0BE2); GL.glBlendFunc(1, 0x0303); GL.glBindTexture(T2D, l.Foto);
        GL.glUniform1f(U(pLetras, "fuerza"), fuerza); GL.glUniform4f(U(pLetras, "donde"), (float)(2 * x0 / Ancho - 1), (float)(1 - 2 * y0 / Alto), (float)(2 * (x0 + l.W) / Ancho - 1), (float)(1 - 2 * (y0 + l.H) / Alto)); GL.glDrawArrays(5, 0, 4); GL.glDisable(0x0BE2); GL.glEnable(0x0B71);
    }

    public void Luces(int[] v, int n) { luces = n; if (n > 0) GL.Sube(SSBO, bLuz, v, 36 * n, SEGUIDO); }

    // Qué hay en un punto de la pantalla: 0, nada; los dos bits de arriba, si es celda (1), cable (2) o vía (3); luego la capa y cuál
    public uint Cual(int x, int y)
    {
        Antes(); GL.glBindFramebuffer(FB, fboId); GL.glClearBufferuiv(0x1800, 0, new uint[4]); GL.glClear(0x100); GL.glEnable(0x0B71);
        Solidos(pCajasId, pUnidadesId, pBloquesId, true); Solidos(pCajasId, pUnidadesId, pBloquesId, false);
        const int R = 4, L = 2 * R + 1; var v = new uint[L * L]; GL.glReadBuffer(0x8CE0); GL.glReadPixels(x - R, Alto - 1 - y - R, L, L, 0x8D94, 0x1405, v); uint r = 0; int d = 99;
        for (int j = -R; j <= R; j++) for (int i = -R; i <= R; i++) if (v[(j + R) * L + i + R] != 0 && i * i + j * j < d) { d = i * i + j * j; r = v[(j + R) * L + i + R]; }
        return r;
    }

    public Bitmap Retrato()
    {
        var b = new Bitmap(Ancho, Alto, PixelFormat.Format24bppRgb); var v = new byte[4 * Ancho * Alto]; GL.glPixelStorei(0x0D05, 4); GL.glReadBuffer(0x0405); GL.glReadPixels(0, 0, Ancho, Alto, 0x80E1, 0x1401, v);
        BitmapData d = b.LockBits(new Rectangle(0, 0, Ancho, Alto), ImageLockMode.WriteOnly, PixelFormat.Format32bppRgb); for (int y = 0; y < Alto; y++) Marshal.Copy(v, 4 * Ancho * (Alto - 1 - y), d.Scan0 + y * d.Stride, 4 * Ancho); b.UnlockBits(d); return b;
    }
}
