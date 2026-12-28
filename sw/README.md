# Los programas

[Volver al inicio](../README.md) · Si vienes por el circuito, [`rtl/`](../rtl/README.md); si vienes por la fabricación, [`chip/`](../chip/README.md)

Aquí están los programas de MISIRI y lo que uno nuevo necesita para arrancar. No hace falta saber de circuitos, ni tener la placa: **todo se puede escribir, correr y medir en la PC** con [`MISIRI.exe`](https://github.com/noescine/misiri-core/releases), que cuenta los mismos ciclos que el circuito.

## Empezar

1. Descarga `MISIRI.exe` de la [página de versiones](https://github.com/noescine/misiri-core/releases). Es para Windows y no se instala.
2. Descarga un GCC para RISC-V: el menú *Ayuda* lleva a uno gratuito.
3. Elige un programa en *Ejemplos*, o escribe el tuyo, y compílalo con **F7**: la consola dice qué avisó el compilador. **F5** simula en la PC lo último que compilaste, en las pestañas del simulador: qué imprimió el programa y cuántos ciclos tardaría en la placa. Lo que escribas bajo su salida le llega por la UART, y abajo se ven los LEDs y el display, como en la placa. Lo que dibuja en HDMI1 sale en la pestaña *Pantalla*, y con ella a la vista cada tecla le llega al programa al momento; lo que toca suena en las bocinas de la PC. Los ejemplos van separados en juegos, 2D, 3D, periféricos, redes de neuronas, cálculo, el núcleo y la GPU paso a paso, y las pruebas del núcleo, y el menú dice qué es cada uno. En *Pinturas* están las tres que se pintan solas, trazo por trazo. Para empezar el tuyo están los dos juegos que el manual arma paso a paso, uno mínimo y uno de plataformas, y ya crecidos, `atrapa` y `mundo`; `plaza`, la base de un juego en 3D, y `giro`, un programa escrito como los de la PC con la capa que lo trae a MISIRI. `pintar` es un lienzo para dibujar con las flechas; `jacaranda`, un árbol que crece desde un chip y florece; `luciernagas`, 380 luces que acaban brillando juntas; `modelo`, un modelo de lenguaje de 96,000 pesos y 160 neuronas con memoria, que le sigue a lo que le escribas y siempre tarda lo mismo en cada letra. Lo que guardes en `Documentos\MISIRI` sale en *Ejemplos › Mis programas*.
4. Con la placa, **F8** le manda lo último que compilaste por el cable de la UART o por el USB 2.0 de la placa, el que escojas en la pestaña *Placa* (si están los dos, empieza con el USB, que es más rápido), y ahí mismo se ve lo que imprime. El menú *Rendimiento* mide en la FPGA los once programas más exigentes, todos o por grupo, y da una tabla con lo que tardó cada uno y los ciclos que contó. El menú *Placa* también pone el circuito (`.bit`) en la FPGA o en su flash, con el Vivado que tengas instalado, y eso se hace una vez; y con una flash W25Q en el conector J10, *Guardar el programa* lo deja ahí para que la placa encienda con él.
5. Para ir paso a paso en la placa, pon `depurar();` en tu programa y conéctale GDB por la UART: puntos de paro, variables y quién llamó a quién (sección 17 del manual).
6. Sin cargarle nada, la placa enciende con un programa que dice MISIRI en el monitor y muestra el texto que le mandes desde la pestaña *Placa*, por la UART o por el USB. Si es C o ensamblador, lo ejecuta y dice el resultado: un renglón, una función o un programa corto. Con `help` dice qué hace cada parte de la placa y cómo probarla. Con el cable de red en un módem, `red` pide su dirección, `ping google.com` mide cuánto tarda en contestar y `web example.com` muestra el texto de una página (de las que van sin cifrar, `http`).

## Por dónde seguir

El [manual del programador](../docs/MANUAL_DEL_PROGRAMADOR.pdf) es la guía completa. Según lo que quieras hacer:

| Quieres | Lee | Y abre |
|---|---|---|
| Ver cómo trabaja un procesador, sin saber nada antes | Nada: se explica solo | `pasos` |
| Tu primer programa | Secciones 1 a 3 | El ejemplo de la portada |
| Un juego en 2D | 4 a 7: la máquina, cómo está hecho un programa y un juego paso a paso | `atrapa`, `mundo` |
| Un juego en 3D | 8 | `plaza`, `laberinto` |
| Traer un juego que ya existe | 9 | `giro` |
| Usar pines, sonido, red o la flash | 10 y 15 | `pines`, `sonido`, `red`, `faro` |
| Exprimir la máquina | 12 y 13: el núcleo y la GPU | `ciclos`, `costos`, `ensamblador` |
| Una red de neuronas | 14, `producto_vector` y `producto_renglon` | `modelo`, `tonadas` |
| Saber por qué no sale | 17 | `depurar` |

## Qué hay en esta carpeta

| Qué | Para qué |
|---|---|
| [`programas/`](programas) | Los ejemplos, cada uno en un solo archivo que empieza diciendo qué hace |
| [`hex/`](hex) | Los mismos, ya compilados: lo que se carga en la placa y lo que corren las pruebas |
| [`misiri.h`](misiri.h), [`misiri.c`](misiri.c) | Lo que un programa puede usar: imprimir, dibujar con la GPU, música, red, interrupciones. El manual explica cada función y dice lo que tarda |
| [`arranque.S`](arranque.S), [`enlace.ld`](enlace.ld) | Lo que corre antes de `main` y dónde va cada cosa en la memoria |
| [`dibujos/`](dibujos) | Tres pinturas para `pintar`, como las teclas que apretaría una persona. Salen en *Ejemplos › Pinturas* |
| [`modelo/`](modelo) | Cómo se entrena `modelo` con tu propio texto |
| [`oficiales/`](oficiales) | Lo que necesitan `riscv-tests` para correr en MISIRI |

## Sin la aplicación

```
python scripts/sw/compilar.py              Compila todos los programas; necesita GCC para RISC-V
python scripts/sw/compilar.py jacaranda    Solo ese
MISIRI.exe --correr sw\hex\jacaranda.hex imagen.png sonido.wav    Lo simula y guarda lo que dibujó y lo que sonó
MISIRI.exe --cargar USB sw\hex\jacaranda.hex                      Se lo manda a la placa; o con COM3 en lugar de USB
```

`compilar.py` se corre desde la raíz del repo, en cualquier sistema; `MISIRI.exe` es para Windows. Un programa cabe en 32 KiB, con sus dibujos y su música, y tiene 128 KiB para sus datos.
