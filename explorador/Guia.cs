// Guia: el recorrido, parada por parada, y lo que se dice de cada cosa. Los números salen de los datos del chip.
using System;
using System.Collections.Generic;
using System.Linq;

class Parada { public string Grupo, Titulo, Texto; public Camara C; public int Foco = -1, Celda = -1, Resalta = -1; public double Separa; public bool PorSeccion; }

static class Guia
{
    static readonly Dictionary<string, string[]> PARTES = new Dictionary<string, string[]> {
        { "nucleo", new[] { "El núcleo", "Obedece al programa: lee una instrucción, la hace y sigue con la otra. Cada una tarda siempre lo mismo, sin importar los números: de ahí que se pueda saber de antemano cuánto tarda un programa.", "Sus memorias son las cajas grandes: abajo, en medio, el programa; a los lados, los datos." } },
        { "flotante", new[] { "El punto flotante", "La parte del núcleo que hace cuentas con decimales. Suma y multiplica en 2 ciclos, y divide o saca raíz en 6.", "El núcleo le entrega dos números y ella regresa uno. No guarda nada: por eso no lleva memorias." } },
        { "gpu", new[] { "La GPU", "La parte que dibuja: llena, copia y pinta triángulos con textura y luz, mientras el núcleo hace otra cosa.", "Es la parte con más compuertas de todo el chip. Sus memorias son para la textura, las luces y las órdenes que esperan turno." } },
        { "imagen", new[] { "La imagen", "La parte que le manda los puntos al monitor, uno por uno, de izquierda a derecha, y sin parar nunca: si se atrasa, la imagen se rompe.", "Por eso pide los renglones antes de necesitarlos y los guarda en sus memorias. Una más lleva la paleta: los 256 colores que se usan." } },
        { "terminal", new[] { "La terminal", "La parte que pone letras encima de la imagen. Lo que un programa escribe se ve en el monitor sin que tenga que dibujarlo.", "Su memoria guarda qué letra va en cada lugar. La forma de cada letra no se guarda: está hecha de compuertas." } },
        { "sdram", new[] { "La SDRAM", "La parte que habla con los dos chips de memoria de afuera. Ahí vive la imagen, porque aquí adentro no cabe.", "Reparte los turnos entre el monitor, la GPU y el núcleo. El monitor va primero: es el que no puede esperar." } },
        { "perifericos", new[] { "Los periféricos", "La parte que toca el mundo: 16 pines, PWM para luces y motores, el sonido, y el I2C para sensores.", "Su memoria es la cola del sonido: el programa la llena de vez en cuando y ella la va vaciando a su paso, para que no se corte." } },
        { "consola", new[] { "La consola", "La parte por donde entra y sale el texto, por el puerto serie o por el USB.", "También recibe los programas, de la computadora o de una memoria flash, y los pone en su lugar antes de soltar al núcleo." } },
        { "reloj", new[] { "El reloj", "El compás: una señal que sube y baja 55 millones de veces por segundo y llega a todos los registros del chip casi al mismo tiempo.", "Para que llegue pareja se reparte como las ramas de un árbol: cada amplificador alimenta a otros, y los últimos, a los registros que tienen cerca. En amarillo, todo ese árbol." } },
        { "patas", new[] { "Las patas", "Por donde el chip toca lo de afuera. De cada una sale un hilo de metal hacia la tarjeta.", "Detrás de cada cuadro van los transistores que empujan la señal hacia afuera, y los que protegen al chip de una descarga, como la de un dedo." } } };
    static readonly Dictionary<string, string[]> SECCIONES = new Dictionary<string, string[]> {
        { "pc", new[] { "El contador del programa", "Guarda en qué instrucción va. Cada ciclo avanza a la que sigue, o salta a otra si el programa lo pide." } },
        { "decodificador", new[] { "El decodificador", "Lee los 32 bits de la instrucción y decide: qué cuenta se hace, con qué registros y a dónde va el resultado." } },
        { "registros", new[] { "Los registros", "Los 31 números de 32 bits que el núcleo tiene a la mano. Toda cuenta sale de aquí y regresa aquí." } },
        { "sumadora", new[] { "La sumadora", "Suma, resta, compara, recorre bits y hace las operaciones lógicas." } },
        { "multiplicador", new[] { "El multiplicador", "Multiplica dos números de 32 bits de un golpe: suma 32 renglones al mismo tiempo." } },
        { "divisor", new[] { "El divisor", "Divide como a mano, restando y bajando la que sigue, varios bits en cada ciclo. Siempre seis ciclos, aunque la cuenta sea fácil." } },
        { "flotante", new[] { "El punto flotante", "Las cuentas con decimales." } },
        { "memoria", new[] { "El paso a la memoria", "Calcula la dirección, escoge con cuál memoria o aparato se habla y acomoda los bytes." } },
        { "control", new[] { "El control", "Lleva las interrupciones y las trampas: lo que interrumpe al programa, y a dónde se va." } },
        { "otras", new[] { "Lo demás del núcleo", "Lo que une a unas secciones con otras: escoge cuál resultado es el que se guarda." } } };

