// Ventana: el editor, la consola y los botones. F7 compila; F5 simula en la PC lo último que se compiló y
// F8 lo carga en la placa. Si el editor tiene cambios sin compilar, los dos piden compilar antes. La consola
// dice lo que hace la aplicación (las líneas con ==, en color). El simulador va aparte, con sus pestañas:
// corre en otro hilo y la ventana lo mira varias veces por segundo; lo que se escribe bajo su salida le llega
// al programa por la UART, como en la placa. La pestaña Placa es el monitor de la placa de verdad, por su
// UART o por su USB 2.0.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;

class Ventana : Form
{
    const string MANUAL = "https://github.com/noescine/misiri-core/blob/main/docs/MANUAL_DEL_PROGRAMADOR.pdf";
    const string NUEVO_C = "#include \"misiri.h\"\n\nint main(void) {\n    imprimir(\"Hola desde MISIRI\\n\");\n    return 0;\n}\n";
    const string NUEVO_S = "# Al terminar, escribe el resultado en 0x20000004: 0 = todo bien\n    .section .init, \"ax\"\n    .globl _start\n_start:\n" +
                           "    li   a0, 0\n    li   t0, 0x20000004\n    sw   a0, 0(t0)\n1:  j    1b\n";
    static readonly string[] ABI = { "zero", "ra", "sp", "gp", "tp", "t0", "t1", "t2", "s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5",
        "a6", "a7", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10", "s11", "t3", "t4", "t5", "t6" };

    readonly Editor editor = new Editor();
    readonly TabControl pestanas = new Hojas { Dock = DockStyle.Fill };
    readonly ToolStrip selector = new ToolStrip { GripStyle = ToolStripGripStyle.Hidden, Padding = new Padding(4, 2, 4, 0) };    // Las pestañas
    readonly TextBox registros = Texto(), listado = Texto();
    readonly PictureBox pantalla = new PictureBox { Dock = DockStyle.Fill, SizeMode = PictureBoxSizeMode.Zoom, BackColor = Color.Black,
                                                    Image = new Bitmap(1920, 1080, System.Drawing.Imaging.PixelFormat.Format32bppRgb) };    // HDMI1
    readonly int[] pixeles = new int[1920 * 1080];
    int pantallaVista = -1;                              // Hasta qué cambio de la pantalla se ve
    readonly RichTextBox consola = Colores(), salida = Colores();    // Lo que dice la aplicación y lo que imprime el programa simulado
    readonly ToolStripStatusLabel estado = new ToolStripStatusLabel("Listo") { Spring = true, TextAlign = ContentAlignment.MiddleLeft };
    readonly ToolStripStatusLabel cursor = new ToolStripStatusLabel();
    readonly ToolStripStatusLabel luces = new ToolStripStatusLabel();    // Los LEDs y el display del programa
    readonly TextBox entrada = Campo();
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessage(IntPtr h, int msg, IntPtr w, string l);
    readonly System.Windows.Forms.Timer reloj = new System.Windows.Forms.Timer { Interval = 100 };
    readonly List<ToolStripItem> quietos = new List<ToolStripItem>();    // Se apagan mientras corre
    readonly List<ToolStripItem> activos = new List<ToolStripItem>();    // Se prenden mientras corre

    readonly Maquina maquina = new Maquina();
    Compilacion compilado;                               // Lo último que se compiló; null: el editor tiene algo sin compilar
    string archivo;
    bool ensamblador, cambiado;
    Thread hilo;
    volatile bool detener;
    int mostrado;                                        // Cuánto de lo que imprimió el simulado ya se ve
    int inicio;                                          // Dónde empieza en su salida

    readonly ComboBox puertos = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 110, FlatStyle = FlatStyle.Flat, BackColor = Tema.Campo, ForeColor = Tema.Texto };
    readonly Button conectar = new Button { Text = "Conectar", AutoSize = true, FlatStyle = FlatStyle.Flat, FlatAppearance = { BorderColor = Tema.Borde } };
    readonly TextBox monitor = Texto();
    readonly TextBox enviar = Campo();
    TabPage pSalida, pPantalla, pPlaca;
    Canal serie;                                         // null: el monitor está desconectado
    volatile bool quemando;                              // Vivado está poniendo un circuito en la placa
    volatile bool cargando;                              // Un programa va a la placa, o se mide en ella: el monitor no lee
    string carpetaBit;

    static TextBox Texto()
    {
        return new TextBox { Dock = DockStyle.Fill, Multiline = true, ReadOnly = true, WordWrap = false, ScrollBars = ScrollBars.Both,
                             BorderStyle = BorderStyle.None, BackColor = Tema.Fondo, ForeColor = Tema.Texto, Font = new Font("Consolas", 10), MaxLength = 0 };
    }
    static RichTextBox Colores()
    {
        return new RichTextBox { Dock = DockStyle.Fill, ReadOnly = true, WordWrap = false, ScrollBars = RichTextBoxScrollBars.Both,
                                 BorderStyle = BorderStyle.None, BackColor = Tema.Fondo, ForeColor = Tema.Texto, Font = new Font("Consolas", 10), DetectUrls = false };
    }
    static TextBox Campo()                               // Donde se escribe lo que va por la UART
    {
        return new TextBox { Dock = DockStyle.Bottom, BorderStyle = BorderStyle.None, BackColor = Tema.Campo, ForeColor = Tema.Texto, Font = new Font("Consolas", 10) };
    }

