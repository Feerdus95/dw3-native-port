# Etapa 6: texturas HD, luz por píxel, materiales, formato de mods e IA enemiga

Estado: implementada (2027-01-01). En la IA, el daño esperado sale de las mismas funciones del juego (`damage.c`, `rolls.c`, sin tirar dados) y no de `techShare`;
los cambios de Digimon que piden las reglas se respetan, y las técnicas que no sabe valorar quedan a cargo de las reglas del enemigo. Se apoya en `docs/escena-3d.md` (etapa 4): los modelos ya se dibujan en la placa.
Fuentes: `platform/`, `patches/`, `dw3_decomp/src` (solo lectura) y un conteo de los modelos de `data/files`.
Las líneas citadas son las del commit `d4d5094`.

## 1. Resumen

| Parte | Qué cambia | De fábrica | Balance |
|---|---|---|---|
| Texturas a lo lejos (§3) | dejan de parpadear cuando el modelo se ve chico | prendido | no |
| Luz por píxel (§4) | la luz recorre la superficie en vez de mezclarse entre las esquinas | a decidir (§9) | no |
| Modelos con PNG (§5) | cualquier Digimon del disco acepta una textura HD hecha en un editor de imágenes | solo con el mod puesto | no |
| Materiales (§6) | relieve, brillo y partes que emiten luz, también en PNG | solo con el mod puesto | no |
| Formato de mods (§7) | un documento con todas las carpetas, y `--check-mods` las revisa todas | | no |
| IA enemiga (§8) | el enemigo elige según la situación | **apagada** | **sí: las peleas son más difíciles** |

Las cuatro primeras necesitan `gpu_models = 1`. Con 0 queda el dibujo anterior, igual que hoy.
Sin mods, y con la luz y la IA apagadas, lo único que cambia es la textura de los modelos que se ven chicos.

## 2. Lo que hay hoy

Conteo de los modelos del disco (436 archivos, 196.481 polígonos):

| Dato | Valor | Consecuencia |
|---|---|---|
| Polígonos que reciben luz | 145.738 (74 %) | el resto, sobre todo escenarios y efectos, tiene el color pintado y no cambia |
| De esos, con normales distintas en sus esquinas | 133.093 (91 %); 119.390 difieren más de 20° | la luz por píxel se va a notar |
| Texturas | todas de 16 colores | hay mucho lugar para mejorar con PNG |
| Páginas de textura por modelo con luz | 1 | un solo PNG por Digimon |
| Paletas por modelo con luz | mediana 8, máximo 19 | al exportar se pintan todas en el mismo PNG |
| Zonas que dos paletas comparten | ninguna en 259 de 261 archivos | el PNG único alcanza; los otros 2 se tratan aparte (§5.2) |

El código:

- **La luz se calcula por esquina** (`scene_shader.c:120`), con las tres luces y el ambiente del escenario.
- **Las pieles en alta no tienen versiones reducidas** (`gl/scene.c:109`): a lo lejos la placa saltea píxeles y la textura
  parpadea. Las imágenes del port sí las tienen (`gl/images.c:21`).
- **Las pieles en alta también son de 16 colores** y pierden la transparencia por polígono (`scene.c:702`).
- **La textura del juego se lee de la VRAM con su paleta.** La placa no puede reducirla sola: promediaría números de color, no colores.
- **Lo único que cambia la textura de un modelo en plena pelea es la cara**: parpadeo y boca (`face.c:37`).

## 3. Texturas a lo lejos

- **Pieles y PNG**: versiones reducidas completas y filtro anisotrópico 8x. La reducción se hace con los bordes rellenos de su propio
  color, y se frena antes de que dos zonas vecinas del PNG se mezclen.
- **Texturas del juego**: cuando en un píxel de pantalla entra más de un píxel de textura, el shader promedia hasta 4 muestras a lo largo del
  lado más comprimido. De cerca no cuesta nada. Las partes transparentes quedan afuera del promedio, como ya hace `smooth_3d`
  (`gl/shaders.c:98`).