    public static string NombreParte(int p) { return p == 255 ? "Relleno y corriente" : PARTES[Datos.Partes[p]][0]; }
    public static string NombreSeccion(int s) { return SECCIONES[Datos.Secciones[s]][0]; }
    public static string TextoParte(int p) { string[] t = PARTES[Datos.Partes[p]]; return t[1] + "\n\n" + t[2] + "\n\n" + Cuantas(delegate(int c) { return Datos.CeldaParte[c] == p; }); }
    public static string TextoSeccion(int s) { return SECCIONES[Datos.Secciones[s]][1] + "\n\n" + Cuantas(delegate(int c) { return Datos.CeldaSeccion[c] == s; }); }
    static string N(double v) { return v.ToString("N0"); }
    static string Cuantas(Func<int, bool> es)
    {
        int n = 0, m = 0, p = 0; for (int c = 0; c < Datos.Celdas; c++) if (es(c)) { string t = Datos.Tipos[Datos.CeldaTipo[c]].Nombre; if (t.StartsWith("RM_")) m++; else if (t.Contains("IOPad")) p++; else if (EsCompuerta(t)) n++; }
        var l = new List<string>(); if (n > 0) l.Add(N(n) + " compuertas"); if (m > 0) l.Add(m == 1 ? "una memoria" : m + " memorias"); if (p > 0) l.Add(p + " patas"); return l.Count == 0 ? "" : "Son " + string.Join(" y ", l) + ".";
    }
    public static bool EsAdorno(string t) { return t.Contains("fill") || t.Contains("decap") || t.Contains("Filler") || t == "sealring"; }
    public static bool EsCompuerta(string t) { return !EsAdorno(t) && !t.StartsWith("RM_") && !t.Contains("IOPad") && !t.Contains("Corner") && !t.StartsWith("bondpad"); }

