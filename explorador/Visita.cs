// Visita: enseña a usar el programa, parte por parte. Marca de qué habla, lo hace en vivo y, donde se aprende haciendo, pide probarlo.
// Empieza sola la primera vez que se abre; después, con F1 o con el botón ?.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Windows.Forms;

class Muestra { public string Titulo, Texto, Prueba; public Func<Rectangle> Donde; public Action Hace; public Func<bool> Hecho; }

class Marco : Form                                       // El cuadro amarillo: nada más la orilla, y los clics pasan
{
    public Marco() { FormBorderStyle = FormBorderStyle.None; ShowInTaskbar = false; StartPosition = FormStartPosition.Manual; MinimumSize = new Size(1, 1); BackColor = Color.FromArgb(255, 200, 80); }
    protected override bool ShowWithoutActivation { get { return true; } }
    protected override CreateParams CreateParams { get { CreateParams p = base.CreateParams; p.ExStyle |= 0x08000000 | 0x80 | 0x20; return p; } }   // Sin foco, sin Alt+Tab, transparente al ratón
    public void Rodear(Rectangle r, int g) { Bounds = r; var a = new Region(new Rectangle(Point.Empty, r.Size)); a.Exclude(new Rectangle(g, g, r.Width - 2 * g, r.Height - 2 * g)); Region = a; }
}

class Globo : Form                                       // Lo que se explica, con sus botones
{
    public readonly Label Titulo = new Label(), Texto = new Label(), Prueba = new Label(), Cuantas = new Label(); public readonly FlowLayoutPanel Botones = new FlowLayoutPanel();
    public Globo()
    {
        FormBorderStyle = FormBorderStyle.None; ShowInTaskbar = false; StartPosition = FormStartPosition.Manual; BackColor = Color.FromArgb(45, 45, 48); ForeColor = Tema.Texto; Font = new Font("Segoe UI", 10.5f);
        Titulo.Font = new Font("Segoe UI Semibold", 15); Titulo.ForeColor = Color.White; Prueba.Font = new Font("Segoe UI Semibold", 10.5f); Cuantas.Font = new Font("Segoe UI", 9); Cuantas.ForeColor = Tema.Tenue; Botones.FlowDirection = FlowDirection.RightToLeft; Botones.WrapContents = false;
        foreach (Label l in new[] { Titulo, Texto, Prueba, Cuantas }) { l.UseMnemonic = false; Controls.Add(l); } Controls.Add(Botones);
    }
    protected override bool ShowWithoutActivation { get { return true; } }
    protected override void OnPaint(PaintEventArgs e) { using (var p = new Pen(Color.FromArgb(255, 200, 80), 2)) e.Graphics.DrawRectangle(p, 1, 1, Width - 2, Height - 2); }
    public void Medir(int ancho, int orilla)             // Cada texto, del alto que pida
    {
        int y = orilla, w = ancho - 2 * orilla; foreach (Label l in new[] { Titulo, Texto, Prueba }) { if (l.Text == "") { l.Height = 0; continue; } int h = TextRenderer.MeasureText(l.Text, l.Font, new Size(w - 6, 9999), TextFormatFlags.WordBreak | TextFormatFlags.NoPrefix).Height + 4; l.SetBounds(orilla, y, w, h); y += h + orilla / 2; }
        int b = Titulo.Font.Height + 12; Cuantas.SetBounds(orilla, y + b / 4, w / 4, b); Botones.SetBounds(orilla + w / 4, y, w - w / 4, b + 4); Size = new Size(ancho, y + b + orilla); Invalidate();
    }
}

