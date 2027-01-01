# Etapa 4: los modelos 3D, directos a la placa

Estado: hecho (2026-12-31). Lo que sigue es el diseño; en qué se apartó lo construido y qué se comprobó, en §0.
Fuentes: `platform/`, `patches/`, `dw3_decomp/src` (solo lectura) y un conteo de las mallas de `data/files`.
Las líneas citadas son las de ese commit. `model_mesh.c` es el del juego con nuestro parche.

## 0. Lo construido

Opción `gpu_models` (1 por defecto; 0, el dibujo anterior). Se lee al empezar una pelea o un mapa. Código: `platform/scene.c`,
`scene_shader.c`, `gl/scene.c`, `d3d12/scene.c`; el juego entra por `nativeSceneMeshDraw` (`model_mesh.c`).

Diferencias con el diseño:

- **Una lista de polígonos por cuadro**, ordenada en el procesador, en lugar de un dibujo por modelo: lo transparente queda en el orden
  exacto del juego y todo sale en pocas llamadas. La placa ubica, ilumina y recorta cada polígono.
- **Más imágenes por segundo**: la placa mezcla los huesos y la cámara del cuadro anterior con los de ahora. Los saltos (cortes de cámara) se
  detectan como en `tween.c`.
- **Efectos 2D**: cada casillero de la tabla equivale a `4 << (16 - shift)` unidades; se dibujan a la profundidad del medio de su casillero.
- **Escenario**: se conservan dos descartes del original. Una pieza cuyos 9 puntos caen fuera no se dibuja, y tampoco un polígono
  vertical de más de 1023 x 511 píxeles. Sin ellos, objetos pegados a la cámara que el juego nunca mostró tapan la pelea (los satélites del
  escenario 17). Lo que está acostado (el piso) se dibuja entero. Los modelos y efectos no tienen descarte: se recortan.
- **La imagen interna de 1x** del procesador ya no tiene los modelos. Solo la usan las comparaciones de `tools/replay.py`: con la opción
  en 1 y en 0 su imagen difiere siempre, el estado no.

Comprobado, con el dibujo anterior al lado:

| Qué | Resultado |
|---|---|
| Mallas del disco (6663, 196.481 polígonos) | iguales a un lector independiente (`tools/test_scene.c`) |
| Peleas, 57 escenarios, digievolución, pieles, OpenGL y Direct3D 12 | difieren los bordes: 0,02 a 0,3 % de los píxeles (hasta 1,5 % en los escenarios de cintas, por su tramado) |
| Técnicas (82) | iguales, salvo llamas y efectos pegados a la cámara, que antes salían con agujeros |
| DLSS, FSR 3.1, 144 imágenes, F5 y F9, panorámico, campo con modelos 3D | bien |
| 60 turnos con la misma semilla | registro de la pelea idéntico |
| Repetición de una pelea, cuadro a cuadro | mismo estado y mismos números al azar |
| Procesador por cuadro (juego + dibujo) | OpenGL 3,6 a 0,9 ms; Direct3D 12 3,1 a 0,5 ms. La placa, igual |
| Lugar libre bajo los 16 MB | 64 bits 834 KB (626 antes) |

Las tablas de decimales de `gte.c` siguen con su tamaño: el dibujo anterior y los efectos 2D las usan.

## 1. Resumen

Hoy cada polígono 3D lo calcula el procesador en enteros de 16 bits, se escribe como paquete de la PlayStation y la placa
recibe un triángulo ya aplastado en 2D. El diseño manda a la placa el **modelo entero una sola vez**, y en cada cuadro solo
**dónde está cada hueso, la cámara y las luces**.

| | Hoy | Con la escena |
|---|---|---|
| Vértices | proyectados en el procesador, redondeados, con la fracción guardada aparte | proyectados en la placa, con decimales |
| Mallas en el borde | se descartan enteras por 9 puntos | la placa recorta en el borde exacto |
| Polígonos que cruzan la cámara | desaparecen o se deforman | se recortan |
| Orden de lo opaco | por polígono, más un parche de profundidad | por píxel |
| Movimiento para DLSS / FSR | se adivina por dirección de memoria | exacto, de los huesos |
| 90 / 120 / 144 imágenes | se mueve cada punto en línea recta | se mueven los huesos y la cámara |
| Memoria del juego en batalla | 1536 KB de paquetes | 200 KB, como el original (**-1336 KB**) |
| Memoria del juego en campo con 3D | 256 KB | 50 KB (**-206 KB**) |
| Memoria del juego por piel de una pieza | 640 KB cada una | 0 |