    // Dónde queda un montón de celdas y qué tan lejos hay que ponerse para verlo: sin contar las pocas que andan regadas
    public static Camara Encuadre(Func<int, bool> es, double giro, double alza)
    {
        var x = new List<int>(); var y = new List<int>(); for (int c = 0; c < Datos.Celdas; c++) if (es(c) && EsCompuerta(Datos.Tipos[Datos.CeldaTipo[c]].Nombre)) { int[] b = Escena.CajaDe(c); x.Add(b[0]); x.Add(b[2]); y.Add(b[1]); y.Add(b[3]); }
        if (x.Count == 0) return Todo; x.Sort(); y.Sort(); int k = x.Count / 40, n = x.Count - 1 - k; double w = x[n] - x[k], h = y[n] - y[k];
        return new Camara((x[k] + x[n]) / 2.0, (y[k] + y[n]) / 2.0, 0, Math.Max(3000, Math.Max(h * 1.75, w * 1.15)), giro, alza);
    }
    public static Camara Nucleo { get { int m = Array.IndexOf(Datos.Secciones, "memoria"); return Encuadre(delegate(int c) { return Datos.CeldaSeccion[c] < Datos.Secciones.Length - 1 && Datos.CeldaSeccion[c] != m; }, 0, Math.PI / 2); } }   // Sin lo que va hasta las memorias, que queda lejos
    public static Camara Todo { get { return new Camara(Datos.Ancho / 2.0, Datos.Alto / 2.0, 0, 6.2e6, 0, Math.PI / 2); } }
    public static Camara A(double x, double y, double lejos, double giro, double alza) { return new Camara(x, y, 0, lejos * 1000, giro * Math.PI / 180, alza * Math.PI / 180); }
    static Camara ACelda(int c, double lejos, double giro, double alza) { int[] b = Escena.CajaDe(c); return A((b[0] + b[2]) / 2.0, (b[1] + b[3]) / 2.0, lejos, giro, alza); }
    static int Celda(string tipo, string seccion)            // La que queda más cerca del centro de su sección
    {
        int s = Array.IndexOf(Datos.Secciones, seccion), r = -1; Camara m = Encuadre(delegate(int c) { return Datos.CeldaSeccion[c] == s; }, 0, 1); double d = 1e18;
        for (int c = 0; c < Datos.Celdas; c++) if (Datos.CeldaSeccion[c] == s && Datos.Tipos[Datos.CeldaTipo[c]].Nombre == tipo) { double e = Math.Abs(Datos.CeldaX[c] - m.X) + Math.Abs(Datos.CeldaY[c] - m.Y); if (e < d) { d = e; r = c; } }
        return r;
    }
    static int Memoria(string fin) { for (int c = 0; c < Datos.Celdas; c++) if (Datos.NombreCelda[c].EndsWith(fin)) return c; return 0; }

    static int[] transistores;
    public static int Transistores(int c)
    {
        if (transistores == null)
        {
            var u = Array.ConvertAll(Datos.T("unidades"), delegate(string l) { return int.Parse(l.Substring(l.LastIndexOf('|') + 1)); }); int[] mc = Datos.N("m_celda"), mu = Datos.N("m_uni"); var v = new int[Datos.Celdas];
            for (int i = 0; i < v.Length; i++) { int k = Datos.Tipos[Datos.CeldaTipo[i]].Unidad; if (k >= 0) v[i] = u[k]; } for (int i = 0; i < mc.Length; i++) v[mc[i]] += u[mu[i]]; transistores = v;
        }
        return transistores[c];
    }

