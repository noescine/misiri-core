// Ventana: el chip a la izquierda y, a la derecha, el recorrido, las capas y la cuenta. El dibujo se rehace nada más cuando algo cambia.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

class Lienzo : Control                                   // Donde pinta la tarjeta gráfica
{
    public Lienzo() { SetStyle(ControlStyles.Opaque | ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.Selectable, true); TabStop = true; }
    protected override CreateParams CreateParams { get { CreateParams p = base.CreateParams; p.ClassStyle |= 0x20; return p; } }   // CS_OWNDC
    protected override bool IsInputKey(Keys k) { return true; }
}

class Renglon { public string Texto; public Color Tinta = Color.Empty; public int Nivel, Capa = -1; public object Que; public bool Titulo; }
class Lista : ListBox                                    // Con colores, casillas y títulos
{
    public Func<Renglon, bool> Marcada, Actual; public int Casilla;
    public Lista() { DrawMode = DrawMode.OwnerDrawFixed; BorderStyle = BorderStyle.None; BackColor = Tema.Fondo; ForeColor = Tema.Texto; IntegralHeight = false; SetStyle(ControlStyles.OptimizedDoubleBuffer, true); HandleCreated += delegate { SetWindowTheme(Handle, "DarkMode_Explorer", null); }; }
    [DllImport("uxtheme.dll", CharSet = CharSet.Unicode)] static extern int SetWindowTheme(IntPtr h, string app, string lista);
    protected override void OnDrawItem(DrawItemEventArgs e)
    {
        if (e.Index < 0 || e.Index >= Items.Count) return; var r = (Renglon)Items[e.Index]; int h = e.Bounds.Height, x = e.Bounds.X + 8 + r.Nivel * 14, y = e.Bounds.Y; bool este = Actual != null ? Actual(r) : (e.State & DrawItemState.Selected) != 0;
        using (var b = new SolidBrush(este && !r.Titulo ? Color.FromArgb(9, 71, 113) : BackColor)) e.Graphics.FillRectangle(b, e.Bounds);
        if (r.Capa >= 0) { Casilla = x + h - 4; using (var p = new Pen(Tema.Tenue)) e.Graphics.DrawRectangle(p, x, y + 5, h - 11, h - 11); if (Marcada(r)) using (var b = new SolidBrush(Tema.Texto)) e.Graphics.FillRectangle(b, x + 3, y + 8, h - 16, h - 16); x += h - 4; }
        if (r.Tinta != Color.Empty) { using (var b = new SolidBrush(r.Tinta)) e.Graphics.FillRectangle(b, x, y + 5, h - 10, h - 10); x += h - 3; }
        TextRenderer.DrawText(e.Graphics, r.Texto, r.Titulo ? new Font(Font, FontStyle.Bold) : Font, new Rectangle(x, y, e.Bounds.Right - x, h), r.Titulo ? Tema.Tenue : ForeColor, TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix);
    }
}
class Barra : Control                                    // Una perilla que corre de 0 a 1
{
    double v; public event Action Movida; public string Dice = "";
    public Barra() { SetStyle(ControlStyles.OptimizedDoubleBuffer | ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint, true); }
    public double Vale { get { return v; } set { v = Math.Max(0, Math.Min(1, value)); Invalidate(); } }
    void Mover(MouseEventArgs e) { if (e.Button != MouseButtons.Left) return; Vale = (e.X - 8.0) / (Width - 16); if (Movida != null) Movida(); }
    protected override void OnMouseDown(MouseEventArgs e) { Mover(e); } protected override void OnMouseMove(MouseEventArgs e) { Mover(e); }
    protected override void OnPaint(PaintEventArgs e)
    {
        e.Graphics.Clear(Tema.Panel); TextRenderer.DrawText(e.Graphics, Dice, Font, new Point(3, 0), Tema.Texto); int y = Height - 10, x = 8 + (int)(v * (Width - 16)); e.Graphics.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
        using (var p = new Pen(Tema.Borde, 4)) e.Graphics.DrawLine(p, 8, y, Width - 8, y); using (var p = new Pen(Tema.Acento, 4)) e.Graphics.DrawLine(p, 8, y, x, y); using (var b = new SolidBrush(Tema.Texto)) e.Graphics.FillEllipse(b, x - 6, y - 6, 12, 12);
    }
}
class Linea : Control                                    // La cuenta en el tiempo: qué sección se mueve y cuándo
{
    public Ciclo[] Ciclos = new Ciclo[0]; public double T; public event Action<double> Movida; Bitmap fondo; int margen;
    public Linea() { SetStyle(ControlStyles.OptimizedDoubleBuffer | ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint, true); Resize += delegate { Rehacer(); }; }
    public void Rehacer() { if (fondo != null) fondo.Dispose(); fondo = null; Invalidate(); }
    double Escala { get { return (Width - margen - 8.0) / Math.Max(1, Ciclos.Length * Cuenta.CICLO); } }
    void Mover(MouseEventArgs e) { if (e.Button == MouseButtons.Left && Ciclos.Length > 0 && Movida != null) Movida(Math.Max(0, Math.Min(Ciclos.Length * (double)Cuenta.CICLO - 1, (e.X - margen) / Escala))); }
    protected override void OnMouseDown(MouseEventArgs e) { Mover(e); } protected override void OnMouseMove(MouseEventArgs e) { Mover(e); }
    protected override void OnPaint(PaintEventArgs e)
    {
        if (fondo == null && Width > 200) Pintar(); if (fondo != null) e.Graphics.DrawImageUnscaled(fondo, 0, 0);
        if (Ciclos.Length > 0) using (var p = new Pen(Color.White, 2)) { float x = (float)(margen + T * Escala); e.Graphics.DrawLine(p, x, 0, x, Height); }
    }
    void Pintar()
    {
        fondo = new Bitmap(Width, Height); using (var g = Graphics.FromImage(fondo))
        {
            g.Clear(Tema.Fondo); int n = Datos.Secciones.Length - 1, cab = Font.Height + 6, h = Math.Max(8, (Height - cab - 4) / n); margen = TextRenderer.MeasureText("El contador del programa", Font).Width + 24; double k = Escala; var fija = new Rectangle(0, 0, margen - 10, h);
            for (int i = 0; i < Ciclos.Length; i++)
            {
                float x0 = (float)(margen + i * (double)Cuenta.CICLO * k), an = (float)(Cuenta.CICLO * k); if ((i & 1) == 1) using (var b = new SolidBrush(Tema.Panel)) g.FillRectangle(b, x0, 0, an, Height);
                TextRenderer.DrawText(g, Ciclos[i].Orden, Font, new Rectangle((int)x0 + 4, 2, (int)an - 6, cab), Tema.Texto, TextFormatFlags.EndEllipsis);
                for (int s = 0; s < n; s++) for (int j = 0; j < Cuenta.PEDAZOS; j++)
                {
                    int c = Ciclos[i].Actividad[s][j]; if (c == 0) continue; float a = (float)Math.Min(1, 0.25 + Math.Log10(1 + c) / 2.6);
                    using (var b = new SolidBrush(Color.FromArgb((int)(255 * a), Escena.ColorSeccion[s]))) g.FillRectangle(b, x0 + an * j / Cuenta.PEDAZOS, cab + s * h + 1, Math.Max(1, an / Cuenta.PEDAZOS), h - 2);
                }
                foreach (Paso p in Ciclos[i].Pasos) using (var b = new SolidBrush(Color.White)) g.FillRectangle(b, (float)(x0 + p.T * k) - 1, cab + p.Seccion * h, 2, h);
            }
            for (int s = 0; s < n; s++) { using (var b = new SolidBrush(Escena.ColorSeccion[s])) g.FillRectangle(b, 6, cab + s * h + 2, h - 4, h - 4); TextRenderer.DrawText(g, Guia.NombreSeccion(s), Font, new Rectangle(h + 6, cab + s * h, margen - h - 8, h), Tema.Texto, TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis); }
        }
    }
}

