// Placa: manda un programa al cargador de la placa por el puerto serie, sin Vivado. El protocolo
// está en rtl/peripherals/cargador.v: marca, esperar STRT, número de palabras, palabras y su suma,
// cada número en 4 bytes del menos significativo al más; la placa contesta RDY o ERR.
using System;
using System.IO.Ports;

static class Placa
{
    const int PALABRAS = 16384;                       // Lo que cabe en imem

    public static string[] Puertos() { return SerialPort.GetPortNames(); }

    // null si el programa quedó corriendo en la placa; si no, qué pasó
    public static string Cargar(string puerto, uint[] programa)
    {
        if (programa.Length == 0 || programa.Length > PALABRAS)
            return "El programa tiene " + programa.Length + " palabras; caben de 1 a " + PALABRAS + ".";
        var datos = new byte[4 * (programa.Length + 2)];
        uint suma = 0;
        Poner(datos, 0, (uint)programa.Length);
        for (int i = 0; i < programa.Length; i++) { Poner(datos, 4 * (i + 1), programa[i]); suma += programa[i]; }
        Poner(datos, datos.Length - 4, suma);

        using (var p = new SerialPort(puerto, 115200, Parity.None, 8, StopBits.One))
        {
            p.ReadTimeout = 2000;
            p.Open();
            p.DiscardInBuffer();
            p.Write(new byte[] { 0xA5, 0x5A, 0xC3, 0x3C }, 0, 4);
            if (Esperar(p) != "STRT")
                return "La placa no contestó en " + puerto + ". ¿Es su puerto, y tiene un circuito con cargador?";
            p.Write(datos, 0, datos.Length);
            p.ReadTimeout = 2000 + datos.Length / 10;      // 115200 baudios: unos 11,520 bytes por segundo
            switch (Esperar(p))
            {
                case "RDY": return null;
                case "ERR": return "La placa recibió el programa con errores (ERR). Vuelve a intentarlo.";
                default: return "La placa dejó de contestar a la mitad de la carga.";
            }
        }
    }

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
