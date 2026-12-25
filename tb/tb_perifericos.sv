`timescale 1ns / 1ps
`include "i2c.svh"
// -----------------------------------------------------------------------------
// tb_perifericos: los pines de propósito general, los dos temporizadores con PWM, la cola de sonido y
// el I2C, desde el bus, como los ve un programa.
// - Pines: salen por mitades o por byte, empiezan todos de entrada y lo que se lee pasa por dos registros.
// - PWM: contra una cuenta hecha aparte, ciclo por ciclo, con valores al azar; de 0 a 100 % sin picos, y un
//   ancho nuevo empieza con el periodo: ningún pulso sale a medias.
// - Sonido: una muestra cada 1,125 ciclos (48 kHz a 54 MHz), en orden y sin perder ninguna; con la cola
//   llena el núcleo espera; avisa a la mitad, y nunca si no se usa; y cada salida está en 1 la parte del tiempo que dice la muestra.
//   Hacia HDMI va cada una, una sola vez, y cambia se voltea justo cada 1,125 ciclos, también con el reset, que las deja en 0.
// - I2C: lee y escribe una EEPROM y un LM75 (i2c.svh, que revisa los tiempos) a 100 y a 400 kHz, espera al que
//   estira el reloj, dice si nadie contestó, y se recupera de un reset a media lectura.
// -----------------------------------------------------------------------------
module tb_perifericos;
    localparam DESFASE = 1125;                // Lo que dura el reset: así la cola y HDMI toman su muestra en el mismo ciclo
    reg         clk = 0, rst_n = 0, pedir = 0;
    reg  [3:0]  indice = 0, bytes = 0;
    reg  [31:0] dato = 0, afuera = 0;
    reg  [2:0]  ack = 0;
    wire [31:0] leido, pines, salen, son_salida;
    wire        espera;
    wire [2:0]  irq, baja_scl, baja_sda;
    wire [31:0] muestra;
    wire        cambia;
    tri1 [2:0]  scl, sda;
    int         malos = 0;
    always #9.2593 clk = ~clk;                // 54 MHz

    // Los pines como en la placa: lo que no sale lo pone `afuera`
    assign pines = son_salida & salen | ~son_salida & afuera;
    genvar g;
    generate for (g = 0; g < 3; g++) begin : linea
        assign scl[g] = baja_scl[g] ? 1'b0 : 1'bz;
        assign sda[g] = baja_sda[g] ? 1'b0 : 1'bz;
    end endgenerate

    perifericos dut (
        .clk(clk), .rst_n(rst_n), .pedir(pedir), .indice(indice), .bytes(bytes), .dato(dato), .leido(leido), .espera(espera),
        .irq(irq), .ack(ack), .pines(pines), .salen(salen), .son_salida(son_salida), .muestra(muestra), .cambia(cambia),
        .scl(scl), .sda(sda), .baja_scl(baja_scl), .baja_sda(baja_sda)
    );
    i2c_esclavo                             eeprom (.scl(scl[0]), .sda(sda[0]));
    i2c_esclavo #(.DIRECCION(7'h48), .PAGINA(0)) lm75 (.scl(scl[1]), .sda(sda[1]));

    localparam SALIDA = 0, DIRECCION = 1, ENTRADA = 2, FUNCION = 3, T1 = 4, T2 = 8, SONIDO = 12, I2C = 14, I2C_MODO = 15;
    localparam PREESCALA = 0, PERIODO = 1, COMPARA = 2, CUENTA = 3;
    localparam INICIO = 'h100, FINAL = 'h200, LEER = 'h400, ULTIMO = 'h800;

    task automatic revisar(bit bien, string que);
        if (!bien) begin malos++; if (malos < 20) $display("FALLA: %s (%0t)", que, $time); end
    endtask

    // Un sw, sh o sb: sostiene la petición mientras el aparato haga esperar
    task automatic escribir(int cual, bit [31:0] w, bit [3:0] we = 4'hF);
        pedir = 1; indice = cual; dato = w; bytes = we;
        #1;
        while (espera) begin @(negedge clk); #1; end
        @(negedge clk);
        pedir = 0; bytes = 0; dato = $urandom();
    endtask
    task automatic leer(int cual, output bit [31:0] w);
        pedir = 1; indice = cual; bytes = 0;
        #1 w = leido;
        revisar(!espera, "una lectura hizo esperar");
        @(negedge clk);
        pedir = 0;
    endtask
    task automatic igual(int cual, bit [31:0] w, string que);
        bit [31:0] v;
        leer(cual, v);
        revisar(v === w, $sformatf("%s: se leyó %h y no %h", que, v, w));
    endtask

    // ---- PWM: la cuenta aparte. Se le avisa de cada escritura con el mismo reloj
    int        pre[2], per[2], comp[2], activa[2], div_[2], cta[2];
    bit        irq_m[2], sal[2];               // La salida pasa por un registro
    bit        mira = 0;
    always @(posedge clk) begin
        for (int t = 0; t < 2; t++) begin
            automatic bit escribe = pedir && bytes == 4'hF && indice[3:2] == t + 1;
            automatic bit vuelta = per[t] != 0 && div_[t] == pre[t] && cta[t] == per[t] - 1;
            sal[t] = per[t] != 0 && cta[t] < activa[t];
            irq_m[t] = vuelta | irq_m[t] & ~ack[t];
            if (per[t] != 0) begin
                if (div_[t] == pre[t]) begin div_[t] = 0; cta[t] = vuelta ? 0 : cta[t] + 1; if (vuelta) activa[t] = comp[t]; end
                else div_[t]++;
            end
            if (escribe && indice[1:0] == COMPARA) comp[t] = dato[15:0];
            if (escribe && indice[1:0] < 2) begin
                if (indice[0]) per[t] = dato[15:0]; else pre[t] = dato[15:0];
                div_[t] = 0; cta[t] = 0; activa[t] = comp[t]; irq_m[t] = 0;
            end
            if (!rst_n) begin pre[t] = 0; per[t] = 0; comp[t] = 0; activa[t] = 0; div_[t] = 0; cta[t] = 0; irq_m[t] = 0; sal[t] = 0; end
        end
    end
    always @(negedge clk) if (mira) for (int t = 0; t < 2; t++) begin
        #2;
        revisar(irq[t] === irq_m[t], $sformatf("temporizador %0d: irq = %b", t + 1, irq[t]));
        revisar(salen[t] === sal[t], $sformatf("temporizador %0d: la salida es %b, en la cuenta %0d de %0d, con %0d", t + 1, salen[t], cta[t], per[t], activa[t]));
    end

    // ---- Sonido: lo que toca, en orden, y cuándo
    bit [31:0] mandadas[$];
    int        tocadas = 0, ciclo = 0, ultima = 0, unos[2];
    always @(posedge clk) begin
        ciclo++;
        unos[0] += salen[2]; unos[1] += salen[3];
        if (dut.u_sonido.sale) begin
            tocadas++;
            #1 revisar(mandadas.size() > 0 && dut.u_sonido.actual === mandadas[0], $sformatf("la muestra %0d es %h", tocadas, dut.u_sonido.actual));
            void'(mandadas.pop_front());
            ultima = ciclo;
        end
    end
    // Hacia HDMI: a_hdmi es la que tocó y él no ha visto
    bit        antes = 0, seguido = 0;
    int        quieta = 0;
    bit [31:0] a_hdmi[$];
    always @(posedge clk) begin
        automatic bit toca = dut.u_sonido.toca;
        #1 quieta++;
        if (cambia !== antes) begin
            revisar(quieta == 1125, $sformatf("cambia se volteó a los %0d ciclos", quieta));
            quieta = 0; antes = cambia;
            revisar(a_hdmi.size() > 0 || !seguido, "HDMI repitió una muestra");
            if (a_hdmi.size() > 0) begin revisar(muestra === a_hdmi[0], $sformatf("a HDMI llegó %h y no %h", muestra, a_hdmi[0])); void'(a_hdmi.pop_front()); end
            seguido = rst_n;
        end
        revisar(quieta < 1125, "cambia dejó de voltearse");
        if (!rst_n) begin a_hdmi.delete(); seguido = 0; end
        else if (toca) a_hdmi.push_back(dut.u_sonido.actual);
        revisar(a_hdmi.size() < 2, "HDMI se saltó una muestra");
    end
    task automatic tocar(bit [31:0] m); mandadas.push_back(m); escribir(SONIDO, m); endtask

    // ---- I2C: una orden, y lo que contesta: {ocupado, nadie contestó, byte}
    bit [31:0] r;
    task automatic orden(int w);
        int k = 0;
        escribir(I2C, w);
        do begin leer(I2C, r); k++; end while (r[9] && k < 200000);
        revisar(!r[9], "el I2C no terminó");
    endtask
    task automatic leer_i2c(bit [6:0] dir, bit [7:0] lugar, int n, output byte q[$]);
        q.delete();
        orden(INICIO | dir << 1);
        if (r[8]) return;
        orden(lugar);
        orden(INICIO | dir << 1 | 1);
        for (int k = 0; k < n; k++) begin orden(LEER | (k == n - 1 ? ULTIMO | FINAL : 0)); q.push_back(r[7:0]); end
    endtask

    initial begin
        automatic bit [31:0] v;
        automatic byte q[$];
        automatic int antes, cuantas;
        repeat (DESFASE) @(negedge clk);
        rst_n = 1;
        repeat (4) @(negedge clk);

        // ---- Pines
        revisar(son_salida === 0, "al empezar hay pines de salida");
        escribir(SALIDA, 32'h12345678);
        escribir(DIRECCION, 32'hFFFF0000);
        revisar(son_salida === 32'hFFFF0000 && salen === 32'h12345678, "los pines no salieron como se escribieron");
        escribir(SALIDA, 32'hABCDABCD, 4'b1100);     // sh al puerto B
        escribir(SALIDA, 32'hEEEEEEEE, 4'b0001);     // sb al byte 0 del A
        igual(SALIDA, 32'hABCD56EE, "escribir una mitad o un byte");
        igual(DIRECCION, 32'hFFFF0000, "la dirección");
        afuera = 32'h00009876;
        repeat (3) @(negedge clk);
        igual(ENTRADA, 32'hABCD9876, "lo que hay en los pines");
        escribir(DIRECCION, 0);
        escribir(FUNCION, 32'hF);
        revisar(son_salida === 32'hF, "un pin con función no es de salida");
        igual(FUNCION, 32'hF, "la función");

        // ---- PWM, primero a mano: 30 ciclos de periodo y 9 arriba
        mira = 1;
        escribir(T1 + PREESCALA, 2); escribir(T1 + COMPARA, 3); escribir(T1 + PERIODO, 10);
        igual(T1 + PERIODO, 10, "el periodo");
        antes = 0; cuantas = 0;
        repeat (300) begin @(negedge clk); #3 antes += salen[0]; if (irq[0]) begin cuantas++; ack[0] = 1; end else ack[0] = 0; end
        ack = 0;
        revisar(antes == 90 && cuantas == 10, $sformatf("en 10 periodos de 30 ciclos estuvo arriba %0d y avisó %0d veces", antes, cuantas));
        // Y con valores al azar en los dos, cambiando el ancho a medio camino
        for (int k = 0; k < 400; k++) begin
            automatic int t = $urandom_range(0, 1) ? T1 : T2;
            case ($urandom_range(0, 7))
                0: escribir(t + PREESCALA, $urandom_range(0, 3));
                1, 2: escribir(t + PERIODO, $urandom_range(0, 12));
                3: escribir(t + COMPARA, $urandom_range(0, 65535));
                default: escribir(t + COMPARA, $urandom_range(0, 14));
            endcase
            repeat ($urandom_range(0, 60)) begin @(negedge clk); ack[1:0] = $urandom_range(0, 9) == 0 ? $urandom_range(1, 3) : 0; end
            ack = 0;
        end
        escribir(T2 + PREESCALA, 0); escribir(T2 + PERIODO, 65535);
        repeat (65534) @(negedge clk);
        igual(T2 + CUENTA, 65534, "la cuenta más larga");
        igual(T2 + CUENTA, 0, "la vuelta de la más larga");
        escribir(T1 + PERIODO, 0); escribir(T2 + PERIODO, 0);
        repeat (50) @(negedge clk);
        revisar(irq[1:0] === 0 && salen[1:0] === 0, "detenidos siguen avisando o en 1");
        mira = 0;

        // ---- Sonido
        igual(SONIDO, 256, "la cola vacía");
        revisar(irq[2] === 0, "el sonido avisa sin que nadie lo haya usado");
        tocar($urandom());
        repeat (2300) @(negedge clk);
        revisar(irq[2] === 1 && tocadas == 1, "con la cola vacía no avisa");
        for (int k = 0; k < 256; k++) tocar($urandom());
        leer(SONIDO, v);
        revisar(v < 3, $sformatf("con la cola llena quedan %0d lugares", v));
        ack[2] = 1; @(negedge clk); ack[2] = 0; #1;
        revisar(irq[2] === 0, "ack no bajó el aviso del sonido");
        antes = ciclo;
        for (int k = 0; k < 40; k++) tocar($urandom());      // La cola llena marca el paso
        revisar(ciclo - antes > 37 * 1125 && ciclo - antes < 41 * 1125, $sformatf("40 muestras con la cola llena: %0d ciclos", ciclo - antes));
        revisar(irq[2] === 0, "avisó con la cola llena");
        antes = tocadas; cuantas = ultima;
        while (irq[2] !== 1 && tocadas < antes + 300) @(negedge clk);
        leer(SONIDO, v);
        revisar(v == 128, $sformatf("avisó con %0d lugares y no con 128", v));
        revisar(ultima - cuantas == (tocadas - antes) * 1125, $sformatf("%0d muestras en %0d ciclos", tocadas - antes, ultima - cuantas));
        while (mandadas.size() > 0) @(negedge clk);
        // La parte del tiempo que cada salida está en 1: cuatro ciclos por paso, sin redondeo que se acumule
        begin
            automatic bit [31:0] pruebas[] = '{32'h0000_0000, 32'h7FFF_8000, 32'h8000_7FFF, 32'h2345_DCBA, 32'hFFFF_0001};
            foreach (pruebas[k]) begin
                tocar(pruebas[k]);
                while (mandadas.size() > 0) @(negedge clk);
                repeat (8) @(negedge clk);
                unos[0] = 0; unos[1] = 0;
                repeat (40000) @(negedge clk);
                for (int c = 0; c < 2; c++) begin
                    automatic real debe = (real'($signed(pruebas[k][16 * c +: 16])) + 32768.0) / 65536.0 * 40000.0;
                    revisar(unos[c] > debe - 9 && unos[c] < debe + 9, $sformatf("la muestra %h, canal %0d: %0d ciclos de 40000 en 1, no %0.0f", pruebas[k][16 * c +: 16], c, unos[c], debe));
                end
            end
        end

        // ---- I2C: a 100 y a 400 kHz
        for (int rapido = 0; rapido < 2; rapido++) begin
            eeprom.rapido = rapido; lm75.rapido = rapido;
            escribir(I2C_MODO, rapido << 2);
            igual(I2C_MODO, rapido << 2, "el modo del I2C");
            orden(FINAL | LEER | ULTIMO);              // Nueve pulsos y un final: deja libre al que se quedó a medias
            for (int vez = 0; vez < 3; vez++) begin
                automatic bit [8:0] lugar = $urandom_range(0, 31) * 16;
                automatic byte nuevos[16];
                eeprom.estira = vez == 2;
                foreach (nuevos[k]) nuevos[k] = $urandom();
                orden(INICIO | 'hA0 | lugar[8] << 1);
                revisar(!r[8], "la EEPROM no contestó");
                orden(lugar[7:0]);
                foreach (nuevos[k]) orden((k == 15 ? FINAL : 0) | nuevos[k] & 'hFF);
                revisar(!r[8], "la EEPROM no contestó un dato");
                orden(INICIO | 'hA0);                         // Está grabando: no contesta, y el final sale solo
                revisar(r[8] && scl[0] === 1 && sda[0] === 1, "ocupada contestó, o las líneas no quedaron libres");
                wait (!eeprom.grabando); @(negedge clk);
                foreach (nuevos[k]) revisar(eeprom.mem[lugar + k] === nuevos[k], $sformatf("el byte %0d de la EEPROM es %h", k, eeprom.mem[lugar + k]));
                leer_i2c(7'h50 | lugar[8], lugar[7:0], 16, q);
                foreach (q[k]) revisar(q[k] === nuevos[k], $sformatf("el byte %0d se leyó %h", k, q[k]));
                revisar(q.size() == 16, "no contestó al leer");
            end
            eeprom.estira = 0;
            escribir(I2C_MODO, rapido << 2 | 1);
            leer_i2c(7'h48, 0, 2, q);
            revisar(q.size() == 2 && q[0] === lm75.mem[0] && q[1] === lm75.mem[1], "el LM75 no dio su registro 0");
            leer_i2c(7'h49, 0, 2, q);
            revisar(q.size() == 0 && r[8], "contestó alguien que no está");
        end
        // Un reset a media lectura deja a la EEPROM sosteniendo SDA; nueve pulsos la sueltan
        escribir(I2C_MODO, 0);
        eeprom.rapido = 0; eeprom.mem[5] = 0;
        orden(INICIO | 'hA0); orden(5); orden(INICIO | 'hA1);
        escribir(I2C, LEER);
        repeat (1000) @(negedge clk);
        rst_n = 0; repeat (3) @(negedge clk); rst_n = 1;
        repeat (100) @(negedge clk);
        revisar(sda[0] === 0, "la prueba no dejó a la EEPROM a medias");
        orden(FINAL | LEER | ULTIMO);
        eeprom.faltas = 0; eeprom.falta = "";                 // El reset sí corta un pulso a la mitad
        leer_i2c(7'h50, 5, 1, q);
        revisar(q.size() == 1 && q[0] === 0, "después del reset la EEPROM no contestó");
        revisar(eeprom.faltas + lm75.faltas == 0, $sformatf("I2C: %0d faltas; %s%s", eeprom.faltas + lm75.faltas, eeprom.falta, lm75.falta));

        // ---- El reset
        rst_n = 0; repeat (3000) @(negedge clk);
        revisar(muestra === 0, "con el reset no hay silencio");
        rst_n = 1; #1;
        revisar(son_salida === 0 && baja_scl === 0 && baja_sda === 0 && irq === 0, "el reset no soltó los pines");
        igual(SONIDO, 256, "el reset no vació la cola");
        for (int k = 0; k < 20; k++) tocar($urandom());      // Ahora HDMI toma la muestra a medio paso de la cola
        while (mandadas.size() > 0) @(negedge clk);
        repeat (2000) @(negedge clk);
        if (malos == 0) $display("RESULTADO: OK");
        else            $display("RESULTADO: FALLA (%0d)", malos);
        $finish;
    end
endmodule
