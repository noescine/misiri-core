`timescale 1ns / 1ps
// Corre un programa y, por cada instrucción, dice dónde estaba, qué sacó, cómo quedó su registro y a dónde fue. Lo usa
// probar.py corre, siempre con el Chapulín de solucion/, porque mira adentro. Acaba en un salto a sí mismo o en 300
module tb_corre;
    reg         clk = 0, rst_n = 0;
    wire [7:0]  pc;
    wire [11:0] instr;
    wire [3:0]  port, out_data;
    wire        out_en;
    programa u_programa (.pc(pc), .instr(instr));
    chapulin u (.clk(clk), .rst_n(rst_n), .pc(pc), .instr(instr), .port(port), .in_data(4'd0), .out_data(out_data), .out_en(out_en));
    always #5 clk = ~clk;

    reg [7:0]  aqui = 8'hxx;
    reg [11:0] i;
    reg [3:0]  sale;
    integer    n;
    initial begin
        repeat (2) @(negedge clk);
        rst_n = 1;
        for (n = 0; n < 300 && pc !== aqui; n = n + 1) begin
            aqui = pc; i = instr; sale = out_data;
            @(negedge clk) $display("%h %h %h %h %b %b %h", aqui, i, sale, u.u_regfile.regs[i[7:4]], u.c, u.z, pc);
        end
        $finish(0);
    end
endmodule
