// zfinx.h: las pruebas de punto flotante están escritas para los registros f. En Zfinx son los
// mismos que los enteros: aquí se cambia cada f por un registro que esas pruebas no usan.
#define f0  s9
#define f1  s6
#define f2  s7
#define f3  s8
#define f4  s10
#define f10 s2
#define f11 s3
#define f12 s4
#define f13 s5

// Cargar, guardar y copiar se hacen con las instrucciones de enteros
.macro flw rd, origen, libre
  lw \rd, \origen
.endm
.macro fsw rs, destino, libre
  .ifb \libre
  sw \rs, \destino
  .else
  sw \rs, \destino, \libre
  .endif
.endm
.macro fmv.x.s rd, rs
  mv \rd, \rs
.endm
.macro fmv.s.x rd, rs
  mv \rd, \rs
.endm
