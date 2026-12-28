// Sombras: lo que corre en la tarjeta gráfica. Todo es una caja: sale de tres caras, las que se ven, y nunca se pinta más
// angosta que un punto; lo que le falta de ancho se le quita de color, y así los cables de lejos no brincan ni se cortan.
static class Sombras
{
    const string COMUN = @"#version 430
uniform mat4 VP; uniform ivec3 centro; uniform vec3 ojo, frente; uniform float K; uniform vec2 pantalla;
uniform vec4 pisos[20], tinta[20];          // De cada capa: de dónde a dónde sube, en nm, y a cuántos puntos por micra aparece; su color
uniform float apaga;
float puntos(vec3 p) { return K / max(dot(frente, p - ojo), 1.0); }                 // Cuántos puntos mide un nm ahí
";
    const string CAJA = @"
out vec4 color; flat out uint cual;
const vec2 ES[6] = vec2[6](vec2(0,0), vec2(1,0), vec2(1,1), vec2(0,0), vec2(1,1), vec2(0,1));
void caja(vec2 a, vec2 b, int capa, int v, vec3 pinta, uint id, vec2 sale) {
    vec4 p = pisos[capa]; vec3 lo = vec3(a, p.x), hi = vec3(b, p.y); float mas = 1000.0 * puntos(clamp(ojo, lo, hi));
    gl_Position = vec4(2, 2, 2, 1); color = vec4(0); cual = id;
    if (tinta[capa].a < 0.02 || mas < p.z || mas > 1e8) return;
    int f = v / 6; vec2 q = ES[v % 6]; vec3 e = f == 0 ? vec3(q, ojo.z > hi.z ? 1 : 0) : f == 1 ? vec3(ojo.x > hi.x ? 1 : 0, q) : vec3(q.x, ojo.y > hi.y ? 1 : 0, q.y);
    vec3 r = mix(lo, hi, e); float s = puntos(r); vec2 t = hi.xy - lo.xy, g = max(t, vec2(1.0 / s));
    r.xy += (e.xy - 0.5) * (g - t);
    float al = tinta[capa].a * smoothstep(p.z, p.w, 1000.0 * s) * (t.x / g.x) * (t.y / g.y); if (sale.y > 0) al *= 1.0 - smoothstep(sale.x, sale.y, 1000.0 * s);
    color = vec4(pinta * (f == 0 ? 1.0 : f == 1 ? 0.62 : 0.44) * apaga, al); gl_Position = VP * vec4(r, 1);
}
";
    public const string CAJAS = COMUN + "layout(std430, binding = 0) readonly buffer C { int d[]; };\n" + CAJA + @"
void main() {
    int i = gl_VertexID / 18 * 5, c = d[i+4] & 31; ivec2 a = ivec2(d[i], d[i+1]) - centro.xy;
    caja(vec2(a), vec2(a + ivec2(d[i+2], d[i+3])), c, gl_VertexID % 18, tinta[c].rgb, 0x80000000u | uint(c) << 20 | uint(d[i+4] >> 5), vec2(0));
}";
    // Las figuras de una celda o de una vía, giradas y en su lugar
    public const string UNIDADES = COMUN + "layout(std430, binding = 1) readonly buffer F { int d[]; };\nlayout(location = 0) in ivec4 lugar; layout(location = 1) in int id;\n" + CAJA + @"
uniform uint clase;
ivec2 gira(ivec2 p, int o) { if (o > 3) p.x = -p.x; o &= 3; return o == 0 ? p : o == 1 ? ivec2(-p.y, p.x) : o == 2 ? -p : ivec2(p.y, -p.x); }
void main() {
    int i = gl_VertexID / 18 * 5, c = d[i+4]; ivec2 a = gira(ivec2(d[i], d[i+1]), lugar.z), b = gira(ivec2(d[i] + d[i+2], d[i+1] + d[i+3]), lugar.z), m = lugar.xy - centro.xy;
    caja(vec2(min(a, b) + m), vec2(max(a, b) + m), c, gl_VertexID % 18, tinta[c].rgb, clase | uint(c) << 20 | uint(id), vec2(0));
}";
    // Una compuerta, de lejos: una caja del color de su parte
    public const string BLOQUES = COMUN + "layout(location = 0) in ivec4 lugar; layout(location = 1) in int id;\nuniform vec4 colores[24]; uniform vec2 sale;\n" + CAJA + @"
void main() { vec2 a = vec2(lugar.xy - centro.xy); caja(a + 60, a + vec2(lugar.zw) - 60, 18, gl_VertexID, colores[id >> 20].rgb * tinta[18].rgb, 0x40000000u | 18u << 20 | uint(id & 0xFFFFF), sale); }";

    public const string COLOR = @"#version 430
in vec4 color; flat in uint cual; layout(location = 0) out vec4 sale;
void main() { float r = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5; sale = vec4(color.rgb, color.a > 0.99 ? 1.0 : color.a + r * 0.22); }";
    public const string CUAL = @"#version 430
in vec4 color; flat in uint cual; layout(location = 0) out uint sale;
void main() { if (color.a < 0.3) discard; sale = cual; }";

