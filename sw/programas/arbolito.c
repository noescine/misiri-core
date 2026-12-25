// arbolito: un árbol de Navidad que es un circuito impreso y una caja de música, en HDMI1 a 1280 x 720 y 60 Hz. Cada LED es una
// nota: sale del chip, corre por su pista y suena justo cuando llega al LED; las del bajo prenden los faroles. Empieza con el
// Canon en re de Pachelbel: un canon es la misma melodía varias veces, cada una más tarde, así que tres manos leen la misma
// voz y solo cambia cuánto esperan. No llama a nada de misiri.c: todo lo que se ve y se oye es escribir en un registro.
// La interrupción de SONIDO toca; el programa pinta el dibujo una vez y después solo cambia sus colores, en la paleta;
// la GPU traza las pistas y mueve la nieve. Con s sigue la otra pieza, con a regresa la anterior y con q termina.
#include "misiri.h"

enum { ANCHO = 1280, ALTO = 720, X = 742, ESCENA = 2,            // X: el tronco. ESCENA: el dibujo sin la nieve que cae
       NOTAS = 17, TRECHOS = 5, COPOS = 150,                     // Una pista mide cinco trechos de 37 ms
       CIELO = 1, ASTRO = 17, LUNA = 20, NIEVE = 24, PLACA = 34, ORILLA, LETRA, ORO, CHIP, CHIP_LUZ, CERRO, VENTANA,
       PIEL = 42, BRANQUIA = 47, OJO = 49, BLANCO, ROJO, FAROL = 53, LED = 77, PISTA = 162, COPO = 247 };

