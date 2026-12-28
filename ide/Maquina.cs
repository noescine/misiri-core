// Maquina: simulador de misiri_soc, exacto en ciclos. Ciclo avanza de uno en uno, igual que el circuito; Correr, muchos de corrido.
// En el bus externo tiene lo de las pruebas (consola, fin, líneas, azar) y lo de la placa (LEDs,
// display, la UART, que aquí manda al instante, y HDMI1: la terminal, que nunca está ocupada, y la
// imagen de la DDR3, siempre lista). Lo que tarda gpu es aproximado: en la placa depende de la DDR3. SALIDA se guarda, pero aquí la UART y el USB son una sola consola.
using System;
using System.Collections.Generic;
using System.Text;

class Maquina
{
    // ---- Memorias
    public readonly uint[] Rom = new uint[8192], Ram = new uint[32768];   // 32 KiB y 128 KiB
    public readonly Flash Chip = new Flash();
    public readonly Perifericos Aparatos = new Perifericos();   // Los pines de J9, el PWM, el sonido y el I2C
    readonly Producto Productos = new Producto();

    // ---- Estado del núcleo
    public readonly uint[] X = new uint[32];
    public uint PC;
    public uint mtvec, mscratch, mepc, mcause, mtval, punto;
    public bool MIE, MPIE, para;                         // para: el punto de paro está puesto
    public byte mie, mip;
    public int frm, fflags;
    public ulong mcycle, minstret;
    byte irqAntes;
    bool valido;
    int paso;

    // ---- Temporizador, SPI y esperas
    uint periodo, cuenta;
    bool timerIrq, elegido;
    byte spiRecibido;
    long libre;                                          // Ciclo en que el SPI se desocupa
    int iLleva, iTarda, dLleva;
    bool iMal;
    const int ESPERA_D = 133, ESPERA_I = 135;            // Lo que tarda de más lo que está en la flash

    // ---- Lo que se ve desde afuera
    public long Ciclos, Instrucciones, Trampas, Esperas;
    public bool Termino;
    public uint Resultado;
    public readonly StringBuilder Consola = new StringBuilder();
    byte lineas;
    Random azar = new Random(1);

    // ---- Lo de la placa
    uint leds, display, salida;
    bool escrito;                                        // El display muestra guiones hasta que se escribe
    readonly Queue<byte> entrada = new Queue<byte>();   // Lo que mandó la persona y no ha llegado
    readonly byte[] cola = new byte[16];                // Como en la placa: con la cola llena, lo que llega se pierde
    int pone, saca;                                      // Con un bit de más: iguales es vacía
    long otroByte;                                       // Ciclo en que puede llegar el siguiente
    const int BYTE_UART = 650;                           // 10 bits de 65 ciclos: 921600 baudios

    // ---- La terminal de HDMI1, como pantalla.v: la letra (f, c) está en Pantalla[f * Columnas + c]
    public readonly byte[] Pantalla = new byte[67 * 240];
    public int Columnas, Renglones, Tamano, X0, Y0;
    public bool Opaca;
    public int PantallaCambios;                          // Crece con cada cambio: la ventana redibuja si cambió
    int fila, columna;
    bool pendiente;                                      // Se escribió en la última columna: lo siguiente va abajo

    // ---- La imagen de atrás, como grafico.v: 32 imágenes de 4 MiB, que se crean al escribirlas
    public int Escala, Pagina;                           // Pagina: la que se ve
    int pedida, hastaCuadro;                             // La que pidió el programa: se ve al empezar el cuadro
    public int Modo;                                     // VIDEO_MODO que se ve. Bit 0: 1280 x 720 a 60 Hz, y no 1920 x 1080 a 30
    int modoPedido;                                      // Como pedida: se ve al empezar el cuadro
    public const int FRECUENCIA = 60000000;              // El reloj del núcleo en la placa
    public static string Tiempo(long ciclos)             // Lo que tardan en la placa
    {
        double s = ciclos / (double)FRECUENCIA;
        return s >= 1 ? s.ToString("0.00") + " s" : s >= 1e-3 ? (s * 1e3).ToString("0.00") + " ms" : (s * 1e6).ToString("0.00") + " µs";
    }
    // Ciclos de un cuadro de 2200 x 1125 o de 1650 x 750 pixeles a 74.21875 MHz
    public const int CUADRO = (int)(FRECUENCIA * 2475000L / 74218750), CUADRO_720 = (int)(FRECUENCIA * 1237500L / 74218750);
    public readonly uint[] Paleta = new uint[256];
    public readonly byte[][] Imagen = new byte[32][];

