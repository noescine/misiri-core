// -----------------------------------------------------------------------------
// ddr3: lo que hace la MIG (el controlador de DDR3 de Xilinx) vista desde su interfaz de usuario,
// para simular sin ella. Tiene sus mismos puertos; los de la memoria no hacen nada.
// - ui_clk es sys_clk_i entre 2. Después de sys_rst, ui_clk_sync_rst baja y, más tarde,
//   init_calib_complete sube.
// - app_rdy y app_wdf_rdy bajan al azar, y a veces app_rdy se queda abajo hasta 120 ciclos, como
//   cuando la memoria se refresca; con largas, además, 2000 de cada 4000, para llenar las colas
//   de quien escribe.
// - Una escritura junta la orden y el dato en el orden en que llegan, sin importar cuál llegue
//   primero. Las lecturas contestan en orden, LATENCIA ciclos o más después de aceptadas.
// - Guarda palabras de 16 bytes en mem, por app_addr / 8. Lo que nunca se escribió se lee 0.
// -----------------------------------------------------------------------------
`ifndef DDR3_SVH
`define DDR3_SVH
module ddr3 #(parameter LATENCIA = 22, CALIBRAR = 300) (
    inout  wire [15:0]  ddr3_dq,
    inout  wire [1:0]   ddr3_dqs_n,
    inout  wire [1:0]   ddr3_dqs_p,
    output wire [13:0]  ddr3_addr,
    output wire [2:0]   ddr3_ba,
    output wire         ddr3_ras_n,
    output wire         ddr3_cas_n,
    output wire         ddr3_we_n,
    output wire         ddr3_reset_n,
    output wire [0:0]   ddr3_ck_p,
    output wire [0:0]   ddr3_ck_n,
    output wire [0:0]   ddr3_cke,
    output wire [0:0]   ddr3_cs_n,
    output wire [1:0]   ddr3_dm,
    output wire [0:0]   ddr3_odt,
    input  wire         sys_clk_i,
    input  wire [27:0]  app_addr,
    input  wire [2:0]   app_cmd,
    input  wire         app_en,
    input  wire [127:0] app_wdf_data,
    input  wire         app_wdf_end,
    input  wire [15:0]  app_wdf_mask,
    input  wire         app_wdf_wren,
    output reg  [127:0] app_rd_data,
    output wire         app_rd_data_end,
    output reg          app_rd_data_valid,
    output reg          app_rdy,
    output reg          app_wdf_rdy,
    input  wire         app_sr_req,
    input  wire         app_ref_req,
    input  wire         app_zq_req,
    output wire         app_sr_active,
    output wire         app_ref_ack,
    output wire         app_zq_ack,
    output reg          ui_clk,
    output reg          ui_clk_sync_rst,
    output reg          init_calib_complete,
    output wire [11:0]  device_temp,
    input  wire         sys_rst              // En 0 la reinicia
);
    assign ddr3_dq = 'z;  assign ddr3_dqs_n = 'z;  assign ddr3_dqs_p = 'z;
    assign ddr3_addr = 0; assign ddr3_ba = 0; assign ddr3_ras_n = 1; assign ddr3_cas_n = 1;
    assign ddr3_we_n = 1; assign ddr3_reset_n = 0; assign ddr3_ck_p = 0; assign ddr3_ck_n = 1;
    assign ddr3_cke = 0;  assign ddr3_cs_n = 1; assign ddr3_dm = 0; assign ddr3_odt = 0;
    assign app_rd_data_end = app_rd_data_valid;
    assign app_sr_active = 0; assign app_ref_ack = 0; assign app_zq_ack = 0;
    assign device_temp = 0;

    logic [127:0] mem [bit [24:0]];
    int escrituras = 0, lecturas = 0, faltas = 0;
    bit lenta = 1;                           // Con 0, siempre lista
    bit largas = 0;                          // Con 1, también se detiene miles de ciclos
    string falta;
    function automatic void mal(string que); faltas++; if (falta == "") falta = que; endfunction

    initial begin ui_clk = 0; ui_clk_sync_rst = 1; init_calib_complete = 0; app_rdy = 0; app_wdf_rdy = 0;
                  app_rd_data_valid = 0; app_rd_data = 0; end
    always @(posedge sys_clk_i) ui_clk <= ~ui_clk;

    int desde_reset = 0, pausa = 0;
    bit [24:0] ordenes [$];                  // Escrituras con orden y sin dato
    logic [127:0] datos [$];
    logic [15:0]  mascaras [$];
    bit [24:0] leer [$];
    int        cuando [$];
    int        ciclo = 0;

    task automatic juntar;
        while (ordenes.size() > 0 && datos.size() > 0) begin
            bit [24:0] a = ordenes.pop_front();
            logic [127:0] d = datos.pop_front(), v = mem.exists(a) ? mem[a] : '0;
            logic [15:0] m = mascaras.pop_front();
            for (int b = 0; b < 16; b++) if (!m[b]) v[8 * b +: 8] = d[8 * b +: 8];
            mem[a] = v;
            escrituras++;
        end
    endtask

    always @(posedge ui_clk) begin
        ciclo++;
        if (!sys_rst) begin
            desde_reset = 0;
            ui_clk_sync_rst <= 1;
            init_calib_complete <= 0;
            app_rdy <= 0;
            app_wdf_rdy <= 0;
            app_rd_data_valid <= 0;
            ordenes.delete(); datos.delete(); mascaras.delete(); leer.delete(); cuando.delete();
        end else begin
            desde_reset++;
            ui_clk_sync_rst <= desde_reset < 10;
            init_calib_complete <= desde_reset >= CALIBRAR;
            if (init_calib_complete) begin
                // Lo que se aceptó en este flanco
                if (app_en && app_rdy) begin
                    if (app_cmd == 3'b000) ordenes.push_back(app_addr[27:3]);
                    else if (app_cmd == 3'b001) begin
                        leer.push_back(app_addr[27:3]);
                        cuando.push_back(ciclo + LATENCIA + (lenta ? $urandom % 4 : 0));
                    end else mal($sformatf("orden %b", app_cmd));
                    if (app_addr[2:0] != 0) mal($sformatf("dirección %h sin alinear", app_addr));
                end
                if (app_wdf_wren && app_wdf_rdy) begin
                    if (!app_wdf_end) mal("dato sin app_wdf_end");
                    datos.push_back(app_wdf_data);
                    mascaras.push_back(app_wdf_mask);
                end
                juntar();
                // Lo que se acepta en el siguiente
                if (pausa > 0) pausa--;
                else if (largas && ciclo % 4000 == 0) pausa = 2000;
                else if (lenta && $urandom % 4000 == 0) pausa = 20 + $urandom % 100;
                app_rdy     <= pausa == 0 && (!lenta || $urandom % 10 < 7);
                app_wdf_rdy <= !lenta || $urandom % 10 < 8;
                if (cuando.size() > 0 && cuando[0] <= ciclo && (!lenta || $urandom % 8 != 0)) begin
                    automatic bit [24:0] a = leer.pop_front();
                    void'(cuando.pop_front());
                    app_rd_data <= mem.exists(a) ? mem[a] : '0;
                    app_rd_data_valid <= 1;
                    lecturas++;
                end else begin
                    app_rd_data_valid <= 0;
                    app_rd_data <= 'x;
                end
            end
        end
    end
endmodule
`endif