El juego sigue decidiendo todo: animación, posición, cámara, luces, qué se ve y cuándo. **No cambia el balance**: ninguna regla de
pelea lee lo dibujado. El dibujo actual queda como opción.

## 2. Cómo se dibuja hoy

1. `FIGHTSTG_updateModel` anima y arma la matriz de cada hueso; cada hueso pide dibujar su malla en una o dos capas.
2. `FIGHTSTG_drawMesh` (`model_mesh.c:1805`) pregunta si la malla se ve (`:1487`), proyecta (`:1363`), ilumina por vértice
   (`:1201`), descarta caras de atrás y escribe un paquete por polígono en la tabla de orden.
3. La proyección pierde los decimales; `gte.c` los guarda aparte por dirección, en tablas de un millón de entradas
   (`gte.c:131`): 40 MB cada una en 64 bits, dos siempre y una tercera con DLSS, FSR o más imágenes por segundo.
4. `DrawOTag` (`gpu_draw.c:55`) recorre la tabla; `gpu_prim_polygon` (`gpu_prims.c:36`) junta paquete y decimales, y manda
   triángulos 2D a `gfx_triangles`. El mismo polígono se encola también para la copia de 1x (`gpu_queue.c`).

Encima de eso hay arreglos que solo existen por este camino: escenarios lejanos (`:1779`), viento y nubes (`:1720`, `:1743`), pieles de una
pieza partidas en trozos de 256 vértices (`:778`), pieles en alta emparejadas por dirección de paquete (`:645`), el modelo 3D del campo
marcado con un bit en la página de textura (`f3d.c`) y las sombras con su propio buffer (`:1260`).

### Qué hay en los datos

Conteo de `data/files` de esta PC (434 archivos con modelos, 6660 mallas, 194.330 polígonos):

| Dato | Valor | Consecuencia |
|---|---|---|
| Triángulos por modelo | mediana 724, máximo 2245 | una pelea entera es poco para cualquier placa: no hace falta descartar nada |
| Mallas por modelo | mediana 28 | conviene un solo dibujo por modelo, no uno por hueso |
| Vértices por malla | máximo 240 | las pieles de mods pasan de eso: índices de 16 bits |
| Cuadriláteros no planos | 9520 de 117.910 (8 %) | la regla de cara visible se calcula sobre el cuadrilátero entero (§4.3) |
| Transparencia | 28.576 sumas, 300 promedios, 251 sumas a un cuarto, 0 restas | sumar no depende del orden; solo 16 archivos usan promedio |

336 entradas con forma parecida no se pudieron leer como mallas y quedaron fuera; el conversor (§8, paso 1) tiene que explicar cada una.

## 3. La capa de escena

Un archivo nuevo, `platform/scene.c`, entre el juego y los dos dibujantes. No es un motor aparte: usa la tabla `struct Gfx` que ya
existe (`gfx.h`), con tres funciones más, una versión en `gl/` y otra en `d3d12/`.

```c
/* gfx.h */
void (*scene_mesh)(SceneMesh *m);                 /* sube una malla; se llama al cargar, nunca al dibujar */
void (*scene_bones)(const float *rows, int n);    /* los huesos de todo el cuadro, una sola subida */
void (*scene_draw)(const SceneDraw *d, int pass); /* opaco, transparente, sombra, líneas */

typedef struct {
    const SceneMesh *mesh;
    int bones, bones_was;      /* dónde empiezan sus huesos: los de ahora y los del cuadro anterior */
    int first, count;          /* polígonos: todo el modelo, o la parte transparente de un hueso */
    SceneView view, view_was;  /* cámara: filas, foco, centro, ancho */
    float light[3][3], light_col[3][3], ambient[3];
    float flat[3]; int flat_on;          /* Model.setColor */
    int page_x, page_y;                  /* dónde está su textura en VRAM, o la imagen propia */
    const SceneImage *img;
    int clip[4]; float off[2];           /* el recorte y el desplazamiento de su capa */
    float fog, far, sway[4];             /* niebla, horizonte pintado, viento */
} SceneDraw;
```

### 3.1 Cómo entra al orden del juego

La tabla de orden sigue mandando. El juego ya no escribe polígonos, sino **marcas**: paquetes propios de dos palabras, como los que ya
usamos para sombras, números y efectos (`gpu_prims.c`).

