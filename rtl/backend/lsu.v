`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// lsu: cargas y almacenamientos. Acomoda los bytes entre el registro y el bus, que
// siempre trabaja con palabras de 32 bits.
// -----------------------------------------------------------------------------
module lsu (
    input  wire        mem_read,
    input  wire        mem_write,
    input  wire [1:0]  mem_size,       // 0 = byte, 1 = media palabra, 2 = palabra
    input  wire        mem_signed,
    input  wire        enable,         // 0: no tocar el bus en este ciclo
    input  wire [31:0] addr,
    input  wire [31:0] store_data,
    output wire [31:0] load_data,      // 0 si no es una carga
    output wire        misaligned,     // La dirección no es múltiplo del tamaño del dato

    output wire [31:2] d_addr,
    output wire [31:0] d_wdata,
    output wire [3:0]  d_we,
    output wire        d_req,
    input  wire [31:0] d_rdata
);
    wire is_byte = (mem_size == 2'd0);
    wire is_half = (mem_size == 2'd1);

    assign misaligned = (mem_read | mem_write) &
                        (is_byte ? 1'b0 : is_half ? addr[0] : |addr[1:0]);

    // ---- Hacia la memoria. El dato se repite en todos los carriles y d_we elige cuáles valen
    wire [3:0] lanes = is_byte ? (4'b0001 << addr[1:0]) :
                       is_half ? (addr[1] ? 4'b1100 : 4'b0011) :
                       4'b1111;

    assign d_req   = (mem_read | mem_write) & ~misaligned & enable;
    assign d_we    = (mem_write & d_req) ? lanes : 4'b0000;
    assign d_addr  = addr[31:2];
    assign d_wdata = is_byte ? {4{store_data[7:0]}} :
                     is_half ? {2{store_data[15:0]}} :
                     store_data;

    // ---- Hacia el registro: baja el dato a los bits 0 en adelante y extiende el signo. En una palabra
    //      addr[1:0] vale 0, y en media, addr[0]. El dato llega a medio ciclo: lo que no depende de él
    //      se decide antes, y keep evita que la síntesis lo mezcle
    wire       is_word = ~is_byte & ~is_half;
    (* keep = "true" *) wire [1:0] lane     = {addr[1], addr[0] | is_half};       // El byte del signo
    (* keep = "true" *) wire       whole    = mem_read & is_word;
    (* keep = "true" *) wire       extend16 = mem_read & ~is_word & mem_signed;
    (* keep = "true" *) wire       extend8  = mem_read & is_byte & mem_signed;
    (* keep = "true" *) wire [2:0] top      = {3{d_rdata[{lane, 3'b111}]}};       // Uno por cada 8 bits

    assign load_data[7:0]   = {8{mem_read}} & d_rdata[{addr[1:0], 3'b000} +: 8];
    assign load_data[15:8]  = ({8{mem_read & ~is_byte}} & (addr[1] ? d_rdata[31:24] : d_rdata[15:8])) | {8{extend8 & top[0]}};
    assign load_data[31:16] = ({16{whole}} & d_rdata[31:16]) | {{8{extend16 & top[2]}}, {8{extend16 & top[1]}}};
endmodule