partial class Ventana : Form
{
    static readonly int[] CAPAS = { Escena.TM2, Escena.TM1, Escena.M5, Escena.M4, Escena.M3, Escena.M2, Escena.M1, Escena.CONT, Escena.BLOQUE, Escena.POLY, Escena.ACTIV, Escena.ACTIV_P, Escena.POZO };
    static readonly string[] NOMBRES = { "Metal grueso 2: corriente", "Metal grueso 1: corriente", "Metal 5: señales, de lado a lado", "Metal 4: señales, de arriba a abajo", "Metal 3: señales, de lado a lado", "Metal 2: señales, de arriba a abajo", "Metal 1: por dentro de las compuertas", "Contactos: del silicio al metal 1", "Compuertas, del color de su parte", "Polisilicio: la llave del transistor", "Silicio, por donde pasa la corriente (N)", "Silicio, por donde pasa la corriente (P)", "Pozo: aísla a los transistores P" };
    readonly Lienzo lienzo = new Lienzo(); readonly Panel lado = new Panel(), abajo = new Panel(), hojaGuia = new Panel(), hojaCapas = new Panel(), hojaCuenta = new Panel(); readonly Linea linea = new Linea();
    readonly TextBox busca = new TextBox(), numA = new TextBox(), numB = new TextBox(); readonly ToolStrip pestanas = new ToolStrip(); readonly ToolStripButton[] pest = new ToolStripButton[3];
    readonly Lista paradas = new Lista(), capas = new Lista(), pasos = new Lista(), enlaces = new Lista(); readonly RichTextBox textoGuia = new RichTextBox(), info = new RichTextBox(), textoCuenta = new RichTextBox();
    readonly Barra separa = new Barra(), velocidad = new Barra(); readonly CheckBox pela = new CheckBox(), secciones = new CheckBox(), sigueCam = new CheckBox(); readonly ComboBox cual = new ComboBox(); readonly Button toca = new Button(), anda = new Button();
    readonly Escena s = new Escena(); readonly double e; IntPtr dc; bool lista, falta = true; readonly Stopwatch reloj = Stopwatch.StartNew(); double antes;
    List<Parada> guia; int parada = -1, foco = -1; readonly bool[] prendida = Enumerable.Repeat(true, Escena.CAPAS).ToArray(); double separaVa; bool guiaSola; double guiaSigue;
    Camara de, a; double[] vuelo; double vaEn, dura;     // El vuelo de una vista a otra
    int celda = -1, red = -1; Ciclo[] ciclos = new Ciclo[0]; int[][] luces; double t; bool corre; int cicloPuesto = -1, pasoVa = -1; readonly List<Paso> todos = new List<Paso>(); readonly List<int> deCiclo = new List<int>(); bool lucesCambian = true;
    double[][] centroParte, centroSeccion; readonly List<KeyValuePair<string, double[]>> centroMemoria = new List<KeyValuePair<string, double[]>>(); string dice = "Leyendo el chip...";

    public Ventana()
    {
        using (Graphics g = CreateGraphics()) e = g.DpiX / 96; Text = "MISIRI: el chip por dentro"; Font = new Font("Segoe UI", 9.5f); BackColor = Tema.Panel; ForeColor = Tema.Texto; ClientSize = new Size(P(1500), P(880)); MinimumSize = new Size(P(1000), P(640)); StartPosition = FormStartPosition.CenterScreen; WindowState = FormWindowState.Maximized; KeyPreview = true;
        try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch (ArgumentException) { }
        lienzo.Dock = DockStyle.Fill; lado.Dock = DockStyle.Right; lado.Width = P(410); lado.Padding = new Padding(P(8)); abajo.Dock = DockStyle.Bottom; abajo.Height = P(196); abajo.Visible = false; linea.Dock = DockStyle.Fill; linea.Font = new Font("Segoe UI", 8f); abajo.Controls.Add(linea);
        Controls.Add(lienzo); Controls.Add(abajo); Controls.Add(lado); Armar(); Tema.BarrasOscuras(this); Load += delegate { Tema.TituloOscuro(Handle); }; Shown += delegate { Encender(); };
        lienzo.Paint += delegate { falta = true; if (lista) Cuadro(); else using (Graphics g = lienzo.CreateGraphics()) { g.Clear(Color.FromArgb(8, 10, 16)); TextRenderer.DrawText(g, dice, new Font("Segoe UI", 14), lienzo.ClientRectangle, Tema.Texto, TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter); } };
        lienzo.Resize += delegate { falta = true; }; lienzo.MouseDown += Baja; lienzo.MouseMove += Mueve; lienzo.MouseUp += Sube; lienzo.MouseDoubleClick += Doble; lienzo.MouseWheel += Rueda; KeyDown += Tecla; Application.Idle += delegate { Ocioso(); };
    }
    int P(double v) { return (int)Math.Round(v * e); }