partial class Ventana
{
    public bool Guiar;                                   // La abrió una persona, no una prueba
    static readonly string Visto = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"MISIRI\explorador_visto");
    List<Muestra> visita; int va = -1; Globo globo; Marco marco; readonly System.Windows.Forms.Timer mira = new System.Windows.Forms.Timer { Interval = 150 }; readonly Button otra = new Button(), sigue = new Button(), sal = new Button(); Rectangle marcado, dondeLienzo; bool hecho;

    Rectangle De(params Control[] cs) { var r = Rectangle.Empty; foreach (Control c in cs) if (c.Visible && c.Width > 0) { Rectangle q = c.RectangleToScreen(new Rectangle(Point.Empty, c.Size)); r = r.IsEmpty ? q : Rectangle.Union(r, q); } if (!r.IsEmpty) r.Inflate(P(3), P(3)); return r; }
    int Cual(string titulo) { return guia.FindIndex(delegate(Parada p) { return p.Titulo == titulo; }); }
    void Reponer() { for (int i = 0; i < prendida.Length; i++) prendida[i] = true; pela.Checked = true; capas.TopIndex = 0; busca.Text = ""; }

    List<Muestra> Preparar()
    {
        var l = new List<Muestra>(); Func<Rectangle> nada = delegate { return Rectangle.Empty; }, chip = delegate { return lienzo.RectangleToScreen(lienzo.ClientRectangle); }; int trans = Cual("Un transistor"), gpu = Array.IndexOf(Datos.Partes, "gpu"); double t0 = 0; const string CUENTA = "25 × 17 = 425";
        Action<string, string, Func<Rectangle>, Action, string, Func<bool>> pon = delegate(string t1, string x, Func<Rectangle> d, Action h, string p, Func<bool> ya) { l.Add(new Muestra { Titulo = t1, Texto = x, Donde = d, Hace = h, Prueba = p, Hecho = ya }); };

        pon("Esto es MISIRI, por dentro", "Es el plano completo de un chip: cada compuerta, cada cable y cada transistor, en su lugar.\n\nAntes de soltarte, una vuelta de unos cuatro minutos por todo lo que puedes hacer aquí. Te enseño cada cosa y tú la pruebas.\n\nPuedes salirte cuando quieras: con F1, o con el botón ? de arriba a la derecha, la repites.", nada, delegate { Hoja(0); Parar(0); }, null, null);
        pon("Muévete", "Pon el ratón sobre el chip, aprieta el botón izquierdo y arrastra: el chip se va contigo.\n\nCon el teclado son las flechas.", chip, delegate { Hoja(0); Parar(0); }, "Pruébalo: arrastra el chip", delegate { return vuelo == null && Math.Abs(s.C.Lejos / a.Lejos - 1) < 1e-6 && Math.Abs(s.C.X - a.X) + Math.Abs(s.C.Y - a.Y) > 0.02 * a.Lejos; });
        pon("Acércate", "Gira la rueda del ratón: el chip se acerca justo a donde apuntas. En el camino se quitan solos los pisos de metal que estorban, hasta que quedan los transistores.\n\nCon el teclado son + y -. Abajo a la izquierda, una regla dice cuánto mide lo que ves.", chip, delegate { Hoja(0); Parar(0); }, "Pruébalo: acércate a lo que quieras", delegate { return s.C.Lejos < 0.6 * a.Lejos && vuelo == null; });
        pon("Gíralo", "Arrastra con el botón derecho. De lado a lado, gira; de arriba a abajo, se acuesta o se levanta.\n\nCon el teclado, Q y E lo giran, y R y F lo inclinan.", chip, delegate { Hoja(0); Parar(0); }, "Pruébalo: arrastra con el botón derecho", delegate { return vuelo == null && Math.Abs(s.C.Giro - a.Giro) + Math.Abs(s.C.Alza - a.Alza) > 0.15; });
        pon("Si te pierdes", "La tecla Inicio (Home) regresa al chip completo, desde donde estés.\n\nF11 quita el panel de la derecha y deja el chip en toda la pantalla. Con F11 otra vez, o con Esc, el panel vuelve.", chip, delegate { Hoja(0); Parar(Cual("Las compuertas")); }, "Pruébalo: aprieta Inicio", delegate { return Math.Abs(s.C.Lejos / Guia.Todo.Lejos - 1) < 0.01; });
        pon("Pregúntale qué es", "Haz clic en cualquier compuerta o en cualquier cable, y el programa te dice qué es.\n\nCon doble clic, además, te acerca.", chip, delegate { Hoja(0); Parar(Cual("Una compuerta")); Escoger(-1, -1); }, "Pruébalo: haz clic en algo del chip", delegate { return celda >= 0 || red >= 0; });
        pon("La respuesta sale aquí", "Qué es, qué hace, de qué parte del chip es y cuánto mide.\n\nAbajo, con quién se conecta: en azul, lo que le entra, y en amarillo, lo que sale. Un clic en un renglón te lleva ahí. De compuerta a cable y de cable a compuerta, puedes seguir una señal por todo el chip.", delegate { return De(info.Parent); }, delegate { Hoja(0); Parar(Cual("Una compuerta")); }, "Pruébalo: haz clic en un renglón de la lista", delegate { return red >= 0; });
        pon("Busca por su nombre", "Si ya sabes qué quieres ver, escribe su nombre y aprieta Enter. Lo que encuentra sale abajo, en la lista.\n\nLos nombres son los del circuito, en Verilog: regs[10] es el registro 10 del núcleo; u_alu, su sumadora; u_programa, la memoria del programa.", delegate { return De(busca); }, delegate { Hoja(0); Parar(0); busca.Text = "regs[10]"; Buscar(busca.Text); }, null, null);
        pon("El recorrido", guia.Count + " paradas, en orden: el chip, sus partes, una compuerta, un transistor, las memorias y los pisos de metal. Cada una vuela a su lugar y explica qué es y para qué sirve.\n\nSi nunca has visto un chip por dentro, empieza por aquí.", delegate { return De(pestanas, paradas, textoGuia); }, delegate { busca.Text = ""; Hoja(0); Parar(trans); }, "Pruébalo: haz clic en otra parada", delegate { return parada != trans; });
        pon("A tu paso, o solo", "Anterior y Siguiente lo llevan a tu paso; la barra espaciadora también avanza.\n\nQue avance solo lo deja corriendo, con tiempo para leer cada parada: sirve para una clase o una exposición.", delegate { return De(anda.Parent); }, delegate { Hoja(0); Parar(trans); }, null, null);
        pon("Los pisos", "Un chip se hace por pisos, uno encima de otro. Aquí están todos.\n\nEl cuadrito prende o apaga cada piso. Un clic en su nombre quita los que tiene encima; otro clic los regresa.", delegate { return De(capas); }, delegate { Hoja(1); Reponer(); Parar(Cual("Metal 3")); capas.TopIndex = 0; }, "Pruébalo: haz clic en el nombre de otro piso", delegate { return foco != Escena.M3 || Array.IndexOf(prendida, false) >= 0; });
        pon("Sepáralos", "Esta perilla levanta los pisos uno por uno, para ver qué lleva cada uno: abajo, las compuertas; en medio, los cables, y arriba, la corriente.", delegate { return De(separa); }, delegate { Hoja(1); Reponer(); Parar(1); }, "Pruébalo: mueve la perilla", delegate { return Math.Abs(separa.Vale - 1) > 0.02; });
        pon("Dos ayudas", "La primera quita, conforme te acercas, los pisos que tapan. Apágala si los quieres ver todos.\n\nLa segunda pinta el núcleo según lo que hace cada compuerta: la sumadora de un color, los registros de otro.", delegate { return De(pela, secciones); }, delegate { Hoja(1); Reponer(); Parar(Cual("Sus secciones")); }, null, null);
        pon("Las partes", "En la misma lista, más abajo, están las partes del chip y las secciones del núcleo.\n\nUn clic enciende la que escojas, apaga las demás y te dice qué hace y cuántas compuertas lleva.", delegate { return De(capas); }, delegate { Hoja(1); Reponer(); int i = 0; while (!(((Renglon)capas.Items[i]).Que is int)) i++; IrAParte(gpu); capas.TopIndex = i - 1; }, "Pruébalo: haz clic en otra parte", delegate { return s.Resalta != gpu || s.PorSeccion; });
        pon("Ponlo a trabajar", "Escribe dos números, escoge qué hacer con ellos y dale a Calcular. Las compuertas de este plano hacen la cuenta de verdad, y se encienden conforme trabajan.\n\nLa primera vez tarda unos segundos, mientras el chip enciende.", delegate { return De(pestanas, numA.Parent, toca.Parent); }, delegate { numA.Text = "25"; numB.Text = "17"; cual.SelectedIndex = 2; bool nueva = ciclos.Length > 0 && resultado != CUENTA; Hoja(2); if (nueva) Calcular(); }, "Pruébalo: cambia un número y aprieta Enter", delegate { return !calculando && resultado != "" && resultado != CUENTA; });
        pon("El tiempo, a tu gusto", "En el chip, una multiplicación dura 145 milmillonésimas de segundo, desde que lee los números hasta que guarda el resultado. Aquí la ves muy frenada, y con la perilla va más rápido o más lento.\n\nPausa la detiene; Atrás y Adelante brincan de un momento importante a otro. Si no quieres que la cámara se mueva sola, apaga la casilla.", delegate { return De(toca.Parent, velocidad.Parent); }, delegate { Hoja(2); if (luces != null) Tocar(true); }, null, null);
        pon("Lo que pasa, escrito", "Arriba, la instrucción que va y qué hace. Abajo, cada cosa que ocurre y a qué hora, en nanosegundos.\n\nUn clic en un renglón te lleva a ese momento y a ese lugar del chip.", delegate { return De(textoCuenta, pasos); }, delegate { Hoja(2); APaso(Math.Min(2, todos.Count - 1)); }, null, null);
        pon("La cuenta completa", "De izquierda a derecha va el tiempo, y cada columna es una instrucción. Cada renglón es una sección del núcleo: donde hay color, está trabajando.\n\nArrastra para ir al momento que quieras.", delegate { return De(abajo); }, delegate { Hoja(2); APaso(Math.Min(2, todos.Count - 1)); t0 = t; }, "Pruébalo: arrastra sobre la línea de tiempo", delegate { return !corre && Math.Abs(t - t0) > 1; });
        pon("Ya sabes usarlo", "Eso es todo lo que hay. Empieza por el recorrido, o vete directo a lo que te dio curiosidad: aquí no se descompone nada.\n\nPara repetir esta visita, F1 o el botón ?.", nada, delegate { Hoja(0); Parar(0); }, null, null);
        return l;
    }

    void Visitar(int k)
    {
        if (!lista) return; if (visita == null) visita = Preparar(); if (!lado.Visible) Completa();
        if (globo == null)
        {
            globo = new Globo(); marco = new Marco(); Boton(sigue, globo.Botones, "Siguiente", delegate { Visitar(va + 1); }); Boton(otra, globo.Botones, "Anterior", delegate { Visitar(va - 1); }); Boton(sal, globo.Botones, "Salir", Terminar); sigue.BackColor = Tema.Acento;
            foreach (Button b in new[] { sigue, otra, sal }) b.Font = new Font("Segoe UI", 10); mira.Tick += delegate { Mirar(); };
        }
        if (k < 0) return; if (k >= visita.Count) { Terminar(); return; }
        va = k; hecho = false; Muestra m = visita[k]; m.Hace(); globo.Titulo.Text = m.Titulo; globo.Texto.Text = m.Texto; globo.Prueba.Text = m.Prueba ?? ""; globo.Prueba.ForeColor = Color.FromArgb(255, 200, 80); globo.Cuantas.Text = (k + 1) + " de " + visita.Count;
        sigue.Text = k == 0 ? "Empezar" : k == visita.Count - 1 ? "Terminar" : "Siguiente"; otra.Visible = k > 0; sal.Text = k == 0 ? "Ahora no" : "Salir"; sal.Visible = k < visita.Count - 1;
        globo.Medir(P(430), P(16)); PerformLayout(); Acomodar(); mira.Start(); Activate(); lienzo.Focus();
    }
    void Acomodar()                                      // Junto a lo que se explica y sin taparlo; si es el chip, en su esquina
    {
        marcado = visita[va].Donde(); dondeLienzo = lienzo.RectangleToScreen(lienzo.ClientRectangle); Rectangle z = dondeLienzo; int o = P(14), x = z.Left + o, y = z.Top + o;
        if (marcado.IsEmpty) { x = z.Left + (z.Width - globo.Width) / 2; y = z.Top + (z.Height - globo.Height) / 2; } else if (marcado.Left >= z.Right - o) { x = marcado.Left - globo.Width - o; y = Math.Max(z.Top + o, Math.Min(z.Bottom - globo.Height - o, marcado.Top)); }
        globo.Location = new Point(x, y); if (!globo.Visible) globo.Show(this); if (marcado.IsEmpty) marco.Hide(); else { marco.Rodear(marcado, P(3)); if (!marco.Visible) marco.Show(this); }
    }
    void Mirar()
    {
        if (va < 0 || WindowState == FormWindowState.Minimized) return; if (visita[va].Donde() != marcado || lienzo.RectangleToScreen(lienzo.ClientRectangle) != dondeLienzo) Acomodar();
        if (!hecho && visita[va].Hecho != null && visita[va].Hecho()) { hecho = true; globo.Prueba.Text = "Eso es. Sigue probando, o pasa a lo siguiente."; globo.Prueba.ForeColor = Color.FromArgb(110, 220, 130); globo.Medir(P(430), P(16)); Acomodar(); }
    }
    void Terminar()
    {
        mira.Stop(); va = -1; globo.Hide(); marco.Hide(); Reponer(); Hoja(0); Parar(0); Activate(); lienzo.Focus();
        if (Guiar) try { Directory.CreateDirectory(Path.GetDirectoryName(Visto)); File.WriteAllText(Visto, ""); } catch (IOException) { } catch (UnauthorizedAccessException) { }   // Si no se puede, la próxima vez se ofrece otra vez
    }

    // ---- Para las pruebas
    public int Visitas { get { if (visita == null) visita = Preparar(); return visita.Count; } }
    public void AVisita(int k) { Visitar(k); while (calculando) { Application.DoEvents(); System.Threading.Thread.Sleep(10); } if (vuelo != null) { s.C = a; vuelo = null; } Application.DoEvents(); }
    public void AlFinal() { Terminar(); }
    public Rectangle Marcado { get { return marcado; } }
    public Rectangle DondeGlobo { get { return globo.Bounds; } }
    public string Explica { get { return visita[va].Titulo; } }
    public bool Pide { get { return visita[va].Hecho != null; } }
    public bool Hecho { get { Mirar(); return hecho; } }
}
