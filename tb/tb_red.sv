`timescale 1ns / 1ps
// tb_red: un chip que regresa lo que red manda: lo toma al subir txc y lo entrega con rxc a la par del dato y luego 2 ns
// atrás, las dos formas en que puede estar armado el de la placa. Comprueba que nada cambia cerca de los flancos de txc,
// los bytes, el largo, el CRC contra uno conocido, que una trama dañada no llega, que una que llega sin soltar la
// anterior se pierde y que apagarlo lo deja como al empezar.
module tb_red;
    logic clk = 0, ui_clk = 0, rxc = 0, rst_n = 0, pedir = 0, dana = 0;
    always #8.333 clk = ~clk;
    always #5 ui_clk = ~ui_clk;
    logic [1:0]  indice = 0;
    logic [3:0]  bytes = 0, rxd = 0;
    logic [31:0] dato = 0, leido;
    logic        rx_dv = 0;
    wire  [3:0]  txd;
    wire         txc, tx_en, mdc, mdio_sale, mdio_manda, phy_rst_n;
    red dut (.*, .mdio_entra (1'b1));

    // El chip. Entre tramas dice en rxd que hay enlace a 100 Mb: 1011
    realtime atraso = 0;
    always @(txc) rxc <= #(atraso) txc;
    always @(posedge txc) begin
        rx_dv <= tx_en;
        rxd   <= tx_en ? txd ^ {3'd0, dana} : 4'b1011;
    end
    // Pide 1 ns antes y después de cada flanco; las pistas y los pines se comen parte de lo que haya
    int      apretados = 0;
    realtime flanco = 0, cambio = 0;
    always @(txc) begin flanco = $realtime; if (rst_n && flanco - cambio < 5) apretados++; end
    always @(txd or tx_en) begin cambio = $realtime; if (rst_n && cambio - flanco < 5) apretados++; end

    int fallas = 0;
    logic [31:0] v;
    task automatic pon(input [1:0] i, input [31:0] d);
        @(negedge clk); pedir = 1; bytes = 4'hF; indice = i; dato = d;
        @(negedge clk); pedir = 0; bytes = 0;
    endtask
    task automatic lee(input [1:0] i, output [31:0] d);
        @(negedge clk); pedir = 1; bytes = 0; indice = i;
        #1 d = leido;
        @(negedge clk); pedir = 0;
    endtask
    task automatic ve(input string que, input [31:0] es, input [31:0] debe);
        if (es !== debe) begin fallas++; $display("FALLA %s: %h, debe ser %h", que, es, debe); end
    endtask
    task automatic manda(input int n, input [31:0] semilla);
        for (int i = 0; i < (n + 3) / 4; i++) pon(1, semilla + i * 32'h0104_0D11);
        pon(2, n);
        do lee(0, v); while (v[30]);
        repeat (10) @(negedge clk);
    endtask

    // El CRC que salió por el cable, para compararlo con uno de afuera (zlib)
    logic [31:0] cola;
    always @(posedge txc) if (tx_en) cola <= {txd, cola[31:4]};

    initial begin
        repeat (5) @(negedge clk);
        rst_n = 1;
        ve("el chip empieza en reset", {31'd0, phy_rst_n}, 0);
        pon(3, 32'h18);
        repeat (20) @(negedge clk);
        lee(0, v); ve("empieza sin trama", v, 0);
        lee(3, v); ve("mdio", v, 2);
        for (int n = 60; n <= 1514; n += 727) begin
            manda(n, 32'h1234_5678);
            lee(0, v); ve("llego", v, 32'h8000_0000 | n);
            for (int i = 0; i < n / 4; i++) begin lee(1, v); ve("dato", v, 32'h1234_5678 + i * 32'h0104_0D11); end
            pon(0, 0);
            lee(0, v); ve("suelta", v[31], 0);
            repeat (10) @(negedge clk);
        end
        // 60 ceros: zlib.crc32(bytes(60)) = 0x04128908
        for (int i = 0; i < 15; i++) pon(1, 0);
        pon(2, 60);
        do lee(0, v); while (v[30]);
        ve("crc de 60 ceros", cola, 32'h0412_8908);
        manda(64, 32'hAAAA_0000);                      // La anterior sigue ahí: esta se pierde
        lee(0, v); ve("no la pisa", v[10:0], 60);
        lee(1, v); ve("sus datos", v, 0);
        pon(0, 0);
        repeat (10) @(negedge clk);
        fork
            manda(60, 32'h5555_0000);
            begin @(posedge tx_en); repeat (40) @(negedge txc); dana = 1; @(negedge txc); dana = 0; end
        join
        lee(0, v); ve("danada", v[31], 0);
        manda(61, 32'h0BAD_CAFE);
        lee(0, v); ve("otra vez", v, 32'h8000_003D);
        pon(3, 32'h08);                                // Apagado con una trama sin soltar
        atraso = 2;
        lee(0, v); ve("apagado", v[31:30], 0);
        repeat (20) @(negedge clk);
        pon(3, 32'h18);
        repeat (20) @(negedge clk);
        lee(0, v); ve("prendido otra vez", v[31:30], 0);
        manda(62, 32'h0BAD_CAFE);
        lee(0, v); ve("y sigue", v, 32'h8000_003E);
        ve("cambios cerca de un flanco de txc", apretados, 0);
        if (fallas == 0) $display("RESULTADO: OK"); else $display("RESULTADO: FALLA (%0d)", fallas);
        $finish;
    end
    initial begin #3_000_000 $display("RESULTADO: FALLA: se tardo demasiado"); $finish; end
endmodule
