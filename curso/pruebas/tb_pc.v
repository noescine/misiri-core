`timescale 1ns / 1ps
// Prueba 6: 5,000 pasos al azar (seguir, saltar, llamar y regresar) contra una cuenta hecha aparte
module tb_pc;
    reg        clk = 0, rst_n = 0, jump = 0, call = 0, ret = 0;
    reg  [7:0] target = 0;
    wire [7:0] pc;
    pc u (.clk(clk), .rst_n(rst_n), .jump(jump), .call(call), .ret(ret), .target(target), .pc(pc));
    always #5 clk = ~clk;

    reg [7:0]  debe = 0, pila [0:2];
    reg [79:0] hizo;
    integer k, nivel = 0, errores = 0;

    initial begin
        @(negedge clk); @(negedge clk);
        if (pc !== 0) begin errores = 1; $display("con rst_n = 0, pc = %h, y debe ser 00", pc); end
        rst_n = 1;
        for (k = 0; k < 5000; k = k + 1) begin
            target = $random; jump = 0; call = 0; ret = 0; hizo = "seguir";
            case ($random & 7)
                0: begin jump = 1; hizo = "saltar"; end
                1: if (nivel < 3) begin jump = 1; call = 1; hizo = "llamar"; end
                2: if (nivel > 0) begin ret = 1; hizo = "regresar"; end
                default: ;
            endcase
            if (ret)       begin debe = pila[nivel - 1]; nivel = nivel - 1; end
            else if (call) begin pila[nivel] = debe + 8'd1; nivel = nivel + 1; debe = target; end
            else           debe = jump ? target : debe + 8'd1;
            @(negedge clk);
            if (pc !== debe) begin
                errores = errores + 1;
                if (errores <= 5) $display("al %0s: pc = %h, y debe ser %h", hizo, pc, debe);
            end
        end
        if (errores == 0) $display("APROBADO"); else $display("FALTA: %0d pasos mal de 5000", errores);
        $finish(0);
    end
endmodule
