module pc_reg #(
    parameter RESET_VECTOR = 32'h00000000
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        pc_en,
    input  wire [31:0] pc_next,
    output reg  [31:0] pc
);
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n)
            pc <= RESET_VECTOR;   // constante: cargar un puerto aqui infiere latches
        else if (pc_en)
            pc <= pc_next;
    end
endmodule