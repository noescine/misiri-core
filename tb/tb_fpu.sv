`timescale 1ns / 1ps
`include "modelo_fp.svh"
`include "../rtl/common/instructions.v"
// -----------------------------------------------------------------------------
// tb_fpu: cada operación de la FPU contra el modelo exacto, con los cinco redondeos.
// Compara el resultado y las cinco banderas. Uno de cada cuatro casos usa operandos
// emparentados, para provocar cancelaciones y empates.
//
// Prueba la FPU junto con divider, que le divide las mantisas.
// -----------------------------------------------------------------------------
module tb_fpu;
    import modelo_fp::*;
    localparam CASOS = 6000;               // Por operación

    localparam int N = 22;
    string nombre [0:N-1] = '{
        "FMADD.S", "FMSUB.S", "FNMSUB.S", "FNMADD.S", "FADD.S", "FSUB.S", "FMUL.S", "FDIV.S", "FSQRT.S",
        "FCVT.S.W", "FCVT.S.WU", "FCVT.W.S", "FCVT.WU.S", "FSGNJ.S", "FSGNJN.S", "FSGNJX.S",
        "FMIN.S", "FMAX.S", "FEQ.S", "FLT.S", "FLE.S", "FCLASS.S"};
    bit [5:0] codigo [0:N-1] = '{
        `FP_MADD, `FP_MSUB, `FP_NMSUB, `FP_NMADD, `FP_ADD, `FP_SUB, `FP_MUL, `FP_DIV, `FP_SQRT,
        `FP_FROM_INT, `FP_FROM_INT, `FP_TO_INT, `FP_TO_INT, `FP_SGNJ, `FP_SGNJ, `FP_SGNJ,
        `FP_MINMAX, `FP_MINMAX, `FP_CMP, `FP_CMP, `FP_CMP, `FP_CLASS};
    bit [1:0] variante [0:N-1] = '{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 2, 0, 1, 2, 1, 0, 1};
    int       ciclos   [0:N-1] = '{2, 2, 2, 2, 2, 2, 2, 6, 6, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};

    reg         clk = 0;
    reg  [2:0]  step = 0, rm = 0;
    reg  [5:0]  op = 0;
    reg  [1:0]  fn = 0;
    reg  [31:0] a = 0, b = 0, c = 0;
    wire [31:0] result, quotient, int_result;
    wire [4:0]  flags;
    wire [23:0] div_a, div_b;
    wire        inexact;
    always #5 clk = ~clk;

    fpu dut (.clk(clk), .core_enable(1'b1), .step(step), .a(a), .b(b), .c(c), .op(op), .fn(fn), .rm(rm),
             .result(result), .flags(flags),
             .div_a(div_a), .div_b(div_b), .div_quotient(quotient), .div_inexact(inexact));
    divider u_div (.clk(clk), .core_enable(1'b1), .step(step), .a(a), .b(b), .op(2'd0), .result(int_result),
                   .fp(1'b1), .fp_a(div_a), .fp_b(div_b), .fp_quotient(quotient), .fp_inexact(inexact));

    function automatic fp_t esperado(int k);
        bit [31:0] na = {~a[31], a[30:0]}, nb = {~b[31], b[30:0]}, nc = {~c[31], c[30:0]};
        case (nombre[k])
            "FMADD.S":   return mul_sumar(a, b, c, rm);
            "FMSUB.S":   return mul_sumar(a, b, nc, rm);
            "FNMSUB.S":  return mul_sumar(na, b, c, rm);
            "FNMADD.S":  return mul_sumar(na, b, nc, rm);
            "FADD.S":    return mul_sumar(a, 32'h3f80_0000, b, rm);
            "FSUB.S":    return mul_sumar(a, 32'h3f80_0000, nb, rm);
            "FMUL.S":    return multiplicar(a, b, rm);
            "FDIV.S":    return dividir(a, b, rm);
            "FSQRT.S":   return raiz(a, rm);
            "FCVT.S.W":  return de_entero(a, 1, rm);
            "FCVT.S.WU": return de_entero(a, 0, rm);
            "FCVT.W.S":  return a_entero(a, 1, rm);
            "FCVT.WU.S": return a_entero(a, 0, rm);
            "FSGNJ.S":   return '{ {b[31], a[30:0]}, 5'd0 };
            "FSGNJN.S":  return '{ {~b[31], a[30:0]}, 5'd0 };
            "FSGNJX.S":  return '{ {a[31] ^ b[31], a[30:0]}, 5'd0 };
            "FMIN.S":    return extremo(a, b, 0);
            "FMAX.S":    return extremo(a, b, 1);
            "FCLASS.S":  return '{ clase(a), 5'd0 };
            default:     return comparar(a, b, nombre[k]);
        endcase
    endfunction

    int    mal, total_mal = 0;
    int    vistas [0:4];                   // Cuántas veces salió cada bandera
    fp_t   bien;
    string primero;

    initial begin
        $display("operacion    casos  fallos  ciclos   NV    DZ    OF    UF    NX");
        for (int k = 0; k < N; k++) begin
            mal = 0; primero = ""; vistas = '{default: 0};
            repeat (CASOS) begin
                @(negedge clk);
                op = codigo[k]; fn = variante[k]; rm = $urandom_range(0, 4);
                a = fp_al_azar(); b = fp_al_azar(); c = fp_al_azar();
                if (k == 9 || k == 10) a = $urandom() >> $urandom_range(0, 31);
                case ($urandom_range(0, 11))
                    0: b = {$urandom_range(0, 1), a[30:0]};
                    1: b = a + $urandom_range(0, 4) - 2;
                    2: begin bien = multiplicar(a, b, 0); c = {~bien.valor[31], bien.valor[30:0]}; end
                    3: begin                       // Con a x b + c junto a 2^-126: ahí se decide si es subnormal
                        bien = de_entero($urandom_range(1, 12), 0, 0);
                        a = bien.valor - (76 << 23);
                        b = {1'($urandom()), 8'd50, 23'd0};
                        c = {1'($urandom()), 31'h0080_0000 - 31'($urandom_range(0, 1))};
                    end
                    default: ;
                endcase
                #1 bien = esperado(k);
                for (int j = 0; j < ciclos[k]; j++) begin
                    step = j;
                    if (j < ciclos[k] - 1) @(negedge clk);
                end
                #1;
                for (int j = 0; j < 5; j++) vistas[j] += bien.flags[j];
                if (result !== bien.valor || flags !== bien.flags) begin
                    mal++;
                    if (primero == "") primero = $sformatf(
                        "  rm=%0d a=%08h b=%08h c=%08h: %08h %05b, debe ser %08h %05b",
                        rm, a, b, c, result, flags, bien.valor, bien.flags);
                end
                @(posedge clk) #1 step = 0;
            end
            $display("%-10s  %6d  %6d  %6d  %4d  %4d  %4d  %4d  %4d%s", nombre[k], CASOS, mal, ciclos[k],
                     vistas[4], vistas[3], vistas[2], vistas[1], vistas[0], primero);
            total_mal += mal;
        end
        if (total_mal == 0) $display("RESULTADO: OK");
        else                $display("RESULTADO: FALLA (%0d casos)", total_mal);
        $finish;
    end
endmodule
