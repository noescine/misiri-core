// Tema: los colores oscuros de la ventana, que cansan menos la vista. Pinta los menús y las barras
// (ToolStripManager.Renderer) y pide a Windows la barra de título y las de desplazamiento oscuras.
using System;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Windows.Forms;

class Tema : ToolStripRenderer
{
    public static readonly Color Fondo = Color.FromArgb(30, 30, 30),       // El editor, la consola y las pestañas
                                 Panel = Color.FromArgb(37, 37, 38),       // Menús y barras
                                 Campo = Color.FromArgb(45, 45, 48),       // Donde se escribe
                                 Borde = Color.FromArgb(62, 62, 66),       // Líneas y lo que está bajo el ratón
                                 Acento = Color.FromArgb(0, 122, 204),     // La pestaña que se ve
                                 Texto = Color.FromArgb(212, 212, 212),
                                 Tenue = Color.FromArgb(133, 133, 133);

    [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int atributo, ref int valor, int largo);
    [DllImport("uxtheme.dll", CharSet = CharSet.Unicode)] static extern int SetWindowTheme(IntPtr h, string app, string lista);

    // Windows 10 20H1 o más nuevo; en los anteriores no hace nada
    public static void TituloOscuro(IntPtr ventana) { int si = 1; DwmSetWindowAttribute(ventana, 20, ref si, 4); }
    public static void BarrasOscuras(Control c)
    {
        if (c is TextBoxBase) c.HandleCreated += delegate { SetWindowTheme(c.Handle, "DarkMode_Explorer", null); };
        foreach (Control h in c.Controls) BarrasOscuras(h);
    }

    protected override void OnRenderToolStripBackground(ToolStripRenderEventArgs e)
    {
        using (var b = new SolidBrush(Panel)) e.Graphics.FillRectangle(b, e.AffectedBounds);
    }
    protected override void OnRenderToolStripBorder(ToolStripRenderEventArgs e)
    {
        if (e.ToolStrip is ToolStripDropDown)
            using (var p = new Pen(Borde)) e.Graphics.DrawRectangle(p, 0, 0, e.ToolStrip.Width - 1, e.ToolStrip.Height - 1);
    }
    protected override void OnRenderMenuItemBackground(ToolStripItemRenderEventArgs e) { Resaltar(e); }
    protected override void OnRenderButtonBackground(ToolStripItemRenderEventArgs e) { Resaltar(e); }
    static void Resaltar(ToolStripItemRenderEventArgs e)
    {
        var r = new Rectangle(Point.Empty, e.Item.Size);
        var boton = e.Item as ToolStripButton;
        if (boton != null && boton.Checked)                  // Las pestañas son botones: la que se ve, con una raya arriba
        {
            using (var b = new SolidBrush(Fondo)) e.Graphics.FillRectangle(b, r);
            using (var b = new SolidBrush(Acento)) e.Graphics.FillRectangle(b, 0, 0, r.Width, 2);
        }
        else if (e.Item.Enabled && (e.Item.Selected || e.Item.Pressed))
            using (var b = new SolidBrush(Borde)) e.Graphics.FillRectangle(b, r);
    }
    protected override void OnRenderSeparator(ToolStripSeparatorRenderEventArgs e)
    {
        using (var p = new Pen(Borde))
            if (e.Vertical) e.Graphics.DrawLine(p, e.Item.Width / 2, 4, e.Item.Width / 2, e.Item.Height - 4);
            else e.Graphics.DrawLine(p, 4, e.Item.Height / 2, e.Item.Width - 4, e.Item.Height / 2);
    }
    protected override void OnRenderItemText(ToolStripItemTextRenderEventArgs e)
    {
        e.TextColor = e.Item.Enabled ? Texto : Tenue;
        base.OnRenderItemText(e);
    }
    protected override void OnRenderArrow(ToolStripArrowRenderEventArgs e) { e.ArrowColor = Texto; base.OnRenderArrow(e); }
}

// Un TabControl sin sus pestañas ni su borde claro: de elegir la página se encarga una barra con el Tema
class Hojas : TabControl
{
    protected override void WndProc(ref Message m)
    {
        if (m.Msg == 0x1328) { m.Result = (IntPtr)1; return; }    // TCM_ADJUSTRECT: la página ocupa todo
        base.WndProc(ref m);
    }
}
