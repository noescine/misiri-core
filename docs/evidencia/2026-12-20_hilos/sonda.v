// Sonda de timing: el nucleo (HILOS = 1) o la prueba de concepto (2 y 3) con 4 KiB de IMEM y
// 1 KiB de DMEM. La IMEM se escribe desde fuera para que la sintesis no optimice el programa.
// HILOS = 1: las dos en LUTRAM, lectura en el mismo ciclo. 2: IMEM en BRAM. 3: las dos en BRAM.
module sonda #(parameter HILOS = 1, parameter REG_LUTRAM = 0)(input clk, input rst_n_i, input si, output reg so);
  reg [1:0]  rs; always @(posedge clk) rs <= {rs[0], rst_n_i}; wire rst_n = rs[1];
  reg [42:0] sh; always @(posedge clk) sh <= {sh[41:0], si};
  wire [31:0] ia, da, dw; wire [3:0] we; wire [1:0] ih, dh; wire dq;
  wire [31:0] ir, dr;
  wire [7:0]  x = da[9:2];
  genvar g;
  generate
    if (HILOS == 1) begin : mi
      (* ram_style = "distributed" *) reg [31:0] im [0:1023];
      always @(posedge clk) if (sh[42]) im[sh[41:32]] <= sh[31:0];
      assign ir = im[ia[11:2]];
    end else begin : mi
      (* ram_style = "block" *) reg [31:0] im [0:1023]; reg [31:0] q;
      always @(posedge clk) begin if (sh[42]) im[sh[41:32]] <= sh[31:0]; q <= im[ia[11:2]]; end
      assign ir = q;
    end
    if (HILOS < 3) begin : md
      for (g = 0; g < 4; g = g + 1) begin : b
        (* ram_style = "distributed" *) reg [7:0] d [0:255];
        always @(posedge clk) if (we[g]) d[x] <= dw[8*g +: 8];
        assign dr[8*g +: 8] = d[x];
      end
    end else begin : md
      (* ram_style = "block" *) reg [31:0] d [0:255]; reg [31:0] q; integer i;
      always @(posedge clk) begin
        for (i = 0; i < 4; i = i + 1) if (we[i]) d[x][8*i +: 8] <= dw[8*i +: 8];
        q <= d[x];
      end
      assign dr = q;
    end
    if (HILOS == 1) begin : n
      misiri_top u (.clk(clk), .rst_n(rst_n), .core_enable(1'b1), .i_addr(ia), .i_req(), .i_rdata(ir), .d_addr(da),
        .d_wdata(dw), .d_we(we), .d_req(dq), .d_rdata(dr), .irq_vect(8'd0), .irq_ack(), .dbg_pc());
    end else begin : n
      misiri_hilos #(.HILOS(HILOS), .REG_LUTRAM(REG_LUTRAM)) u (.clk(clk), .rst_n(rst_n), .i_addr(ia), .i_hilo(ih),
        .i_rdata(ir), .d_addr(da), .d_hilo(dh), .d_wdata(dw), .d_we(we), .d_req(dq), .d_rdata(dr), .fin_valido(), .fin_hilo());
    end
  endgenerate
  reg [31:0] q1, q2, q3;
  always @(posedge clk) begin q1 <= dw; q2 <= ia; q3 <= da; so <= ^{q1, q2, q3}; end
endmodule
