// Inicio: abre la ventana o, con argumentos, trabaja sin ella.
//   MISIRI.exe --compilar programa.c     deja programa.hex junto al archivo
//   MISIRI.exe --correr   programa.hex [imagen.png] [sonido.wav]   lo simula e imprime lo que escribe; lo que
//                                        entre con < archivo le llega por la UART. Con imagen.png deja
//                                        ahí lo que se ve al final en HDMI1, y con sonido.wav, lo que tocó
//   MISIRI.exe --probar   carpeta        corre sw/hex y build/oficiales de una copia del repo, y compila sus ejemplos
//   MISIRI.exe --rendimiento [COM3]      mide en la placa los programas de rendimiento (cálculo, 2D y 3D), por ese puerto
//                                             o por el primero que encuentre
//   MISIRI.exe --cargar   COM3 programa.hex [< archivo]   lo manda a la placa por ese puerto serie (o por
//                                             su USB 2.0, con USB), lo arranca, le manda el archivo y muestra
//                                             lo que imprime hasta que se calla 15 s
//   MISIRI.exe --guardar  COM3 programa.hex   lo deja en la flash de J10: la placa enciende con él
//   MISIRI.exe --jtag     circuito.bit   pone el circuito en la FPGA (necesita Vivado)
//   MISIRI.exe --flash    circuito.bit   lo graba en la flash de la placa, para que arranque solo
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading;
using System.Windows.Forms;

