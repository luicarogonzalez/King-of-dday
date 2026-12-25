# Paneles con mouse: lo que hablan el juego y el cliente

El juego arma cada panel con piezas simples (textos, botones, filas) y el cliente propio las dibuja y les da mouse. Asi se agrega o se cambia un menu solo en el servidor, sin que nadie tenga que bajar otro cliente.

- Codigo: `src/p_panel.c` en el mod, `engine/client/cl_panel.c`.
- El cliente se anuncia con el userinfo `dday_client` (hoy `6`, solo lectura; el `1` no conoce `s`, `v` ni el comando `soldier`, el `2` no conoce `k`, el `3` no conoce `I`, el `4` no dibuja las barras de vida y stamina y el `5` no conoce `H`). A los demas (r1q2, q2pro) el juego les manda los menus de texto de siempre.
- El panel viaja en el `svc_layout` de siempre y se muestra mientras `STAT_LAYOUTS` lo diga. Maximo **1280 bytes**: el juego nunca manda mas, y si algo no cabe lo saca sin cortar una pieza por la mitad.

## Lienzo

- Unidades propias, con el (0,0) arriba a la izquierda **del contenido** del panel. El marco, el titulo y las pestanas los pone el cliente por fuera.
- El panel mide `w` x `h` unidades (hasta 480 x 270). El cliente lo centra y lo agranda todo lo que quepa en la pantalla real, sin mirar `gl_hudscale`, con un tope del 85% de la altura.
- Una letra mide 8 x 8 unidades; las lineas de texto van cada 10. El titulo y las pestanas pueden usar otra letra.
- Colores, por letra: `w` blanco, `n` normal (gris claro), `d` apagado, `g` verde, `r` rojo, `y` amarillo, `o` dorado, `b` azul (aliados), `a` rojo oscuro (eje).

## Piezas

Todo va separado por espacios. Los textos entre comillas, sin comillas adentro; vacio es `""`. Los numeros son enteros. Una pieza desconocida se salta hasta la siguiente letra conocida, para que un cliente viejo aguante un servidor nuevo.

La primera es siempre el panel. Un layout que no empieza con `dpanel` es de los de siempre.

| Pieza | Campos | Que es |
|---|---|---|
| `dpanel` | `id w h sel "titulo" "derecha"` | empieza el panel. `id`: numero de este menu, que el mouse devuelve. `sel`: elemento elegido con el teclado, -1 si no hay. `derecha`: texto a la derecha del titulo (creditos, puntos) |
| `T` | `n flags "texto"` | pestana, de izquierda a derecha en el orden en que llegan |
| `B` | `n x y w h flags "texto"` | boton con el texto al centro |
| `R` | `n x y w h flags "texto" "derecha"` | fila de una lista, que se puede elegir |
| `P` | `n x y w puntos max flags "nombre" "valor"` | fila de puntos, 14 de alto: nombre, cuadritos llenos y vacios (o `puntos/max` si no caben), valor y los botones - y + |
| `C` | `n x y w h flags "titulo" "linea" "modelo"` | tarjeta con un modelo que gira (clases) |
| `I` | `n x y columnas lado paso flags "modelos" "casillas"` | casillas de un inventario, abajo |
| `t` | `x y color lado "texto"` | texto. `lado`: `l`, `c` o `r`, con `x` como borde izquierdo, centro o borde derecho |
| `w` | `x y ancho color "texto"` | parrafo que el cliente corta en lineas. `\n` corta donde uno quiera: con eso una lista de 8 nombres es una sola pieza |
| `b` | `x y w h valor max color` | barra |
| `i` | `x y w h "imagen"` | imagen de `pics` |
| `m` | `x y w h flags "modelo"` | modelo que gira, en un marco |
| `s` | `x y w h "aspecto" "manos"` | un soldado de pie, con su arma, en un marco: `usa/class_medic` es `players/usa/tris.md2` con esa piel, y `usa/w_m1` es `players/usa/w_m1.md2`. Vacio es nada |
| `H` | `x y w h parte "cabeza|pecho|estomago|piernas|pies"` | el cuerpo de un soldado con lo que recibio en cada parte: el texto de cada una va al lado, y vacio es que esta sana. `parte`: la del golpe que lo mato, de 0 a 4 (late en rojo), -1 si no fue en ninguna |
| `v` | `x y w "nombre|valor\nnombre|valor"` | lista de valores, uno cada 10: el nombre a la izquierda y el valor a la derecha. Los que valen `0` o `-` salen apagados |
| `k` | `x y paso color "linea\nlinea"` | columna de textos, uno cada `paso` |
| `l` | `x y w` | linea horizontal |
| `g` | `x y w h` | caja hundida, detras de lo que venga despues |
| `q` | `n "texto"` | ayuda del elemento `n`, al poner el mouse encima o elegirlo. `\n` corta la linea |