    public Ventana(string abrir)
    {
        ClientSize = new Size(1080, 760);
        MinimumSize = new Size(640, 480);
        StartPosition = FormStartPosition.CenterScreen;
        Font = new Font("Segoe UI", 9);
        ToolStripManager.Renderer = new Tema();
        BackColor = Tema.Panel; ForeColor = Tema.Texto;
        try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch (ArgumentException) { }

        var menu = new MenuStrip();
        var barra = new ToolStrip { GripStyle = ToolStripGripStyle.Hidden, Padding = new Padding(6, 2, 6, 2) };
        ToolStripMenuItem mArchivo = Seccion(menu, "&Archivo"), mPrograma = Seccion(menu, "&Programa"), mSimulador = Seccion(menu, "&Simulador"), mPlaca = Seccion(menu, "P&laca"), mEjemplos = Seccion(menu, "&Ejemplos"), mRendimiento = Seccion(menu, "&Rendimiento"), mAyuda = Seccion(menu, "A&yuda");

        quietos.Add(Opcion(mArchivo, "Nuevo en &C", Keys.Control | Keys.N, delegate { Nuevo(NUEVO_C, false); }));
        quietos.Add(Opcion(mArchivo, "Nuevo en en&samblador", Keys.None, delegate { Nuevo(NUEVO_S, true); }));
        quietos.Add(Opcion(mArchivo, "&Abrir...", Keys.Control | Keys.O, delegate { Abrir(); }));
        Opcion(mArchivo, "&Guardar", Keys.Control | Keys.S, delegate { Guardar(false); });
        Opcion(mArchivo, "Guardar c&omo...", Keys.Control | Keys.Shift | Keys.S, delegate { Guardar(true); });
        mArchivo.DropDownItems.Add(new ToolStripSeparator());
        quietos.Add(Opcion(mArchivo, "&Exportar .hex para Vivado...", Keys.Control | Keys.E, delegate { Exportar(); }));
        mArchivo.DropDownItems.Add(new ToolStripSeparator());
        Opcion(mArchivo, "&Salir", Keys.None, delegate { Close(); });

        quietos.Add(Opcion(mPrograma, "&Compilar", Keys.F7, delegate { Compilar(); }));
        mPrograma.DropDownItems.Add(new ToolStripSeparator());
        quietos.Add(Opcion(mPrograma, "Elegir c&ompilador...", Keys.None, delegate { ElegirCompilador(); }));

        quietos.Add(Opcion(mSimulador, "&Simular en la PC lo compilado", Keys.F5, delegate { Simular(); }));
        activos.Add(Opcion(mSimulador, "&Detener", Keys.Shift | Keys.F5, delegate { detener = true; }));

        quietos.Add(Opcion(mPlaca, "&Cargar el programa en la placa", Keys.F8, delegate { CargarPrograma(); }));
        quietos.Add(Opcion(mPlaca, "Cargar un .&hex en la placa...", Keys.None, delegate { CargarHex(); }));
        quietos.Add(Opcion(mPlaca, "Guardar el programa en la flash de &J10", Keys.None, delegate { CargarPrograma(true); }));
        Opcion(mPlaca, "&Monitor de la placa", Keys.Control | Keys.M, delegate { pestanas.SelectedTab = pPlaca; enviar.Focus(); });
        mPlaca.DropDownItems.Add(new ToolStripSeparator());
        Opcion(mPlaca, "Poner un circuito en la &FPGA (JTAG)...", Keys.None, delegate { Circuito(false); });
        Opcion(mPlaca, "&Grabar un circuito en la flash...", Keys.None, delegate { Circuito(true); });
        Opcion(mPlaca, "Elegir &Vivado...", Keys.None, delegate { ElegirVivado(); });

        quietos.Add(Opcion(mRendimiento, "Medir &todo en la placa", Keys.None, delegate { Medir(null); }));
        mRendimiento.DropDownItems.Add(new ToolStripSeparator());
        foreach (string g in Rendimiento.GRUPOS) { string grupo = g; quietos.Add(Opcion(mRendimiento, "Medir &" + g, Keys.None, delegate { Medir(grupo); })); }
        // Los ejemplos, por lo que muestran; el que no está aquí queda suelto en el menú. Las pruebas revisan el núcleo con COMPROBAR
        string[][] grupos = {
            new[] { "&Juegos" }.Concat(Inicio.JUEGOS).ToArray(),
            new[] { "&2D", "arbolito", "atrapa", "faro", "fractal", "giro", "gpu", "jacaranda", "luciernagas", "mundo", "pintar", "vida", "video" },
            new[] { "&3D", "anillos", "laberinto", "maqueta", "plaza", "raytracer" },
            new[] { "Pe&riféricos", "grabador", "pines", "red", "sonido", "temperatura" },
            new[] { "&Redes de neuronas", "modelo", "tonadas" },
            new[] { "&Cálculo", "flops", "matrices", "pi", "sha256" },
            new[] { "&Núcleo, paso a paso", "pasos", "avisos", "ciclos", "depurar", "ensamblador", "raros" },
            new[] { "&GPU, paso a paso", "cola", "costos", "cuadro", "estirar", "rombo" },
            new[] { "&Pruebas del núcleo", "enteros", "flash", "flotantes", "funciones", "interrupciones", "mandelbrot", "memoria", "tiempos", "trampas" } };
        var submenus = grupos.Select(g => new ToolStripMenuItem(g[0])).ToArray();
        var columnas = new Font("Consolas", 10);         // El nombre y lo que es, en dos columnas
        mEjemplos.DropDownItems.AddRange(submenus);
        mEjemplos.DropDownItems.Add(new ToolStripSeparator());
        foreach (string n in Compilador.Ejemplos())
        {
            string nombre = n;
            int g = Array.FindIndex(grupos, x => x.Skip(1).Contains(Path.GetFileNameWithoutExtension(nombre)));
            var i = Opcion(g < 0 ? mEjemplos : submenus[g], Path.GetFileName(n).PadRight(18) + Compilador.Que(Compilador.Recurso(n)), Keys.None,
                           delegate { Nuevo(Compilador.Recurso(nombre).Replace("\r", ""), nombre.EndsWith(".S")); });
            i.Font = columnas; quietos.Add(i);
        }
        var mPinturas = new ToolStripMenuItem("Pin&turas, que se pintan solas");
        mEjemplos.DropDownItems.Insert(submenus.Length, mPinturas);
        foreach (string n in Compilador.Pinturas())
        {
            string nombre = n;
            quietos.Add(Opcion(mPinturas, Path.GetFileNameWithoutExtension(n), Keys.None, delegate { Pintura(nombre); }));
        }
        mEjemplos.DropDownItems.Add(new ToolStripSeparator());
        // Los programas del usuario, de su carpeta: no van dentro de MISIRI.exe ni al repositorio
        var mMios = new ToolStripMenuItem("&Mis programas");
        mMios.DropDownItems.Add("...");                  // Sin uno, el submenú no se abre
        mMios.DropDownOpening += delegate { ListarMios(mMios); };
        quietos.Add(mMios);
        mEjemplos.DropDownItems.Add(mMios);
        Opcion(mAyuda, "&Manual del programador", Keys.F1, delegate { Web(MANUAL); });
        Opcion(mAyuda, "Descargar un &compilador", Keys.None, delegate { Web(Compilador.Descarga); });

        quietos.Add(Boton(barra, "Compilar  F7", delegate { Compilar(); }));
        barra.Items.Add(new ToolStripSeparator());
        quietos.Add(Boton(barra, "Simular  F5", delegate { Simular(); }));
        quietos.Add(Boton(barra, "Cargar en la placa  F8", delegate { CargarPrograma(); }));
        activos.Add(Boton(barra, "Detener", delegate { detener = true; }));
        barra.Items.Add(new ToolStripSeparator());
        quietos.Add(Boton(barra, "Exportar .hex", delegate { Exportar(); }));

        consola.DoubleClick += delegate { IrAlError(); };
        entrada.HandleCreated += delegate { SendMessage(entrada.Handle, 0x1501, (IntPtr)1, "Lo que escribas aquí le llega al programa simulado por la UART al dar Enter; con la pestaña Pantalla a la vista, cada tecla"); };
        entrada.KeyDown += (s, e) =>
        {
            string t = AlMandar(entrada, e);
            if (t == null) return;
            maquina.Mandar(Encoding.GetEncoding(28591).GetBytes(t));
            entrada.Clear();
        };
        Pestana("Consola", consola); Pestana("Instrucciones", listado);
        selector.Items.Add(new ToolStripSeparator());
        selector.Items.Add(new ToolStripLabel("Simulador:") { ForeColor = Tema.Tenue });
        var simulado = new Panel { Dock = DockStyle.Fill };
        simulado.Controls.Add(salida); simulado.Controls.Add(entrada);    // El primero llena lo que deja el otro
        pSalida = Pestana("Salida", simulado); (pPantalla = Pestana("Pantalla", pantalla)).BackColor = Color.Black; Pestana("Registros", registros);
        selector.Items.Add(new ToolStripSeparator());
        pestanas.SelectedIndexChanged += delegate { MostrarPantalla(); Marcar(); };
        // Con la pantalla a la vista, cada tecla le llega al programa simulado al momento: así se juega
        KeyPreview = true;
        KeyPress += (s, e) =>
        {
            if (!pantalla.Visible || hilo == null || !hilo.IsAlive) return;
            maquina.Mandar(Encoding.GetEncoding(28591).GetBytes(e.KeyChar == '\r' ? "\r\n" : e.KeyChar.ToString()));
            e.Handled = true;
        };
        pPlaca = Pestana("Placa", MonitorSerie());
        Marcar();

        var division = new SplitContainer { Dock = DockStyle.Fill, Orientation = Orientation.Horizontal, SplitterWidth = 6, Size = ClientSize };
        division.Panel1.Controls.Add(editor); division.Panel2.Controls.Add(pestanas); division.Panel2.Controls.Add(selector);
        division.SplitterDistance = 390;
        division.FixedPanel = FixedPanel.Panel2;
        var pie = new StatusStrip { SizingGrip = false, RenderMode = ToolStripRenderMode.ManagerRenderMode };    // Si no, la pinta Windows
        pie.Items.Add(estado); pie.Items.Add(luces); pie.Items.Add(cursor);
        Controls.Add(division); Controls.Add(barra); Controls.Add(menu); Controls.Add(pie);
        MainMenuStrip = menu;

        editor.Caja.TextChanged += delegate
        {
            if (editor.Pintando) return;
            if (compilado != null) estado.Text = "Cambios sin compilar";
            cambiado = true; compilado = null; Titulo();
        };
        editor.Caja.SelectionChanged += delegate { if (!editor.Pintando) cursor.Text = "Renglón " + (editor.Renglon + 1); };
        reloj.Tick += delegate { Refrescar(); };
        FormClosing += Cerrar;
        Tema.BarrasOscuras(this);
        Corriendo(false);
        if (abrir != null && File.Exists(abrir)) Leer(abrir); else Nuevo(NUEVO_C, false);
    }
    protected override void OnHandleCreated(EventArgs e) { base.OnHandleCreated(e); Tema.TituloOscuro(Handle); }

