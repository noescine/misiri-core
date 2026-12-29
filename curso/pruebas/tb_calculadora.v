`timescale 1ns / 1ps
// Prueba 9: alguien que aprieta teclas y mira el display. Sin nada, 27 cuentas, con sus casos raros; con +teclas=12+34=, esas nada más
module tb_calculadora;
    reg        clk = 0, rst_n = 0;
    wire [3:0] digitos;                    // qué dígito está encendido: también es la columna del teclado que se lee
    wire [6:0] segmentos;
    wire [3:0] renglones;
    calculadora u (.clk(clk), .rst_n(rst_n), .renglones(renglones), .digitos(digitos), .segmentos(segmentos));
    always #5 clk = ~clk;

    // El teclado: 123+ / 456- / 789x / C0=/ . Una tecla une su columna con su renglón, y al apretarla rebota
    reg        aprieta = 0, rebota = 0;
    reg  [1:0] col = 0, ren = 0;
    assign renglones = (aprieta & ~rebota & digitos[col]) ? 4'b0001 << ren : 4'b0000;
    reg primero = 0;                       // el primer dígito, visto con el reloj: en las compuertas parpadea al pasar del 2 al 3
    always @(posedge clk) primero <= digitos[0];
    task vueltas(input integer n);         // el tiempo se cuenta en vueltas del display, dure lo que dure cada una
        repeat (n) @(posedge primero);
    endtask
    task tecla(input [7:0] t);
        begin
            case (t)
                "1": {ren, col} = 4'd0;  "2": {ren, col} = 4'd1;  "3": {ren, col} = 4'd2;  "+": {ren, col} = 4'd3;
                "4": {ren, col} = 4'd4;  "5": {ren, col} = 4'd5;  "6": {ren, col} = 4'd6;  "-": {ren, col} = 4'd7;
                "7": {ren, col} = 4'd8;  "8": {ren, col} = 4'd9;  "9": {ren, col} = 4'd10; "x": {ren, col} = 4'd11;
                "C": {ren, col} = 4'd12; "0": {ren, col} = 4'd13; "=": {ren, col} = 4'd14; "/": {ren, col} = 4'd15;
            endcase
            aprieta = 1;
            repeat (3) begin rebota = 1; vueltas(1); rebota = 0; vueltas(1); end
            aprieta = 0;
            vueltas(18);
        end
    endtask

    integer quieto = 0, apagado = 0, mas = 0;     // mas: los ciclos que el display estuvo apagado en la cuenta más larga
    always @(posedge clk) begin
        apagado = |digitos ? 0 : apagado + 1;
        if (apagado > mas) mas = apagado;
        quieto = digitos[0] === 1'b1 ? 0 : quieto + 1;
        if (quieto > 400000) begin $display("FALTA: el primer dígito no se enciende"); $finish(0); end
    end

    // El display: junta lo que se enciende en cada dígito
    reg  [6:0] ve [0:3];
    integer d;
    always @(posedge clk) for (d = 0; d < 4; d = d + 1) if (digitos[d]) ve[d] <= segmentos;
    function [7:0] letra(input [6:0] s);
        case (s)
            7'b0111111: letra = "0"; 7'b0000110: letra = "1"; 7'b1011011: letra = "2"; 7'b1001111: letra = "3";
            7'b1100110: letra = "4"; 7'b1101101: letra = "5"; 7'b1111101: letra = "6"; 7'b0000111: letra = "7";
            7'b1111111: letra = "8"; 7'b1101111: letra = "9"; 7'b1111001: letra = "E"; 7'b0000000: letra = " ";
            default: letra = "?";
        endcase
    endfunction
    wire [31:0] pantalla = {letra(ve[3]), letra(ve[2]), letra(ve[1]), letra(ve[0])};

    integer errores = 0, cuentas = 0, k, a, b, op, r;
    task escribe(input [127:0] s);         // aprieta un texto, letra por letra
        integer j;
        for (j = 15; j >= 0; j = j - 1) if (s[8*j +: 8] != 0) tecla(s[8*j +: 8]);
    endtask
    task cuenta(input [127:0] s, input [31:0] debe);
        begin
            escribe(s); cuentas = cuentas + 1;
            if (pantalla !== debe) begin
                errores = errores + 1; $display("%0s se ve \"%s\", y debe verse \"%s\"", s, pantalla, debe);
            end
        end
    endtask
    function [31:0] cuatro(input integer v);
        cuatro = {8'(48 + v / 1000 % 10), 8'(48 + v / 100 % 10), 8'(48 + v / 10 % 10), 8'(48 + v % 10)};
    endfunction
    task dibuja;
        integer m, j;
        for (m = 0; m < 3; m = m + 1) begin
            for (j = 3; j >= 0; j = j - 1) case (m)
                0: $write("  %s ",   ve[j][0] ? "_" : " ");
                1: $write(" %s%s%s", ve[j][5] ? "|" : " ", ve[j][6] ? "_" : " ", ve[j][1] ? "|" : " ");
                2: $write(" %s%s%s", ve[j][4] ? "|" : " ", ve[j][3] ? "_" : " ", ve[j][2] ? "|" : " ");
            endcase
            $display("");
        end
    endtask

    reg [127:0] teclas;
    initial begin
        repeat (4) @(posedge clk); rst_n = 1; vueltas(18);
        if ($value$plusargs("teclas=%s", teclas)) begin
            escribe(teclas); $display("%0s", teclas); dibuja; $display("Display apagado mientras calcula: %0d ciclos", mas);
        end else begin
            cuenta("",           "0000");
            cuenta("7",          "0007");
            cuenta("C12+34=",    "0046");
            cuenta("x5=",        "0230");      // sigue con el resultado
            cuenta("C9999+1=",   "E   ");      // no cabe
            cuenta("5",          "0000");      // cualquier tecla sale del error
            cuenta("3-5=",       "E   ");      // no hay negativos
            cuenta("C8/0=",      "E   ");
            cuenta("C12345",     "1234");      // el quinto no entra
            cuenta("C2+3x4=",    "0020");      // en el orden en que se escribe
            cuenta("C6+x7=",     "0042");      // cambia de operación
            for (k = 0; k < 16; k = k + 1) begin
                op = k & 3;
                a = $urandom % (k[2] ? 10000 : 100); b = $urandom % (k[2] ? 10000 : 100);
                case (op) 0: r = a + b; 1: r = a - b; 2: r = a * b; 3: r = b == 0 ? -1 : a / b; endcase
                cuenta({"C", cuatro(a), op == 0 ? "+" : op == 1 ? "-" : op == 2 ? "x" : "/", cuatro(b), "="},
                       r < 0 || r > 9999 ? "E   " : cuatro(r));
            end
            if (errores == 0) $display("APROBADO: %0d cuentas; la más larga, en %0d ciclos", cuentas, mas);
            else $display("FALTA: %0d de %0d cuentas mal", errores, cuentas);
        end
        $finish(0);
    end
endmodule