- `n`: numero del elemento, de 0 a 199, unico en el panel. Las pestanas usan de 100 a 119.
- `I` es una tabla de casillas cuadradas de `lado`, una cada `paso`, de izquierda a derecha y de arriba a abajo. Cada una es un elemento: `n`, `n+1`, `n+2`... (40 como mucho). `modelos` son hasta 10, separados por `|` (como los de abajo, sin piel); vacio repite los de la `I` anterior. `casillas` trae tres caracteres por cada una: el numero del modelo (`.` si no hay nada: se ve el hueco y no se puede pulsar), el color de su calidad y una marca (`+` flecha verde, mejor que lo que lleva; `-` no tiene ninguna de esa clase y el modelo se ve en sombra; `.` nada). Los `flags` son de todas; con el 8, el boton derecho o SUPR mandan la `parte` 1.
- `modelo`: si termina en `.md2`, la ruta completa; si no, corta: `weapons/usa/g_m1` es `models/weapons/usa/g_m1/tris.md2` (9 tarjetas con la ruta completa se llevan un tercio de los 1280 bytes). Opcionalmente `ruta|piel`.
- `{comando}` dentro de cualquier texto: el cliente lo cambia por la tecla que lo tiene (`{mine}` es `6`), en mayusculas. Si ninguna lo tiene, el nombre del comando. Asi la ayuda muestra las teclas de cada uno. Tambien vale en un `centerprint`, solo para quien tiene nuestro cliente (`Panel_HasClient`).
- `flags`, sumados: 1 activo (la pestana de este menu, la clase actual), 2 desactivado (gris, no se puede pulsar, pero muestra su ayuda), 4 destacado (dorado), 8 el `-` se puede pulsar, 16 el `+` se puede pulsar, 32 avisar al juego cuando el mouse se queda encima (`phover`).

## Mouse y teclado

El cliente resalta lo que esta bajo el mouse y muestra su ayuda por su cuenta, sin preguntarle al servidor. Al juego le llega solo:

| Comando | Cuando |
|---|---|
| `pclick <id> <n> <parte>` | click en un elemento. `parte`: 0 el elemento, 1 su `-`, 2 su `+`. En una fila `P` y en una casilla `I`, el boton derecho es `-` |
| `phover <id> <n>` | el mouse lleva 0,1 s quieto sobre un elemento con el flag 32 que no es el elegido (ni esta desactivado). El juego lo elige (`sel`) y manda el panel otra vez, sin hacer nada mas: es para mirar antes de apretar |
| `invnext`, `invprev` | rueda, y flechas abajo y arriba |
| `invuse` | ENTER: lo mismo que un click en el elegido; en una fila `P`, el `+` |
| `invdrop` | flecha izquierda, RETROCESO o SUPR en una fila `P`: el `-`; en una casilla `I`, solo SUPR y RETROCESO. La flecha derecha es `invuse` solo si el elegido es una fila `P` |
| `putaway` | ESC, la x del titulo o click fuera del panel: cerrar |

Tambien salen como `pclick`, sin nada nuevo para el juego: RE PAG y AV PAG abren la pestana anterior o la siguiente, y mantener el mouse apretado en un `-` o un `+` lo repite (a los 0,45 s, y despues cada 0,13 s) mientras el panel que llega lo siga permitiendo.