    static ToolStripMenuItem Seccion(MenuStrip m, string texto) { var i = new ToolStripMenuItem(texto); m.Items.Add(i); return i; }
    static ToolStripItem Opcion(ToolStripMenuItem m, string texto, Keys tecla, EventHandler accion)
    {
        var i = new ToolStripMenuItem(texto, null, accion);
        if (tecla != Keys.None) i.ShortcutKeys = tecla;
        m.DropDownItems.Add(i);
        return i;
    }
    static ToolStripItem Boton(ToolStrip b, string texto, EventHandler accion)
    {
        var i = new ToolStripButton(texto, null, accion) { DisplayStyle = ToolStripItemDisplayStyle.Text, Margin = new Padding(0, 1, 6, 2) };
        b.Items.Add(i);
        return i;
    }
    TabPage Pestana(string titulo, Control c)
    {
        var p = new TabPage(titulo) { BackColor = Tema.Fondo, Padding = new Padding(4) };
        p.Controls.Add(c); pestanas.TabPages.Add(p);
        selector.Items.Add(new ToolStripButton(titulo, null, delegate { pestanas.SelectedTab = p; }) { Padding = new Padding(10, 3, 10, 3), Margin = new Padding(0, 0, 1, 0), Tag = p });
        return p;
    }
    void Marcar()
    {
        TabPage esta = pestanas.TabPages[Math.Max(0, pestanas.SelectedIndex)];    // -1: aún sin ventana, saldrá la 0
        foreach (var b in selector.Items.OfType<ToolStripButton>()) b.Checked = b.Tag == esta;
    }
    void Web(string url) { try { Process.Start(url); } catch (System.ComponentModel.Win32Exception) { MessageBox.Show(this, url, "MISIRI"); } }

    // ---------------------------------------------------------------- Archivos
    void Titulo() { Text = (cambiado ? "*" : "") + (archivo == null ? "Sin título" : Path.GetFileName(archivo)) + " - MISIRI"; }

