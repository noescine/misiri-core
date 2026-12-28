# Las capas del chip

[Volver al inicio](../../README.md) · Cómo se hizo y cómo estudiarlo, en [`chip/`](../../chip/README.md)

Aquí está el plano del chip de MISIRI, una capa por archivo. Son `.svg`: guardan las figuras con sus medidas, no puntos de color, así que se amplían todo lo que quieras **sin perder detalle**.

## Verlas encimadas

![El visor: a la izquierda, la lista de las nueve capas y los lugares interesantes; a la derecha, los cables de los cinco metales, cada uno de su color](../img/visor.png)

[`visor.html`](visor.html) junta todas en su lugar. Se acerca del chip completo, de 4 milímetros, hasta una milésima de milímetro; prende y apaga cada capa, y lleva a los transistores, a los bits de una memoria, a la corriente o a dos patas.

1. Descarga `misiri_capas.zip` de la [página de versiones](https://github.com/noescine/misiri-core/releases), o el repositorio con *Code › Download ZIP*, y descomprímelo.
2. Abre `visor.html` con doble clic (en el repositorio está en `docs/capas/`). Corre en el navegador, sin internet y sin instalar nada.

Para verlas en 3D, con los transistores y diciendo qué es cada cosa, está `MISIRI_explorador.exe`, en la misma página de versiones; [`chip/`](../../chip/README.md#1-míralo) dice cómo se usa.

En el visor, la rueda del ratón acerca, arrastrar mueve, `1` a `9` dejan una sola capa y `0` las regresa todas.

## Una por una

De abajo hacia arriba, como se fabrican:

| Capa | Qué es | El chip completo | De cerca |
|---|---|---|---|
| 1 · Compuertas | 95,736 circuitos chiquitos que hacen las cuentas, cada uno del color de su parte: el núcleo, azul; el punto flotante, morado; la GPU, naranja | [Ver](chip/1_compuertas.svg?raw=true) | [Sus transistores](cerca/1_compuertas.svg?raw=true) |
| 2 · Memorias | 23. Las grandes guardan el programa y los datos; lo que está en lleno son sus bits | [Ver](chip/2_memorias.svg?raw=true) | [Los bits](cerca/2_memorias.svg?raw=true) |
| 3 · Metal 1 | Los rieles que le llevan corriente a cada fila de compuertas, y el dibujo interior de cada una | [Ver](chip/3_metal_1.svg?raw=true) | [Ver](cerca/3_metal_1.svg?raw=true) |
| 4 · Metal 2 | Señales, de arriba a abajo: 1.87 metros | [Ver](chip/4_metal_2.svg?raw=true) (4.7 MB) | [Ver](cerca/4_metal_2.svg?raw=true) |
| 5 · Metal 3 | Señales, de lado a lado: 2.53 metros | [Ver](chip/5_metal_3.svg?raw=true) (2 MB) | [Ver](cerca/5_metal_3.svg?raw=true) |
| 6 · Metal 4 | Viajes largos, de arriba a abajo: 0.66 metros | [Ver](chip/6_metal_4.svg?raw=true) | [Ver](cerca/6_metal_4.svg?raw=true) |
| 7 · Metal 5 | Viajes largos, de lado a lado: 0.73 metros, y la corriente de las memorias | [Ver](chip/7_metal_5.svg?raw=true) | [Ver](cerca/7_metal_5.svg?raw=true) |
| 8 · Alimentación | Los dos metales más gruesos: la corriente de todo el chip | [Ver](chip/8_alimentacion.svg?raw=true) | [Ver](cerca/8_alimentacion.svg?raw=true) |
| 9 · Patas | 152, por donde entra y sale todo | [Ver](chip/9_patas.svg?raw=true) | [Dos patas](cerca/9_patas.svg?raw=true) |

**Qué trae cada uno.** Los del chip completo llevan todos los cables que unen las partes, con su ancho verdadero, y cada compuerta como un rectángulo. Los de cerca son un pedacito con todas sus figuras: también los cuadritos que unen un piso con el de abajo y el dibujo de adentro de las compuertas, de las memorias y de las patas. Ese dibujo es de la [biblioteca abierta de IHP](https://github.com/IHP-GmbH/IHP-Open-PDK), con licencia Apache 2.0.

El plano entero, con todo eso en todo el chip, es `misiri_chip.gds.gz`, en la misma página de versiones. Se abre con [KLayout](https://www.klayout.de).