// ---------------------------------------------------------------- La música
// Una pieza son dos cadenas: la voz y su acompañamiento. Una letra es una nota de la escala de re mayor, de la A (re 2) a la ] (re 6);
// en minúscula, medio tono más arriba. Un número es lo que se espera antes de seguir, y lo que va entre ( y ) se toca dos veces. En un
// canon, tres manos leen la misma voz y el acompañamiento da vueltas hasta que la última llega al punto; las otras dos ahí acaban.
// Las notas salieron de las partituras del proyecto Mutopia.
typedef struct { const char *nombre; u8 dura, canon, fuerza; const char *voz, *fondo; } pieza;                 // dura: cuántos pasos es un 1; canon: cuánto espera cada mano
static const pieza piezas[] = {
    { "Canon en re\nPachelbel", 3, 64, 64,
      "X8W8V8U8T8S8T8U8V8U8T8S8R8Q8R8P8O4Q4S4R4Q4O4Q4P4O4M4O4S4R4T4S4R4Q4O4P4U4V4X4Z4S4T4R4S4Q4O4V4V6(U2V2)O2N2S2P2Q2O2V2U2T2U2X2Z2[(2Y2X2W)2V2U2T2S(2R2Q2P)2"
      "O2P2Q2R2S2P2S2R2Q2T(2S2R)2Q2P2O2M2T2U2V2U2T2S2R2Q2P(2T2S)2R2Q4X4W93V4X8[8Z8[8\\8]4V4U93T4V8V93V4V4Y4W4Z4(Z2X1Y1)Z1S1T1U1V1W1X1Y1X2V1W1X2Q1R1S1T1S1R1S1"
      "Q1R1S1R2T1S1R2(Q1P1)O1P1Q1R1S1T1R2T1S1T2U1V1S1T1U1V1W1X1Y1Z1X2V1W1X2W1V1W1U1V1W1X1W1V1U1V2T1U1V2O1P1Q1R1Q1P1Q1V1U1V1T2V1U1T2(S1R1)Q1R1S1T1U1V1T2V1U1V2"
      "U1T1U1V1W1V1U1V1T1U1V.H4O3Q3S3V3X3Z3]8",
      "HL2O2Q2O2EL2N2P2N2FJ2M2O2M2CJ2L2N2L2DK2M2O2M2AJ2L2O2L2DK2M2O2M2EL2N2P2N2" },
    { "Noche de paz\nGruber", 7, 0, 108,
      "(S3T1S2Q6)W4W2U6V4V2S(6T4T2V3U1T2S3T1S2Q)6W4W2Y3W1U2V6X6V3S1Q2S3R1P2O93",
      "(HOQ3R1HOQ2HLO6)LNR4LNR2LP6HLQ4HLQ2HOQ(6KOR4KOR2KMT3KNS1KOR2HOQ3HOR1HOQ2HLO)6LNR4LNR2LPU3LNR1LP2HLQ6OS2H4LOQ4LO2ELQ3ELP1EKN2HJ93" },
    { "O Tannenbaum\nAnschutz", 4, 0, 107,
      "S2V3V1V4W4X3X1X6X2W2X2Y4U4W4V6Z2Z2X2[6Z2Z2Y2Y6Y2Y2W2Z6Y2Y2X2X6S2V3V1V4W4X3X1X6X2W2X2Y4U4W4V8",
      "2A2L2O2Q2O2L2H2L2O2Q2O2L2B2K2M2P(2E2K)2A2L2O2Q2H2L2D2K2M2O(2E2K2N2P2N2K)(2A2L2O2Q2O2L)2H2L2O2Q2O2L2B2K2M2P(2E2K)2A2L2O2Q2" },
    { "Gimnopedia 1\nSatie", 22, 0, 122,
      "94X1Z1Y1X1U1T1U1V1S97X1Z1Y1X1U1T1U1V1S3U3X93S1T1t1W1V1T1V1t1T1V5V1W1w1Y1Z1t1V1W1V1T1V5V1Y3X3T1S1T(1U1V1W)4t3V3Y3w3T1t1w(1W1V1t)4t3V3",
      "(D1MOQ2A1LNQ2D1MOQ2A1LNQ2)DQ(1MOQ2A1LNQ2D)1MOQ2A1LNQ2D1MOQ2A1LNQ2C1LNQ2F1MOQ2BP1KM2B1MOR2A1iLO2E1LmP2A1KMP2A1HKMP2A1fILO2A1fJLO2A1Lmp2A1LmP2A1HKMP2A1f"
      "ILO2A1fJLO2B1MPR2C1LNQ2F1MOQ2B1NPS2B1LNQS2BQ1FLO1IMOR1EmPS3AOQS3B1MPR2B1LOpS2B1Lmp2B1mPS2B1LmpS2Bp1FLO1IMOR1EmPS3AOpS3" },
    { "Aria en re\nBach", 5, 0, 116,
      "X9999[2Y1X1W(2V2U)7T1S8Z99X2t2T2W2v2Z2Y2Y99W2T2S2V2U2Y2X2X93y2Z2V4V1W1X4W2W2V2(U2T2T1U1V6U2T2S97)U91V1U1T1U1S2Z93t4T4[6Z2Y2X2Y9X1W1V1U2T2s2T2U6V2W6X2Y"
      "8X4W2V2U2T2U2V1W1V4T97V91X2W2V2[93Z2y2X1W1Z2S4T6U1V1U6T2S8V93X2W2W93Y2X2X93Z2Y2Y97S91U2W2Y2Y2W2X91Y1Z1V91X2Z2{2[93V4U2W2Y8T4S4W2X1Y3X4W2V1U1T(4U2V)2V9"
      "7",
      "OSV4O4N4N4MT4M4L4L4KOT4K4kPT4k4LPS4L4K4K4J4Jt2T2It4PZ2t2oT4o4M4M4PT4PW2V2OW2X2OY2W2NPS4N4L4L4OS4O4N4N4M4Mr2S2kT4Ir4LPS4OQS4P4IPr4LNP2M2N2O4R2Q4LPS4OQS"
      "4P4IPr4LP97LPS4L4K4K4J2T2Jot2P2IQ2T2IS2R2oQ2R2oS2Q2Jo4MTv4PTW4P4O4O4NU2V2NW(2X2MY)2W2lX2V2MU2T2Ns2T2lU4MQT4KPT2O2IRT4JQs2P2MQ4M4L4L4kP4kT4JS2r2JS4IM4I"
      "P2Q2Or2S2OT4N4N4O4Pr4LPS4L2O2KN2O2KP2N2JS4JT2t2KT2U2KV4k4kU2T2LU2v2LW4l4lv2U2Mv2W2MX4I2v2PW2T2OP2T2OR2P2N4NP2S2LU4NS4O4OU2V2mO4m4M4MP4LQ4L4KOR4K4J4J4I"
      "P2M2IP2R2OT2S2OR2Q2NP2V2LU2T2OS4KT4LS4K4LR2Q2LR4OQ97" },
    { "Preludio en do\nBach", 6, 0, 95,
      "(O1Q1S1V1X1S1V1X1)(O1P1T1W1Y1T1W1Y1)(N1P1S1W1Y1S1W1Y1)(O1Q1S1V1X1S1V1X1)(O1Q1T1X1[1T1X1[1)(O1P1r1T1W1r1T1W1)(N1P1S1W1Z1S1W1Z1)(N1O1Q1S1V1Q1S1V1)M1O(1Q"
      "1S1V)1M1O1Q1S1V1Q1S(1V2M1P1r1V1P1r)1V(2N1P1S1U1P1S1U)(2m1Q1S1v1Q1S1v)(2M1P1T1W1P1T1W)(3P1R1U1P1R1U)(3O1S1V1O1S1V)(3M1O1R1M1O1R3M1O1R1M1O1R)(4N1R2N1R)4"
      "O1Q2O1Q4O1Q2(O1Q3m1O1Q1m1)(O1Q3M1O1Q1M1)O1Q(3M1O1p1M1O1p)(3N1O1P1N1O1P)(4N1P2N1P)(4O1Q2O1Q)(4O1R2O1R)(4N1R2N1R)(3M1O1r1M1O1r)(4O1S2O1S)(4O1R2O1R)(4N1R"
      "2N1R)(4m1Q2m1Q)4M1O1R(1O1M)2M7S1U1W1Y(1W1U)1S1U1P1R1Q1P1V97",
      "9999999999999999I8I(8L8L)8K8K8(K1l7)(J1L7)(J1K7)(I1K7)(E1I1L3L3)(H1J1L3L3)(H1L7)(D1K7)(d1H7)(e1K7)(E1K1L3L3)E1J1L3L3E1J(1L3L3E1I1L3L3E1I)1L3L3(E1i7)E1"
      "J1L3L3E1J(1L3L3E1I1L3L3E1I)(1L3L3A1H)1L3L3A1H1K8K2(K1I1)A1G96AHQS97" },
    { "Para Elisa\nBeethoven", 5, 0, 97,
      "(X1w1)X1U1W1V1T3O1Q1T1U3Q1s1U1V3Q(1X1w)1X1U1W1V1T3O1Q1T1U3Q1V1U1T4T3U1V1W1X3S1Y1X1W3R1X1W1V3Q1W1V1U3Q1X3X(1X3w)(1X1w)1X1U1W1V1T3O1Q1T1U3Q1s1U1V3Q(1X1w"
      ")1X1U1W1V1T3O1Q1T1U3Q1V1U1T3",
      "8F1J1M4C1J1l4F1J1M91F1J1M4C1J1l4F1J1M2F1J1M4H1L1O4E1L1N4F1J1M4C1J1Q3Q(1X3w)1X(91F1J1M4C1J1l4F1J1M)1" },
    { "Claro de luna\nDebussy", 6, 0, 133,
      "6Z6X8W2X2W95]2W2]3X6]5\\2]2\\95[2\\2[2W(2[2Z)4Y2Z2Y6X8X2Y2X2[(2X2W)4V2W2V6U92O5N1Q6O5N1Q1t6V91S1V4S1U1X5S1V4S1U1X1({6]6)w6(Z99)",
      "Q1S1U1X1Z1\\1X6Q6Q1s1U\\1W1]1z1\\6Q6Q1S1T[1V1X\\1Z1[3]3Q6P1R1SZ1U1W[1Y1Z6P6O1P1RY1T1VZ1W1Y6NSUX6G1K1MW1N1PX1R1TW6JNPs6L1M1OV1Q1SW1T1V6KOPV6J1L1MT1O1QU"
      "1S1T6IKNS3E(3A1E1H1J1L2C1G1J1L)3ES1i1L1m1p1R1pS6(H1L1O1Q3J1N1Q4)(LZ1m1p1S1t1w7)E6AX1E1H1J1L1O1Q2S2V2X2Z2]2OVX]99" },
    { "Claro de luna\nBeethoven", 5, 0, 87,
      "2(M2O4M2O4M2O4M2O4M2O4)m2P4m2P6P4M2O4M2N6N91M2O4M2O2Q4O2Q99Q4P2Q93R93Q93P6S6O91O6O6O2M8(M2O4)M2O(4N2P4N2P)4O2M2Q2O2T2Q2V2T2X2V2T2s2U2R2s2P2R2N2P91M2O2"
      "M2Q2O2T2Q2V2T2X2V2T2s2U2R2s2P2R2N2P91M4M2O2M91M99996M93M996",
      "FJ6J6J6J6EJ6J6J6J6DK6K6BK6K6CJ2l4J6CJ6I2l4CFH2J2M2J6J6J2M4CeJ(2N2P2J)2N2P2J2N4FJ2M2O2J2M2O2BK2M2P2K2M2P2EJ2L2O2J2L2O2EK2L2N2K2L2N2AHJ(2L4J)2L4J2L4CFH2"
      "J2M2J6J6CJ4C2CeJ6J6J6CJ4C2CFJ(99C4C2C97K2Cl2J2CI2CFH)2J8J2F2H2J4J2H2C2F2H2J2H(2F2C)2A2C2A2F(93CFHJ)996" },
    { "Sonata Patetica\nBeethoven", 9, 0, 109,
      "Q4P4S6R2Q2S2V2W2S6s2T4P3Q1S4o4R4Q1P1O1N1P4O2Q1S1X4W4Z6Y2X2Z2]2W2Z6z2[4W3X1Z4v4Y4X1W1V1U1W4V4Q",
      "HO1L1O1L1KN1L1N1L1JO1L1O1L1GP1L1P1L1HO1L1GP1L1FQ1O1Mr1O1LN1P1N1P1EN1P1N1P1DN1P1N1P1KN1L1N1L1JO1L1O1L1FL1J1L1J1BM1K1M1K1EK1K1K1K1AKN1L1HK1L1AJ1L3HOQ1LS"
      "1OQ1LS1KNP1LS1NP1LS1JOS1LV1OS1LV1GNS1LW1NS1LW1HOS1LV1GNS1LW1FMV1HX1FMV1Hy1EU1GW1IU1LW(1NU1PW)1DU1GW1IU1KW1NU1PS1NU1KS(1JV1LS)1FJS1MQ1JS1MQ1IKT1MR1KT1M"
      "R1EIR1LR1IR1LR1HR1LS1NR1LS1OQ4" },
    { "Nocturno op. 9 no. 2\nChopin", 6, 0, 108,
      "S2X8W2X2W6V4S2X4T2[4X2Z6Y4X2W6X4U2V6T6S2\\2[2Z1Y1X1Y1T1U1V91S2X6W1X1W1v1W1X1W2V5W1V1U1V1W1X1s1T1t1T1W1v1Y1X1{1[1X1Z6Y4X2W6X2X2U2V6T6S2\\2[2Z1Y1X1Y1T1U"
      "1V8",
      "2A2JO2LOQ2H2KN2lNR2A2JO2LOQ2G2JO2LOQ2F2Jo2LoQ2F2Jo2MoS2B2Im2Lmo2B2IM2KMP2E2IN2LNR2e2JP2NPQ2F2JO2MOQ2d2iO2MOp2E2IO2LOR2E2IN2LR2A(2JO2LOQ2H)2JO2LOQ2H2KN"
      "2lNR2H2JO2LOQ2G2JO2LOQ2F2Jo2LoQ2F2Jo2MoS2B2Im2Lmo2B2IM2KMP2E2IN2LNR2e2JP2NPQ2F2JO2MOQ2d2iO2MOp2E2IO2LOR2E2IN2LR2A2JO2LOQ2H2" },
    { "Gota de lluvia\nChopin", 6, 0, 132,
      "X3V1S8T4U93V4W3X1Y8X4X6W2V4U2V2X3V1S8T4U93[8Z4Y4U4X4W4V4T4R97Q97R8T4N4R(97Q)97",
      "H2L2OQ(2L2L)2L2PR2L2L2L2M2L2OQ2L2NR2L1S1T2L2L2L2OS2L2NS2L2P(2L2OQ)2L2H2L2OQ(2L2L)2L2PR2L2L2L2M2L99992EMP2L2L2L2LN2L2L2L2HLO(2L2L)2LO2LP2L1O1ELOP2L2LN("
      "2L2L)2L2ELNP(2L2L2L)2L2HLO2L2L2L2EL2L2L2L2ALO97" },
    { "Preludio no. 7\nChopin", 6, 0, 93,
      "4Q3R1P4P4P8T4r3S1V4V4V8Q4o3P1R4R4R8N4N3O1Q4Q4Q93Q3R1P4P4P8T4r3S1X4X4X8Q4Q3R1T4T4T8N4P3O1V4V4V8",
      "L4E(4EKLN)4EKLN8R4Ap3Q1(HLQ4)HLQ8L4EJ3K1(EIM4)EIM8K4AK3J1(EHJL4)EHJL8L4EN(4EKLN)4EKLN8R4Ap3Q1(HLOV4)FQSv8o4Bo3P1FKP4FIKO4EIKN8K4AK3J1ELOQ(4HLQ)8" },
    { "Preludio no. 4\nChopin", 8, 0, 86,
      "(2Q6R)2Q6R2Q6p(2P6Q)2P6Q2P6o4P1Q1S1R1M1P1(N6P2)O1N4N1S1R1(Q6R2)Q6R2Q2p2W2U2T1s1Y1s1s1T1V1Q1S1R1T1M1N3P1N6P2N8(M6N2)M8M8M8",
      "J2(HJM1HJM1HJM1HJM1)(GIM1GIM1)(GIl1GIl1)(fIl1fIl1)(fIL1)fhL1fhL(1FhL1FhL)(1FHL)(1FHk)(1FHK1FHK)(1FGK1FGK1FGK1FGK)(1eGK1eGK)(1EGK1EGK1EGK1EGK)(1EfK1EfK"
      ")(1EfJ1EfJ)(1DFJ)(1DFI1DFI1DFI)(1CFI)(1CeI)(1DFI1DFI)(1CeI1CeI)(1DFI1DFI)1CeI2K1J1l4(HJM1HJM1HJM1HJM1)(GIM1GIM1)(fIl1fIl1)(fhl1)fhL1fhL(1FhL1FhL)(1FHL"
      ")(1FHk)(1dFi)(1DFI)1C(1IKNP)1IKNP1HJlN(1HJM)1HJM(1IKM)1B1FGK(1CFJ)(1DFI)(1CFJ1CFJ)(1DFI1DFI)(1CFJ1CFJ)(1CeJ)(1CeI)(1DH1DH)(1Di)(1DFI)(1CFI)(1CFh)(1CFH"
      "1CFH)1bDH8CFGJ4CGJl4FHJ8" },
    { "Consuelo no. 3\nLiszt", 4, 0, 141,
      "99999993X6X93T3U3V3X3X96W3X3W3V992X2[2Z99X6X93T3U3V3X3X96w3Z3y3X992Z2]2\\99Z6Z93v3W3X3Z3Z96T3U3v3W3X3Y3Z3z3\\6[3[95Z2]2\\2w2X2[2Z2U2V2Y2X2r2S2T2U2V2X2"
      "X96W3X3W3V996",
      "(A2J2O2L2Q2O2L2J2O2L2Q2O2)A2J2O2L2Q2O2L2J2O2L2Q2O4k2O2M2Q2O2M2k2O2M2Q2O4K2N2L2Q2N2L2K2N2L2P2N4J2O2L2Q2O2L2J2O2L2Q1V1O4J2O2L2Q2O2L2J2O2L2Q2O2A2k2O2M2Q2"
      "O2M2k2O2M2Q2O4k2O2M2Q2O2G2k2O2M2p2N2C2L2Q2N2S2Q2N2L2Q2N2S1X1Q4L2Q2N2S2Q2N2L2Q2N2S2Q2C2L2o2m2S2o2m2L2o2m2S2o2D2K2P2M2R2P2M2K2P2M2R2P998E2J2O2L2Q2O2L2J2"
      "O2L2Q2O998E2k2O2M2Q2O2E2K2N2L2P2N2A2J2O2L2Q2O2L2J2O2L2Q2O2" },
    { "Traumerei\nSchumann", 7, 0, 102,
      "4O91N2O2Q2S2V2V8U2T2S2V2P2Q2R2T2O2P2Q2S2P93O91N2O2Q2S2X2X6W2V2U2V2X2T2V2U6t2T4U4N8O91N2O2Q2S2t2t8T2S2R2T4Q2R6Q2P6M8O2R91Q2R2T2V2Y2Y8X2W2V2X4U2V6U2T6Q6"
      "P4O91N2O2Q2S2V2V8U2T2S2V2P2Q2R2T2O2P2Q2S2P93O91N2O2Q2S2X2X6W2V4S2V(2P2Q2R2T)2M2N2O8",
      "L4A4EHJL96D1HO8L2K2EJ4EKN2J2I4CHL2EIN2HJO4EILN2F2E2D2BL2C2A4EHJL96e1NPQ93FM6HLp2IP2S2N2JLo2IkO2P2J2k1S1EL2F2D2BL2A4EHJL95EIR2FhQ2J2M2o2Q2h2IP6Ehm2FIM2"
      "P2K2fL2FK2M2I2FJL2K2I2B2C2D4HKMO95IM2JlU2N2Q2s2U2l2MT6IlR2JMQ2T2O2KP2JO2Q2M2lNP2MO2K2LN2E1L1A4EHJL96D1HO8L2K2EJ4EKN2J2I4CHL2EIN2HJO4EILN2F2E2D2BL2C2A4"
      "EHJL97BOPT93EJL4EKN2J2I4DIM2FJo2IKP4EIK2EL2AJ8" },
    { "De paises lejanos\nSchumann", 4, 0, 127,
      "(X6]6\\4U2Z6)X6]6[4V2Y6W6Z6X93X6Y6W6X6V6W6U6V6T6U6V4S2X4S2Z(6]6\\4U2Z6X)6]6[4V2Y6W6Z6X93",
      "(OQ2S2V2kp2T2V2LP2S4NR2S2W2)OQ2S2V2JO2S2V2K2T4MO2R2V2LO2R2V2LN2R2U2HL2Q2V2O2Q2V2MV2Q2T2IW2P2T2LU2P2KS2JV2O2S2KT2O2R2GT2N2R2Js2N2IQ2HS2O2Q2K2O2R2KL2P2S"
      "2JL2O2I2H2P4(OQ2S2V2kp2T2V2LP2S4NR2S2W2)OQ2S2V2JO2S2V2K2T4MO2R2V2LO2R2V2LN2R2U2HL2Q2V4Q2V2" },
    { "Melodia\nSchumann", 7, 0, 117,
      "X2W2V2U2T1V1U1W1V2S2Z2Y2X2V2U2T2S4X2W2V2U2T1V1U1W1V2S2Z2Y2X2V2U2T2S(4W2V2U4Y2X2W4[2Z2Y2X2W1Y1X1Z1Y3W1X2W2V2U2T1V1U1W1V2S2[2Z2Y2X2W1Y1U1W1V)4",
      "(O1S1R1S1Q1S1O1Q1R1P1S1R1Q1R1Q1P1Q1S1P1S1O1S1Q1S1P1S1Or1P1N1P1L2)R1S1Q1S1P1S1r1S1P1S1O1S1N1S1r1S1R1S1Q1S1P1S1O1S1N1S1O1o1PT1V1SU2OV1S1R1S1Q1S1O1Q1R1P1"
      "S(1R1Q)1O1R1V1Q1V1PU1S1OV1S1R1T1S1R1Q1S1O1Q1R1S1Q1S1P1S1r1S1P1S1O1S1N1S1r1S1R1S1Q1S1P1S1O1S1N1S1O1o1PT1V1SU2OV1S1R1S1Q1S1O1Q1R1P1S(1R1Q)1O1R1V1Q1V1PU1"
      "S1OV1S1R1T1S1R1Q1S1O2" },
    { "Cancion de cuna\nBrahms", 6, 0, 133,
      "Q2Q2S6Q2Q4S8Q2S2V4U6T2T4S4P2Q2R4P4P2Q2R8P2R2U2T2S4U4V8O2O2V8T2R2S8Q2O2R4S4T4Q2S6O2O2V8T2R2S8Q2O2R2S1R1Q4P4O8",
      "4(OQ4QSU8)OQS4QS8PR4LNP8PT4LN8PT4LNPR8LNPR93OQS8QSt4KMO93OQ93PT4LNP8OS8QSt4KMO93OQ93PT4SU4LNR4QS8" },
    { "Vals op. 39 no. 15\nBrahms", 3, 0, 83,
      "(Q9O3O3Q3)R3S3Q6P6Q9O3O(3S3T9Q3Q)3S3U3T3S6r6S9Q3Q3S3S9P3P3S3S9Q3Q3S3V9S3S3V3V9T3T3V3W9T3T3V3V3U3T6S6(X8O2Q2V2X2V2)Y3Z3X6W6X(8O2Q2V2X2X2[)8O2Q2V2X2X2]3"
      "Z3Y6W6V99",
      "(AL6EHJ3J3CEHJ3L3)AMO4R2DKLO6FHKO6ALO6EHJ6CEH3Q3(FOQ6FHJM3O3AEJO6)ENQ6EJNQ6FiMp6CNQ6EGJ3LN3CGLN6ENPR6EGK3LN3EGLN3R3ALOQ6EHJ3O3EHO6AQSt6HJm3OQ3HJOQ3t3D"
      "ORT6HKM3OR3HKOR6BPrT6HIkM3Pr3FkPr6EPR6EKOR6ELNR6(AS6EHJ2J2L2CEHQ2S2Q2)DTV4Y2DHSV6FHRV6ASV6EHJ2J2L2CEHQ(2S2T2FV6FHJ2J2L2AEHQ)2S2V2C6ERU6EKPR6AOQ6EHJ93" },
    { "Cancion de cuna\nSchubert", 8, 0, 124,
      "X4Z4W3X1Y4X2X2W1V1U1V1W4S4X4Z4W3X1Y4X2X2W1X1Y1W1V8W6W2X3W1V4Z4Y2X2W4S4X4Z4W3X1Y4X2X2W1X1Y1W1V99994",
      "HOV2S2VX2S2ELUY2S2UW2S2HOV2S2VX2S2ELUY2S2UY2S2HOV2S2VX2S2ELUY2S2UW2S2HOV2S2LRU2S2HQ2S2QV4LSU4LSUW2LSU2OSV3LU1J4QS4PU2OV2LSU6w2HOV2S2VX2S2ELUY2S2UW2S2H"
      "OV2S2LRU2S2HQ2S2QV2Z2OUWZ2S2PY1X1SY1W1OQVZ2SX2Q2S2OUWZ2S2PY1X1SY1W1OQVZ2SX2QV4" },
    { "Ave Maria\nSchubert", 7, 0, 99,
      "9993V9U1V2X91W2V93W6V2U2U2V9X3X4W1V1U2T1X1y2X6w4U2W4V2U1W1X1Y1W1U1V9X3W4U2T1v1X1Z1X1v1W7T1U1V1U1T1S9S3W4W2W2v(1W2X)1V6V3W4W2W1v1W1Y1X1W1V9V3W4W2X3X1W1"
      "X1Y3Y7T2W4W2V1U1V1w1W1V1W93V9U1V2X91W2V6",
      "AH1tX1XZ1Z{1XZ1tX1AH1TV1VY1Y[1VY1TV1AH1sU1UY1Yz1UY1sU1AH1SV1VX1XZ1VX1SV(1AH1QS1SV1VX1SV1QS)1F1Qr1rV1VX1r1Qr1E1QS1SV1VX1SV1QS1E1RU1UW1WY1U1RU(1F1QT1TV1"
      "VX1TV1QT)1D1RT1TW1WY1TW1RT1E1RS1S1TW1S1RS1AH1QS1SV1VX1SV1QS1AH1QS1SV1V1SV1QS1AH1Qs1sV1VX1sV1Qs1AH1QT1V1V1TV1QT1G1rT1TV1VX1TV1rT1G1rT1TU1Uw1T1rT1e1RU1U"
      "W1WY1UW1RU1e1RU1UW1W1U1R1F1QT1TV1VX1TV1QT1F1Qr1rV1V1rW1Qr1G1PS1SU1UW1S1PS1CJ1ST1Tv1v1Tv1ST1BI1SU1UW1WZ1UW1SU1BI1rV1VW1Wy1VW1rV(1EL1SU1UW1WZ1UW1SU)1EL1"
      "RU1UW1WZ1U1RU1EL1RU1UW1Z1UW1RU1EL1QV1V1XZ1VX1QV1EL1QV1VX1XZ1VX1QV1EL1RU1UW1WZ1U1RU1EL1RU1U1WZ1UW1RU1FM1QT1TV1VX1TV1QT1FM1OQ1QT1T1QT1OQ1EL1PS1SU1UW1SU1"
      "PS1CJ1Qs1sU1U1sU1Qs1BI1RT1TW1W1TW1RT1BI1RT1TW1WY1W1RT1DK1PR1RT1TW1RT1PR1FM1pr1r1V1rV1pr1EL1PS1SU1UW1SU1PS1EL1RS1SU1UW1SU1RS1AH1QS1SV1VX1SV1QS1F1Qr1rV1"
      "VX1r1Qr1E1QS1SV1VX1SV1QS1E1RS1SU1UW1SU1RS1AH1QS1SV1VX1SV1QS1" },
    { "Pavana\nFaure", 6, 0, 106,
      "97M7N1O7P1O2N2O2M2N7O1N2M2N4M996Q7R1S7T1S2R2S2Q2R7S1R2Q2R2P2Q6p2Q97M7N1O7P1O2N2O2M2N7O1N2M2N4M996O7P1Q7R1Q2P2Q2O2P7Q1O2N2O2M2M8M93",
      "(F2H2J2H2)F2H2J2H2D2J2M2J2E2I2L2I2C2I2L2I2D2H2K2HL2B2H2K2Hl2CJ2G2l2G2B2G2l2G2A2M2J2M2F2J2H2J2B2M2H2M2E2I2f2I2A2L2f2L2D2M2G2M2C2G2J2K2I2J2H2G2F2H2J2H2D"
      "2J2M2J2E2I2L2I2C2I2L2I2D2H2K2HL2B2H2K2Hl2CJ2G2l2G2B2G2l2G2A2J2H2J2f2L2H2L2F2L2H2K2E2K2f2J2D2J2M2I2C2I2Jl2I2F2C2F2H2G2F2" },
    { "Berceuse de Dolly\nFaure", 6, 0, 104,
      "97Z4Z6X2Y2Z2X2V2W2X2V4S4Z4Z6X2Y2Z2X2V2]2\\2[4Z4W4W6\\2]2W2\\2Z2[2\\2Z4W4W4W6X2]2[2]2W2\\2Z2\\4[4Z4Z6X2Y2Z2X2V2W2X2V4S4Z4Z6X2Y2Z2X2V2]2\\2[4Z4(]4]6[2Z2"
      "Y2)Z4Z6X2W2V2X4W4V8",
      "(AJ1L1EO1M1IKN2E2AJ1L1EO1M1IKN2E2AJ1L1EO1M1IKN2E2AJ1L1EO1M1IKN2E2)AJ1L1EO1L1FLOQ2F2Bk1O1IP1O1EILN2E(2EN1P1IS1Q1MOr2I2EN1P1IS1Q1MOr2I)2EN1P1IS1P1DPT2K2"
      "CP1Q1Gs1Q1FOQT2M2dO1P1IT1P1ENPS2L2GL1N1GP1N1HMQ2H2GQ1K1EL1K1KP2E2AJO(1L1EO1M1IKN2E2AJ1L1EO1M1IKN2E2AJ)1L1EO1M1IKN2E2AJ1L1EO1L1FLOQ2F2Bk1O1IP1O1EILN2E2"
      "CL1N1HP1N1JmO2H2DM1o1HQ1o1KOP2H2Em1p1HR1p1LmQ2H2FO1Q1HS1Q1MOR2H2GP1r1LT1r1NRS2L2H1Q1LS1Q1FOQT2M2DM1Q1KT1Q1ENRS2L2A1J1O1L1Q1O1L1J1" },
    { "Siciliana\nFaure", 5, 0, 86,
      "2(M2M2O1M1Q2O1Q1T2V1Q1T1U1T2U1P1Q1P1Q2Q3P1r2Q3P1r2Q2N2N2Q2N4M2M2O1M1Q2O1Q1S2t1m1P1T1S2T1M1o1M1S2r1M1O1M1R2Q2N2O2M2M2M2M6)(v1M1Q1T1U2V1M1P1W1w2X1R1U1R1"
      "S2T2m2Q2O3M1N2O2O1P1p2Q2N1r1s2T6)T(1N1R)2Q(1M1O)2V1O1p1U1T2U1N1P1T1s2T(1N1R)2Q(1M1O)(2O2N)3N1Q1s1T(1N1R)2Q(1M1O)2V1O1p1U1T2U1N1P1T1s2T(1N1R)2Q(1M1O)(2"
      "O2N)6M2M1O1Q1T1[6",
      "J2F1J2J3E1L5k6L6(H1L1O4)C1l2l2l5J2F1J2J3E1L5D6C6I6C1l2l3F3J2J5J2F1J2J3E1L5k6L6(H1L1O4)C1l2l2l5J2F1J2J3E1L5D6C6I6C1l2l3F3J2J7(k6K6L6H1L2L3D1H1J4I1K5C1l"
      "5FOQ6)L6F6K6J6L6F6I1K2K3J2l4L6F6K6J6L6F6I1K2K3CGJ6F1J5F6" },
    { "Apres un reve\nFaure", 5, 0, 107,
      "99Q6T6U6V8U2T2V2U2T2T93S6t3P3t6T3s3T9T3S4R2Q8(R2S2)T2Q99Q6O4P2Q4R2S8P2P2P2o2P2R93Q6T6T9s3S6O6O6P8(p2R2)S2S9Q3O3P3Q8P2O2P2Q2R2Q99M9999",
      "(MOQ3MOQ3MOQ3)MO(3MOQ)3MOQ(3LNOQ)3BMOQ(3kMOQ)3kMOQ(3kMOP)3EMNP(3KMNP)3KMNP(3KLNP)3AKmP3Km(3KmP)(3Jmo)3DKMo(3KMo)3KMo3GKMP3KMP3CJlN(3IJlN)3IJlN(3IKMN)("
      "3IJlN3IJlN3IJlN)3FJMO3JMO3JM(3JMO)3JMO3fILP(3ILP)3ILP3IL3ILP3EKmP(3KmP)3KmP(3Jmo)3DIMP3IMP(3IMO)3IMN3IlN3CHLO3HLO3HL3HLO3FJM3JMO3eKO3KOP3EKOP3KOP(3KNP"
      ")3AJLO(3JLO)3JLO3CJL3JLO(3IJlO)(3IJlN)(3HJM)(3GJM)(3GJl)(3GIJl)3FHJ(3HJM)(3HJM3FHJM)99" },
    { "Gnossiana 1\nSatie", 3, 0, 109,
      "8Q4S4r8Q7Q1p96Q1p996Q4S4r8Q7s1T96s1T996Q4S4r8Q7Q1p96O1N96M1N7M1N995O1N7N1(M97)M97M92(O1P96O1N96)O1N7N1(M97)M97M7(O1P96O1N96)O1N7N1(M97)M97M93Q4r4s4T4U"
      "4w4U4T7U1T995U1T96T1s96R1Q96Q1p96O1N7N1(M97)M97M8",
      "(F8HJM97HJM8F8HJM97HJM8F8HJM97HJM8)C8EGJ97EGJ(8F8HJ97HJ)93(B8FIK97FIK8B8FIK97FIK8F8HJ97HJ8F8HJ97HJ8)(F8HJM97HJM8F8HJM97HJM8)(F8HJ97HJ8)" },
    { "Romance\nanonimo", 6, 0, 95,
      "(Q3Q3)P3O3O3N3M3M3O3Q(3T3T)3S3R3R3Q3P3P(3Q3R)3Q3s3R3Q3Q3P3O3O3N3M(3N3N)3O3N(3M3M)9(o3o3)N3M3M99(r3r3)s3r3r3Q3Q3Q3r3s(3T3T)3s3S(3r3r)3Q3P(3o3o)3P3N(3M3"
      "M)6",
      "(F1J1H2J1H2J1H1F1J1H2J1H2J1H1F1J1H2J1H2J1H1)(B1M1K2M1K2M1K1)(C1N1l2N1l2N1l1)(F1J1H2J1H2J1H1)C1(J1I2)J1I1e1(J1I2)J1I1F1J1H1C1J1H1A1J1H1F9(F1J1h2J1h2J1h"
      "1)B(1I1G1l)1I1G1Bl1I1G1L1I1G1l1I1G(1C1N1l2N1l2N1l)(1F1o1M2o1M2o1M1F1o1M2o1M2o1M)(1B1M1k2M1k2M1k)(1C1l1J2l1J2l1J)1F1J1h1C1J1h1a1J1h1F6" },
    { "Adelita\nTarrega", 6, 0, 141,
      "[2z2Y8Z2Y2U8Y2X2s4V6T2Q2T2V2X2[2z2Y8Z2Y2U8Y2X2s4V4T93(v6X2T2U2)v2X2[2z4y4X2W2U2s2Q2o4T4T4o2Q2v2s1T5Q2r2Q4s4T8",
      "F8TV4I8RT4J8Ps3U1F93F8TV4I8RT4J8Ps4OQ4F8(F4oQT4Ir4)FQT8NT4JPs93F4Q4IMr2N2F8Kp4J2P2o4JNP4MoQ4F4" },
    { "Vieja cancion francesa\nChaikovski", 6, 0, 133,
      "Q2T2U2V(2W2X6X2W2X2Y)2W2X2Y1X1W2V2U7T1T6Q2T2U2V(2W2X6X2W2X2Y)2W2X2Y1X1W2V2U7T1T8T4T2U2V6V2W4W4U6U2X6X2Y2Z1Y1X2W2V4U2T2U6Q2T2U2V(2W2X6X2W2X2Y)2W2X2Y1X1"
      "W2V2U7T1T8",
      "2MO2P2Q2P2(O4M4R4P4)O4M4lP4J4MO4F4MO2P2Q2P2(O4M4R4P4)O4M4lP4J4MO8I2M2P2R2F2M2P2R2I2M2P2R2J2N2P2s2MO2Q2T4PRT8QT8Qs4J4MO2P2Q2P2(O4M4R4P4)O4M4IMR4JlQ4FJO"
      "8" },
    { "Plegaria matinal\nChaikovski", 6, 0, 101,
      "Q4Q6P2R4Q8P4O4P4Q93Q4M6P2P91N2O4O4T3P1P93Q4Q6P2R4Q6Q2R4S4T4U8U4s4T6r2S4Q4R4Q3P1P4N4O8V4U3R1R4Q2P2Q8O4N97M8M8N4O97O4Q4S93",
      "HLO4HLO6ELN2FKO4HLO8ELN4FJM4DFM4CGl93aFL4BFk4A4EGK4AEJL4BK4CHL4DHM4dIO4EIO4N2M2LN(4HLO)6ELN2FKO4HLO4m2O2MO4LOQ4KOR2J2iNr93INQ4hMQ4HP4GLP4HLO4FKO4DHM8E"
      "L2K2AJ2A2A2A2AEQ2A2AeR2A2A2A2AN2A2AEO2A2A2A2AEJ2A2AeK2A1K1AK2A2AGJ2AI2AEHJ2A2ADH2A2ACHL2A2Abk2A2A2A2ABK2A2AJ4E4J4AEJL8O4AEOQ93" },
    { "Gondola veneciana\nMendelssohn", 5, 0, 102,
      "99992N9995O2P2Q6Q6Q91Q2Q2V2U2T2S2R2Q6M6O91P2Q6T6s6U95O2P2Q6Q6Q91Q2Q2V2U(2T2S2R2Q)2p2Q2O2Q2M91N6N2M91",
      "C(2F2C2FH2C2FH2J)2Fl(2C2eG2C2eG2J2F)2C2GI2IK2C2HJ2GI2C2FH2eG2FH2GI2F(2C2FH)2J2F(2C2eG)(2J2F2C2FH2C2FH)2J2F(2C2FH)2J2A(2C2FH)2J2C2C2GI2IK2C2HJ2GI2C2FH2"
      "eG2FH2GI2F(2C2FH)2J2F(2C2eG)(2J2F2C2FH2C2FH)2J2A(2C2FH)2J2C2C2GI2Cl2GI2J2F(2C2FH)2" },
    { "Minueto\nPetzold", 6, 0, 93,
      "S2O1P1Q1R1S2O2O2T2R1S1T1U1V2O2O2R2S1R1Q1P1Q2R1Q1P1O1N2O1P1Q1O1P6S2O1P1Q1R1S2O2O2T2R1S1T1U1V2O2O2R2S1R1Q1P1Q2R1Q1P1O1P2Q1P1O1N1O6X2V1W1X1V1W2S1T1U1S1V2"
      "T1U1V1S1r2Q1r1P2P1Q1r1S1T1U1V2U2T2U2P2r2S6S2O1N1O2T2O1N1O2S2R2Q2P1O1N1O1P3M1N1O1P1Q1R2Q2P2Q1S1O2N2O6",
      "HJL4I2J6K6J6I6H6L2J2H2L2E1K1J1I1J4I2H2J2H2K6J2K1J1I1H1I4G2H4J2K2L2E2H4A2H6G6F2H2F2I4B2I6J2L2k2L2G2I2L2E2K2J2L2J2K2M2K2J2I2H2L6EL4G2F2H2G2H2C2E2HJL2E2A"
      "2" },
    { "El invierno\nVivaldi", 8, 0, 101,
      "V2Z1Y1X2W1V1W2S4S2Y1X1W1V1U2Y2Y2X4X2W2X1Y1Z2[1\\1V2W1X1Y2Z1[1U2V1W1X2Y1Z1T2U1V1W2X1V1U5S1r1S1W5S1r1S1X5S1r1S1y5W1V1W1Z2S4Z2Z1Y1X1W1V1U1T1S1T6S2S8W1U1T"
      "1S1X1Y1Z1X1W2S4U1V1W1U1T1S1X1Y1Z1X1W2S4W1Z1X2W1V1U3V1V996V97",
      "HS1V1HX1V1HS1V1HX1S(1ES1U1EW1U)1ES1U1E1U1ES1U1EW1U1HS1V1H1V1HS1V1H1S1GU1Y1G1W1G1Y1GX1W1F1X1F1V1F1X1FW1V1E1W1E1U1E1W1EV1U1D1V1D1T1d1V1dU1T(1ES1U1EW1U1E"
      "S1U1EW1U)(1HS1V1HX1V)1HT1W1Hy1W1HT2Hy1T1ES1U1EW1U1ES1U1EW1S(1BS1T1BW1T)1Br1T1BW1T1Br1T1BW1r(1EP1S1EU1S)1ES2EW1U1ES1V1EX1S(1ES1U1EW1U)1ES2EW1U1ES1V1EX1"
      "S1ES1U1EW1U1ES1U1E1S1AS1V1AX1S1ES1U1EW1U1AS1V1AX1V1AS1V1AX(1S1AQ1S1AV)1S(1AO1Q1AS1Q)1AO97" },
    { "Ave verum\nMozart", 9, 0, 116,
      "S4V2Q2S2r2R4R2T2S2R2R2Q2Q4P6P2Q2Q2R2R2R4Q2Q2P8P6S2S2r2r4P2r4T2T2S2S2S2V91U2T2S2S4r2r2S8S6S2S2s2s4s2V2t2s2s2S2S4R6R2R2s2S2R2R4p1P1p2P8Q6Q2Q2P2O2R2R6R2R"
      "2Q2P2S2S91R2S2T2Q4P3Q1R4R4V8V4v4W2T2U2V2U2T1S1V2R2Q4P3P1O8",
      "(HLQ4)(HMP4)GLP2R2GLQ2P2HLP2O2HLO4LN6LN(2HLO)(2GLP)2HLP4O2HLO2LN8LN6(LNP2)MO2MOP4kM4I2IOr2iOr(2JN)8MOr4NPS4OQ2HNQ2IMP6IMP2LNP8LNP6(LNP2)K2KNP2m2fmP2l2"
      "L(2fKP)(2iLp)4iMO6iMO2INP2HOp2GP2LNP2lNP4LO1N1kO2LN8O6O2KMO2N2M(2KMP)2JL2IK(2LNP)2O2N(2LNQ)2KM2JL(2MO)4LOQ2kOP2LO4N2L1N1MO93LmQ4lOR4LmQ4kMP2O2N2M2KL2O"
      "1N1JLO2MO2LO4KN2L1KN1HJ8" },
    { "Sonata en la\nMozart", 5, 0, 90,
      "Q3R1Q2S4S2P3Q1P2R4R2O4O2P4P2Q4S1R1Q4P2Q3R1Q2S4S2P3Q1P2R4R2O4P2Q4R2Q4P2O6S3T1S2T4T2V3U1T2T2S2S2S2Q2O2S2R2P2S2Q2O2Q4P2Q3R1Q2S4S2P3Q1P2R4R2O4P2Q4R2Q4P2P4"
      "Q2Q4R2S4T1U1O4Q1P1O6",
      "HL3I1HL2JL4JL2GL3H1GL2IL4IL2FL4FL2GL4GL2HL4DP2EO4N2HL3I1HL2JL4JL2GL3H1GL2IL4IL2FL4GL2HL4DMP2ELO4EKLN2AJL6H2J2L(2H2K2M)2H2J2L2HJ6GK6HJ4Fk2ELO4N2HL3I1HL"
      "2JL4JL2GL3H1GL2IL4IL2FL4GL2HL4DMP2ELO4ELN2ALN4O2AHLO4BILN2CJLO4DK2EJ4EKN2HJ6" },
    { "Estudio en si menor\nSor", 7, 0, 88,
      "O1M2M1O1M1Q1O2O1Q1O1P1N2N1P1N1O1M2M1O1M1N4N2O1M2M1O1M1P1M2M1p1M1Q1N2N3O1M2M1O1M1Q1O2O1Q1O(1P1N2N1P1N1O1M2M1O1M)1N4N2M1O2M3Q1O2O1Q1O1P3N1P1N1O1M2M1O1M1"
      "N4N2O1M2M1Q1O1P1N3N2O1M2M1O1M1N1Q2N3o4o2P4M2N4N2O4O2m4m2R2P2m2M4M6N1Q1O1M2M1O1M1Q1O2O1Q1O1P1N2N1P1N1O1M2M1O1M1N4N2O1M2M1O1M1P1M2M1p1M1Q3N2N1Q1O1M1O1R1"
      "O1r1p1M1p1r1p1s1P1N1P1s1P1T1M1O1M1T1M1R1N1M1N1R1N1Q1O1M(1O1Q)1N2N1Q2M4",
      "F2J6J6J6J5l1J1l2l3J6K6l2J1l1F2J6J6J6K6K2I4J5l1J1l2l3J2F4J5L1J6J5l1(J1l2l3J6)l2J2G1L1J1L2L1B1K1I1K2K1E1K1I1K2K2H1J1L2L1B1K1I1K2(K1I1)K1I1K1b1k1H1k2k1Cl"
      "1G1J1l3F2J6J6J6J5l1J1l2l3J6K5J1l2I2H6G6J6K6I6J6C2l2I1l1FH4" },
    { "Greensleeves\nanonimo", 5, 0, 80,
      "M2O4P2Q3R1Q2P4N5M1N2O4M2M4M2N91M2O4P2Q3R1Q2P4N5M1N2O3N1M8M6M6S6S3r1Q2P4N5M1N2O4M2M4M2N93S6S3R1Q2P4N5M1N2O3N1M8M6M4",
      "FHJ2FJM4GIL2HL4HJO2ELN2L2EIL2EGL4eIK2FHJ4FHJ2DI3l1DF2CJl6CJ4FHJ2FJM4GIL2HL4HJO2ELN2E2EIL2EGL4GIK2FHJ4BIK2CGJl3k1CGJl2(FHJ6)JN6HLQ3P1HLO2ELN4EIL2EGL4eI"
      "K2FHJ4FHJ2DI3l1DF2CJl4CGJl2CJ6JN6HLQ3P1HLO2ELN2E2EIL2EGL4eIK2FHJ4BIK2CGJl3k1CGJl2FHJ6FHJ4" },
    { "Una rosa ha brotado\nPraetorius", 9, 0, 100,
      "(S4S2S2T2S2S4Q4R4Q2P2P2M2O6N2O4)Q2P2N2O2M6S2S2S2T2S2S4Q4R4Q2P2O4N2O6",
      "HJO4(HJO2)KO2HJO2EIN4FHM4DHM4HJL2GL2FK2J2J2EL4I2HJL(4HLQ)2HJO2KO2HJO2EIN4FHM4DHM4HJL2GL2FK2J2J2EL4I2HJL4JLO2IKM2JL2HJL2Ik2EGL1FH1GIL2EIN2GIP2HJO2DKO2H"
      "JO2EIN4FhM4BIM4CLO2DKM2EJL4EIL2HJL6" },
    { "En el crudo invierno\nHolst", 9, 0, 93,
      "Q2Q3R1S2Q2P4O4P3Q1P2M2P8Q3R1S2Q2P4O4P2Q2P3O1O8R3Q1R2S2T2T2Q4S2Q2P2O2N6Q2Q3R1S2Q2P4O4P2Q2P3O1O6",
      "HLO2HLO3ILO1JLO2HL2(FJM4)DIM3EFM1DFM2CHL2BHK4EG4HL3ILO1JLO2HL2(FJM4)(DMO2)EKN3HJ1HJ8FKO3HLO1FKO2EJm(2DKM)2FJO4CHO2CLN2DKM2DJM2EIL6HL2HL3ILO1JLO2HL2(FJ"
      "M4)DMO4EKN3HJ1HJ6" },
    { "Adeste fideles\nWade", 9, 0, 130,
      "V2V4S2V2W4S4X2W2X2Y2X4W2V2V4U2T2U2V2W2X2U4T3S1S8Z4Y2X2Y4X4W2X2V2W2U3T1S(2X2X2W2X2Y2X4W)2X2Y2X2W2V2U4V2Y2X4W3V1V6",
      "OQS2OQS4Q2OQS2NPS4NP4OS2NPS2OS2KOT2LOS4LNS(2MOQ)2r2LPS2IPr2LPS2JO2GNS2HMS2IPS4IOr3LN1LN8QS4PRT1U1OSV2PRV2U2OSV4NPS2OS2MQT2KRT2LPS3O1LN99(OS2)NS2OS2PS2"
      "OS4NS2OSV2PRT1U1OSV2NPS2MPS1r1LPS2K2JOS2KOT2LOS4LNS3HOQ1HOQ6" },
    { "Suite para chelo\nBach", 6, 0, 94,
      "Q1Q4Q1P1O1N1O2M1N1O1P1Q1R1S1Q1O1N1O1M6M1N1O1P1Q1R1P1O1N1O1M1N1O3N1O1P1Q1R1P1Q1O1O9Q1R1Q1P1O1P1Q1R1P1O1N1O1P4R1Q1P1O1N1O1M1M91M1O1N1P1O1N1M1N1O1r1O1N1O"
      "1r1M1N1O1M2O1N3M1N2O1M1N2N1O1P1Q1R1P1Q4Q1O1P1N1O1M1O1P1Q1r1S1Q1r1M2M1r1P1Q1S1r1P1S1Q1r1P1T1O1N3S1P1O1N1M2P1O1M1N2P5O991M1N1O1P1r1S1T1P1V3V1U1T1U1S1P1S"
      "2N1P1R(1Q3P)1O1N1M1S1r1T1P1O1N9N1P1r1S1P1N5P1P4P1N1O1P2M1N1O1P1N5O1N1O1P1Q1R1S1Q1P1O1m1M1m1S1M4R5R1Q1R1S1Q1R1P1o2M2Q5M1N1o1P1R1Q1P1S5M1m5M1Q1S1R1Q1R3Q"
      "1P1O1m1M1m2p1P1p1R1S999999999",
      "1HL9L94L1K1J1K1L95I1L91L1L1J1J1H1H97l92J1J1H1H1F1F3J991I4L3L4L8L1H1L96H994L5L2K1J4L1K1J1I1H1L1K1I1J1H1L1G1F1H1I1J1k1L92L8L8HL94L1I1k1E3I1L7L1E4L4L4L6L"
      "1K1J1L98K3I1J1K1E94L1K1J1K91J1K1L3I1h8IM9L9999999995" },
    { "Aire de Londonderry\ntradicional", 10, 0, 102,
      "N1O1P1Q3P1Q1T1S1Q1P1O1M3O1Q1R1S3T1S1Q1O1Q1P5N1O1P1Q3P1Q1T1S1Q1P1O1M1l1M1N1O1P1Q3R1Q(1P1O)5S1T1U1V3U1U1T(1S1Q)1O3S1T1U1V3U1U1T1S1Q1P5S1S1S1X3W1W1V1T1V1"
      "S1Q1O3N1O1P1Q1T1S1Q1P1O1M1N1O8",
      "3A2L2O2Q2D2K2M2O2A2L2O2Q2E2K2N2P2H2L2m2Q2D2K2M2O2A2L2E2K2A2L2O2Q2H2L2D2K2F2J2M2O2H2L2D2K2B2k2E2K2A2L2D2K2A2L2F2J2C2L2E2K2A2L2O2Q2" },
    { "Amazing Grace\ntradicional", 12, 0, 135,
      "S2V4X1V1X4W2V4T2S4S2V4X1V1X4W2Z4X2Z3X1Z1X1V4S2T3V1V1T1S4S2V4X1V1X4W2V7",
      "2A1L1O1Q1O1L1H1L1m1Q1m1L1D1K1M1O1M1K(1A1L1O1Q1O1L)1F1J1M1O1M1J(1E1K1N1P1N1K)1A1L1O1Q1O1L1D1K1M1O1M1K1A1L1O1Q1O1L1F1J1M1O1M1J1E1K1N1P1N1K1A1L1O1Q1O1L2" },
    { "Auld Lang Syne\ntradicional", 8, 0, 120,
      "S2V3V1V2X2W3V1W2X2V3V1X2Z2[6[2Z3X1X2V2W3V1W2X2V3T1T2S2V6[2Z3X1X2V2W3V1W2[2Z3X1X2Z2[6[2Z3X1X2V2W3V1W2X2V3T1T2S2V8",
      "(2A2O2Q2O2E2N2P2N2H2m2Q2m2D2M2O2M2A2O2Q2O2E2N2P2N2F2M2E2N2A2O2Q2O)2" },
};
enum { PIEZAS = sizeof piezas / sizeof *piezas, GRAVES = 12,     // Las doce notas más graves no tienen LED
       BLOQUE = 64, PASO = 28, VOCES = 16 };                     // Las muestras se calculan de 64 en 64; un paso son 28 bloques