    bool Soltar()                                        // false: el usuario no quiso perder sus cambios
    {
        if (!cambiado) return true;
        DialogResult r = MessageBox.Show(this, "¿Guardar los cambios?", "MISIRI", MessageBoxButtons.YesNoCancel, MessageBoxIcon.Question);
        return r == DialogResult.No || (r == DialogResult.Yes && Guardar(false));
    }
    void Poner(string texto, string ruta, bool asm)
    {
        ensamblador = asm; archivo = ruta; editor.Poner(texto, asm); cambiado = false; compilado = null; teclas = null; Titulo();
        cursor.Text = "Renglón 1"; estado.Text = "Listo";
        consola.Clear(); listado.Clear(); LimpiarSimulador();
    }
    void Nuevo(string texto, bool asm) { if (Soltar()) Poner(texto, null, asm); }
    byte[] teclas;                                       // Las de una pintura: le llegan al programa en cuanto empieza
    void Pintura(string nombre)
    {
        if (!Soltar()) return;
        Poner(Compilador.Recurso("ejemplos/pintar.c").Replace("\r", ""), null, false);
        teclas = Encoding.GetEncoding(28591).GetBytes(Compilador.Recurso(nombre));
        Decir("Es pintar, con las teclas de " + Path.GetFileNameWithoutExtension(nombre) + ": compila, y al simular o cargar en la placa se pinta sola.");
    }
    void Abrir()
    {
        if (!Soltar()) return;
        using (var d = new OpenFileDialog { Filter = "Programas (*.c;*.S)|*.c;*.s|Todos|*.*" })
            if (d.ShowDialog(this) == DialogResult.OK) Leer(d.FileName);
    }
    static readonly string MIOS = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments), "MISIRI");
    void ListarMios(ToolStripMenuItem m)                 // Cada vez que se abre: así sale lo recién guardado
    {
        m.DropDownItems.Clear();
        string[] mios = new string[0];
        try { if (Directory.Exists(MIOS)) mios = Directory.GetFiles(MIOS).Where(f => { string x = Path.GetExtension(f).ToLower(); return x == ".c" || x == ".s"; }).OrderBy(f => f).ToArray(); }
        catch (Exception e) { if (!(e is IOException || e is UnauthorizedAccessException)) throw; Error(e.Message); }
        foreach (string f in mios) { string ruta = f; m.DropDownItems.Add(Path.GetFileName(f), null, delegate { if (Soltar()) Leer(ruta); }); }
        if (mios.Length == 0) m.DropDownItems.Add(new ToolStripMenuItem("Guarda aquí tus programas .c y .S") { Enabled = false });
        m.DropDownItems.Add(new ToolStripSeparator());
        m.DropDownItems.Add("Abrir la carpeta " + MIOS, null, delegate
        {
            try { Directory.CreateDirectory(MIOS); Web(MIOS); }
            catch (Exception e) { if (!(e is IOException || e is UnauthorizedAccessException)) throw; Error(e.Message); }
        });
    }
    void Leer(string ruta)
    {
        try { Poner(File.ReadAllText(ruta).Replace("\r\n", "\n"), ruta, Path.GetExtension(ruta).ToLower() == ".s"); }
        catch (IOException e) { Error(e.Message); }
    }
    bool Guardar(bool preguntar)
    {
        string ruta = archivo;
        if (preguntar || ruta == null)
            using (var d = new SaveFileDialog { Filter = ensamblador ? "Ensamblador (*.S)|*.S" : "C (*.c)|*.c", FileName = archivo == null ? "programa" : Path.GetFileName(archivo) })
            {
                if (d.ShowDialog(this) != DialogResult.OK) return false;
                ruta = d.FileName;
            }
        try { File.WriteAllText(ruta, editor.Contenido, new UTF8Encoding(false)); }
        catch (Exception e) { if (!(e is IOException || e is UnauthorizedAccessException)) throw; Error(e.Message); return false; }
        archivo = ruta; cambiado = false; Titulo();
        return true;
    }
    void Exportar()
    {
        if (!Compilado()) return;
        using (var d = new SaveFileDialog { Filter = "Memoria de programa (*.hex)|*.hex", FileName = archivo == null ? "programa.hex" : Path.GetFileNameWithoutExtension(archivo) + ".hex" })
        {
            if (d.ShowDialog(this) != DialogResult.OK) return;
            try { File.WriteAllText(d.FileName, compilado.Hex); estado.Text = "Guardado: " + d.FileName; Decir(estado.Text); }
            catch (Exception e) { if (!(e is IOException || e is UnauthorizedAccessException)) throw; Error(e.Message); }
        }
    }
    // ---------------------------------------------------------------- Placa
    Control MonitorSerie()
    {
        var arriba = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true, WrapContents = false, Padding = new Padding(0, 0, 0, 4) };
        arriba.Controls.Add(new Label { Text = "Puerto:", AutoSize = true, Margin = new Padding(0, 7, 4, 0) });
        arriba.Controls.Add(puertos); arriba.Controls.Add(conectar);
        var alMomento = new CheckBox { Text = "Cada tecla al momento", AutoSize = true, Margin = new Padding(8, 5, 0, 0) };
        arriba.Controls.Add(alMomento);
        arriba.Controls.Add(new Label { Text = "COM: la UART, a 921600 8N1; USB: el USB 2.0 de la placa. Lo que escribas abajo se manda al dar Enter, o cada tecla, flechas incluidas, con la casilla (para juegos).",
                                        AutoSize = true, ForeColor = Tema.Tenue, Margin = new Padding(8, 7, 0, 0) });
        puertos.DropDown += delegate { ListarPuertos(); };
        conectar.Click += delegate { if (serie == null) Conectar(); else Desconectar(); };
        enviar.KeyDown += (s, e) =>
        {
            if (alMomento.Checked && Flecha(e.KeyData) != null) { e.SuppressKeyPress = true; AlaPlaca(Flecha(e.KeyData)); return; }
            string t = alMomento.Checked && e.KeyCode == Keys.Enter ? null : AlMandar(enviar, e);
            if (t != null && AlaPlaca(t)) enviar.Clear();
        };
        enviar.KeyPress += (s, e) =>
        {
            if (!alMomento.Checked) return;
            e.Handled = true;
            AlaPlaca(e.KeyChar == '\r' ? "\r\n" : e.KeyChar.ToString());
        };
        ListarPuertos();
        var panel = new Panel { Dock = DockStyle.Fill };
        panel.Controls.Add(monitor); panel.Controls.Add(enviar); panel.Controls.Add(arriba);    // El primero llena lo que dejan los otros
        return panel;
    }
    // Lo que manda una caja de un renglón, o null si esa tecla solo se escribe en ella: Enter, lo escrito; ESC, eso
    // mismo; y pegar varios renglones, todos, que si no la caja se quedaría con el primero
    static string AlMandar(TextBox caja, KeyEventArgs e)
    {
        string t = null;
        if (e.KeyCode == Keys.Enter) t = caja.Text + "\r\n";
        else if (e.KeyCode == Keys.Escape) t = "\x1b";
        else if (e.KeyData == (Keys.Control | Keys.V) || e.KeyData == (Keys.Shift | Keys.Insert))
        {
            string p = Clipboard.GetText().Replace("\r", "");
            if (p.IndexOf('\n') >= 0) t = caja.Text + p.TrimEnd('\n').Replace("\n", "\r\n") + "\r\n";
        }
        e.SuppressKeyPress = t != null;
        return t;
    }
    // Las flechas no escriben una letra: van como en una terminal, ESC [ A a D. Con Shift o Ctrl, no
    static string Flecha(Keys k)
    {
        switch (k)
        {
            case Keys.Up:    return "\x1b[A";
            case Keys.Down:  return "\x1b[B";
            case Keys.Right: return "\x1b[C";
            case Keys.Left:  return "\x1b[D";
            default:         return null;
        }
    }
    // Las flechas no llegan a KeyPress, y el TabControl las usaría para cambiar de pestaña: se toman antes
    protected override bool ProcessCmdKey(ref Message msg, Keys keyData)
    {
        string f = Flecha(keyData);
        if (f == null || !pantalla.Visible || hilo == null || !hilo.IsAlive) return base.ProcessCmdKey(ref msg, keyData);
        maquina.Mandar(Encoding.ASCII.GetBytes(f));
        return true;
    }
    bool AlaPlaca(string texto)
    {
        if (cargando || (serie == null && !Conectar())) return false;
        try { serie.Write(texto); return true; }
        catch (Exception x) { if (!(x is IOException || x is InvalidOperationException || x is TimeoutException)) throw; Desconectar(); Error(x.Message); return false; }
    }
    void ListarPuertos()
    {
        object antes = puertos.SelectedItem;
        puertos.Items.Clear();
        puertos.Items.AddRange(Placa.Puertos());
        if (antes != null && puertos.Items.Contains(antes)) puertos.SelectedItem = antes;
        else if (puertos.Items.Count > 0) puertos.SelectedIndex = 0;
    }
    bool Conectar()
    {
        string nombre = puertos.SelectedItem as string;
        if (nombre == null) { Error(Placa.SIN_PUERTO); return false; }
        string error;
        Canal s = Canal.Abrir(nombre, out error);
        if (s == null) { Error(error); return false; }
        s.DataReceived += delegate
        {
            if (cargando) return;
            string t;
            try { t = s.ReadExisting(); } catch (Exception e) { if (!(e is IOException || e is InvalidOperationException)) throw; return; }
            BeginInvoke((Action)(() => Mostrar(t)));
        };
        serie = s; conectar.Text = "Desconectar"; puertos.Enabled = false;
        estado.Text = "Monitor de la placa en " + nombre;
        return true;
    }
    void Desconectar()
    {
        if (serie == null) return;
        try { serie.Dispose(); } catch (Exception e) { if (!(e is IOException || e is UnauthorizedAccessException)) throw; }   // Si el cable ya no está
        serie = null;
        conectar.Text = "Conectar"; puertos.Enabled = true;
    }
    void Mostrar(string t)
    {
        if (monitor.TextLength > 200000) monitor.Text = monitor.Text.Substring(100000);    // Que no crezca sin fin
        int f = t.LastIndexOf('\f');                       // Como en la consola: \f borra lo anterior
        if (f >= 0) { monitor.Clear(); t = t.Substring(f + 1); }
        t = t.Replace("\r", "").Replace("\n", "\r\n");
        for (int k; (k = t.IndexOf('\b')) >= 0; t = t.Substring(k + 1))      // Borra la letra de antes
        {
            monitor.AppendText(t.Substring(0, k));
            if (monitor.TextLength == 0 || monitor.Text[monitor.TextLength - 1] == '\n') continue;
            monitor.Select(monitor.TextLength - 1, 1); monitor.SelectedText = "";
        }
        monitor.AppendText(t);
    }

    void CargarPrograma(bool guardar = false)
    {
        if (Compilado()) CargarEnPlaca(compilado.Palabras, archivo == null ? "el programa" : Path.GetFileName(archivo), guardar, teclas);
    }
    string carpetaHex;
    void CargarHex()
    {
        using (var d = new OpenFileDialog { Filter = "Memoria de programa (*.hex)|*.hex", InitialDirectory = carpetaHex, Title = "¿Qué programa cargo en la placa?" })
        {
            if (d.ShowDialog(this) != DialogResult.OK) return;
            carpetaHex = Path.GetDirectoryName(d.FileName);
            uint[] palabras;
            try { palabras = Compilador.LeerHex(d.FileName); }
            catch (Exception e) { if (!(e is IOException || e is FormatException || e is OverflowException)) throw; Error("No pude leer " + d.FileName + ": " + e.Message); return; }
            CargarEnPlaca(palabras, Path.GetFileName(d.FileName));
        }
    }

    // Abre el puerto del monitor para usar la placa; mientras, él no lee. Siempre se vuelve a abrir: si el cable
    // se desconectó y volvió, el puerto abierto ya no sirve
    Canal Tomar()
    {
        if (cargando) return null;
        Desconectar(); ListarPuertos();
        if (!Conectar()) { Decir("No se cargó en la placa: no se abrió su puerto."); return null; }
        cargando = true; conectar.Enabled = false;
        return serie;
    }

    // En otro hilo: así no se pierde lo primero que imprime el programa. Con guardar, queda en la flash de J10
    void CargarEnPlaca(uint[] palabras, string nombre, bool guardar = false, byte[] entra = null)
    {
        pestanas.SelectedTab = pPlaca;
        Canal s = Tomar();
        if (s == null) return;
        Decir("En la placa, por " + s.PortName + ": esto no es una simulación. Lo que imprime sale en la pestaña Placa.");
        Encabezar(nombre);
        string que = guardar ? "Guardando " + nombre + " en la flash de J10" : "Cargando " + nombre + " en la placa";
        estado.Text = que + "...";
        new Thread(delegate()
        {
            Action<int> avance = p => BeginInvoke((Action)(() => estado.Text = que + ": " + p + " %"));
            string error = guardar ? Placa.Guardar(s, palabras, avance) : Placa.Cargar(s, palabras, avance, entra);
            BeginInvoke((Action)(() =>
            {
                cargando = false; conectar.Enabled = true;
                if (error != null)
                {
                    estado.Text = guardar ? "No se guardó" : "No se cargó";
                    Decir(estado.Text + ": " + error);
                    if (!s.IsOpen) Desconectar();
                    Error(error);
                    return;
                }
                if (guardar) { estado.Text = Placa.GUARDADO; Decir(estado.Text); return; }
                estado.Text = "Corre en la placa: " + nombre + ". Lo que imprime sale aquí.";
                Decir("Cargado: " + nombre + " corre en la placa.");
                try { Mostrar(s.ReadExisting()); } catch (Exception e) { if (!(e is IOException || e is InvalidOperationException)) throw; }
            }));
        }) { IsBackground = true }.Start();
    }

    void Encabezar(string nombre) { monitor.AppendText((monitor.TextLength > 0 ? "\r\n" : "") + "--- " + nombre + " ---\r\n"); }

    // Los programas de rendimiento, uno tras otro, en la FPGA; null: todos. La tabla sale en la consola, y lo que
    // va imprimiendo cada uno, en la pestaña Placa
    void Medir(string grupo)
    {
        pestanas.SelectedIndex = 0;
        consola.Clear();
        Canal s = Tomar();
        if (s == null) return;
        Decir("RENDIMIENTO en la placa, por " + s.PortName + ": corren en la FPGA, y lo que dibujan sale por HDMI1");
        Pintar(consola, "\n" + Rendimiento.TITULO + "\n", Tema.Texto);
        detener = false;
        Corriendo(true);
        string[][] programas = Rendimiento.De(grupo);
        new Thread(delegate()
        {
            string antes = null, error = null;
            for (int k = 0; k < programas.Length && error == null; k++)
            {
                string[] p = programas[k];
                string titulo = p[2] == antes ? "" : "\n" + (antes = p[2]) + "\n", va = "Midiendo en la placa: " + p[0] + " (" + (k + 1) + " de " + programas.Length + ")";
                BeginInvoke((Action)(() => { estado.Text = va; Encabezar(p[0]); }));
                Rendimiento.Medida r = Rendimiento.Medir(s, p, () => detener, t => BeginInvoke((Action)(() => Mostrar(t))));
                error = r.Error;
                BeginInvoke((Action)(() => { Pintar(consola, titulo, Tono("Listo")); Pintar(consola, Rendimiento.Fila(p, r), Tema.Texto); Pintar(consola, Rendimiento.Dicho(r), Tema.Tenue); }));
            }
            BeginInvoke((Action)(() =>
            {
                cargando = false; conectar.Enabled = true;
                Corriendo(false);
                if (!s.IsOpen) Desconectar();
                estado.Text = detener ? "Medición detenida" : error != null ? "No se terminó de medir" : "Listo: medidos en la placa " + programas.Length + " programas";
                Decir(estado.Text + (detener || error == null ? "" : ": " + error));
            }));
        }) { IsBackground = true }.Start();
    }

    // Vivado corre en otro hilo: grabar la flash tarda un par de minutos
    void Circuito(bool flash)
    {
        if (quemando) { Error("Vivado sigue con la placa; espera a que termine."); return; }
        string bit;
        using (var d = new OpenFileDialog { Filter = "Circuito de Vivado (*.bit)|*.bit", InitialDirectory = carpetaBit,
                                            Title = flash ? "¿Qué circuito grabo en la flash?" : "¿Qué circuito pongo en la FPGA?" })
        {
            if (d.ShowDialog(this) != DialogResult.OK) return;
            bit = d.FileName;
        }
        carpetaBit = Path.GetDirectoryName(bit);
        if (Placa.BuscarVivado() == null) { ElegirVivado(); if (Placa.BuscarVivado() == null) return; }
        quemando = true;
        string que = flash ? "Grabando la flash (tarda unos minutos)" : "Poniendo el circuito en la FPGA";
        Decir(que + ": " + bit);
        pestanas.SelectedIndex = 0; estado.Text = que + "...";
        new Thread(delegate()
        {
            string error;
            try { error = Placa.Circuito(bit, flash, l => BeginInvoke((Action)(() => Decir(l)))); }
            catch (Exception e) { if (!(e is IOException || e is UnauthorizedAccessException || e is System.ComponentModel.Win32Exception)) throw; error = e.Message; }
            BeginInvoke((Action)(() =>
            {
                quemando = false;
                string fin = error ?? (flash ? "Grabado: la placa arranca sola con este circuito." : "Listo: el circuito corre en la FPGA (se pierde al apagarla).");
                Decir(fin); estado.Text = fin;
                if (error != null) Error(error);
            }));
        }) { IsBackground = true }.Start();
    }
    void ElegirVivado()
    {
        using (var d = new OpenFileDialog { Filter = "Vivado (vivado.bat)|vivado.bat", Title = "¿Dónde está vivado.bat? Está en la carpeta bin de Vivado" })
            if (d.ShowDialog(this) == DialogResult.OK) { Placa.ElegirVivado(d.FileName); estado.Text = "Vivado: " + d.FileName; }
    }
    void Error(string texto) { MessageBox.Show(this, texto, "MISIRI", MessageBoxButtons.OK, MessageBoxIcon.Warning); }
    void Cerrar(object s, FormClosingEventArgs e)
    {
        if (quemando) { Error("Vivado sigue con la placa; cortarlo a la mitad puede dejar la flash a medias."); e.Cancel = true; return; }
        if (cargando) { Error("La placa está ocupada: espera a que termine, o detén la medición."); e.Cancel = true; return; }
        if (!Soltar()) { e.Cancel = true; return; }
        Desconectar();
        detener = true;
        if (hilo != null) hilo.Join();
    }

    // ---------------------------------------------------------------- Compilar
    void ElegirCompilador()
    {
        using (var d = new OpenFileDialog { Filter = "GCC para RISC-V|*gcc.exe", Title = "¿Dónde está el compilador de RISC-V?" })
            if (d.ShowDialog(this) == DialogResult.OK) { Compilador.Elegir(d.FileName); compilado = null; estado.Text = "Compilador: " + d.FileName; }
    }

    // Simular, cargar y exportar usan lo último que se compiló. Con cambios sin compilar, primero hay que compilar
    bool Compilado()
    {
        return compilado != null || (MessageBox.Show(this, "Hay cambios sin compilar. ¿Compilar ahora?", "MISIRI", MessageBoxButtons.YesNo,
                                                     MessageBoxIcon.Question) == DialogResult.Yes && Compilar());
    }

    bool Compilar()
    {
        compilado = null;
        string nombre = archivo == null ? (ensamblador ? "programa.S" : "programa.c") : Path.GetFileName(archivo);
        consola.Clear(); listado.Clear();
        pestanas.SelectedIndex = 0;
        Decir("Compilando " + nombre + "...");
        Cursor = Cursors.WaitCursor; estado.Text = "Compilando..."; Refresh();
        string temporal = null;
        Compilacion c;
        try
        {
            // Se compila lo que se ve, esté guardado o no. Va junto al original por si incluye otros archivos
            string carpeta = archivo != null ? Path.GetDirectoryName(archivo) : Path.GetTempPath();
            temporal = Path.Combine(carpeta, "~misiri" + Process.GetCurrentProcess().Id + (ensamblador ? ".S" : ".c"));    // Otra ventana puede estar compilando ahí
            File.WriteAllText(temporal, editor.Contenido, new UTF8Encoding(false));
            c = Compilador.Compilar(temporal);
        }
        catch (Exception e)
        {
            if (!(e is IOException || e is UnauthorizedAccessException || e is System.ComponentModel.Win32Exception)) throw;
            c = new Compilacion { Mensajes = e.Message };
        }
        finally { Cursor = Cursors.Default; if (temporal != null) try { File.Delete(temporal); } catch (IOException) { } }

        int errores = 0, avisos = 0;
        foreach (string l in c.Mensajes.Split('\n'))
        {
            if (l.Trim() == "") continue;
            Decir(Regex.Replace(l.TrimEnd(), @"[^\s""]*~misiri\d+\.[cS]", nombre));
            if (Regex.IsMatch(l, @"\berror:")) errores++; else if (Regex.IsMatch(l, @"\b(warning|aviso):")) avisos++;
        }
        if (c.Bien && c.Palabras.Length > 8191) { c.Bien = false; Decir("No cabe: el programa ocupa " + c.Palabras.Length * 4 + " bytes y hay 32,764"); }
        string cuenta = avisos == 0 ? "sin avisos" : avisos + (avisos == 1 ? " aviso" : " avisos");
        if (!c.Bien)
        {
            estado.Text = "No compiló" + (errores == 0 ? "" : ": " + errores + (errores == 1 ? " error" : " errores") + ", " + cuenta);
            Decir(estado.Text + (errores == 0 ? "" : ". Doble clic en un error lleva a su renglón."));
            return false;
        }
        compilado = c;
        listado.Text = c.Listado.Replace("\r", "").Replace("\n", "\r\n");
        estado.Text = string.Format("Compilado: ROM {0:N0} de 32,764 bytes, RAM {1:N0} de 131,072 más la pila, {2}",
                                    c.Palabras.Length * 4, c.Ram, cuenta);
        Decir(estado.Text + (avisos == 0 ? "" : ". Doble clic en un aviso lleva a su renglón."));
        return true;
    }

    void IrAlError()
    {
        int n = consola.GetLineFromCharIndex(consola.SelectionStart);
        string[] lineas = consola.Lines;
        Match m = Regex.Match(n < lineas.Length ? lineas[n] : "", @"^== [^:]+:(\d+):");
        if (m.Success) editor.Ir(int.Parse(m.Groups[1].Value) - 1);
    }
    // Lo que dice la aplicación lleva == adelante y color, para no confundirlo con lo que imprime el programa
    void Decir(string texto) { Decir(consola, texto); }
    static void Decir(RichTextBox caja, string texto)
    {
        if (caja.TextLength > 0 && !caja.Text.EndsWith("\n")) Pintar(caja, "\n", Tema.Texto);
        Pintar(caja, "== " + texto + "\n", Tono(texto));
    }
    static Color Tono(string t)
    {
        if (Regex.IsMatch(t, @"\berror:|^No |undefined reference|trampa|resultado -?\d", RegexOptions.IgnoreCase)) return Color.FromArgb(244, 135, 113);
        if (Regex.IsMatch(t, @"\b(warning|aviso):|detenida", RegexOptions.IgnoreCase)) return Color.FromArgb(220, 180, 90);
        if (Regex.IsMatch(t, @"^(Compilado|Cargado|Guardado|Grabado|Listo)|terminó bien")) return Color.FromArgb(137, 209, 133);
        if (Regex.IsMatch(t, @"^\s*\d*\s*\|")) return Tema.Texto;           // El renglón que señala gcc
        return Color.FromArgb(120, 180, 230);
    }
    static void Pintar(RichTextBox caja, string texto, Color color)
    {
        caja.SelectionStart = caja.TextLength; caja.SelectionLength = 0;
        caja.SelectionColor = color;
        caja.AppendText(texto);
    }

    // ---------------------------------------------------------------- Simular
    void LimpiarSimulador() { salida.Clear(); registros.Clear(); luces.Text = ""; mostrado = 0; }
    void Preparar()
    {
        Array.Clear(maquina.Rom, 0, maquina.Rom.Length);
        Array.Copy(compilado.Palabras, maquina.Rom, compilado.Palabras.Length);
        // En el circuito estos empiezan con cualquier cosa. Un valor raro ayuda a notar que no se inicializaron
        for (int k = 1; k < 32; k++) maquina.X[k] = 0xDEADBEEF;
        for (int k = 0; k < maquina.Ram.Length; k++) maquina.Ram[k] = 0xDEADBEEF;
        maquina.Reiniciar();
        LimpiarSimulador();
    }
    void Corriendo(bool si)
    {
        foreach (var i in quietos) i.Enabled = !si;
        foreach (var i in activos) i.Enabled = si;
        editor.Caja.ReadOnly = si;
    }
    void Simular()
    {
        if (!Compilado()) return;
        Preparar();
        if (teclas != null) { maquina.Mandar(teclas); pestanas.SelectedTab = pPantalla; }
        else if (!pantalla.Visible) pestanas.SelectedTab = pSalida;    // Quien está viendo la pantalla simulada, ahí se queda
        Decir(salida, "SIMULACIÓN en la PC, no en la placa: cuenta los mismos ciclos que el circuito");
        inicio = salida.TextLength;
        detener = false;
        hilo = new Thread(delegate()
        {
            using (var bocinas = new Bocinas())
            {
                maquina.Aparatos.Suena = bocinas.Poner;
                while (!detener && !maquina.Termino) maquina.Correr(maquina.Ciclos + 10000);
            }
        }) { IsBackground = true, Priority = ThreadPriority.BelowNormal };   // La ventana primero, aunque la PC esté ocupada
        Corriendo(true);
        hilo.Start();
        reloj.Start();
    }
    void Refrescar()
    {
        bool acabo = hilo == null || !hilo.IsAlive;
        string nuevo;
        lock (maquina.Consola)
        {
            // Solo se muestra el final de lo que no cabe: un ciclo infinito imprimiría sin parar
            if (maquina.Consola.Length - mostrado > 200000) { mostrado = maquina.Consola.Length - 100000; salida.Clear(); inicio = 0; }
            nuevo = maquina.Consola.ToString(mostrado, maquina.Consola.Length - mostrado);
            mostrado = maquina.Consola.Length;
            if (mostrado > 4000000) { maquina.Consola.Clear(); mostrado = 0; }
        }
        if (nuevo != "")
        {
            if (salida.TextLength > 400000) { salida.Clear(); inicio = 0; }
            int f = nuevo.LastIndexOf('\f');               // \f borra lo que lleva impreso el programa: así se anima
            if (f >= 0)
            {
                salida.Select(inicio, salida.TextLength - inicio);
                salida.ReadOnly = false;                     // Si no, no deja borrar
                salida.SelectedText = "";
                salida.ReadOnly = true;
                nuevo = nuevo.Substring(f + 1);
            }
            Pintar(salida, nuevo, Tema.Texto);
        }
        long instrucciones = maquina.Instrucciones, ciclos = maquina.Ciclos;   // En ese orden: el simulador sigue corriendo
        string cuenta = string.Format("{0:N0} ciclos ({1} en la placa), {2:N0} instrucciones, {3:N0} ciclos de espera",
                                      ciclos, Maquina.Tiempo(ciclos), instrucciones, maquina.Esperas);
        estado.Text = (!acabo ? "Simulando: " : !maquina.Termino ? "Simulación detenida: " : maquina.Resultado == 0 ? "Simulación: terminó bien; " :
                       "Simulación: " + Final(maquina.Resultado) + "; ") + cuenta;
        luces.Text = maquina.Placa();
        MostrarPantalla();
        if (!acabo) return;
        reloj.Stop();
        Corriendo(false);
        Decir(salida, estado.Text);
        MostrarRegistros();
    }
    void MostrarPantalla()
    {
        if (maquina.PantallaCambios == pantallaVista || !pantalla.Visible) return;   // Componer 1920 x 1080 cuesta: solo si se ve
        pantallaVista = maquina.PantallaCambios;
        int ancho, alto;
        maquina.Componer(pixeles, out ancho, out alto);
        var b = (Bitmap)pantalla.Image;
        if (b.Width != ancho)                            // Cambió VIDEO_MODO
        {
            pantalla.Image = new Bitmap(ancho, alto, System.Drawing.Imaging.PixelFormat.Format32bppRgb);
            b.Dispose();
            b = (Bitmap)pantalla.Image;
        }
        var d = b.LockBits(new Rectangle(0, 0, ancho, alto), System.Drawing.Imaging.ImageLockMode.WriteOnly, b.PixelFormat);
        Marshal.Copy(pixeles, 0, d.Scan0, ancho * alto);
        b.UnlockBits(d);
        pantalla.Invalidate();
    }
    static string Final(uint r)
    {
        return (r & 0xFFFFFFE0) == 0xBAD00000 ? "trampa inesperada, causa " + (r & 31) + " (ver el manual)" : "terminó con resultado " + (int)r;
    }
    void MostrarRegistros()
    {
        var s = new StringBuilder();
        for (int k = 0; k < 16; k++)
        {
            foreach (int j in new[] { k, k + 16 })
                s.AppendFormat("x{0,-2} {1,-4} {2:x8} {3,11} {4,13}     ", j, ABI[j], maquina.X[j], (int)maquina.X[j],
                               BitConverter.ToSingle(BitConverter.GetBytes(maquina.X[j]), 0).ToString("g6"));
            s.Append("\r\n");
        }
        s.AppendFormat("\r\npc {0:x8}   mepc {1:x8}   mcause {2:x8}   mtval {3:x8}   mtvec {4:x8}   mie {5:x2}   mip {6:x2}   fflags {7:x2}",
                       maquina.PC, maquina.mepc, maquina.mcause, maquina.mtval, maquina.mtvec, maquina.mie, maquina.mip, maquina.fflags);
        registros.Text = s.ToString();
        registros.Select(0, 0);
    }
}

