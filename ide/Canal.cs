// Canal: el camino a la placa. Por un puerto serie (la UART, a 921600) o por su USB 2.0: el FT232H en
// FIFO 245, con ftd2xx.dll, la DLL del driver de FTDI que Windows instala con el chip. Tiene lo que
// la aplicación usa de SerialPort, con el mismo comportamiento: ReadByte da TimeoutException si no
// llega nada a tiempo, y lo demás, IOException si el cable ya no está.
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Ports;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

class Canal : IDisposable
{
    public const string USB = "USB ";                   // Así empieza el nombre de un USB: "USB 218IHEFU"
    static readonly Encoding Latin1 = Encoding.GetEncoding(28591);   // Cada byte, un carácter

    readonly SerialPort p;
    IntPtr h;                                            // El FT232H abierto; Zero si es un puerto serie o ya se cerró
    int espera = 2000, escribe = 2000;
    public readonly string PortName;
    public event Action DataReceived;

    Canal(string nombre, SerialPort p, IntPtr h)
    {
        PortName = nombre; this.p = p; this.h = h;
        if (p != null) { p.DataReceived += delegate { var a = DataReceived; if (a != null) a(); }; return; }
        Tiempos();
        // El driver no avisa cuando llega algo: se pregunta cada 2 ms
        new Thread(delegate()
        {
            uint n;
            while (h == this.h && FT_GetQueueStatus(h, out n) == 0)
            {
                var a = DataReceived;
                if (n > 0 && a != null) a();
                Thread.Sleep(2);
            }
        }) { IsBackground = true }.Start();
    }

    // Los FT232H en FIFO 245 que no son un cable JTAG: esos llevan los datos de Digilent en la zona de
    // usuario de su EEPROM (desde la palabra 0x10), y el de la placa la tiene vacía.
    // shortcut: un FT232H en FIFO 245 de otro aparato también saldría; si pasa, filtrar por número de serie
    public static List<string> Usbs()
    {
        var hay = new List<string>();
        uint n;
        try { if (FT_CreateDeviceInfoList(out n) != 0) return hay; }
        catch (DllNotFoundException) { return hay; }     // Sin el driver de FTDI no hay USB que ver
        for (uint i = 0; i < n; i++)
        {
            var serie = new byte[16]; var nombre = new byte[64];
            uint flags, tipo, id, lugar; IntPtr x;
            if (FT_GetDeviceInfoDetail(i, out flags, out tipo, out id, out lugar, serie, nombre, out x) != 0 || tipo != 8) continue;   // 8: FT232H
            string s = Latin1.GetString(serie).Split('\0')[0];     // Tras el \0 viene basura
            IntPtr k;
            if (s == "" || FT_OpenEx(s, 1, out k) != 0) continue;   // Abierto por otro (Vivado, con el JTAG): no es
            ushort w0, usuario = 0;
            bool fifo = FT_ReadEE(k, 0, out w0) == 0 && (w0 & 0xF) == 1;
            for (uint j = 0x10; j < 0x18; j++) { ushort v; FT_ReadEE(k, j, out v); usuario |= v; }
            FT_Close(k);
            if (fifo && usuario == 0) hay.Add(USB + s);
        }
        return hay;
    }

    // El canal abierto; null y el porqué si no se puede
    public static Canal Abrir(string nombre, out string error)
    {
        error = null;
        if (nombre.StartsWith(USB))
        {
            IntPtr k;
            int r;
            try { r = FT_OpenEx(nombre.Substring(USB.Length), 1, out k); }
            catch (DllNotFoundException) { error = "No está el driver de FTDI (ftd2xx.dll): instálalo para usar el USB 2.0 de la placa."; return null; }
            if (r != 0) { error = "No pude abrir " + nombre + ": otro programa lo tiene, o ya no está conectado."; return null; }
            // Por si quedó en otro modo: vuelve al de su EEPROM, el FIFO; y que mande lo que tenga cada 2 ms
            FT_SetBitMode(k, 0, 0); FT_SetLatencyTimer(k, 2); FT_Purge(k, 3);
            return new Canal(nombre, null, k);
        }
        var p = new SerialPort();
        try
        {
            p.PortName = nombre; p.BaudRate = 921600; p.ReadTimeout = 2000; p.WriteTimeout = 2000;
            p.Encoding = Latin1;
            p.Open();
            return new Canal(nombre, p, IntPtr.Zero);
        }
        catch (UnauthorizedAccessException) { error = "Otro programa tiene abierto " + nombre + " (un monitor serie, por ejemplo). Ciérralo y vuelve a intentarlo."; }
        catch (Exception e) { if (!(e is IOException || e is ArgumentException)) throw; error = "No existe el puerto " + nombre + ". " + Placa.SIN_PUERTO; }
        p.Dispose();
        return null;
    }

