`timescale 1ns / 1ps
// -----------------------------------------------------------------------------
// grafico: la imagen que va detrás de la terminal en HDMI1. Está en la DDR3 y el núcleo solo la
// escribe: lo que deja ahí ya no es asunto suyo. Este módulo la lleva a la memoria y la lee para
// el video, cada parte con su reloj.
// - Núcleo (clk): cada escritura entra a una cola de 2^COLA y el núcleo sigue. Solo si la cola está
//   llena, lleno le pide esperar. La ventana es de 128 MiB: la palabra p va al byte 4p de la DDR3,
//   con sus bytes en el orden de siempre (el byte 0 de la palabra en 4p).
// - Cada punto de la imagen es un byte: un color de la paleta. La imagen p empieza en p × 4 MiB y
//   el punto (x, y) está en el byte y × 2048 + x: cada renglón ocupa 2048 bytes aunque use menos.
// - escala: cada punto se ve de escala × escala pixeles, de 1 a 15; con 0 no hay imagen (negro).
//   Con 1 la imagen es de 1920×1080; con 2, de 960×540; con 3, 640×360, y así. En el modo 1 de
//   hdmi, de 1280×720, 640×360, 427×240... Cuando no cabe un punto entero, se ve cortado a la
//   derecha o abajo.
// - pagina es la imagen que se ve. escala y pagina se toman al empezar el borrado vertical: el
//   cambio se ve en el siguiente cuadro completo, nunca a la mitad. mostrada dice cuál se ve.
// - La paleta son 256 colores 0x00RRGGBB, que se escriben uno por uno. Nada la borra: al encender trae lo que sea,
//   y después, la del programa de antes.
// - DDR3 (ui_clk, la interfaz de usuario de la MIG, 100 MHz): antes de cada renglón que cambia de
//   renglón de la imagen, el video pide los suyos y este lado los lee, de 16 en 16 bytes, a la
//   mitad libre de un búfer de dos renglones. Leer va antes que escribir; cada escritura es de 16
//   bytes con máscara, uno solo de sus cuatro grupos de 4.
// - Video (clk_pixel): a cada punto (x, y) que dibuja hdmi le da su color dos ciclos después.
//   modo es el de hdmi en ese cuadro. Al cambiar, el primer renglón del cuadro nuevo se lee con
//   el tamaño del anterior; el monitor tarda más que eso en volver a sincronizarse.
// -----------------------------------------------------------------------------
module grafico #(
    parameter COLA = 9
)(
    input  wire         clk,
    input  wire         encendido,          // 0 solo al encender: la cola empieza vacía
    input  wire         rst_n,
    input  wire         escribir,           // Una palabra a la ventana
    input  wire [24:0]  palabra,
    input  wire [31:0]  dato,
    input  wire [3:0]   bytes,              // Cuáles de sus cuatro bytes
    output wire         lleno,
    input  wire         poner_escala,       // dato[3:0]
    input  wire         poner_pagina,       // dato[4:0]
    input  wire         poner_color,        // dato[23:0] al color indice
    input  wire [7:0]   indice,
    output reg  [3:0]   escala,
    output reg  [4:0]   mostrada,
    output reg          lista,              // La DDR3 ya está calibrada

    input  wire         ui_clk,
    input  wire         ui_rst_n,
    input  wire         calibrada,
    output wire [27:0]  app_addr,
    output wire [2:0]   app_cmd,
    output wire         app_en,
    input  wire         app_rdy,
    output wire [127:0] app_wdf_data,
    output wire [15:0]  app_wdf_mask,
    output wire         app_wdf_wren,
    input  wire         app_wdf_rdy,
    input  wire [127:0] app_rd_data,
    input  wire         app_rd_data_valid,

    input  wire         clk_pixel,
    input  wire         rst_pixel_n,
    input  wire         modo,               // 0: 1920×1080 en 2200×1125; 1: 1280×720 en 1650×750
    input  wire [11:0]  x,
    input  wire [10:0]  y,
    output wire [23:0]  color
);
    // =========================================================== Núcleo (clk)
    reg [4:0] pagina;
    (* ASYNC_REG = "TRUE" *) reg [4:0] mostrada_1;
    (* ASYNC_REG = "TRUE" *) reg       lista_1;
    reg [4:0] ver;                          // La que se ve, en el reloj del video
    always @(posedge clk) begin
        if (!rst_n) begin
            escala <= 4'd0;
            pagina <= 5'd0;
        end else begin
            if (poner_escala) escala <= dato[3:0];
            if (poner_pagina) pagina <= dato[4:0];
        end
        mostrada_1 <= ver;
        mostrada   <= mostrada_1;
        lista_1    <= calibrada;
        lista      <= lista_1;
    end

    // Las escrituras: {palabra, bytes, dato}
    wire        vacia;
    wire [60:0] escrita;
    reg         sacar;
    cola #(.ANCHO(61), .BITS(COLA)) u_cola (
        .clk_a (clk),    .rst_a_n (encendido), .poner (escribir), .dato_a ({palabra, bytes, dato}), .llena (lleno),
        .clk_b (ui_clk), .rst_b_n (ui_rst_n),  .sacar (sacar),    .dato_b (escrita),                 .vacia (vacia)
    );

    // =========================================================== Video (clk_pixel)
    // Palabras de 16 bytes que lee cada renglón: los puntos que caben, redondeados hacia arriba
    function [6:0] palabras(input [3:0] e, input m);
        case ({m, e})
            5'd1: palabras = 7'd120;  5'd2: palabras = 7'd60;  5'd3: palabras = 7'd40;
            5'd4: palabras = 7'd30;   5'd5: palabras = 7'd24;  5'd6: palabras = 7'd20;
            5'd7: palabras = 7'd18;   5'd8: palabras = 7'd15;  5'd9: palabras = 7'd14;
            5'd10: palabras = 7'd12;  5'd11: palabras = 7'd11; 5'd12: palabras = 7'd10;
            5'd13: palabras = 7'd10;  5'd14: palabras = 7'd9;  5'd15: palabras = 7'd8;
            5'd17: palabras = 7'd80;  5'd18: palabras = 7'd40; 5'd19: palabras = 7'd27;
            5'd20: palabras = 7'd20;  5'd21: palabras = 7'd16; 5'd22: palabras = 7'd14;
            5'd23: palabras = 7'd12;  5'd24: palabras = 7'd10; 5'd25: palabras = 7'd9;
            5'd26: palabras = 7'd8;   5'd27: palabras = 7'd8;  5'd28: palabras = 7'd7;
            5'd29: palabras = 7'd7;   5'd30: palabras = 7'd6;  5'd31: palabras = 7'd6;
            default: palabras = 7'd0;
        endcase
    endfunction

    (* ASYNC_REG = "TRUE" *) reg [3:0] escala_1;
    (* ASYNC_REG = "TRUE" *) reg [4:0] pagina_1;
    reg  [3:0]  e;                          // Escala de este cuadro
    reg  [10:0] r_sig, r_act;               // Renglón de la imagen de la línea siguiente y de esta
    reg  [3:0]  v_sig;                      // Cuántas líneas lleva r_sig
    reg         pide;                       // Cambia con cada pedido
    reg  [10:0] r_pedido;
    reg  [10:0] px;                         // Punto de la imagen en x, y cuántos pixeles lleva
    reg  [3:0]  h;
    wire        x_fin = x == (modo ? 12'd1649 : 12'd2199);
    wire [10:0] y_fin = modo ? 11'd749 : 11'd1124;
    wire [10:0] alto  = modo ? 11'd720 : 11'd1080;
    wire [10:0] linea = (y == y_fin) ? 11'd0 : y + 11'd1;     // La que empieza después de esta
    always @(posedge clk_pixel) begin
        escala_1 <= escala;
        pagina_1 <= pagina;
        if (!rst_pixel_n) begin
            e     <= 4'd0;
            ver   <= 5'd0;
            pide  <= 1'b0;
            r_pedido <= 11'd0;
            r_sig <= 11'd0;
            r_act <= 11'd0;
            v_sig <= 4'd0;
        end else begin
            if (x == 12'd0 && y == alto) begin
                e   <= escala_1;
                ver <= pagina_1;
            end
            // Al final de cada línea se decide qué renglón de la imagen va en la que sigue, y se
            // pide el de la otra si cambia
            if (x_fin) begin
                r_act <= r_sig;
                if (linea == y_fin) begin                     // La que sigue a la siguiente es la 0
                    r_sig <= 11'd0;
                    v_sig <= 4'd0;
                    pide  <= ~pide;
                    r_pedido <= 11'd0;
                end else if (linea < alto - 11'd1) begin
                    if (v_sig + 4'd1 >= e) begin
                        r_sig <= r_sig + 11'd1;
                        v_sig <= 4'd0;
                        pide  <= ~pide;
                        r_pedido <= r_sig + 11'd1;
                    end else begin
                        v_sig <= v_sig + 4'd1;
                    end
                end
            end
        end
        if (x_fin) begin
            px <= 11'd0;
            h  <= 4'd0;
        end else if (h + 4'd1 >= e) begin
            px <= px + 11'd1;
            h  <= 4'd0;
        end else begin
            h  <= h + 4'd1;
        end
    end

    // El búfer de dos renglones, 128 palabras de 16 bytes cada uno, y la paleta: un ciclo cada uno
    reg          mitad;                     // La que se llena, y la palabra que le llega (ui_clk)
    reg  [6:0]   k_llega;
    wire [127:0] leida;
    wire [23:0]  tono;
    reg [3:0]    byte_1;
    reg          con_imagen, con_imagen_2;
    always @(posedge clk_pixel) begin
        byte_1       <= px[3:0];
        con_imagen   <= e != 4'd0;
        con_imagen_2 <= con_imagen;
    end
    ram #(.ANCHO(128), .BITS(8)) u_renglones (
        .clk_a (ui_clk),    .pone (app_rd_data_valid), .dir_a ({mitad, k_llega}),       .dato_a (app_rd_data),
        .clk_b (clk_pixel), .lee  (1'b1),              .dir_b ({r_act[0], px[10:4]}),   .dato_b (leida)
    );
    ram #(.ANCHO(24), .BITS(8)) u_paleta (
        .clk_a (clk),       .pone (poner_color),       .dir_a (indice),                 .dato_a (dato[23:0]),
        .clk_b (clk_pixel), .lee  (1'b1),              .dir_b (leida[8 * byte_1 +: 8]), .dato_b (tono)
    );
    assign color = tono & {24{con_imagen_2}};

    // =========================================================== DDR3 (ui_clk)
    (* ASYNC_REG = "TRUE" *) reg [2:0] pide_u;
    reg  [10:0] r_leer;
    reg  [4:0]  p_leer;
    reg  [6:0]  pedir, k_pide;              // Lecturas por pedir y la siguiente que se pide
    reg         orden_dada, dato_dado;      // De la escritura en curso
    wire        leyendo = pedir != 7'd0 && !orden_dada && !dato_dado;
    wire        escribiendo = !leyendo && !vacia && calibrada;
    always @(posedge ui_clk) begin
        pide_u <= {pide_u[1:0], pide};
        if (!ui_rst_n) begin
            pedir <= 7'd0;
            k_pide <= 7'd0;
            k_llega <= 7'd0;
            orden_dada <= 1'b0;
            dato_dado <= 1'b0;
            mitad <= 1'b0;
            r_leer <= 11'd0;
            p_leer <= 5'd0;
        end else begin
            if (pide_u[2] != pide_u[1]) begin
                pedir   <= calibrada ? palabras(e, modo) : 7'd0;
                k_pide  <= 7'd0;
                k_llega <= 7'd0;
                r_leer  <= r_pedido;
                p_leer  <= ver;
                mitad   <= r_pedido[0];
            end else begin
                if (leyendo && app_rdy) begin
                    pedir  <= pedir - 7'd1;
                    k_pide <= k_pide + 7'd1;
                end
                if (app_rd_data_valid) k_llega <= k_llega + 7'd1;
            end
            if (escribiendo) begin
                if (sacar) begin
                    orden_dada <= 1'b0;
                    dato_dado  <= 1'b0;
                end else begin
                    if (app_rdy)     orden_dada <= 1'b1;
                    if (app_wdf_rdy) dato_dado  <= 1'b1;
                end
            end
        end
    end
    always @(*) sacar = escribiendo && (orden_dada || app_rdy) && (dato_dado || app_wdf_rdy);

    // escrita = {palabra[24:0], bytes[3:0], dato[31:0]}
    wire [24:0] w_palabra = escrita[60:36];
    wire [3:0]  w_bytes   = escrita[35:32];
    assign app_en       = leyendo || (escribiendo && !orden_dada);
    assign app_cmd      = leyendo ? 3'b001 : 3'b000;
    assign app_addr     = leyendo ? {2'b00, p_leer, r_leer, k_pide, 3'b000} : {2'b00, w_palabra[24:2], 3'b000};
    assign app_wdf_wren = escribiendo && !dato_dado;
    assign app_wdf_data = {4{escrita[31:0]}};
    assign app_wdf_mask = ~({12'd0, w_bytes} << (4 * w_palabra[1:0]));
endmodule
