// Datos: lo que dejó empacar.py, que va dentro del programa: compuertas, figuras, cables y tiempos del chip de verdad.
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Text;

class Tipo { public string Nombre, Clase; public int Ancho, Alto, Unidad; public string[] Pines; public Dictionary<string, string> Da = new Dictionary<string, string>(); }
class Metal { public int Capa, Ancho, Base, Grueso; }

static class Datos
{
    static readonly Dictionary<string, object> todo = new Dictionary<string, object>();
    public static int[] N(string n) { return (int[])todo[n]; }
    public static byte[] B(string n) { return (byte[])todo[n]; }
    public static string[] T(string n) { return (string[])todo[n]; }

    public static void Soltar() { foreach (string n in new[] { "f_x", "f_y", "f_w", "f_h", "f_capa", "c_x", "c_y" }) todo.Remove(n); }   // Ya están en la tarjeta o en otro lado

    public static Tipo[] Tipos;
    public static Metal[] Metales;
    public static string[] Capas, Partes, Secciones, NombreCelda, NombreRed;
    public static int[] CeldaTipo, CeldaX, CeldaY, PrimerPin, PinRed, QuienManda;   // Desde dónde están los pines de cada celda; de cada pin, su cable; de cada cable, la celda que lo maneja
    public static byte[] CeldaOri, CeldaParte, CeldaSeccion;
    public static int Ancho, Alto, Redes, Celdas;

    public static Stream Recurso(string n) { return File.Exists(n) ? File.OpenRead(n) : typeof(Datos).Assembly.GetManifestResourceStream(n); }

    public static void Leer()
    {
        var m = new MemoryStream();
        using (var z = new DeflateStream(Recurso("chip.dat"), CompressionMode.Decompress)) z.CopyTo(m);
        byte[] b = m.GetBuffer(); int fin = (int)m.Length;
        for (int p = 0; p < fin; )
        {
            string n = Encoding.ASCII.GetString(b, p + 1, b[p]); p += 1 + b[p];
            int que = b[p], k = BitConverter.ToInt32(b, p + 1), largo = BitConverter.ToInt32(b, p + 5); p += 9;
            if (que == 2) todo[n] = Encoding.UTF8.GetString(b, p, largo).Split('\n');
            else if (que == 1) { var v = new byte[k]; Buffer.BlockCopy(b, p, v, 0, k); todo[n] = v; }
            else
            {
                var v = new int[k]; int a = 0;
                for (int i = 0; i < k; i++)
                {
                    uint u = (uint)(b[p + i] | b[p + k + i] << 8 | b[p + 2 * k + i] << 16 | b[p + 3 * k + i] << 24);
                    a += (int)(u >> 1) ^ -(int)(u & 1); v[i] = a;
                }
                todo[n] = v;
            }
            p += largo;
        }
        Capas = T("capas"); Partes = T("partes"); Secciones = T("secciones"); NombreCelda = T("c_nombre"); NombreRed = T("r_nombre");
        CeldaTipo = N("c_tipo"); CeldaX = N("c_x"); CeldaY = N("c_y"); CeldaOri = B("c_ori"); CeldaParte = B("c_parte"); CeldaSeccion = B("c_secc"); PinRed = N("p_red");
        Ancho = N("dado")[0]; Alto = N("dado")[1]; Redes = NombreRed.Length; Celdas = CeldaTipo.Length;
        Tipos = Array.ConvertAll(T("tipos"), delegate(string l)
        {
            string[] q = l.Split('|'), d = q[5].Split(';');
            var t = new Tipo { Nombre = q[0], Ancho = int.Parse(q[1]), Alto = int.Parse(q[2]), Unidad = int.Parse(q[3]), Pines = q[4] == "" ? new string[0] : q[4].Split(','), Clase = d[0] };
            for (int i = 1; i < d.Length; i++) { int s = d[i].IndexOf('='); t.Da[d[i].Substring(0, s)] = d[i].Substring(s + 1); }
            return t;
        });
        Metales = Array.ConvertAll(T("metales"), delegate(string l) { int[] v = Array.ConvertAll(l.Split(' '), int.Parse); return new Metal { Capa = v[0], Ancho = v[1], Base = v[2], Grueso = v[3] }; });
        PrimerPin = new int[Celdas + 1];
        for (int c = 0; c < Celdas; c++) PrimerPin[c + 1] = PrimerPin[c] + Tipos[CeldaTipo[c]].Pines.Length;
        QuienManda = new int[Redes]; for (int r = 0; r < Redes; r++) QuienManda[r] = -1;
        for (int c = 0; c < Celdas; c++) { Tipo t = Tipos[CeldaTipo[c]]; for (int i = 0; i < t.Pines.Length; i++) if (PinRed[PrimerPin[c] + i] >= 0 && Sale(t, t.Pines[i])) QuienManda[PinRed[PrimerPin[c] + i]] = c; }
    }

    public static bool Sale(Tipo t, string pin) { return t.Da.ContainsKey(pin) || pin.Contains("DOUT") || pin == "p2c"; }

    // Un punto de la celda, ya en su lugar: girado y, de la 4 en adelante, en espejo antes de girar
    public static void Poner(int ori, ref int x, ref int y)
    {
        int a = ori > 3 ? -x : x, b = y;
        switch (ori & 3) { case 0: x = a; y = b; break; case 1: x = -b; y = a; break; case 2: x = -a; y = -b; break; default: x = b; y = -a; break; }
    }
}
