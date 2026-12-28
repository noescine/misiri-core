`timescale 1ns / 1ps
`include "instrucciones.v"
// Prueba 8: 300 programas de 256 instrucciones al azar. Al lado corre un modelo que hace lo que dice la tabla de instrucciones,
// con cuentas y no con compuertas; cada ciclo se compara a dónde va y qué saca. Solo mira las patas, no lo de adentro.
// Con PROYECTO definido es la prueba 10: también salen las instrucciones 6 y 7, que hacen de una vez ADD y DAA, y SUB y DAS
module tb_chapulin;
    reg         clk = 0, rst_n = 0;
    wire [7:0]  pc;
    wire [3:0]  port, out_data;
    wire        out_en;
    reg  [3:0]  in_data = 0;
    reg  [11:0] programa [0:255];
    wire [11:0] instr = programa[pc];
    chapulin u (.clk(clk), .rst_n(rst_n), .pc(pc), .instr(instr), .port(port), .in_data(in_data), .out_data(out_data), .out_en(out_en));
    always #5 clk = ~clk;

    // El modelo
    reg [3:0]  r [0:15];
    reg        c, z;
    reg [7:0]  mpc, pila [0:2];
    reg [11:0] i;
    integer t, d, s;
    task guarda(input integer v); begin r[d] = v; z = r[d] == 0; end endtask
    task paso;
        begin
            i = programa[mpc]; d = i[7:4]; s = i[3:0]; mpc = mpc + 8'd1;
            case (i[11:8])
                `OP_MOV:  guarda(r[s]);
                `OP_LDI:  guarda(s);
                `OP_ADD:  begin t = r[d] + r[s] + c;               c = t > 15; guarda(t); end
                `OP_SUB:  begin t = r[d] - r[s] - (c ? 0 : 1);     c = t >= 0; guarda(t); end
                `OP_ADI:  begin t = r[d] + s;                      c = t > 15; guarda(t); end
                `OP_ESP:  case (s)
                    `ESP_DAA: begin c = c || r[d] > 9; guarda(c ? r[d] + 6 : r[d]); end
                    `ESP_DAS: guarda(c ? r[d] : r[d] + 10);
                    `ESP_CLC: c = 0;
                    `ESP_STC: c = 1;
                    `ESP_RET: begin mpc = pila[0]; pila[0] = pila[1]; pila[1] = pila[2]; end
                    default: ;
                endcase
                4'h6:     begin t = r[d] + r[s] + c;           c = t > 9;  guarda(c ? t + 6 : t); end
                4'h7:     begin t = r[d] - r[s] - (c ? 0 : 1); c = t >= 0; guarda(c ? t : t + 10); end
                `OP_IN:   guarda(in_data);
                `OP_JMP:  mpc = i[7:0];
                `OP_JZ:   if (z)  mpc = i[7:0];
                `OP_JNZ:  if (!z) mpc = i[7:0];
                `OP_JC:   if (c)  mpc = i[7:0];
                `OP_JNC:  if (!c) mpc = i[7:0];
                `OP_CALL: begin pila[2] = pila[1]; pila[1] = pila[0]; pila[0] = mpc; mpc = i[7:0]; end
                default: ;
            endcase
        end
    endtask

    // Lo último que se ejecutó y cómo debió quedar, para enseñarlo si algo sale mal
    reg [7:0]  h_pc [0:4];
    reg [11:0] h_i  [0:4];
    reg [5:0]  h_queda [0:4];

    integer p, k, n, errores = 0;
    initial begin
        for (p = 0; p < 300 && errores == 0; p = p + 1) begin
            // Primero deja sabidos los registros, el acarreo y a dónde regresa RET; luego, lo que salga
            for (k = 0; k < 256; k = k + 1) begin
                programa[k] = $random;
`ifndef PROYECTO
                if (programa[k][11:9] == 3'b011) programa[k][10] = 0;     // ADD y SUB en lugar de 6 y 7
`endif
            end
            for (k = 0; k < 16; k = k + 1)  programa[k] = {`OP_LDI, k[3:0], 4'($random)};
            programa[16] = {`OP_CALL, 8'd17}; programa[17] = {`OP_CALL, 8'd18}; programa[18] = {`OP_CALL, 8'd19};
            programa[19] = {`OP_ESP, 4'd0, `ESP_CLC};
            // Una de cada cuatro saca un registro: así se ve lo que hay adentro
            for (k = 20; k < 256; k = k + 4) programa[k] = {`OP_OUT, 8'($random)};
            rst_n = 0; mpc = 0; repeat (2) @(negedge clk); rst_n = 1;
            for (n = 0; n < 400 && errores == 0; n = n + 1) begin
                in_data = $random; #1;
                i = programa[mpc];
                if (pc !== mpc) begin
                    errores = 1; $display("programa %0d, instrucción %0d: pc = %h, y debe ser %h", p, n, pc, mpc);
                end else if (out_en !== (i[11:8] == `OP_OUT)) begin
                    errores = 1; $display("pc %h (%h): out_en = %b", pc, i, out_en);
                end else if (out_en && (port !== i[7:4] || out_data !== r[i[3:0]])) begin
                    errores = 1; $display("pc %h: OUT %0d, R%0d sacó %h por la salida %h; debe sacar %h por la %h", pc, i[7:4], i[3:0],
                                          out_data, port, r[i[3:0]], i[7:4]);
                end else if (i[11:8] == `OP_IN && port !== i[3:0]) begin
                    errores = 1; $display("pc %h: IN R%0d, %0d pidió la entrada %h", pc, i[7:4], i[3:0], port);
                end
                if (errores == 0) begin
                    for (k = 0; k < 4; k = k + 1) begin h_pc[k] = h_pc[k + 1]; h_i[k] = h_i[k + 1]; h_queda[k] = h_queda[k + 1]; end
                    h_pc[4] = mpc; h_i[4] = i;
                    paso; h_queda[4] = {r[d], c, z};
                end
                @(negedge clk);
            end
        end
        if (errores == 0) $display("APROBADO: 120,000 instrucciones iguales al modelo");
        else begin
            $display("Lo que se ejecutó antes, y cómo debió quedar:");
            for (k = 0; k < 5; k = k + 1) if (^h_pc[k] !== 1'bx) $display("   pc %h: %h   R%0d = %h, C = %b, Z = %b", h_pc[k], h_i[k], h_i[k][7:4],
                                                                              h_queda[k][5:2], h_queda[k][1], h_queda[k][0]);
            $display("FALTA");
        end
        $finish(0);
    end
endmodule