    // ---- gpu.v: dibuja al llegar la orden, y se queda ocupada lo que tardaría. En la cola, cuándo termina cada una
    readonly Queue<long> gpu = new Queue<long>(), avisos = new Queue<long>();
    long gpuLibre;
    uint gDestino, gOrigen, gTamano, gU, gV, gDu, gDv;
    int gL, gDl;                                         // La luz, en 8.16
    readonly uint[] medio = new uint[26];                // Los registros 15 a 25, de los triángulos
    readonly byte[] interna = new byte[16384];           // Las texturas y, desde el 8192, la tabla de luz
    // Lo que dejó otro programa: en la placa, un reset no borra la paleta, las imágenes ni la memoria de gpu. Aquí
    // empiezan con basura, y así se nota si un programa no las llenó
    static readonly byte[] Sobras = new byte[1 << 22];
    static Maquina() { new Random(1).NextBytes(Sobras); }
    byte[] Lienzo(uint p) { return Imagen[p] ?? (Imagen[p] = (byte[])Sobras.Clone()); }
    byte LeerPunto(uint b) { b &= 0x7FFFFFF; return (Imagen[b >> 22] ?? Sobras)[b & 0x3FFFFF]; }
    void Pintar(uint b, byte c) { b &= 0x7FFFFFF; Lienzo(b >> 22)[b & 0x3FFFFF] = c; }
    void GpuEnCero() { gDestino = gOrigen = gTamano = gU = gV = gDu = gDv = 0; gL = gDl = 0; Array.Clear(medio, 0, medio.Length); }
    // El color del punto de factor f de un tramo o un triángulo, ya con su luz; -1 si es el transparente
    int Textura(uint op, uint f)
    {
        int s = (int)Math.Min(2, op >> 17 & 3);
        uint m = (16u << s) - 1, textura = (op >> 12 & 31 & ~((1u << 2 * s) - 1)) << 8;
        byte c = interna[textura | (gV + f * gDv >> 16 & m) << 4 + s | gU + f * gDu >> 16 & m];
        long luz = gL + (long)f * gDl >> 16;
        return (op & 0x100) != 0 && c == (byte)op ? -1 : interna[8192 | (int)Math.Max(0, Math.Min(7, luz)) << 8 | c];
    }
    void GpuAlDia() { while (gpu.Count > 0 && gpu.Peek() <= Ciclos) gpu.Dequeue(); }
    bool Gpu(uint cual, uint dato)                       // false: la cola está llena
    {
        GpuAlDia();
        if (gpu.Count == 64) return false;
        uint ancho = gTamano & 0xFFF, alto = gTamano >> 16 & 0xFFF;
        double tarda = 1;                                // En ciclos de 100 MHz
        uint palabras = ((gOrigen & 15) + ancho + 15) / 16;            // Un renglón del origen, de 16 en 16 bytes
        double leer = ESPERA + palabras * LEER_16;
        if (cual == 0) GpuEnCero();
        else if (cual == 1) gDestino = dato;
        else if (cual == 2) gOrigen = dato;
        else if (cual == 3) gTamano = dato;
        else if (cual == 4)
        {
            for (uint y = 0; y < alto; y++) for (uint x = 0; x < ancho; x++) Pintar(gDestino + y * 2048 + x, (byte)dato);
            tarda = alto * (1 + ancho / 16.0) * LLENAR_16;
        }
        else if (cual == 5)
        {
            uint n = Math.Max(1, dato >> 12 & 15);
            for (uint y = 0; y < alto * n; y++) for (uint x = 0; x < ancho * n; x++)
            {
                byte c = LeerPunto(gOrigen + ((dato & 0x400) != 0 ? alto - 1 - y / n : y / n) * 2048 + ((dato & 0x200) != 0 ? ancho - 1 - x / n : x / n));
                if ((dato & 0x100) == 0 || c != (byte)dato) Pintar(gDestino + y * 2048 + x, c);
            }
            tarda = alto * (n * n * ancho + (palabras > 1 ? n * leer : leer + 2 * (n - 1)));     // Agrandado, el renglón que cabe en 16 bytes se lee una vez
        }
        else if (cual == 7)
        {
            for (uint y = 0; y < alto; y++) for (uint x = 0; x < ancho; x++) interna[dato++ & 0x3FFF] = LeerPunto(gOrigen + y * 2048 + x);
            tarda = alto * (ancho + leer);
        }
        else if (cual == 8) gU = dato;
        else if (cual == 9) gV = dato;
        else if (cual == 10) gDu = dato;
        else if (cual == 11) gDv = dato;
        else if (cual == 12) gDl = (int)(dato << 8) >> 8;
        else if (cual == 14) gL = (int)(dato << 8) >> 8;
        else if (cual > 14 && cual < 26) medio[cual] = dato;
        else if (cual == 13)
        {
            uint paso = (dato & 0x200) != 0 ? 2048u : 1;
            gL = ((int)(dato << 9) >> 28) << 16;
            for (uint k = 0; k < ancho; k++)
            {
                uint d = (dato >> 23) + ((dato & 0x800) != 0 ? 0 - k : k) & 511, f = (dato & 0x400) == 0 ? k : d < 2 ? 65535 : 65536 / d;
                int color = Textura(dato, f);
                if (color >= 0) Pintar(gDestino + k * paso, (byte)color);
            }
            tarda = 14 + ancho * ((dato & 0x200) != 0 ? ABAJO : 1);
        }
        else if (cual == 26)
            for (uint y = 0; y < alto; y++)
            {
                uint xi = (medio[16] & 0xFFFFFFF) >> 16, xd = (medio[18] & 0xFFFFFFF) >> 16, leidas = 0, antes = 0, escritas = 0, ultima = 0;
                for (uint k = xi; k < xd; k++)
                {
                    uint d = gDestino + y * 2048 + k, z = medio[22] + k * (medio[23] & ~127u) >> 16, zd = (medio[25] & 31) << 22 | d & 0x3FF800 | (d & 0x3FF) << 1;
                    int color = Textura(dato, k);
                    bool conZ = (dato & 0x80000) != 0;
                    if (conZ && antes != (zd | 15)) { antes = zd | 15; leidas++; }
                    if (color < 0 || (conZ && z >= (uint)(LeerPunto(zd) | LeerPunto(zd + 1) << 8))) continue;
                    Pintar(d, (byte)color);
                    if (conZ) { Pintar(zd, (byte)z); Pintar(zd + 1, (byte)(z >> 8)); if (ultima != (zd | 15)) { ultima = zd | 15; escritas++; } }
                }
                tarda += xd > xi ? 12 + xd - xi : 1;
                if (leidas > 0) tarda += 16 + leidas * 1.22 + Math.Min(escritas, 8) * 1.1 + Math.Max(0, (int)escritas - 8) * 4.9;   // Pasando de 8, la DDR3 alterna entre leer y escribir
                medio[16] += medio[17]; medio[18] += medio[19]; gU += medio[20]; gV += medio[21]; medio[22] += medio[24];
                gL += (int)(medio[15] << 8) >> 8;
            }
        gpuLibre = Math.Max(Ciclos, gpuLibre) + (long)Math.Ceiling(tarda * (FRECUENCIA / 100e6));
        gpu.Enqueue(gpuLibre);
        if (cual == 6) avisos.Enqueue(gpuLibre);
        PantallaCambios++;
        return true;
    }
    const double LLENAR_16 = 1.16, LEER_16 = 1.45, ESPERA = 28, ABAJO = 3.05;   // Por cada 16 puntos, lo que tarda en llegar el primero y cada uno hacia abajo: medido en la placa