    // ---- El lado derecho
    void Armar()
    {
        busca.Dock = DockStyle.Top; Campo(busca); busca.KeyDown += delegate(object o, KeyEventArgs k) { if (k.KeyCode == Keys.Enter) { k.SuppressKeyPress = true; Buscar(busca.Text.Trim()); } }; SendMessage(busca.Handle, 0x1501, (IntPtr)1, "Busca una compuerta o un cable por su nombre, y Enter");
        pestanas.Dock = DockStyle.Top; pestanas.GripStyle = ToolStripGripStyle.Hidden; pestanas.Renderer = new Tema(); pestanas.AutoSize = false; pestanas.Height = P(34); pestanas.Padding = new Padding(0, P(6), 0, 0); string[] n = { "Recorrido", "Capas y partes", "Una cuenta" };
        for (int i = 0; i < 3; i++) { int k = i; pest[i] = new ToolStripButton(n[i]) { AutoSize = false, Width = P(117), Height = P(28), Font = new Font(Font, FontStyle.Bold) }; pest[i].Click += delegate { Hoja(k); }; pestanas.Items.Add(pest[i]); }
        var ayuda = new ToolStripButton("?") { AutoSize = false, Width = P(28), Height = P(28), Font = new Font(Font, FontStyle.Bold), Alignment = ToolStripItemAlignment.Right, ToolTipText = "Cómo se usa: visita guiada (F1)" }; ayuda.Click += delegate { Visitar(0); }; pestanas.Items.Add(ayuda);
        var pie = new Panel { Dock = DockStyle.Bottom, Height = P(300), Padding = new Padding(0, P(8), 0, 0) }; Escrito(info); info.Dock = DockStyle.Top; info.Height = P(172); enlaces.Dock = DockStyle.Fill; enlaces.ItemHeight = P(20); enlaces.Font = new Font("Segoe UI", 8.5f); enlaces.MouseClick += delegate { Ir(enlaces.SelectedItem as Renglon); }; pie.Controls.Add(enlaces); pie.Controls.Add(info);
        foreach (Panel h in new[] { hojaGuia, hojaCapas, hojaCuenta }) { h.Dock = DockStyle.Fill; h.Visible = false; lado.Controls.Add(h); } lado.Controls.Add(pie); lado.Controls.Add(pestanas); lado.Controls.Add(busca);

        Escrito(textoGuia); textoGuia.Dock = DockStyle.Fill; textoGuia.Font = new Font("Segoe UI", 10.5f); paradas.Dock = DockStyle.Top; paradas.Height = P(190); paradas.ItemHeight = P(21); paradas.Actual = delegate(Renglon r) { return guia != null && parada >= 0 && r.Que == guia[parada]; }; paradas.MouseClick += delegate { var r = paradas.SelectedItem as Renglon; if (r != null && r.Que != null) { guiaSola = false; Parar(guia.IndexOf((Parada)r.Que)); } };
        var bot = Fila(hojaGuia, DockStyle.Bottom); Boton(bot, "Anterior", delegate { guiaSola = false; Parar(parada - 1); }); Boton(bot, "Siguiente", delegate { guiaSola = false; Parar(parada + 1); }); Boton(anda, bot, "Que avance solo", delegate { guiaSola = !guiaSola; anda.Text = guiaSola ? "Detener" : "Que avance solo"; if (guiaSola) Parar(parada + 1); }); hojaGuia.Controls.Add(textoGuia); hojaGuia.Controls.Add(paradas); textoGuia.BringToFront();

        capas.Dock = DockStyle.Fill; capas.ItemHeight = P(21); capas.Marcada = delegate(Renglon r) { return prendida[r.Capa]; }; capas.Actual = delegate(Renglon r) { return r.Capa >= 0 && r.Capa == foco; }; capas.MouseClick += ClicCapas;
        var ajustes = new Panel { Dock = DockStyle.Bottom, Height = P(100) }; separa.SetBounds(0, P(6), P(390), P(38)); separa.Dice = "Separar los pisos"; separa.Movida += delegate { separaVa = 260000 * separa.Vale * separa.Vale; falta = true; }; Casilla(pela, "Al acercarse, quitar los pisos que estorban", 0, 48, true); Casilla(secciones, "Pintar el núcleo por secciones", 0, 74, false); pela.CheckedChanged += delegate { falta = true; }; secciones.CheckedChanged += delegate { if (lista) { s.Colorear(secciones.Checked, -1); falta = true; } };
        ajustes.Controls.AddRange(new Control[] { separa, pela, secciones }); hojaCapas.Controls.Add(capas); hojaCapas.Controls.Add(ajustes);

        var f1 = Fila(hojaCuenta, DockStyle.Top); numA.Text = "25"; numB.Text = "17"; Campo(numA); Campo(numB); numA.Width = numB.Width = P(96); cual.Width = P(120); cual.DropDownStyle = ComboBoxStyle.DropDownList; cual.FlatStyle = FlatStyle.Flat; cual.BackColor = Tema.Campo; cual.ForeColor = Tema.Texto; foreach (Operacion o in Cuenta.Operaciones) cual.Items.Add(o.Signo + "  " + o.Nombre); cual.DrawMode = DrawMode.OwnerDrawFixed; cual.DrawItem += delegate(object o, DrawItemEventArgs d) { using (var b = new SolidBrush((d.State & DrawItemState.Selected) != 0 && (d.State & DrawItemState.ComboBoxEdit) == 0 ? Tema.Acento : Tema.Campo)) d.Graphics.FillRectangle(b, d.Bounds); if (d.Index >= 0) TextRenderer.DrawText(d.Graphics, (string)cual.Items[d.Index], cual.Font, d.Bounds, Tema.Texto, TextFormatFlags.VerticalCenter); }; cual.SelectedIndex = 0; f1.Height = P(36); f1.Controls.Add(numA); f1.Controls.Add(cual); f1.Controls.Add(numB);
        var f2 = Fila(hojaCuenta, DockStyle.Top); Boton(f2, "Calcular", delegate { Calcular(); }); Boton(toca, f2, "Pausa", delegate { Tocar(!corre); }); Boton(f2, "Atrás", delegate { APaso(pasoVa - 1); }); Boton(f2, "Adelante", delegate { APaso(pasoVa + 1); }); f2.BringToFront(); foreach (TextBox b in new[] { numA, numB }) b.KeyDown += delegate(object o, KeyEventArgs k) { if (k.KeyCode == Keys.Enter) { k.SuppressKeyPress = true; Calcular(); } };
        var f3 = new Panel { Dock = DockStyle.Top, Height = P(70) }; velocidad.SetBounds(0, P(2), P(390), P(38)); velocidad.Vale = 0.5; velocidad.Movida += delegate { Rapidez(); }; f3.Controls.Add(velocidad); Casilla(sigueCam, "Que la cámara siga la cuenta", 0, 44, true); f3.Controls.Add(sigueCam); hojaCuenta.Controls.Add(f3); f3.BringToFront(); Rapidez();
        Escrito(textoCuenta); textoCuenta.Dock = DockStyle.Top; textoCuenta.Height = P(118); hojaCuenta.Controls.Add(textoCuenta); textoCuenta.BringToFront(); pasos.Dock = DockStyle.Fill; pasos.ItemHeight = P(20); pasos.Font = new Font("Segoe UI", 8.5f); pasos.Actual = delegate(Renglon r) { return r.Que is int && (int)r.Que == pasoVa; }; pasos.MouseClick += delegate { var r = pasos.SelectedItem as Renglon; if (r != null && r.Que is int) APaso((int)r.Que); }; hojaCuenta.Controls.Add(pasos); pasos.BringToFront();
        linea.Movida += delegate(double x) { Tocar(false); Poner(x); };
    }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessage(IntPtr h, int m, IntPtr w, string l);
    void Campo(TextBox b) { b.BackColor = Tema.Campo; b.ForeColor = Tema.Texto; b.BorderStyle = BorderStyle.FixedSingle; }
    void Escrito(RichTextBox r) { r.ReadOnly = true; r.BorderStyle = BorderStyle.None; r.BackColor = Tema.Panel; r.ForeColor = Tema.Texto; r.TabStop = false; r.Cursor = Cursors.Default; r.DetectUrls = false; r.Font = new Font("Segoe UI", 9.5f); }
    void Casilla(CheckBox c, string n, int x, int y, bool si) { c.Text = n; c.SetBounds(P(x + 4), P(y), P(380), P(24)); c.Checked = si; c.FlatStyle = FlatStyle.Flat; }
    FlowLayoutPanel Fila(Control donde, DockStyle d) { var f = new FlowLayoutPanel { Dock = d, Height = P(38), WrapContents = false, Padding = new Padding(0, P(4), 0, 0) }; donde.Controls.Add(f); return f; }
    void Boton(Control donde, string n, Action hace) { Boton(new Button(), donde, n, hace); }
    void Boton(Button b, Control donde, string n, Action hace) { b.Text = n; b.AutoSize = true; b.FlatStyle = FlatStyle.Flat; b.FlatAppearance.BorderColor = Tema.Borde; b.BackColor = Tema.Campo; b.Margin = new Padding(0, 0, P(6), 0); b.Click += delegate { hace(); lienzo.Focus(); }; donde.Controls.Add(b); }
    static void Escribir(RichTextBox r, string titulo, string texto)
    {
        r.Clear(); r.SelectionFont = new Font("Segoe UI Semibold", r.Font.Size + 3.5f); r.SelectionColor = Color.White; r.AppendText(titulo + "\n"); r.SelectionFont = r.Font; r.SelectionColor = Tema.Texto; r.AppendText(texto); r.Select(0, 0); r.ScrollToCaret();
    }
    void Hoja(int k)
    {
        Panel[] h = { hojaGuia, hojaCapas, hojaCuenta }; for (int i = 0; i < 3; i++) { h[i].Visible = i == k; pest[i].Checked = i == k; } abajo.Visible = k == 2; if (k != 0) guiaSola = false; anda.Text = "Que avance solo";
        if (k == 2) { foco = -1; if (ciclos.Length == 0) Calcular(); else Volar(Nucleo(), 0); } else Tocar(false); lucesCambian = falta = true; lienzo.Focus();
    }
    bool EnCuenta { get { return hojaCuenta.Visible && luces != null; } }