    // Qué hace cada tipo de celda
    public static string Que(string t)
    {
        if (t.StartsWith("RM_"))
        {
            string[] q = t.Split('_')[3].Split('x'); int p = int.Parse(q[0]), b = int.Parse(q[1]);
            return "Memoria de " + N(p) + " renglones de " + b + " bits: " + N(p * (double)b / 8 / 1024 >= 1 ? p * (double)b / 8 / 1024 : p * (double)b / 8) + (p * (double)b / 8 >= 1024 ? " KiB. " : " bytes. ") + (t.Contains("_2P_") ? "Tiene dos puertas: se puede leer y escribir al mismo tiempo." : "Tiene una puerta: en cada golpe del reloj lee o escribe un renglón.") + " Cada bit son seis transistores (ocho si tiene dos puertas), y se olvida al apagar.";
        }
        t = t.Replace("sg13g2_", "");
        if (t.StartsWith("fill")) return "Relleno: tapa el hueco entre dos compuertas para que los rieles no se corten.";
        if (t.StartsWith("decap")) return "Relleno que guarda carga: suelta un poco de corriente cuando las de junto cambian todas a la vez.";
        if (t.StartsWith("dfrbpq")) return "Registro de un bit: en cada subida del reloj guarda lo que hay en su entrada D y lo sostiene hasta la siguiente. Es la memoria de la que están hechos los registros del núcleo.";
        if (t.StartsWith("dlhq")) return "Cerrojo de un bit: mientras GATE vale 1 deja pasar; cuando baja a 0, se queda con lo último.";
        if (t.StartsWith("dlygate")) return "Retraso: repite su entrada, pero más tarde. Se pone donde una señal llegaría demasiado pronto.";
        if (t.StartsWith("buf")) return "Amplificador: repite su entrada con más fuerza, para que llegue lejos o a muchas compuertas.";
        if (t.StartsWith("inv")) return "NO: voltea el bit. Es la compuerta más chica: dos transistores.";
        if (t.StartsWith("mux4")) return "Selector: deja pasar una de cuatro entradas, la que digan S0 y S1.";
        if (t.StartsWith("mux")) return "Selector: deja pasar una de dos entradas, la que diga S.";
        if (t.StartsWith("xnor")) return "Iguales: da 1 si sus dos entradas son iguales. Con ella se compara y se suma.";
        if (t.StartsWith("xor")) return "Distintas: da 1 si sus dos entradas son distintas. Es la suma de dos bits, sin lo que se lleva.";
        if (t.StartsWith("nand")) return "NO-Y: da 0 nada más si todas sus entradas son 1" + Volteada(t) + ". Con puras de éstas se puede hacer cualquier circuito.";
        if (t.StartsWith("nor")) return "NO-O: da 1 nada más si todas sus entradas son 0" + Volteada(t) + ".";
        if (t.StartsWith("and")) return "Y: da 1 si todas sus entradas son 1.";
        if (t.StartsWith("or")) return "O: da 1 si alguna de sus entradas es 1.";
        if (t.StartsWith("a2") || t.StartsWith("o2")) return "Dos compuertas en una: junta un Y con un O en el espacio de una sola, y tarda menos que las dos por separado.";
        if (t.StartsWith("tiehi")) return "Un 1 fijo.";
        if (t.StartsWith("tielo")) return "Un 0 fijo.";
        if (t.StartsWith("antenna")) return "Diodo de protección: mientras se fabrica el chip, un cable largo junta carga y podría dañar un transistor. Por aquí se va.";
        if (t.StartsWith("IOPadIn_") || t == "IOPadIn") return "Pata de entrada: baja la señal de 3.3 V de afuera al 1.2 V de adentro.";
        if (t.StartsWith("IOPadInOut")) return "Pata de entrada y salida: el chip escoge, en cada momento, si habla o si escucha.";
        if (t.StartsWith("IOPadOut")) return "Pata de salida: sube la señal de 1.2 V a 3.3 V y la empuja hacia afuera.";
        if (t.StartsWith("IOPadIOV")) return "Pata de corriente para las otras patas: 3.3 V o tierra.";
        if (t.StartsWith("IOPadV")) return "Pata de corriente para lo de adentro: 1.2 V o tierra.";
        if (t.StartsWith("bondpad")) return "El cuadro de metal donde se suelda el hilo que va a la tarjeta. Mide 70 micras, como un cabello.";
        if (t == "sealring") return "El sello: una pared de metal alrededor del chip que no deja entrar humedad ni grietas cuando se corta la oblea.";
        return "Cierra el anillo de corriente entre las patas.";
    }
    static string Volteada(string t) { return t.Contains("b_") ? ", con una de ellas volteada antes" : ""; }

    static double Metros(string capa)                    // Sin las dos puntas, que pasan media anchura de donde acaba el cable
    { int k = Array.IndexOf(Datos.Capas, capa); byte[] c = Datos.B("w_capa"); int[] x = Datos.N("w_dx"), y = Datos.N("w_dy"); double s = 0; for (int i = 0; i < c.Length; i++) if (c[i] == k) s += Math.Abs(x[i]) + Math.Abs(y[i]) - 200; return s / 1e9; }
    static string M(string capa) { return Metros(capa).ToString("0.00") + " metros"; }