static const u8 tecla[GRAVES + NOTAS] = { 38, 40, 42, 43, 45, 47, 49, 50, 52, 54, 55, 57,                    // La de un piano: 69 es el la de 440 Hz
    59, 61, 62, 64, 66, 67, 69, 71, 73, 74, 76, 78, 79, 81, 83, 85, 86 };

// Quién toca: las tres voces, el bajo y las dos manos del arpa; y de qué lado se oye: izquierda, derecha o en medio
enum { BAJO = 3, ARPA = 4 };
static const u8 lado[6] = { 0, 1, 2, 2, 0, 1 };
typedef struct { u32 fase, paso; s32 a, b, sube; u16 cae; u8 quien, faltan; } voz;             // a: su fuerza, 65536 veces; b: la de su brillo
static voz voces[VOCES];
static s16 seno[1024], onda[1024];
static u32 tonos[12];
static s32 mezcla[3][BLOQUE], largos[2][BLOQUE];                 // Izquierda, derecha y en medio; y lo que devuelve el cuarto
static s32 cuarto[4][1800], pasa[2][700], filtro[4];
static u32 donde[6];
static const pieza *toca;                                        // La que suena, y qué va leyendo cada mano: las voces y el acompañamiento
static struct { const char *va, *otra; u32 espera; } mano[4];
static const char *vuelve;
static u32 cuenta;
static volatile u8 pista[GRAVES + NOTAS][TRECHOS], led[NOTAS], farol[8];      // Un bit por mano: quién va pasando por cada trecho, y quién llegó
static volatile u32 callado;                                     // Hace cuántos pasos se acabó
static u8 fresca[4];

