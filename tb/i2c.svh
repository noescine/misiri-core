// -----------------------------------------------------------------------------
// i2c_esclavo: un aparato de I2C visto desde sus dos líneas. Con PAGINA en 16 es una EEPROM 24LC04 (512
// bytes, dos direcciones seguidas) y con PAGINA en 0, un sensor LM75 con sus registros de solo lectura.
// Con estira en 1 sostiene SCL abajo 3 µs después de cada byte. Anota en faltas lo que no cumple los
// tiempos del modo que se le diga (rapido: 400 kHz; si no, 100 kHz) o que SDA cambie con SCL arriba.
// -----------------------------------------------------------------------------
`ifndef I2C_SVH
`define I2C_SVH
module i2c_esclavo #(parameter [6:0] DIRECCION = 7'h50, parameter int PAGINA = 16) (
    inout wire scl, inout wire sda
);
    byte     mem [0:511];
    bit      rapido = 0, estira = 0, grabando = 0;
    int      faltas = 0, inicios = 0, finales = 0;
    string   falta;
    reg      baja_sda = 0, baja_scl = 0;
    assign sda = baja_sda ? 1'b0 : 1'bz;
    assign scl = baja_scl ? 1'b0 : 1'bz;
    initial foreach (mem[k]) mem[k] = byte'($urandom());

    function automatic void mal(string que); faltas++; if (falta == "") falta = $sformatf("%s (%0t)", que, $time); endfunction
    realtime sube_scl = 0, baja = 0, inicio = 0, fin = 0, cambia = 0;
    bit      libre = 1, primero = 0;          // libre: nadie usa las líneas
    bit      muestra;                         // SDA mientras SCL está arriba
    int      n;                               // Bits que van del byte
    bit [8:0] apunta;                         // Dirección de la memoria
    bit [7:0] llega, sale;
    enum {NADA, CUAL, LUGAR, ESCRIBE, LEE} toca = NADA;
    bit [7:0] pendientes[$];                  // Lo que se graba al llegar el final

    always @(posedge scl) begin
        sube_scl = $realtime;
        if (!libre && sube_scl - baja < (rapido ? 1300 : 4700)) mal($sformatf("SCL abajo %0.0f ns", sube_scl - baja));
        if (!libre && sube_scl - cambia < (rapido ? 100 : 250)) mal("SDA cambió justo antes de SCL");
    end
    always @(sda) begin
        if (scl === 1'b1 && sda === 1'b0) begin                     // Inicio
            if ($realtime - (libre ? fin : sube_scl) < (rapido ? (libre ? 1300 : 600) : 4700)) mal("inicio antes de tiempo");
            inicio = $realtime; inicios++; libre = 0; n = 0; toca = CUAL; primero = 1; pendientes.delete();
        end else if (scl === 1'b1 && sda === 1'b1 && !libre) begin  // Final
            if ($realtime - sube_scl < (rapido ? 600 : 4000)) mal("final antes de tiempo");
            fin = $realtime; finales++; libre = 1; toca = NADA;
            if (pendientes.size() > 0) begin
                foreach (pendientes[k]) mem[{apunta[8:4], 4'(apunta[3:0] + k)}] = pendientes[k];   // Da la vuelta en la página
                grabando = 1;
                fork begin #150000 grabando = 0; end join_none      // 5 ms en el chip: aquí, 150 µs
            end
        end
        cambia = $realtime;
    end
    always @(negedge scl) begin
        baja = $realtime;
        if (primero && baja - inicio < (rapido ? 600 : 4000)) mal("SCL bajó muy pronto después del inicio");
        else if (!primero && !libre && baja - sube_scl < (rapido ? 600 : 4000)) mal($sformatf("SCL arriba %0.0f ns", baja - sube_scl));
        if (primero) primero = 0;
        else if (!libre) begin
            // n va de 1 a 8 con los bits y 9 es la contestación: aquí termina el pulso número n
            n++;
            if (n <= 8) begin
                if (toca != LEE) llega = {llega[6:0], muestra};
            end
            if (n == 8) case (toca)                                 // Contesta lo que fue para él
                CUAL: begin
                    if ((PAGINA != 0 ? llega[7:2] == DIRECCION[6:1] : llega[7:1] == DIRECCION) && !grabando) begin
                        if (PAGINA != 0) apunta[8] = llega[1];
                        baja_sda <= #300 1;
                    end else toca = NADA;
                end
                LUGAR, ESCRIBE: baja_sda <= #300 1;
                LEE: baja_sda <= #300 0;                            // El que lee contesta
                default: ;
            endcase
            if (n == 9) begin
                n = 0;
                baja_sda <= #300 0;
                case (toca)
                    CUAL:    toca = llega[0] ? LEE : LUGAR;
                    LUGAR:   begin apunta[7:0] = PAGINA != 0 ? llega : 8'(2 * llega); toca = ESCRIBE; end
                    ESCRIBE: pendientes.push_back(llega);
                    LEE:     if (muestra) toca = NADA;              // El último: no quiso más
                    default: ;
                endcase
                if (toca == LEE) begin sale = mem[apunta]; apunta = PAGINA != 0 ? apunta + 1 : {apunta[8:1], ~apunta[0]}; end
                if (estira) begin baja_scl = 1; fork begin #3000 baja_scl = 0; end join_none end
            end
            if (toca == LEE && n < 8) baja_sda <= #300 ~sale[7 - n];
        end
    end
    always @(posedge scl) muestra <= #50 sda !== 1'b0;
endmodule
`endif
