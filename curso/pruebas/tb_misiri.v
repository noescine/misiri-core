`timescale 1ns / 1ps
// Corre un programa en MISIRI, con el Verilog de rtl/, y dice qué hizo cada instrucción y cuántos ciclos tardó. Lo usa
// probar.py misiri. Mira adentro, así que depende de los nombres de misiri_top. Acaba en un salto a sí mismo o en 300
module tb_misiri;
    reg          clk = 0, rst_n = 0;
    wire [27:2]  x_addr;
    wire [31:0]  x_wdata;
    wire [3:0]   x_we;
    wire         x_req;
    misiri_soc u (.clk(clk), .rst_n(rst_n), .core_enable(1'b1), .carga_we(1'b0), .carga_indice(13'd0), .carga_dato(32'd0),
                  .irq_vect(7'd0), .irq_ack(), .x_addr(x_addr), .x_wdata(x_wdata), .x_we(x_we), .x_req(x_req), .x_rdata(32'd0),
                  .x_ready(1'b1), .x_firme(1'b0), .flash_sck(), .flash_cs_n(), .flash_mosi(), .flash_miso(1'b1));
    always #5 clk = ~clk;

    reg [2047:0] programa;
    reg [31:0]   aqui = 32'hx;
    integer      n = 0, ciclos = 0, total = 0;
    initial begin
        if ($value$plusargs("programa=%s", programa)) $readmemh(programa, u.u_memory_controller.u_imem.mem);
        $display("pc    código    ciclos  qué pasó");
        repeat (4) @(negedge clk);
        rst_n = 1;
    end

    // Justo antes de cada subida: lo que se ve aquí es lo que se va a guardar
    always @(negedge clk) #4 if (rst_n && u.u_core.valid) begin
        ciclos = ciclos + 1; total = total + 1;
        if (u.u_core.advance) begin
            aqui = {u.u_core.pc, 2'b00};
            $write("%h  %h  %0d       ", aqui[15:0], u.u_core.i_rdata, ciclos);
            if (u.u_core.trap)                              $write("TRAMPA: causa %0d, dato %h", u.u_core.cause, u.u_core.tval);
            else if (|u.u_core.d_we)                        $write("escribe %h en la dirección %h", u.u_core.d_wdata, {u.u_core.d_addr, 2'b00});
            else if (u.u_core.reg_write && u.u_core.rd != 0) $write("x%0d = %h", u.u_core.rd, u.u_core.rd_data);
            else if (u.u_core.pc_next == u.u_core.pc)       $write("se queda aquí");
            else if (u.u_core.pc_next == u.u_core.pc + 1)   $write("sigue");
            else                                            $write("salta a %h", {u.u_core.pc_next[15:2], 2'b00});
            $display("");
            n = n + 1; ciclos = 0;
            if (n == 300 || u.u_core.trap || u.u_core.pc_next == u.u_core.pc) begin
                $display("%0d instrucciones en %0d ciclos", n, total);
                $finish(0);
            end
        end
    end
endmodule