    // Una capa completa, de lejos: qué tanto de cada micra está lleno
    public const string PLANO = COMUN + @"
uniform vec2 dado; uniform float alto; out vec2 uv;
void main() { uv = vec2(gl_VertexID & 1, gl_VertexID >> 1); gl_Position = VP * vec4(uv * dado - vec2(centro.xy), alto, 1); }";
    public const string PLANO_COLOR = @"#version 430
uniform sampler2D foto; uniform vec4 tono, sale; uniform float K, apaga; uniform int entera; in vec2 uv; layout(location = 0) out vec4 c;
void main() {                               // En el verde, lo que es de una celda o de una memoria, que se queda hasta más cerca que los cables
    float mas = 1000.0 * K * gl_FragCoord.w, a = 1.0 - smoothstep(sale.x, sale.y, mas), b = 1.0 - smoothstep(sale.z, sale.w, mas); if (b < 0.004 && a < 0.004) discard;
    vec4 t = texture(foto, uv); c = entera == 1 ? t * vec4(tono.rgb * apaga, 1) * tono.a * b : vec4(tono.rgb * apaga, 1) * tono.a * ((t.r - t.g) * a + t.g * b);
}";

    // Lo que se enciende: un cable o una compuerta, con su halo. La luz sale de quien lo maneja y llega a las puntas
    public const string LUZ = COMUN + "layout(std430, binding = 2) readonly buffer L { int d[]; };\n" + @"
uniform float T, halo, cola, lejos; uniform vec4 colores[24]; out vec4 color; out vec2 lado; flat out vec2 medio;
const vec2 ES[6] = vec2[6](vec2(0,0), vec2(1,0), vec2(1,1), vec2(0,0), vec2(1,1), vec2(0,1));
void main() {
    int i = gl_VertexID / 6 * 9, c = d[i+4] & 31, m = d[i+4]; vec2 q = ES[gl_VertexID % 6]; vec2 a = vec2(ivec2(d[i], d[i+1]) - centro.xy), t = vec2(d[i+2], d[i+3]);
    gl_Position = vec4(2, 2, 2, 1); color = vec4(0); lado = medio = vec2(0);
    float t0 = float(d[i+5]), fin = float(d[i+6]), l = t.x > t.y ? q.x : q.y, llega = t0 + mix(float(d[i+7]), float(d[i+8]), l); bool fija = (m & 512) != 0;
    if (!fija && (T < t0 || T > fin + cola)) return;
    float edad = T - llega, luz = fija ? 1.0 : edad < 0 ? 0.0 : T > fin ? 0.0 : 0.16 + 1.1 * exp(-edad / cola);
    vec3 v = (m & 256) != 0 ? vec3(1.0, 0.78, 0.30) : vec3(0.25, 0.72, 1.0); if (fija) v = vec3(1.0, 0.95, 0.55); if ((m & 1024) != 0) v = mix(v, vec3(1), 0.25);
    if (!fija) v = mix(v, colores[12 + (m >> 12 & 15)].rgb, lejos);                     // De lejos, del color de su sección; de cerca, 0 o 1
    if (!fija) v = mix(v, vec3(1), 0.6 * (1.0 - lejos) * exp(-max(edad, 0) / (0.35 * cola)));
    vec3 r; float s;
    if ((m & 2048) != 0) {                  // Una vía: de una capa a la otra, siempre de frente
        vec3 p = vec3(a + 0.5 * t, mix(pisos[c].x, pisos[c].y, q.x)); s = puntos(p); vec4 o = VP * vec4(p, 1), o2 = VP * vec4(a + 0.5 * t, pisos[c].x + pisos[c].y - p.z, 1);
        vec2 dir = (o2.xy / o2.w - o.xy / o.w) * pantalla; dir = length(dir) < 0.5 ? vec2(1, 0) : normalize(dir); float w = max(0.5 * t.x * s, 0.7) + halo;
        o.xy += vec2(-dir.y, dir.x) * (q.y * 2 - 1) * (q.x > 0.5 ? -1 : 1) * w * 2 / pantalla * o.w; gl_Position = o; lado = vec2(0, (q.y * 2 - 1) * w); medio = vec2(1e4, w - halo); color = vec4(v * luz, 1); return;
    }
    r = vec3(a + q * t, pisos[c].y); s = puntos(r); medio = max(0.5 * t * s, vec2((m & 1024) != 0 ? 1.0 : 0.55)); vec2 g = medio + halo; lado = (q * 2 - 1) * g; r.xy = a + 0.5 * t + lado / s;
    color = vec4(v * luz, 1); gl_Position = VP * vec4(r, 1);
}";
    public const string LUZ_COLOR = @"#version 430
uniform float halo, fuerza; in vec4 color; in vec2 lado; flat in vec2 medio; layout(location = 0) out vec4 c;
void main() { vec2 q = max(abs(lado) - medio, 0); float d = length(q) / halo, n = 1.0 - smoothstep(0.0, 0.35, d); c = vec4(color.rgb * fuerza * (n * 0.85 + 0.30 * exp(-5.0 * d * d) * (1.0 - smoothstep(0.7, 1.0, d))), 0); }";

    public const string LETRAS = @"#version 430
uniform vec4 donde; out vec2 uv; void main() { uv = vec2(gl_VertexID & 1, gl_VertexID >> 1); gl_Position = vec4(mix(donde.xy, donde.zw, uv), 0, 1); }";
    public const string LETRAS_COLOR = @"#version 430
uniform sampler2D foto; uniform float fuerza; in vec2 uv; layout(location = 0) out vec4 c; void main() { c = texture(foto, uv) * fuerza; }";
}
