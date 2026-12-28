`timescale 1ns / 1ps
`include "w25q.svh"
// -----------------------------------------------------------------------------
// tb_memoria: memory_controller con los dos buses trabajando a la vez, al azar, y con la flash
// conectada por spi_flash.
//
// En casi todos los ciclos se pide una instrucción y además se lee o se escribe un dato,
// muchas veces en la orilla de una región o donde se acaba de escribir. Las memorias son
// chicas para que eso pase seguido. Un modelo con arreglos dice qué se debe leer y en qué
// ciclo exacto debe contestar cada memoria. Una instrucción de la flash pasa por la última palabra de
// imem: ahí queda.
// -----------------------------------------------------------------------------
module tb_memoria;
    localparam CICLOS = 400000, IMEM = 64, DMEM = 32, FLASH = 4096;    // Las dos primeras, en palabras
    localparam ESPERA_D = 133, ESPERA_I = 135;          // Ciclos que tarda de más lo que está en la flash

    reg         clk = 0, rst_n = 0;
    reg  [31:2] i_addr = 0, d_addr = 0;
    reg         i_req = 1, d_req = 0, x_ready = 0;
    reg  [31:0] d_wdata = 0;
    reg  [3:0]  d_we = 0;
    wire [31:0] i_rdata, d_rdata, x_wdata, flash_rdata;
    wire        i_err, d_err, i_ready, d_ready, x_req, flash_req, flash_ready, flash_err;
    wire        timer_we, spi_byte_we, spi_select_we, spi_selected, spi_busy, sck, cs_n, mosi, miso;
    wire [27:2] x_addr;
    wire [23:2] flash_addr;
    wire [3:0]  x_we;
    wire [7:0]  spi_byte;
    always #10 clk = ~clk;

    reg  [31:0] aparato = 0, periodo = 0, cuenta = 0;    // Lo que contestan el bus externo y el temporizador
    wire [31:0] x_rdata = (x_req && x_ready && x_we == 0) ? aparato : 'x;

    memory_controller #(.IMEM_WORDS(IMEM), .DMEM_WORDS(DMEM)) dut (
        .clk(clk), .rst_n(rst_n), .carga_we(1'b0), .carga_indice('0), .carga_dato(32'd0),
        .i_addr(i_addr), .i_req(i_req), .i_rdata(i_rdata), .i_err(i_err), .i_ready(i_ready),
        .d_addr(d_addr), .d_wdata(d_wdata), .d_we(d_we), .d_req(d_req), .d_rdata(d_rdata), .d_err(d_err),
        .d_ready(d_ready),
        .x_addr(x_addr), .x_wdata(x_wdata), .x_we(x_we), .x_req(x_req), .x_rdata(x_rdata), .x_ready(x_ready),
        .flash_req(flash_req), .flash_addr(flash_addr), .flash_rdata(flash_rdata), .flash_ready(flash_ready),
        .flash_err(flash_err), .timer_we(timer_we), .timer_period(periodo), .timer_count(cuenta),
        .spi_byte_we(spi_byte_we), .spi_select_we(spi_select_we), .spi_byte(spi_byte),
        .spi_selected(spi_selected), .spi_busy(spi_busy)
    );
    spi_flash spi (
        .clk(clk), .rst_n(rst_n), .req(flash_req), .addr(flash_addr), .rdata(flash_rdata), .ready(flash_ready),
        .err(flash_err), .byte_we(spi_byte_we), .select_we(spi_select_we), .wdata(d_wdata[7:0]),
        .byte_in(spi_byte), .selected(spi_selected), .busy(spi_busy), .sck(sck), .cs_n(cs_n), .mosi(mosi), .miso(miso)
    );
    // Los bytes al azar llegan a formar un borrado completo. Aquí no tarda: nadie espera a que termine
    w25q #(.BYTES(FLASH), .GRABAR(0), .BORRAR(0)) chip (.sck(sck), .cs_n(cs_n), .mosi(mosi), .miso(miso));

    bit [31:0] rom [0:IMEM-1], ram [0:DMEM-1];
    bit [31:2] i_tomada = 0;                             // La última dirección de programa que se pidió
    int        i_lleva = 0, d_lleva = 0;                 // Ciclos que lleva cada petición
    bit        seleccion = 0;                            // Lo que el programa puso en el registro de selección
    int        libre = 0, ciclo = 0;                     // El SPI se desocupa en ese ciclo
    int        errores = 0, pruebas = 0;
    int        a_la_vez = 0, recien_escrita = 0, sin_memoria = 0, externos = 0, constantes = 0;
    int        de_flash_i = 0, de_flash_d = 0, abandonadas = 0, registros = 0, spi_espera = 0, con_chip = 0;
    bit [31:2] escrita = '1;                             // Lo que se escribió en el ciclo anterior

    task automatic igual(string que, logic [31:0] real_, bit [31:0] bien);
        pruebas++;
        if (real_ !== bien) begin
            errores++;
            if (errores <= 5) $display("%s = %08h, debe ser %08h (ciclo %0d, d_addr=%08h d_req=%b d_we=%b lleva %0d, i=%08h lleva %0d)",
                que, real_, bien, ciclo, {d_addr, 2'b00}, d_req, d_we, d_lleva, {i_tomada, 2'b00}, i_lleva);
        end
    endtask
    function automatic bit [31:0] en_chip(bit [31:2] dir);
        for (int j = 0; j < 4; j++) en_chip[8*j +: 8] = chip.mem[({dir, 2'b00} + j) % FLASH];
    endfunction

    // Direcciones dentro de una región, justo en sus orillas o lejos de todas
    function automatic bit [31:2] direccion(int region, int palabras);
        bit [31:2] base = region << 26;
        case ($urandom_range(0, 15))
            0: return base + palabras - 1;
            1: return base + palabras;
            2: return base - 1;
            3: return base + palabras + $urandom_range(0, palabras);
            4: return $urandom() >> 2;
            5: return base | (1 << $urandom_range(0, 25));
            default: return base + $urandom_range(0, palabras - 1);
        endcase
    endfunction

    bit d_fin = 1;                                       // La petición de datos anterior ya terminó
    bit i_mal = 0;                                       // Lo que se pidió está en la flash y el programa tiene el chip
    bit suelta = 0;                                      // En el ciclo anterior se abandonó una instrucción de la flash
    int i_tarda = 0, tras_soltar = 0;
    initial begin
        foreach (rom[k]) begin rom[k] = $urandom(); dut.u_imem.mem[k] = rom[k]; end
        foreach (ram[k]) begin ram[k] = $urandom(); dut.u_dmem.mem[k] = ram[k]; end
        foreach (chip.mem[k]) chip.mem[k] = $urandom();
        @(posedge clk) #1 rst_n = 1;
        @(posedge clk);

        repeat (CICLOS) begin
            bit leyendo, entera, en_imem, en_dmem, en_ext, en_flash, en_regs, i_imem, i_flash, i_lista, d_lista, cortar;
            #1; ciclo++;
            i_flash = (i_tomada >= 32'h0C00_0000 && i_tomada < 32'h0C40_0000);
            i_imem  = (i_tomada < IMEM);
            if (i_lleva == 0) begin                      // El chip tomado es un error; el SPI ocupado, más espera
                i_mal   = i_flash && seleccion;
                i_tarda = !i_flash ? 0 : seleccion ? 2 : ESPERA_I + (libre > ciclo + 1 ? libre - ciclo - 1 : 0);
            end
            i_lista = i_lleva >= i_tarda;
            // Como una interrupción: abandona lo que se esperaba, muchas veces justo cuando la flash va a contestar
            cortar  = $urandom_range(0, i_flash && !i_lista && i_lleva >= i_tarda - 2 ? 3 : 599) == 0;
            // Igual que el núcleo: sin instrucción no hay acceso a datos, y una petición no cambia hasta que termina
            if (d_fin || cortar || !i_lista) begin
                if (!d_fin && cortar) abandonadas++;
                d_lleva = 0;
                d_req  = i_lista && !cortar && $urandom_range(0, 4) != 0;
                d_we   = (d_req && $urandom_range(0, 1)) ? $urandom_range(1, 15) : 0;
                case (suelta && $urandom_range(0, 3) ? 11 : $urandom_range(0, 10))
                    11:      d_addr = $urandom_range(0, 2) ? direccion(3, 1 << 22) : 30'h1000_0002;
                    0, 1:    d_addr = direccion(0, IMEM);
                    2:       d_addr = $urandom_range(0, 2) ? direccion(2, 2048) : 30'h0A00_0000 + $urandom_range(0, (1 << 25) - 1);
                    3:       d_addr = $urandom_range(0, 9) == 0 ? direccion(3, 1 << 22) : direccion(5, 16);
                    4, 5, 6: d_addr = (escrita == '1) ? direccion(1, DMEM) : escrita;
                    7: begin
                        d_addr = $urandom_range(0, 9) ? 30'h1000_0000 + $urandom_range(0, 3) : direccion(4, 4);
                        if (d_we != 0 && $urandom_range(0, 3)) d_we = 15;
                    end
                    default: d_addr = direccion(1, DMEM);
                endcase
                d_wdata = $urandom();
                if (d_addr == 30'h1000_0003 && $urandom_range(0, 3)) d_wdata[0] = 0;   // Casi siempre sin seleccionar
            end
            aparato = $urandom(); periodo = $urandom(); cuenta = $urandom();
            x_ready = $urandom_range(0, 2) != 0;
            leyendo  = (d_we == 0); entera = (d_we == 15);
            en_imem  = (d_addr < IMEM);
            en_dmem  = (d_addr >= 32'h0400_0000 && d_addr < 32'h0400_0000 + DMEM);
            en_ext   = (d_addr >= 32'h0800_0000 && d_addr < 32'h0800_0800) || (!leyendo && d_addr >= 32'h0A00_0000 && d_addr < 32'h0C00_0000);
            en_flash = (d_addr >= 32'h0C00_0000 && d_addr < 32'h0C40_0000);
            en_regs  = (d_addr >= 32'h1000_0000 && d_addr < 32'h1000_0004);

            // Cuándo debe contestar cada quien
            d_lista = en_ext ? x_ready :
                      en_regs && d_addr[3] ? ciclo >= libre :
                      en_flash && leyendo  ? seleccion || d_lleva >= ESPERA_D + (libre > ciclo - d_lleva ? libre - ciclo + d_lleva : 0) : 1;
            i_req   = cortar || (i_lista && (!d_req || d_lista) && $urandom_range(0, 9) != 0);
            i_addr  = $urandom_range(0, 299) == 0 ? direccion(3, 1 << 22) : direccion(0, IMEM);

            @(negedge clk) #5;
            // Lado de instrucciones: la que se pidió en el flanco anterior
            igual("i_ready", i_ready, i_lista);
            if (i_lista) begin
                igual("i_err", i_err, (!i_imem && !i_flash) || i_mal);
                if (i_imem)  igual("i_rdata", i_rdata, rom[i_tomada]);
                if (i_flash && !i_mal) igual("i_rdata de flash", i_rdata, en_chip(i_tomada));
                if (i_flash && !i_mal && i_lleva == i_tarda) de_flash_i++;
            end
            // Lado de datos
            if (d_req) igual("d_ready", d_ready, d_lista);
            if (d_req && d_lista)
                igual("d_err", d_err, !(en_dmem || en_ext || (en_imem && leyendo) || (en_flash && leyendo && !seleccion) ||
                                        (en_regs && (leyendo || (entera && d_addr[3:2] != 1)))));
            if (d_req && d_lista && leyendo) begin
                if (en_imem)  begin igual("d_rdata de imem", d_rdata, rom[d_addr]); constantes++; end
                if (en_dmem)  igual("d_rdata de dmem", d_rdata, ram[d_addr - 32'h0400_0000]);
                if (en_ext)   igual("d_rdata externo", d_rdata, aparato);
                if (en_flash && !seleccion) begin igual("d_rdata de flash", d_rdata, en_chip(d_addr)); de_flash_d++; end
                if (en_flash && seleccion) con_chip++;
                if (en_regs && d_addr[3:2] != 2)
                    igual("registro", d_rdata, d_addr[3:2] == 0 ? periodo : d_addr[3:2] == 1 ? cuenta : seleccion);
            end
            if (d_req && en_regs) begin registros++; if (!d_lista) spi_espera++; end
            if (suelta && d_req && ((en_flash && leyendo) || d_addr == 30'h1000_0002)) tras_soltar++;
            igual("timer_we", timer_we, d_req && en_regs && entera && d_addr[3:2] == 0);
            igual("spi_select_we", spi_select_we, d_req && d_lista && en_regs && entera && d_addr[3:2] == 3);
            // Bus externo
            igual("x_req", x_req, d_req && en_ext);
            igual("x_we", x_we, en_ext ? d_we : 0);
            if (x_req) begin igual("x_addr", x_addr, d_addr[27:2]); igual("x_wdata", x_wdata, d_wdata); externos++; end

            if (d_req && d_err && d_ready) sin_memoria++;
            if (d_we != 0 && en_dmem && i_req) a_la_vez++;
            if (d_req && leyendo && en_dmem && d_addr == escrita) recien_escrita++;

            @(posedge clk);                              // Los dos lados, en el mismo flanco
            // Al abandonar una lectura que ya empezó y no había terminado, el SPI tarda un ciclo en soltarla
            suelta = i_flash && !i_mal && i_lleva > 0 && i_lleva < i_tarda - 1 && i_req && libre <= ciclo;
            if (suelta) libre = ciclo + 2;
            if (i_req) begin i_tomada = i_addr; i_lleva = 0; end else i_lleva++;
            if (i_flash && !i_mal && i_lleva == i_tarda) rom[IMEM-1] = en_chip(i_tomada);   // Lo de la flash pasa por imem
            d_fin = !d_req || d_lista; d_lleva++;
            escrita = '1;
            if (d_req && d_lista && en_regs && entera) begin
                if (d_addr[3:2] == 2) libre = ciclo + 17;                // Ocho bits, a dos ciclos por bit
                if (d_addr[3:2] == 3) begin seleccion = d_wdata[0]; if (seleccion) libre = ciclo + 4; end
            end
            if (en_dmem && d_we != 0) begin
                escrita = d_addr;
                for (int j = 0; j < 4; j++)
                    if (d_we[j]) ram[d_addr - 32'h0400_0000][8*j +: 8] = d_wdata[8*j +: 8];
            end
        end

        #1;                                              // La última escritura entra en este flanco
        $display("%0d comparaciones en %0d ciclos, %0d diferencias", pruebas, CICLOS, errores);
        $display("%0d flancos con escritura de un dato y carga de una instruccion a la vez", a_la_vez);
        $display("%0d lecturas de lo que se escribio en el ciclo anterior", recien_escrita);
        $display("%0d constantes leidas de imem, %0d ciclos de acceso externo, %0d direcciones sin memoria",
                 constantes, externos, sin_memoria);
        $display("De la flash: %0d instrucciones (%0d ciclos mas), %0d datos (%0d mas), %0d lecturas abandonadas, %0d con el chip tomado",
                 de_flash_i, ESPERA_I, de_flash_d, ESPERA_D, abandonadas, con_chip);
        $display("%0d accesos a registros, %0d ciclos esperando al SPI; %0d accesos a la flash justo al abandonar otra lectura", registros, spi_espera, tras_soltar);
        if (chip.faltas != 0) begin errores++; $display("La flash se queja: %s (%0d veces)", chip.falta, chip.faltas); end
        foreach (ram[k]) if (dut.u_dmem.mem[k] !== ram[k]) errores++;
        foreach (rom[k]) if (dut.u_imem.mem[k] !== rom[k]) errores++;
        if (errores == 0 && a_la_vez > 1000 && recien_escrita > 1000 && constantes > 1000 && externos > 1000 &&
            sin_memoria > 1000 && de_flash_i > 50 && de_flash_d > 50 && abandonadas > 10 && con_chip > 10 && spi_espera > 1000 && tras_soltar > 10)
             $display("RESULTADO: OK");
        else $display("RESULTADO: FALLA");
        $finish;
    end
endmodule
