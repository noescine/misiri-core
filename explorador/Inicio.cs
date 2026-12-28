// Inicio: abre la ventana. Con --probar comprueba todo sin que nadie toque nada; con --fotos carpeta, guarda cómo se ve cada parada.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

static class Inicio
{
    [DllImport("kernel32.dll")] static extern bool AttachConsole(int p);
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    static int mal;
    static void Memoria(string que) { var p = System.Diagnostics.Process.GetCurrentProcess(); Console.WriteLine("memoria {0}: {1} MB, {2} propios, {3} de C#, {4} cuando más", que, p.WorkingSet64 >> 20, p.PrivateMemorySize64 >> 20, GC.GetTotalMemory(false) >> 20, p.PeakWorkingSet64 >> 20); }
    static void Es(string que, bool si) { if (!si) mal++; Console.WriteLine((si ? "bien  " : "MAL   ") + que); }

    [STAThread]
    static int Main(string[] a)
    {
        SetProcessDPIAware(); Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
        Thread.CurrentThread.CurrentCulture = CultureInfo.DefaultThreadCurrentCulture = (CultureInfo)new CultureInfo("es-MX").Clone();
        if (a.Length == 0) { Application.Run(new Ventana { Guiar = true }); return 0; }
        AttachConsole(-1); try { Console.OutputEncoding = System.Text.Encoding.UTF8; } catch (IOException) { } var w = System.Diagnostics.Stopwatch.StartNew(); var v = new Ventana(); v.Show(); while (!v.Lista) { if (v.IsDisposed) return 1; Application.DoEvents(); Thread.Sleep(10); }
        Console.WriteLine("abrió en " + w.ElapsedMilliseconds + " ms"); Memoria("al abrir"); if (a[0] == "--probar") Probar(v); else if (a[0] == "--fotos" && a.Length > 1) Fotos(v, a[1]); else { Console.WriteLine("--probar o --fotos carpeta"); return 2; }
        v.Close(); if (a[0] == "--probar") Console.WriteLine(mal == 0 ? "Todo bien" : mal + " mal"); return mal == 0 ? 0 : 1;
    }