    // ---- Lo que pasó en el ciclo
    bool iReq, espera;
    byte ack;

    public void Reiniciar()
    {
        PC = 0; mtvec = mscratch = mepc = mcause = mtval = punto = 0; MIE = MPIE = para = false; mie = mip = irqAntes = 0;
        frm = fflags = 0; mcycle = minstret = 0; valido = false; paso = 0;
        periodo = cuenta = 0; timerIrq = elegido = iMal = false; libre = 0; iLleva = iTarda = dLleva = 0;
        Ciclos = Instrucciones = Trampas = Esperas = 0; Termino = false; Resultado = 0; lineas = 0;
        Chip.Seleccionar(false, 0);
        Aparatos.Reiniciar(); Productos.Reiniciar();
        lock (Consola) Consola.Clear();
        leds = display = 0; salida = 1; escrito = false; pone = saca = 0; Array.Clear(cola, 0, 16); otroByte = 0;
        lock (entrada) entrada.Clear();
        Columnas = 120; Renglones = 33; Tamano = 1; Opaca = false; X0 = 0; Y0 = 12;
        BorrarPantalla();
        Escala = Pagina = pedida = Modo = modoPedido = 0; hastaCuadro = CUADRO;
        for (int i = 0; i < 256; i++) Paleta[i] = BitConverter.ToUInt32(Sobras, 4 * i) & 0xFFFFFF;
        Array.Clear(Imagen, 0, Imagen.Length); Array.Copy(Sobras, interna, interna.Length);
        gpu.Clear(); avisos.Clear(); gpuLibre = 0; GpuEnCero();
    }

    void BorrarPantalla()
    {
        lock (Pantalla) for (int k = 0; k < Pantalla.Length; k++) Pantalla[k] = 0x20;
        fila = columna = 0; pendiente = false; PantallaCambios++;
    }

    // Lo mismo que pantalla.v, sin el tiempo de borrar
    public void ALaPantalla(byte b)
    {
        lock (Pantalla)
        {
            if (b >= 0x20)
            {
                if (pendiente)
                {
                    pendiente = false; columna = 0;
                    if (fila < Renglones - 1) fila++; else Subir();
                }
                Pantalla[fila * Columnas + columna] = b >= 0x7F ? (byte)0x7F : b;
                if (columna == Columnas - 1) pendiente = true; else columna++;
            }
            else if (b == '\r') { columna = 0; pendiente = false; }
            else if (b == '\n') { columna = 0; pendiente = false; if (fila < Renglones - 1) fila++; else Subir(); }
            else if (b == '\b') { if (pendiente) pendiente = false; else if (columna > 0) columna--; }
            else if (b == '\f') { BorrarPantalla(); return; }
            else return;                                 // Los demás de control no hacen nada
            PantallaCambios++;
        }
    }
    void Subir()
    {
        int c = Columnas, n = (Renglones - 1) * c;
        Array.Copy(Pantalla, c, Pantalla, 0, n);
        for (int k = n; k < n + c; k++) Pantalla[k] = 0x20;
    }

    // El formato como lo recorta pantalla.v: de 1 a 240 columnas, de 1 a 67 renglones, tamaño hasta 2
    public void Formato(uint d)
    {
        int c = (int)(d & 0xFF), r = (int)(d >> 8 & 0x7F);
        Columnas = c == 0 ? 1 : Math.Min(c, 240); Renglones = r == 0 ? 1 : Math.Min(r, 67);
        Tamano = (d & 0x20000) != 0 ? 2 : (int)(d >> 16 & 1); Opaca = (d & 0x100000) != 0;
        BorrarPantalla();
    }

    // Lo que se ve en HDMI1, ancho × alto en 0xRRGGBB (1920 × 1080 o 1280 × 720, según Modo): la imagen
    // y encima la terminal, como hdmi.v. pixeles tiene lugar para 1920 × 1080
    public void Componer(int[] pixeles, out int ancho, out int alto)
    {
        // La simulación sigue en otro hilo: cada valor se lee una vez, para que no cambie a la mitad
        int escala = Escala, x0 = X0, y0 = Y0, w = (Modo & 1) != 0 ? 1280 : 1920, h = (Modo & 1) != 0 ? 720 : 1080;
        ancho = w; alto = h;
        byte[] img = Imagen[Pagina] ?? Sobras;
        var columna = new int[w];
        for (int x = 0; x < w; x++) columna[x] = escala == 0 ? 0 : x / escala;
        for (int y = 0; y < h; y++)
        {
            int renglon = escala == 0 ? 0 : y / escala * 2048, k = y * w;
            for (int x = 0; x < w; x++)
                pixeles[k + x] = escala == 0 ? 0 : (int)Paleta[img[renglon + columna[x]]];
        }
        lock (Pantalla)
        {
            int t = Tamano, columnas = Columnas, tw = columnas << (3 + t), th = Renglones << (4 + t);
            bool opaca = Opaca;
            for (int y = Math.Max(0, y0); y < Math.Min(h, y0 + th); y++)
                for (int x = Math.Max(0, x0); x < Math.Min(w, x0 + tw); x++)
                {
                    int tx = (x - x0) >> t, ty = (y - y0) >> t, letra = Pantalla[(ty >> 4) * columnas + (tx >> 3)];
                    if ((Fuente.Puntos[letra * 16 + (ty & 15)] >> (7 - (tx & 7)) & 1) != 0) pixeles[y * w + x] = 0xFFFFFF;
                    else if (opaca) pixeles[y * w + x] = 0;
                }
        }
    }

