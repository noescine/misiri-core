// Placa: lo que la aplicación hace con la placa AX7035B.
// - Cargar un programa por el puerto serie, sin Vivado. El protocolo está en rtl/peripherals/cargador.v:
//   marca, esperar STRT, número de palabras, palabras y su suma, cada número en 4 bytes del menos
//   significativo al más; la placa contesta RDY o ERR.
// - Poner un circuito (.bit) en la FPGA o en su flash por JTAG. Eso sí necesita Vivado: se le pasa
//   scripts/vivado/placa.tcl, que la aplicación lleva adentro.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Ports;
using System.Linq;
using System.Text;
using Microsoft.Win32;

static class Placa
{
    const int PALABRAS = 16384;                       // Lo que cabe en imem

    // Los mismos que SerialPort.GetPortNames, sin los de Bluetooth: la placa nunca es uno, y abrirlos tarda
    // shortcut: un adaptador UART por Bluetooth tampoco sale; si alguien lo usa, listarlos al final
    public static string[] Puertos()
    {
        using (RegistryKey k = Registry.LocalMachine.OpenSubKey(@"HARDWARE\DEVICEMAP\SERIALCOMM"))
        {
            if (k == null) return new string[0];
            return k.GetValueNames().Where(n => !n.Contains("BthModem")).Select(n => (k.GetValue(n) as string ?? "").Trim('\0', ' '))
                    .Where(c => c != "").OrderBy(c => c.Length).ThenBy(c => c).ToArray();
        }
    }
    public const string SIN_PUERTO = "No veo el cable de la placa. Conecta su USB de la UART (el de la placa, no el de JTAG) y vuelve a intentarlo.";

    // El puerto de la placa, abierto; null y el porqué si no se puede
    public static SerialPort Abrir(string puerto, out string error)
    {
        var p = new SerialPort();
        error = null;
        try
        {
            p.PortName = puerto; p.BaudRate = 921600; p.ReadTimeout = 2000; p.WriteTimeout = 2000;
            p.Encoding = Encoding.GetEncoding(28591);    // Cada byte, un carácter
            p.Open();
            return p;
        }
        catch (UnauthorizedAccessException) { error = "Otro programa tiene abierto " + puerto + " (un monitor serie, por ejemplo). Ciérralo y vuelve a intentarlo."; }
        catch (Exception e) { if (!(e is IOException || e is ArgumentException)) throw; error = "No existe el puerto " + puerto + ". " + SIN_PUERTO; }
        p.Dispose();
        return null;
    }

    // Manda el programa por un puerto abierto. null si quedó corriendo en la placa; si no, qué pasó. Lo que
    // el programa imprime después se queda en el puerto, para quien lo lea. `avance` recibe de 0 a 100.
    public static string Cargar(SerialPort p, uint[] programa, Action<int> avance)
    {
        if (programa.Length == 0 || programa.Length > PALABRAS)
            return "El programa tiene " + programa.Length + " palabras; caben de 1 a " + PALABRAS + ".";
        var datos = new byte[4 * (programa.Length + 2)];
        uint suma = 0;
        Poner(datos, 0, (uint)programa.Length);
        for (int i = 0; i < programa.Length; i++) { Poner(datos, 4 * (i + 1), programa[i]); suma += programa[i]; }
        Poner(datos, datos.Length - 4, suma);
        try
        {
            p.ReadTimeout = 2000;
            p.DiscardInBuffer();
            p.Write(new byte[] { 0xA5, 0x5A, 0xC3, 0x3C }, 0, 4);
            if (Esperar(p) != "STRT")
                return "La placa no contestó en " + p.PortName + ". Revisa que esté encendida, que ese sea su puerto y que tenga el circuito con el cargador (Placa > Grabar un circuito en la flash).";
            for (int i = 0; i < datos.Length; i += 1024)
            {
                p.Write(datos, i, Math.Min(1024, datos.Length - i));
                if (avance != null) avance(100 * Math.Max(0, i - p.BytesToWrite) / datos.Length);
            }
            p.ReadTimeout = 2000 + p.BytesToWrite / 92;  // 921600 baudios: unos 92,600 bytes por segundo
            switch (Esperar(p))
            {
                case "RDY": return null;
                case "ERR": return "La placa recibió el programa con errores (ERR) y no lo arrancó. Vuelve a intentarlo.";
                default: return "La placa dejó de contestar a la mitad de la carga.";
            }
        }
        catch (Exception e)
        {
            // El cable se desconectó con el puerto abierto
            if (!(e is IOException || e is InvalidOperationException || e is UnauthorizedAccessException || e is TimeoutException)) throw;
            return "Se perdió la conexión con la placa en " + p.PortName + " a la mitad de la carga. Revisa el cable y vuelve a intentarlo.";
        }
    }

