// Perifericos: lo de perifericos.v en el simulador: los pines de J9, los dos temporizadores con PWM, la cola de sonido y
// el I2C, con una EEPROM 24LC04 y un sensor LM75 que marca 25.5 grados. Los avisos, la cola y el PWM caen en el mismo ciclo
// que en el circuito; lo que tarda un byte de I2C es aproximado, porque depende de lo que tarden en subir las líneas.
// Sin nada conectado, un pin suelto se lee en 1.
using System;
using System.Collections.Generic;
using System.IO;

class Perifericos
{
    public byte Avisos;                                  // Las líneas 2, 3 y 4 que esperan que el núcleo las atienda
    public long Proximo;                                 // El ciclo en que pasa lo siguiente: antes no hay nada que hacer
    public Action<uint> Suena;                           // Se le da cada muestra que toca
    const long NUNCA = long.MaxValue;
    const int PASO = Maquina.FRECUENCIA / 48000;

    // ---- Pines. Lo que sale se puede leer tres ciclos después de escribirlo: uno del registro y dos de la entrada
    uint salida, direccion, funcion, antes;
    long cambio;
    uint Sale(long c)
    {
        uint f = (t[0].Nivel(c - 3) ? 1u : 0) | (t[1].Nivel(c - 3) ? 2u : 0) | (hay > 0 || actual != 0 ? (uint)(c >> 2 & 1) * 12 : 0);
        return (salida & direccion | ~direccion) & ~funcion | f & funcion;
    }

    // ---- Un temporizador: desde qué ciclo cuenta 0, y el ancho de este periodo y el del siguiente
    class Reloj
    {
        public uint Preescala, Periodo, Compara;
        uint activa; long cambia, inicio;
        public long Vuelta { get { return (Preescala + 1L) * Periodo; } }
        public long Siguiente(long c) { return Periodo == 0 ? NUNCA : c < inicio ? inicio + Vuelta - 1 : inicio + ((c - inicio) / Vuelta + 1) * Vuelta - 1; }
        public uint Cuenta(long c) { return Periodo == 0 || c < inicio ? 0 : (uint)((c - inicio) % Vuelta / (Preescala + 1)); }
        public bool Nivel(long c) { return Periodo != 0 && c >= inicio && Cuenta(c) < (c >= cambia ? Compara : activa); }
        public void Escribir(uint cual, uint dato, long c)
        {
            dato &= 0xFFFF;
            if (cual == 2)
            {
                if (c >= cambia) activa = Compara;       // Lo que rige hasta la próxima vuelta
                Compara = dato;
                cambia = Periodo == 0 ? c : Siguiente(c) + 1;
            }
            else
            {
                if (cual == 0) Preescala = dato; else Periodo = dato;
                inicio = cambia = c + 1;
            }
        }
        public void Reiniciar() { Preescala = Periodo = Compara = activa = 0; cambia = inicio = 0; }
    }
    readonly Reloj[] t = { new Reloj(), new Reloj() };

    // ---- Sonido
    readonly uint[] cola = new uint[256];
    int pone, saca, hay;
    bool usada;
    uint actual;

    // ---- I2C, un byte a la vez
    readonly byte[] eeprom = new byte[512];
    uint modo, recibido;
    bool sinAck, leyendo;
    long ocupado, grabando;                              // Hasta qué ciclo
    int aparato, lugar, van;                             // 0, nadie; 0x50, la EEPROM; 0x48, el sensor. van: bytes que le han llegado
    readonly List<byte> pagina = new List<byte>();
    public Perifericos() { for (int k = 0; k < 512; k++) eeprom[k] = 0xFF; Reiniciar(); }

    public void Reiniciar()
    {
        Avisos = 0; salida = direccion = funcion = 0; antes = 0xFFFFFFFF; cambio = 0;
        t[0].Reiniciar(); t[1].Reiniciar();
        pone = saca = hay = 0; usada = false; actual = 0;
        modo = recibido = 0; sinAck = false; ocupado = grabando = 0; aparato = 0; pagina.Clear();
        Proximo = NUNCA;
    }

    static long Toca(long c) { return c - c % PASO + PASO - 1; }        // El sonido lleva su cuenta desde que arranca, se use o no
    void Buscar(long c) { Proximo = Math.Min(Math.Min(t[0].Siguiente(c), t[1].Siguiente(c)), usada ? Toca(c) : NUNCA); }

    // Al final del ciclo Proximo
    public void Pasar(long c)
    {
        for (int k = 0; k < 2; k++) if (t[k].Siguiente(c) == c) Avisos |= (byte)(4 << k);
        if (usada && Toca(c) == c)
        {
            if (hay <= 129) Avisos |= 16;
            if (hay > 0) { actual = cola[saca]; saca = saca + 1 & 255; hay--; }
            if (Suena != null) Suena(actual);
        }
        Buscar(c + 1);
    }