    // ---- Al abrir: los datos y la tarjeta aquí; el simulador, en otro hilo
    void Encender()
    {
        lienzo.Refresh(); Datos.Leer(); dc = GL.GetDC(lienzo.Handle); string no = GL.Abrir(dc);
        if (no != null) { MessageBox.Show(this, no + "\n\nHace falta una tarjeta gráfica con OpenGL 4.3 y su controlador al día.", Text, MessageBoxButtons.OK, MessageBoxIcon.Error); Close(); return; }
        s.Ancho = Math.Max(1, lienzo.Width); s.Alto = Math.Max(1, lienzo.Height);
        s.Preparar(delegate(string q) { dice = "Armando el chip: " + q; using (Graphics g = CreateGraphics()) Text = "MISIRI: el chip por dentro (" + q + ")"; }); Text = "MISIRI: el chip por dentro"; GL.wglSwapIntervalEXT(1);
        ThreadPool.QueueUserWorkItem(delegate { try { Cuenta.Encender(delegate { }); } catch (Exception x) { fallo = x.Message; } });
        Centros(); guia = Guia.Recorrido(); string g0 = ""; foreach (Parada p in guia) { if (p.Grupo != g0) paradas.Items.Add(new Renglon { Texto = g0 = p.Grupo, Titulo = true }); paradas.Items.Add(new Renglon { Texto = p.Titulo, Nivel = 1, Que = p }); }
        capas.Items.Add(new Renglon { Texto = "Pisos, de arriba a abajo (clic: solo hasta ahí)", Titulo = true }); for (int i = 0; i < CAPAS.Length; i++) capas.Items.Add(new Renglon { Texto = NOMBRES[i], Capa = CAPAS[i], Tinta = CAPAS[i] == Escena.BLOQUE ? Escena.ColorParte[1] : Escena.ColorCapa(CAPAS[i]) });
        capas.Items.Add(new Renglon { Texto = "Partes del chip", Titulo = true }); for (int i = 0; i < Datos.Partes.Length; i++) capas.Items.Add(new Renglon { Texto = Guia.NombreParte(i), Tinta = Escena.ColorParte[i], Que = i }); capas.Items.Add(new Renglon { Texto = "Secciones del núcleo", Titulo = true }); for (int i = 0; i < Datos.Secciones.Length; i++) capas.Items.Add(new Renglon { Texto = Guia.NombreSeccion(i), Tinta = Escena.ColorSeccion[i], Que = 100 + i });
        Datos.Soltar(); Limpiar(); lista = true; s.C = Guia.Todo; Hoja(0); Parar(0); antes = reloj.Elapsed.TotalSeconds; if (Guiar && !System.IO.File.Exists(Visto)) Visitar(0);
    }
    static void Limpiar() { System.Runtime.GCSettings.LargeObjectHeapCompactionMode = System.Runtime.GCLargeObjectHeapCompactionMode.CompactOnce; GC.Collect(); }   // Lo que se usó para armar pesa más que lo que queda
    volatile string fallo;
    void Centros()
    {
        Func<int, Func<int, int>, double[][]> medio = delegate(int n, Func<int, int> de)              // Donde hay tantas a un lado como al otro
        {
            var x = new List<int>[n]; var y = new List<int>[n]; for (int i = 0; i < n; i++) { x[i] = new List<int> { 0 }; y[i] = new List<int> { 0 }; } for (int c = 0; c < Datos.Celdas; c++) { int k = de(c); if (k < n && Guia.EsCompuerta(Datos.Tipos[Datos.CeldaTipo[c]].Nombre)) { x[k].Add(Datos.CeldaX[c]); y[k].Add(Datos.CeldaY[c]); } }
            var v = new double[n][]; for (int i = 0; i < n; i++) { x[i].Sort(); y[i].Sort(); v[i] = new double[] { x[i][x[i].Count / 2], y[i][y[i].Count / 2] }; } return v;
        };
        centroParte = medio(Datos.Partes.Length, delegate(int c) { return Datos.CeldaParte[c]; }); centroSeccion = medio(Datos.Secciones.Length, delegate(int c) { return Datos.CeldaSeccion[c]; });
        for (int c = 0; c < Datos.Celdas; c++) { string n = Datos.Tipos[Datos.CeldaTipo[c]].Nombre; if (!n.StartsWith("RM_")) continue; int[] b = Escena.CajaDe(c); string q = Datos.NombreCelda[c]; centroMemoria.Add(new KeyValuePair<string, double[]>(q.Contains("u_programa") ? "programa" : q.Contains("u_dmem") ? "datos" : q.Contains("u_renglones") ? "renglones" : q.Contains("u_paleta") ? "colores" : q.Contains("u_letras") ? "letras" : q.Contains("u_sonido") ? "sonido" : q.Contains("u_luces") ? "luces" : q.Contains("u_texturas") ? "texturas" : "cola", new[] { (b[0] + b[2]) / 2.0, (b[1] + b[3]) / 2.0, b[2] - b[0] })); }
    }

    // ---- El recorrido
    void Parar(int k)
    {
        if (guia == null || k < 0 || k >= guia.Count) { guiaSola = false; anda.Text = "Que avance solo"; return; } parada = k; Parada p = guia[k]; Escribir(textoGuia, p.Titulo, p.Texto); paradas.Invalidate(); int i = 0; while (((Renglon)paradas.Items[i]).Que != p) i++; paradas.TopIndex = Math.Max(0, i - 4);
        foco = p.Foco; separaVa = p.Separa; separa.Vale = Math.Sqrt(p.Separa / 260000); secciones.Checked = p.PorSeccion; s.Colorear(p.PorSeccion, p.Resalta); if (p.Celda >= 0) Escoger(p.Celda, -1); else Escoger(-1, -1); Volar(p.C, 0); capas.Invalidate(); guiaSigue = reloj.Elapsed.TotalSeconds + 6 + p.Texto.Length / 17.0;
    }

    // ---- Las capas
    void ClicCapas(object o, MouseEventArgs m)
    {
        int i = capas.IndexFromPoint(m.Location); if (i < 0) return; var r = (Renglon)capas.Items[i]; if (r.Titulo) return;
        if (r.Capa >= 0) { if (m.X < capas.Casilla) prendida[r.Capa] = !prendida[r.Capa]; else foco = foco == r.Capa ? -1 : r.Capa; }
        else IrAParte((int)r.Que);
        capas.Invalidate(); falta = true;
    }
    void IrAParte(int k)                                 // Desde 100, las secciones del núcleo
    {
        bool sec = k >= 100; k %= 100; secciones.Checked = sec; s.Colorear(sec, k); foco = Escena.BLOQUE; Escoger(-1, -1); Escribir(info, sec ? Guia.NombreSeccion(k) : Guia.NombreParte(k), sec ? Guia.TextoSeccion(k) : Guia.TextoParte(k)); Volar(!sec && (Datos.Partes[k] == "reloj" || Datos.Partes[k] == "patas") ? Guia.Todo : Guia.Encuadre(delegate(int c) { return (sec ? Datos.CeldaSeccion[c] : Datos.CeldaParte[c]) == k; }, 0, Math.PI / 2), 0);
        capas.Invalidate(); falta = true;
    }
    static double Orden(int c) { return c == Escena.BLOQUE ? 3.5 : c == Escena.SILICIO ? -1 : c; }
    static int DeCual(int c) { return c == Escena.CONT ? c : c > Escena.M1 && c < Escena.BLOQUE && (c & 1) == 0 ? c + 1 : c; }   // Las vías van con el metal de arriba
    static double Rampa(double a, double b, double x) { x = Math.Max(0, Math.Min(1, (x - a) / (b - a))); return x * x * (3 - 2 * x); }
    double Pelada(int c)                                 // Qué tanto se ve una capa a esta distancia si se quitan las que estorban
    {
        if (!pela.Checked || s.Separa > 1000 || foco >= 0 || EnCuenta) return 1; double l = s.C.Lejos / 1000; c = DeCual(c);
        return c == Escena.TM2 ? Rampa(120, 170, l) : c == Escena.TM1 ? Rampa(90, 130, l) : c == Escena.M5 ? Rampa(45, 65, l) : c == Escena.M4 ? Rampa(33, 45, l) : c == Escena.M3 ? Rampa(22, 32, l) : c == Escena.M2 ? Rampa(11, 16, l) : c == Escena.M1 ? Rampa(4.6, 6, l) : 1;
    }
    bool Capas(double dt)
    {
        bool sigue = false; float k = (float)Math.Min(1, dt * 7);
        for (int c = 0; c < Escena.CAPAS; c++)
        {
            int d = DeCual(c); double v = c == Escena.SILICIO ? 1 : !prendida[d] ? 0 : foco >= 0 && Orden(c) > Orden(foco) ? 0 : Pelada(c), b = c == Escena.SILICIO || foco < 0 || d == foco || foco <= Escena.CONT || foco == Escena.BLOQUE ? 1 : 0.34; if (EnCuenta && (d == Escena.TM1 || d == Escena.TM2) || foco == Escena.BLOQUE && c < Escena.CONT) v = 0;
            if (Math.Abs(v - s.Ver[c]) > 0.004) { s.Ver[c] += (float)(v - s.Ver[c]) * k; sigue = true; } else s.Ver[c] = (float)v; if (Math.Abs(b - s.Brillo[c]) > 0.004) { s.Brillo[c] += (float)(b - s.Brillo[c]) * k; sigue = true; } else s.Brillo[c] = (float)b;
        }
        double ap = EnCuenta ? 0.3 : 1; if (Math.Abs(ap - s.Apaga) > 0.004) { s.Apaga += (float)(ap - s.Apaga) * k; sigue = true; } if (Math.Abs(separaVa - s.Separa) > 20) { s.Separa += (separaVa - s.Separa) * k; sigue = true; } else s.Separa = separaVa;
        s.C.Z += ((foco >= 0 ? s.Techo(foco) : s.Separa * 3.5) - s.C.Z) * k; return sigue;
    }