- **De cerca no cambia nada.** Las pieles actuales siguen nítidas, sin suavizar.
- **DLSS y FSR**: dibujan más chico de lo que se ve, así que se corrige el nivel de reducción según la escala. Sin eso se verían borrosas.
- **Parpadeo de ojos**: al copiar una cara se actualizan solo las reducciones de ese rectángulo (`f3d.c:121`).

Va atada a `smooth_3d` (1 de fábrica), sin opción nueva.

## 4. Luz por píxel

La esquina pasa a mandar su normal, y el píxel hace la cuenta con la **misma fórmula** del original: tres luces, ambiente y el mismo tope.
En la esquina exacta el color es el de hoy; cambia lo que hay entre esquinas.

- Opción `pixel_light`, en Gráficos. Valores: 0 por esquina, como el original, de fábrica; 1 por píxel.
- Los polígonos sin luz, los de color plano y los que el juego tiñe entero se ven igual en los dos modos.
- La fórmula se escribe una vez y la usan los dos shaders de píxel, el de VRAM y el de imagen propia, en OpenGL y Direct3D 12. En
  Direct3D 12 la tabla de luces hoy solo la ve el shader de esquinas (`d3d12/scene.c:104`): se abre al de píxel.
- Las luces siguen siendo las del juego, con sus fundidos. No se agregan luces nuevas (§9, pregunta 2).

## 5. Modelos con PNG

### 5.1 La carpeta

```
data/mods/models/<número de archivo>/
  model.json
  color.png     la textura
  normal.png    relieve (opcional)
  shine.png     brillo (opcional)
  glow.png      luz propia (opcional)
```

```json
{"schema_version": 1, "model": "9F3A12C0", "scale": 4, "color": "color.png", "filter": "smooth"}
```

- `model`: huella de la malla para la que se pintó. Si otro mod cambió la malla, el PNG no calza: se rechaza y el registro dice por qué.
- `scale`: 1 a 8. El PNG mide 256 x 256 por esa escala. Con 4, 1024 x 1024: 5,6 MB en la placa por Digimon y por mapa.
- `filter`: `smooth` o `sharp`, para quien pinta con píxeles marcados.
- `"enabled": false` lo apaga, como en los otros mods.

### 5.2 Cómo se hace uno

1. `dw2003.exe --export-models [número]` escribe la carpeta con el `color.png` del disco a escala 1 y su `model.json`. Igual que
   `--export-sprites`, sale del disco de cada uno y no se publica.
2. El artista lo agranda y lo pinta encima. Las coordenadas no cambian, así que no hace falta Blender.
3. `--check-mods` dice si entra.

Los 2 archivos con zonas compartidas exportan un segundo PNG para la otra paleta.

### 5.3 Cómo se carga

- El PNG se convierte **una vez, al arrancar**, a un archivo listo para la placa en `data/cache/models`, con sus reducciones. Se rehace solo
  si el PNG cambió. En pelea se lee ese archivo por el camino que ya existe (DirectStorage o lectura normal): nada se decodifica en pleno combate.
- Lo que no carga se dibuja con la textura del juego.
- **Cara**: los rectángulos del juego se multiplican por la escala. Sirve para todos los Digimon; el caso especial de la piel actual queda
  solo para las pieles viejas.
- **Transparencia por polígono**: se respeta también con PNG.

### 5.4 Mallas nuevas

Las pieles de una pieza (`DWSK` 1 y 2) siguen cargando igual y su formato queda documentado (§7). Si traen carpeta en `models/`, usan sus PNG
en vez de la textura de 16 colores. No hace falta una versión 3.

## 6. Materiales

Tres PNG opcionales con el mismo tamaño y las mismas coordenadas que `color.png`:

| PNG | Qué lleva | Cómo se usa |
|---|---|---|
| `normal` | relieve, el formato común de Blender y Substance (Y hacia arriba) | tuerce la normal antes de la luz |
| `shine` | rojo: cuánto brilla; verde: qué tan pulido es | reflejo de las tres luces del escenario, con el color de cada una |
| `glow` | color que emite | se suma después de la luz: ojos, filos, circuitos |