    // Lo que la persona manda por la UART. Llega de a un byte, al ritmo de la placa
    public void Mandar(byte[] bytes) { lock (entrada) foreach (byte b in bytes) entrada.Enqueue(b); }

    // Los LEDs (del 4 al 1) y el display como se ven en la placa; vacío si el programa no los usó
    public string Placa()
    {
        if (leds == 0 && !escrito) return "";
        var s = new StringBuilder("LEDS " + Convert.ToString(leds, 2).PadLeft(4, '0') + "   DISPLAY ");
        for (int k = 5; k >= 0; k--)
        {
            s.Append(escrito ? "0123456789AbCdEF"[(int)(display >> 4 * k & 15)] : '-');
            if ((display >> 24 + k & 1) != 0) s.Append('.');
        }
        return s.ToString();
    }

    // Los mismos ciclos que Ciclo, hasta `hasta` o hasta que termine. Mientras el núcleo corre desde imem sin tocar nada de afuera,
    // lo demás solo cuenta, y se le suman todos juntos: lo que cambia algo más (un aviso, un byte que llega, el final del
    // cuadro, un CSR, escribir en un aparato, la flash) lo hace Ciclo
    public void Correr(long hasta)
    {
        while (!Termino && Ciclos < hasta)
        {
            byte entran = (byte)(lineas | Aparatos.Avisos | (timerIrq ? 1 : 0));
            long n = !valido || irqAntes != entran || mip != entran || (mip & mie) != 0 ? 0 : Math.Min(hasta, Math.Min(Aparatos.Proximo, otroByte)) - Ciclos;
            n = Math.Min(n, hastaCuadro - 1);
            if (periodo != 0) n = Math.Min(n, periodo - cuenta - 1);
            if (avisos.Count > 0) n = Math.Min(n, avisos.Peek() - Ciclos);
            long desde = Ciclos;
            uint paro = para && MIE ? punto : 1;                          // 1: el PC nunca llega
            for (n += Ciclos; Ciclos < n && PC < 0x8000 && PC != paro; Ciclos++)
            {
                uint ins = Rom[PC >> 2], op = ins & 0x7F;
                if (op == 0x23 && X[ins >> 15 & 31] + (uint)(((int)ins >> 25 << 5) | (int)(ins >> 7 & 31)) >> 28 != 1) break;
                if (op == 0x03 && X[ins >> 15 & 31] + (uint)((int)ins >> 20) >> 28 > 2) break;
                if (op == 0x73)
                {
                    if (ins != 0x10500073) break;
                    mcycle += (ulong)(n - Ciclos); Ciclos = n;            // wfi: duerme hasta que algo pase
                    break;
                }
                mcycle = Ejecutar(ins, mcycle + 1);
            }
            if (Ciclos != desde) iLleva = 0;
            hastaCuadro -= (int)(Ciclos - desde);
            if (periodo != 0) cuenta += (uint)(Ciclos - desde);
            if (Ciclos < hasta) Ciclo();
        }
    }

    public void Ciclo()
    {
        byte entran = (byte)(lineas | Aparatos.Avisos | (timerIrq ? 1 : 0));
        iReq = espera = false; ack = 0;
        bool enFlash = PC >> 24 == 0x30;
        if (iLleva == 0)
        {
            iMal = enFlash && elegido;
            iTarda = !enFlash ? 0 : elegido ? 2 : ESPERA_I + (int)Math.Max(0, libre - Ciclos - 1);
        }
        bool iListo = iLleva >= iTarda;
        escribePeriodo = false;

        if (!valido) { iReq = true; valido = true; mcycle++; }
        else Nucleo(enFlash, iListo);

        mip = irqAntes;
        irqAntes = entran;

        // Lo que cambia en el flanco
        if (enFlash && !iMal && iLleva > 0 && iLleva < iTarda - 1 && iReq && libre <= Ciclos) libre = Ciclos + 2;   // Tarda un ciclo en soltarla
        iLleva = iReq ? 0 : iLleva + 1;
        if (!espera || !iListo) dLleva = 0; else dLleva++;
        if (espera) Esperas++;
        lineas &= (byte)~ack; Aparatos.Avisos &= (byte)~ack;
        if (Ciclos >= Aparatos.Proximo) Aparatos.Pasar(Ciclos);
        if (avisos.Count > 0 && avisos.Peek() <= Ciclos) { avisos.Dequeue(); lineas |= 2; }
        if (!escribePeriodo)
        {
            timerIrq &= (ack & 1) == 0;
            if (periodo != 0 && ++cuenta == periodo) { cuenta = 0; timerIrq = true; }
        }
        if (Ciclos >= otroByte)
        {
            otroByte = Ciclos + BYTE_UART;
            lock (entrada)
                if (entrada.Count > 0)
                {
                    byte b = entrada.Dequeue();
                    if (((pone - saca) & 31) < 16) { cola[pone & 15] = b; pone = (pone + 1) & 31; }
                    lineas |= 32;                                      // Interrupción 5
                }
        }
        if (--hastaCuadro == 0)
        {
            if (Pagina != pedida || Modo != modoPedido) { Pagina = pedida; Modo = modoPedido; PantallaCambios++; }
            hastaCuadro = (Modo & 1) != 0 ? CUADRO_720 : CUADRO;
        }
        Ciclos++;
    }
    bool escribePeriodo;

    void Trampa(bool irq, uint cual, uint dato)
    {
        mepc = PC; mcause = (irq ? 0x80000000 : 0) | cual; mtval = dato;
        MPIE = MIE; MIE = false;
        PC = (mtvec & ~3u) + (irq && (mtvec & 1) != 0 ? 4 * cual : 0);
        paso = 0; iReq = true; Trampas++;
    }

