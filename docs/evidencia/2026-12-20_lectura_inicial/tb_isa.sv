`timescale 1ns/1ps
// Prueba instruccion por instruccion de misiri_top contra un modelo de referencia RV32I.
// El testbench entrega i_rdata y d_rdata en el mismo ciclo (contrato monociclo).
module tb_isa;
  localparam N = 500;            // vectores por instruccion
  reg clk = 0, rst_n = 0, en = 1;
  always #5 clk = ~clk;
  reg  [31:0] boot = 32'h100, instr = 32'h13, mword = 0;
  wire [31:0] i_addr, d_addr, d_wdata, dbg_pc; wire i_req, d_req, irq_ack; wire [3:0] d_we;
  misiri_top dut(.clk(clk),.rst_n(rst_n),.core_enable(en),.boot_pc(boot),
    .i_addr(i_addr),.i_req(i_req),.i_rdata(instr),
    .d_addr(d_addr),.d_wdata(d_wdata),.d_we(d_we),.d_req(d_req),.d_rdata(mword),
    .irq_vect(8'd0),.irq_ack(irq_ack),.dbg_pc(dbg_pc));

  string nm [0:39] = '{"LUI","AUIPC","JAL","JALR","BEQ","BNE","BLT","BGE","BLTU","BGEU",
    "LB","LH","LW","LBU","LHU","SB","SH","SW","ADDI","SLTI","SLTIU","XORI","ORI","ANDI",
    "SLLI","SRLI","SRAI","ADD","SUB","SLL","SLT","SLTU","XOR","SRL","SRA","OR","AND",
    "FENCE","ECALL","EBREAK"};
  reg [31:0] x [0:31];
  integer k, n, j, bad_rd, bad_pc, bad_mem, ok_tot, f;
  reg [31:0] imm, a, b, e_rd, e_pc, e_addr, e_wd, pc, got; reg [4:0] rs1, rs2, rd; reg wr, st; reg [3:0] e_we;
  string ej; reg stuck_only;

  function [31:0] rnd32(); // mezcla valores de borde y aleatorios
    case ($urandom_range(0,7))
      0: rnd32 = 32'h0; 1: rnd32 = 32'h80000000; 2: rnd32 = 32'h7fffffff; 3: rnd32 = 32'hffffffff;
      4: rnd32 = $urandom_range(0,8); default: rnd32 = $urandom();
    endcase
  endfunction

  task one(input integer k);
    reg [2:0] f3; reg [11:0] i12; reg [12:0] b13; reg [20:0] j21; reg [19:0] u20; reg [4:0] sh; reg [1:0] lo; reg [31:0] w;
    begin
      rs1=$urandom_range(0,31); rs2=$urandom_range(0,31); rd=$urandom_range(0,31);
      for (j=0;j<32;j=j+1) begin x[j] = j==0 ? 0 : rnd32(); end
      if ($urandom_range(0,3)==0) x[rs2] = x[rs1]; x[0]=0;
      i12=$urandom(); b13=$urandom(); b13[1:0]=0; j21=$urandom(); j21[1:0]=0; u20=$urandom(); sh=$urandom();
      a=x[rs1]; b=x[rs2]; mword=$urandom(); pc=boot; wr=1; st=0; e_rd=0; e_pc=pc+4; e_we=0; e_addr=0; e_wd=0;
      if (k>=10 && k<=17) begin // alinear la direccion
        lo = (k==10||k==13||k==15) ? 2'b11 : (k==11||k==14||k==16) ? 2'b10 : 2'b00;
        i12[1:0] = (($urandom() & lo) - a[1:0]);
      end
      if ((k==3||(k>=10&&k<=23)) && $urandom_range(0,3)==0) begin x[rs1]=0; a=0; b=x[rs2]; i12=0; end // caso cero
      imm = {{20{i12[11]}},i12}; e_addr = a+imm;
      case (k)
        0: begin instr={u20,rd,7'h37}; e_rd={u20,12'd0}; end
        1: begin instr={u20,rd,7'h17}; e_rd=pc+{u20,12'd0}; end
        2: begin instr={j21[20],j21[10:1],j21[11],j21[19:12],rd,7'h6f}; e_rd=pc+4; e_pc=pc+{{11{j21[20]}},j21}; end
        3: begin instr={i12,rs1,3'b0,rd,7'h67}; e_rd=pc+4; e_pc=(a+imm)&~32'd1; end
        4,5,6,7,8,9: begin f3 = k==4?0:k==5?1:k-2; wr=0;
            instr={b13[12],b13[10:5],rs2,rs1,f3,b13[4:1],b13[11],7'h63};
            if (k==4?(a==b):k==5?(a!=b):k==6?($signed(a)<$signed(b)):k==7?($signed(a)>=$signed(b)):k==8?(a<b):(a>=b))
              e_pc=pc+{{19{b13[12]}},b13}; end
        10,11,12,13,14: begin f3 = k<=12 ? k-10 : k-9; instr={i12,rs1,f3,rd,7'h03}; w = mword >> {e_addr[1:0],3'b0};
            e_rd = k==10?{{24{w[7]}},w[7:0]}:k==11?{{16{w[15]}},w[15:0]}:k==12?mword:k==13?{24'd0,w[7:0]}:{16'd0,w[15:0]}; end
        15,16,17: begin f3=k-15; instr={i12[11:5],rs2,rs1,f3,i12[4:0],7'h23}; wr=0; st=1;
            e_we = k==15?(4'b0001<<e_addr[1:0]):k==16?(4'b0011<<e_addr[1:0]):4'hf;
            e_wd = k==15?({24'd0,b[7:0]}<<{e_addr[1:0],3'b0}):k==16?({16'd0,b[15:0]}<<{e_addr[1:0],3'b0}):b; end
        18: begin instr={i12,rs1,3'd0,rd,7'h13}; e_rd=a+imm; end
        19: begin instr={i12,rs1,3'd2,rd,7'h13}; e_rd=$signed(a)<$signed(imm); end
        20: begin instr={i12,rs1,3'd3,rd,7'h13}; e_rd=a<imm; end
        21: begin instr={i12,rs1,3'd4,rd,7'h13}; e_rd=a^imm; end
        22: begin instr={i12,rs1,3'd6,rd,7'h13}; e_rd=a|imm; end
        23: begin instr={i12,rs1,3'd7,rd,7'h13}; e_rd=a&imm; end
        24: begin instr={7'h00,sh,rs1,3'd1,rd,7'h13}; e_rd=a<<sh; end
        25: begin instr={7'h00,sh,rs1,3'd5,rd,7'h13}; e_rd=a>>sh; end
        26: begin instr={7'h20,sh,rs1,3'd5,rd,7'h13}; e_rd=$signed(a)>>>sh; end
        27: begin instr={7'h00,rs2,rs1,3'd0,rd,7'h33}; e_rd=a+b; end
        28: begin instr={7'h20,rs2,rs1,3'd0,rd,7'h33}; e_rd=a-b; end
        29: begin instr={7'h00,rs2,rs1,3'd1,rd,7'h33}; e_rd=a<<b[4:0]; end
        30: begin instr={7'h00,rs2,rs1,3'd2,rd,7'h33}; e_rd=$signed(a)<$signed(b); end
        31: begin instr={7'h00,rs2,rs1,3'd3,rd,7'h33}; e_rd=a<b; end
        32: begin instr={7'h00,rs2,rs1,3'd4,rd,7'h33}; e_rd=a^b; end
        33: begin instr={7'h00,rs2,rs1,3'd5,rd,7'h33}; e_rd=a>>b[4:0]; end
        34: begin instr={7'h20,rs2,rs1,3'd5,rd,7'h33}; e_rd=$signed(a)>>>b[4:0]; end
        35: begin instr={7'h00,rs2,rs1,3'd6,rd,7'h33}; e_rd=a|b; end
        36: begin instr={7'h00,rs2,rs1,3'd7,rd,7'h33}; e_rd=a&b; end
        37: begin instr=32'h0ff0000f; wr=0; end
        38: begin instr=32'h00000073; wr=0; end
        39: begin instr=32'h00100073; wr=0; end
      endcase
      // reset, cargar registros, un solo flanco
      @(negedge clk); rst_n=0; @(negedge clk); rst_n=1;
      for (j=1;j<32;j=j+1) dut.u_regfile.regs[j] = x[j];
      #4;
      if (st ? (d_we!==e_we || d_addr!==e_addr || !d_req ||
                ((d_wdata ^ e_wd) & {{8{e_we[3]}},{8{e_we[2]}},{8{e_we[1]}},{8{e_we[0]}}})!==0)
             : (d_we!==0 || (d_req !== (k>=10&&k<=14)))) bad_mem=bad_mem+1;
      @(posedge clk); #1;
      got = dut.u_regfile.regs[rd];
      for (j=0;j<32;j=j+1) if (dut.u_regfile.regs[j] !== ((wr && j==rd && rd!=0) ? e_rd : x[j])) begin
        bad_rd=bad_rd+1;
        if (ej=="") ej=$sformatf("instr=%08h rs1=%08h rs2=%08h: rd=%08h, debe ser %08h",instr,a,b,got,e_rd);
        j=32; end
      if (dbg_pc !== e_pc) begin bad_pc=bad_pc+1; if (dbg_pc!==pc) stuck_only=0;
        if (ej=="") ej=$sformatf("instr=%08h rs1=%08h rs2=%08h: pc %08h -> %08h, debe ser %08h",instr,a,b,pc,dbg_pc,e_pc); end
    end
  endtask

  initial begin
    ok_tot=0;
    $display("instr    vectores  mal_rd  mal_pc  mal_mem  primer fallo");
    for (k=0;k<40;k=k+1) begin
      bad_rd=0; bad_pc=0; bad_mem=0; ej=""; stuck_only=1;
      for (n=0;n<N;n=n+1) one(k);
      if (bad_rd+bad_pc+bad_mem==0) ok_tot=ok_tot+1;
      $display("%-8s %6d  %6d  %6d  %6d   %s%s",nm[k],N,bad_rd,bad_pc,bad_mem,ej,(bad_pc>0&&stuck_only)?" [PC detenido]":"");
    end
    $display("Instrucciones sin fallos: %0d de 40",ok_tot);
    // core_enable = 0 no debe cambiar el estado
    @(negedge clk); rst_n=0; @(negedge clk); rst_n=1; en=0; instr=32'h00108093; // ADDI x1,x1,1
    dut.u_regfile.regs[1]=32'd10; repeat(3) @(posedge clk); #1;
    $display("core_enable=0, ADDI x1,x1,1, 3 ciclos: pc=%08h x1=%0d (debe seguir en 10)",dbg_pc,dut.u_regfile.regs[1]);
    $finish;
  end
endmodule