    public static List<Parada> Recorrido()
    {
        var l = new List<Parada>(); Action<string, string, string, Camara, int> pon = delegate(string g, string t, string x, Camara c, int f) { l.Add(new Parada { Grupo = g, Titulo = t, Texto = x, C = c, Foco = f }); };
        double mm = 0; int n = 0, mem = 0, patas = 0; for (int c = 0; c < Datos.Celdas; c++) { string t = Datos.Tipos[Datos.CeldaTipo[c]].Nombre; if (!t.Contains("decap")) mm += Transistores(c); if (EsCompuerta(t)) n++; if (t.StartsWith("RM_")) mem++; if (t.Contains("IOPad")) patas++; }
        double p90 = 90;
        pon("El chip", "MISIRI, un chip", "Mide " + (Datos.Ancho / 1e6).ToString("0.00") + " por " + (Datos.Alto / 1e6).ToString("0.00") + " milímetros: cabe en la uña del meñique. Aquí está completo, a escala, con cada compuerta, cada cable y cada transistor en su lugar: es el mismo plano que iría a la fábrica.\n\nLleva " + N(n) + " compuertas, " + mem + " memorias y " + (mm / 1e6).ToString("0.0") + " millones de transistores, en tecnología de 130 nanómetros.\n\nTodo lo que ves se puede mover: arrastra, acércate con la rueda, haz clic en lo que sea para saber qué es.", A(Datos.Ancho * 0.5, Datos.Alto * 0.47, 5700, -24, 40), -1);
        l.Add(new Parada { Grupo = "El chip", Titulo = "Sus pisos", Texto = "Un chip es un edificio. Abajo, en el silicio, van los transistores; encima, siete pisos de metal, y entre piso y piso, los postes que los unen: las vías.\n\nLos cinco primeros pisos llevan señales de una compuerta a otra. Los dos de arriba, mucho más gruesos, traen la corriente.\n\nAquí van separados para verlos. En el chip de verdad todo esto mide 14 micras de alto: la quinta parte de un cabello.", C = A(Datos.Ancho * 0.5, Datos.Alto * 0.5, 7400, -28, 26), Separa = 260000 });
        foreach (string q in new[] { "nucleo", "flotante", "gpu", "imagen", "terminal", "sdram", "perifericos", "consola", "reloj", "patas" }) { int p = Array.IndexOf(Datos.Partes, q); l.Add(new Parada { Grupo = "Sus partes", Titulo = PARTES[q][0], Texto = TextoParte(p), C = q == "patas" || q == "reloj" ? Todo : Encuadre(delegate(int c) { return Datos.CeldaParte[c] == p; }, 0, Math.PI / 2), Foco = q == "patas" ? -1 : Escena.BLOQUE, Resalta = q == "patas" ? -1 : p }); }
        
        l.Add(new Parada { Grupo = "Adentro del núcleo", Titulo = "Sus secciones", Texto = "El mismo núcleo, ahora con un color por lo que hace cada compuerta. Nadie las acomodó a mano: un programa busca, durante horas, el lugar de cada una para que los cables salgan cortos. Por eso las secciones se ven como manchas, no como cuartos.\n\nEn la pestaña Una cuenta se ve cómo se van encendiendo, una tras otra, al sumar o al multiplicar.", C = Nucleo, Foco = Escena.BLOQUE, PorSeccion = true });
        for (int s = 0; s < Datos.Secciones.Length - 1; s++) { int s2 = s; if (Datos.Secciones[s] == "flotante") continue; l.Add(new Parada { Grupo = "Adentro del núcleo", Titulo = NombreSeccion(s), Texto = TextoSeccion(s), C = Encuadre(delegate(int c) { return Datos.CeldaSeccion[c] == s2; }, 0, Math.PI / 2), Foco = Escena.BLOQUE, PorSeccion = true, Resalta = s }); }
        int nand = Celda("sg13g2_nand2_1", "sumadora"), ff = Celda("sg13g2_dfrbpq_1", "registros"), inv = Celda("sg13g2_inv_1", "sumadora"), prog = Memoria("u_programa"); Camara su = ACelda(nand, 90, -20, 48);
        pon("De la compuerta al transistor", "Las compuertas", "Van en filas de 3.78 micras de alto, sin huecos: donde no hay compuerta va un relleno que guarda carga. A lo ancho de un cabello caben 18 filas.\n\nCada color, ahora, es un material: verde y café, el silicio por donde pasa la corriente; rojo, lo que la abre o la cierra; amarillo, los contactos que suben al metal.", ACelda(nand, 60, 0, p90), Escena.CONT);
        l.Add(new Parada { Grupo = "De la compuerta al transistor", Titulo = "Una compuerta", Texto = "Ésta es una NO-Y, de la sumadora: da 0 nada más si sus dos entradas son 1. Son cuatro transistores.\n\nCon puras de éstas se puede hacer cualquier circuito; aquí se usan " + (Datos.Tipos.Count(delegate(Tipo t) { return EsCompuerta(t.Nombre); })) + " tipos distintos porque así cabe más en menos espacio.\n\nEl metal azul es su propio cableado: junta sus transistores y le trae la corriente por los dos rieles, arriba y abajo.", C = ACelda(nand, 8.5, -18, 52), Foco = Escena.M1, Celda = nand });
        pon("De la compuerta al transistor", "Un transistor", "Está donde lo rojo cruza lo verde. Lo rojo es la llave: según su voltaje deja pasar corriente por lo verde, o no. Eso es todo lo que hace, y con eso se hace lo demás.\n\nEsta es una compuerta NO, la más sencilla: dos transistores con la misma llave. Cuando uno abre, el otro cierra.\n\nLo rojo mide 130 nanómetros de ancho; de ahí el nombre de la tecnología. Caben 500 en el grueso de un cabello.", ACelda(inv, 4.6, -24, 50), Escena.CONT);
        l.Add(new Parada { Grupo = "De la compuerta al transistor", Titulo = "Un bit que se guarda", Texto = "Un registro de un bit. En cada subida del reloj guarda lo que hay en su entrada y lo sostiene hasta la siguiente, aunque la entrada cambie.\n\nLleva " + Transistores(ff) + " transistores y es de las celdas más anchas. El núcleo tiene 31 registros de 32 bits: 992 como éste, y en todo el chip hay " + N(Datos.CeldaTipo.Count(delegate(int t) { return Datos.Tipos[t].Clase == "ff"; })) + ".", C = ACelda(ff, 17, 0, 62), Foco = Escena.M1, Celda = ff });
        Camara cp = ACelda(prog, 1500, 0, p90); pon("Las memorias", "La memoria del programa", "8,192 renglones de 32 bits: 262,144 bits, todos iguales y sin aire en medio. Aquí queda guardado el programa que se le manda al chip.\n\nLas memorias son " + mem + " y ocupan 4 de cada 10 partes del chip. No se dibujan compuerta por compuerta: las da la fábrica, ya hechas y probadas, y por eso van tan apretadas.", cp, Escena.BLOQUE);
        Camara cb = ACelda(prog, 5.2, -20, 58); cb.X -= 300000; cb.Y -= 60000; pon("Las memorias", "Un bit de memoria", "Un bit son seis transistores. Cuatro se sostienen entre sí y recuerdan un 0 o un 1. Los otros dos son la puerta para leerlo o cambiarlo.\n\nEs mucho más chico que el registro de hace rato, pero no se puede leer solo: hay que pedir el renglón completo y esperar.\n\nSin corriente se olvida: por eso el programa se carga cada vez que se enciende.", cb, Escena.CONT);
        string[] nom = { "m1", "m2", "m3", "m4", "m5" }; int[] cap = { Escena.M1, Escena.M2, Escena.M3, Escena.M4, Escena.M5 }; double[] le = { 16, 34, 60, 120, 230 };
        string[] tx = {
            "El primer piso de cable, y el más pegado a los transistores. Casi todo es de las compuertas: les une por dentro sus transistores.\n\nLas barras que cruzan de lado a lado son los rieles, cada 3.78 micras: uno de 1.2 volts y uno de tierra. De ahí toma corriente cada fila.\n\nEstá a 0.93 micras de altura y mide 0.40 de grueso.",
            "El primer piso que une una compuerta con otra: {0} de cable, de arriba a abajo. Con el piso que sigue hace una cuadrícula: uno sube y baja, el otro cruza.\n\nCada línea es una señal, un bit que va de la compuerta que lo calcula a las que lo usan. Mide 0.20 micras de ancho y va en su carril, a 0.48 del vecino.\n\nHaz clic en una para ver completa la señal a la que pertenece.",
            "{0} de cable, de lado a lado: es de los pisos que más llevan.\n\nUna señal no va en diagonal: camina por este piso, baja al 2, avanza y vuelve a subir. Donde acaba una línea cambia de piso.\n\nUn programa escoge el camino de las " + N(Datos.Redes) + " señales sin que dos se toquen. Una sola mal puesta y el chip no sirve.",
            "{0} de cable, de arriba a abajo. Son menos cables y van lejos: de una parte del chip a otra.\n\nUn cable largo tarda más en cambiar de 0 a 1. Al que tarda demasiado se le ponen amplificadores en el camino.",
            "{0} de cable, de lado a lado. Es el último piso de cable delgado y lleva los viajes más largos.\n\nLas barras anchas traen la corriente a las memorias desde los metales de arriba. Encima ya solo hay corriente y patas." };
        for (int i = 0; i < 5; i++) { Camara c = i == 0 ? ACelda(nand, le[0], -14, 56) : su; c.Lejos = le[i] * 1000; if (i > 2) c.Alza = 58 * Math.PI / 180; pon("Los pisos de metal", "Metal " + (i + 1), string.Format(tx[i], M(nom[i])), c, cap[i]); }
        pon("Los pisos de metal", "La corriente", "Los dos metales de arriba son de cuatro a seis veces más gruesos que los de las señales, y hasta treinta veces más anchos. Hacen una cuadrícula sobre todo el chip: unas barras son de 1.2 volts y otras de tierra.\n\nLa corriente entra por las patas, corre por aquí y baja de piso en piso, por las vías, hasta cada transistor. Entre más gruesas las barras, menos voltaje se pierde en el camino.", A(Datos.Ancho * 0.52, Datos.Alto * 0.42, 420, -26, 40), Escena.TM2);
        int pata = Memoria("p_clk"); pon("La orilla", "Una pata", "Por ésta entra el reloj. El cuadro liso mide 70 micras, lo que un cabello, y ahí se suelda el hilo que va a la tarjeta.\n\nLas patas son " + patas + ". Por ellas llegan la memoria de afuera, el monitor, el USB, los pines y la corriente.", ACelda(pata, 520, 0, 62), -1);
        l.Add(new Parada { Grupo = "Listo", Titulo = "Ahora escoge tú", Texto = "Este plano cumple las reglas de la fábrica, es igual al circuito del que salió y, simulado con sus propias compuertas, ya corre programas. Falta fabricarlo. Las compuertas, las memorias y las patas son piezas de IHP, un instituto alemán que publica su proceso (© IHP PDK Authors, licencia Apache 2.0).\n\nSigue por donde quieras: en Capas prendes y separas los pisos o vas a una parte; en Una cuenta escribes dos números y ves cómo los suma, los multiplica o los divide, compuerta por compuerta; arriba puedes buscar cualquier compuerta o cable por su nombre.", C = Todo });
        return l;
    }
}