    // ---- La cámara
    Camara Nucleo() { return Guia.Nucleo; }
    void Volar(Camara b, double seg)                     // El camino más corto que se aleja lo justo (van Wijk y Nuij, 2003)
    {
        de = s.C; a = b; while (a.Giro - de.Giro > Math.PI) a.Giro -= 2 * Math.PI; while (de.Giro - a.Giro > Math.PI) a.Giro += 2 * Math.PI;
        double u = Math.Max(1e-6, Math.Sqrt((a.X - de.X) * (a.X - de.X) + (a.Y - de.Y) * (a.Y - de.Y))), w0 = de.Lejos, w1 = a.Lejos, r2 = 2, r = Math.Sqrt(r2);
        if (u < 1e-3 * Math.Min(w0, w1)) vuelo = new[] { 0, Math.Abs(Math.Log(w1 / w0)) / r, 0, u };
        else { double b0 = (w1 * w1 - w0 * w0 + r2 * r2 * u * u) / (2 * w0 * r2 * u), b1 = (w1 * w1 - w0 * w0 - r2 * r2 * u * u) / (2 * w1 * r2 * u), h0 = -Asenh(b0), h1 = -Asenh(b1); vuelo = new[] { 1, (h1 - h0) / r, h0, u }; }
        vaEn = 0; dura = seg > 0 ? seg : Math.Max(0.7, Math.Min(4.5, 0.6 + 0.5 * vuelo[1])); falta = true;
    }
    static double Asenh(double x) { return Math.Sign(x) * Math.Log(Math.Abs(x) + Math.Sqrt(x * x + 1)); }
    void Avanzar(double dt)
    {
        vaEn = Math.Min(1, vaEn + dt / dura); double q = vaEn * vaEn * (3 - 2 * vaEn), r = Math.Sqrt(2), x, w;
        if (vuelo[0] == 0) { w = de.Lejos * Math.Pow(a.Lejos / de.Lejos, q); x = q; } else { double h = r * q * vuelo[1] + vuelo[2]; w = de.Lejos * Math.Cosh(vuelo[2]) / Math.Cosh(h); x = de.Lejos / 2 * (Math.Cosh(vuelo[2]) * Math.Tanh(h) - Math.Sinh(vuelo[2])) / vuelo[3]; }
        if (vaEn >= 1) { x = 1; w = a.Lejos; vuelo = null; } s.C.X = de.X + (a.X - de.X) * x; s.C.Y = de.Y + (a.Y - de.Y) * x; s.C.Lejos = w; s.C.Giro = de.Giro + (a.Giro - de.Giro) * q; s.C.Alza = de.Alza + (a.Alza - de.Alza) * q;
    }
    void Cuidar() { s.C.Lejos = Math.Max(1200, Math.Min(1.3e7, s.C.Lejos)); s.C.X = Math.Max(0, Math.Min(Datos.Ancho, s.C.X)); s.C.Y = Math.Max(0, Math.Min(Datos.Alto, s.C.Y)); s.C.Alza = Math.Max(8 * Math.PI / 180, Math.Min(Math.PI / 2, s.C.Alza)); falta = true; }
    Point tomado, ultimo; bool movio;
    void Baja(object o, MouseEventArgs m) { lienzo.Focus(); tomado = ultimo = m.Location; movio = false; }
    void Mueve(object o, MouseEventArgs m)
    {
        if (m.Button == MouseButtons.None || !lista) return; if (!movio && Math.Abs(m.X - tomado.X) + Math.Abs(m.Y - tomado.Y) < 4) return; movio = true; vuelo = null; guiaSola = false; if (corre) sigueCam.Checked = false;
        if (m.Button == MouseButtons.Left) { double x0, y0, x1, y1; if (s.AlChip(ultimo.X, ultimo.Y, s.C.Z, out x0, out y0) && s.AlChip(m.X, m.Y, s.C.Z, out x1, out y1)) { double tope = 2 * s.C.Lejos; s.C.X += Math.Max(-tope, Math.Min(tope, x0 - x1)); s.C.Y += Math.Max(-tope, Math.Min(tope, y0 - y1)); } }
        else { s.C.Giro -= (m.X - ultimo.X) * 0.006; s.C.Alza += (m.Y - ultimo.Y) * 0.005; } ultimo = m.Location; Cuidar();
    }
    void Sube(object o, MouseEventArgs m) { if (!movio && m.Button == MouseButtons.Left && lista) Tocado(m.X, m.Y, false); }
    void Doble(object o, MouseEventArgs m) { if (lista) Tocado(m.X, m.Y, true); }
    void Rueda(object o, MouseEventArgs m) { if (lista) Acercar(Math.Pow(0.82, m.Delta / 120.0), m.X, m.Y); }
    void Acercar(double f, double px, double py)
    {
        vuelo = null; guiaSola = false; if (corre) sigueCam.Checked = false; double x0, y0, x1, y1, l = s.C.Lejos; bool si = s.AlChip(px, py, s.C.Z, out x0, out y0); s.C.Lejos = Math.Max(1200, Math.Min(1.3e7, l * f)); if (si && s.AlChip(px, py, s.C.Z, out x1, out y1)) { s.C.X += x0 - x1; s.C.Y += y0 - y1; } Cuidar();
    }
    void Tecla(object o, KeyEventArgs k)
    {
        if (k.KeyCode == Keys.F1) { Visitar(0); return; } if (!lista || ActiveControl is TextBox || busca.Focused || numA.Focused || numB.Focused) return; double p = s.C.Lejos * 0.12, c = Math.Cos(s.C.Giro), n = Math.Sin(s.C.Giro), dx = 0, dy = 0;
        switch (k.KeyCode)
        {
            case Keys.A: case Keys.Left: dx = -p; break; case Keys.D: case Keys.Right: dx = p; break; case Keys.W: case Keys.Up: dy = p; break; case Keys.S: case Keys.Down: dy = -p; break;
            case Keys.Q: s.C.Giro += 0.08; break; case Keys.E: s.C.Giro -= 0.08; break; case Keys.R: s.C.Alza += 0.06; break; case Keys.F: s.C.Alza -= 0.06; break;
            case Keys.Add: case Keys.Oemplus: Acercar(0.82, lienzo.Width / 2, lienzo.Height / 2); break; case Keys.Subtract: case Keys.OemMinus: Acercar(1.22, lienzo.Width / 2, lienzo.Height / 2); break;
            case Keys.Home: foco = -1; Volar(Guia.Todo, 0); k.Handled = true; return; case Keys.Escape: if (!lado.Visible) Completa(); else { Escoger(-1, -1); foco = -1; capas.Invalidate(); } falta = true; return; case Keys.F11: Completa(); return;
            case Keys.Space: if (hojaCuenta.Visible) Tocar(!corre); else if (hojaGuia.Visible) Parar(parada + 1); k.Handled = k.SuppressKeyPress = true; return; case Keys.PageDown: if (hojaCuenta.Visible) APaso(pasoVa + 1); else Parar(parada + 1); return; case Keys.PageUp: if (hojaCuenta.Visible) APaso(pasoVa - 1); else Parar(parada - 1); return;
            default: return;
        }
        vuelo = null; s.C.X += dx * c - dy * n; s.C.Y += dx * n + dy * c; Cuidar(); k.Handled = true;
    }
    void Completa() { bool si = lado.Visible; lado.Visible = !si; WindowState = FormWindowState.Normal; FormBorderStyle = si ? FormBorderStyle.None : FormBorderStyle.Sizable; WindowState = FormWindowState.Maximized; falta = true; }