- **Marca de opacos**, al principio de la tabla de su capa: dibuja todo lo opaco de esa capa con profundidad por píxel.
- **Marca de transparentes**, una por hueso que tenga, en la profundidad de su centro: así se mezclan en orden con los efectos 2D.

Los **efectos 2D de la capa de modelos** hoy quedan detrás o delante por el orden de la tabla (`sprite_effect.c:492`). Como lo opaco pasa a
dibujarse primero, un efecto detrás de un Digimon lo taparía. Solución: `DrawOTag` sabe en qué casillero de la tabla está, y cada casillero
de la capa de modelos equivale a 64 unidades de profundidad, igual para mallas y efectos. El efecto se dibuja con esa profundidad, sin escribirla. Los casilleros
especiales 0 (delante de todo) y 0xFFF (detrás de todo) conservan su sentido.

Si dentro de un hueso hay mezcla por promedio, sus polígonos se ordenan de atrás hacia delante en el procesador (300 en todo el disco).

### 3.2 Reglas de memoria

- La escena vive en memoria del port, fuera de los 16 MB. En la memoria del juego no se guarda **ningún puntero** a ella: la malla se
  busca por número de archivo y una huella de su contenido. Un estado F9 cargado la encuentra o la rehace.
- Cada marca lleva el número de cuadro. Si la lista es de otro cuadro (tras cargar un estado), no dibuja nada.
- Mallas y programas de la placa se preparan **al cargar el modelo**, con la pelea en negro. Nada pesado en el primer ataque.
- No agrega direcciones de 24 bits. (Etapa 5, hecha: los enlaces de las tablas cuentan palabras desde el inicio del exe y llegan a 64 MB;
  `include/native_tag.h`. El límite de 16 MB de este documento ya no existe.)

## 4. Formato de las mallas

El conversor lee los comandos del original (`MeshDrawState`) y une todas las mallas de un modelo en una. Tres tablas:

| Tabla | Contenido | Tamaño |
|---|---|---|
| Puntos | x, y, z; hasta 4 huesos y sus pesos | 32 bytes |
| Normales | x, y, z; huesos y pesos | 32 bytes |
| Polígonos | 4 puntos, 4 normales, 4 coordenadas de textura de 16 bits, color, material, opciones | 48 bytes |

La placa lee estas tablas y arma cada polígono (el mismo recurso que ya usan las partículas del escenario). OpenGL 3.3 con texturas de buffer,
Direct3D 12 con buffers estructurados: no sube los requisitos.

### 4.1 Una sola forma para todo

- **Modelo del juego**: cada punto sigue a un hueso con peso completo.
- **Piel de una pieza** (`DWSK` 1 y 2): hasta 4 huesos. Los trozos se unen al cargar. Se respeta su regla de huesos ocultos
  (`model_mesh.c:778`): el punto va al antecesor visible más cercano.
- **Hueso escondido** (escala de 48 o menos): sus polígonos se anulan.

### 4.2 Texturas

- **VRAM del juego**: se sigue leyendo de la VRAM que la placa ya tiene, con paleta. Por eso parpadeos, tintes y cambios de textura siguen
  andando sin tocar nada.
- **Imagen propia** (pieles en alta, modelos del campo): RGBA, con coordenadas de 16 bits.
- El número de material ya va por polígono. En esta etapa solo dice de dónde sale la textura; la etapa 6 le agrega mapas y mipmaps
  sin cambiar el formato de los polígonos.

### 4.3 Igual que el original

- **Luz**: tres luces planas más ambiente, por vértice, con la fórmula del GTE. Diferencia esperada: 1 nivel de 255 por redondeo.
- **Cara visible**: un cuadrilátero se ve si cualquiera de sus dos mitades mira a la cámara (`gte.c:354`). Se calcula entero, no por triángulo.
- **Texel transparente y bit de mezcla**: dos pasadas, como hoy.
- **Suavizado, color de 24 bits, tramado y perspectiva**: las mismas opciones, el mismo código de color.

## 5. Todo lo 3D que se muda