static u32 suena(const voz *v) { return v->faltan ? ~0u : (u32)v->a; }                         // La que apenas empieza cuenta como la más fuerte
static u32 tocar(u32 nota, s32 fuerza, u32 quien, u32 cae) {     // En la voz que menos se oiga. Da cuánto avanza por muestra
    voz *v = voces;
    for (voz *o = voces; o < voces + VOCES; o++) {
        if (o->quien == quien && o->faltan < 4 && o->cae < 700) o->cae = 700;                  // Su nota anterior se apaga, como al soltar una tecla
        if (suena(o) < suena(v)) v = o;
    }
    fuerza = (fuerza * toca->fuerza >> 6) << 14;                  // Con 64, la que se pide: así suenan parejas
    v->fase = 0; v->a = 0; v->b = fuerza; v->sube = fuerza; v->faltan = 4; v->cae = cae; v->quien = quien;
    return v->paso = tonos[nota % 12] << (nota / 12 - 2 - (toca->canon > 0));                  // El canon, una octava más abajo
}

static void lee(u32 v) {                                         // Lo que le toca a una mano en esta unidad: sus notas entran al chip
    if (mano[v].espera && --mano[v].espera) return;
    for (;;) {
        u32 c = (u8)*mano[v].va;
        if (!c && (v < 3 || !vuelve)) return;
        if (!c) { mano[v].va = vuelve; continue; }
        mano[v].va++;
        if (c >= 'A') pista[(c & 31) - 1][0] |= (c & 32 ? 17 : 1) << (v < 3 || toca->canon ? v : 1 + (c & 1));                   // Con otros cuatro bits: medio tono más
        else if (c == '(') mano[v].otra = mano[v].va;
        else if (c == ')') { if (mano[v].otra) { mano[v].va = mano[v].otra; mano[v].otra = 0; } }
        else if (c != '.') { mano[v].espera = c - '0'; return; }
        else if (v < 2) mano[v].va = "";
        else { mano[3].va = ""; vuelve = 0; }
    }
}