    // ---- Lo que se escoge: una celda, o un cable con todo su camino
    void Tocado(int px, int py, bool ir)
    {
        uint q = s.Cual(px, py); int n = (int)(q & 0xFFFFF); double x, y; s.AlChip(px, py, s.C.Z, out x, out y);
        if (q >> 30 == 1) Escoger(n, -1); else if (q >> 30 >= 2 && n >= 2) Escoger(-1, n - 2);
        else if (q >> 30 >= 2) { Escoger(-1, -1); Escribir(info, "Corriente", "Un pedazo de la cuadrícula que reparte la corriente: 1.2 volts o tierra."); }
        else { int c = EnPunto(x, y); if (c >= 0) Escoger(c, -1); else Escoger(-1, -1); }
        if (ir) { if (celda >= 0) IrA(celda); else Volar(new Camara(x, y, 0, s.C.Lejos * 0.4, s.C.Giro, s.C.Alza), 0); }
    }
    static int EnPunto(double x, double y) { int r = -1; double m = 1e18; for (int c = 0; c < Datos.Celdas; c++) { Tipo t = Datos.Tipos[Datos.CeldaTipo[c]]; if (t.Nombre == "sealring" || Math.Abs(Datos.CeldaX[c] - x) > 1.6e6 || Math.Abs(Datos.CeldaY[c] - y) > 7e5) continue; int[] b = Escena.CajaDe(c); double a = (double)(b[2] - b[0]) * (b[3] - b[1]); if (x >= b[0] && x < b[2] && y >= b[1] && y < b[3] && a < m) { m = a; r = c; } } return r; }
    void IrA(int c) { int[] b = Escena.CajaDe(c); Volar(new Camara((b[0] + b[2]) / 2.0, (b[1] + b[3]) / 2.0, 0, Math.Max(7000, 2.2 * Math.Max(b[2] - b[0], b[3] - b[1])), s.C.Giro, s.C.Alza), 0); }
    static int CeldaDelPin(int p) { int a = 0, b = Datos.Celdas - 1; while (a < b) { int m = (a + b + 1) / 2; if (Datos.PrimerPin[m] <= p) a = m; else b = m - 1; } return a; }
    static string Corto(string n) { return n.Length > 46 ? "..." + n.Substring(n.Length - 43) : n; }
    static string Sencillo(int c) { return Datos.Tipos[Datos.CeldaTipo[c]].Nombre.Replace("sg13g2_", "").Replace("RM_IHPSG13_", "memoria "); }
    void Escoger(int c, int r)
    {
        celda = c; red = r; lucesCambian = falta = true; enlaces.BeginUpdate(); enlaces.Items.Clear();
        if (c >= 0)
        {
            Tipo q = Datos.Tipos[Datos.CeldaTipo[c]]; int parte = Datos.CeldaParte[c], sec = Datos.CeldaSeccion[c], tr = Guia.Transistores(c); bool adorno = Guia.EsAdorno(q.Nombre);
            Escribir(info, Sencillo(c), Guia.Que(q.Nombre) + "\n\n" + (adorno ? "" : "Es de: " + Guia.NombreParte(parte).ToLower() + (sec != 255 && Datos.Partes[parte] == "nucleo" ? ", en " + Guia.NombreSeccion(sec).ToLower() : "") + ". ") + "Mide " + (q.Ancho / 1000.0).ToString("0.##") + " x " + (q.Alto / 1000.0).ToString("0.##") + " micras" + (tr > 0 ? " y lleva " + tr.ToString("N0") + " transistores" : "") + ".\n\nEn el circuito se llama " + Datos.NombreCelda[c]);
            for (int i = 0; i < q.Pines.Length && enlaces.Items.Count < 400; i++) { int n = Datos.PinRed[Datos.PrimerPin[c] + i]; if (n >= 0) enlaces.Items.Add(new Renglon { Texto = (Datos.Sale(q, q.Pines[i]) ? "sale " : "entra ") + q.Pines[i] + ": " + Corto(Datos.NombreRed[n]), Que = 1000000000 + n, Tinta = Datos.Sale(q, q.Pines[i]) ? Color.FromArgb(255, 200, 80) : Color.FromArgb(64, 184, 255) }); }
        }
        else if (r >= 0)
        {
            int n = 0; for (int p = 0; p < Datos.PinRed.Length; p++) if (Datos.PinRed[p] == r) { int d = CeldaDelPin(p); Tipo q = Datos.Tipos[Datos.CeldaTipo[d]]; string pin = q.Pines[p - Datos.PrimerPin[d]]; bool sale = Datos.Sale(q, pin); if (!sale) n++; if (enlaces.Items.Count < 400) enlaces.Items.Insert(sale ? 0 : enlaces.Items.Count, new Renglon { Texto = (sale ? "la maneja " : "la lee ") + Sencillo(d) + " por " + pin, Que = d, Tinta = sale ? Color.FromArgb(255, 200, 80) : Color.FromArgb(64, 184, 255) }); }
            Escribir(info, "Una señal", Datos.NombreRed[r] + "\n\nLleva un bit " + (n == 1 ? "a una entrada" : "a " + n + " entradas") + ". Su cable, completo, está en amarillo: " + (Camino.Largo(r) / 1000).ToString("N0") + " micras en " + Camino.Tramos(r) + " tramos, con " + Camino.Vias(r) + " vías. Un cambio tarda " + (Camino.Tarda(r) < 1000 ? Camino.Tarda(r) + " picosegundos" : (Camino.Tarda(r) / 1000.0).ToString("0.0") + " nanosegundos") + " en recorrerlo hasta su punta más lejana.\n\nClic en una de abajo para ir a ella.");
        }
        else Escribir(info, "Qué es", "Haz clic en cualquier cosa del chip: aquí sale qué es, qué hace, de qué parte es y con quién está conectada.\n\nArrastra para moverte, con el botón derecho para girar, y la rueda para acercarte. Inicio regresa al chip completo; F11, pantalla completa.\n\nF1 te enseña a usarlo todo.");
        enlaces.EndUpdate();
    }
    void Ir(Renglon r)
    {
        if (r == null || !(r.Que is int)) return; int k = (int)r.Que; if (k < 1000000000) { Escoger(k, -1); IrA(k); return; }
        k -= 1000000000; Escoger(-1, k); int[] v = Camino.De(k); if (v.Length == 0) return; int x0 = int.MaxValue, y0 = x0, x1 = int.MinValue, y1 = x1; for (int i = 0; i < v.Length; i += 7) { x0 = Math.Min(x0, v[i]); y0 = Math.Min(y0, v[i + 1]); x1 = Math.Max(x1, v[i] + v[i + 2]); y1 = Math.Max(y1, v[i + 1] + v[i + 3]); }
        Volar(new Camara((x0 + x1) / 2.0, (y0 + y1) / 2.0, 0, Math.Max(12000, 1.7 * Math.Max(x1 - x0, y1 - y0)), s.C.Giro, s.C.Alza), 0);
    }
    void Buscar(string q)
    {
        if (!lista || q == "") return; Escoger(-1, -1); int n = 0; enlaces.BeginUpdate();
        for (int c = 0; c < Datos.Celdas && n < 150; c++) if (Datos.NombreCelda[c].IndexOf(q, StringComparison.OrdinalIgnoreCase) >= 0) { n++; enlaces.Items.Add(new Renglon { Texto = Sencillo(c) + ": " + Corto(Datos.NombreCelda[c]), Que = c }); }
        int m = 0; for (int r = 0; r < Datos.Redes && m < 150; r++) if (Datos.NombreRed[r].IndexOf(q, StringComparison.OrdinalIgnoreCase) >= 0) { m++; enlaces.Items.Add(new Renglon { Texto = "señal " + Corto(Datos.NombreRed[r]), Que = 1000000000 + r }); }
        enlaces.EndUpdate(); Escribir(info, "Buscar: " + q, n + m == 0 ? "No hay ninguna compuerta ni señal con ese nombre. Los nombres son los del Verilog: prueba con pc, u_alu, regs[10], u_programa o p_clk." : (n == 150 ? "Más de 150" : n.ToString()) + " celdas y " + (m == 150 ? "más de 150" : m.ToString()) + " señales lo llevan en su nombre. Clic en una para ir a ella.");
    }

