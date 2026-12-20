# Plan de acción — misiri-core

> Lo que falta para que MISIRI corra en la AX7035B con pruebas automáticas. Lo que ya funciona está en el
> [README](../README.md); el estado y los errores abiertos, en la [MCW](MASTERCONTEXTWINDOW.md).
> 20 de diciembre de 2026 · versión 0.4.0 · **sigue la fase 3**.
>
> **Este documento se actualiza completo en cada sesión y cada vez que algo cambie.** Las fases cerradas se borran.

| Fase | Qué queda al terminar | Versión |
|---|---|---|
| 3. Placa | Un programa corre en la AX7035B y se ve el resultado | 0.5.0 |
| 4. Cierre | Pruebas automáticas en GitHub y documentación final | 1.0.0 |

Cada fase se cierra cuando se cumple su criterio de salida, no antes.

## Decisiones

Aprobadas por el operador el 20 de diciembre de 2026. Aquí están las que faltan por ejecutar; las que ya son parte del
núcleo están en la MCW.

| # | Pregunta | Decisión | Alternativa descartada |
|---|---|---|---|
| **D4** | ¿Qué debe mostrar la placa para decir "funciona"? | **LEDs primero y después UART**, que deja leer resultados en la PC | Display de 7 segmentos |
| **D6** | ¿Por dónde crece? | **Hilos intercalados,** después de la 1.0.0, con el monociclo como referencia de las pruebas | Pipeline de un solo hilo: más rápido, pero los saltos y las cargas dejan de costar siempre lo mismo |

## Fase 3. Placa

1. `ax7035b_top`, en `rtl/board/`: reloj, reset sincronizado, `misiri_soc` y los periféricos en su bus externo. Solo salen
   los pines que se usan.
2. XDC con los nombres de ese top y solo los pines usados (E11).
3. Periféricos de D4, cada uno con su simulación antes de ir a la placa. El bus externo no tiene señal de espera, así que
   la UART necesita un registro que diga si puede recibir otro carácter.
4. Un programa que prenda los LEDs y escriba por la UART.
5. `bit` y programar la placa.

**Criterio de salida:** 0 critical warnings, margen de tiempo positivo a 50 MHz y un programa corriendo en la placa, con
foto o registro de la UART en el PR.

**Riesgo:** el sistema llega a 59 MHz y la placa pide 50; sobran 3.1 ns. Si los periféricos no caben, la primera salida es
bajar el reloj del núcleo (p. ej. a 25 MHz), no cambiar la arquitectura.

## Fase 4. Cierre

1. GitHub Actions con las simulaciones en cada PR. Vivado no está disponible ahí: hay que usar Verilator o Icarus y
   confirmar antes que aceptan los testbenches.
2. README y MCW al día, y versión 1.0.0 con su bitstream.

## Después de la 1.0.0

Hilos intercalados (D6): dos o tres programas que se turnan en el mismo camino de datos, cada uno con su tiempo exacto. Hay
un prototipo, hecho sobre el núcleo de la versión 0.3.0, que dio lo mismo que el monociclo en 1,200 programas al azar por
hilo: `git show v0.3.0:docs/evidencia/2026-12-20_hilos/misiri_hilos.v`.
