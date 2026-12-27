// Compilador: convierte un .c o un .S en el .hex que cargan el simulador y Vivado. El trabajo lo
// hace GCC; los archivos de apoyo (arranque.S, enlace.ld, misiri.c y misiri.h) van dentro del .exe.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

class Compilacion
{
    public bool Bien;
    public string Mensajes = "", Listado = "", Hex = "";
    public uint[] Palabras;
    public uint Ram;                                     // Bytes de variables en dmem, sin la pila
}

static class Compilador
{
    static readonly string Carpeta = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MISIRI");
    static readonly string Ajuste = Path.Combine(Carpeta, "compilador.txt");
    static readonly string[] Nombres = { "riscv32-esp-elf-gcc.exe", "riscv-none-elf-gcc.exe", "riscv32-unknown-elf-gcc.exe", "riscv64-unknown-elf-gcc.exe" };
    public const string Descarga = "https://github.com/xpack-dev-tools/riscv-none-elf-gcc-xpack/releases";

    public static void Elegir(string gcc) { Directory.CreateDirectory(Carpeta); File.WriteAllText(Ajuste, gcc); }

    // Donde dijo el usuario, en la variable RISCV_GCC, en el PATH y donde lo instalan ESP-IDF y xPack
    public static string Buscar()
    {
        var lugares = new List<string>();
        if (File.Exists(Ajuste)) lugares.Add(File.ReadAllText(Ajuste).Trim());
        lugares.Add(Environment.GetEnvironmentVariable("RISCV_GCC"));
        foreach (string d in (Environment.GetEnvironmentVariable("PATH") ?? "").Split(';'))
            foreach (string n in Nombres) try { lugares.Add(Path.Combine(d.Trim('"', ' '), n)); } catch (ArgumentException) { }
        string esp = Environment.GetEnvironmentVariable("IDF_TOOLS_PATH") ?? @"C:\Espressif";
        string xpack = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), @"xPacks\@xpack-dev-tools\riscv-none-elf-gcc");
        foreach (string raiz in new[] { Path.Combine(esp, @"tools\riscv32-esp-elf"), xpack })
            if (Directory.Exists(raiz))
                foreach (string n in Nombres)
                    lugares.AddRange(Directory.GetFiles(raiz, n, SearchOption.AllDirectories).OrderByDescending(x => x)
                        .Where(x => Path.GetFileName(Path.GetDirectoryName(x)) == "bin"));
        return lugares.FirstOrDefault(x => !string.IsNullOrEmpty(x) && File.Exists(x));
    }

    public static string Recurso(string nombre)
    {
        using (Stream s = Assembly.GetExecutingAssembly().GetManifestResourceStream(nombre))
        using (var r = new StreamReader(s, Encoding.UTF8)) return r.ReadToEnd();
    }

    public static IEnumerable<string> Ejemplos()
    {
        return Assembly.GetExecutingAssembly().GetManifestResourceNames().Where(n => n.StartsWith("ejemplos/")).OrderBy(n => n);
    }
    public static IEnumerable<string> Pinturas()
    {
        return Assembly.GetExecutingAssembly().GetManifestResourceNames().Where(n => n.StartsWith("dibujos/")).OrderBy(n => n);
    }
    // Qué es un ejemplo: la primera frase de su primer comentario, que empieza con su nombre y dos puntos
    public static string Que(string programa)
    {
        string c = string.Join(" ", programa.Split('\n').TakeWhile(l => l.StartsWith("//") || l.StartsWith("# ")).Select(l => l.TrimStart('/', '#').Trim()));
        string q = Regex.Match(c, @"^\w+: (.+?)(?=(?<!\b[A-Z])\. |: |\.?$)").Groups[1].Value;    // La inicial de un nombre no acaba la frase
        if (q.Length <= 100) return q;
        int coma = q.LastIndexOf(", ", 100);
        return coma > 30 ? q.Substring(0, coma) : q.Substring(0, q.LastIndexOf(' ', 97)) + "...";
    }

    static string Correr(string exe, string argumentos, string carpeta, out int codigo)
    {
        var info = new ProcessStartInfo(exe, argumentos) {
            UseShellExecute = false, CreateNoWindow = true, RedirectStandardError = true, RedirectStandardOutput = true,
            WorkingDirectory = carpeta, StandardOutputEncoding = Encoding.UTF8, StandardErrorEncoding = Encoding.UTF8 };
        using (Process p = Process.Start(info))
        {
            var errores = p.StandardError.ReadToEndAsync();
            string salida = p.StandardOutput.ReadToEnd();
            p.WaitForExit();
            codigo = p.ExitCode;
            return salida + errores.Result;
        }
    }

    static string C(string ruta) { return "\"" + ruta.Replace('\\', '/') + "\""; }

    // La biblioteca de GCC, para dividir enteros de 64 bits y usar double. Solo sirve la que no tenga
    // instrucciones comprimidas; si no hay, el enlazador avisa qué función falta
    static string Biblioteca(string gcc, string carpeta)
    {
        foreach (string arq in new[] { "rv32im", "rv32i", "rv32i_zicsr_zifencei" })
        {
            int codigo;
            string ruta = Correr(gcc, "-march=" + arq + " -mabi=ilp32 -print-libgcc-file-name", carpeta, out codigo).Trim();
            if (codigo == 0 && ruta.Replace('\\', '/').Contains("/" + arq + "/ilp32/")) return " " + C(ruta);
        }
        return "";
    }

    // Para el programa que no cabe en imem: que mida menos, aunque corra más despacio. Las mismas que en scripts/sw/compilar.py
    const string Chico = " -Os -msave-restore -fno-jump-tables -fno-tree-ch -fno-move-loop-invariants";

    // Dos MISIRI abiertos comparten la carpeta de salida: compilan por turnos
    public static Compilacion Compilar(string fuente)
    {
        using (var turno = new Mutex(false, "MISIRI-compilar"))
        {
            try { turno.WaitOne(); } catch (AbandonedMutexException) { }
            try { return Generar(fuente); } finally { turno.ReleaseMutex(); }
        }
    }

    static Compilacion Generar(string fuente)
    {
        var r = new Compilacion();
        string gcc = Buscar();
        if (gcc == null)
        {
            r.Mensajes = "No encontré un compilador de RISC-V. Descarga riscv-none-elf-gcc de\n" + Descarga +
                         "\ny elige su archivo riscv-none-elf-gcc.exe en el menú Programa > Elegir compilador.";
            return r;
        }
        string sdk = Path.Combine(Carpeta, "sw"), sal = Path.Combine(Carpeta, "salida");
        Directory.CreateDirectory(sdk); Directory.CreateDirectory(sal);
        foreach (string n in new[] { "arranque.S", "enlace.ld", "misiri.c", "misiri.h" }) File.WriteAllText(Path.Combine(sdk, n), Recurso("sw/" + n));
        string elf = Path.Combine(sal, "programa.elf"), bin = Path.Combine(sal, "programa.bin");
        File.Delete(elf); File.Delete(bin);

        // Un programa en ensamblador que define _start va solo; los demás llevan el arranque
        bool solo = Path.GetExtension(fuente).ToLower() == ".s" && File.ReadAllText(fuente).Contains("_start:");
        string opciones = "-march=rv32im_zicsr_zfinx -mabi=ilp32 -O2 -g -ffreestanding -fno-math-errno " +
            "-fno-tree-loop-distribute-patterns -nostdlib -Wall -Wextra -ffunction-sections -fdata-sections " +
            "-fdiagnostics-color=never -Wl,--gc-sections,--no-warn-rwx-segments -I" + C(sdk) + " -T" + C(Path.Combine(sdk, "enlace.ld")) + " ";
        string fuentes = (solo ? "" : C(Path.Combine(sdk, "arranque.S")) + " " + C(Path.Combine(sdk, "misiri.c")) + " ") + C(fuente);
        string orden = opciones + fuentes + " -o " + C(elf) + Biblioteca(gcc, sdk), donde = Path.GetDirectoryName(fuente);
        int codigo;
        r.Mensajes = Correr(gcc, orden, donde, out codigo).Trim();
        if (r.Mensajes.Contains("`imem' overflowed"))
        {
            r.Mensajes = Correr(gcc, orden + Chico, donde, out codigo).Trim();
            if (codigo == 0) r.Mensajes = ("Pasaba de 32 KiB: se compiló otra vez para que ocupe menos, y así corre más despacio\n" + r.Mensajes).Trim();
        }
        if (codigo != 0) return r;

        string ruta = gcc.Substring(0, gcc.LastIndexOf("gcc.exe", StringComparison.OrdinalIgnoreCase));
        string m = Correr(ruta + "objcopy.exe", "-O binary " + C(elf) + " " + C(bin), sal, out codigo);
        if (codigo != 0) { r.Mensajes += "\n" + m; return r; }
        r.Listado = Correr(ruta + "objdump.exe", "-d --no-show-raw-insn " + C(elf), sal, out codigo);
        // enlace.ld pone las variables desde el principio de dmem; _bss_fin dice dónde acaban
        Match fin = Regex.Match(Correr(ruta + "nm.exe", C(elf), sal, out codigo), @"^([0-9a-f]{8}) \w _bss_fin\r?$", RegexOptions.Multiline);
        if (fin.Success) r.Ram = Convert.ToUInt32(fin.Groups[1].Value, 16) - 0x10000000;

        byte[] datos = File.ReadAllBytes(bin);
        r.Palabras = new uint[(datos.Length + 3) / 4];
        for (int k = 0; k < datos.Length; k++) r.Palabras[k / 4] |= (uint)datos[k] << 8 * (k % 4);
        r.Hex = string.Concat(r.Palabras.Select(p => p.ToString("x8") + "\n"));
        r.Bien = true;
        return r;
    }

    public static uint[] LeerHex(string ruta) { return Palabras(File.ReadAllText(ruta)); }
    public static uint[] Palabras(string hex)
    {
        return hex.Split('\n').Where(l => l.Trim() != "").Select(l => Convert.ToUInt32(l.Trim(), 16)).ToArray();
    }
}