    // ---- La cuenta
    double rapidez = 2000;                               // Picosegundos del chip por segundo de verdad
    void Rapidez() { rapidez = 100 * Math.Pow(400, velocidad.Vale); velocidad.Dice = "Velocidad: un segundo tuyo son " + (rapidez / 1000).ToString(rapidez < 1000 ? "0.00" : "0.0") + " ns del chip"; velocidad.Invalidate(); s.Cola = (float)Math.Max(250, Math.Min(4000, rapidez * 0.5)); falta = true; }
    static bool Numero(string t, out uint v) { long n; t = t.Trim().Replace(",", ""); bool hex = t.StartsWith("0x", StringComparison.OrdinalIgnoreCase); bool si = hex ? long.TryParse(t.Substring(2), System.Globalization.NumberStyles.HexNumber, null, out n) : long.TryParse(t, out n); v = unchecked((uint)n); return si && n >= int.MinValue && n <= uint.MaxValue; }
    bool calculando;
    void Calcular()
    {
        uint x, y; if (!Numero(numA.Text, out x) || !Numero(numB.Text, out y)) { Escribir(textoCuenta, "Esos números no caben", "Escribe dos enteros de 32 bits: de -2,147,483,648 a 4,294,967,295, o en hexadecimal con 0x."); return; }
        if (calculando) return; calculando = true; Operacion op = Cuenta.Operaciones[cual.SelectedIndex]; Escribir(textoCuenta, "Calculando", "El chip está encendiendo en el simulador, compuerta por compuerta, y luego hace la cuenta.");
        ThreadPool.QueueUserWorkItem(delegate
        {
            string mal = null; Ciclo[] c = null; int[][] l = null; uint r = 0; try { while (!Cuenta.Lista && fallo == null) Thread.Sleep(50); if (fallo != null) mal = fallo; else { c = Cuenta.Correr(op, x, y, out r); l = Array.ConvertAll(c, delegate(Ciclo q) { return Camino.Luces(q, false); }); } } catch (Exception q) { mal = q.Message; }
            BeginInvoke((Action)delegate
            {
                calculando = false; if (mal != null) { Escribir(textoCuenta, "No se pudo", mal); return; } ciclos = c; luces = l; Limpiar(); todos.Clear(); deCiclo.Clear(); pasos.BeginUpdate(); pasos.Items.Clear(); int movidas = 0;
                for (int i = 0; i < c.Length; i++) { movidas += c[i].Movidas; pasos.Items.Add(new Renglon { Texto = c[i].Orden + (op.Signo == "÷" && i > 2 && i < 8 ? "   (ciclo " + (i - 1) + " de 6)" : ""), Titulo = true }); foreach (Paso p in c[i].Pasos) { pasos.Items.Add(new Renglon { Texto = p.Texto, Que = todos.Count, Tinta = Escena.ColorSeccion[p.Seccion] }); todos.Add(p); deCiclo.Add(i); } }
                pasos.EndUpdate(); resultado = ((int)x).ToString("N0") + " " + op.Signo + " " + ((int)y).ToString("N0") + " = " + ((int)r).ToString("N0"); linea.Ciclos = c; linea.Rehacer(); foco = -1; separaVa = 0; separa.Vale = 0; Escoger(-1, -1); secciones.Checked = true; s.Colorear(true, -1); cicloPuesto = -1; Volar(Nucleo(), 0); Poner(0); Tocar(true);
            });
        });
    }
    string resultado = "";
    void Tocar(bool si) { corre = si && luces != null; toca.Text = corre ? "Pausa" : "Seguir"; if (corre && t >= ciclos.Length * (double)Cuenta.CICLO - 2) { pasoVa = -1; Poner(0); } falta = true; }
    void Poner(double x)
    {
        t = Math.Max(0, Math.Min(ciclos.Length * (double)Cuenta.CICLO - 1, x)); int i = (int)(t / Cuenta.CICLO), k = -1; for (int j = 0; j < todos.Count; j++) if (deCiclo[j] * (double)Cuenta.CICLO + todos[j].T <= t) k = j;
        if (i != cicloPuesto && i < ciclos.Length) { cicloPuesto = i; lucesCambian = true; Escribir(textoCuenta, resultado, "Ciclo " + (i + 1) + " de " + ciclos.Length + ": " + ciclos[i].Orden + "\n" + ciclos[i].Dice + " Se mueven " + ciclos[i].Movidas.ToString("N0") + " compuertas."); }
        if (k != pasoVa) { pasoVa = k; pasos.Invalidate(); for (int j = 0; k >= 0 && j < pasos.Items.Count; j++) { object q = ((Renglon)pasos.Items[j]).Que; if (q is int && (int)q == k) { int caben = pasos.Height / pasos.ItemHeight; if (j < pasos.TopIndex || j >= pasos.TopIndex + caben - 1) pasos.TopIndex = Math.Max(0, j - caben / 2); } } }
        linea.T = t; linea.Invalidate(); falta = true;
    }
    void APaso(int k) { if (k < 0 || k >= todos.Count) return; Tocar(false); Poner(deCiclo[k] * (double)Cuenta.CICLO + todos[k].T); if (sigueCam.Checked) Volar(DePaso(k), 0); }
    Camara DePaso(int k) { return new Camara(todos[k].X, todos[k].Y, 0, todos[k].Lejos, s.C.Giro, s.C.Alza); }
    int seguido = -1;
    void Seguir(double dt)
    {
        int i = (int)(t / Cuenta.CICLO), b = (int)((t - i * (double)Cuenta.CICLO) * Cuenta.PEDAZOS / Cuenta.CICLO); bool quieto = true; for (int j = b; j < Math.Min(Cuenta.PEDAZOS, b + 5); j++) for (int q = 0; q < Datos.Secciones.Length - 1; q++) if (ciclos[i].Actividad[q][j] > 0) quieto = false;
        Poner(t + dt * rapidez * (quieto ? 8 : 1)); if (t >= ciclos.Length * (double)Cuenta.CICLO - 2) { Tocar(false); if (sigueCam.Checked) Volar(Nucleo(), 0); return; }
        int k = pasoVa + 1; if (sigueCam.Checked && k < todos.Count && k != seguido) { seguido = k; double falta2 = (deCiclo[k] * (double)Cuenta.CICLO + todos[k].T - t) / rapidez; Volar(DePaso(k), Math.Max(0.7, Math.Min(2.5, falta2))); }
    }
    void PonerLuces()
    {
        lucesCambian = false; var l = new List<int>(); if (red >= 0) Camino.Fija(l, red); if (s.Resalta >= 0 && !s.PorSeccion && Datos.Partes[s.Resalta] == "reloj") for (int r = 0; r < Datos.Redes; r++) if (Cuenta.EsReloj(r)) Camino.Fija(l, r);
        if (celda >= 0) { int[] b = Escena.CajaDe(celda); int g = Math.Max(30, Math.Min(b[2] - b[0], b[3] - b[1]) / 60), an = b[2] - b[0], al = b[3] - b[1]; foreach (int[] q in new[] { new[] { b[0], b[1], an, g }, new[] { b[0], b[3] - g, an, g }, new[] { b[0], b[1], g, al }, new[] { b[2] - g, b[1], g, al } }) { l.AddRange(q); l.AddRange(new[] { Escena.BLOQUE | 512, 0, 0, 0, 0 }); } }
        if (EnCuenta && cicloPuesto >= 0) l.AddRange(luces[cicloPuesto]); int[] v = l.ToArray(); s.Luces(v, v.Length / 9);
    }