    void Nucleo(bool enFlash, bool iListo)
    {
        ulong siguiente = mcycle + 1;
        bool iErr = iMal || (!enFlash && PC >= 0x8000), paro = para && MIE && PC == punto;
        uint instr = !iListo || iErr ? 0 : enFlash ? Chip.Palabra(PC) : Rom[PC >> 2];
        if (enFlash && iListo && !iErr) Rom[Rom.Length - 1] = instr;       // Pasa por ahí, como en memory_controller.v
        int pend = mip & mie;
        bool wfi = iListo && !iErr && !paro && instr == 0x10500073;
        if (MIE && pend != 0 && !wfi)
        {
            uint n = 0;
            while ((pend >> (int)n & 1) == 0) n++;
            ack = (byte)(1 << (int)n);
            Trampa(true, 16 + n, 0);
        }
        else if (!iListo) espera = true;
        else if (paro) Trampa(false, 3, PC);
        else if (iErr) Trampa(false, 1, PC);
        else if (wfi && pend == 0) { }
        else siguiente = Ejecutar(instr, siguiente);
        mcycle = siguiente;
    }

    // Falta para terminar: true y la instrucción sigue en el próximo ciclo
    bool Sigue(int ciclos) { if (paso < ciclos - 1) { paso++; return true; } return false; }

    ulong Ejecutar(uint ins, ulong sigCiclo)
    {
        uint op = ins & 0x7F, rd = ins >> 7 & 31, f3 = ins >> 12 & 7, rs1 = ins >> 15 & 31, rs2 = ins >> 20 & 31, f7 = ins >> 25;
        uint a = X[rs1], b = X[rs2], v = 0, sig = PC + 4;
        int immI = (int)ins >> 20;
        bool escribe = true, contar = true;
        switch (op)
        {
            case 0x37: v = ins & 0xFFFFF000; break;
            case 0x17: v = PC + (ins & 0xFFFFF000); break;
            case 0x6F:
                v = PC + 4;
                sig = PC + (uint)(((int)ins >> 31 << 20) | (int)(ins & 0xFF000) | (int)(ins >> 9 & 0x800) | (int)(ins >> 20 & 0x7FE));
                if ((sig & 3) != 0) { Trampa(false, 0, sig); return sigCiclo; }
                break;
            case 0x67:
                if (f3 != 0) goto default;
                v = PC + 4; sig = (a + (uint)immI) & ~1u;
                if ((sig & 3) != 0) { Trampa(false, 0, sig); return sigCiclo; }
                break;
            case 0x63:
            {
                bool salta;
                switch (f3)
                {
                    case 0: salta = a == b; break;           case 1: salta = a != b; break;
                    case 4: salta = (int)a < (int)b; break;  case 5: salta = (int)a >= (int)b; break;
                    case 6: salta = a < b; break;            case 7: salta = a >= b; break;
                    default: Trampa(false, 2, ins); return sigCiclo;
                }
                escribe = false;
                if (salta)
                {
                    sig = PC + (uint)(((int)ins >> 31 << 12) | (int)(ins << 4 & 0x800) | (int)(ins >> 20 & 0x7E0) | (int)(ins >> 7 & 0x1E));
                    if ((sig & 3) != 0) { Trampa(false, 0, sig); return sigCiclo; }
                }
                break;
            }
            case 0x03:
            {
                uint dir = a + (uint)immI, w, tam = f3 & 3;
                if (tam == 3 || f3 == 6) goto default;
                if ((dir & ((1u << (int)tam) - 1)) != 0) { Trampa(false, 4, dir); return sigCiclo; }
                int r = Leer(dir, out w);
                if (r == ESPERAR) { espera = true; return sigCiclo; }
                if (r == ERROR) { Trampa(false, 5, dir); return sigCiclo; }
                w >>= (int)(8 * (dir & 3));
                v = f3 == 0 ? (uint)(sbyte)w : f3 == 1 ? (uint)(short)w : f3 == 4 ? w & 0xFF : f3 == 5 ? w & 0xFFFF : w;
                break;
            }
            case 0x23:
            {
                uint dir = a + (uint)(((int)ins >> 25 << 5) | (int)rd);
                if (f3 > 2) goto default;
                if ((dir & ((1u << (int)f3) - 1)) != 0) { Trampa(false, 6, dir); return sigCiclo; }
                int r = Escribir(dir, b, (int)f3);
                if (r == ESPERAR) { espera = true; return sigCiclo; }
                if (r == ERROR) { Trampa(false, 7, dir); return sigCiclo; }
                escribe = false;
                break;
            }
            case 0x13:
                switch (f3)
                {
                    case 0: v = a + (uint)immI; break;
                    case 2: v = (int)a < immI ? 1u : 0; break;
                    case 3: v = a < (uint)immI ? 1u : 0; break;
                    case 4: v = a ^ (uint)immI; break;
                    case 6: v = a | (uint)immI; break;
                    case 7: v = a & (uint)immI; break;
                    case 1: if (f7 != 0) goto default; v = a << (int)rs2; break;
                    case 5:
                        if (f7 == 0) v = a >> (int)rs2;
                        else if (f7 == 0x20) v = (uint)((int)a >> (int)rs2);
                        else goto default;
                        break;
                    default: Trampa(false, 2, ins); return sigCiclo;
                }
                break;
            case 0x33:
                if (f7 == 0) switch (f3)
                {
                    case 0: v = a + b; break;                     case 1: v = a << (int)(b & 31); break;
                    case 2: v = (int)a < (int)b ? 1u : 0; break;  case 3: v = a < b ? 1u : 0; break;
                    case 4: v = a ^ b; break;                     case 5: v = a >> (int)(b & 31); break;
                    case 6: v = a | b; break;                     case 7: v = a & b; break;
                }
                else if (f7 == 0x20 && f3 == 0) v = a - b;
                else if (f7 == 0x20 && f3 == 5) v = (uint)((int)a >> (int)(b & 31));
                else if (f7 == 1)
                {
                    if (f3 >= 4 && Sigue(6)) return sigCiclo;
                    switch (f3)
                    {
                        case 0: v = a * b; break;
                        case 1: v = (uint)((long)(int)a * (int)b >> 32); break;
                        case 2: v = (uint)((long)(int)a * b >> 32); break;
                        case 3: v = (uint)((ulong)a * b >> 32); break;
                        case 4: v = b == 0 ? 0xFFFFFFFF : b == 0xFFFFFFFF ? 0 - a : (uint)((int)a / (int)b); break;
                        case 5: v = b == 0 ? 0xFFFFFFFF : a / b; break;
                        case 6: v = b == 0 ? a : b == 0xFFFFFFFF ? 0 : (uint)((int)a % (int)b); break;
                        case 7: v = b == 0 ? a : a % b; break;
                    }
                }
                else goto default;
                break;
            case 0x0F:
                if (f3 != 0) goto default;
                escribe = false; break;
            case 0x73:
                if (f3 == 0)
                {
                    escribe = false;
                    if (ins == 0x73) { Trampa(false, 11, 0); return sigCiclo; }
                    if (ins == 0x100073) { Trampa(false, 3, PC); return sigCiclo; }
                    if (ins == 0x30200073) { sig = mepc; MIE = MPIE; MPIE = true; }
                    else if (ins != 0x10500073) goto default;
                    break;
                }
                if (f3 == 4) goto default;
                {
                    uint n = ins >> 20, dato = (f3 & 4) != 0 ? rs1 : a;
                    bool modifica = (f3 & 3) == 1 || rs1 != 0;
                    if (!LeerCsr(n, out v) || (modifica && n >> 10 == 3)) goto default;
                    if (modifica)
                    {
                        uint w = (f3 & 3) == 1 ? dato : (f3 & 3) == 2 ? v | dato : v & ~dato;
                        switch (n)
                        {
                            case 0x001: fflags = (int)(w & 31); break;
                            case 0x002: frm = (int)(w & 7); break;
                            case 0x003: fflags = (int)(w & 31); frm = (int)(w >> 5 & 7); break;
                            case 0x300: MIE = (w & 8) != 0; MPIE = (w & 0x80) != 0; break;
                            case 0x304: mie = (byte)(w >> 16); break;
                            case 0x305: mtvec = (w & 1) != 0 ? (w & ~0x7Fu) | 1 : w & ~3u; break;
                            case 0x340: mscratch = w; break;
                            case 0x341: mepc = w & ~3u; break;
                            case 0x342: mcause = w & 0x8000001F; break;
                            case 0x343: mtval = w; break;
                            case 0x7A1: para = (w & 0x44) == 0x44; break;
                            case 0x7A2: punto = w & ~3u; break;
                            case 0xB00: sigCiclo = (mcycle & 0xFFFFFFFF00000000) | w; break;
                            case 0xB80: sigCiclo = (uint)mcycle | (ulong)w << 32; break;
                            case 0xB02: minstret = (minstret & 0xFFFFFFFF00000000) | w; contar = false; break;
                            case 0xB82: minstret = (uint)minstret | (ulong)w << 32; contar = false; break;
                        }
                    }
                }
                break;
            case 0x43: case 0x47: case 0x4B: case 0x4F: case 0x53:
            {
                int r = Flotantes(ins, op, f3, f7, rs2, a, b, out v);
                if (r < 0) goto default;
                if (r > 0) return sigCiclo;
                break;
            }
            default:
                Trampa(false, 2, ins);
                return sigCiclo;
        }
        if (escribe && rd != 0) X[rd] = v;
        if (contar) minstret++;
        PC = sig; paso = 0; iReq = true; Instrucciones++;
        return sigCiclo;
    }

