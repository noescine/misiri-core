// Inicio: abre la ventana o, con argumentos, trabaja sin ella.
//   MISIRI.exe --compilar programa.c     deja programa.hex junto al archivo
//   MISIRI.exe --correr   programa.hex   lo simula e imprime lo que escribe; lo que entre con
//                                        < archivo le llega por la UART
//   MISIRI.exe --probar   carpeta        corre sw/hex y build/oficiales de una copia del repo
//   MISIRI.exe --cargar   COM3 programa.hex   lo manda a la placa por el puerto serie, lo arranca y
//                                             muestra lo que imprime hasta que se calla 2 s
//   MISIRI.exe --jtag     circuito.bit   pone el circuito en la FPGA (necesita Vivado)
//   MISIRI.exe --flash    circuito.bit   lo graba en la flash de la placa, para que arranque solo
using System;
using System.IO;
using System.Linq;
using System.Threading;
using System.Windows.Forms;

static class Inicio
{
    [STAThread]
    static int Main(string[] args)
    {
        if (args.Length < 2)
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new Ventana(args.Length == 1 ? args[0] : null));
            return 0;
        }
        try
        {
            switch (args[0])
            {
                case "--compilar":
                {
                    Compilacion c = Compilador.Compilar(Path.GetFullPath(args[1]));
                    if (c.Mensajes != "") Console.WriteLine(c.Mensajes);
                    if (c.Bien) File.WriteAllText(Path.ChangeExtension(args[1], ".hex"), c.Hex);
                    return c.Bien ? 0 : 1;
                }
                case "--correr":
                {
                    Maquina m = Cargar(args[1], new Maquina());
                    if (Console.IsInputRedirected)
                    {
                        // En otro hilo, por si la entrada no se cierra nunca (la terminal de Git Bash)
                        var lector = new Thread(delegate()
                        {
                            using (Stream e = Console.OpenStandardInput())
                            {
                                var b = new byte[4096];
                                for (int n; (n = e.Read(b, 0, b.Length)) > 0; ) m.Mandar(b.Take(n).ToArray());
                            }
                        }) { IsBackground = true };
                        lector.Start();
                        lector.Join(500);                    // Un archivo entra completo antes de empezar: la cuenta de ciclos no cambia
                    }
                    Correr(m, 2000000000);
                    Console.Write(m.Consola);
                    if (m.Placa() != "") Console.WriteLine(m.Placa());
                    Console.WriteLine("{0}; {1:N0} ciclos, {2:N0} instrucciones", !m.Termino ? "No terminó" :
                        m.Resultado == 0 ? "Terminó bien" : "Terminó con resultado " + m.Resultado, m.Ciclos, m.Instrucciones);
                    return m.Termino && m.Resultado == 0 ? 0 : 1;
                }
                case "--probar": return Probar(args[1]);
                case "--cargar":
                {
                    if (args.Length < 3) break;
                    uint[] programa = Compilador.LeerHex(args[2]);
                    string error;
                    using (System.IO.Ports.SerialPort p = Placa.Abrir(args[1], out error))
                    {
                        if (p != null) error = Placa.Cargar(p, programa, null);
                        if (error != null) { Console.WriteLine(error); return 1; }
                        Console.WriteLine("Cargado: corre en la placa. Lo que imprime:");
                        // shortcut: un programa que nunca se calla sigue hasta Ctrl+C
                        try { while (true) Console.Write((char)p.ReadByte()); } catch (TimeoutException) { }
                        return 0;
                    }
                }
                case "--jtag":
                case "--flash":
                {
                    string error = Placa.Circuito(Path.GetFullPath(args[1]), args[0] == "--flash", Console.WriteLine);
                    Console.WriteLine(error ?? "Listo");
                    return error == null ? 0 : 1;
                }
            }
        }
        catch (Exception e)
        {
            if (!(e is IOException || e is UnauthorizedAccessException)) throw;
            Console.WriteLine(e.Message); return 1;
        }
        Console.WriteLine("Uso: MISIRI.exe [--compilar archivo | --correr archivo.hex | --probar carpeta | --cargar COMx archivo.hex | --jtag archivo.bit | --flash archivo.bit]");
        return 1;
    }

    static Maquina Cargar(string hex, Maquina m)
    {
        uint[] w = Compilador.LeerHex(hex);
        Array.Clear(m.Rom, 0, m.Rom.Length);
        Array.Copy(w, m.Rom, Math.Min(w.Length, m.Rom.Length));
        m.Reiniciar();
        return m;
    }
    static void Correr(Maquina m, long limite) { while (!m.Termino && m.Ciclos < limite) m.Ciclo(); }

    static int Probar(string repo)
    {
        int malos = 0;
        Maquina m = new Maquina();
        m.Chip.Grabar = 100; m.Chip.Borrar = 250;        // Los tiempos acortados de tb/w25q.svh
        foreach (string hex in Directory.GetFiles(Path.Combine(repo, @"sw\hex"), "*.hex").OrderBy(x => x))
        {
            if (Path.GetFileNameWithoutExtension(hex) == "placa") continue;     // Es para la placa: no termina
            Cargar(hex, m).Mandar(new byte[] { 13, 10 });       // Un Enter, para los que preguntan algo: toman lo de siempre
            Correr(m, 2000000000);
            bool bien = m.Termino && m.Resultado == 0;
            if (!bien) malos++;
            Console.WriteLine("{0,9}  {1,9}  {2,7}  {3,7}  {4}  {5}", m.Ciclos, m.Instrucciones, m.Trampas, m.Esperas,
                              bien ? "ok   " : "FALLA " + m.Resultado, Path.GetFileNameWithoutExtension(hex));
        }
        string ofi = Path.Combine(repo, @"build\oficiales"), lista = Path.Combine(ofi, "lista.txt");
        if (File.Exists(lista))
        {
            int total = 0, pasan = 0;
            foreach (string[] c in File.ReadAllLines(lista).Select(l => l.Split(' ')))
            {
                string nombre = c[0] + "-" + c[1];
                uint k = (Convert.ToUInt32(c[2], 16) - 0x10000000) / 4;                // Aquí avisa la prueba
                Cargar(Path.Combine(ofi, nombre + ".imem.hex"), m);
                Array.Clear(m.Ram, 0, m.Ram.Length);
                uint[] ram = Compilador.LeerHex(Path.Combine(ofi, nombre + ".dmem.hex"));
                Array.Copy(ram, m.Ram, ram.Length);
                while (m.Ram[k] == 0 && m.Ciclos < 100000) m.Ciclo();
                total++;
                if (m.Ram[k] == 1) pasan++; else { malos++; Console.WriteLine("FALLA {0}: {1}", nombre, m.Ram[k] >> 1); }
            }
            Console.WriteLine("riscv-tests: pasan {0} de {1}", pasan, total);
        }
        return malos;
    }
}
