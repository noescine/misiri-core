// Rendimiento: los programas que exigen al núcleo o a gpu, en tres grupos, con el .hex del repositorio dentro de MISIRI.exe (así no
// hace falta compilador y se mide siempre el mismo programa). Corren uno tras otro en el simulador, que cuenta
// los ciclos de la placa, y de cada uno se guarda lo que dijo al terminar.
using System;
using System.Linq;
using System.Text.RegularExpressions;

static class Rendimiento
{
    public static readonly string[] GRUPOS = { "Cálculo", "2D", "3D" };
    // Nombre del programa, qué exige, dónde empieza su resumen en lo que imprime (null: el último renglón) y su grupo
    static readonly string[][] Programas = {
        new[] { "pi",        "1,000 dígitos de π: enteros, multiplicar y dividir", null, "Cálculo" },
        new[] { "sha256",    "prueba de trabajo con SHA-256: operaciones de bits", null, "Cálculo" },
        new[] { "matrices",  "matrices de 4 × 4 a 64 × 64, enteros y float", @"^\s*(N|64)\s", "Cálculo" },
        new[] { "fractal",   "Mandelbrot 960 × 540: la mitad la copia gpu", "^(Calculo|Dibujo)", "2D" },
        new[] { "vida",      "929 generaciones del juego de la vida", null, "2D" },
        new[] { "video",     "270 cuadros: plasma, cubo de alambre y 32 sprites", "escena  |^(plasma|cubo|32 sprites|3 escenas)", "2D" },
        new[] { "gpu",       "300 cuadros de 48 pelotas que copia gpu", "^(ciclos|llenar|copiar|300 cuadros)", "2D" },
        new[] { "raytracer", "tres esferas con sombras y reflejos", "^(Calculo|Dibujo)", "3D" },
        new[] { "laberinto", "600 cuadros de paredes, piso y techo con textura", "^(laberinto|Un cuadro|y gpu)", "3D" },
        new[] { "anillos",   "600 cuadros de 1,536 triángulos con luz y Z", "^(anillos|Un cuadro|y gpu)", "3D" },
    };
    public static string[][] De(string grupo) { return Programas.Where(p => grupo == null || p[3] == grupo).ToArray(); }    // null: todos
    const string COLUMNAS = "{0,-11} {1,-50} {2,15:N0} {3,15:N0}   {4}";
    public static readonly string TITULO = string.Format(COLUMNAS, "Programa", "Qué exige", "Ciclos", "Instrucciones", "En la placa");

    public class Medida { public string Nombre, Que, Resumen, Grupo; public long Ciclos, Instrucciones; public bool Bien, Termino; }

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
        return new Medida { Nombre = programa[0], Que = programa[1], Grupo = programa[3], Resumen = resumen, Ciclos = m.Ciclos, Instrucciones = m.Instrucciones,
                            Termino = m.Termino, Bien = m.Termino && m.Resultado == 0 };
    }

    public static string Fila(Medida r)
    {
        return string.Format(COLUMNAS, r.Nombre, r.Que, r.Ciclos, r.Instrucciones,
                             !r.Termino ? "no terminó" : !r.Bien ? "falló" : Maquina.Tiempo(r.Ciclos));
    }
    public static string Dicho(Medida r) { return string.Concat(r.Resumen.Split('\n').Select(l => "            " + l + "\n")); }
}