    // -1: no existe; 1: le faltan ciclos; 0: terminó
    int Flotantes(uint ins, uint op, uint f3, uint f7, uint rs2, uint a, uint b, out uint v)
    {
        v = 0;
        int rm = f3 == 7 ? frm : (int)f3, f = 0;
        const uint NEG = 0x80000000, UNO = 0x3F800000;
        if (op != 0x53)
        {
            if ((f7 & 3) != 0 || rm > 4) return -1;
            if (Sigue(2)) return 1;
            uint c = X[ins >> 27];
            v = Flotante.MulSumar(op >= 0x4B ? a ^ NEG : a, b, op == 0x47 || op == 0x4F ? c ^ NEG : c, rm, ref f);
        }
        else switch (f7)
        {
            case 0x00: case 0x04:
                if (rm > 4) return -1;
                if (Sigue(2)) return 1;
                v = Flotante.MulSumar(a, UNO, f7 == 4 ? b ^ NEG : b, rm, ref f); break;
            case 0x08:
                if (rm > 4) return -1;
                if (Sigue(2)) return 1;
                v = Flotante.Multiplicar(a, b, rm, ref f); break;
            case 0x0C:
                if (rm > 4) return -1;
                if (Sigue(6)) return 1;
                v = Flotante.Dividir(a, b, rm, ref f); break;
            case 0x2C:
                if (rm > 4 || rs2 != 0) return -1;
                if (Sigue(6)) return 1;
                v = Flotante.Raiz(a, rm, ref f); break;
            case 0x68:
                if (rm > 4 || rs2 > 1) return -1;
                if (Sigue(2)) return 1;
                v = Flotante.DeEntero(a, rs2 == 0, rm, ref f); break;
            case 0x60:
                if (rm > 4 || rs2 > 1) return -1;
                v = Flotante.AEntero(a, rs2 == 0, rm, ref f); break;
            case 0x10:
                if (f3 > 2) return -1;
                v = (f3 == 0 ? b & NEG : f3 == 1 ? ~b & NEG : (a ^ b) & NEG) | (a & ~NEG); break;
            case 0x14:
                if (f3 > 1) return -1;
                v = Flotante.Extremo(a, b, f3 == 1, ref f); break;
            case 0x50:
                if (f3 > 2) return -1;
                v = Flotante.Comparar(a, b, (int)f3, ref f); break;
            case 0x70:
                if (f3 != 1 || rs2 != 0) return -1;
                v = Flotante.Clase(a); break;
            default: return -1;
        }
        fflags |= f;
        return 0;
    }

