; calculadora.asm: una calculadora de cuatro dígitos para Chapulín
;
; Teclado        Se escribe un número, una operación, otro número e =. Lo que no cabe en cuatro dígitos, lo que sale
;  1 2 3 +       negativo y dividir entre 0 dan E; de ahí se sale con cualquier tecla.
;  4 5 6 -
;  7 8 9 x       Cada dígito decimal va en un registro de 4 bits, como en las calculadoras del 4004: DAA y DAS dejan
;  C 0 = /       en decimal lo que el sumador hizo en binario.

SEG = 0         ; salida: el número que se dibuja (10 apaga, 14 es la E)
DIG = 1         ; salida: el dígito que se enciende y la columna que se lee, de 1 a 4; 0, ninguno
REN = 0         ; entrada: los renglones del teclado
ESPERA = 0      ; cuánto dura encendido cada dígito: 0, lo más (544 ciclos); 15, lo menos. Las pruebas usan 15, para no tardar

X0 = R0         ; lo que se ve en el display, de las unidades a los millares
X1 = R1
X2 = R2
X3 = R3
Y0 = R4         ; el número de antes
Y1 = R5
Y2 = R6
Y3 = R7
Z0 = R8         ; para multiplicar y dividir
Z1 = R9
Z2 = R10
Z3 = R11
D  = R12
OP = R13        ; operación pendiente, como la da el teclado: 1 +, 2 -, 4 x, 8 /, 0 ninguna
N  = R13        ; cuántos dígitos faltan. Usa el lugar de OP, que al empezar la cuenta ya no hace falta
NVO = R14       ; distinto de 0: el siguiente dígito empieza un número
ANT = R15       ; vueltas que faltan para aceptar otra tecla
COL = R8        ; mientras se lee el teclado: columna encendida,
TEC = R9        ;   renglones que contestaron (0: ninguna tecla),
CUAL = R12      ;   en qué columna
T  = R10        ;   y dos para contar
U  = R11

; ---------------------------------------------------------------- Al encender, y con C
inicio: CALL cero
        LDI  OP, 0
otro:   LDI  NVO, 1
listo:  LDI  ANT, 15

; ---------------------------------------------------------------- Dibujar los cuatro dígitos y leer las cuatro columnas
ciclo:  LDI  TEC, 0
        OUT  SEG, X0
        LDI  COL, 1
        CALL barre
        OUT  SEG, X1
        LDI  COL, 2
        CALL barre
        OUT  SEG, X2
        LDI  COL, 3
        CALL barre
        OUT  SEG, X3
        LDI  COL, 4
        CALL barre
        MOV  TEC, TEC
        JNZ  hay
        ADI  ANT, 15        ; una vuelta sin tecla: baja hasta quedarse en 0
        JC   ciclo
        LDI  ANT, 0
        JMP  ciclo
hay:    MOV  ANT, ANT       ; sigue apretada, o rebotó: no cuenta
        JNZ  listo

; ---------------------------------------------------------------- Una tecla nueva: ¿cuál?
        MOV  T, X3
        ADI  T, 2           ; si se ve la E (14), desborda
        JC   inicio
        ADI  CUAL, 12       ; desborda solo la columna 4
        JC   opera
        ADI  TEC, 8         ; desborda solo el cuarto renglón, el 8
        JC   abajo
        ADI  CUAL, 4        ; dígito = columna + 3 por cada renglón
        ADI  TEC, 4
        JNC  k1
        ADI  CUAL, 6
k1:     ADI  TEC, 2
        JNC  digito
        ADI  CUAL, 3
        JMP  digito
abajo:  ADI  CUAL, 1        ; la columna era 3: es el =
        JC   igual
        ADI  CUAL, 1        ; era 2: es el 0, y CUAL queda en 0
        JNC  inicio         ; era 1: es la C

; ---------------------------------------------------------------- Un dígito: entra por la derecha
digito: MOV  NVO, NVO
        JZ   mete
        CALL cero
        LDI  NVO, 0
mete:   MOV  X3, X3
        JNZ  listo          ; ya hay cuatro
        MOV  X3, X2
        MOV  X2, X1
        MOV  X1, X0
        MOV  X0, CUAL
        JMP  listo

