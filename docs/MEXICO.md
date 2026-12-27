# Un procesador diseñado en México

[Volver al inicio](../README.md)

**México sabe diseñar procesadores, y aquí hay uno que se puede encender, medir y revisar.** Esta página es para quien no diseña circuitos y quiere saber qué es, qué está demostrado y por qué importa: desde la economía, el gobierno, una empresa, una escuela o la prensa.

![Un chip abierto en capas que flotan una sobre otra: abajo las compuertas y las memorias, y arriba cinco metales y una cuadrícula naranja](img/maqueta.png)

*El chip de MISIRI abierto en capas, dibujado por el propio MISIRI. Todavía no se fabrica.*

## En un minuto

**Qué es.** Un procesador es la pieza que obedece a los programas: hay uno en cada teléfono, en cada coche y en cada cajero. MISIRI es uno completo, que calcula, dibuja en un monitor, suena y se conecta a la red. Entiende RISC-V, un estándar abierto por el que nadie paga licencia.

**En qué va.** Funciona hoy en una placa de desarrollo, sobre un chip reprogramable, y ya tiene el plano para que una fábrica lo haga como chip propio. **Ese chip todavía no se fabrica.**

**Qué lo distingue.** Cada instrucción tarda siempre lo mismo. Un procesador común es como un coche en la ciudad: casi siempre llega rápido, pero depende del tráfico. MISIRI es como un tren con horario: va más lento, y se sabe a qué hora llega. Eso se busca donde llegar tarde es fallar, como en un robot o en un instrumento de medición.

## Qué está demostrado, y cómo lo comprueba alguien más

No hace falta creerle a esta página: cada renglón se puede repetir sin pedir permiso.

| Qué | Cómo se comprueba |
|---|---|
| Es un procesador de verdad y cumple el estándar | Pasa las 73 pruebas que le aplican de las que publica la organización de RISC-V. GitHub las repite con cada cambio que se propone |
| Corre en un circuito real, no solo en una simulación | La placa es comercial, una Alinx AX7035B, y el archivo que la vuelve MISIRI está en la [página de versiones](https://github.com/noescine/misiri-core/releases) |
| Su rendimiento se puede comparar | En CoreMark, una prueba común en la industria, da 3.69 puntos por MHz, medidos en la placa. Tres corridas dieron exactamente los mismos ciclos |
| Hace cosas que se ven y se oyen | Juegos, gráficos en 3D a 60 cuadros por segundo, música y un modelo de lenguaje pequeño que escribe en español. Con `MISIRI.exe` se prueban en una PC con Windows, sin la placa |
| El plano del chip cumple las reglas de la fábrica | Se hizo con herramientas abiertas y con las reglas que la fábrica publica. El procedimiento completo está en [`chip/`](../chip/README.md) |

| | |
|---|---|
| ![Un faro de noche sobre una isla de piedra, con la luna sobre el mar y cinco veleros de colores](img/faro.png) | ![Un árbol de flores moradas que crece desde un chip enterrado](img/jacaranda.png) |
| **`faro`**: cada barco es un mensaje que le llegó a la placa por la red | **`jacaranda`**: el árbol crece solo y cada vez sale distinto |

## Por qué le importa a México

- **Compramos mucho más de lo que vendemos.** En 2024 el país importó circuitos integrados por 25,778 millones de dólares y exportó 3,388 millones ([DataMéxico](https://www.economia.gob.mx/datamexico/es/profile/product/electronic-integrated-circuits), código 8542).
- **Diseñar no tiene que esperar a la fábrica.** Una fábrica de chips cuesta miles de millones de dólares. Un diseño pide gente preparada: para estudiar MISIRI, cambiarlo y volver a armarlo bastan una PC común, una placa de desarrollo y herramientas que se consiguen gratis. Y quien diseña decide qué hace el chip.
- **Ya es una meta pública.** Kutsari, de la Secretaría de Ciencia, Humanidades, Tecnología e Innovación (antes Conacyt), prepara un Centro Nacional de Diseño de Semiconductores con sedes en Puebla, Jalisco y Sonora ([comunicado 52/2025](https://secihti.mx/wp-content/uploads/2025/12/Comunicado52_28122025.pdf)). Los semiconductores son también una línea de su convocatoria 2026 para madurar tecnologías ([términos de referencia](https://secihti.mx/wp-content/uploads/2026/03/TDR_Capitulo_A-20260325T144954.pdf)).
- **No se empieza de cero.** El Instituto Politécnico Nacional presentó en 2015 su procesador [Lagarto I](https://www.repositoriodigital.ipn.mx/bitstream/123456789/21978/2/COM-244-2015.pdf), y de la familia Lagarto vienen chips del [Centro de Supercomputación de Barcelona](https://www.imb-cnm.csic.es/en/node/597). MISIRI se suma a ese camino.
- **Sirve para enseñar, y en español.** El [manual](MANUAL_DEL_PROGRAMADOR.pdf), la [hoja de datos](datasheet.pdf) y el [documento de arquitectura](arquitectura/arquitectura.pdf) explican el procesador entero, y una [guía](../chip/README.md#cómo-estudiarlo) enseña cómo un texto se vuelve el plano de un chip.

## Qué falta, y qué se lograría con apoyo

| Paso | Qué hace falta | Qué queda |
|---|---|---|
| Fabricarlo | Un lugar en una corrida compartida de IHP, el instituto alemán para cuyo proceso está hecho el plano. Sus [precios de 2026](https://europractice-ic.com/schedules-prices-2026/) para esas corridas son de 2,800 euros por milímetro cuadrado si el diseño es abierto y de 5,840 si no: por los 15 de MISIRI, unos 42 mil u 88 mil euros, antes de impuestos, envío y empaquetado | Un procesador diseñado en México, en silicio |
| Ponerlo a trabajar | Empaquetarlo y hacerle una tarjeta con sus memorias, relojes y conectores | Una pieza que se enciende en un salón o en un laboratorio |
| Medirlo | Un laboratorio con equipo de medición | Su velocidad y su consumo reales, que hoy son cálculos |
| Enseñar con él | Una escuela que lo use en sus clases | Personas que ya vieron por dentro un procesador completo y saben cambiarlo |

## Qué no es

- **No compite con el procesador de un teléfono ni con el de una computadora.** Corre a 60 MHz, decenas de veces más lento. Lo suyo es la exactitud.
- **No todo lo de alrededor es propio.** El procesador, la GPU, el video, el sonido y la red son diseño de MISIRI; en la placa, el controlador de la memoria DDR3 es de Xilinx, y en el plano del chip, las memorias son de IHP.
- **No está certificado** para coches, hospitales ni nada donde una falla lastime a alguien.
- **No es un proyecto de gobierno** ni tiene apoyo oficial. Que aquí se nombre a una institución no quiere decir que lo respalde.

## Cómo acercarse

- **Verlo:** descarga [`MISIRI.exe`](https://github.com/noescine/misiri-core/releases) y sigue los tres pasos de [Pruébalo](../README.md#pruébalo).
- **Apoyarlo, llevarlo a una escuela o preguntar:** abre un [*issue*](https://github.com/noescine/misiri-core/issues). Es público y le llega directo al autor.

La licencia, CC BY-NC-ND 4.0, permite leerlo, estudiarlo y compartirlo sin fines de lucro y con crédito. Para venderlo o publicar una versión cambiada hace falta permiso del autor, y se pide ahí mismo.