    // ------------------------------------------------------------------ Vivado
    static readonly string Carpeta = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "MISIRI");
    static readonly string Ajuste = Path.Combine(Carpeta, "vivado.txt");

    public static void ElegirVivado(string bat) { Directory.CreateDirectory(Carpeta); File.WriteAllText(Ajuste, bat); }

    // Donde dijo el usuario, en XILINX_VIVADO, en el PATH y en las carpetas donde se instala
    public static string BuscarVivado()
    {
        var lugares = new List<string>();
        if (File.Exists(Ajuste)) lugares.Add(File.ReadAllText(Ajuste).Trim());
        string x = Environment.GetEnvironmentVariable("XILINX_VIVADO");
        if (x != null) lugares.Add(Path.Combine(x, @"bin\vivado.bat"));
        foreach (string d in (Environment.GetEnvironmentVariable("PATH") ?? "").Split(';'))
            try { lugares.Add(Path.Combine(d.Trim('"', ' '), "vivado.bat")); } catch (ArgumentException) { }
        foreach (string raiz in new[] { @"C:\Xilinx", @"D:\Xilinx", @"C:\AMD", @"D:\AMD" })
            if (Directory.Exists(raiz))
                foreach (string version in Directory.GetDirectories(raiz).OrderByDescending(v => v))
                    lugares.Add(Path.Combine(version, @"Vivado\bin\vivado.bat"));
        return lugares.FirstOrDefault(l => !string.IsNullOrEmpty(l) && File.Exists(l));
    }

    // Pone el circuito en la FPGA (flash = false) o en su flash. Cada renglón de Vivado que importa
    // sale por `linea`. Devuelve null si salió bien; si no, qué pasó.
    public static string Circuito(string bit, bool flash, Action<string> linea)
    {
        string vivado = BuscarVivado();
        if (vivado == null) return "No encontré Vivado. Elige su archivo vivado.bat en el menú Placa > Elegir Vivado.";
        string dir = Path.Combine(Path.GetTempPath(), "MISIRI-placa");
        Directory.CreateDirectory(dir);
        string orden = flash ? "placa_grabar " + Tcl(bit) + " " + Tcl(Path.Combine(dir, "circuito.mcs")) : "placa_cargar " + Tcl(bit);
        File.WriteAllText(Path.Combine(dir, "placa.tcl"), Compilador.Recurso("placa.tcl") +
            "\nif {[catch {" + orden + "} e]} { puts \"ERROR: $e\"; exit 1 }\nexit 0\n", new UTF8Encoding(false));
        var info = new ProcessStartInfo("cmd.exe", "/c \"\"" + vivado + "\" -mode batch -nojournal -nolog -notrace -source placa.tcl\"") {
            UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true,
            WorkingDirectory = dir, StandardOutputEncoding = Encoding.UTF8 };
        string error = null;
        using (Process p = Process.Start(info))
        {
            p.ErrorDataReceived += delegate { };
            p.BeginErrorReadLine();
            string l;
            while ((l = p.StandardOutput.ReadLine()) != null)
            {
                if (l.StartsWith("ERROR: ")) error = l.Substring(7);
                else if (l.StartsWith("==") || l.Contains("Mfg ID") || l.Contains("Performing") || l.Contains("successful"))
                    linea(l.TrimStart('=', ' '));
            }
            p.WaitForExit();
            if (p.ExitCode != 0 && error == null) error = "Vivado terminó con el código " + p.ExitCode + ".";
        }
        return error;
    }

    static string Tcl(string ruta) { return "{" + ruta.Replace('\\', '/') + "}"; }

    static void Poner(byte[] b, int i, uint w)
    {
        b[i] = (byte)w; b[i + 1] = (byte)(w >> 8); b[i + 2] = (byte)(w >> 16); b[i + 3] = (byte)(w >> 24);
    }

    // La siguiente respuesta del cargador; antes pueden llegar los ecos del programa que corría
    static string Esperar(SerialPort p)
    {
        string llego = "";
        try
        {
            while (true)
            {
                llego += (char)p.ReadByte();
                foreach (string r in new[] { "STRT", "RDY", "ERR" })
                    if (llego.EndsWith(r + "\r\n")) return r;
            }
        }
        catch (TimeoutException) { return null; }
    }
}