// Editor de texto con números de renglón y colores
class Editor : Panel
{
    class Margen : Panel { public Margen() { DoubleBuffered = true; } }

    [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, int msg, ref Point w, IntPtr l);
    [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr h, int msg, IntPtr w, out IntPtr l);
    const int EM_POSFROMCHAR = 0xD6, EM_GETOLEINTERFACE = 0x43C;

    public readonly RichTextBox Caja = new RichTextBox { Dock = DockStyle.Fill, BorderStyle = BorderStyle.None, AcceptsTab = true, WordWrap = false,
        DetectUrls = false, HideSelection = false, Font = new Font("Consolas", 11), BackColor = Tema.Fondo, ForeColor = Tema.Texto };
    readonly Margen margen = new Margen { Dock = DockStyle.Left, Width = 52, BackColor = Tema.Fondo };
    readonly System.Windows.Forms.Timer espera = new System.Windows.Forms.Timer { Interval = 350 };
    public bool Pintando;
    bool pendiente;                                      // Ya se pidió colorear lo que se ve
    Regex reglas;
    dynamic documento;                                   // ITextDocument: colorea sin mover el cursor
    Match[] partes = new Match[0];                       // Lo que lleva color; null: ya se pintó

    static readonly Regex C = new Regex(@"(?<com>//.*|/\*[\s\S]*?\*/)|(?<tex>""(?:\\.|[^""\\\n])*""|'(?:\\.|[^'\\\n])*')|(?<pre>^[ \t]*#\w+)|" +
        @"(?<pal>\b(?:asm|break|case|char|const|continue|default|do|double|else|enum|extern|float|for|if|inline|int|long|return|short|signed|sizeof|static|struct|switch|typedef|union|unsigned|void|volatile|while|u8|u16|u32|u64|s8|s16|s32|s64)\b)|" +
        @"(?<num>\b(?:0x[0-9a-fA-F]+|\d+\.?\d*)[uUfFlL]*\b)", RegexOptions.Multiline | RegexOptions.Compiled);
    static readonly Regex S = new Regex(@"(?<com>#.*)|(?<tex>""(?:\\.|[^""\\\n])*"")|(?<pre>(?<![\w.])\.\w+)|(?<pal>^[ \t]*(?:\w+:)?[ \t]*[a-z][\w.]*(?!:)\b)|" +
        @"(?<num>\b(?:0x[0-9a-fA-F]+|\d+)\b)", RegexOptions.Multiline | RegexOptions.Compiled);

