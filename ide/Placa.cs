// Placa: lo que la aplicación hace con la placa AX7035B.
// - Cargar un programa por la UART o por el USB 2.0 (Canal), sin Vivado. El protocolo está en rtl/peripherals/cargador.v:
//   marca, esperar STRT, número de palabras, palabras y su suma, cada número en 4 bytes del menos
//   significativo al más; la placa contesta RDY o ERR.
// - Guardarlo en la flash de J10, con lo mismo: lo graba sw/programas/grabador.c, y arranque.v lo lee al encender.
// - Poner un circuito (.bit) en la FPGA o en su flash por JTAG. Eso sí necesita Vivado: se le pasa
//   scripts/vivado/placa.tcl, que la aplicación lleva adentro.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using Microsoft.Win32;

static class Placa
{
    const int PALABRAS = 8192;                        // Lo que cabe en imem

    // Los puertos serie, como SerialPort.GetPortNames pero sin los de Bluetooth (la placa nunca es uno, y
    // abrirlos tarda), y antes los USB 2.0 de placas conectadas: el primero es el que se escoge solo
    // shortcut: un adaptador UART por Bluetooth tampoco sale; si alguien lo usa, listarlos al final
    public static string[] Puertos()
    {
        var hay = new List<string>();
        using (RegistryKey k = Registry.LocalMachine.OpenSubKey(@"HARDWARE\DEVICEMAP\SERIALCOMM"))
            if (k != null)
                hay.AddRange(k.GetValueNames().Where(n => !n.Contains("BthModem")).Select(n => (k.GetValue(n) as string ?? "").Trim('\0', ' '))
                              .Where(c => c != "").OrderBy(c => c.Length).ThenBy(c => c));
        return Canal.Usbs().Concat(hay).ToArray();
    }
    public const string SIN_PUERTO = "No veo el cable de la placa. Conecta su USB de la UART o su USB 2.0 (no el de JTAG) y vuelve a intentarlo.";

    // Marca, número de palabras, palabras y suma
    public static uint[] Trama(uint[] programa)
    {
        uint suma = 0;
        foreach (uint w in programa) suma += w;
        return new uint[] { 0x3CC35AA5, (uint)programa.Length }.Concat(programa).Concat(new[] { suma }).ToArray();
    }

    // Manda el programa por un canal abierto. null si quedó corriendo en la placa; si no, qué pasó. Lo que
    // el programa imprime después se queda en el canal, para quien lo lea. `avance` recibe de 0 a 100.
    public static string Cargar(Canal p, uint[] programa, Action<int> avance, byte[] entra = null)
    {
        if (programa.Length == 0 || programa.Length > PALABRAS)
            return "El programa tiene " + programa.Length + " palabras; caben de 1 a " + PALABRAS + ".";
        byte[] datos = Trama(programa).SelectMany(w => new[] { (byte)w, (byte)(w >> 8), (byte)(w >> 16), (byte)(w >> 24) }).ToArray();
        try
        {
            p.ReadTimeout = 2000;
            p.DiscardInBuffer();
            p.Write(datos, 0, 4);
            if (Esperar(p) != "STRT")
                return "La placa no contestó en " + p.PortName + ". Revisa que esté encendida, que ese sea su puerto y que tenga el circuito con el cargador (Placa > Grabar un circuito en la flash); el USB 2.0 pide un circuito posterior a la 0.8.0.";
            for (int i = 4; i < datos.Length; i += 1024)
            {
                p.Write(datos, i, Math.Min(1024, datos.Length - i));
                if (avance != null) avance(100 * Math.Max(0, i - p.BytesToWrite) / datos.Length);
            }
            p.ReadTimeout = 2000 + p.BytesToWrite / 92;  // 921600 baudios: unos 92,600 bytes por segundo
            switch (Esperar(p))
            {
                case "RDY":
                    if (entra == null) return null;
                    System.Threading.Thread.Sleep(100);                   // Por la UART, lo que llega antes de que el programa empiece a leer se pierde
                    p.Write(entra, 0, entra.Length);
                    return null;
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

    // Deja el programa en la flash de J10, para que la placa encienda con él. Va en dos partes: grabador, que es un programa
    // como cualquiera, y la trama, que le llega en texto. null si quedó guardado; si no, qué pasó
    public const string GUARDADO = "Guardado en la flash de J10: la placa enciende con este programa.";
    public static string Texto(uint[] programa) { return string.Concat(Trama(programa).Select(w => w.ToString("x8"))); }
    public static string Guardar(Canal p, uint[] programa, Action<int> avance)
    {
        string error = Cargar(p, Compilador.Palabras(Compilador.Recurso("hex/grabador.hex")), null);
        if (error != null) return error;
        try
        {
            string dice = Renglon(p, 2000);
            if (dice != "flash 00ffffff" && dice != "flash 00000000")
            {
                string texto = Texto(programa);
                for (int i = 0; i < texto.Length; i += 1024)
                {
                    p.Write(texto.Substring(i, Math.Min(1024, texto.Length - i)));
                    if (avance != null) avance(100 * Math.Max(0, i - p.BytesToWrite) / texto.Length);
                }
                dice = Renglon(p, 15000 + p.BytesToWrite / 92);      // Borrar un sector tarda hasta 0.4 s, y son hasta nueve
                return dice == "guardado" ? null : dice == null ? "La placa dejó de contestar mientras guardaba." : "No se guardó: " + dice + ".";
            }
            return "No hay una flash en J10. Conecta una W25Q64 o W25Q128: CS en el pin 27, CLK en el 28, DI en el 29, DO en el 30, 3.3 V en el 39 y GND en el 37.";
        }
        catch (Exception e)
        {
            if (!(e is IOException || e is InvalidOperationException || e is UnauthorizedAccessException || e is TimeoutException)) throw;
            return "Se perdió la conexión con la placa en " + p.PortName + ". Revisa el cable y vuelve a intentarlo.";
        }
    }
    static string Renglon(Canal p, int espera)               // null: no llegó completo a tiempo
    {
        p.ReadTimeout = espera;
        string llego = "";
        try { while (!llego.EndsWith("\n")) llego += (char)p.ReadByte(); } catch (TimeoutException) { return null; }
        return llego.Trim();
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

    // La siguiente respuesta del cargador; antes pueden llegar los ecos del programa que corría
    static string Esperar(Canal p)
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
