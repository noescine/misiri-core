`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// tb_memoria: memory_controller con los dos buses trabajando a la vez, al azar.
//
// En casi todos los ciclos se pide una instrucción y además se lee o se escribe un dato,
// muchas veces en la orilla de una región o donde se acaba de escribir. Las memorias son
// chicas para que eso pase seguido. Un modelo con arreglos dice qué se debe leer.
// -----------------------------------------------------------------------------
module tb_memoria;
    localparam CICLOS = 100000, IMEM = 64, DMEM = 32;    // Palabras

    reg         clk = 0;
    reg  [31:2] i_addr = 0, d_addr = 0;
    reg         i_req = 1, d_req = 0;
    reg  [31:0] d_wdata = 0;
    reg  [3:0]  d_we = 0;
    wire [31:0] i_rdata, d_rdata, x_wdata;
    wire        i_err, d_err, x_req;
    wire [27:2] x_addr;
    wire [3:0]  x_we;
    always #10 clk = ~clk;

    reg  [31:0] aparato = 0;                             // Lo que contesta el bus externo
    wire [31:0] x_rdata = (x_req && x_we == 0) ? aparato : 'x;

    memory_controller #(.IMEM_WORDS(IMEM), .DMEM_WORDS(DMEM)) dut (
        .clk(clk), .i_addr(i_addr), .i_req(i_req), .i_rdata(i_rdata), .i_err(i_err),
        .d_addr(d_addr), .d_wdata(d_wdata), .d_we(d_we), .d_req(d_req), .d_rdata(d_rdata), .d_err(d_err),
        .x_addr(x_addr), .x_wdata(x_wdata), .x_we(x_we), .x_req(x_req), .x_rdata(x_rdata)
    );

    bit [31:0] rom [0:IMEM-1], ram [0:DMEM-1];
    bit [31:2] i_tomada;                                 // La última dirección de programa que se pidió
    int        errores = 0, pruebas = 0;
    int        a_la_vez = 0, recien_escrita = 0, sin_memoria = 0, externos = 0, constantes = 0;
    bit [31:2] escrita = '1;                             // Lo que se escribió en el ciclo anterior

    task automatic igual(string que, logic [31:0] real_, bit [31:0] bien);
        pruebas++;
        if (real_ !== bien) begin
            errores++;
            if (errores <= 5) $display("%s = %08h, debe ser %08h (d_addr=%08h d_we=%b i_addr=%08h)",
                                       que, real_, bien, {d_addr, 2'b00}, d_we, {i_tomada, 2'b00});
        end
    endtask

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

    initial begin
        foreach (rom[k]) begin rom[k] = $urandom(); dut.u_imem.mem[k] = rom[k]; end
        foreach (ram[k]) begin ram[k] = $urandom(); dut.u_dmem.mem[k] = ram[k]; end
        @(posedge clk) i_tomada = i_addr;

        repeat (CICLOS) begin
            bit leyendo, en_imem, en_dmem, en_ext;
            #1;
            i_req  = $urandom_range(0, 9) != 0;
            i_addr = direccion(0, IMEM);
            d_req  = $urandom_range(0, 4) != 0;
            d_we   = (d_req && $urandom_range(0, 1)) ? $urandom_range(1, 15) : 0;
            case ($urandom_range(0, 9))
                0, 1:    d_addr = direccion(0, IMEM);
                2:       d_addr = direccion(2, 1 << 26);
                3:       d_addr = direccion(3, 16);
                4, 5, 6: d_addr = (escrita == '1) ? direccion(1, DMEM) : escrita;
                default: d_addr = direccion(1, DMEM);
            endcase
            d_wdata = $urandom(); aparato = $urandom();
            leyendo = (d_we == 0);
            en_imem = (d_addr < IMEM);
            en_dmem = (d_addr >= 32'h0400_0000 && d_addr < 32'h0400_0000 + DMEM);
            en_ext  = (d_addr >= 32'h0800_0000 && d_addr < 32'h0C00_0000);

            @(negedge clk) #5;
            // Lado de instrucciones: la que se pidió en el flanco anterior
            igual("i_err", i_err, i_tomada >= IMEM);
            if (i_tomada < IMEM) igual("i_rdata", i_rdata, rom[i_tomada]);
            // Lado de datos: la lectura ya llegó, en el mismo ciclo en que se pidió
            igual("d_err", d_err, d_req && !(en_dmem || en_ext || (en_imem && leyendo)));
            if (d_req && leyendo && en_imem) begin igual("d_rdata de imem", d_rdata, rom[d_addr]); constantes++; end
            if (d_req && leyendo && en_dmem) igual("d_rdata de dmem", d_rdata, ram[d_addr - 32'h0400_0000]);
            if (d_req && leyendo && en_ext)  igual("d_rdata externo", d_rdata, aparato);
            // Bus externo
            igual("x_req", x_req, d_req && en_ext);
            igual("x_we", x_we, en_ext ? d_we : 0);
            if (x_req) begin igual("x_addr", x_addr, d_addr[27:2]); igual("x_wdata", x_wdata, d_wdata); externos++; end

            if (d_err) sin_memoria++;
            if (d_we != 0 && en_dmem && i_req) a_la_vez++;
            if (d_req && leyendo && en_dmem && d_addr == escrita) recien_escrita++;

            @(posedge clk);                              // Los dos lados, en el mismo flanco
            if (i_req) i_tomada = i_addr;
            escrita = '1;
            if (en_dmem && d_we != 0) begin
                escrita = d_addr;
                for (int j = 0; j < 4; j++)
                    if (d_we[j]) ram[d_addr - 32'h0400_0000][8*j +: 8] = d_wdata[8*j +: 8];
            end
        end

        $display("%0d comparaciones en %0d ciclos, %0d diferencias", pruebas, CICLOS, errores);
        $display("%0d flancos con escritura de un dato y carga de una instruccion a la vez", a_la_vez);
        $display("%0d lecturas de lo que se escribio en el ciclo anterior", recien_escrita);
        $display("%0d constantes leidas de imem, %0d accesos externos, %0d direcciones sin memoria",
                 constantes, externos, sin_memoria);
        foreach (ram[k]) if (dut.u_dmem.mem[k] !== ram[k]) errores++;
        if (errores == 0 && a_la_vez > 1000 && recien_escrita > 1000 && constantes > 1000 && externos > 1000 && sin_memoria > 1000)
             $display("RESULTADO: OK");
        else $display("RESULTADO: FALLA");
        $finish;
    end
endmodule