    bool LeerCsr(uint n, out uint v)
    {
        v = 0;
        switch (n)
        {
            case 0x001: v = (uint)fflags; return true;
            case 0x002: v = (uint)frm; return true;
            case 0x003: v = (uint)(frm << 5 | fflags); return true;
            case 0x300: v = 0x1800u | (MPIE ? 0x80u : 0) | (MIE ? 8u : 0); return true;
            case 0x301: v = 0x40001100; return true;
            case 0x304: v = (uint)mie << 16; return true;
            case 0x305: v = mtvec; return true;
            case 0x340: v = mscratch; return true;
            case 0x341: v = mepc; return true;
            case 0x342: v = mcause; return true;
            case 0x343: v = mtval; return true;
            case 0x344: v = (uint)mip << 16; return true;
            case 0x7A0: return true;
            case 0x7A1: v = 0x20000000u | (para ? 0x44u : 0); return true;
            case 0x7A2: v = punto; return true;
            case 0xB00: v = (uint)mcycle; return true;
            case 0xB80: v = (uint)(mcycle >> 32); return true;
            case 0xB02: v = (uint)minstret; return true;
            case 0xB82: v = (uint)(minstret >> 32); return true;
            case 0x310: case 0x320: case 0xF11: case 0xF12: case 0xF13: case 0xF14: case 0xF15: return true;
        }
        return (n >= 0xB03 && n <= 0xB1F) || (n >= 0xB83 && n <= 0xB9F) || (n >= 0x323 && n <= 0x33F);
    }

    // ---------------------------------------------------------------- Bus de datos
    const int LISTO = 0, ESPERAR = 1, ERROR = 2;

    int Leer(uint dir, out uint w)
    {
        w = 0;
        switch (dir >> 28)
        {
            case 0: if (dir >= 0x8000) return ERROR; w = Rom[dir >> 2]; return LISTO;
            case 1: if (dir >= 0x10020000) return ERROR; w = Ram[dir >> 2 & 0x7FFF]; return LISTO;
            case 2:
                if ((dir & 0x0FFFE000) != 0) return ERROR;               // Los aparatos, en 8 KiB; la imagen no se lee
                switch ((dir & 0x0FFFFFFF) >> 2)                         // Las demás direcciones dan 0
                {
                    case 2: w = lineas; break;
                    case 3: w = (uint)azar.Next(1 << 16) << 16 | (uint)azar.Next(1 << 16); break;
                    case 4: w = leds; break;
                    case 5: w = display; break;
                    case 6: w = pone != saca ? 2u : 0; break;            // El bit 0 queda en 0: aquí la UART manda al instante
                    case 7: w = cola[saca & 15]; if (pone != saca) saca = (saca + 1) & 31; break;
                    case 9: w = (uint)(fila << 8 | columna); break;     // 8: la pantalla nunca está ocupada
                    case 10: w = 0x100u | (uint)Escala; break;           // La DDR3 siempre está lista
                    case 11: w = (uint)Pagina; break;
                    case 12: w = (uint)(Opaca ? 1 << 20 : 0) | (uint)(Tamano << 16 | Renglones << 8 | Columnas); break;
                    case 13: w = (uint)(Y0 << 16 | X0); break;
                    case 14: w = (uint)Modo; break;
                    case 15: w = salida; break;
                }
                if ((dir & 0x0FFFFFC0) == 0x40) w = Aparatos.Leer(dir >> 2 & 15, Ciclos);
                if ((dir & 0x0FFFFFFC) == 0x98) w = (uint)Productos.Leer(Ciclos);
                if ((dir & 0x0FFFFF80) == 0x1000) { GpuAlDia(); w = (uint)(64 - gpu.Count) << 8 | (gpu.Count > 0 ? 1u : 0); }
                return LISTO;
            case 3:
                if (dir >> 24 != 0x30 || elegido) return ERROR;
                if (dLleva < ESPERA_D + Math.Max(0, libre - Ciclos + dLleva)) return ESPERAR;
                w = Chip.Ocupada(Ciclos) ? 0xFFFFFFFF : Chip.Palabra(dir);
                return LISTO;
            case 4:
                if (dir >= 0x40000010) return ERROR;
                if ((dir & 8) != 0 && Ciclos < libre) return ESPERAR;
                switch (dir >> 2 & 3)
                {
                    case 0: w = periodo; break;
                    case 1: w = cuenta; break;
                    case 2: w = spiRecibido; break;
                    case 3: w = elegido ? 1u : 0; break;
                }
                return LISTO;
        }
        return ERROR;
    }