    void Tiempos() { Revisar(FT_SetTimeouts(h, (uint)espera, (uint)escribe)); }

    void Revisar(int r)
    {
        if (h == IntPtr.Zero) throw new InvalidOperationException(PortName + " está cerrado.");
        if (r != 0) throw new IOException("Se perdió " + PortName + " (D2XX " + r + ").");
    }

    public int ReadTimeout
    {
        get { return p != null ? p.ReadTimeout : espera; }
        set { if (p != null) p.ReadTimeout = value; else { espera = value; Tiempos(); } }
    }

    public bool IsOpen { get { uint n; return p != null ? p.IsOpen : h != IntPtr.Zero && FT_GetQueueStatus(h, out n) == 0; } }

    public int BytesToWrite
    {
        get
        {
            if (p != null) return p.BytesToWrite;
            uint rx, tx, ev;
            Revisar(FT_GetStatus(h, out rx, out tx, out ev));
            return (int)tx;
        }
    }

    public void DiscardInBuffer() { if (p != null) p.DiscardInBuffer(); else Revisar(FT_Purge(h, 1)); }

    public void Write(string s) { byte[] b = Latin1.GetBytes(s); Write(b, 0, b.Length); }

    public void Write(byte[] b, int i, int n)
    {
        if (p != null) { p.Write(b, i, n); return; }
        for (uint salio; n > 0; i += (int)salio, n -= (int)salio)        // Un programa que lee despacio la hace esperar: mientras algo salga, sigue
        {
            var trozo = new byte[n];
            Array.Copy(b, i, trozo, 0, n);
            Revisar(FT_Write(h, trozo, (uint)n, out salio));
            if (salio == 0) throw new TimeoutException("La placa no recibió todo por " + PortName + ".");
        }
    }

    public int ReadByte()
    {
        if (p != null) return p.ReadByte();
        var b = new byte[1];
        uint n;
        Revisar(FT_Read(h, b, 1, out n));
        if (n == 0) throw new TimeoutException();
        return b[0];
    }

    public string ReadExisting()
    {
        if (p != null) return p.ReadExisting();
        uint n, leidos;
        Revisar(FT_GetQueueStatus(h, out n));
        if (n == 0) return "";
        var b = new byte[n];
        Revisar(FT_Read(h, b, n, out leidos));
        return Latin1.GetString(b, 0, (int)leidos);
    }

    public void Dispose()
    {
        if (p != null) { p.Dispose(); return; }
        IntPtr k = h;
        h = IntPtr.Zero;                                 // El hilo que pregunta se detiene
        if (k != IntPtr.Zero) FT_Close(k);
    }

    [DllImport("ftd2xx.dll")] static extern int FT_CreateDeviceInfoList(out uint n);
    [DllImport("ftd2xx.dll")] static extern int FT_GetDeviceInfoDetail(uint i, out uint flags, out uint tipo, out uint id, out uint lugar, byte[] serie, byte[] nombre, out IntPtr h);
    [DllImport("ftd2xx.dll")] static extern int FT_OpenEx(string serie, uint como, out IntPtr h);
    [DllImport("ftd2xx.dll")] static extern int FT_Close(IntPtr h);
    [DllImport("ftd2xx.dll")] static extern int FT_ReadEE(IntPtr h, uint palabra, out ushort v);
    [DllImport("ftd2xx.dll")] static extern int FT_SetBitMode(IntPtr h, byte mascara, byte modo);
    [DllImport("ftd2xx.dll")] static extern int FT_SetLatencyTimer(IntPtr h, byte ms);
    [DllImport("ftd2xx.dll")] static extern int FT_SetTimeouts(IntPtr h, uint leer, uint escribir);
    [DllImport("ftd2xx.dll")] static extern int FT_Purge(IntPtr h, uint que);
    [DllImport("ftd2xx.dll")] static extern int FT_GetQueueStatus(IntPtr h, out uint n);
    [DllImport("ftd2xx.dll")] static extern int FT_GetStatus(IntPtr h, out uint rx, out uint tx, out uint eventos);
    [DllImport("ftd2xx.dll")] static extern int FT_Write(IntPtr h, byte[] b, uint n, out uint salio);
    [DllImport("ftd2xx.dll")] static extern int FT_Read(IntPtr h, byte[] b, uint n, out uint leidos);
}
