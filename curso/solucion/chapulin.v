`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// chapulin: un procesador de 4 bits, con 16 registros y programas de hasta 256 instrucciones de 12 bits.
//
// Cada instrucción tarda un ciclo: mientras el reloj está quieto, pc pide la instrucción, decode la entiende, regfile entrega
// los operandos y la ALU hace la cuenta. En el flanco de subida se guarda todo a la vez.
// -----------------------------------------------------------------------------
module chapulin (
    input  wire        clk,
    input  wire        rst_n,
    output wire [7:0]  pc,             // Dirección de la instrucción que quiere
    input  wire [11:0] instr,          // La instrucción
    output wire [3:0]  port,           // Qué entrada o salida usa
    input  wire [3:0]  in_data,
    output wire [3:0]  out_data,
    output wire        out_en          // 1: out_data va a la salida port
);
    wire [3:0] rd = instr[7:4];
    wire [3:0] rs = instr[3:0];
    reg        c, z;                   // Acarreo, y si el último resultado fue 0

    // ---- Control
    wire [2:0] alu_op;
    wire       alu_src, reg_write, c_write, in_en, jump, call, ret;
    decode u_decode (
        .op(instr[11:8]), .n(instr[3:0]), .c(c), .z(z), .alu_op(alu_op), .alu_src(alu_src), .reg_write(reg_write),
        .c_write(c_write), .in_en(in_en), .out_en(out_en), .jump(jump), .call(call), .ret(ret)
    );

    // ---- Qué instrucción sigue
    pc u_pc (.clk(clk), .rst_n(rst_n), .jump(jump), .call(call), .ret(ret), .target(instr[7:0]), .pc(pc));

    // ---- Los datos: registros, ALU y de regreso
    wire [3:0] rd_data, rs_data, result;
    regfile u_regfile (
        .clk(clk), .rd(rd), .rs(rs), .rd_data(rd_data), .rs_data(rs_data), .reg_write(reg_write), .result(result)
    );
    wire [3:0] b = in_en ? in_data : alu_src ? rs : rs_data;
    wire       c_next;
    alu u_alu (.a(rd_data), .b(b), .c(c), .alu_op(alu_op), .result(result), .c_next(c_next));

    always @(posedge clk) begin
        if (c_write)   c <= c_next;
        if (reg_write) z <= (result == 4'd0);
    end

    // ---- Afuera
    assign port     = out_en ? rd : rs;
    assign out_data = rs_data;
endmodule
