`timescale 1ns / 1ps
`include "instrucciones.v"
// Prueba 7: todas las instrucciones, con C y Z en 0 y en 1: 896 casos. De los códigos 6 y 7, que están libres, no dice nada
module tb_decode;
    reg  [3:0] codigo, n;
    reg        c, z;
    wire [2:0] alu_op;
    wire       alu_src, reg_write, c_write, in_en, out_en, jump, call, ret;
    decode u (.op(codigo), .n(n), .c(c), .z(z), .alu_op(alu_op), .alu_src(alu_src), .reg_write(reg_write), .c_write(c_write),
              .in_en(in_en), .out_en(out_en), .jump(jump), .call(call), .ret(ret));

    // Lo que debe salir. En los de alu_op y alu_src, una x quiere decir que da igual
    reg [2:0]  op;
    reg        src, rw, cw, in, out, j, ca, re;
    reg [31:0] nombre;
    integer k, errores = 0;
    task mira(input [71:0] cual, input sale, input debe);
        if (debe !== 1'bx && sale !== debe) begin
            errores = errores + 1;
            if (errores <= 10) $display("%0s (op=%h, n=%h, C=%b, Z=%b): %0s = %b, y debe ser %b", nombre, codigo, n, c, z, cual, sale, debe);
        end
    endtask

    initial begin
        for (k = 0; k < 1024; k = k + 1) if (k[7:5] != 3'b011) begin
            {c, z, codigo, n} = k[9:0]; #1;
            op = 3'bxxx; src = 1'bx; {rw, cw, in, out, j, ca, re} = 0; nombre = "----";
            case (codigo)
                `OP_MOV:  begin nombre = "MOV";  op = `ALU_COPIA; src = 0; rw = 1; end
                `OP_LDI:  begin nombre = "LDI";  op = `ALU_COPIA; src = 1; rw = 1; end
                `OP_ADD:  begin nombre = "ADD";  op = `ALU_ADD;   src = 0; rw = 1; cw = 1; end
                `OP_SUB:  begin nombre = "SUB";  op = `ALU_SUB;   src = 0; rw = 1; cw = 1; end
                `OP_ADI:  begin nombre = "ADI";  op = `ALU_ADI;   src = 1; rw = 1; cw = 1; end
                `OP_ESP:  case (n)
                    `ESP_DAA: begin nombre = "DAA"; op = `ALU_DAA; rw = 1; cw = 1; end
                    `ESP_DAS: begin nombre = "DAS"; op = `ALU_DAS; rw = 1; cw = 1'bx; end
                    `ESP_CLC: begin nombre = "CLC"; op = `ALU_CLC; cw = 1; end
                    `ESP_STC: begin nombre = "STC"; op = `ALU_STC; cw = 1; end
                    `ESP_RET: begin nombre = "RET"; re = 1; end
                    default: ;
                endcase
                `OP_IN:   begin nombre = "IN";   op = `ALU_COPIA; rw = 1; in = 1; end
                `OP_OUT:  begin nombre = "OUT";  out = 1; end
                `OP_JMP:  begin nombre = "JMP";  j = 1; end
                `OP_JZ:   begin nombre = "JZ";   j = z; end
                `OP_JNZ:  begin nombre = "JNZ";  j = ~z; end
                `OP_JC:   begin nombre = "JC";   j = c; end
                `OP_JNC:  begin nombre = "JNC";  j = ~c; end
                `OP_CALL: begin nombre = "CALL"; j = 1; ca = 1; end
                default: ;
            endcase
            mira("alu_op[2]", alu_op[2], op[2]); mira("alu_op[1]", alu_op[1], op[1]); mira("alu_op[0]", alu_op[0], op[0]);
            mira("alu_src", alu_src, src);  mira("reg_write", reg_write, rw); mira("c_write", c_write, cw);
            mira("in_en", in_en, in);       mira("out_en", out_en, out);      mira("jump", jump, j);
            mira("call", call, ca);         mira("ret", ret, re);
        end
        if (errores == 0) $display("APROBADO"); else $display("FALTA: %0d señales mal", errores);
        $finish(0);
    end
endmodule