// Un paso: todo lo que va por las pistas avanza un trecho, y lo que sale por la otra punta suena
static void paso(void) {
    static u32 turno;
    u32 arpa = 0;
    for (u32 n = 0; n < GRAVES + NOTAS; n++) {
        u32 llega = pista[n][TRECHOS - 1];
        for (u32 k = TRECHOS - 1; k; k--) pista[n][k] = pista[n][k - 1];
        pista[n][0] = 0;
        if (n >= GRAVES) led[n - GRAVES] |= llega;
        for (u32 v = 0; v < 4; v++) if (llega >> v & 1) {
            u32 nota = tecla[n] + (llega >> v >> 4 & 1), alto = n - GRAVES;
            if (n < 8) { tocar(nota, toca->canon ? 9000 : 6000, BAJO, 40); farol[n] = 1; fresca[BAJO] = 6; }
            else if (v > (toca->canon ? 2 : 0)) {                // El acompañamiento, con una mano y luego con la otra
                tocar(nota, !toca->canon ? 3200 : mano[0].va == toca->voz ? 5000 : 2600, ARPA + turno, 110);
                arpa = 1;
                if (v < 3) { fresca[v] = 4; if (n < GRAVES) farol[n - 7] = 1; }
            } else {
                u32 hz = ((tocar(nota, 9500 - 200 * alto, toca->canon ? v : 2, 90 + 7 * alto) >> 9) * 375 + 32768) >> 16, cifras = 0;
                fresca[v] = 4;
                for (u32 s = 0; s < 16; s += 4) { cifras |= hz % 10 << s; hz /= 10; }
                if (!v || !*mano[v - 1].va) DISPLAY = cifras;    // La voz que va adelante, en Hz: un dígito cada 4 bits
            }
        }
    }
    turno ^= arpa;
    callado++;
    if (++cuenta >= toca->dura) {
        cuenta = 0;
        for (u32 v = 0; v < 4; v++) { lee(v); if (mano[v].espera || *mano[v].va) callado = 0; }
    }
    u32 l = 0;
    for (u32 v = 0; v < 4; v++) if (fresca[v]) { fresca[v]--; l |= 1 << v; }
    LEDS = l;                                                    // Los de verdad: las tres voces y el bajo
}