    public Editor()
    {
        Dock = DockStyle.Fill;
        Controls.Add(Caja); Controls.Add(margen);
        margen.Paint += Numeros;
        Caja.VScroll += delegate { Moverse(); };
        Caja.Resize += delegate { Moverse(); };
        Caja.TextChanged += delegate { margen.Invalidate(); if (!Pintando) { partes = new Match[0]; espera.Stop(); espera.Start(); } };
        espera.Tick += delegate { espera.Stop(); Colorear(); };
        Caja.KeyDown += Teclas;
        Caja.HandleCreated += delegate
        {
            IntPtr p;
            if (SendMessage(Caja.Handle, EM_GETOLEINTERFACE, IntPtr.Zero, out p) != IntPtr.Zero && p != IntPtr.Zero)
            {
                documento = Marshal.GetObjectForIUnknown(p);
                Marshal.Release(p);
            }
        };
    }

    public string Contenido { get { return Caja.Text; } }
    public int Renglon { get { return Caja.GetLineFromCharIndex(Caja.SelectionStart); } }

    public void Poner(string texto, bool ensamblador)
    {
        reglas = ensamblador ? S : C;
        Pintando = true; Caja.Text = texto; Pintando = false;
        Caja.Select(0, 0);
        Colorear();
        Caja.ClearUndo();
    }
    public void Ir(int renglon)
    {
        int desde = Caja.GetFirstCharIndexFromLine(renglon);
        if (desde < 0) return;
        Caja.Select(desde, Caja.Lines[renglon].Length);
        Caja.ScrollToCaret();
        Caja.Focus();
    }

