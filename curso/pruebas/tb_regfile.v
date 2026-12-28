`timescale 1ns / 1ps
// Prueba 4: 2,000 escrituras y lecturas al azar contra una lista. Un registro solo cambia en el flanco de subida y con reg_write
module tb_regfile;
    reg        clk = 0, reg_write = 0;
    reg  [3:0] rd = 0, rs = 0, result = 0;
    wire [3:0] rd_data, rs_data;
    regfile u (.clk(clk), .rd(rd), .rs(rs), .rd_data(rd_data), .rs_data(rs_data), .reg_write(reg_write), .result(result));

    reg [3:0] lista [0:15];
    integer k, errores = 0;
    task revisa(input [103:0] cuando);
        if (rd_data !== lista[rd] || rs_data !== lista[rs]) begin
            errores = errores + 1;
            if (errores <= 6) $display("%0s: R%0d = %0d y debe ser %0d; R%0d = %0d y debe ser %0d",
                                       cuando, rd, rd_data, lista[rd], rs, rs_data, lista[rs]);
        end
    endtask

    initial begin
        for (k = 0; k < 16; k = k + 1) begin           // Al encender tienen basura: primero se escriben todos
            rd = k; result = 15 - k; reg_write = 1; lista[k] = 15 - k;
            #5 clk = 1; #5 clk = 0;
        end
        for (k = 0; k < 2000; k = k + 1) begin
            rd = $random; rs = $random; result = $random; reg_write = $random;
            #2 revisa("antes de clk");
            #3 clk = 1; if (reg_write) lista[rd] = result;
            #2 revisa("tras subir");
            result = ~result; #1 revisa("con clk en 1");
            #2 clk = 0;
            #1 revisa("tras bajar");
        end
        if (errores == 0) $display("APROBADO"); else $display("FALTA: %0d lecturas mal de 8000", errores);
        $finish(0);
    end
endmodule