| Qué | Dónde está hoy | Cómo queda |
|---|---|---|
| Digimon | capa `0x1004` | un dibujo por modelo |
| Modelos de técnicas | `effect_model.c`, misma capa | igual, transparentes con marca |
| Escenario | capa `0x1002` | un dibujo; desaparecen las reglas de escenario lejano |
| Nubes y árboles con viento | `stagefx.c:1175`, `:1196` | la misma cuenta, en la placa |
| Vista del compañero | capa `0x1009`, segunda cámara | los mismos huesos con otra cámara y recorte |
| Digievolución (líneas verdes) | capa `0x1003` | cada arista como tira fina, con el recorte que mueve el juego |
| Pieles de mods, normales y en alta | `model_mesh.c`, `f3d.c` | malla con pesos; sin emparejar paquetes |
| Modelo del compañero y NPC del campo | `actor_control.c`, `f3d.c` | misma escena, marca en el lugar del sprite |
| Objetos 3D y partículas del escenario | `stagefx.c` | **no se tocan**: ya están en la placa; comparten la profundidad |

**Sombras**: el mismo modelo aplastado contra el suelo en la placa, a la misma máscara y con el mismo desenfoque. Se elimina el buffer fijo de 256 KB
de `model_mesh.c:1260`, que cuenta para los 16 MB.
**Niebla**: hoy la distancia final sale del punto opaco más lejano (`gl/draw.c:173`). Se calcula igual, con los puntos del escenario, para que no
cambie el tono.
**Pantalla ancha**: el factor 0,75 pasa a la cámara de la escena. El recuadro del compañero mantiene su corrimiento.
**Avance rápido**: un cuadro que no se muestra no manda nada a la escena.

## 6. DLSS, FSR e imágenes intermedias

**Movimiento.** Cada dibujo lleva los huesos y la cámara de ahora y los del cuadro anterior; la placa saca de ahí el movimiento exacto de cada
píxel. Reemplaza la búsqueda por dirección (`gte.c:267`), que hoy falla cuando un polígono aparece o cambia de lugar en el buffer. El escenario y los
objetos comparten la misma cámara anterior.

**90 / 120 / 144.** Entre dos cuadros se interpola la posición, el giro y la escala **local** de cada hueso, y se vuelve a armar el esqueleto. Los
giros rápidos dejan de encoger el brazo a mitad de camino. La cámara se interpola igual. Un corte de cámara muestra solo el cuadro nuevo, como hoy
(`tween.c:482`), pero medido sobre la cámara. Los efectos 2D siguen con el método actual.

**Modelo nuevo o cambio de forma**: sin cuadro anterior, no hay movimiento ni interpolación en ese cuadro.

## 7. Quién lee la imagen ya dibujada

Lista completa, revisada en el código del juego y del port:

| Quién | Dónde | Qué lee | Qué pasa |
|---|---|---|---|
| Transición campo → pelea | `field.c:118` (original) | la pantalla, copiada a VRAM | la copia también se hace en la placa (`gpu.c:177`): incluye los modelos del campo |
| Barra del cursor | `cursor.c:35` (original) | textura, escribe en pantalla | sin cambios |
| Ojos y boca | `face.c:27` (original) | textura a textura | sin cambios; va al final de la tabla, como hoy |
| Mezclas transparentes | los dos dibujantes | el color de atrás | sin cambios |
| Sombras | `gl/draw.c:192` y su par en D3D12 | oscurece lo dibujado | sin cambios |
| Pasto pisado, objetos tapados | `gl/images.c:92`, `:108` | profundidad de escenario y Digimon | la escena usa la **misma** escala de profundidad |
| DLSS / FSR | `d3d12/upscale.c` | color, profundidad, movimiento | §6 |
| SMAA, FSR 1, nitidez, líneas | `post.c` de cada dibujante | la imagen final | sin cambios |
| Imágenes intermedias | `gl_stash` / `dx_stash` | la imagen anterior, guardada | sin cambios |
| Captura F12 | `video.c:238` | la ventana | sin cambios |
| Informe F8 y de cuelgue | `crash.c` | la copia de 1x | **le faltarían los modelos** |
| Estado F5 | `state.c:106` | la copia de 1x | **le faltarían los modelos** un cuadro |
| Comparador de versiones | `trace.c:46` | huella de la copia de 1x | **cambia** |

Las postales del Digilog son archivos JPG y el minimapa lee una textura: ninguno mira la pantalla.

Los tres casos marcados salen de que los modelos ya no se dibujan en la copia de 1x. Las pieles en alta ya funcionan así. Se resuelven de este modo:

- **F8**: agrega la imagen de la ventana y la lista de modelos dibujados. Es más útil que la copia de 1x.
- **F5 / F9**: tras cargar, se espera al primer cuadro dibujado antes de mostrar.
- **Comparador**: la partida (azar y estado) debe ser idéntica entre los dos dibujos; la imagen de 1x solo se compara con el dibujo actual activado.

