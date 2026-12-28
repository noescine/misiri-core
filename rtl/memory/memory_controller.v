`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// memory_controller: conecta los dos buses del núcleo con las memorias, los periféricos y el
// bus externo.
//
// Los dos lados trabajan a la vez y nunca se estorban, porque cada uno usa un puerto
// distinto. En el flanco de subida que termina una instrucción, dmem escribe su dato y
// imem toma la dirección de la siguiente.
//
//   0x0000_0000   imem: programa y constantes; desde el bus de datos, solo lectura
//   0x1000_0000   dmem: datos
//   0x2000_0000   bus externo: los aparatos, 8 KiB, y desde 0x2800_0000 la imagen, 128 MiB que solo se escriben
//   0x3000_0000   flash: programa y constantes, solo lectura; 16 MiB. Ejecutar desde aquí cambia la
//                 última palabra de imem
//   0x4000_0000   periodo del temporizador        0x4000_0004   su cuenta, solo lectura
//   0x4000_0008   byte del SPI                    0x4000_000C   bit 0: seleccionar la flash
//
// imem, dmem y el temporizador contestan en el mismo ciclo. La flash, el SPI ocupado y los
// aparatos del bus externo se tardan: mientras, i_ready o d_ready valen 0 y el núcleo espera.
// Los registros se escriben con palabras completas.
//
// Cualquier otra dirección es un error, que el núcleo convierte en una trampa.
// -----------------------------------------------------------------------------
module memory_controller #(
    parameter IMEM_WORDS = 8192,       // Potencias de 2
    parameter DMEM_WORDS = 32768,
    parameter IMEM_FILE  = ""
)(
    input  wire        clk,
    input  wire        rst_n,

    // Escritura de imem desde afuera, con el núcleo en reset (el cargador de la placa)
    input  wire                          carga_we,
    input  wire [$clog2(IMEM_WORDS)-1:0] carga_indice,
    input  wire [31:0]                   carga_dato,

    // Bus de instrucciones
    input  wire [31:2] i_addr,         // La de la siguiente instrucción
    input  wire        i_req,
    output wire [31:0] i_rdata,
    output reg         i_err,
    output wire        i_ready,

    // Bus de datos
    input  wire [31:2] d_addr,
    input  wire [31:0] d_wdata,
    input  wire [3:0]  d_we,
    input  wire        d_req,
    output wire [31:0] d_rdata,
    output wire        d_err,
    output wire        d_ready,

    // Bus externo
    output wire [27:2] x_addr,
    output wire [31:0] x_wdata,
    output wire [3:0]  x_we,
    output wire        x_req,
    input  wire [31:0] x_rdata,
    input  wire        x_ready,

    // Flash, para las dos memorias
    output wire        flash_req,
    output wire [23:2] flash_addr,
    input  wire [31:0] flash_rdata,
    input  wire        flash_ready,
    input  wire        flash_err,

    // Registros de los periféricos. El dato que se escribe es d_wdata
    output wire        timer_we,
    input  wire [31:0] timer_period,
    input  wire [31:0] timer_count,
    output wire        spi_byte_we,
    output wire        spi_select_we,
    input  wire [7:0]  spi_byte,
    input  wire        spi_selected,
    input  wire        spi_busy
);
    localparam IW = $clog2(IMEM_WORDS);
    localparam DW = $clog2(DMEM_WORDS);

    // ---- Lado de instrucciones
    // Una instrucción de la flash se guarda en la última palabra de imem, y de ahí la toma el núcleo: así
    // las de imem no pasan por ningún selector. i_new deja un ciclo sin petición, para que una lectura a medias se abandone
    reg         i_flash, i_new, i_have;
    reg  [23:2] i_flash_addr;
    wire        i_wait  = i_flash & ~i_have & ~i_new;
    wire        i_llega = i_wait & flash_ready & ~i_req;

    always @(posedge clk) begin
        if (!rst_n) begin
            i_flash <= 1'b0;
            i_new   <= 1'b0;
            i_have  <= 1'b0;
        end else if (i_req) begin
            i_flash <= (i_addr[31:24] == 8'h30);
            i_new   <= 1'b1;
            i_have  <= 1'b0;
        end else begin
            i_new   <= 1'b0;
            if (i_llega) i_have <= 1'b1;
        end
    end
    always @(posedge clk) begin
        if (i_req) begin
            i_flash_addr <= i_addr[23:2];
            i_err        <= |i_addr[31:IW+2] & (i_addr[31:24] != 8'h30);
        end else if (i_llega) i_err <= flash_err;
    end

    assign i_ready = ~i_flash | i_have;

    // ---- Lado de datos
    wire in_imem  = ~|d_addr[31:IW+2];
    wire in_dmem  = (d_addr[31:28] == 4'h1) & ~|d_addr[27:DW+2];
    wire afuera   = (d_addr[31:28] == 4'h2);
    wire in_flash = (d_addr[31:24] == 8'h30);
    wire in_regs  = (d_addr[31:4] == 28'h400_0000);
    wire in_spi   = in_regs & d_addr[3];
    wire reading  = ~|d_we;
    wire writing  = &d_we;                                 // Una palabra completa
    wire in_ext   = afuera & (d_addr[27] ? ~reading : ~|d_addr[26:13]);

    assign d_err = d_req & ~((in_imem & reading) | in_dmem | in_ext |
                             (in_flash & reading & ~flash_err) |
                             (in_regs & (reading | (writing & (d_addr[3:2] != 2'd1)))));
    // Si una interrupción cortó la instrucción que venía de la flash, spi_flash tarda un ciclo en soltarla:
    // lo que entregue en ese ciclo no es el dato que pide la primera instrucción del manejador
    wire ajena    = i_new & spi_busy & ~spi_selected;
    assign d_ready = in_ext ? x_ready : in_spi ? ~spi_busy : ~(in_flash & reading) | (flash_ready & ~ajena);

    // ---- Flash. La instrucción en espera va primero; mientras, no hay accesos de datos
    assign flash_req  = i_wait | (d_req & in_flash & reading & ~ajena);
    assign flash_addr = i_wait ? i_flash_addr : d_addr[23:2];

    // ---- Registros
    assign timer_we      = in_regs & writing & (d_addr[3:2] == 2'd0);
    assign spi_byte_we   = in_regs & writing & (d_addr[3:2] == 2'd2) & ~spi_busy;
    assign spi_select_we = in_regs & writing & (d_addr[3:2] == 2'd3) & ~spi_busy;

    reg [31:0] reg_data;
    always @(*) case (d_addr[3:2])
        2'd0:    reg_data = timer_period;
        2'd1:    reg_data = timer_count;
        2'd2:    reg_data = {24'd0, spi_byte};
        default: reg_data = {31'd0, spi_selected};
    endcase

    wire [31:0] imem_data, dmem_data;
    // Lo de las dos memorias llega a medio ciclo: solo le falta un paso, y keep evita que la síntesis
    // lo mezcle con lo demás
    (* keep = "true" *) wire [31:0] others = afuera ? x_rdata : (in_flash ? flash_rdata : reg_data) & {32{in_flash | in_regs}};
    assign d_rdata = (dmem_data & {32{in_dmem}}) | (imem_data & {32{in_imem}}) | others;

    imem #(.WORDS(IMEM_WORDS), .FILE(IMEM_FILE)) u_imem (
        .clk     (clk),
        .w_en    (carga_we | (i_llega & ~flash_err)),
        .w_index (carga_indice | {IW{i_flash}}),
        .w_data  (i_flash ? flash_rdata : carga_dato),
        .i_en    (i_req),
        .i_index (i_addr[IW+1:2]),
        .i_rdata (i_rdata),
        .d_en    (d_req),
        .d_index (d_addr[IW+1:2]),
        .d_rdata (imem_data)
    );

    dmem #(.WORDS(DMEM_WORDS)) u_dmem (
        .clk      (clk),
        .index    (d_addr[DW+1:2]),
        .read_en  (d_req),
        .rdata    (dmem_data),
        .write_en (d_we & {4{in_dmem}}),
        .wdata    (d_wdata)
    );

    assign x_addr  = d_addr[27:2];
    assign x_wdata = d_wdata;
    assign x_we    = d_we & {4{in_ext}};
    assign x_req   = d_req & in_ext;
endmodule