    int Escribir(uint dir, uint dato, int tam)
    {
        uint corrido = dato << (int)(8 * (dir & 3));
        switch (dir >> 28)
        {
            case 1:
            {
                if (dir >= 0x10020000) return ERROR;
                uint mascara = (tam == 0 ? 0xFFu : tam == 1 ? 0xFFFFu : 0xFFFFFFFF) << (int)(8 * (dir & 3));
                uint k = dir >> 2 & 0x7FFF;
                Ram[k] = (Ram[k] & ~mascara) | (corrido & mascara);
                return LISTO;
            }
            case 2:
                if ((dir & 0x0FFFE000) != 0 && (dir & 0x08000000) == 0) return ERROR;
                if ((dir & 0x0FFFFF80) == 0x1000 && tam == 2 && !Gpu(dir >> 2 & 31, dato)) return ESPERAR;
                if ((dir & 0x0FFFFFC0) == 0x40 && !Aparatos.Escribir(dir >> 2 & 15, corrido, (tam == 0 ? 0xFFu : tam == 1 ? 0xFFFFu : 0xFFFFFFFF) << (int)(8 * (dir & 3)), Ciclos)) return ESPERAR;
                if ((dir & 0x0FFFFFF0) == 0x90 && tam == 2) Productos.Escribir(dir >> 2 & 3, dato, Ciclos);
                switch ((dir & 0x0FFFFFFF) >> 2)                         // Las demás direcciones no guardan nada
                {
                    case 0: lock (Consola) Consola.Append((char)(dato & 0xFF)); ALaPantalla((byte)dato); break;
                    case 1: Termino = true; Resultado = dato; break;
                    case 2: lineas |= (byte)(dato & 0xFE); break;
                    case 4: if ((dir & 3) == 0) leds = dato & 0xF; break;              // Como en la placa: con el byte 0
                    case 5: if (tam == 2) { display = dato & 0x3FFFFFFF; escrito = true; } break;   // Y solo con sw
                    case 8: ALaPantalla((byte)dato); break;
                    case 9:
                        if (tam == 2) lock (Pantalla)
                        {
                            fila = (int)Math.Min(dato >> 8 & 0xFF, (uint)Renglones - 1); columna = (int)Math.Min(dato & 0xFF, (uint)Columnas - 1);
                            pendiente = false; PantallaCambios++;
                        }
                        break;
                    case 10: if ((dir & 3) == 0) { Escala = (int)(dato & 15); PantallaCambios++; } break;
                    case 11: if ((dir & 3) == 0) pedida = (int)(dato & 31); break;
                    case 12: if (tam == 2) lock (Pantalla) Formato(dato); break;
                    case 13: if (tam == 2) { X0 = (int)(dato & 0x7FF); Y0 = (int)(dato >> 16 & 0x7FF); PantallaCambios++; } break;
                    case 14: if (tam == 2) modoPedido = (int)(dato & 3); break;
                    case 15: if ((dir & 3) == 0) salida = dato & 3; break;                  // Con el byte 0, como en la placa
                }
                if ((dir & 0x0FFFFC00) == 0x400 && tam == 2) { Paleta[dir >> 2 & 255] = dato & 0xFFFFFF; PantallaCambios++; }
                if ((dir & 0x08000000) != 0)                                    // La ventana de la imagen: 128 MiB
                {
                    uint b = dir & 0x07FFFFFF;
                    byte[] img = Lienzo(b >> 22);
                    for (int k = 0; k < (1 << tam); k++) img[(b & 0x3FFFFF) + k] = (byte)(dato >> 8 * k);
                    PantallaCambios++;
                }
                return LISTO;
            case 4:
                if (dir >= 0x40000010 || tam != 2 || dir == 0x40000004) return ERROR;
                if ((dir & 8) != 0 && Ciclos < libre) return ESPERAR;
                switch (dir >> 2 & 3)
                {
                    case 0: periodo = dato; cuenta = 0; timerIrq = false; escribePeriodo = true; break;
                    case 2: spiRecibido = Chip.Byte((byte)dato, Ciclos + 17); libre = Ciclos + 17; break;
                    case 3:
                        elegido = (dato & 1) != 0;
                        Chip.Seleccionar(elegido, Ciclos + 1);
                        if (elegido) libre = Ciclos + 4;
                        break;
                }
                return LISTO;
        }
        return ERROR;
    }
}

// La memoria W25Q128: 16 MiB. Los tiempos son los típicos de su hoja de datos
class Flash
{
    public readonly byte[] Datos = new byte[1 << 24];
    public long Grabar = Maquina.FRECUENCIA / 2500, Borrar = Maquina.FRECUENCIA / 1000 * 45;       // 0.4 ms y 45 ms, en ciclos
    readonly byte[] pagina = new byte[256];
    readonly bool[] tocado = new bool[256];
    bool activa, permiso;
    long libre;
    int n;                                               // Bytes desde que se seleccionó
    byte orden, sale;
    uint dir;

    public Flash() { for (int k = 0; k < Datos.Length; k++) Datos[k] = 0xFF; }
    public bool Ocupada(long ahora) { return ahora < libre; }
    public uint Palabra(uint d) { return BitConverter.ToUInt32(Datos, (int)(d & 0xFFFFFC)); }

    public byte Byte(byte b, long fin)
    {
        if (!activa) return 0xFF;
        byte llega = sale;
        n++;
        if (n == 1) { orden = Ocupada(fin) && b != 0x05 ? (byte)0 : b; dir = 0; }
        else if (n <= 4) dir = dir << 8 | b;
        else if (orden == 0x02) { pagina[dir & 255] = b; tocado[dir & 255] = true; dir = (dir & 0xFFFF00) | ((dir + 1) & 255); }
        sale = 0xFF;
        if (orden == 0x05) sale = (byte)((permiso ? 2 : 0) | (Ocupada(fin) ? 1 : 0));
        if (orden == 0x9F) sale = n == 1 ? (byte)0xEF : n == 2 ? (byte)0x40 : (byte)0x18;
        if (orden == 0x03 && n >= 4) sale = Datos[dir++ & 0xFFFFFF];
        return llega;
    }

    public void Seleccionar(bool si, long ahora)
    {
        if (si && !activa) { n = 0; orden = 0; sale = 0xFF; Array.Clear(tocado, 0, 256); }
        if (!si && activa)
        {
            if (orden == 0x06) permiso = true;
            if (orden == 0x04) permiso = false;
            if (orden == 0x02 && permiso && n >= 5)
            {
                for (uint k = 0; k < 256; k++) if (tocado[k]) Datos[(dir & 0xFFFF00) | k] &= pagina[k];
                permiso = false; libre = ahora + Grabar;
            }
            if (orden == 0x20 && permiso && n == 4)
            {
                for (uint k = 0; k < 4096; k++) Datos[(dir & 0xFFF000) | k] = 0xFF;
                permiso = false; libre = ahora + Borrar;
            }
        }
        activa = si;
    }
}