static void bloque(void) {                                       // Las 64 muestras que siguen, a la cola
    static u32 van;
    if (++van == PASO) { van = 0; paso(); }
    for (u32 k = 0; k < BLOQUE; k++) mezcla[0][k] = mezcla[1][k] = mezcla[2][k] = largos[0][k] = largos[1][k] = 0;
    for (voz *v = voces; v < voces + VOCES; v++) {
        s32 a = v->a, b = v->b, da, db = -(b >> 5) >> 6, *m = mezcla[lado[v->quien]];
        if (v->faltan) { v->faltan--; da = v->sube >> 6; }       // Sube en 5 ms, para que no truene, y luego cae sola
        else { da = -(s32)((u32)a / 65536 * v->cae) >> 6; if (a < 1 << 22) { v->a = 0; continue; } }
        u32 f = v->fase, p = v->paso;
        for (u32 k = 0; k < BLOQUE; k++) {
            m[k] += (onda[f >> 22] * (a >> 16) + seno[f << 2 >> 22] * (b >> 18)) >> 15;
            f += p; a += da; b += db;
        }
        v->fase = f; v->a = a; v->b = b;
    }
    static const u16 mide[6] = { 1548, 1623, 1695, 1760, 245, 605 };                           // El eco del cuarto: cuatro vueltas que nunca coinciden
    for (u32 c = 0; c < 4; c++) {
        s32 *q = cuarto[c] + donde[c], *final = cuarto[c] + mide[c], lento = filtro[c];
        for (u32 k = 0; k < BLOQUE; k++) {
            s32 y = *q;
            lento += (y - lento) * 5 >> 3;
            *q++ = ((mezcla[0][k] + mezcla[1][k] + mezcla[2][k]) >> 2) + (lento * 222 >> 8);
            if (q == final) q = cuarto[c];
            largos[0][k] += y; largos[1][k] += c & 1 ? -y : y;
        }
        filtro[c] = lento; donde[c] = q - cuarto[c];
    }
    for (u32 c = 0; c < 2; c++) {
        s32 *q = pasa[c] + donde[4 + c], *final = pasa[c] + mide[4 + c];
        for (u32 k = 0; k < BLOQUE; k++) {
            s32 y = *q, x = largos[c][k] + (y >> 1);
            *q++ = x; largos[c][k] = y - (x >> 1);
            if (q == final) q = pasa[c];
        }
        donde[4 + c] = q - pasa[c];
    }
    for (u32 k = 0; k < BLOQUE; k++) {
        s32 e = mezcla[2][k] * 3 >> 2, i = e + mezcla[0][k] + (mezcla[1][k] >> 1) + (largos[0][k] >> 2), d = e + mezcla[1][k] + (mezcla[0][k] >> 1) + (largos[1][k] >> 2);
        i = i > 32767 ? 32767 : i < -32768 ? -32768 : i; d = d > 32767 ? 32767 : d < -32768 ? -32768 : d;
        SONIDO = SONIDO_MUESTRA(i, d);
    }
}
static void __attribute__((interrupt("machine"), aligned(4))) atender(void) { while (SONIDO >= BLOQUE) bloque(); }    // Leído, cuántas caben

static void escribe(u32 fila, u32 columna, const char *s) {      // En la terminal; \n baja al renglón de abajo
    while (PANTALLA & 1) {}
    PANTALLA_CURSOR = fila << 8 | columna;
    for (; *s; s++) { while (PANTALLA & 1) {} PANTALLA = *s; }
}
static void empezar(u32 cual) {                                  // Una pieza, desde el principio
    const pieza *p = &piezas[cual];
    escribe(9, 0, "                        \n                        ");
    escribe(9, 0, p->nombre);
    quitar_csr(mstatus, 8);
    asm volatile ("" ::: "memory");
    for (u32 v = 0; v < 4; v++) {                                // Lo único que distingue a una voz del canon de otra es cuánto espera
        mano[v].va = v == 3 ? p->fondo : v && !p->canon ? "" : p->voz;
        mano[v].otra = 0; mano[v].espera = v < 3 ? p->canon * (v + 1) + 1 : 1;
    }
    for (u32 v = 0; v < VOCES; v++) if (voces[v].cae < 700) voces[v].cae = 700;                // Lo que quedaba sonando se apaga
    for (u32 n = 0; n < GRAVES + NOTAS; n++) for (u32 k = 0; k < TRECHOS; k++) pista[n][k] = 0;
    toca = p; vuelve = p->canon ? p->fondo : 0; cuenta = p->dura; callado = 0;
    asm volatile ("" ::: "memory");
    poner_csr(mstatus, 8);
}

// ---------------------------------------------------------------- El dibujo
static const s16 lugar[NOTAS][2] = {                             // Los LEDs, desde el tronco: la escala sube por el árbol como una guirnalda
    {-194, 522}, {-128, 474}, {128, 474}, {194, 522}, {148, 426}, {92, 378}, {-92, 378}, {-148, 426},
    {-100, 330}, {-60, 282}, {60, 282}, {100, 330}, {54, 236}, {24, 188}, {-24, 188}, {-54, 236}, {0, 92} };
static const s16 piso[4][4] = { {110, 262, 436, 556}, {82, 206, 340, 458}, {56, 152, 246, 362}, {0, 100, 118, 268} };         // De cada piso: medio ancho arriba y abajo, y de dónde a dónde
static const u8 trama[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };           // Entre dos colores, qué puntos llevan el que sigue
static s16 suelo[ANCHO], cerro[ANCHO];
static u8 fila[ANCHO] __attribute__((aligned(4)));

