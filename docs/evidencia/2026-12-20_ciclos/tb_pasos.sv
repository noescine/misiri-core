`timescale 1ns/1ps
// Los valores del documento de arquitectura: cuatro instrucciones, senal por senal.
module tb_pasos;
 reg clk=0, rst_n=0; always #10 clk=~clk; reg [31:0] instr, mem; wire [31:0] ia,da,dw,pc; wire [3:0] we; wire dq;
 misiri_top #(.RESET_VECTOR(32'h8)) n(.clk(clk),.rst_n(rst_n),.core_enable(1'b1),.i_addr(ia),.i_req(),.i_rdata(instr),.d_addr(da),.d_wdata(dw),.d_we(we),.d_req(dq),.d_rdata(mem),.irq_vect(8'd0),.irq_ack(),.dbg_pc(pc));
 task paso(string s, input [31:0] i, input [4:0] ra, input [31:0] va, input [4:0] rb, input [31:0] vb, input [31:0] m, input [4:0] rd);
  instr=i; mem=m; @(negedge clk) rst_n=0; @(negedge clk) rst_n=1; n.u_regfile.regs[ra]=va; n.u_regfile.regs[rb]=vb; #5;
  $display("%s  instr=%h pc=%h", s, instr, pc);
  $display("  rs1=x%0d=%h rs2=x%0d=%h rd=x%0d imm=%h imm_B=%h", n.rs1,n.rs1_data,n.rs2,n.rs2_data,n.rd,n.imm_I,n.imm_B);
  $display("  alu_a_sel=%0d alu_src=%b alu_fn=%0d lsu_size=%b mem_signed=%b wb_sel=%b reg_write=%b is_load=%b is_store=%b is_branch=%b branch_type=%b",n.alu_a_sel,n.alu_src,n.alu_fn,n.lsu_size,n.mem_signed,n.wb_sel,n.reg_write,n.is_load,n.is_store,n.is_branch,n.branch_type);
  $display("  alu: a=%h b=%h -> %h  zero=%b neg=%b carry=%b ovf=%b  branch_taken=%b", n.alu_a,n.alu_b,n.alu_result,n.flag_zero,n.flag_neg,n.flag_carry,n.flag_ovf,n.branch_taken);
  $display("  bus: d_req=%b d_addr=%h d_we=%b d_wdata=%h d_rdata=%h  rd_data=%h pc_next=%h", dq,da,we,dw,mem,n.rd_data,n.pc_next);
  @(posedge clk) #1 $display("  tras el flanco: pc=%h x%0d=%h", pc, rd, n.u_regfile.regs[rd]);
 endtask
 initial begin
  paso("add x3, x1, x2",32'h002081b3,1,5,2,10,32'h0,3);
  paso("lb x5, 3(x6)",32'h00330283,6,32'h2000,0,0,32'h80ff7f01,5);
  paso("sh x7, 2(x6)",32'h00731123,6,32'h2000,7,32'h1234abcd,32'h0,7);
  paso("blt x8, x9, +16",32'h00944863,8,-3,9,5,32'h0,0);
  $finish; end
endmodule
