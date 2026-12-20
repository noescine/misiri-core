// -----------------------------------------------------------------------------
// modelo_fp: punto flotante de 32 bits exacto, para comparar contra la FPU.
//
// No usa ninguna idea del RTL: cada operación se calcula completa con enteros de 720
// bits, cuya unidad vale 2^-400, y se redondea una sola vez al final.
// -----------------------------------------------------------------------------
`ifndef MODELO_FP_SVH
`define MODELO_FP_SVH
package modelo_fp;
    localparam int ANCHO  = 720;
    localparam int UNIDAD = 400;
    typedef bit [ANCHO-1:0] grande_t;
    typedef struct packed { bit [31:0] valor; bit [4:0] flags; } fp_t;   // flags: NV DZ OF UF NX

    localparam bit [31:0] NAN = 32'h7fc0_0000;

    function automatic bit es_nan (bit [31:0] x); return x[30:23] == 255 && x[22:0] != 0; endfunction
    function automatic bit es_snan(bit [31:0] x); return es_nan(x) && !x[22];             endfunction
    function automatic bit es_inf (bit [31:0] x); return x[30:0] == 31'h7f80_0000;        endfunction
    function automatic bit es_cero(bit [31:0] x); return x[30:0] == 0;                    endfunction
    // |x| = mantisa(x) * 2^(expo(x) - 150)
    function automatic bit [23:0] mantisa(bit [31:0] x); return {x[30:23] != 0, x[22:0]};      endfunction
    function automatic int        expo   (bit [31:0] x); return x[30:23] == 0 ? 1 : x[30:23]; endfunction

    function automatic bit sube(bit [2:0] rm, bit s, bit impar, bit medio, bit resto);
        case (rm)
            0: return medio && (resto || impar);
            1: return 0;
            2: return s && (medio || resto);
            3: return !s && (medio || resto);
            default: return medio;
        endcase
    endfunction

    // Redondea (-1)^s * (m + algo menor que 1 si resto) * 2^-UNIDAD
    function automatic fp_t redondear(bit s, grande_t m, bit resto, bit [2:0] rm, bit signo_cero);
        int p, q, q2, campo;
        bit [25:0] k, k2;
        bit nx, tiny;
        grande_t baja;
        if (m == 0 && !resto) return '{ {signo_cero, 31'd0}, 5'd0 };
        p = ANCHO - 1;
        while (p > 0 && !m[p]) p--;
        // Como si el exponente no tuviera mínimo: decide si el resultado es subnormal
        q2 = p - 23;
        baja = m & ((grande_t'(1) << q2) - 1);
        k2 = (m >> q2);
        k2 += sube(rm, s, k2[0], baja[q2-1], resto || (baja & ((grande_t'(1) << (q2-1)) - 1)) != 0);
        tiny = (k2 == 26'h100_0000 ? p + 1 : p) - UNIDAD < -126;
        // Con el exponente mínimo del formato
        q = (q2 < UNIDAD - 149) ? UNIDAD - 149 : q2;
        baja = m & ((grande_t'(1) << q) - 1);
        k = (m >> q);
        nx = baja != 0 || resto;
        k += sube(rm, s, k[0], baja[q-1], resto || (baja & ((grande_t'(1) << (q-1)) - 1)) != 0);
        if (k == 26'h100_0000) begin k = 26'h080_0000; q++; end
        campo = (k < 26'h080_0000) ? 0 : q + 23 - UNIDAD + 127;
        if (campo >= 255) begin
            if (rm == 1 || (rm == 2 && !s) || (rm == 3 && s)) return '{ {s, 31'h7f7f_ffff}, 5'b00101 };
            return '{ {s, 31'h7f80_0000}, 5'b00101 };
        end
        return '{ {s, campo[7:0], k[22:0]}, {3'b000, nx && tiny, nx} };
    endfunction

    // (a * b) + c, con los signos ya cambiados
    function automatic fp_t mul_sumar(bit [31:0] a, bit [31:0] b, bit [31:0] c, bit [2:0] rm);
        bit sp = a[31] ^ b[31];
        bit inf_por_0 = (es_inf(a) && es_cero(b)) || (es_cero(a) && es_inf(b));
        bit nv = es_snan(a) || es_snan(b) || es_snan(c) || inf_por_0;
        grande_t p, q;
        if (es_nan(a) || es_nan(b) || es_nan(c) || inf_por_0) return '{ NAN, {nv, 4'b0} };
        if (es_inf(a) || es_inf(b)) begin
            if (es_inf(c) && c[31] != sp) return '{ NAN, 5'b10000 };
            return '{ {sp, 31'h7f80_0000}, 5'd0 };
        end
        if (es_inf(c)) return '{ c, 5'd0 };
        p = grande_t'(mantisa(a)) * grande_t'(mantisa(b)) << (expo(a) + expo(b) - 300 + UNIDAD);
        q = grande_t'(mantisa(c)) << (expo(c) - 150 + UNIDAD);
        if (sp == c[31]) return redondear(sp, p + q, 0, rm, sp);
        if (p >= q)      return redondear(sp, p - q, 0, rm, rm == 2);
        return redondear(c[31], q - p, 0, rm, 0);
    endfunction

    function automatic fp_t multiplicar(bit [31:0] a, bit [31:0] b, bit [2:0] rm);
        bit s = a[31] ^ b[31];
        return mul_sumar(a, b, {s, 31'd0}, rm);
    endfunction

    function automatic fp_t dividir(bit [31:0] a, bit [31:0] b, bit [2:0] rm);
        bit s = a[31] ^ b[31];
        grande_t n, d;
        if (es_nan(a) || es_nan(b)) return '{ NAN, {es_snan(a) || es_snan(b), 4'b0} };
        if ((es_inf(a) && es_inf(b)) || (es_cero(a) && es_cero(b))) return '{ NAN, 5'b10000 };
        if (es_inf(a))  return '{ {s, 31'h7f80_0000}, 5'd0 };
        if (es_cero(b)) return '{ {s, 31'h7f80_0000}, 5'b01000 };
        if (es_inf(b))  return '{ {s, 31'd0}, 5'd0 };
        n = grande_t'(mantisa(a)) << 70;
        d = mantisa(b);
        return redondear(s, (n / d) << (expo(a) - expo(b) - 70 + UNIDAD), (n % d) != 0, rm, s);
    endfunction

    function automatic fp_t raiz(bit [31:0] a, bit [2:0] rm);
        bit [99:0] m, r, t;
        int e;
        if (es_nan(a))  return '{ NAN, {es_snan(a), 4'b0} };
        if (es_cero(a)) return '{ a, 5'd0 };
        if (a[31])      return '{ NAN, 5'b10000 };
        if (es_inf(a))  return '{ a, 5'd0 };
        m = mantisa(a); e = expo(a) - 150;
        if (e % 2 != 0) begin m = m << 1; e--; end
        m = m << 60;                                   // raíz = r * 2^(e/2 - 30)
        r = 0;
        for (int j = 45; j >= 0; j--) begin            // El mayor r tal que r*r <= m
            t = r | (100'd1 << j);
            if (t * t <= m) r = t;
        end
        return redondear(0, grande_t'(r) << (e/2 - 30 + UNIDAD), r * r != m, rm, 0);
    endfunction

    function automatic fp_t de_entero(bit [31:0] x, bit con_signo, bit [2:0] rm);
        bit s = con_signo && x[31];
        bit [32:0] m = s ? 33'h1_0000_0000 - x : x;
        return redondear(s, grande_t'(m) << UNIDAD, 0, rm, 0);
    endfunction

    function automatic fp_t a_entero(bit [31:0] a, bit con_signo, bit [2:0] rm);
        bit s = a[31];
        bit [31:0] mayor = con_signo ? 32'h7fff_ffff : 32'hffff_ffff;
        bit [31:0] menor = con_signo ? 32'h8000_0000 : 32'h0;
        grande_t m, baja;
        bit [300:0] k;
        if (es_nan(a)) return '{ mayor, 5'b10000 };
        if (es_inf(a)) return '{ s ? menor : mayor, 5'b10000 };
        m = grande_t'(mantisa(a)) << (expo(a) - 150 + UNIDAD);
        k = m >> UNIDAD;
        baja = m & ((grande_t'(1) << UNIDAD) - 1);
        k += sube(rm, s, k[0], baja[UNIDAD-1], (baja & ((grande_t'(1) << (UNIDAD-1)) - 1)) != 0);
        if (s ? k > (con_signo ? 301'h8000_0000 : 301'h0) : k > mayor)
            return '{ s ? menor : mayor, 5'b10000 };
        return '{ s ? -k[31:0] : k[31:0], {4'b0, baja != 0} };
    endfunction

    // El flotante como entero con signo, en el mismo orden; -0 y +0 quedan iguales
    function automatic longint orden(bit [31:0] x);
        return x[31] ? -longint'(x[30:0]) : longint'(x[30:0]);
    endfunction

    function automatic fp_t comparar(bit [31:0] a, bit [31:0] b, string cual);
        bit nan = es_nan(a) || es_nan(b), snan = es_snan(a) || es_snan(b);
        if (cual == "FEQ.S") return '{ {31'd0, !nan && orden(a) == orden(b)}, {snan, 4'b0} };
        if (cual == "FLT.S") return '{ {31'd0, !nan && orden(a) <  orden(b)}, {nan, 4'b0} };
        return '{ {31'd0, !nan && orden(a) <= orden(b)}, {nan, 4'b0} };
    endfunction

    function automatic fp_t extremo(bit [31:0] a, bit [31:0] b, bit maximo);
        bit [4:0] f = {es_snan(a) || es_snan(b), 4'b0};
        bit a_menor;
        if (es_nan(a) && es_nan(b)) return '{ NAN, f };
        if (es_nan(a)) return '{ b, f };
        if (es_nan(b)) return '{ a, f };
        a_menor = orden(a) < orden(b) || (orden(a) == orden(b) && a[31]);
        return '{ (a_menor != maximo) ? a : b, f };
    endfunction

    function automatic bit [31:0] clase(bit [31:0] x);
        if (es_snan(x)) return 1 << 8;
        if (es_nan(x))  return 1 << 9;
        if (es_inf(x))  return x[31] ? 1 << 0 : 1 << 7;
        if (es_cero(x)) return x[31] ? 1 << 3 : 1 << 4;
        if (x[30:23] == 0) return x[31] ? 1 << 2 : 1 << 5;
        return x[31] ? 1 << 1 : 1 << 6;
    endfunction

    // Flotantes que provocan los casos difíciles: ceros, infinitos, NaN, subnormales, límites
    // y mantisas con rachas de unos o ceros
    function automatic bit [31:0] fp_al_azar();
        bit [31:0] x = $urandom();
        fp_t       medio;
        case ($urandom_range(0, 17))
            0: x[30:0] = 0;
            1: x[30:0] = 31'h7f80_0000;
            2: x[30:22] = 9'h1ff;
            3: begin x[30:22] = 9'h1fe; x[0] = 1; end
            4: x[30:23] = 0;
            5: x[30:0] = $urandom_range(0, 3);
            6: x[30:0] = 31'h0080_0000 + $urandom_range(0, 4) - 2;
            7: x[30:0] = 31'h7f7f_ffff - $urandom_range(0, 3);
            8: x[22:0] = 0;
            9: x[22:0] = '1 << $urandom_range(0, 22);
            10: x[22:0] = 23'h7f_ffff >> $urandom_range(0, 22);
            11: x[22:0] = 1 << $urandom_range(0, 22);
            12: x[30:23] = 8'd127 + $urandom_range(0, 33) - 2;       // Cerca de los enteros
            13: x[30:0] = 31'h4e80_0000 + ($urandom_range(0, 2) << 23) + $urandom_range(0, 2) - 1;   // 2^30, 2^31, 2^32
            14: begin                                                // Mitades: 0.5, 1, 1.5, ...
                medio = de_entero($urandom_range(1, 255), 0, 0);
                x[30:0] = medio.valor[30:0] - 31'h0080_0000;
            end
            default: if ($urandom_range(0, 1)) x[30:23] = 8'd110 + $urandom_range(0, 34);
        endcase
        return x;
    endfunction
endpackage
`endif