static inline float raiz(float x) { asm ("fsqrt.s %0, %0" : "+r"(x)); return x; }
static float limite(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float lejos(float x, float y) { return raiz(x * x + y * y); }
static float ola(float x) { return (float)seno[(u32)(s32)(x * 1024) & 1023] * (1 / 32000.0f); }              // x en vueltas
static float punteado(s32 x, s32 y) { return ((float)trama[(y & 3) * 4 + (x & 3)] + 0.5f) / 16; }
static u32 azar(void) { static u32 s = 20261224; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s >> 8; }
static void llena(u32 en, u32 ancho, u32 alto, u32 color) { GPU_DESTINO = en; GPU_TAMANO = ancho | alto << 16; GPU_LLENAR = color; }
static void copia(u32 de, u32 a, u32 ancho, u32 alto) { GPU_ORIGEN = de; GPU_DESTINO = a; GPU_TAMANO = ancho | alto << 16; GPU_COPIAR = 0; }

// Un renglón de la escena: el cielo, los cerros, la nieve, el árbol, el chip y los faroles
static void renglon(s32 j) {
    float y = (float)j, cielo = y * y * (13.0f / (600 * 600)) + 1.2f, puntos[4], medio[4], baja[4], sesgo[4];
    u32 pisos = 0, cuantos = 0, cerca[16];
    for (s32 k = 0; k < 4; k++) puntos[k] = punteado(k, j);
    for (u32 k = 0; k < 4; k++) {                                // Los pisos del árbol que pasan por aquí
        const s16 *p = piso[k];
        if (j < p[2] || j > p[3]) continue;
        medio[pisos] = (float)p[0] + (float)((p[1] - p[0]) * (j - p[2])) / (float)(p[3] - p[2]);
        baja[pisos] = (float)(p[3] - 15 - j); sesgo[pisos++] = 15 / (float)p[1];
    }
    for (u32 n = 0; n < 16; n++) if (j - lugar[n][1] < 46 && lugar[n][1] - j < 46) cerca[cuantos++] = n;     // Y los LEDs
    for (s32 i = 0; i < ANCHO; i++) {
        float t = puntos[i & 3], dx = (float)(i - X), ax = dx < 0 ? -dx : dx;
        u32 c;
        if (j < cerro[i]) {
            u32 a = azar() & 0xFFFF;
            c = a > 65485 ? ASTRO + (a & 1) : CIELO + (u32)(cielo + t);
            if (i > 34 && i < 394 && j < 312) {                  // La luna: un círculo menos otro, y su halo
                float mx = (float)(i - 214), my = y - 132, r = lejos(mx, my);
                if (r < 180 && (r < 70 || c < ASTRO)) { float g = 1 - r / 180; c = CIELO + (u32)(cielo + t + 5 * g * g); }
                if (r < 46) { float m = 46 - r, s = lejos(mx - 20, my + 13) - 42; if (s > 0) c = LUNA + (u32)limite((m < s ? m : s) * 2 + t, 0, 3); }
            }
            if (j < 172 && ax < 80) {                            // La estrella: cinco puntas, y su luz alrededor
                float sy = 92 - y, r = lejos(dx, sy), menor = 99;
                if (r < 38) for (u32 k = 0; k < 5; k++) {
                    float s = ola((float)k * 0.2f), q = ola((float)k * 0.2f + 0.25f), u = dx * q + sy * s, v = sy * q - dx * s;
                    u = (u < 0 ? -u : u) * 2.9f + v;
                    if (v >= 0 && u < menor) menor = u;
                }
                if (menor < 38) c = LED + 16 * 5 + (menor + 6 * t > 24);
                else if (r < 72) c = LED + 16 * 5 + 2 + (u32)limite((r - 22) * (3 / 58.0f) + t, 0, 2);
            }
        } else if (j < suelo[i]) c = CERRO;
        else {                                                   // La nieve: más clara cerca del árbol
            float clara = 1 / (1 + dx * dx * (1.0f / 62000) + (y - 600) * (y - 600) * (1.0f / 3000));
            c = NIEVE + (u32)limite(1.2f + (y - (float)suelo[i]) * 0.016f + 6.5f * clara + (float)(azar() & 255) * 0.0022f + t, 0, 9);
        }
        if (ax < 264) {                                          // El árbol: h, qué tan adentro
            float h = j > 520 && j < 576 ? 82 - ax : -1;
            for (u32 k = 0; k < pisos; k++) {
                float a = (medio[k] - ax) * 0.66f, b = baja[k] + ax * sesgo[k];
                if (b < a) a = b;
                if (a > h) h = a;
            }
            if (h > 0) c = h < 3 ? ORILLA : PLACA;
            float menor = 46, r;
            if (h >= 3) for (u32 k = 0; k < cuantos; k++) {      // El LED más cercano y la luz que da sobre la placa
                const s16 *q = lugar[cerca[k]];
                float lx = dx - (float)q[0], ly = y - (float)q[1];
                if (lx > 46 || lx < -46 || (r = lejos(lx, ly)) > menor) continue;
                menor = r;
                u32 g = r < 13 ? lejos(lx + 3, ly + 4) + 3 * t > 7 : 2 + (u32)((r - 13) * (3 / 33.0f) + t);
                if (g < 5) c = LED + cerca[k] * 5 + g;
            }
            if (ax < 100 && j > 575 && y < 642 - 5 * ola(dx * 0.0023f + 0.2f) - 2 * ola(dx * 0.009f)) c = j < 579 || ax > 97 || lejos(dx + 86, y - 590) < 4 ? CHIP_LUZ : CHIP;
        }
        if (j > 636 && i >= 18 && i < 1258) {                    // Los faroles: bolsas de papel con una vela
            s32 k = (i - 18) / 155, fx = i - 96 - k * 155, w = 17 + (j - 640) / 14;
            float u = (float)fx, a = (y - 694) / 21, b = (y - 676) / 24;
            if (fx > -w && fx < w && j > 640 + (fx & 3) && j < 696) c = FAROL + (u32)k * 3 + (u * u * (1 / 225.0f) + b * b < 0.5f + t ? 2 : 1);
            else if (t > u * u * (1 / 5476.0f) + a * a) c = FAROL + (u32)k * 3;
        }
        fila[i] = c;
    }
    volatile u32 *a = (volatile u32 *)&GRAFICO_IMAGEN(ESCENA)[j * GRAFICO_RENGLON];             // Cuatro puntos por palabra, directo a la DDR3
    for (u32 k = 0; k < ANCHO / 4; k++) a[k] = ((u32 *)fila)[k];
}

// El ajolote, hecho de óvalos, uno encima de otro. El tono de cada punto, en décimas: a, más b hacia la derecha, más c hacia abajo
typedef struct { s16 x, y, rx, ry; u8 color, tonos; s8 a, b, c; } ovalo;
static void pinta(s32 x, s32 y, ovalo o) {
    for (s32 j = -o.ry; j <= o.ry; j++) for (s32 i = -o.rx; i <= o.rx; i++) {
        s32 px = x + o.x + i, py = y + o.y + j;
        float u = (float)i / (float)o.rx, v = (float)j / (float)o.ry;
        if (u * u + v * v > 1) continue;
        u32 tono = o.color == ROJO ? (u32)(px + py) / 9 % 3 == 0 : (u32)limite(((float)o.a + (float)o.b * u + (float)o.c * v) / 10 + punteado(px, py), 0, o.tonos);
        GRAFICO_IMAGEN(ESCENA)[py * GRAFICO_RENGLON + px] = o.color + tono;
    }
}
static void ajolote(s32 x, s32 y) {                              // (x, y): entre sus pies
    static const s16 branquia[6][4] = { {-42,-118,-84,-124}, {-38,-128,-74,-150}, {-28,-136,-50,-172}, {52,-130,72,-160}, {60,-122,92,-142}, {64,-112,98,-116} };
    static const ovalo partes[] = {
        {0,-40, 40,42, PIEL,4, 18,17,-10}, {12,-34, 24,30, PIEL,4, 32,8,0}, {-16,-3, 17,9, PIEL,4, 24,0,-13}, {24,-3, 17,9, PIEL,4, 24,0,-13},      // Cuerpo, panza y pies
        {-28,-42, 9,20, ROJO,0, 0,0,0}, {5,-62, 42,14, ROJO,0, 0,0,0}, {34,-42, 9,15, PIEL,4, 30,10,0},   // La bufanda y una mano
        {12,-106, 56,41, PIEL,4, 24,16,-12}, {20,-92, 7,4, BRANQUIA + 1,0, 0,0,0}, {60,-92, 6,4, BRANQUIA + 1,0, 0,0,0},                             // Cabeza y mejillas
        {26,-110, 6,8, OJO,0, 0,0,0}, {54,-110, 6,8, OJO,0, 0,0,0}, {28,-113, 2,3, BLANCO,0, 0,0,0}, {56,-113, 2,3, BLANCO,0, 0,0,0} };
    for (s32 k = 0; k <= 12; k++) { s32 r = 19 - 5 * k / 4; pinta(x, y, (ovalo){ -26 - 13 * k / 2, -14 - (312 - 10 * k) * k / 144, r, r, PIEL, 3, 16, 4, -12 }); }
    for (u32 q = 0; q < 6; q++) for (s32 k = 0; k <= 8; k++) {
        const s16 *b = branquia[q];
        pinta(x, y, (ovalo){ b[0] + (b[2] - b[0]) * k / 8, b[1] + (b[3] - b[1]) * k / 8, 9 - k / 2, 9 - k / 2, BRANQUIA, 1, 3, 0, -15 });
    }
    for (u32 k = 0; k < sizeof partes / sizeof *partes; k++) pinta(x, y, partes[k]);
    for (s32 k = -14; k < 16; k++) GRAFICO_IMAGEN(ESCENA)[(y - 94 - (k >> 1) * (k >> 1) / 8 + (k & 1)) * GRAFICO_RENGLON + x + 41 + (k >> 1)] = OJO;    // Sonríe
}

// ---- Los colores: 256 registros. Lo que brilla es que cambian ellos, no el dibujo
static s32 luz[NOTAS][TRECHOS + 1][3], vela[8], todo[3];
static const u8 tinta[3][3] = { {255, 190, 70}, {70, 215, 255}, {255, 95, 190} };                // La primera voz, la segunda y la tercera
static void color(u32 k, s32 r, s32 g, s32 b) { GRAFICO_PALETA[k] = (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b); }
static void colores(void) {
    static u32 reloj;
    static const s16 lleva[5] = { 256, 235, 120, 62, 24 };       // Lo que le toca de la luz al LED y a lo que lo rodea
    s32 suma[3] = { 0, 0, 0 };
    reloj++;
    for (u32 n = 0; n < NOTAS; n++) {
        for (u32 k = 0; k <= TRECHOS; k++) {
            u32 van = k < TRECHOS ? pista[GRAVES + n][k] : led[n];
            if (k == TRECHOS) led[n] = 0;
            for (u32 q = 0; q < 3; q++) {
                s32 l = luz[n][k][q];
                l -= k < TRECHOS ? l >> 2 : (l >> 6) + (l > 0);  // La pista se apaga en un instante; el LED, en un par de segundos
                for (u32 v = 0; v < 3; v++) if (van >> v & 1 && l < tinta[v][q]) l = tinta[v][q];
                luz[n][k][q] = l;
            }
            s32 *l = luz[n][k];
            if (k < TRECHOS) color(PISTA + n * 5 + k, 44 + l[0], 138 + l[1], 85 + l[2]);
        }
        s32 *l = luz[n][TRECHOS];
        u32 e = n == 16;                                         // La estrella está sobre el cielo, no sobre la placa
        for (u32 k = 0; k < 5; k++) {
            s32 p = lleva[k], w = k ? 0 : (l[0] + l[1] + l[2]) / 4;
            if (k < 2) color(LED + n * 5 + k, (e ? 150 : 150 - 60 * k) * (300 - l[0]) / 300 + l[0] * p / 256 + w, (e ? 124 : 172 - 60 * k) * (300 - l[1]) / 300 + l[1] * p / 256 + w, (e ? 60 : 160 - 60 * k) * (300 - l[2]) / 300 + l[2] * p / 256 + w);
            else color(LED + n * 5 + k, (e ? 8 : 15) + l[0] * p / 256, (e ? 15 : 92) + l[1] * p / 256, (e ? 38 : 54) + l[2] * p / 256);
        }
        for (u32 q = 0; q < 3; q++) suma[q] += l[q];
    }
    for (u32 q = 0; q < 3; q++) todo[q] += (suma[q] / 7 - todo[q]) / 4;
    for (u32 k = 0; k < 8; k++) {                                // Las velas tiemblan
        vela[k] -= vela[k] >> 7;
        if (farol[k]) { farol[k] = 0; vela[k] = 4096; }
        s32 l = 110 + (vela[k] >> 5) + (s32)(azar() & 15);
        color(FAROL + k * 3, 74 + l * 160 / 256, 88 + l * 72 / 256, 124 - l * 60 / 256);
        color(FAROL + k * 3 + 1, 96 + l * 150 / 256, 70 + l * 90 / 256, 56 + l * 10 / 256);
        color(FAROL + k * 3 + 2, 120 + l * 135 / 256, 84 + l * 150 / 256, 58 + l * 72 / 256);
    }
    for (s32 k = 0; k < 10; k++) color(NIEVE + k, 34 + k * 15 + todo[0] * k * k / 150, 50 + k * 16 + todo[1] * k * k / 150, 92 + k * 15 + todo[2] * k * k / 150);
    for (s32 k = 0; k < 5; k++) color(PIEL + k, 118 + k * 33 + todo[0] * k / 12, 62 + k * 34 + todo[1] * k / 12, 98 + k * 31 + todo[2] * k / 12);
    for (u32 k = 0; k < 2; k++) { s32 b = 150 + seno[(reloj * 5 + k * 512) & 1023] / 340; color(ASTRO + k, b, b, b + 20); }
}
static void degradado(u32 desde, u32 n, u32 a, u32 b) {
    for (u32 k = 0; k < n; k++) {
        u32 c = 0;
        for (u32 s = 0; s < 24; s += 8) c |= (((a >> s & 255) * (n - 1 - k) + (b >> s & 255) * k) / (n - 1)) << s;
        GRAFICO_PALETA[desde + k] = c;
    }
}

static u32 cuadro(u32 pagina) {                                  // Espera al que sigue y le pone sus colores. Da la tecla, si hay
    static u32 ultimo;
    while (GPU_ESTADO & 1) {}
    GRAFICO_PAGINA = pagina;
    if (GRAFICO_PAGINA == pagina) while (leer_csr(mcycle) - ultimo < FRECUENCIA / 60) {}         // Sigue siendo la misma: no hay a quién esperar
    while (GRAFICO_PAGINA != pagina) {}
    ultimo = leer_csr(mcycle);
    colores();
    return UART_ESTADO & 2 ? UART_DATO & 0xFF : 0;
}

// ---- Las pistas: del chip hacia arriba, 45 grados hacia afuera y derecho hasta su LED, sin que se crucen
static void trazar(u32 n) {
    s32 de = lugar[n][0] < 0 ? -1 : 1, afuera = lugar[n][0] * de, y = lugar[n][1], r = n < 16 ? (n >> 2) : 4, orilla = n % 4 == 0 || n % 4 == 3;
    s32 x0 = n == 16 ? 0 : 9 * (8 - 2 * r - !orilla), sube = n == 16 ? 122 : orilla ? y - 22 : y, dobla = n == 16 ? 0 : orilla ? 16 : 12;
    s32 llega = n == 16 ? 0 : afuera - (orilla ? 9 : 12), cae = n < 16 && orilla ? 13 : 0;
    s32 punto[5][2] = { {x0, 572}, {x0, sube + dobla}, {x0 + dobla, sube}, {llega - cae, sube}, {llega, sube + cae} };
    if (n == 14 || n == 13) { punto[2][0] = punto[3][0] = punto[4][0] = 21; punto[2][1] = punto[3][1] = punto[4][1] = 198; punto[1][1] = 210; }
    llena(GPU_LUGAR(ESCENA, X + x0 * de - 3, 560), 6, 16, ORO);  // Su contacto
    for (u32 vez = 0, largo = 0, va = 0; vez < 2; vez++) {       // Primero se mide, luego se pinta
        s32 x = punto[0][0], j = punto[0][1];
        for (u32 k = 1; k < 5; k++) while (x != punto[k][0] || j != punto[k][1]) {
            s32 ex = (punto[k][0] > x) - (punto[k][0] < x), ey = (punto[k][1] > j) - (punto[k][1] < j);
            x += ex; j += ey;
            if (!vez) { largo++; continue; }
            u32 g = ex && ey ? 3 : 4;
            llena(GPU_LUGAR(ESCENA, X + x * de - 2, j - 2), g, g, PISTA + n * 5 + va * 5 / largo);
            if (++va % 64 == 0) cuadro(ESCENA);                  // Se ve cómo crece
        }
    }
    led[n] |= 1 << n % 3;                                        // Ya está conectado: prende
}
static void letrero(u32 n) {                                     // El nombre de la nota, como se imprime en una placa: 5 x 7, un byte por columna
    static const u8 forma[11][5] = { {0x46,0x49,0x49,0x49,0x31}, {0,0x41,0x7F,0x41,0}, {0x7F,0x41,0x41,0x22,0x1C}, {0x3E,0x41,0x41,0x41,0x3E}, {0x14,0x7F,0x14,0x7F,0x14},
        {0x7F,0x09,0x19,0x29,0x46}, {0x7F,0x49,0x49,0x49,0x41}, {0x7F,0x02,0x0C,0x02,0x7F}, {0x7F,0x09,0x09,0x09,0x01}, {0x7E,0x11,0x11,0x11,0x7E}, {0x7F,0x40,0x40,0x40,0x40} };
    static const s8 dice[7][3] = { {0,1,-1}, {2,3,4}, {5,6,-1}, {7,1,-1}, {8,9,4}, {0,3,10}, {10,9,-1} };                     // SI DO# RE MI FA# SOL LA
    const s8 *d = dice[n % 7];
    u32 ancho = d[2] < 0 ? 11 : 17, x = X + lugar[n][0] - ancho / 2, y = lugar[n][1] + 16;
    for (u32 k = 0; k < 3 && d[k] >= 0; k++) for (u32 i = 0; i < 5; i++) for (u32 j = 0; j < 7; j++)
        if (forma[(u32)d[k]][i] >> j & 1) llena(GPU_LUGAR(ESCENA, x + k * 6 + i, y + j), 1, 1, LETRA);
}

// ---- La nieve que cae: cada imagen borra los copos que ella misma puso
static struct { float x, y, baja; u32 gira; } copo[COPOS];
static u32 antes[2][COPOS];
static void nevar(u32 pag) {
    for (u32 k = 0; k < COPOS; k++) if (antes[pag][k]) copia(GPU_LUGAR(ESCENA, 0, 0) + antes[pag][k], GPU_LUGAR(pag, 0, 0) + antes[pag][k], 4, 4);
    for (u32 k = 0; k < COPOS; k++) {
        copo[k].y += copo[k].baja; copo[k].gira += 3;
        if (copo[k].y > ALTO - 6) { copo[k].y = 0; copo[k].x = (float)(8 + azar() % (ANCHO - 16)); }
        u32 a = GPU_LUGAR(0, (u32)(copo[k].x + 7 * ola((float)copo[k].gira * (1 / 1024.0f))), (u32)copo[k].y), en = GPU_LUGAR(pag, 0, 0) + a;
        antes[pag][k] = a;
        if (k & 3) llena(en, 2, 2, COPO); else { llena(en + 1, 2, 4, COPO); llena(en + 2048, 4, 2, COPO); }
    }
}

int main(void) {
    float x = 32000, y = 0, f = 65.40639f / 4 * (4294967296.0f / 48000.0f);
    for (u32 k = 0; k < 1024; k++) { seno[k] = (s16)y; float z = x * 0.99998118f - y * 0.00613588f; y = x * 0.00613588f + y * 0.99998118f; x = z; }
    for (u32 k = 0; k < 1024; k++) onda[k] = (s16)((seno[k] * 200 + seno[k * 2 & 1023] * 44 + seno[k * 3 & 1023] * 20 + seno[k * 5 & 1023] * 6) >> 8);
    for (u32 k = 0; k < 12; k++, f *= 1.0594631f) tonos[k] = (u32)(f * 2);
    for (u32 i = 0; i < ANCHO; i++) {
        float u = (float)i / ANCHO;
        suelo[i] = (s16)(590 + 9 * ola(u * 1.3f + 0.1f) + 4 * ola(u * 3.1f)); cerro[i] = (s16)(548 - 26 * ola(u * 0.9f + 0.62f) - 12 * ola(u * 2.3f + 0.3f));
    }
    for (u32 k = 0; k < COPOS; k++) { copo[k].x = (float)(8 + azar() % (ANCHO - 16)); copo[k].y = (float)(azar() % (ALTO - 8)); copo[k].baja = 0.5f + (float)(azar() & 255) / 256; copo[k].gira = azar(); }

    VIDEO_MODO = 1;                                              // 1280 x 720 a 60 Hz
    while (VIDEO_MODO != 1) {}
    while (!(GRAFICO_ESCALA >> 8 & 1)) {}                        // La DDR3 tarda unos milisegundos en despertar
    PANTALLA_FORMATO = 77 | 19 << 8 | 1 << 16;                   // La terminal: el nombre de la pieza y, en su último renglón, el del chip
    PANTALLA_LUGAR = (X - 48 - 41 * 16) | (594 - 18 * 32) << 16;
    llena(GPU_LUGAR(ESCENA, 0, 0), ANCHO, ALTO, 0);
    while (GPU_ESTADO & 1) {}
    degradado(CIELO, 16, 0x050A20, 0x24457C); degradado(LUNA, 4, 0x3A4668, 0xFFF6D8);
    GRAFICO_PALETA[0] = 0; GRAFICO_PALETA[PLACA] = 0x0F5C36; GRAFICO_PALETA[ORILLA] = 0xC8A24C; GRAFICO_PALETA[LETRA] = 0xE4F0E6; GRAFICO_PALETA[ORO] = 0xE0B24A;
    GRAFICO_PALETA[CHIP] = 0x15191E; GRAFICO_PALETA[CHIP_LUZ] = 0x46525C; GRAFICO_PALETA[CERRO] = 0x0C1836; GRAFICO_PALETA[VENTANA] = 0xFFC860;
    GRAFICO_PALETA[BRANQUIA] = 0xB03C74; GRAFICO_PALETA[BRANQUIA + 1] = 0xF0709C; GRAFICO_PALETA[OJO] = 0x1C1018; GRAFICO_PALETA[BLANCO] = 0xFFFFFF;
    GRAFICO_PALETA[ROJO] = 0xB4202C; GRAFICO_PALETA[ROJO + 1] = 0xF4E8E0; GRAFICO_PALETA[COPO] = 0xDCE8FF;
    GRAFICO_PAGINA = ESCENA;
    GRAFICO_ESCALA = 1;

    empezar(0);
    escribir_csr(mtvec, (u32)atender);
    escribir_csr(mie, 1 << 20);                                  // La interrupción 4 es la de SONIDO
    GPIO_FUNCION = 0xC;                                          // También por A2 y A3
    SONIDO = 0;                                                  // Con la primera muestra empieza a pedir
    for (s32 j = 0; j < ALTO; j++) { renglon(j); if (j % 8 == 7 && cuadro(ESCENA) == 'q') return 0; }
    ajolote(352, 630);
    escribe(18, 41, "MISIRI");
    for (u32 k = 0; k < 14; k++) llena(GPU_LUGAR(ESCENA, 900 + azar() % 330, 556 + azar() % 16), 2, 3, VENTANA);              // Un pueblo, lejos
    for (u32 n = 0; n < NOTAS; n++) { trazar(n); if (n < 16) letrero(n); if (cuadro(ESCENA) == 'q') return 0; }
    copia(GPU_LUGAR(ESCENA, 0, 0), GPU_LUGAR(0, 0, 0), ANCHO, ALTO); copia(GPU_LUGAR(ESCENA, 0, 0), GPU_LUGAR(1, 0, 0), ANCHO, ALTO);
    for (u32 pag = 0, cual = 0; ; pag ^= 1) {
        nevar(pag);
        u32 c = cuadro(pag);
        if (c == 'q') return 0;
        if (callado > 24 && azar() % 8 == 0) led[azar() % NOTAS] |= 1 << azar() % 3;           // Entre una y otra, destellos callados
        if (c == 's' || callado > 110) empezar(cual = (cual + 1) % PIEZAS);
        if (c == 'a') empezar(cual = (cual + PIEZAS - 1) % PIEZAS);
    }
}
