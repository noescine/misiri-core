// Rendimiento: mide en la placa los programas que exigen al núcleo o a gpu, en tres grupos. Sus .hex del
// repositorio van dentro de MISIRI.exe: no hace falta compilador y se mide siempre el mismo programa. Se cargan uno
// tras otro en la FPGA; los ciclos los cuenta ahí el propio programa, con mcycle, y la PC toma el tiempo total.
using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

static class Rendimiento
{
    public static readonly string[] GRUPOS = { "Cálculo", "2D", "3D" };
    // Nombre del programa, qué exige, su grupo, el último renglón que imprime y los demás de su resumen
    static readonly string[][] Programas = {
        new[] { "pi",        "1,000 dígitos de π: enteros, multiplicar y dividir", "Cálculo", @"^\d+ digitos en", null },
        new[] { "sha256",    "prueba de trabajo con SHA-256: operaciones de bits", "Cálculo", @"^\d+ hashes en", null },
        new[] { "matrices",  "matrices de 4 × 4 a 64 × 64, enteros y float", "Cálculo", "^De uno en uno", @"^\s*(N|64)\s" },
        new[] { "flops",     "MFLOP/s de cada instrucción y de cuentas de verdad", "Cálculo", "^Otras cuentas", @"^\s+\d+\.\d\s" },
        new[] { "fractal",   "Mandelbrot 1920 × 1080, en punto fijo", "2D", "^Dibujo", "^Mandelbrot" },
        new[] { "vida",      "300 generaciones del juego de la vida, de 640 × 352", "2D", @"^\d+ generaciones de", null },
        new[] { "video",     "900 cuadros: plasma, toro de alambre y 1,800 sprites", "2D", "^3 escenas", "escena  .*|^(plasma|toro|1,800 mariposas)" },
        new[] { "gpu",       "300 cuadros de 512 pelotas que copia gpu", "2D", "^300 cuadros", "^(ciclos|llenar|copiar)" },
        new[] { "raytracer", "cinco esferas con sombras y reflejos, 1920 × 1080", "3D", "^Dibujo", "^Raytracer" },
        new[] { "laberinto", "600 cuadros de paredes, piso y techo con textura", "3D", "^y gpu", "^(laberinto|Un cuadro)" },
        new[] { "anillos",   "600 cuadros de 3,072 triángulos con luz", "3D", "^y gpu", "^(anillos|Un cuadro)" },
    };
    public static string[][] De(string grupo) { return Programas.Where(p => grupo == null || p[2] == grupo).ToArray(); }    // null: todos
    const string COLUMNAS = "{0,-11} {1,-52} {2}";
    public static readonly string TITULO = string.Format(COLUMNAS, "Programa", "Qué exige", "Tiempo");

    public class Medida { public string Resumen, Error; public double Segundos; }    // Error, null: terminó

    // Los renglones que importan de lo que imprimió; null si todavía no llega al último
    public static string Resumen(string[] programa, string dicho)
    {
        string[] lineas = dicho.Substring(dicho.LastIndexOf('\f') + 1)               // \f borra lo de antes, como en la pantalla
                               .Split('\n').Select(l => l.TrimEnd()).Where(l => l != "").ToArray();
        if (lineas.Length == 0 || !Regex.IsMatch(lineas.Last(), programa[3])) return null;
        // El renglón, desde lo que importa: puede venir pegado a otra cosa
        return string.Join("\n", lineas.Select(l => l == lineas.Last() ? l : programa[4] != null && Regex.IsMatch(l, programa[4]) ? l.Substring(Regex.Match(l, programa[4]).Index) : null)
                                       .Where(l => l != null));
    }

    // Carga un programa en la placa y lee lo que imprime hasta que termina; llego() recibe cada pedazo
    public static Medida Medir(Canal c, string[] programa, Func<bool> detener, Action<string> llego)
    {
        var r = new Medida { Error = Placa.Cargar(c, Compilador.Palabras(Compilador.Recurso("hex/" + programa[0] + ".hex")), null) };
        if (r.Error != null) return r;
        var dicho = new StringBuilder();
        var reloj = Stopwatch.StartNew();
        long ultimo = 0;
        try
        {
            c.Write("\r\n");                             // Un Enter: los que preguntan algo toman lo de siempre
            while (true)
            {
                string t = c.ReadExisting();
                if (t != "") { dicho.Append(t); ultimo = reloj.ElapsedMilliseconds; llego(t); }
                long callada = reloj.ElapsedMilliseconds - ultimo;
                r.Segundos = ultimo / 1000.0;
                if (callada > 300 && (r.Resumen = Resumen(programa, dicho.ToString())) != null) return r;
                if (detener()) { r.Error = "detenido"; return r; }
                if (callada > 20000) { r.Error = programa[0] + " no terminó: 20 s sin imprimir. ¿La placa tiene el circuito de esta versión?"; return r; }
                Thread.Sleep(5);
            }
        }
        catch (Exception e)
        {
            if (!(e is IOException || e is InvalidOperationException || e is UnauthorizedAccessException || e is TimeoutException)) throw;
            r.Error = "Se perdió la conexión con la placa en " + c.PortName + ".";
            return r;
        }
    }

    public static string Fila(string[] programa, Medida r)
    {
        return string.Format(COLUMNAS, programa[0], programa[1], r.Error != null ? "no terminó" : r.Segundos.ToString("0.00") + " s") + "\n";
    }
    public static string Dicho(Medida r) { return r.Resumen == null ? "" : string.Concat(r.Resumen.Split('\n').Select(l => "            " + l + "\n")); }
}
