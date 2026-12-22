// Rendimiento: los programas que exigen al núcleo, con el .hex del repositorio dentro de MISIRI.exe (así no
// hace falta compilador y se mide siempre el mismo programa). Corren uno tras otro en el simulador, que cuenta
// los ciclos de la placa, y de cada uno se guarda lo que dijo al terminar.
using System;
using System.Linq;
using System.Text.RegularExpressions;

static class Rendimiento
{
    // Nombre del programa, qué exige y dónde empieza su resumen en lo que imprime (null: el último renglón)
    public static readonly string[][] Programas = {
        new[] { "pi",        "1,000 dígitos de π: enteros, multiplicar y dividir", null },
        new[] { "sha256",    "prueba de trabajo con SHA-256: operaciones de bits", null },
        new[] { "matrices",  "matrices de 4 × 4 a 64 × 64, enteros y float", @"^\s*(N|64)\s" },
        new[] { "fractal",   "Mandelbrot a color, 960 × 540, con la FPU", "^(Calculo|Dibujo)" },
        new[] { "raytracer", "tres esferas con sombras y reflejos, 960 × 540", "^(Calculo|Dibujo)" },
        new[] { "vida",      "929 generaciones del juego de la vida en HDMI1", null },
        new[] { "video",     "270 cuadros: plasma, cubo 3D y 32 sprites", "escena  |^(plasma|cubo|32 sprites|3 escenas)" },
    };
    const string COLUMNAS = "{0,-11} {1,-50} {2,15:N0} {3,15:N0}   {4}";
    public static readonly string TITULO = string.Format(COLUMNAS, "Programa", "Qué exige", "Ciclos", "Instrucciones", "En la placa");

    public class Medida { public string Nombre, Que, Resumen; public long Ciclos, Instrucciones; public bool Bien, Termino; }

    public static bool Es(string nombre) { return Programas.Any(p => p[0] == nombre); }

    // Corre un programa en m hasta que termina o hasta que detener() diga que pare
    public static Medida Medir(Maquina m, string[] programa, Func<bool> detener)
    {
        uint[] w = Compilador.Palabras(Compilador.Recurso("hex/" + programa[0] + ".hex"));
        Array.Clear(m.Rom, 0, m.Rom.Length);
        Array.Copy(w, m.Rom, Math.Min(w.Length, m.Rom.Length));
        m.Reiniciar();
        m.Mandar(new byte[] { 13, 10 });                 // Un Enter: los que preguntan algo toman lo de siempre
        while (!m.Termino && m.Ciclos < 2000000000 && !detener())
            for (int k = 0; k < 10000 && !m.Termino; k++) m.Ciclo();
        string dicho;
        lock (m.Consola) dicho = m.Consola.ToString();
        dicho = dicho.Substring(dicho.LastIndexOf('\f') + 1);                  // \f borra lo de antes, como en la pantalla
        string[] lineas = dicho.Split('\n').Select(l => l.TrimEnd()).Where(l => l.Trim() != "").ToArray();
        string resumen = programa[2] == null ? lineas.LastOrDefault() ?? ""
                       : string.Join("\n", lineas.Where(l => Regex.IsMatch(l, programa[2]))
                                                  .Select(l => l.Substring(Regex.Match(l, programa[2]).Index)));
        return new Medida { Nombre = programa[0], Que = programa[1], Resumen = resumen, Ciclos = m.Ciclos, Instrucciones = m.Instrucciones,
                            Termino = m.Termino, Bien = m.Termino && m.Resultado == 0 };
    }

    public static string Fila(Medida r)
    {
        return string.Format(COLUMNAS, r.Nombre, r.Que, r.Ciclos, r.Instrucciones,
                             !r.Termino ? "no terminó" : !r.Bien ? "falló" : Maquina.Tiempo(r.Ciclos));
    }
    public static string Dicho(Medida r) { return string.Concat(r.Resumen.Split('\n').Select(l => "            " + l + "\n")); }
}
