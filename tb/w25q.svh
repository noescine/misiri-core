// -----------------------------------------------------------------------------
// w25q: lo que hace una memoria flash W25Q de Winbond vista desde sus pines, escrito a partir
// de su hoja de datos. Guarda BYTES, una potencia de 2; las direcciones mayores dan la vuelta.
//
// Solo obedece las órdenes que usa este repo: 03 leer, 02 grabar una página, 20 borrar un sector,
// 05 leer el estado, 06 y 04 permitir y prohibir escrituras, y 9F identificarse. Borrar deja unos;
// grabar solo puede pasar unos a ceros. Los tiempos de borrar y grabar están acortados.
// -----------------------------------------------------------------------------
`ifndef W25Q_SVH
`define W25Q_SVH
module w25q #(parameter BYTES = 65536, GRABAR = 2000, BORRAR = 5000) (      // Tiempos en ns
    input wire sck, input wire cs_n, input wire mosi, output reg miso
);
    byte unsigned mem [0:BYTES-1], pagina [0:255];
    bit        tocado [0:255];
    bit        permiso = 0;                              // WEL
    realtime   libre = 0, subio = 0, cambio = 0, bajo_sck = 0;
    int        n;                                        // Bits recibidos desde que bajó cs_n
    bit [7:0]  entra, orden, sale;
    bit [23:0] dir;
    int        ordenes [256], faltas = 0;                // Para las pruebas
    string     falta;

    function automatic void mal(string que); faltas++; if (falta == "") falta = que; endfunction
    wire ocupada = $realtime < libre;

    initial begin miso = 'z; foreach (mem[k]) mem[k] = 8'hff; end
    always @(mosi) cambio = $realtime;

    always @(negedge cs_n) begin
        if ($realtime - subio < 50 && subio != 0) mal("cs_n estuvo arriba menos de 50 ns");
        if (sck !== 0) mal("sck no estaba abajo al seleccionar");
        n = 0; orden = 0; foreach (tocado[k]) tocado[k] = 0;
    end

    always @(posedge sck) if (!cs_n) begin
        if (n == 0 && $realtime - bajo_sck < 5) mal("muy poco tiempo antes del primer bit");
        if ($realtime - cambio < 2 && n < 32) mal("mosi cambio junto con sck");
        entra = {entra[6:0], mosi};
        n++;
        if (n == 8) begin
            orden = ($realtime < libre && entra != 8'h05) ? 8'h00 : entra;     // Ocupada: solo el estado
            ordenes[orden]++;
        end
        if (n > 8 && n <= 32) dir = {dir[22:0], mosi};
        if (orden == 8'h02 && n > 32 && n % 8 == 0) begin                       // Da la vuelta en la página
            pagina[dir[7:0]] = entra; tocado[dir[7:0]] = 1; dir[7:0]++;
        end
    end

    always @(negedge sck) if (!cs_n && n % 8 == 0 && n >= 8) case (orden)
        8'h05: sale = {6'd0, permiso, ($realtime < libre)};
        8'h9F: sale = n == 8 ? 8'hEF : n == 16 ? 8'h40 : 8'h18;
        8'h03: if (n >= 32) begin sale = mem[dir % BYTES]; dir++; end
        default: sale = 8'hxx;
    endcase
    always @(negedge sck) if (!cs_n) begin
        miso <= #6 (orden inside {8'h05, 8'h9F, 8'h03}) ? sale[7 - n % 8] : 1'bz;
    end

    always @(posedge cs_n) begin
        subio = $realtime; miso <= #6 1'bz;
        case (orden)
            8'h06: permiso = 1;
            8'h04: permiso = 0;
            8'h02: if (permiso && n >= 40 && n % 8 == 0) begin
                foreach (pagina[k]) if (tocado[k]) mem[{dir[23:8], 8'(k)} % BYTES] &= pagina[k];
                permiso = 0; libre = $realtime + GRABAR;
            end
            8'h20: if (permiso && n == 32) begin
                for (int k = 0; k < 4096; k++) mem[{dir[23:12], 12'(k)} % BYTES] = 8'hff;
                permiso = 0; libre = $realtime + BORRAR;
            end
        endcase
    end
    always @(cs_n) bajo_sck = $realtime;
endmodule
`endif