static class Inicio
{
    [STAThread]
    static int Main(string[] args)
    {
        if (args.Length < 2 && !args.Contains("--rendimiento"))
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
                    string wav = args.FirstOrDefault(a => a.EndsWith(".wav")), png = args.Skip(2).FirstOrDefault(a => a != wav);
                    var sono = new List<uint>();
                    if (wav != null) m.Aparatos.Suena = sono.Add;
                    m.Correr(2000000000);
                    if (wav != null) File.WriteAllBytes(wav, Bocinas.Wav(sono));
                    if (png != null)
                    {
                        var pixeles = new int[1920 * 1080];
                        int ancho, alto;
                        m.Componer(pixeles, out ancho, out alto);
                        using (var b = new System.Drawing.Bitmap(ancho, alto, System.Drawing.Imaging.PixelFormat.Format32bppRgb))
                        {
                            var d = b.LockBits(new System.Drawing.Rectangle(0, 0, ancho, alto), System.Drawing.Imaging.ImageLockMode.WriteOnly, b.PixelFormat);
                            System.Runtime.InteropServices.Marshal.Copy(pixeles, 0, d.Scan0, ancho * alto);
                            b.UnlockBits(d);
                            b.Save(png, System.Drawing.Imaging.ImageFormat.Png);
                        }
                    }
                    Console.Write(m.Consola);
                    if (m.Placa() != "") Console.WriteLine(m.Placa());
                    Console.WriteLine("{0}; {1:N0} ciclos, {2:N0} instrucciones", !m.Termino ? "No terminó" :
                        m.Resultado == 0 ? "Terminó bien" : "Terminó con resultado " + m.Resultado, m.Ciclos, m.Instrucciones);
                    return m.Termino && m.Resultado == 0 ? 0 : 1;
                }
                case "--probar": return Probar(args[1]);
                case "--rendimiento": return Medir(args.Length > 1 ? args[1] : null);
                case "--cargar":
                {
                    if (args.Length < 3) break;
                    uint[] programa = Compilador.LeerHex(args[2]);
                    string error;
                    string puerto = Puerto(args[1]);
                    if (puerto == null) { Console.WriteLine(Placa.SIN_PUERTO); return 1; }
                    using (Canal p = Canal.Abrir(puerto, out error))
                    {
                        if (p != null) error = Placa.Cargar(p, programa, null);
                        if (error != null) { Console.WriteLine(error); return 1; }
                        Console.WriteLine("Cargado: corre en la placa. Lo que imprime:");
                        if (Console.IsInputRedirected)                    // Lo de "< archivo" le llega por el mismo cable, completo
                        {
                            byte[] entra = new byte[1 << 16];
                            using (Stream s = Console.OpenStandardInput())
                                for (int n; (n = s.Read(entra, 0, entra.Length)) > 0; ) p.Write(entra, 0, n);
                        }
                        // shortcut: un programa que nunca se calla sigue hasta Ctrl+C
                        p.ReadTimeout = 15000;  // fractal y raytracer calculan segundos sin imprimir
                        try { while (true) Console.Write((char)p.ReadByte()); } catch (TimeoutException) { }
                        return 0;
                    }
                }
                case "--guardar":
                {
                    if (args.Length < 3) break;
                    string error = Placa.SIN_PUERTO, puerto = Puerto(args[1]);
                    using (Canal p = puerto == null ? null : Canal.Abrir(puerto, out error))
                        if (p != null) error = Placa.Guardar(p, Compilador.LeerHex(args[2]), null);
                    Console.WriteLine(error ?? Placa.GUARDADO);
                    return error == null ? 0 : 1;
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
        Console.WriteLine("Uso: MISIRI.exe [--compilar archivo | --correr archivo.hex | --probar carpeta | --rendimiento [COMx] | --cargar COMx archivo.hex | --guardar COMx archivo.hex | --jtag archivo.bit | --flash archivo.bit]");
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
    // COM3, USB (el primero que haya) o null: el primero de todos
    static string Puerto(string nombre) { return nombre == null ? Placa.Puertos().FirstOrDefault() : nombre == "USB" ? Canal.Usbs().FirstOrDefault() : nombre; }
    static int Medir(string nombre)
    {
        string puerto = Puerto(nombre), error = Placa.SIN_PUERTO;
        using (Canal c = puerto == null ? null : Canal.Abrir(puerto, out error))
        {
            if (c == null) { Console.WriteLine(error); return 1; }
            Console.WriteLine("En la placa, por " + puerto + "\n" + Rendimiento.TITULO);
            foreach (string g in Rendimiento.GRUPOS)
            {
                Console.WriteLine("-- " + g);
                foreach (string[] p in Rendimiento.De(g))
                {
                    Rendimiento.Medida r = Rendimiento.Medir(c, p, () => false, t => { });
                    Console.Write(Rendimiento.Fila(p, r) + Rendimiento.Dicho(r));
                    if (r.Error != null) { Console.WriteLine(r.Error); return 1; }
                }
            }
        }
        return 0;
    }

    // Lo que se le escribe al programa por defecto, y cómo queda con lo que contesta. Los \x01, que ignora, son por los
    // 2 ms que tarda en empezar; el ESC del final detiene el while. Escribir en FIN termina la simulación
    static readonly string PLATICA = new string('\x01', 400) + @"Hola, ¿qué tal?
Help
2 + 3 * 4
int fact(int n) { return n < 2 ? 1 : n * fact(n - 1); }
fact(10)
    li   a0, 10
    li   a1, 0
1:  add  a1, a1, a0   # suma 10 + 9 + ... + 1
    addi a0, a0, -1
    bnez a0, 1b
int main(void) {
    float r = raiz(2);
    for (int i = 0; i < 3; i++) printf(""%d "", i * i);
    printf(""y %.3f"", r);
    return 0;
}
lw a0, 1(zero)
mul a2, a0, a0
x = 5;
mul a2, a0, a0
gpu_llenar(GPU_LUGAR(0, 380, 150), 90, 90, 6);
DISPLAY = bcd(1234);
LEDS = 10;
printf(""%x %d\n"", DISPLAY, LEDS);
while (1) ;
" + new string('\x01', 2000) + "\x1b" + new string('\x01', 100) + "*(u32 *)0x20000004 = 0;\n",
    CONTESTA = @"> Hola, ?que tal?
> Help
  NUCLEO    60 MHz. Interpreta tu C; el ensamblador lo corre de verdad y cuenta sus ciclos. Prueba: mul a2, a0, a0
  MONITOR   HDMI1. La GPU pinto el letrero en la DDR3 y el texto va encima.
            Prueba: gpu_llenar(GPU_LUGAR(0, 380, 150), 90, 90, 6);
  DISPLAY   Los 7 segmentos dicen que memoria flash hay en J10; FFFFFF: ninguna. Prueba: DISPLAY = bcd(1234);
  LEDS      Cuentan en binario hasta que ejecutas algo; desde ahi son tuyos. Prueba: LEDS = 10;
  CABLES    Escucha y contesta por la UART, a 921600 baudios, y por el USB.
  INTERNET  Con el cable de red en el modem. Prueba: red, ping google.com y web example.com
  TIEMPO    Cada 5000 ciclos una interrupcion guarda lo que llego. ESC detiene lo que este corriendo.
  RESET     El boton empieza de nuevo y olvida lo que escribiste.
> 2 + 3 * 4
  = 14 (0xe)
> int fact(int n) { return n < 2 ? 1 : n * fact(n - 1); }
> fact(10)
  = 3628800 (0x375f00)
>     li   a0, 10
      li   a1, 0
  1:  add  a1, a1, a0   # suma 10 + 9 + ... + 1
      addi a0, a0, -1
      bnez a0, 1b
  a0 = 0  a1 = 55 (0x37)
> int main(void) {
      float r = raiz(2);
      for (int i = 0; i < 3; i++) printf(""%d "", i * i);
      printf(""y %.3f"", r);
      return 0;
  }
0 1 4 y 1.414
  main = 0
> lw a0, 1(zero)
  mul a2, a0, a0
  ! lectura desalineada: 0x1, en el renglon 1
> x = 5;
  ! no conozco x
> mul a2, a0, a0
  a2 = 0  1 ciclo
> gpu_llenar(GPU_LUGAR(0, 380, 150), 90, 90, 6);
> DISPLAY = bcd(1234);
> LEDS = 10;
> printf(""%x %d\n"", DISPLAY, LEDS);
1234 10
> while (1) ;
  ! detenido
> *(u32 *)0x20000004 = 0;
";
    // Lo que guarda grabador: el programa de tb/tb_arranque.sv. Antes van renglones vacíos, por lo que tarda en empezar
    static readonly uint[] GUARDADO = { 0x200002B7, 0x00123337, 0x45630313, 0x0062AA23, 0x0000006F };
    // Lo que manda GDB: qué pasó, un paso, los registros, un punto de paro poco después del ebreak de depurar(), seguir hasta él, que
    // lo hace el circuito, y otra vez los registros. Con otro punto en 0, donde no vuelve a pasar, ya son dos, y depurar corre
    // completo de una en una hasta su W00. GDB espera cada respuesta; aquí, los + de en medio dan ese tiempo
    static uint PuntoGdb(Maquina m) { return 4 * (uint)Array.IndexOf(m.Rom, 0x100073u) + 20; }
    static string Gdb(Maquina m)
    {
        string mas = new string('+', 64), z = "Z0," + PuntoGdb(m).ToString("x") + ",4";
        return "+$?#3f+$s#73" + mas + "$g#67" + mas + "$" + z + "#" + (z.Sum(c => c) & 255).ToString("x2") + "+$c#63" + mas + "$g#67" + mas + "$Z0,0,4#46+$c#63";
    }
    // El ESC se repite más de lo que modelo tarda en pensar: mientras piensa no lee, y en la cola solo caben 16
    static readonly string HOLA = "hola\n" + new string('\x01', 40000) + new string('\x1b', 30000);
    // Los que no terminan nunca: empiezan jugando solos, salvo tetris, que espera una p
    public static readonly string[] JUEGOS = { "contra", "flappibird", "mario5", "oblea", "pacman", "tetris", "voxel", "vuelo" };
    static Maquina Nueva()
    {
        Maquina m = new Maquina();
        m.Chip.Grabar = 100; m.Chip.Borrar = 250;        // Los tiempos acortados de tb/w25q.svh
        return m;
    }
    // De un juego se revisa que siga corriendo a los 5.5 s, sin un solo error, y que haya algo dibujado
    static bool Jugar(Maquina m)
    {
        m.Correr(300000000);
        int[] px = new int[1920 * 1080]; int w, h;
        m.Componer(px, out w, out h);
        return !m.Termino && (m.Trampas == 0 || m.mtvec != 0) && px.Distinct().Count() > 16;
    }
    static string Revisar(string hex)
    {
        // Un Enter, para los que preguntan algo: toman lo de siempre. Los que siguen hasta una q la reciben (los de Rendimiento,
        // después de su último renglón, por el que la aplicación sabe en la placa que ya midieron), y a placa y a modelo
        // se les platica; a interrupciones y a temporizador, nada: revisan que no quede un aviso, y cada byte lo es. modelo contesta unas letras hasta el ESC y revisa que todas le costaran los mismos ciclos
        string nombre = Path.GetFileNameWithoutExtension(hex);
        bool juego = JUEGOS.Contains(nombre), bien;
        Maquina m = Cargar(hex, Nueva());
        m.Mandar(Encoding.GetEncoding(28591).GetBytes(nombre == "placa" ? PLATICA : nombre == "modelo" ? HOLA : nombre == "depurar" ? Gdb(m) : nombre == "grabador" ? new string('\n', 100) + Placa.Texto(GUARDADO) : nombre == "tetris" ? "p" : juego || nombre == "interrupciones" || nombre == "temporizador" ? "" : "arbolito atrapa faro giro jacaranda luciernagas maqueta mundo pasos pintar plaza tonadas".Split().Contains(nombre) ? "q" : "\r\n"));
        if (juego) bien = Jugar(m);
        else
        {
            string[] medido = Rendimiento.De(null).FirstOrDefault(p => p[0] == nombre);
            for (long k = 1; medido != null && k <= 200 && !m.Termino && Rendimiento.Resumen(medido, m.Consola.ToString()) == null; k++) m.Correr(k * 10000000);
            if (medido != null) m.Mandar(new[] { (byte)'q' });
            m.Correr(2000000000);
            bien = m.Termino && m.Resultado == 0 && (medido == null || Rendimiento.Resumen(medido, m.Consola.ToString()) != null)
                   && (nombre != "placa" || m.Consola.ToString().Replace("\r", "").EndsWith(CONTESTA.Replace("\r", "")))
                   && (nombre != "depurar" || m.punto == PuntoGdb(m) && m.Consola.ToString().EndsWith("$W00#b7")
                       && m.Consola.ToString().Contains(string.Format("{0:x2}{1:x2}0000#", m.punto & 255, m.punto >> 8)))
                   && (nombre != "grabador" || Placa.Trama(GUARDADO).Select((w, k) => m.Chip.Palabra((uint)(4 * k)) == w).All(x => x));
        }
        return string.Format("{0,9}  {1,9}  {2,7}  {3,7}  {4}  {5}", m.Ciclos, m.Instrucciones, m.Trampas, m.Esperas,
                             bien ? "ok   " : "FALLA " + m.Resultado, nombre);
    }
    static int Probar(string repo)
    {
        int malos = 0;
        Maquina m = Nueva();
        var ejemplos = System.Threading.Tasks.Task.Run(() => ProbarEjemplos(repo));
        // Cuatro a la vez: cada máquina aparta hasta 150 MB, casi todos de sus imágenes
        foreach (string r in Directory.GetFiles(Path.Combine(repo, @"sw\hex"), "*.hex").OrderBy(x => x).AsParallel().AsOrdered()
                             .WithDegreeOfParallelism(4).WithMergeOptions(ParallelMergeOptions.NotBuffered).Select(x => Revisar(x)))
        {
            if (r.Contains("FALLA")) malos++;
            Console.WriteLine(r);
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
        malos += ProbarPantalla() + ProbarEditor() + ProbarBocinas() + ejemplos.Result;
        return malos;
    }

    // Cada ejemplo compila con la biblioteca de ahora y da el .hex que está en el repo
    static int ProbarEjemplos(string repo)
    {
        if (Compilador.Buscar() == null) { Console.WriteLine("ejemplos: esta PC no tiene compilador"); return 0; }
        string[] todos = Directory.GetFiles(Path.GetFullPath(Path.Combine(repo, @"sw\programas")));
        int malos = 0;
        foreach (string f in todos)
        {
            string hex = Path.Combine(repo, @"sw\hex", Path.GetFileNameWithoutExtension(f) + ".hex");
            Compilacion c = Compilador.Compilar(f);
            if (Compilador.Que(File.ReadAllText(f)) == "") { malos++; Console.WriteLine("FALLA {0}: su primer comentario no dice qué es", Path.GetFileName(f)); }
            if (c.Bien && File.Exists(hex) && c.Palabras.SequenceEqual(Compilador.LeerHex(hex))) continue;
            malos++;
            Console.WriteLine("FALLA {0}: {1}", Path.GetFileName(f), c.Bien ? "no da el .hex del repo" : c.Mensajes);
        }
        Console.WriteLine("ejemplos: {0} de {1} compilan y dan su .hex", todos.Length - malos, todos.Length);
        return malos;
    }

    // Un segundo de silencio tarda un segundo en salir: menos lo que queda en espera, y más lo que tarde Windows en empezar
    static int ProbarBocinas()
    {
        var t = System.Diagnostics.Stopwatch.StartNew();
        bool hay;
        using (var b = new Bocinas()) { for (int k = 0; k < 48000; k++) b.Poner(0); hay = b.Hay; }
        bool bien = !hay || t.ElapsedMilliseconds > 650 && t.ElapsedMilliseconds < 1600;
        Console.WriteLine("bocinas: {0}, {1}", bien ? "ok" : "FALLA", hay ? "un segundo de sonido en " + t.ElapsedMilliseconds + " ms" : "esta PC no tiene");
        return bien ? 0 : 1;
    }

    // Pegar un programa largo no detiene la ventana, y los colores salen también al volver al principio,
    // aunque esté en solo lectura, como mientras se simula
    static int ProbarEditor()
    {
        string largo = string.Concat(Enumerable.Repeat(Compilador.Recurso("ejemplos/video.c").Replace("\r", ""), 10));    // Empieza con un comentario
        using (var f = new Form { ClientSize = new System.Drawing.Size(1000, 400), ShowInTaskbar = false })
        {
            var e = new Editor();
            f.Controls.Add(e); f.Show();
            e.Poner("int main(void) {}\n", false);
            var t = System.Diagnostics.Stopwatch.StartNew();
            e.Caja.SelectedText = largo;
            e.Colorear();
            long ms = t.ElapsedMilliseconds;
            e.Caja.ReadOnly = true;
            e.Ir(0);
            for (int k = 0; k < 5; k++) { Application.DoEvents(); Thread.Sleep(20); }
            e.Caja.ReadOnly = false;
            e.Caja.Select(1, 1);
            bool verde = e.Caja.SelectionColor.ToArgb() == System.Drawing.Color.FromArgb(106, 153, 85).ToArgb();
            e.Caja.Undo();
            bool deshizo = e.Caja.Text == "int main(void) {}\n";
            bool bien = ms < 300 && verde && deshizo;
            Console.WriteLine("editor: {0}, {1:N0} letras pegadas y coloreadas en {2} ms{3}{4}", bien ? "ok" : "FALLA", largo.Length, ms,
                              verde ? "" : ", sin color al principio", deshizo ? "" : ", deshacer no quitó lo pegado");
            return bien ? 0 : 1;
        }
    }

    // La pantalla de HDMI1 con casos escogidos, como tb/tb_pantalla.sv
    static int ProbarPantalla()
    {
        var m = new Maquina();
        m.Reiniciar();
        Action<string> poner = s => { foreach (char c in s) m.ALaPantalla((byte)c); };
        Func<int, string> fila = r => Encoding.GetEncoding(28591).GetString(m.Pantalla, m.Columnas * r, m.Columnas).TrimEnd();
        var fallas = new List<string>();
        Action<bool, string> revisar = (bien, que) => { if (!bien) fallas.Add(que); };
        revisar(m.Columnas == 120 && m.Renglones == 33 && m.Tamano == 1 && m.Y0 == 12, "el formato al reiniciar");
        m.Formato(300 & 0xFF | 0x7F << 8 | 3 << 16);
        revisar(m.Columnas == 44 && m.Renglones == 67 && m.Tamano == 2, "recortar el formato");
        m.Formato(0 | 0 << 8);
        revisar(m.Columnas == 1 && m.Renglones == 1, "formato en 0");
        // Una letra a la vista: "!" (0x18 en su renglón 4) en (16, 1) de 8x16, desde el lugar (100, 50)
        m.Formato(80 | 30 << 8 | 1 << 20); m.X0 = 100; m.Y0 = 50;
        m.ALaPantalla((byte)'\n'); m.ALaPantalla((byte)'!');
        var p = new int[1920 * 1080];
        int ancho, alto;
        m.Componer(p, out ancho, out alto);
        revisar(ancho == 1920 && alto == 1080 && p[(50 + 16 + 4) * 1920 + 100 + 3] == 0xFFFFFF && p[(50 + 16 + 4) * 1920 + 100 + 2] == 0
                && p[49 * 1920 + 100] == 0, "dibujar una letra");
        m.Formato(80 | 30 << 8);
        poner(new string('a', 80) + "\nsegunda\rS\b\bX\u0080\u0001\t");
        revisar(fila(0) == new string('a', 80) && fila(1) == "X\u007Fgunda" && fila(2) == "",
                "una línea justa y \\n, \\r, \\b y el recuadro");
        poner(new string('\n', 29) + new string('b', 80) + "c");
        revisar(fila(0) == "" && fila(27) == "" && fila(28) == new string('b', 80) && fila(29) == "c",
                "subir con \\n y con una letra: " + fila(0) + "|" + fila(28) + "|" + fila(29));
        poner("\f");
        revisar(Enumerable.Range(0, 30).All(r => fila(r) == ""), "\\f no borró todo");
        // VIDEO_MODO: el programa pide 1280x720, espera verlo, pide 1920x1080 y termina. Cada cambio se
        // ve al terminar el cuadro: el primero de 1920x1080 y después uno de 1280x720
        uint[] modo = { 0x200002B7, 0x00100313, 0x0262AC23,         // lui t0, 0x20000; li t1, 1; sw t1, 0x38(t0)
                        0x0382A383, 0xFE038EE3, 0x0202AC23,         // 1: lw t2, 0x38(t0); beqz t2, 1b; sw x0, 0x38(t0)
                        0x0382A383, 0xFE039EE3, 0x0002A223, 0x0000006F };  // 2: lw; bnez t2, 2b; sw x0, 4(t0); j .
        Array.Clear(m.Rom, 0, m.Rom.Length); Array.Copy(modo, m.Rom, modo.Length); m.Reiniciar();
        m.Formato(80 | 30 << 8 | 1 << 20); m.X0 = 100; m.Y0 = 50;
        m.ALaPantalla((byte)'\n'); m.ALaPantalla((byte)'!');
        while (m.Ciclos < Maquina.CUADRO - 1) m.Ciclo();
        revisar(m.Modo == 0, "el modo cambió antes de terminar el cuadro");
        m.Ciclo();
        m.Componer(p, out ancho, out alto);
        revisar(m.Modo == 1 && ancho == 1280 && alto == 720 && p[(50 + 16 + 4) * 1280 + 100 + 3] == 0xFFFFFF,
                "el modo 1 al terminar el cuadro, en 1280x720");
        m.Correr(Maquina.CUADRO + Maquina.CUADRO_720 + 1000);
        revisar(m.Termino && m.Resultado == 0 && m.Modo == 0 && m.Ciclos > Maquina.CUADRO + Maquina.CUADRO_720 && m.Ciclos < Maquina.CUADRO + Maquina.CUADRO_720 + 40,
                "volver al modo 0 tras un cuadro de 1280x720: " + m.Ciclos);
        foreach (string f in fallas) Console.WriteLine("FALLA pantalla: " + f);
        Console.WriteLine("pantalla: {0}", fallas.Count == 0 ? "ok" : "FALLA");
        return fallas.Count;
    }
}