    void Teclas(object s, KeyEventArgs e)
    {
        if (e.KeyCode == Keys.Tab && !e.Control && !e.Shift) { Caja.SelectedText = "    "; e.SuppressKeyPress = true; }
        else if (e.KeyCode == Keys.Enter && !e.Control)  // El renglón nuevo empieza donde el anterior
        {
            int ini = Caja.GetFirstCharIndexOfCurrentLine();
            string antes = Caja.Text.Substring(ini, Math.Max(0, Caja.SelectionStart - ini));
            Caja.SelectedText = "\n" + Regex.Match(antes, @"^[ \t]*").Value + (antes.TrimEnd().EndsWith("{") ? "    " : "");
            e.SuppressKeyPress = true;
        }
        else if (e.Control && e.KeyCode == Keys.V)       // Solo el texto, sin formato
        {
            if (Clipboard.ContainsText()) Caja.SelectedText = Clipboard.GetText().Replace("\r\n", "\n");
            e.SuppressKeyPress = true;
        }
    }

    // Busca las partes con color en todo el texto, pero solo pinta las que se ven: cada una tarda 0.1 ms, y un
    // programa largo tiene miles. Las demás se pintan al llegar a ellas
    public void Colorear()
    {
        if (reglas == null || Caja.Handle == IntPtr.Zero || documento == null) return;    // Pedir Handle crea el control, y con él documento
        partes = reglas.Matches(Caja.Text).Cast<Match>().ToArray();
        Pintar(delegate { documento.Range(0, Caja.TextLength).Font.ForeColor = ColorTranslator.ToWin32(Tema.Texto); });
        ColorearVista();
    }
    void Moverse()                                       // Se ven otros renglones
    {
        margen.Invalidate();
        if (pendiente || !Caja.IsHandleCreated) return;
        pendiente = true;                                // Después, no aquí: Caja todavía se está moviendo y colorear la rompe
        Caja.BeginInvoke((Action)(() => { pendiente = false; ColorearVista(); }));
    }
    void ColorearVista()
    {
        if (partes.Length == 0) return;
        int desde = Caja.GetFirstCharIndexFromLine(Caja.GetLineFromCharIndex(Caja.GetCharIndexFromPosition(new Point(0, 2))));
        int hasta = Caja.GetFirstCharIndexFromLine(Caja.GetLineFromCharIndex(Caja.GetCharIndexFromPosition(new Point(0, Caja.Height))) + 1);
        if (hasta < 0) hasta = int.MaxValue;             // El último renglón se ve
        Pintar(delegate
        {
            for (int k = 0; k < partes.Length; k++)
            {
                Match m = partes[k];
                if (m == null || m.Index >= hasta || m.Index + m.Length <= desde) continue;
                documento.Range(m.Index, m.Index + m.Length).Font.ForeColor = ColorTranslator.ToWin32(
                    m.Groups["com"].Success ? Color.FromArgb(106, 153, 85) : m.Groups["tex"].Success ? Color.FromArgb(206, 145, 120) :
                    m.Groups["pal"].Success ? Color.FromArgb(86, 156, 214) : m.Groups["pre"].Success ? Color.FromArgb(197, 134, 192) : Color.FromArgb(181, 206, 168));
                partes[k] = null;                        // Ya está
            }
        });
    }
    void Pintar(Action colores)                          // Deshacer no cuenta los colores, y el programa no cambió
    {
        bool fija = Caja.ReadOnly;                       // Mientras se simula: así tampoco dejaría cambiar los colores
        Pintando = true; Caja.ReadOnly = false;
        documento.Undo(-9999995);                        // tomSuspend
        colores();
        documento.Undo(-9999994);                        // tomResume
        Caja.ReadOnly = fija;
        Pintando = false;
    }

    void Numeros(object s, PaintEventArgs e)
    {
        int primero = Caja.GetLineFromCharIndex(Caja.GetCharIndexFromPosition(new Point(0, 2)));
        int total = Math.Max(1, Caja.GetLineFromCharIndex(Caja.TextLength) + 1);
        for (int k = primero; k < total; k++)
        {
            int c = Caja.GetFirstCharIndexFromLine(k);
            if (c < 0) break;
            Point lugar = Point.Empty;                   // Caja.GetPositionFromCharIndex copia todo el texto cada vez
            SendMessage(Caja.Handle, EM_POSFROMCHAR, ref lugar, new IntPtr(c));
            int y = lugar.Y;
            if (y > Caja.Height) break;
            TextRenderer.DrawText(e.Graphics, (k + 1).ToString(), Caja.Font, new Rectangle(0, y, margen.Width - 8, Caja.Font.Height + 2),
                                  Tema.Tenue, TextFormatFlags.Right | TextFormatFlags.NoPadding);
        }
    }
}