; ---------------------------------------------------------------- Una operación: primero la que estaba pendiente
igual:  LDI  TEC, 0
opera:  MOV  NVO, NVO
        JNZ  o1             ; no se escribió otro número: nada más cambia de operación
        MOV  NVO, TEC       ; la cuenta usa el lugar de TEC
        CALL cuenta
        MOV  TEC, NVO
o1:     MOV  Y0, X0
        MOV  Y1, X1
        MOV  Y2, X2
        MOV  Y3, X3
        MOV  OP, TEC
        JMP  otro

; ---------------------------------------------------------------- X = Y op X
cuenta: CLC
        ADD  OP, OP         ; recorre OP a la izquierda: el bit que sale por C dice cuál es
        JC   divide
        ADD  OP, OP
        JC   multip
        ADD  OP, OP
        JC   resta
        ADD  OP, OP
        JC   suma
        RET

suma:   CLC
        ADD  X0, Y0
        DAA  X0
        ADD  X1, Y1
        DAA  X1
        ADD  X2, Y2
        DAA  X2
        ADD  X3, Y3
        DAA  X3
        JC   error
        RET

resta:  STC
        SUB  Y0, X0
        DAS  Y0
        SUB  Y1, X1
        DAS  Y1
        SUB  Y2, X2
        DAS  Y2
        SUB  Y3, X3
        DAS  Y3
        JNC  error
copia:  MOV  X0, Y0
        MOV  X1, Y1
        MOV  X2, Y2
        MOV  X3, Y3
        RET

; Como a mano, del dígito de la izquierda al de la derecha: X = 10 X + Y tantas veces como diga el dígito
multip: MOV  Z0, X0
        MOV  Z1, X1
        MOV  Z2, X2
        MOV  Z3, X3
        CALL cero
        LDI  N, 4
m1:     MOV  X3, X3
        JNZ  error          ; 10 X ya no cabe
        MOV  X3, X2
        MOV  X2, X1
        MOV  X1, X0
        LDI  X0, 0
        MOV  D, Z3
        MOV  Z3, Z2
        MOV  Z2, Z1
        MOV  Z1, Z0
m2:     ADI  D, 15
        JNC  m3
        CALL suma
        JMP  m2
m3:     ADI  N, 15
        JNZ  m1
        RET

; También como a mano: baja un dígito de Y al residuo Z y cuenta cuántas veces cabe X. Lo que cabe entra a Y por la derecha
divide: LDI  Z0, 0
        LDI  Z1, 0
        LDI  Z2, 0
        LDI  Z3, 0
        LDI  N, 4
v1:     MOV  Z3, Z2
        MOV  Z2, Z1
        MOV  Z1, Z0
        MOV  Z0, Y3
        MOV  Y3, Y2
        MOV  Y2, Y1
        MOV  Y1, Y0
        LDI  Y0, 0
v2:     STC
        SUB  Z0, X0
        DAS  Z0
        SUB  Z1, X1
        DAS  Z1
        SUB  Z2, X2
        DAS  Z2
        SUB  Z3, X3
        DAS  Z3
        JNC  v3             ; ya no cabía
        ADI  Y0, 1
        MOV  D, Y0
        ADI  D, 6
        JNC  v2
        JMP  error          ; cupo diez veces: X es 0
v3:     CLC                 ; se le regresa lo que se quitó de más
        ADD  Z0, X0
        DAA  Z0
        ADD  Z1, X1
        DAA  Z1
        ADD  Z2, X2
        DAA  Z2
        ADD  Z3, X3
        DAA  Z3
        ADI  N, 15
        JNZ  v1
        JMP  copia

error:  LDI  X3, 14
        LDI  X2, 10
        LDI  X1, 10
        LDI  X0, 10
        JMP  listo

cero:   LDI  X0, 0
        LDI  X1, 0
        LDI  X2, 0
        LDI  X3, 0
        RET

; ---------------------------------------------------------------- Enciende el dígito COL, espera y lee su columna
barre:  OUT  DIG, COL
        LDI  U, ESPERA
b1:     ADI  T, 1           ; con ESPERA en 0 y el reloj a 1 MHz, medio milisegundo
        JNZ  b1
        ADI  U, 1
        JNZ  b1
        IN   T, REN
        JZ   b2
        MOV  TEC, T
        MOV  CUAL, COL
b2:     LDI  T, 0
        OUT  DIG, T         ; apagado mientras cambia el número: si no, se ve la sombra del de al lado
        RET