- Un mod con materiales usa luz por píxel **aunque la opción esté en 0**: sin ella el relieve no existe.
- El brillo usa las luces y los colores que ya tiene el escenario. No se cambia a un modelo físico completo: las texturas del juego
  traen las sombras pintadas y quedarían iluminadas dos veces.
- Las direcciones del relieve se calculan en el píxel. El formato de los polígonos no cambia, como estaba previsto en la etapa 4.
- El brillo se baja a lo lejos junto con las reducciones, para que no titile.
- **Esta etapa hace el sistema, no los materiales de cada Digimon.** Para probarlo se hace uno de ejemplo, que no se publica si sale del disco.

## 7. Formato de mods

Hoy el README explica parte, `script-and-sound-mods.md` otra, y las pieles solo están en un comentario del código. `--check-mods`
revisa Digimon, scripts, especies y equipo (`main.c:207`).

- **`docs/mods.md`**, en inglés como el README: una sección por carpeta (`digimon`, `models`, `effects`, `scripts`, `sounds`, `species`,
  `equipment`, `sprites`, `stages`, `fightstages`), `characters.json` y los `NNNN.bin` sueltos. Cada una: para qué sirve, un ejemplo que funciona,
  los campos con sus límites, quién gana si dos mods chocan y cómo apagarlo. El README queda con un resumen y el enlace.
- **`DWSK` 1 y 2** campo por campo, para quien escriba un exportador.
- **`--check-mods`** revisa todas las carpetas, con el mismo texto: cargado, apagado o rechazado y por qué.
- **`schema_version`**: los formatos que no lo tienen lo aceptan, y sin él valen como 1. Ningún mod actual deja de andar.
- Una prueba lee los ejemplos del documento con los lectores del juego: si el formato cambia y el documento no, falla.

## 8. IA enemiga

### 8.1 Cómo decide hoy

Cada enemigo tiene **tres reglas en orden y una de reserva** (`battle.h:56`). En su turno usa la primera cuya condición se cumple
(`enemy_turn.c:224` y `:303`). En los 193 enemigos:

- 77 hacen siempre lo mismo y 16 tiran un dado. Los otros 100 miran algo.
- De las 579 reglas, 310 dicen "siempre" y 105 son azar. Solo 11 miran la vida del jugador.
- Ninguna mira las resistencias del jugador ni si ya está envenenado o paralizado.
- Si elige una técnica y no le alcanza el MP, **pierde el turno** (`:131`).

### 8.2 La opción

`enemy_ai`, en Dificultad. 0 original, de fábrica; 1 táctica. Se aplica desde el turno siguiente.

**Qué puede hacer:** solo lo que ese enemigo ya tiene: su ataque, sus técnicas y, si sus reglas lo incluyen, cambiar de Digimon. No hay ataques
nuevos, ni más daño, vida o velocidad. Lo único que cambia es la elección.

**Qué se respeta:** las reglas atadas a una pelea o a un tipo de encuentro, las de "cada tantos turnos" y las de huir. Son el guion de los jefes y de la historia. Si una de
ellas se cumple, manda.

**Cómo elige:** le da un valor a cada acción que puede pagar.

| Acción | Valor |
|---|---|
| Daño | el esperado, con la puntería, la ventaja de elemento y los golpes múltiples, sin pasar de la vida que queda. Rematar vale más |
| Estado | su probabilidad; cero si el jugador ya lo tiene |
| Curarse | la vida que recupera de verdad; cero con la vida llena |
| Mejoras y bajas | pierden valor si ya están puestas |
| Cambiar | sube si el que está recibe ventaja de elemento y el otro no |
| MP | una técnica cara tiene que rendir más que el ataque común |

Después **sortea entre las mejores, con más peso a la mejor**. Sigue siendo impredecible y no repite siempre lo mismo.

**No hace trampa:** usa lo que está en el campo. No lee la orden que eligió el jugador, sus objetos ni sus otros Digimon.