## 8. El dibujo actual, como opción

Una opción nueva en Gráficos, "Modelos por la placa". Con ella apagada queda el camino de hoy, completo.

- También se usa el camino de hoy si el jugador apaga profundidad, subpíxel o perspectiva: son para verse como la PlayStation, y la escena no debe
  imitar esos defectos.
- El cambio se aplica **al entrar a la próxima pelea o mapa**, porque los buffers se reservan ahí.
- Con el camino de hoy, la memoria vuelve a ser la de hoy. El buffer de sombras pasa a pedirse solo en ese caso.
- Un modelo que el conversor no entienda se dibuja por el camino de hoy y queda anotado en el registro. El buffer
  chico es el del original y le alcanza a un modelo del original; si uno de un mod no entra, no se dibuja y se avisa.

## 9. Lo que se va a ver distinto

- No desaparecen piezas en los bordes ni pegadas a la cámara.
- No tiemblan ni parpadean caras finas, y dos piezas que se cruzan se cortan por píxel.
- En pantalla ancha y con cámaras cercanas pueden verse partes del escenario que el original descartaba. Se revisan los 57 escenarios.
- Colores: hasta 1 nivel de diferencia.

## 10. Orden de trabajo

Una sola entrega, probada por partes en este orden:

1. **Conversor** y su prueba: todas las mallas del disco, polígono por polígono, contra lo que escribe `FIGHTSTG_drawMesh`.
2. **Dibujo en OpenGL y Direct3D 12**: opaco, transparente, sombra y líneas; casos nuevos en `test_renderers` que leen píxeles.
3. **Pelea**: Digimon, escenario, técnicas, recuadro del compañero, digievolución, profundidad de los efectos 2D.
4. **Pieles de mods y campo**; se retiran el emparejado de paquetes y la marca de `f3d.c` del camino nuevo.
5. **Movimiento e interpolación de huesos.**
6. **Memoria**: buffers chicos, sombras fuera de los 16 MB, tablas de decimales más chicas (solo quedan los puntos 2D y las líneas).
7. **Opción** en los dos menús y los cinco idiomas, F8, estados, README y CHANGELOG.

### Cómo se comprueba

- Partida grabada con los dos caminos: azar y estado idénticos en todos los cuadros, en 64 y en 32 bits.
- Peleas completas en el juego con el banco de pruebas: escenarios, Digimon del jugador, modelos de técnicas, pieles y DCB, comparando capturas de los
  dos caminos. Cada diferencia fuera de los bordes se explica o se corrige.
- DLSS, FSR, 144 imágenes, pantalla ancha, avance rápido, F5/F9 y cambio de opción.
- Tiempo por cuadro antes y después, con los ajustes que usás.

## 11. Riesgos

| Riesgo | Respuesta |
|---|---|
| Un efecto 2D queda del lado equivocado de un Digimon | profundidad por casillero (§3.1) y revisión de todos los efectos de la tabla |
| Una técnica depende de que algo se descarte | comparación de capturas por técnica; excepción por modelo si aparece |
| Tirón al cargar | conversión y subida durante la carga, cronometradas |
| 32 bits | solo OpenGL; mismo formato y mismas pruebas |
| Dos caminos que mantener | el actual queda congelado: las novedades van solo a la escena |

## 12. Lo que queda preparado y lo que no se hace

Preparado para la etapa 5: nada nuevo usa direcciones de 24 bits. Para la etapa 6: normales y material por polígono, imágenes propias y un dibujo
separado del 2D, listo para luz por píxel.

No entra ahora: mipmaps, luz por píxel, materiales, sombras proyectadas sobre otros modelos ni un formato de mods nuevo (etapa 6).

## 13. Alternativas descartadas

| Alternativa | Por qué no |
|---|---|
| Arreglar solo el descarte de mallas | la escena lo elimina; sería trabajo tirado |
| Seguir con paquetes y mandar más decimales | no resuelve memoria, movimiento ni interpolación |
| Un dibujo por hueso | 28 veces más llamadas sin ganancia |
| Dibujar también los modelos en la copia de 1x | mantiene todo el costo de hoy para que lo lean solo F8, F5 y el comparador |
| Pasar las texturas a RGBA al cargar | rompe parpadeos, tintes y cambios de textura, que escriben en VRAM |
| Mover los huesos al reloj de la pantalla | cambiaría el juego; la interpolación solo toca el dibujo |
