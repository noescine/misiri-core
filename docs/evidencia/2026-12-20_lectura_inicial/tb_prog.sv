`timescale 1ns/1ps
// (A) programa de IMEM.v leido en el mismo ciclo; (B) imem real (lectura registrada); (C) memory_controller
module tb_prog;
  reg clk=0, rst_n=0; always #5 clk=~clk;
  wire [31:0] pa, pb, rb; integer c;
  imem ra(.clk(clk),.addr(32'd0),.rdata());
  imem rbm(.clk(clk),.addr(pb),.rdata(rb));
  misiri_top A(.clk(clk),.rst_n(rst_n),.core_enable(1'b1),.boot_pc(32'd0),.i_addr(pa),.i_rdata(ra.mem[pa[11:2]]),.d_rdata(32'd0),.irq_vect(8'd0));
  misiri_top B(.clk(clk),.rst_n(rst_n),.core_enable(1'b1),.boot_pc(32'd0),.i_addr(pb),.i_rdata(rb),.d_rdata(32'd0),.irq_vect(8'd0));
  reg [31:0] ad=32'h2000, wd=32'hDEADBEEF; reg rd=0, wr=0; wire [31:0] q;
  memory_controller mc(.clk(clk),.addr(ad),.wdata(wd),.mem_read(rd),.mem_write(wr),.size(2'b10),.rdata(q));
  initial begin
    repeat(2) @(negedge clk); rst_n=1;
    $display("ciclo  A:pc      A:instr   | B:pc      B:instr (imem registrada)");
    for (c=0;c<14;c=c+1) begin #1 $display("%3d    %08h  %08h  | %08h  %08h",c,pa,ra.mem[pa[11:2]],pb,rb); @(negedge clk); end
    $display("A: x1=%0d x2=%0d x3=%0d x4=%0d x5=%0d x6=%0d x7=%0d x8=%0d (README: 5 10 15 -3 1 0 2 2)",
      A.u_regfile.regs[1],A.u_regfile.regs[2],A.u_regfile.regs[3],$signed(A.u_regfile.regs[4]),A.u_regfile.regs[5],A.u_regfile.regs[6],A.u_regfile.regs[7],A.u_regfile.regs[8]);
    wr=1; @(negedge clk); wr=0; rd=1; repeat(4) @(negedge clk);
    $display("memory_controller: SW 0x2000 = DEADBEEF; en la dmem queda %08h; LW devuelve %08h", mc.u_dmem.mem[0], q);
    $finish;
  end
endmodule
