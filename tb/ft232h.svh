// -----------------------------------------------------------------------------
// ft232h: el FT232H de la placa en FIFO 245 asíncrono, visto desde sus pines, con sus tiempos más
// lentos: el dato que lee la FPGA sale 14 ns después de bajar RD#, y RXF# y TXE# suben 14 ns después
// de que sube RD# o WR# y se quedan arriba 49 ns. Lo que la PC manda se pone en de_pc; lo que la
// FPGA escribe espera en en_chip (caben ESPACIO) y, con pc_lee, la PC lo pasa a a_pc, un byte cada
// 200 ns. Anota en faltas lo que no cumple: RD#, WR# o SIWU# de menos de 30 ns, el dato que no
// está quieto de 5 ns antes de bajar WR# a 5 ns después de subirlo, escribir con TXE# alto,
// RD# y WR# a la vez, y SIWU# sin un \n nuevo.
// -----------------------------------------------------------------------------
`ifndef FT232H_SVH
`define FT232H_SVH
module ft232h #(parameter ESPACIO = 1024) (
    inout wire [7:0] d, output reg rxf_n, output reg txe_n,
    input wire rd_n, input wire wr_n, input wire siwu_n
);
    byte     de_pc[$], en_chip[$], a_pc[$];
    bit      pc_lee = 1;
    int      saltos = 0, nuevas = 0, faltas = 0;   // Pulsos de SIWU# y \n escritos
    string   falta;
    reg      maneja = 0;
    reg [7:0] sale = 'x;
    realtime cambio = 0;
    bit      recupera = 0;                    // Los 49 ns de TXE# arriba después de una escritura
    assign d = maneja ? sale : 8'bz;
    initial begin rxf_n = 1; txe_n = 0; end
    function automatic void ver_lugar(); if (!recupera) txe_n = en_chip.size() >= ESPACIO; endfunction
    always @(d) cambio = $realtime;

    function automatic void mal(string que); faltas++; if (falta == "") falta = $sformatf("%s (%0t)", que, $time); endfunction
    always @(negedge rd_n or negedge wr_n) if (!rd_n && !wr_n) mal("RD# y WR# bajos a la vez");

    initial forever begin                     // Lectura: RXF# bajo mientras la PC mandó algo
        realtime t;
        wait (de_pc.size() > 0);
        rxf_n = 0;
        @(negedge rd_n); t = $realtime;
        sale = 'x; maneja = 1;
        #14 sale = de_pc.pop_front();
        @(posedge rd_n);
        if ($realtime - t < 30) mal($sformatf("RD# bajo %0.1f ns", $realtime - t));
        #5 maneja = 0; sale = 'x;
        #9 rxf_n = 1;
        #49;
    end

    initial forever begin                     // Escritura: TXE# bajo mientras cabe algo
        realtime t;
        byte b;
        @(negedge wr_n);
        if (wr_n !== 1'b0) continue;
        t = $realtime;
        if (txe_n) mal("escribió con TXE# alto");
        if (t - cambio < 5 || $isunknown(d)) mal($sformatf("el dato cambió %0.1f ns antes de bajar WR#", t - cambio));
        @(posedge wr_n);
        if ($realtime - t < 30) mal($sformatf("WR# bajo %0.1f ns", $realtime - t));
        if (cambio > t) mal("el dato cambió con WR# bajo");
        b = d;
        if (en_chip.size() < ESPACIO) en_chip.push_back(b);
        if (b == 8'h0A) nuevas++;
        t = $realtime;
        #5 if (cambio > t || d !== b) mal("el dato no se quedó 5 ns después de subir WR#");
        #9 txe_n = 1; recupera = 1;
        #49 recupera = 0; ver_lugar();
    end

    always begin                              // La PC saca lo que hay en el chip
        wait (pc_lee && en_chip.size() > 0);
        #200;
        if (pc_lee && en_chip.size() > 0) begin a_pc.push_back(en_chip.pop_front()); ver_lugar(); end
    end

    always @(negedge siwu_n) begin
        automatic realtime t = $realtime;
        @(posedge siwu_n);
        if ($realtime - t < 30) mal($sformatf("SIWU# bajo %0.1f ns", $realtime - t));
        if (nuevas != saltos + 1) mal($sformatf("SIWU# bajó sin un \\n nuevo (%0d \\n, %0d pulsos antes)", nuevas, saltos));
        saltos++;
    end

    function automatic string recibido();     // Lo que la PC ya leyó
        string s = "";
        foreach (a_pc[i]) s = {s, string'(a_pc[i])};
        return s;
    endfunction
endmodule
`endif
