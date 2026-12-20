// Sonda de timing: nucleo corregido + IMEM 1024x32 y DMEM 256x32 en LUTRAM con lectura combinacional.
// La IMEM se puede escribir desde fuera para que la sintesis no optimice el programa.
module fpga_probe(input clk, input rst_n_i, input si, output reg so);
  reg [1:0] rs; always @(posedge clk) rs <= {rs[0],rst_n_i}; wire rst_n = rs[1];
  reg [42:0] sh; always @(posedge clk) sh <= {sh[41:0],si};
  wire [31:0] ia, da, dw, pc; wire [3:0] we; wire dq;
  (* ram_style="distributed" *) reg [31:0] im [0:1023];
  always @(posedge clk) if (sh[42]) im[sh[41:32]] <= sh[31:0];
  wire [31:0] ir = im[ia[11:2]];
  (* ram_style="distributed" *) reg [7:0] d0[0:255], d1[0:255], d2[0:255], d3[0:255];
  wire [7:0] x = da[9:2];
  always @(posedge clk) begin if (we[0]) d0[x]<=dw[7:0]; if (we[1]) d1[x]<=dw[15:8]; if (we[2]) d2[x]<=dw[23:16]; if (we[3]) d3[x]<=dw[31:24]; end
  misiri_top core(.clk(clk),.rst_n(rst_n),.core_enable(1'b1),.boot_pc(32'd0),.i_addr(ia),.i_req(),.i_rdata(ir),
    .d_addr(da),.d_wdata(dw),.d_we(we),.d_req(dq),.d_rdata({d3[x],d2[x],d1[x],d0[x]}),.irq_vect(8'd0),.irq_ack(),.dbg_pc(pc));
  reg [31:0] q; always @(posedge clk) begin q <= dw ^ pc ^ da; so <= ^q; end
endmodule
