`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// tb_oficiales: corre en misiri_soc las pruebas riscv-tests que prepara scripts/sw/oficiales.py.
//
// Las escribió la organización de RISC-V, así que no dependen del modelo de referencia de este
// repo. Cada una revisa sus propios resultados y avisa en la dirección tohost: 1 es que pasó;
// cualquier otro valor lleva el número de la comprobación que falló.
// -----------------------------------------------------------------------------
module tb_oficiales;
    localparam int LIMITE = 100000;                      // Ciclos

    reg         clk = 0, rst_n = 0;
    wire [27:2] x_addr;
    wire [31:0] x_wdata;
    wire [3:0]  x_we;
    wire [7:1]  irq_ack;
    wire        x_req, sck, cs_n, mosi;
    always #10 clk = ~clk;

    misiri_soc dut (
        .clk(clk), .rst_n(rst_n), .core_enable(1'b1), .carga_we(1'b0), .carga_indice('0), .carga_dato(32'd0),
        .irq_vect(7'd0), .irq_ack(irq_ack),
        .x_addr(x_addr), .x_wdata(x_wdata), .x_we(x_we), .x_req(x_req), .x_rdata(32'd0),
        .x_ready(1'b1), .x_firme(1'b0), .flash_sck(sck), .flash_cs_n(cs_n), .flash_mosi(mosi), .flash_miso(1'b1)
    );

    // build/oficiales, a partir de dónde está este archivo
    function automatic string carpeta();
        string aqui = `__FILE__;
        return {aqui.substr(0, aqui.len() - 19), "build/oficiales/"};
    endfunction

    task automatic correr(string prueba, bit [31:0] tohost, output bit [31:0] resultado);
        rst_n = 0;
        repeat (3) @(posedge clk);                       // Tarda dos ciclos en llegar al núcleo
        #1;
        foreach (dut.u_memory_controller.u_imem.mem[k]) dut.u_memory_controller.u_imem.mem[k] = 0;
        foreach (dut.u_memory_controller.u_dmem.mem[k]) dut.u_memory_controller.u_dmem.mem[k] = 0;
        $readmemh({carpeta(), prueba, ".imem.hex"}, dut.u_memory_controller.u_imem.mem);
        $readmemh({carpeta(), prueba, ".dmem.hex"}, dut.u_memory_controller.u_dmem.mem);
        @(posedge clk) #1 rst_n = 1;
        resultado = 0;
        for (int k = 0; k < LIMITE && resultado == 0; k++) begin
            @(negedge clk) #5;
            if (dut.d_we != 0 && {dut.d_addr, 2'b00} == tohost) resultado = dut.d_wdata;
        end
    endtask

    int        lista, bien = 0, total = 0;
    string     grupo, nombre;
    bit [31:0] tohost, resultado;
    int        pasan [string], hay [string];
    initial begin
        lista = $fopen({carpeta(), "lista.txt"}, "r");
        if (lista != 0)
            while ($fscanf(lista, "%s %s %h", grupo, nombre, tohost) == 3) begin
                correr({grupo, "-", nombre}, tohost, resultado);
                if (!hay.exists(grupo)) begin hay[grupo] = 0; pasan[grupo] = 0; end
                hay[grupo]++; total++;
                if (resultado == 1) begin pasan[grupo]++; bien++; end
                else if (resultado == 0) $display("%s-%s no termino", grupo, nombre);
                else $display("%s-%s falla en la comprobacion %0d", grupo, nombre, resultado >> 1);
            end
        foreach (hay[g]) $display("%s: pasan %0d de %0d", g, pasan[g], hay[g]);
        if (total > 0 && bien == total) $display("RESULTADO: OK");
        else                            $display("RESULTADO: FALLA (%0d de %0d)", total - bien, total);
        $finish;
    end
endmodule