    public uint Leer(uint cual, long c)
    {
        switch (cual)
        {
            case 0: return salida;
            case 1: return direccion;
            case 2: return c < cambio + 3 ? antes : Sale(c);
            case 3: return funcion;
            case 12: return (uint)(256 - hay);
            case 14: return (c < ocupado ? 0x200u : 0) | (sinAck ? 0x100u : 0) | recibido;
            case 15: return modo;
        }
        if (cual < 4 || cual > 11) return 0;
        Reloj r = t[cual / 4 - 1];
        return cual % 4 == 0 ? r.Preescala : cual % 4 == 1 ? r.Periodo : cual % 4 == 2 ? r.Compara : r.Cuenta(c);
    }

    // mascara: los bytes que se escriben. false: la cola de sonido está llena y el núcleo espera
    public bool Escribir(uint cual, uint dato, uint mascara, long c)
    {
        if (cual < 2 || cual == 3)
        {
            antes = Leer(2, c); cambio = c;
            if (cual == 0) salida = salida & ~mascara | dato & mascara;
            else if (cual == 1) direccion = direccion & ~mascara | dato & mascara;
        }
        if (mascara != 0xFFFFFFFF) return true;          // Lo demás, solo con sw
        if (cual == 3) funcion = dato & 15;
        else if (cual >= 4 && cual < 12 && cual % 4 != 3)
        {
            t[cual / 4 - 1].Escribir(cual % 4, dato, c);
            if (cual % 4 != 2) Avisos &= (byte)~(4 << (int)(cual / 4 - 1));
            Buscar(c + 1);
        }
        else if (cual == 12)
        {
            if (hay == 256) return false;
            cola[pone] = dato; pone = pone + 1 & 255; hay++;
            if (!usada) { usada = true; Buscar(c + 1); }
        }
        else if (cual == 14) { if (c >= ocupado) Orden(dato, c); }
        else if (cual == 15) { modo = dato & 7; ocupado = 0; sinAck = false; }
        return true;
    }

    void Orden(uint d, long c)
    {
        bool lee = (d & 0x400) != 0, final = (d & 0x200) != 0, contesta = false;
        byte b = (byte)d;
        if ((d & 0x100) != 0)                            // Un inicio: el byte es la dirección
        {
            aparato = 0; van = 0; pagina.Clear();
            if ((modo & 3) == 0 && b >> 2 == 0x50 >> 1 && c >= grabando) { aparato = 0x50; lugar = lugar & 255 | (b & 2) << 7; }
            if ((modo & 3) == 1 && b >> 1 == 0x48) aparato = 0x48;
            leyendo = (b & 1) != 0;
            contesta = aparato != 0;
        }
        else if (lee)
        {
            recibido = aparato == 0 || !leyendo ? 0xFFu : aparato == 0x50 ? eeprom[lugar] : (lugar & 1) == 0 ? 25u : 128u;
            lugar = aparato == 0x50 ? lugar + 1 & 511 : lugar ^ 1;
            contesta = true;
        }
        else if (aparato != 0 && !leyendo)
        {
            if (van++ > 0) pagina.Add(b);
            else lugar = aparato == 0x50 ? lugar & 256 | b : 0;     // El sensor solo tiene aquí su registro 0
            contesta = true;
        }
        if (!lee) { sinAck = !contesta; recibido = b; if (sinAck) final = true; } else sinAck = false;
        if (final)
        {
            if (aparato == 0x50 && pagina.Count > 0)     // Graba al final, dando la vuelta en su página de 16
            {
                for (int k = 0; k < pagina.Count; k++) eeprom[lugar & ~15 | lugar + k & 15] = pagina[k];
                lugar = lugar & ~15 | lugar + pagina.Count & 15;
                grabando = c + Maquina.FRECUENCIA / 1000 * 3;          // 3 ms
                pagina.Clear();
            }
            aparato = 0;
        }
        int cuarto = (modo & 4) != 0 ? 40 : 150;
        ocupado = c + 20 + cuarto * (((d & 0x100) != 0 ? 42 : 36) + (final ? 6 : 0));
    }
}

// Lo de producto.v: 16 pesos de 2 bits por 16 valores de 8, cada uno que se escribe. La suma se ve dos ciclos después
class Producto
{
    readonly sbyte[] vector = new sbyte[256];
    int grupos = 16, pone, grupo, suma, antes;
    bool primero = true;
    long cuando = -2;
    public void Reiniciar() { grupos = 16; pone = grupo = suma = antes = 0; primero = true; cuando = -2; }
    public int Leer(long c) { return c < cuando + 2 ? antes : suma; }
    public void Escribir(uint cual, uint dato, long c)
    {
        if (cual == 0) { for (int i = 0; i < 4; i++) vector[4 * pone + i] = (sbyte)(dato >> 8 * i); pone = (pone + 1) & 63; }
        else if (cual == 1)
        {
            int s = 0;
            for (int i = 0; i < 16; i++) s += (2 * (int)(dato >> 2 * i & 3) - 3) * vector[16 * grupo + i];
            antes = suma; cuando = c;
            suma = primero ? s : suma + s;
            primero = ++grupo == grupos;
            if (primero) grupo = 0;
        }
        else if (cual == 3) { grupos = (int)(dato - 1 & 15) + 1; pone = grupo = 0; primero = true; }
    }
}