    static void Probar(Ventana v)
    {
        Es("el chip: " + Datos.Celdas + " celdas y " + Datos.Redes + " señales", Datos.Celdas > 200000 && Datos.Redes > 90000); int feas = 0;
        for (int i = 0; i < v.Paradas; i++) { v.APara(i); using (Bitmap b = v.Foto()) if (Claro(b) < 6) { feas++; Console.WriteLine("  la parada " + i + " sale vacía"); } } Es(v.Paradas + " paradas del recorrido, y todas muestran algo", feas == 0);
        string textos = string.Concat(Guia.Recorrido().ConvertAll(delegate(Parada u) { return u.Texto; })); Es("los números del recorrido son los publicados", Array.TrueForAll(new[] { "95,736 compuertas", "23 memorias", "10.6 millones", "1.87 metros", "2.53 metros", "0.66 metros", "0.73 metros", "Las patas son 152" }, textos.Contains));
        bool encima = false; var hilo = new Thread(delegate() { var z0 = new Random(7); for (int i = 0; i < 100000; i++) { var l = new List<double[]>(); double h = 8 + 12 * z0.NextDouble(); for (int j = 0; j < 12; j++) { double x = 900 * z0.NextDouble(), w = 40 + 60 * z0.NextDouble(), y = Ventana.Lugar(l, x, 700 * z0.NextDouble(), w, h); for (int k = 0; k < j; k++) if (Math.Abs(l[k][0] - x) < l[k][2] + w && Math.Abs(l[k][1] - y) < 2 * h) encima = true; } } }) { IsBackground = true }; hilo.Start();
        Es("los letreros encuentran lugar sin encimarse, en 100,000 acomodos", hilo.Join(20000) && !encima); Es("OpenGL no se queja", GL.glGetError() == 0); int c = Array.FindIndex(Datos.NombreCelda, delegate(string n) { return n.EndsWith("u_programa"); });
        v.ACelda(c); Es("una celda dice qué es y con quién está conectada", v.Dice.Contains("8,192 renglones de 32 bits") && v.Enlaces > 60); int r = Array.FindIndex(Datos.NombreRed, delegate(string n) { return n.EndsWith("u_core.u_alu.sum[31]"); });
        v.ASenal(r); Es("una señal dice por dónde va", v.Dice.Contains("vías") && v.Enlaces > 1); v.ABuscar("regs[10]"); Es("buscar encuentra", v.Enlaces >= 32); v.ABuscar("no existe"); Es("y lo que no hay, lo dice", v.Enlaces == 0 && v.Dice.Contains("No hay"));
        v.AVista(Guia.A(2045000, 1600000, 900, 0, 70), -1, 0); using (v.Foto()) { } double[] p = v.Debajo(300, 200); v.Raton("rueda", MouseButtons.None, 300, 200); double[] q2 = v.Debajo(300, 200); Es("la rueda acerca, y lo que está bajo el ratón ahí se queda", q2[2] < p[2] * 0.9 && Cerca(p, q2, 2000));
        const MouseButtons I = MouseButtons.Left, D = MouseButtons.Right; v.Raton("baja", I, 300, 200); v.Raton("mueve", I, 360, 260); v.Raton("mueve", I, 500, 330); p = v.Debajo(500, 330); v.Raton("sube", I, 500, 330); Es("arrastrar lleva al chip con el ratón", Cerca(p, q2, 2000)); v.Raton("baja", D, 500, 330); v.Raton("mueve", D, 600, 300); v.Raton("sube", D, 600, 300); q2 = v.Debajo(9, 9); Es("el derecho gira", Math.Abs(q2[3]) > 0.3 && q2[4] < p[4]);
        int nand = Array.FindIndex(Datos.CeldaTipo, delegate(int t) { return Datos.Tipos[t].Nombre == "sg13g2_nand2_1"; }); int[] caja = Escena.CajaDe(nand); v.AVista(Guia.A((caja[0] + caja[2]) / 2.0, (caja[1] + caja[3]) / 2.0, 8, 0, 90), Escena.M1, 0); using (Bitmap b = v.Foto()) { v.Raton("baja", I, b.Width / 2, b.Height / 2); v.Raton("sube", I, b.Width / 2, b.Height / 2); } Es("un clic dice en qué compuerta fue", v.Dice.Contains(Datos.NombreCelda[nand]));
        Memoria("tras el recorrido"); Es("la suma", v.ACuenta("25", 0, "17") && v.Resultado == "25 + 17 = 42"); Es("la resta", v.ACuenta("17", 1, "25") && v.Resultado == "17 - 25 = -8"); Es("la multiplicación", v.ACuenta("-1234", 2, "5678") && v.Resultado == "-1,234 × 5,678 = -7,006,652"); Es("la división", v.ACuenta("1000", 3, "7") && v.Resultado == "1,000 ÷ 7 = 142"); v.AlTiempo(2.3 * Cuenta.CICLO, true); using (Bitmap b = v.Foto()) Es("se ven las luces", Claro(b) > 6);
        Visita(v); var z = new Random(2026); int malas = 0; uint[] raros = { 0, 1, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF }; const int N = 240;
        for (int i = 0; i < N; i++) { Operacion o = Cuenta.Operaciones[i & 3]; uint x = i < 100 ? raros[i / 4 % 5] : (uint)z.Next() * 2 + (uint)(i & 1), y = i < 100 ? raros[i / 20] : i % 3 == 0 ? (uint)z.Next(1, 1000) : (uint)z.Next() * 2 + 1, q; Cuenta.Correr(o, x, y, out q); if (q != o.Da(x, y)) { malas++; Console.WriteLine("  {0} {1:x} {2:x} da {3:x} y no {4:x}", o.Nombre, x, y, q, o.Da(x, y)); } }
        Es(N + " cuentas en las compuertas del chip dan lo mismo que la PC", malas == 0); Memoria("al final");
    }
    static void Visita(Ventana v)                        // Que explique todo, que no tape lo que explica y que note cuando uno lo prueba
    {
        const MouseButtons I = MouseButtons.Left, D = MouseButtons.Right; var falta = new List<Control>(); Action<Control> junta = null; junta = delegate(Control q) { foreach (Control c in q.Controls) { if (c is Button || c is TextBoxBase || c is ListBox || c is Barra || c is CheckBox || c is ComboBox || c is Linea || c is Lienzo || c is ToolStrip) falta.Add(c); else junta(c); } }; junta(v);
        int todos = falta.Count; string mal2 = ""; Rectangle casa = v.RectangleToScreen(v.ClientRectangle); casa.Inflate(8, 8); Func<Control, Rectangle> de = delegate(Control c) { return c.RectangleToScreen(new Rectangle(Point.Empty, c.Size)); };
        for (int i = 0; i < v.Visitas; i++)
        {
            v.AVisita(i); Rectangle m = v.Marcado, g = v.DondeGlobo; falta.RemoveAll(delegate(Control c) { return c.Visible && m.Contains(de(c)); });
            if (!casa.Contains(g) || !m.IsEmpty && !casa.Contains(m) || m.IntersectsWith(g) && m.Width * 2 < casa.Width) mal2 += "\n  " + v.Explica + ": el globo no cabe o tapa lo que explica"; if (v.Pide && v.Hecho) mal2 += "\n  " + v.Explica + ": lo da por hecho antes de probarlo";
            string t = v.Explica; if (t == "Muévete" || t == "Gíralo") { MouseButtons b = t == "Gíralo" ? D : I; v.Raton("baja", b, 700, 500); v.Raton("mueve", b, 760, 540); v.Raton("mueve", b, 860, 600); v.Raton("sube", b, 860, 600); } else if (t == "Acércate") for (int j = 0; j < 5; j++) v.Raton("rueda", MouseButtons.None, 700, 500); else if (t == "Pregúntale qué es") { v.Raton("baja", I, 700, 450); v.Raton("sube", I, 700, 450); } else continue;
            if (!v.Hecho) mal2 += "\n  " + t + ": no nota que ya se probó";
        }
        v.AlFinal(); foreach (Control c in falta) mal2 += "\n  sin explicar: " + c.GetType().Name + " " + c.Text; Es("la visita, en " + v.Visitas + " paradas, explica las " + todos + " cosas que se pueden tocar" + mal2, mal2 == "");
    }
    static bool Cerca(double[] a, double[] b, double nm) { return Math.Abs(a[0] - b[0]) < nm && Math.Abs(a[1] - b[1]) < nm; }
    static double Claro(Bitmap b) { double s = 0; int n = 0; for (int y = 5; y < b.Height; y += 17) for (int x = 5; x < b.Width; x += 17) { Color c = b.GetPixel(x, y); s += c.R + c.G + c.B; n++; } return s / 3 / n; }