- `soldier` (TAB) abre la hoja del soldado, o cierra el panel que haya. `soldier show` solo la abre: es lo que manda "Soldier" del menu de ESC. El cliente lo manda solo si este servidor ya le mando algun panel; en otro de D-Day TAB sigue siendo el marcador (`help`), porque ahi la palabra saldria en el chat.
- El juego ignora un `pclick` si `id` no es el del menu que tiene abierto (el segundo click de un doble click caeria en otro menu), o si el elemento no existe o esta desactivado. **Nunca confia en lo que manda el cliente**: revisa puntos, limites y permisos como si viniera de la consola.
- `phover` llega 5 veces por segundo como mucho, una sola vez por elemento hasta que el mouse sale y vuelve a entrar, y nunca por mover la rueda o el teclado bajo un mouse quieto. Se revisa igual que un `pclick` (`id`, que exista, que tenga el flag 32, no desactivado); si no calza se ignora en silencio. Sin el flag no se manda nunca, asi que un juego viejo no lo ve.
- `id` cambia cuando se abre otro menu u otra pestana, no cuando la misma se redibuja.
- Un click (`parte` 0) en una fila `P` solo la elige con el teclado: no gasta nada.
- Mientras hay un panel, el mouse mueve el puntero y no la vista, y sus botones no disparan. El movimiento con el teclado (WASD) sigue.

## Como los dibuja el cliente

Para ubicar las piezas (todo en unidades del lienzo):

- El panel entero mide 28 mas de ancho y 63 mas de alto que `w` x `h` (marco, titulo y pestanas). Un panel chico no se agranda hasta llenar la pantalla: sus letras quedan como las de uno grande.
- Una letra ocupa en promedio 4,5 de ancho, nunca mas de 8. Un texto que no cabe en su pieza se achica hasta un 25% y, si aun no cabe, termina en `..`. Los `t` de color `o` van en negrita.
- Despues de dos o mas espacios, el texto salta a la columna de esa letra (una columna = el ancho de un digito): una lista rellenada con espacios, `%-16s%4i`, queda alineada aunque las letras no midan lo mismo.
- Fila `P`: nombre desde x+6 hasta x + 30% del ancho; ahi parten los cuadritos, de 7 cada uno; el valor termina en x+w-33; `-` y `+` ocupan los ultimos 27. Un encabezado sobre los valores va con lado `r` en x+w-33. Un texto debajo de la fila va en y+18.
- Tarjeta `C`: el modelo arriba y dos lineas abajo; si es mucho mas ancha que alta, el modelo a la izquierda. Con menos de 45 de alto no lleva modelo.
- Un modelo largo (un fusil) se mece de costado; los demas giran.
- Ayuda `q`: una hoja de papel de hasta 176 de ancho. Si trae varias lineas, la primera va en negrita como titulo.
- La tecla que sale de `{comando}` se ve en dorado.
- Un `centerprint` que llega con un panel abierto se muestra en una tira de papel sobre el borde de abajo: sirve para avisos ("no te quedan puntos").
- Si el juego no cierra un panel con `putaway` (el de elegir clase al entrar), otro ESC pasado medio segundo abre el menu principal: siempre hay salida.
- Los clicks de los primeros 0,2 s de un panel recien aparecido se ignoran: quien estaba disparando no quiso apretar nada.
- Un panel que no se entiende desde el principio (el `dpanel` mal escrito) no se dibuja; ESC igual manda `putaway`. Una pieza mala se salta sola.
- Para probar un panel sin servidor: `panel_test <archivo>` en la consola del cliente, con el archivo en la carpeta del juego. Lo que el panel mandaria se ve en la consola.

## Ejemplo

```
dpanel 7 400 230 1 "Soldier" "Skill points 2"
T 100 0 "Class" T 101 1 "Skills" T 102 0 "Talents"
t 10 6 o l "Infantry, level 7"
P 0 10 24 380 2 5 24 "Mines" "2 mines" q 0 "Proximity mines.\nKey: 6"
P 1 10 40 380 0 5 16 "Barbed wire" "-"
B 20 300 210 90 16 0 "Close"
```

Uno de cada pestana, tal como viajan, en `docs/paneles-ejemplo/`: sirven para probar el cliente sin servidor. Los escribe `tools/test/test_panels.py` con lo que manda el juego.