    // ---- Cada cuadro
    [StructLayout(LayoutKind.Sequential)] struct Mensaje { public IntPtr V; public uint M; public IntPtr W, L; public uint T; public int X, Y; }
    [DllImport("user32.dll")] static extern bool PeekMessage(out Mensaje m, IntPtr v, uint a, uint b, uint q);
    void Ocioso()
    {
        Mensaje m; if (!lista) return; if (!falta && vuelo == null && !corre && !guiaSola) { antes = reloj.Elapsed.TotalSeconds; return; }
        while (!PeekMessage(out m, IntPtr.Zero, 0, 0, 0)) { if (!falta && vuelo == null && !corre) { if (!guiaSola) return; Thread.Sleep(20); } Cuadro(); }
    }
    void Cuadro()
    {
        if (lienzo.Width < 2 || lienzo.Height < 2 || WindowState == FormWindowState.Minimized) return; double ya = reloj.Elapsed.TotalSeconds, dt = Math.Min(0.1, ya - antes); antes = ya; falta = false;
        if (corre) Seguir(dt); if (guiaSola && ya > guiaSigue && vuelo == null) Parar(parada + 1); if (vuelo != null) Avanzar(dt); if (Capas(dt)) falta = true; Pintar(); GL.SwapBuffers(dc);
    }
    public Bitmap Foto() { for (int i = 0; i < 60; i++) Capas(0.1); Pintar(); return s.Retrato(); }
    public void Pintar()
    {
        s.Ancho = lienzo.Width; s.Alto = lienzo.Height; s.T = (float)(EnCuenta ? t - Math.Max(0, cicloPuesto) * (double)Cuenta.CICLO : 0); if (lucesCambian) PonerLuces(); s.Dibujar(); s.AlMonitor(0); Letreros();
    }
    void Letreros()
    {
        double l = s.C.Lejos / 1000; float g = (float)(15 * e); var puestos = new List<double[]>(); bool pisos = s.Separa > 30000;
        Action<string, double[], double, double> pon = delegate(string n, double[] c, double z, double fza) { if (fza < 0.02) return; double[] p = s.APantalla(c[0], c[1], z); if (p[2] < 0 || p[0] < -99 || p[1] < -9 || p[0] > s.Ancho + 99 || p[1] > s.Alto + 9) return; double w = n.Length * g * 0.29 + 9, h = g * 0.85; p[1] = Lugar(puestos, p[0], p[1], w, h); s.Letras(n, p[0], p[1], (float)fza, Color.White, g, true); };
        if (!pisos && !s.PorSeccion) for (int i = 0; i < Datos.Partes.Length; i++) if (Datos.Partes[i] != "patas" && Datos.Partes[i] != "reloj" && (s.Resalta < 0 || s.Resalta == i)) pon(Guia.NombreParte(i), centroParte[i], 0, Rampa(500, 900, l));
        if (!pisos && s.PorSeccion) for (int i = 0; i < Datos.Secciones.Length - 1; i++) if (s.Resalta < 0 || s.Resalta == i) pon(Guia.NombreSeccion(i), centroSeccion[i], 0, Rampa(160, 320, l) * (1 - Rampa(4000, 5200, l)));
        if (!pisos) foreach (KeyValuePair<string, double[]> m in centroMemoria) pon("memoria: " + m.Key, m.Value, 0, 0.75 * Rampa(400, 600, l) * (1 - Rampa(3300, 4200, l)) * (l < 3 * m.Value[2] / 1000 ? 1 : 0));
        if (pisos) for (int i = 0; i < 9; i++) { int c = CAPAS[i]; if (c != Escena.CONT && s.Ver[c] > 0.5) { double[] mejor = null; for (int q = 0; q < 4; q++) { double[] p = s.APantalla((q & 1) * Datos.Ancho, (q >> 1) * Datos.Alto, s.Techo(c)); if (mejor == null || p[0] < mejor[0]) mejor = p; } string n = NOMBRES[i].Split(':', ',')[0]; s.Letras(n, Math.Max(n.Length * 5 * e, mejor[0] - n.Length * 4.4 * e), mejor[1], 1, Escena.ColorCapa(c), g, true); } }
        // La regla: cuánto mide de verdad lo que se ve en el centro
        double ppm = s.PuntosPorMicra(s.C.Lejos), v = Math.Pow(10, Math.Floor(Math.Log10(180 * e / ppm))); v *= 180 * e / ppm / v >= 5 ? 5 : 180 * e / ppm / v >= 2 ? 2 : 1; int an = (int)(v * ppm), x0 = P(20), y0 = P(20); Raya(x0, y0, an, P(3)); Raya(x0, y0, P(2), P(9)); Raya(x0 + an - P(2), y0, P(2), P(9));
        string cuanto = v >= 1000 ? v / 1000 + " mm" : v >= 1 ? v + (v == 1 ? " micra" : " micras") : v * 1000 + " nanómetros"; s.Letras(cuanto + (v >= 35 && v < 1000 ? "   (un cabello mide unas 70)" : ""), x0 + P(v >= 35 && v < 1000 ? 120 : 45), s.Alto - y0 - P(20), 0.9f, Color.White, (float)(13 * e), false);
        if (EnCuenta && pasoVa >= 0) { string[] q = Partir(todos[pasoVa].Texto, (int)(s.Ancho / (9.5 * e))); for (int i = 0; i < q.Length; i++) s.Letras(q[i], s.Ancho / 2, s.Alto - (q.Length - i) * 30 * e - 20 * e, 1, Color.White, (float)(18 * e), true); }
        else if (!lado.Visible && hojaGuiaVista) s.Letras(guia[parada].Titulo, s.Ancho / 2, s.Alto - 40 * e, 1, Color.White, (float)(22 * e), true);
    }
    public static double Lugar(List<double[]> puestos, double x, double y, double w, double h)   // Dónde cabe un letrero: baja hasta que no se encima con otro. El centésimo es por el redondeo: sin él puede no acabar nunca
    {
        for (int i = 0; i < puestos.Count; i++) { double[] q = puestos[i]; if (Math.Abs(q[0] - x) < q[2] + w && Math.Abs(q[1] - y) < 2 * h) { y = q[1] + 2 * h + 0.01; i = -1; } } puestos.Add(new[] { x, y, w }); return y;
    }
    bool hojaGuiaVista { get { return parada >= 0 && pest[0].Checked; } }
    static string[] Partir(string t, int caben) { var l = new List<string>(); string r = ""; foreach (string p in t.Split(' ')) { if (r.Length + p.Length > caben && r != "") { l.Add(r); r = ""; } r += (r == "" ? "" : " ") + p; } l.Add(r); return l.ToArray(); }
    void Raya(int x, int y, int an, int al) { GL.glEnable(0x0C11); GL.glScissor(x, y, an, al); GL.glClearColor(0.9f, 0.9f, 0.9f, 1); GL.glClear(0x4000); GL.glDisable(0x0C11); }

    // ---- Para las pruebas y las fotos: lo mismo que haría alguien con el ratón
    public bool Lista { get { return lista; } }
    public int Paradas { get { return guia.Count; } }
    public void APara(int k) { Hoja(0); Parar(k); s.C = a; vuelo = null; }
    public bool ACuenta(string x, int op, string y) { numA.Text = x; numB.Text = y; cual.SelectedIndex = op; if (!hojaCuenta.Visible) { ciclos = new Ciclo[1]; Hoja(2); } Calcular(); while (calculando) { Application.DoEvents(); Thread.Sleep(10); } Tocar(false); vuelo = null; s.C = Nucleo(); return luces != null; }
    public string Resultado { get { return resultado; } }
    public void AlTiempo(double ps, bool cerca) { Poner(ps); if (cerca && pasoVa >= 0) s.C = DePaso(pasoVa); }
    public void AVista(Camara c, int f, double sep) { s.C = c; vuelo = null; foco = f; separaVa = sep; }
    public void ACelda(int c) { Escoger(c, -1); IrA(c); s.C = a; vuelo = null; }
    public void ASenal(int r) { Ir(new Renglon { Que = 1000000000 + r }); if (vuelo != null) { s.C = a; vuelo = null; } }
    public string Dice { get { return info.Text; } }
    public int Enlaces { get { return enlaces.Items.Count; } }
    public void AHoja(int k) { Hoja(k); }
    public void Raton(string que, MouseButtons b, int x, int y) { var m = new MouseEventArgs(b, 1, x, y, que == "rueda" ? 120 : 0); if (que == "baja") Baja(this, m); else if (que == "mueve") Mueve(this, m); else if (que == "sube") Sube(this, m); else Rueda(this, m); }
    public double[] Debajo(int x, int y) { double a1, b1; s.AlChip(x, y, s.C.Z, out a1, out b1); return new[] { a1, b1, s.C.Lejos, s.C.Giro, s.C.Alza }; }
    public void ABuscar(string q) { Buscar(q); }
}