    static void Fotos(Ventana v, string donde)
    {
        Directory.CreateDirectory(donde); for (int i = 0; i < v.Paradas; i++) { v.APara(i); using (Bitmap b = v.Foto()) b.Save(Path.Combine(donde, "parada" + i.ToString("00") + ".png"), ImageFormat.Png); }
        v.ACuenta("25", 0, "17"); foreach (double t in new[] { 0.21, 2.22, 2.27, 2.35, 3.2 }) { v.AlTiempo(t * Cuenta.CICLO, false); var w = System.Diagnostics.Stopwatch.StartNew(); for (int i = 0; i < 5; i++) { v.Pintar(); GL.glFinish(); } Console.WriteLine("{0}: {1:f1} ms por cuadro", t, w.Elapsed.TotalMilliseconds / 5); using (Bitmap b = v.Foto()) b.Save(Path.Combine(donde, "cuenta" + t.ToString("0.00") + ".png"), ImageFormat.Png); }
        Action<string> pantalla = delegate(string n) { v.Activate(); for (int j = 0; j < 30; j++) { Application.DoEvents(); v.Refresh(); Thread.Sleep(10); } using (var b = new Bitmap(v.ClientSize.Width, v.ClientSize.Height)) using (Graphics g = Graphics.FromImage(b)) { g.CopyFromScreen(v.PointToScreen(Point.Empty), Point.Empty, b.Size); b.Save(Path.Combine(donde, n + ".png"), ImageFormat.Png); } };
        for (int i = 0; i < v.Visitas; i++) { v.AVisita(i); pantalla("visita" + i.ToString("00")); } v.AlFinal();
        for (int k = 0; k < 4; k++)                      // Y la ventana completa, como se ve
        {
            if (k == 0) v.APara(1); if (k == 1) v.APara(23); if (k == 2) { v.APara(1); v.AHoja(1); } if (k == 3) { v.ACuenta("25", 2, "17"); v.AlTiempo(2.33 * Cuenta.CICLO, false); }
            pantalla("ventana" + k);
        }
    }
}
