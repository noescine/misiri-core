// Bocinas: lo que toca el programa simulado, por las bocinas de la PC, con waveOut de Windows. Cuando hay bastante en espera
// detiene al simulador: con sonido, el programa corre a la velocidad de la placa. Si la PC no alcanza esa velocidad, junta otra
// vez antes de seguir, y se oye entrecortado.
using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

class Bocinas : IDisposable
{
    const int BLOQUES = 10, MUESTRAS = 1200;             // 10 de 25 ms: lo que se oye va un cuarto de segundo atrás
    const int LISTO = 1;                                 // En Banderas: ya sonó
    [StructLayout(LayoutKind.Sequential)]
    struct Formato { public ushort Tipo, Canales; public int Hz, PorSegundo; public ushort Marco, Bits, Extra; }
    [StructLayout(LayoutKind.Sequential)]
    struct Bloque { public IntPtr Datos; public int Largo, Grabado; public IntPtr Usuario; public int Banderas, Vueltas; public IntPtr Siguiente, Reservado; }
    static readonly int CABEZA = Marshal.SizeOf(typeof(Bloque)), BANDERAS = (int)Marshal.OffsetOf(typeof(Bloque), "Banderas");

    readonly AutoResetEvent sono = new AutoResetEvent(false);     // Windows avisa cada vez que termina uno
    readonly int[] muestras = new int[MUESTRAS];
    IntPtr h, memoria;
    int van, cual, juntos;                               // Muestras de este bloque, qué bloque es, y cuántos hay en pausa
    bool abierta, pausa;

    IntPtr Lugar(int k) { return memoria + k * (CABEZA + 4 * MUESTRAS); }
    public bool Hay { get { return h != IntPtr.Zero; } }
    bool Sono(int k) { return (Marshal.ReadInt32(Lugar(k), BANDERAS) & LISTO) != 0; }

    // Una muestra: izquierda en los 16 bits de abajo y derecha en los de arriba, como en SONIDO y como la quiere Windows
    public void Poner(uint muestra)
    {
        if (!abierta) Abrir();
        if (!Hay) return;
        muestras[van++] = (int)muestra;
        if (van < MUESTRAS) return;
        van = 0;
        if (!pausa && Sono((cual + BLOQUES - 1) % BLOQUES)) { waveOutPause(h); pausa = true; juntos = 0; }   // Se acabó lo que había
        IntPtr b = Lugar(cual);
        Marshal.Copy(muestras, 0, b + CABEZA, MUESTRAS);
        waveOutWrite(h, b, CABEZA);
        cual = (cual + 1) % BLOQUES;
        if (pausa && ++juntos == BLOQUES - 1) { waveOutRestart(h); pausa = false; }
        while (!Sono(cual)) if (!sono.WaitOne(1000)) { Dispose(); return; }      // Desconectaron las bocinas
    }

    void Abrir()
    {
        abierta = true;
        var f = new Formato { Tipo = 1, Canales = 2, Hz = 48000, PorSegundo = 48000 * 4, Marco = 4, Bits = 16 };
        const int LA_DE_SIEMPRE = -1, CON_EVENTO = 0x50000;
        if (waveOutOpen(out h, LA_DE_SIEMPRE, ref f, sono.SafeWaitHandle.DangerousGetHandle(), IntPtr.Zero, CON_EVENTO) != 0) { h = IntPtr.Zero; return; }
        memoria = Marshal.AllocHGlobal(BLOQUES * (CABEZA + 4 * MUESTRAS));
        for (int k = 0; k < BLOQUES; k++)
        {
            Marshal.StructureToPtr(new Bloque { Datos = Lugar(k) + CABEZA, Largo = 4 * MUESTRAS }, Lugar(k), false);
            waveOutPrepareHeader(h, Lugar(k), CABEZA);
            Marshal.WriteInt32(Lugar(k), BANDERAS, Marshal.ReadInt32(Lugar(k), BANDERAS) | LISTO);
        }
        waveOutPause(h); pausa = true;
    }

    public void Dispose()
    {
        if (Hay)
        {
            waveOutReset(h);
            for (int k = 0; k < BLOQUES; k++) waveOutUnprepareHeader(h, Lugar(k), CABEZA);
            waveOutClose(h);
            Marshal.FreeHGlobal(memoria);
            h = IntPtr.Zero;
        }
        sono.Dispose();
    }

    // Lo mismo en un archivo .wav: 48 kHz, 16 bits, estéreo
    public static byte[] Wav(List<uint> sono)
    {
        var s = new MemoryStream();
        var w = new BinaryWriter(s);
        int n = sono.Count * 4;
        w.Write(0x46464952); w.Write(36 + n); w.Write(0x45564157); w.Write(0x20746D66); w.Write(16);     // "RIFF", "WAVE", "fmt "
        w.Write((short)1); w.Write((short)2); w.Write(48000); w.Write(48000 * 4); w.Write((short)4); w.Write((short)16);
        w.Write(0x61746164); w.Write(n);                 // "data"
        foreach (uint m in sono) w.Write(m);
        return s.ToArray();
    }

    [DllImport("winmm.dll")] static extern int waveOutOpen(out IntPtr h, int cual, ref Formato f, IntPtr evento, IntPtr dato, int banderas);
    [DllImport("winmm.dll")] static extern int waveOutPrepareHeader(IntPtr h, IntPtr bloque, int tamano);
    [DllImport("winmm.dll")] static extern int waveOutUnprepareHeader(IntPtr h, IntPtr bloque, int tamano);
    [DllImport("winmm.dll")] static extern int waveOutWrite(IntPtr h, IntPtr bloque, int tamano);
    [DllImport("winmm.dll")] static extern int waveOutPause(IntPtr h);
    [DllImport("winmm.dll")] static extern int waveOutRestart(IntPtr h);
    [DllImport("winmm.dll")] static extern int waveOutReset(IntPtr h);
    [DllImport("winmm.dll")] static extern int waveOutClose(IntPtr h);
}