El daño esperado sale de la cuenta que ya usa el menú para mostrar la ventaja (`techShare`, parche de `tech_menu.c`), llevada a un lugar común
para los dos bandos. Así respeta el rebalance y los elementos nuevos.

### 8.3 Balance

**Las peleas se vuelven más difíciles.** Antes de darla por buena se mide con el combate de prueba, mismos equipos y semillas, con la opción en 0 y
en 1: turnos, daño recibido y derrotas. Se entrega esa tabla para decidir si hay que suavizarla. El contraataque no cambia. No toca las partidas guardadas.

Con 0 no se ejecuta nada de esto ni se gasta un número al azar: la pelea sale idéntica a la de hoy.

## 9. Qué falta decidir

1. **¿La luz por píxel viene prendida?** Recomiendo que sí, pero después de que veas capturas de los dos modos. Cambia el aspecto de todos los Digimon.
2. **¿Que los ataques iluminen?** Una explosión de fuego teñiría de naranja al Digimon que la recibe. No estaba en el plan; es barato una vez hecha
   la luz por píxel. Los escenarios no la recibirían: no tienen normales. Recomiendo dejarlo para después de ver lo anterior.
3. **¿La IA vale también para los jefes?** Recomiendo que sí, respetando su guion.

## 10. Orden de trabajo

Un commit por paso, cada uno probado antes de seguir:

1. Texturas a lo lejos, en los dos dibujantes.
2. Luz por píxel, con capturas para decidir el valor de fábrica.
3. `--export-models`, `data/mods/models`, caché y cara.
4. Materiales, con un Digimon de ejemplo.
5. `docs/mods.md` y `--check-mods` completo.
6. IA enemiga, con la tabla de balance. No depende de los anteriores: puede ir primero.

## 11. Cómo se valida

| Qué | Cómo |
|---|---|
| Sin mods y con todo en 0 | estado idéntico con `tools/replay.py` en 64 y 32 bits. La imagen solo cambia donde la textura se ve chica |
| Parpadeo | un modelo que se aleja cuadro a cuadro: se mide cuánto salta cada píxel, antes y después |
| Luz | en las esquinas, igual a la actual; polígonos sin luz, 0 píxeles distintos |
| OpenGL contra Direct3D 12 | casos nuevos en `test_renderers.c`: reducción, luz, relieve, brillo y luz propia |
| PNG a escala 1 recién exportado | el modelo se ve como sin mod: prueba que la exportación es fiel, en los 261 archivos |
| Cara, digievolución, sombras, DLSS, FSR, más imágenes por segundo, F5 y F9 | los mismos recorridos de la etapa 4, con un PNG puesto |
| Mods rotos | PNG de otro tamaño, huella que no calza, JSON mal escrito: rechazados con motivo, sin cerrar el juego |
| IA | el valor esperado contra miles de tiradas reales; peleas con jefes con guion; rebalance, elementos y Randomizer |
| Rendimiento | tiempo de la placa por cuadro antes y después, con sus ajustes |

## 12. Riesgos

| Riesgo | Qué se hace |
|---|---|
| La luz por píxel deja ver normales mal hechas en algún modelo del disco | se recorren todos los Digimon en capturas antes de elegir el valor de fábrica |
| El promedio de texturas pesa en placas viejas | solo actúa a lo lejos; se mide en OpenGL y, si pesa, se baja a 2 muestras |
| Los mods con cuatro mapas a escala 8 ocupan mucha memoria de la placa | el registro avisa cuánto usa cada uno. Se avisa, no se recorta |
| La IA resulta injusta al principio del juego | la tabla de §8.3 se hace con equipos iniciales, medios y finales |

## 13. Lo que no entra

- PNG HD de todos los Digimon: es trabajo de arte, y el sistema queda listo para recibirlo.
- Importar glTF directo: convertir un esqueleto ajeno es trabajo del visor de modelos, que es otro proyecto. Con `DWSK` documentado puede hacerlo.
- Sombras de un modelo sobre otro y reflejos del entorno.
- Técnicas nuevas para los enemigos o cambios en sus números.
- El formato de las partidas.
