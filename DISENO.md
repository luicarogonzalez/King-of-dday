# Kings of Normandy

Mod PvP basado en D-Day. El nombre lo eligio el dueno el 24-12, despues de descartar KOTB (King of the Beachhead) y D-Day Commander: es la idea de KOTS (rey del servidor) en la guerra. Se cambia en `engine/qcommon/product.h` (`MOD_NAME`, `MOD_TAGLINE`), en `MOD_TITLE` de `src/g_local.h` y en el `hostname` de `play.ps1`. La carpeta del juego sigue siendo `dday`.

Mod aparte de Vortex: solo PvP, con armas, modelos, clases y comandos de D-Day: Normandy, y una progresion lenta por encima. Gratis, para revivir la comunidad.

Base: https://github.com/ddaychile/release-dll, rama `devel-clean` (12-2026).

## Decidido

- Modos, en este orden:
  1. **Free for all** (prueba de concepto).
  2. **Team deathmatch**: minimo 4 jugadores, con autobalanceo.
  3. **Search and destroy**.
- **PvP arcade**, competitivo.
- Cada clase usa una sola arma (mas el cuchillo).
- **Dinero:** el que muere suelta un bolso y quien lo recoge gana creditos.
- **Progresion lineal, como en Vortex**: experiencia y niveles, lenta. Cada clase tiene su propio nivel.
  - Vida: +5 por nivel (100, 105, 110...).
  - Por nivel: 1 punto de habilidad y 1 punto de arma. Cada 2 niveles: 1 punto de talento.
  - Arma: dano (muy poco: 10 puntos = +10%), cadencia, recarga, ruido y manejo (Handling, abajo).
- **Pocas habilidades**, de la Segunda Guerra Mundial: minas, alambre de puas (pega fuerte y deja un sangrado que hay que curar), lodo que frena, erizos que bloquean el paso, resistencia (maximo y regeneracion), primeros auxilios y cartuchera.
- **Base de datos** Postgres, como Vortex (abajo).

## Team deathmatch

`src/p_tdm.c`, con `+set ffa 0 +set tdm 1` (se cambian con el mapa). Si los dos estan en 1 manda el FFA y la consola lo avisa. Son los dos equipos del mapa, con las mismas clases, niveles, trampas y bolsos del FFA, sin limite por clase.

- **Hasta tener 4 jugadores** es calentamiento: se juega, pero no hay marcador, XP, creditos, bolsos ni reloj, y la pantalla dice "Waiting for players 2/4". Con 4: cuenta de 5 segundos, se borran trampas, armas del suelo y marcador, y todos entran de nuevo con la vida llena.
- **Si se van** y quedan menos, la partida sigue 30 segundos con el reloj andando. Si nadie llega, vuelve al calentamiento y ese marcador se pierde (la XP ganada no). Si no queda nadie, vuelve de inmediato.
- **Entrar**: al equipo con menos jugadores; si son iguales, al que va perdiendo; si no, al que suma menos niveles.
- **Autobalanceo**: con 2 o mas de diferencia por 10 segundos se avisa al ultimo que entro al equipo grande, y cuando muere pasa al otro con su clase, su marcador y sus creditos. Si en 10 segundos mas no ha muerto, tambien vale cualquiera de ese equipo que muera. Nunca el mismo dos veces seguidas. Mandan los numeros; los niveles solo desempatan.
- **Pedir cambio**: en el menu (Choose a Team), solo si no deja los equipos disparejos, y una vez cada 30 segundos. Estando vivo hay que morir; si estaba herido, cuenta como baja para el rival.
- **Fuego amigo**: nada. Ni balas, cuchillo, explosiones, fuego, sangrado, Suppression ni trampas de un companero hacen algo, y sus minas no explotan con uno. Lo propio si duele. Los erizos bloquean a todos.
- **Bolso**: solo lo toma el equipo rival del muerto; sus companeros pasan por encima y queda ahi.
- **Final**: 50 bajas del equipo o 10 minutos. Empate: muerte subita de 60 segundos (la proxima baja gana) y si nadie mata, empate. Cada jugador del equipo que gana recibe 50 XP. Un suicidio es una baja para el rival, como en D-Day.
- **Donde se aparece**: en cualquier punto del equipo (los de todas las clases, no solo la propia), el mas lejos de los enemigos y que ninguno vea, sin repetir el de los ultimos 5 segundos. Siguen los 3 segundos sin recibir dano y las zonas de aparicion del mapa (`spawn_protect`), donde ahora tampoco hacen dano las explosiones ajenas de ningun tipo.
- **Bots**: `alliedlevel` + `axislevel` es el total de jugadores que se quiere, mitad por equipo; los bots llenan lo que falta y salen cuando entra gente. No cuentan para el minimo.
- **Mapas**: sirven los de D-Day con dos equipos; los objetivos no se usan. `ents/<mapa>_tdm.ent` reemplaza las entidades del mapa y, si hay alguno, la rotacion va solo entre esos; si no, `sv_maplist`. Para cambiar de mapa, r1q2 necesita `sv_allow_map 1`.

| Perilla | Valor | Que es |
|---|---|---|
| `tdm_minplayers` | 4 | jugadores para que empiece |
| `tdm_count_bots` | 0 | 1: los bots cuentan para el minimo |
| `tdm_countdown` | 5 | segundos de cuenta |
| `tdm_grace` | 30 | segundos que sigue la partida con menos del minimo |
| `tdm_fraglimit` | 50 | bajas del equipo para ganar (0 = sin limite) |
| `tdm_timelimit` | 10 | minutos (0 = sin limite) |
| `tdm_suddendeath` | 60 | segundos de muerte subita (0 = empate directo) |
| `tdm_win_xp` | 50 | XP para cada uno del equipo que gana |
| `tdm_balance_time` | 10 | segundos disparejos antes de mover a alguien (0 = nunca) |

- **Medic**: pelea con su pistola. Se cura a si mismo (abajo); a los demas no.
- **Para search and destroy**: `Mode_Teams ()` es verdadero en todo modo con dos equipos y clases (fuego amigo, balanceo, bolsos, aparicion, pantalla) y `Mode_Classes ()` en todo el que tenga progresion. El modo nuevo se agrega a `Mode_Teams` y pone sus reglas donde este pregunta `G_IsTDM ()`.
- **Pruebas**: `tools/test/test_tdm.py`; `sv tdm` muestra el estado y `sv switch <id>` cambia a uno de equipo sin mirar los numeros.

## Puntos que se ponen y se quitan

Los de habilidad, de arma y de talento, de a uno o todos los de una pestana, cuando uno quiera (`src/p_soldier.c`, "POINTS").

- **Cuesta creditos** quitar un punto de habilidad o de arma: `respec_cost` (10) cada uno, lo mismo que trae el bolso de un jugador. Quitar todos cuesta la suma (200 los 20 puntos del nivel 20). Ponerlos es gratis. Los de talento no cuestan: `respec_cost_talent` (0). El recien puesto se devuelve gratis durante `respec_undo` (30) segundos, por si uno se equivoco. `sv givecredits <id> <n>` da o quita creditos.

- **La espera**: para quitar uno hay que llevar `respec_wait` (10) segundos sin disparar ni perder vida; 0 = siempre. Muerto, mirando, en el calentamiento o entre dos mapas no hay espera. Poner uno se puede siempre.
- **Trampas**: las que ya no caben se van, primero las mas viejas. La espera de la proxima nunca queda mas corta que la de los rangos nuevos: poner al 5, dejar la trampa y sacar los puntos no sirve.
- **Aguante y vida**: bajan al maximo nuevo; al subir, el maximo sube y lo demas se recupera solo.
- **Cartuchera**: sus cargadores se entregan al aparecer. Un rango menos quita uno, y al volver a ponerlo se devuelven solo los que se quitaron en esa vida: no sirve para llenarse de nuevo.
- **Vendaje**: si cambia First aid en medio de uno, se corta.
- **Lo que no se cierra**: lejos de la pelea uno puede poner sus puntos en Field medicine, curarse y volver a los suyos. El Medic ya se cura solo, asi que gana poco.
- **En los menus de texto**: `invdrop` (RETROCESO) sobre la fila, o la fila "ENTER: adds a point", que cambia el sentido.
- **Pruebas**: `tools/test/test_respec.py`, y `respec` en `tools/test/test_store.py` para la base de datos.

## Recovery: vida que vuelve sola

Habilidad general pedida por el dueno (23-12). 0,1 de vida por segundo cada punto y hasta 10 puntos, no 5 como las demas: 0,5 con 5 y 1 con 10 (`regen_health`). Funciona siempre, tambien peleando; no mientras se sangra (alambre, pecho) o se quema: primero hay que vendarse.

Es poco a proposito. En una pelea de 5 segundos son 5 de vida como mucho; se nota entre una y otra. Lo que hace que un nivel 20 aguante mas que un nivel 0 son los 40 de vida que ya da el nivel: un tiro mas al pecho con M1, Thompson, MP40, M1919 o Browning. Con el Mauser (180) y los rifles del Sniper no cambia nada.

## Sangre

Pedida por el dueno (23-12). La de D-Day es algo invisible que sale volando por detras del cuerpo y deja unos puntos lejos: no se veia. Ahora cada herida avisa donde fue y de donde vino el tiro (`src/p_blood.c`), con los mensajes que Quake 2 ya tiene.

- **Nuestro cliente** (`client/cl_blood.c`): niebla roja donde entra y donde sale la bala, gotas que caen, y manchas en la pared de atras y en el piso, que crecen si caen mas en el mismo sitio. Un golpe de 60 o mas hace la grande. Quien sangra por el alambre gotea, y un muerto deja un charco.
- **Los demas clientes** ven una rociada de puntos rojos.
- `blood 0` en el servidor vuelve a la de D-Day. En el cliente, `cl_blood` 0 nada, 1 solo puntos, 2 todo; `cl_blood_time` (30) segundos que dura una mancha. Son 64 como mucho.
- El fuego, las caidas y los punos no sacan sangre; un tiro que para el casco, tampoco.
- La textura y el modelo salen de `tools/gen_blood.py` del cliente.

## Carga de TNT (C4)

Pedida por el dueno (23-12): plantarla y hacerla explotar con un comando. En pantalla se llama "TNT charge" porque el C4 es posterior a la guerra; el nombre es una linea en `skill_info`.

- **`c4`** (tecla 0) la pega en la pared o el techo que uno mira, a menos de 72; si no, en el piso. **`detonate`** (tecla Z) hace explotar todas las propias, una tras otra.
- Se puede pasar por encima, pero un balazo de cualquiera la hace explotar: verla sirve de algo.
- No explota recien puesta (`c4_arm`, 1 s: no es una granada), ni a mas de `c4_range` (1500), ni estando muerto. Al dueno tambien le hace dano; a su equipo, no.
- Cuantas a la vez y la espera, como las otras trampas: 1, 2, 2, 3 y 3; 35 s con un punto y 21 con cinco.

| Perilla | Valor | Que es |
|---|---|---|
| `c4_damage` | 170 | dano en el centro; baja 1 cada 2 unidades (la mina: 130) |
| `c4_radius` | 190 | hasta donde llega (la mina: 130) |
| `c4_range` | 1500 | distancia maxima del detonador (0 = sin limite) |
| `c4_arm` | 1 | segundos hasta que se puede usar |
| `c4_time` | 180 | segundos en el sitio |
| `c4_delay` | 35 | segundos entre dos, con un punto |

Prueba: `tools/test/test_charge.py`.

## Trampa de oso, bolso trampa, humo y saqueo

Elegidas por el dueno el 23-12, de noche. Con ellas son 13 habilidades: es lo que cabe en la pestana y en el menu de texto de los otros clientes (1024 bytes, hoy 952).

- **Trampa de oso** (`beartrap`, tecla 4): muerde (`beartrap_damage`, 35), agarra `beartrap_hold` (3) segundos y deja sangrando hasta vendarse. Agarrado se puede disparar, girar y vendarse, no saltar. Al soltarlo, ninguna otra lo toma por `beartrap_rest` (3) segundos: rodear a alguien de trampas no lo deja clavado. Se usa una vez.
- **Bolso trampa** (`fakebag`, tecla 5): igual al bolso de un muerto, y explota al recogerlo (`fakebag_damage` 140, `fakebag_radius` 120) sin dar creditos. Un tiro lo hace explotar de lejos: quien desconfia, dispara. Su dueno y su equipo pasan por encima.
- **Granada de humo** (`smoke`, tecla G, `src/p_smoke.c`): una nube que dura `smoke_time` + `smoke_time_rank` por punto (10 s con uno, 18 con cinco). Nadie ve a traves, tampoco los bots (`Smoke_Blocks`). Como mucho 8 nubes a la vez. Nuestro cliente la dibuja con bocanadas suaves (`client/cl_smoke.c`) y no hay opcion para verla menos; los demas ven un bulto cerrado, que tapa lo mismo.
- **Saqueo** (`loot`, pasiva): cada bolso de un muerto da ademas cargadores, `loot_ammo` (20%) de los de su arma por punto, sin pasar de los que uno trae al aparecer. Con 5 puntos un bolso repone todo.
- Los modelos de la trampa y del bulto de humo salen de `tools/gen_beartrap.py`; las bocanadas, de `tools/gen_smoke.py` del cliente. `sv sees <id> <id>` dice si un bot veria a ese jugador.

Prueba: `tools/test/test_skills.py`.

## Equipo

Pedido por el dueno el 24-12: piezas que caen, para equipar, y una mochila para llevar las demas (`src/p_gear.c`). Cinco piezas con los afijos y rangos que el dio:

| Pieza | Puede dar |
|---|---|
| Casco (`helmet`) | 1 a 5 menos de dano por golpe; 10 a 33% de resistir un tiro a la cabeza |
| Armadura (`armor`) | 1 a 5 menos de dano por golpe; 10 a 33% de no sangrar |
| Arma (`weapon`, "weapon kit") | 5 a 15 balas mas en cada cargador; 1 a 3 cargadores mas al aparecer |
| Cinturon (`belt`) | 0,2 a 1 de vida cada 2 segundos |
| Botas (`boots`) | 1 a 8% mas rapido |

- **Caen de los muertos**: `gear_drop` (15%) de los jugadores y `gear_drop_bot` (8%) de los bots que mata un jugador. Duran `gear_time` (45) segundos en el suelo. Las toma cualquiera menos el muerto (con equipos, solo el rival), y los bots no. Nadie pierde lo que lleva: la pieza sale nueva. Matar siempre al mismo baja la posibilidad, como con la XP.
- **Calidad**: Standard (blanca, 69%) da una sola cosa, en la mitad baja del rango; Veteran (azul, 25%) da todas las de su clase, entre el 20 y el 75%; Elite (dorada, 6%), todas, entre el 60 y el 100%. Perilla: `gear_quality "25 6"`.
- **Al recogerla** se pone sola si no lleva ninguna de esa clase; si no, va a la mochila (12). Mochila llena: la pieza se queda en el suelo.
- **Son del jugador, no de la clase** (decidido por el dueno el 24-12): las mismas para las nueve. Lo del arma se adapta a la de cada una: las 5 a 15 balas valen tal cual con cargadores de 30 o mas; uno mas chico recibe su parte (15 son 4 en un Garand de 8 y 3 en un fusil de 5), y un lanzacohetes lleva un cohete mas por cada 5.
- **El dano** baja en balas, cuchillo, explosiones y trampas, nunca mas de la mitad del golpe. El fuego y el sangrado no cambian: son golpes chicos y seguidos, y quedarian en nada.
- **El casco** no se suma al 9% que ya tiene todo el mundo en D-Day: cuenta el mayor de los dos. Las SMG y LMG siguen sin hacer tiro a la cabeza a quien tiene mas de 30 de vida.
- **La armadura** se sortea por herida. Si la detiene, nada lo hace sangrar por 3 segundos: el alambre, que muerde cada segundo, terminaria ganando siempre. En un tiro al pie tampoco sangra, pero cojea.
- **Los cargadores** se dan al aparecer. Ponerse o quitarse el kit a mitad de vida no regala ni quita nada que no se haya dado.
- **Vender**: boton derecho dos veces sobre una pieza de la mochila, `gear_sell` (3) creditos la Standard, 9 la Veteran y 18 la Elite. Lo que uno lleva puesto no se vende.
- **Pestana Gear** (tecla I, o TAB): lo puesto, la mochila y el detalle de la pieza bajo el mouse contra la que uno lleva. La flecha verde es "mejor que la tuya"; la pestana queda dorada si hay algo sin ver. Los otros clientes tienen el comando `gear` con menu de texto.
- Los rangos son cvars: `gear_damage "1 5"`, `gear_headshot`, `gear_bleed`, `gear_rounds`, `gear_mags`, `gear_regen` (decimas), `gear_speed`. Al bajar un rango, lo guardado se recorta al cargar. Un afijo nuevo es una fila mas en `affix_info`.
- **Para probar**, en la consola del servidor: `sv gear <id>` muestra lo que tiene; `sv gear <id> helmet 3` le da un casco Elite; `sv gear <id> helmet damage 5 headshot 33`, uno a mano; con `ground` al final, cae al suelo.
- Modelos propios: `tools/gen_gear.py`. Prueba: `tools/test/test_gear.py` y `gear` en `test_panels.py`, `test_store.py` y `test_tdm.py`.

Con lo mejor de todo (10 menos por golpe) y nivel 20, contra un nivel 0 sin nada, uno aguanta 1 o 2 golpes mas; 3 mas a las piernas con una SMG. Quien mas lo siente es la pistola del Medic, que pega poco: 3 a 5 balas al pecho y 5 a 10 a las piernas. El francotirador sigue matando de un tiro, salvo a las piernas de uno de nivel 17 o mas con casi todo al maximo.

## Cobertura

`src/p_cover.c`. Los mapas de D-Day son para dos bandos que avanzan; en un todos contra todos quedan abiertos y gana el que tiene una esquina. En cada partida aparecen al azar sacos de arena, parapetos altos, cajas, suministros con lona, tambores, muros en ruinas, heno, rocas, arboles secos y un Panther quemado. Los modelos salen de texturas y modelos del propio D-Day (`tools/gen_cover.py`).

- **Donde**: primero en lo mas abierto. Se mide cuanto se ve desde cada punto del piso y cuanto hay que correr hasta la pieza mas cercana, y se pone una donde eso es mas, hasta que nadie este a mas de `cover_gap` (240) o haya `cover_count` (40). Heno, rocas y arboles, solo sobre tierra; ruinas y tanque, solo a cielo abierto.
- **Nunca encierra a nadie**: cada pieza necesita 56 de piso libre alrededor, lejos de puertas, ascensores, objetivos y puntos de aparicion. `sv cover verify` recorre el mapa y dice si algun lugar quedo sin acceso: 0 en 168 tiradas de 21 mapas.
- **Cubre de verdad**: para balas, cohetes, granadas y minas, y no se rompe. Una mina no se puede poner dentro de una pieza.
- **Los bots** no la conocen: se quitan los enlaces de sus rutas que una pieza corta, y nunca se pone una donde no hay otro camino. Pelean igual que sin ella.
- **Mas puntos de aparicion** en todos contra todos: varios mapas tienen 2 a 4 y alguien esperaria ahi. Se agregan hasta `ffa_spots` (14), donde caminan los bots y lejos unos de otros.
- `sv cover` lista las piezas; `reroll`, `clear`, `measure`, `ban <n>` (nunca mas ahi), `pin <n>` (siempre ahi; quedan en `cover/<mapa>.txt`). `cover 0` lo apaga.
- Quien entra con otro cliente sin estos modelos choca con algo que no ve: hay que darselos junto con el resto.

**Mapas** (`tools/test/cover_maps.py`, `tools/map_textures.py`): de los 73 con rutas para bots, a los 31 terminados en `bh` les faltan casi todas las texturas (un paquete `hires` que no viene en el instalador; se ven como una red roja). La rotacion de `play.ps1` empieza por los tres propios y sigue con los que tienen calles y setos: dday2, inland4, toujane, inland2, poldday5, soviet7, inland7 y desert7. En dday1, de cada 100 parejas de lugares, 27 se ven entre si; en estos, entre 11 y 18.

## Mapas propios

Compactos, con aire de D-Day y pensados para todos contra todos: muchos caminos que dan la vuelta, varios pisos, y ningun sitio con una sola entrada. Cada uno se hace con un script (`tools/maps/ffa_*.py`), con texturas y modelos de D-Day y nada mas.

| Mapa | Que es | Puntos de aparicion |
|---|---|---|
| `ffa_stcroix` | Pueblo: plaza con un crater que cae a las alcantarillas, iglesia con cripta y campanario, hotel, tiendas unidas por arriba, ruinas y patios | 26 |
| `ffa_omaha` | Playa con lanchas y erizos, muro con dos brechas, casamatas unidas por una galeria bajo el acantilado, y arriba trincheras y puesto de observacion | 29 |
| `ffa_bocage` | Granja dentro de un camino hundido, campos cerrados por setos, planeador estrellado, arroyo con puentes, molino que gira y capilla | 30 |
| `ffa_juno` | Playa de Normandia con marea baja: la pelea es en la arena, con dunas, crateres y un barco de desembarco varado por el que se pasa; muelle, muro con dos bunkers unidos por debajo, y detras hotel, villa, cafe y jardines | 36 |
| `ffa_jungle` | Selva del Pacifico: cerro con un anillo de trincheras y refugios excavados debajo, rio con cascada y cueva, aldea de bambu sobre pilotes, avion estrellado, templo en ruinas y pantano | 31 |
| `ffa_reactor` | Planta alemana dentro de una montana: al medio, el reactor con agua que quema (20 de vida por segundo; se sale por los escalones) y pasarelas encima; turbinas, laboratorio, control, agua pesada, tuneles y patio | 32 |

Los tres ultimos los pidio el dueno el 24-12, antes de publicar el mod. Los probaron bots, en todos contra todos y en equipos; falta que los jueguen personas.

- **Aparicion en todos contra todos** (vale para cualquier mapa): al azar entre los puntos que ningun jugador ve y que tienen a todos a mas de `ffa_spawn_far` (600). Si hay menos de 3 asi, entre los 3 mas lejanos, como antes. En TDM cada equipo usa la mitad de su lado.
- **Hacerlos**: `tools/maps/make.sh <mapa> <carpeta> <gamex86_64.so> [fast]` compila (qbsp3, timvis3, arghrad de QuArK), lo deja en `maps/`, hace las rutas de los bots con el propio juego (`navigation/<mapa>.nav`) y los lugares a donde van (`.cmp`). Sin `fast`, la visibilidad tarda de 4 a 20 minutos y el cliente dibuja la mitad: es la que se publica.
- **`sv cover routes`** hace las rutas de bots de cualquier mapa que no las tenga y dice que puntos quedaron aislados. Con el mapa entero unido dice `0 apart`.
- **Pasos que `make.sh` hace al final**: `spots.py` gira a quien aparecia mirando una pared hacia el lado mas abierto (eran 75 de 184 puntos), y `navclean.py` saca de las rutas de los bots los saltos que nadie puede dar.
- **Memoria del cliente**: `hunk.py` calcula la de un mapa. El r1q2 comun se cierra pasando los 16 MB; el nuestro aguanta 32 (`gl_model.c`). Los mapas grandes usan entre 15 y 16.
- **Solo cambio la luz o las texturas**: con `vis=<el .bsp anterior>` se reutiliza la visibilidad y tarda dos minutos.
- **Fotos en el juego de verdad**, en un escritorio oculto: `tools/test/map_shots.py`; con `fps` mide la velocidad.
- **Ver sin abrir el juego**: `render.py` (fotos), `navview.py` (rutas desde arriba), `probe.py` (que es solido a una altura), `climb.py` (camina una linea de puntos), `facestat.py`.
- **Limites**: 49152 lados de brush (`cost` los cuenta antes de compilar), 2 MB de luz, nombres de textura de 31 letras. Con mas de 32767 caras (el pueblo) el cliente original no abre el mapa; el nuestro si, desde el 23-12 (`gl_model.c`), con Q2PRO no se ha probado.
- Un mapa publicado que cambia sale con otro nombre: quien tenga el viejo no podria entrar.

## Medic

Con el vendaje (`bandage`), con herida o sin ella, se da `medic_heal` (50) de vida, hasta su maximo, una vez cada `medic_heal_wait` (20) segundos. Aparte de su pasiva (0,8 por segundo, arriba). Tarda y se corta como cualquier vendaje, y si se corta no se gasta. First aid lo acelera y suma lo suyo. Si no queda con toda la vida, quien lo hirio conserva su parte en la baja. En la pantalla: la cruz del Medic con los segundos que faltan, y la cruz sola cuando esta herido y puede.

## Menus con el mouse

**La hoja del soldado** es la primera pestana ("Soldier"), pedida por el dueno para que sea como la de Vortex: el soldado en 3D con su arma, la barra de experiencia y lo que trae el proximo nivel, vida, stamina, los numeros del arma con sus mejoras, bajas y muertes de esa clase, y lo que tiene puesto en habilidades, arma y talentos. Cada lista lleva a su pestana. Si el juego no se esta guardando (sin clave), lo dice en rojo, con el boton para poner nombre y clave.

- **TAB** la abre y cierra, como en Vortex; el marcador paso a la **Q**. A quien tenia TAB en el marcador se le cambia solo una vez. "Soldier" del menu de ESC la abre cuando se esta jugando; fuera de una partida sigue siendo nombre y clave.
- La primera vez que alguien entra, y al subir de nivel, un aviso dice con que tecla se abre.
- **Barra de experiencia** en pantalla, bajo el nivel, con los numeros. Lo recien ganado queda de otro color un momento. Viaja en los stats 59 y 60, que solo recibe nuestro cliente.

**Lo que se ve en pantalla** (24-12, pedido por el dueno: la fila original de D-Day es fea). Lo dibuja nuestro cliente:

- Izquierda: barra **roja** de vida con el numero y el maximo, y debajo la de stamina, **verde**, que pasa a **naranja** cuando ya no se puede saltar. Lo que quita un golpe queda claro un momento en la barra y despues baja. Con un cuarto de vida o menos, o sangrando, la barra late.
- Sobre las barras, solo cuando hace falta y con la tecla que cada uno tiene: `BLEEDING`, `WOUNDED` (pierna o pecho: mas lento o sin Recovery), `BANDAGING...`, y al Medic `HEAL YOURSELF` o los segundos que le faltan.
- Derecha: el arma, las balas grandes con las del cargador lleno, y los cargadores. El ultimo cuarto del cargador va en rojo y en cero late.
- Codigo: `engine/client/cl_hud.c`, `Hud_Stats` en `src/p_hud.c`. Los datos van en los stats 42, 50, 51, 56 y 57 (`STAT_HUD_*`). En el statusbar, lo que esta entre `dhud` y `dend` es la fila de siempre: la ven los otros clientes, y el nuestro la salta.
- Arriba a la derecha, un recuadro con el mismo estilo (pedido por el dueno): en Free For All el primero y tu; por equipos el reloj, las dos banderas con sus bajas (la tuya siempre a la izquierda) y tus bajas. Debajo nivel, experiencia y creditos. En el ultimo minuto del Free For All, `TIME LEFT`.
- Con el mismo estilo: la cuenta para entrar, el arma recien tomada, el nombre de quien esta en la mira y los avisos para todos ("Caro NEEDS 5 MORE FRAGS TO WIN"), que ahora van mas arriba para no chocar con los mensajes del medio.
- En el statusbar es la palabra `dscore` (0 Free For All, 1 por equipos), tambien hasta `dend`. Gun Game y los modos originales de D-Day siguen con su columna de siempre.
- Siguen con la letra de consola: el chat, los mensajes del medio y el marcador (Q).

**Que te mato** (24-12, pedido por el dueno, como el Combat Log de Vortex). Al morir se abre solo, en lugar del marcador:

- Un cuerpo con cada parte donde te pegaron y cuanto; la del ultimo golpe late en rojo.
- Quien te mato, con su soldado y su arma en 3D, clase y nivel, a cuantos metros, cuanta vida le quedo y cuanto le quitaste tu.
- Los ultimos 6 golpes de los 20 segundos anteriores: cuando, quien, con que, donde y cuanto. Los seguidos del mismo, con lo mismo y en el mismo lugar van en una linea ("MP40 x3").
- **No hace esperar**: a los 3 segundos entra solo y se cierra. Con "Keep it open", o al pasar a otra pestana, se queda y espera. Despues se puede leer en la pestana `Death` (TAB).
- Los clicks de los primeros 0,8 s no lo cierran: quien muere suele estar disparando.
- Los otros clientes reciben un texto con lo mismo en el panel del marcador. Un suicidio o un cambio de equipo muestran el marcador, como siempre.
- `src/p_death.c`; cvar `death_report` 1 (0: el marcador, 2: el texto para todos).

`src/p_panel.c`, solo para quien entra con nuestro cliente (`dday_client`); los demas siguen con los de texto. Lo que viaja esta en `docs/PANELES.md`, y un ejemplo de cada pestana en `docs/paneles-ejemplo/` (los `peor-*` son los mas grandes posibles).

- **Un panel con pestanas**: Class, Skills, Weapon, Talents, Team (solo con equipos), Vote (si se puede votar) y Help. `skills`, `talents`, `class` y `team` lo abren en la suya, y la misma tecla lo cierra; `menu`, donde quedo.
- **El que entra**: un click en una clase y juega. Al dejar el mouse encima (o con la rueda) se ve su arma, sus numeros y sus talentos, sin elegirla. Ya jugando, el click la pide para la proxima vida.
- **Los numeros del arma** salen de la tabla de `p_guns.c`, asi que cambian solos con sus perillas.
- **Skills y Weapon van separadas**: juntas no caben en los 1280 bytes.
- **Skills**: la lista a la izquierda y, a la derecha, la ficha de la que esta bajo el mouse: que hace, su tecla, lo que da ahora y lo que daria con un punto mas. Asi caben 13 habilidades (antes, con 8 ya estaba lleno). La hoja del soldado muestra 10: primero las que tienen puntos.
- Con el panel abierto al morir, sigue abierto; se vuelve a aparecer al cerrarlo.
- Se arma de nuevo hasta 5 veces por segundo y solo viaja si cambio.
- **Vote**: `vote`, o la tecla `,`, lo abre y lo cierra. Salen los mapas de `sv_maplist`, en su orden (hasta 20), y al lado de los nuestros, que son (`Vote_About`). Sin lista, los preparados para el modo. La rotacion usa la misma lista: antes, en FFA iba solo entre los mapas con `_ffa.ent`. `vote map` ya no saca del modo (salvo que `vote_modes` diga normal). `constant_play 1`: al terminar pasa al siguiente en 8 segundos aunque nadie apriete nada. Prueba: `test_vote.py`.
- **Bots**: abajo en la misma pestana (sin bots, 2, 4... 10) o `vote bots <n>`. Se vota como un mapa; solo, cambia de inmediato, sin cambiar de mapa. El servidor de internet parte sin bots (`bots 0`, lo pidio el dueno el 25-12) y vuelve a eso 30 segundos despues de que se va toda la gente. A quien entra y no hay nadie se le avisa. El administrador: `bots`, `alliedlevel` y `axislevel` (la suma es el total). El modo que se esta jugando siempre se puede votar, aunque no este en `vote_modes`: antes, votar un mapa desde el FFA sacaba del FFA.
- Usar el panel cuenta como estar jugando para `afk_time`.
- **Pruebas**: `tools/test/test_panels.py`; `sv panel <id>` dice que tiene abierto un jugador y cuantos bytes son. El mas grande es Class, con 1174 de 1280.
- El boton **Name and password** de Help abre la pagina Soldier del menu del cliente, y a quien usa nuestro cliente los avisos de la clave lo mandan ahi y no a la consola.

## Handling: el manejo del arma

Quinta mejora de arma, aprobada por el dueno el 24-12 (pregunto si habia puntos para apuntar mas rapido). `up_handling` 0,05 por punto, hasta 10. Partio en 0,03 y el dueno pidio mas: "en lvl 20 casi no se nota".

| | Sin puntos | Con 10 |
|---|---|---|
| Retroceso | 100% | 50% |
| Velocidad al caminar apuntando (de pie o agachado) | 57% | 86% |
| Tiempo en apuntar | 0,3 s; la pistola 0,5 | 0,2 y 0,3 |

- Apuntar mas rapido solo no se notaria: el juego avanza de a una decima de segundo. Por eso va junto con lo demas.
- Vale para el retroceso de la tabla de `p_guns.c` y para el que cada arma de D-Day trae en su codigo (`Gun_Steady` en `g_weapon.c`): las ametralladoras pesadas, la Sten, la Bren...
- Sniper y lanzacohetes no apuntan mas rapido: en ellos ese movimiento es parte del cerrojo o de la recarga, y seria cadencia gratis. Para el Sniper esta Marksman.
- El lanzallamas no apunta ni tiene retroceso: el juego no deja poner puntos ahi y lo dice.
- Prueba: `tools/test/test_handling.py`.

## Bandera de racha

Pedida por el dueno el 24-12: quien lleva mas de 5 bajas sin morir se reconoce por una bandera en la espalda (en Vortex es un aura verde; aca, sin aura). `src/p_spree.c`.

- Aparece con la sexta baja (`spree_kills` 6; 0 = sin banderas) y se va al morir, pasar a observador o cambiar de mapa. Los bots cuentan y tambien la llevan. En el calentamiento de TDM no se cuenta nada.
- Es la de su pais: por equipos dice ademas de que lado es. La alemana es negra, blanca y roja con la cruz del ejercito, sin esvastica.
- Quien la lleva no la ve (es primera persona): se lo dice un mensaje. A todos les sale una linea cuando alguien la gana y cuando alguien se la baja.
- El modelo (`tools/gen_spreeflag.py`) tiene los 302 cuadros de los soldados y va en `modelindex3`: se mueve con la espalda, tambien agachado y arrastrandose, y funciona en cualquier cliente que tenga los modelos.
- No choca ni para balas. Puede asomar por encima de un muro bajo: es el precio de la racha.
- No usa el sistema de rachas de D-Day Chile (`exbattleinfo`), que sigue apagado: solo anuncia, con sonidos.
- Prueba: `tools/test/test_spree.py`; `sv spree <id> [bajas]` muestra o cambia la cuenta.

## Clases: vida y pasiva propia

Decidido por el dueno el 24-12: las habilidades que se usan (minas, humo, TNT...) son de todas las clases; lo que las distingue, ademas del arma y la velocidad, es la vida con que parten y una pasiva que se tiene desde el nivel 0, sin puntos. Los numeros son los suyos (el mismo dia probo antes con 5% para casi todas). Los bots tambien las tienen.

| Clase | Vida al nivel 0 -> 20 | Pasiva | Velocidad |
|---|---|---|---|
| Infantry | 100 -> 140 | recarga 12% mas rapido | 204 |
| Officer | 100 -> 140 | 15% menos dispersion sin apuntar | 182 |
| Light Gunner | 110 -> 150 | a quien le pega corre 45% mas lento por 2 segundos (`class_slow_time`) | 172 |
| Heavy Gunner | 120 -> 160 | 12% menos dano de balas | 162 |
| Sniper | 80 -> 120 | pasos 65% mas silenciosos | 224 |
| Airborne | 90 -> 130 | el 33% de sus balas deja sangrando | 192 |
| Engineer | 110 -> 150 | 47% menos espera entre trampas | 172 |
| Medic | 100 -> 140 | 0,8 de vida por segundo, tambien peleando (no si sangra o se quema) | 224 |
| Flamethrower | 120 -> 160 | su fuego llega 50% mas lejos (medido: 350 -> 510) | 172 |

- **Perillas**: `class_<clase>` con los dos numeros, "vida pasiva": `class_sniper "80 0.65"`. Se cambian con el servidor andando; la vida nueva, al aparecer. La tabla es `classes`, en `src/p_talents.c`.
- **Se suma con el talento del mismo efecto**, por ahora, y nada baja de un 30% de lo normal: el Sniper gana casi nada con Ghost (65% + 36%), el Engineer con 5 puntos y Fieldcraft pone una mina cada 5 segundos (30 x 0,6 x 0,3), y el Light Gunner con Suppression frena un 63%. Al rehacer los talentos, el que hace lo mismo que la pasiva de una clase deberia salir de las listas.
- **Donde se ve**: en la ficha de cada clase (con la vida que uno tendria en ella con su nivel), en la hoja del soldado y en un mensaje al entrar con una clase nueva.
- **Lo que cambia en las peleas**: un tiro al pecho del M1, el SVT, la M1919 o la DPM ya no mata a los de 110 y 120 de vida al nivel 0. El rifle del Sniper hace 143 en las piernas: no mata de un tiro ahi a Heavy Gunner y Flamethrower desde el nivel 12, ni a Light Gunner y Engineer desde el 17. Entre las armas de una misma clase la diferencia sigue como antes.
- Prueba: `tools/test/test_classes.py`.

## Talentos

12 en total, decididos por el dueno el 24-12 ("unos 3 talentos generales y unos 9 por clase"; una propuesta de 45 era demasiado): 3 para todos y 1 propio de cada clase. Cada jugador ve 4, con 5 rangos: 20 rangos para los 10 puntos del nivel 20 (1 cada 2 niveles). `src/p_talents.c`. Se ponen y se quitan con `talents` o desde el menu. Los bots no tienen.

| Talento | De quien | Por rango | Con 5 | Perilla |
|---|---|---|---|---|
| Adrenaline | todos | 5 de vida por baja | 25 | `talent_adrenaline` |
| Runner | todos | 2% mas rapido | 10% | `talent_runner` |
| Sapper | todos | 6% menos dano y alcance de explosiones ajenas | 30% | `talent_sapper` |
| Fresh clip | Infantry | 5% mas en la primera bala de un cargador lleno | 25% | `talent_freshclip` |
| Quick magazine | Officer | 10% del cargador por baja | la mitad | `talent_quickmag` |
| Big drum | Light Gunner | 6% mas balas por cargador | 30% | `talent_bigdrum` |
| Bulldozer | Heavy Gunner | alambre, lodo y trampa de oso lo agarran 12% menos | 60% | `talent_bulldozer` |
| Relocate | Sniper | 4% mas rapido por 3 s tras disparar | 20% | `talent_relocate`, `talent_relocate_time` |
| Blood trail | Airborne | 3% mas de bala a quien sangra | 15% | `talent_bloodtrail` |
| Demolition | Engineer | 5% mas radio de sus explosiones | 25% | `talent_demolition` |
| Field surgeon | Medic | su venda da 8 mas | 90 en vez de 50 | `talent_surgeon` |
| Napalm | Flamethrower | quien enciende arde 0,8 s mas | 12 s en vez de 8 | `talent_napalm` |

- Salieron los que hacian lo mismo que la pasiva de una clase (Steady aim, Suppression, Tough, Ghost, Serrated rounds, Fieldcraft, Pressure tank) y Scavenger, Veteran, Marksman, Field medicine y Fireproof. Los puntos que alguien tenia ahi vuelven solos.
- Las pasivas de clase usan los efectos `GAIN_...`; los talentos, `TALENT_...`. En la tabla de cada clase el propio va primero.
- Nadie gana ni pierde nada con sus propios disparos o explosiones.
- **Junto con ellos**, dos ajustes de balance aprobados el 24-12: la pistola del Medic pasa de 21 a 30 de dano base, y el equipo quita como mucho 15% de cada golpe (`gear_most`; antes, hasta la mitad).
- Prueba: `tools/test/test_talents.py` (cada uno medido en el juego).

**Balance** (calculado, no jugado: los dos se ven a la vez, apuntan igual y no se mueven; sin trampas, coberturas, Engineer ni Flamethrower): un nivel 20 le gana a un nivel 0 de su clase entre 73 y 82% de los duelos (Sniper 53%); con el mejor equipo, 76 a 88%. Entre clases al nivel 20: Heavy Gunner 84% (instalado; si tarda 1 s en prepararse, 34% al nivel 0), Light Gunner 60, Sniper 48, Airborne 47, Officer 45, Infantry 40, Medic 28.

**Ideas ofrecidas para despues** (24-12, sin respuesta): rangos militares con un solo King (el primero del ranking), recompensa por bajar la bandera, caja en paracaidas, tienda, ordenes del dia, medallas, temporadas.

## Armas

Las armas de una misma clase no son iguales, pero valen lo mismo. Todos sus numeros estan en una tabla, `src/p_guns.c`, con los de D-Day al lado, y se cambian con el servidor andando: `gun_m98k "90 1.65 1.3 5 8 160 0 3.2"` (dano, cadencia, recarga, balas, cargadores, dispersion apuntando y sin apuntar, y retroceso). `gun_dday 1` las pone todas como en D-Day, para comparar.

**Como se comparan**: el tiempo que tarda en matar alguien que acierta el 30, 50 o 70% de sus balas, con las recargas, a 300 y a 860 unidades, contra 100 y 140 de vida (nivel 0 y 20). "Comparada" es cuanto se aparta cada arma del promedio de su clase: +20% es que tarda 20% mas. "Duelos" es cuantos le gana a la primera de su clase si los dos disparan a la vez con la misma punteria. Lo calcula `python tools/test/gun_balance.py` desde la tabla, sin servidor; acepta numeros nuevos para probarlos.

| Clase | Arma | Naciones | Pecho | Tiros/s | Balas x cargadores | Recarga | Comparada con su clase: D-Day -> ahora | Duelos que gana | Bajas por cargador |
|---|---|---|---|---|---|---|---|---|---|
| Infantry | M1 Garand | usa, usm | 100 | 3,0 -> 2,7 | 8 x 8 | 1,8 s | -30% -> -3% | 50% | 1,8 |
| Infantry | Mauser 98k | grm | 200 -> 180 | 0,76 -> 1,25 | 5 x 8 | 2,4 -> 1,8 s | +17% -> +2% | 51% | 1,8 |
| Infantry | Lee Enfield | gbr | 200 -> 180 | 0,76 -> 1,18 | 10 x 4 -> 10 x 5 | 2,6 s | +14% -> +2% | 52% | 3,5 |
| Infantry | M91/30 | rus | 200 -> 180 | 0,76 -> 1,25 | 5 x 6 -> 5 x 8 | 2,4 -> 1,8 s | +17% -> +2% | 51% | 1,8 |
| Infantry | SVT38 | pol | 100 | 3,0 -> 2,7 | 10 x 8 -> 10 x 7 | 1,8 -> 2,2 s | -32% -> -5% | 50% | 2,2 |
| Infantry | Carcano | ita | 200 -> 180 | 0,76 -> 1,22 | 6 x 8 -> 6 x 7 | 2,4 -> 2,0 s | +15% -> +2% | 51% | 2,1 |
| Infantry | Arisaka | jpn | 200 -> 180 | 0,76 -> 1,25 | 5 x 6 -> 5 x 8 | 2,5 -> 1,8 s | +18% -> +1% | 51% | 1,8 |
| Officer | Thompson | usa, usm | 50 -> 56 | 10,0 -> 9,5 | 30 x 5 | 2,7 s | +5% -> +3% | 50% | 4,5 |
| Officer | MP40 | grm | 50 -> 52 | 10,0 | 32 x 5 | 2,7 -> 2,3 s | +5% -> -1% | 55% | 4,8 |
| Officer | Sten | gbr | 50 -> 56 | 10,0 -> 9,5 | 32 x 5 | 2,7 -> 2,5 s | +5% -> +3% | 50% | 4,8 |
| Officer | PPSh41 | rus | 50 -> 42 | 15,0 -> 14,2 | 71 x 2 | 3,7 s | -25% -> -2% | 51% | 7,8 |
| Officer | Mors | pol | 50 -> 56 | 10,0 -> 9,5 | 25 x 5 | 2,7 -> 1,9 s | +6% -> -2% | 53% | 4,0 |
| Officer | MAB 1938 | ita | 50 -> 52 | 10,0 | 40 x 5 -> 40 x 4 | 2,7 -> 3,0 s | +4% -> -1% | 55% | 6,0 |
| Officer | Type100 | jpn | 50 -> 56 | 10,0 -> 9,5 | 30 x 5 | 3,3 -> 2,8 s | +5% -> -1% | 52% | 4,7 |
| Airborne | MP43 | todas | 70 -> 68 | 10,0 -> 7,5 | 35 x 5 -> 30 x 5 | 2,7 s | - | 50% | 5,7 |
| Light Gunner | BAR | usa, usm | 90 | 10,0 -> 7,5 | 20 x 7 | 2,6 -> 2,2 s | -12% -> +0% | 50% | 4,6 |
| Light Gunner | MP43 | grm | 70 | 10,0 -> 9,5 | 35 x 5 | 2,7 -> 2,5 s | +7% -> +2% | 50% | 6,7 |
| Light Gunner | Bren | gbr | 90 -> 84 | 10,0 -> 7,5 | 30 x 5 | 2,6 s | -18% -> +2% | 46% | 6,5 |
| Light Gunner | PPS43 | rus | 70 -> 66 | 10,0 -> 9,5 | 35 x 4 -> 35 x 5 | 2,7 s | -4% -> -2% | 47% | 6,4 |
| Light Gunner | RKM | pol | 90 -> 84 | 10,0 -> 8,0 | 20 x 5 -> 20 x 7 | 2,6 -> 2,2 s | -17% -> -2% | 54% | 4,3 |
| Light Gunner | Gewehr 43 | ita | 100 -> 144 | 2,9 -> 4,1 | 10 x 5 -> 10 x 9 | 1,8 -> 1,5 s | +103% -> -2% | 58% | 3,6 |
| Light Gunner | Type99 | jpn | 90 -> 84 | 10,0 -> 7,5 | 30 x 5 | 2,9 -> 2,6 s | -18% -> +2% | 46% | 6,5 |
| Heavy Gunner | M1919 | usa, usm | 100 | 10,0 | 100 x 5 -> 100 x 4 | 1,9 s | +7% -> -1% | 50% | 27,2 |
| Heavy Gunner | MG42 | grm, jpn | 100 -> 86 | 10,0 -> 12,0 | 100 x 5 -> 100 x 4 | 1,8 s | +7% -> +5% | 47% | 22,6 |
| Heavy Gunner | Vickers | gbr | 100 -> 68 | 15,0 | 96 x 5 -> 96 x 4 | 3,3 -> 2,8 s | -18% -> +0% | 47% | 19,1 |
| Heavy Gunner | DPM | rus | 100 | 10,0 | 47 x 7 -> 47 x 8 | 1,9 -> 1,3 s | +7% -> -1% | 50% | 12,8 |
| Heavy Gunner | MG34 | pol | 100 -> 68 | 15,0 | 75 x 7 -> 75 x 5 | 1,9 s | -18% -> -1% | 47% | 14,9 |
| Heavy Gunner | Breda M30 | ita | 90 -> 100 | 10,0 | 20 x 5 -> 30 x 7 | 1,9 -> 1,3 s | +23% -> -1% | 50% | 8,2 |
| Sniper | M1903 | usa, usm | 200 -> 250 | 0,29 -> 0,46 | 5 x 5 | 1,8 s | +8% -> +1% | 50% | 2,5 |
| Sniper | Mauser 98ks | grm, ita | 200 -> 250 | 0,28 -> 0,46 | 5 x 5 | 1,8 -> 1,4 s | +11% -> +1% | 47% | 2,5 |
| Sniper | Enfield Sniper | gbr | 200 -> 250 | 0,41 -> 0,47 | 10 x 5 -> 10 x 3 | 2,7 s | -21% -> +0% | 54% | 5,0 |
| Sniper | M91/30 Sniper | rus | 200 -> 250 | 0,34 -> 0,48 | 5 x 3 -> 5 x 5 | 1,7 -> 1,4 s | -7% -> -2% | 54% | 2,5 |
| Sniper | Mauser 98ks (POL) | pol | 200 -> 250 | 0,31 -> 0,46 | 5 x 5 | 1,7 s | +1% -> +0% | 54% | 2,5 |
| Sniper | Arisaka Scoped | jpn | 200 -> 250 | 0,28 -> 0,47 | 5 x 5 | 2,4 -> 2,0 s | +14% -> +0% | 54% | 2,5 |
| Medic | Browning | todas | 34 -> 60 (42 hasta el 24-12) | 5,3 | 10 x 2 -> 13 x 4 | 1,6 s | - | 50% | 1,6 |

Segundos para matar acertando la mitad de las balas, D-Day -> ahora:

| Arma | 100 de vida, 300 u | 140 de vida, 300 u | 100 de vida, 860 u | 140 de vida, 860 u | Sin apuntar, 250 u |
|---|---|---|---|---|---|
| M1 Garand | 0,7 -> 0,8 | 1,2 -> 1,3 | 0,7 -> 1,5 | 1,2 -> 2,2 | 3,2 -> 3,2 |
| Mauser 98k | 1,4 -> 0,8 | 2,2 -> 1,8 | 1,4 -> 1,3 | 2,2 -> 2,4 | 6,0 -> 3,7 |
| Thompson | 0,5 -> 0,5 | 0,7 -> 0,6 | 0,5 -> 0,5 | 0,7 -> 0,7 | 1,3 -> 0,6 |
| MP40 | 0,5 -> 0,5 | 0,7 -> 0,7 | 0,5 -> 0,5 | 0,7 -> 0,7 | 1,3 -> 0,6 |
| MP43 (Airborne) | 0,3 -> 0,5 | 0,5 -> 0,7 | 0,3 -> 0,5 | 0,5 -> 0,7 | 0,9 -> 1,1 |
| BAR | 0,3 -> 0,4 | 0,4 -> 0,5 | 0,3 -> 0,4 | 0,4 -> 0,5 | 1,0 -> 0,7 |
| MP43 (Light Gunner) | 0,3 -> 0,4 | 0,5 -> 0,5 | 0,4 -> 0,4 | 0,5 -> 0,6 | 1,0 -> 0,7 |
| M1919 | 0,2 -> 0,2 | 0,3 -> 0,3 | 0,2 -> 0,2 | 0,3 -> 0,3 | 0,7 -> 0,7 |
| MG42 | 0,2 -> 0,3 | 0,3 -> 0,3 | 0,2 -> 0,3 | 0,3 -> 0,3 | 0,7 -> 0,6 |
| M1903 | 3,3 -> 2,1 | 5,3 -> 2,1 | 3,5 -> 2,1 | 5,3 -> 2,1 | 13,2 -> 6,6 |
| Mauser 98ks | 3,5 -> 2,1 | 5,4 -> 2,1 | 3,6 -> 2,1 | 5,5 -> 2,1 | 14,0 -> 6,5 |
| Browning | 1,7 -> 1,2 | 2,7 -> 1,7 | 1,7 -> 1,2 | 2,7 -> 1,8 | 5,4 -> 3,7 |

- **Que cambio y por que**
  - Infantry: con los numeros de D-Day el M1 mataba en un 40% menos de tiempo que los fusiles de cerrojo. Ahora el cerrojo es mas rapido y pega un poco menos, y el M1 dispara algo mas lento.
  - **Mauser 98k contra el Sniper**: el Mauser ya no es exacto a lo lejos (a 860 unidades se le van dos de cada diez tiros bien apuntados) y al nivel 20 necesita el pecho o la cabeza. El rifle del Sniper mata a cualquiera con un tiro en cualquier parte, no falla por si solo y su ciclo bajo de 3,3 a 2,2 segundos. Con la misma punteria el Mauser sigue disparando casi tres veces mas seguido; la ventaja del Sniper es la mira, que agranda el blanco casi cuatro veces.
  - Officer, Airborne y Light Gunner:

| | Officer | Airborne | Light Gunner |
|---|---|---|---|
| Para que | cerca y corriendo, sin apuntar | de lejos: a 860 unidades no se le va ninguna bala | el que mas dano hace de los tres |
| Tiempo medio en matar | 0,67 s | 0,66 s | 0,57 a 0,61 s |
| Sin apuntar, a 250 unidades | 0,6 s | 1,1 s | 0,7 s |
| Corre | 182 | 192 | 172 |
| Retroceso (grados por tiro) | 0,45 a 0,5 | 0,4: el mas estable | 0,75 a 0,9 |

  - Las que tiran dos balas a la vez (PPSh41, Vickers, MG34) pegan menos por bala. El Gewehr 43 italiano, que dispara de a una, pega mas y mas rapido.
- **Airborne** lleva la MP43 en todas las naciones, tambien los bots. Antes tenia el subfusil del Officer; con los Marines, la escopeta, y con Japon, la katana. En las tablas, su columna D-Day es la de la MP43.
- **Las ocho naciones se pueden jugar**: a ninguna le falta el modelo de un arma de sus clases. Se vieron en partidas con bots en `tobrukbh`, `meatgrinderbh` y `poldday2`; Rusia, solo al medir sus armas.
- **Japon** no tenia arma propia para tres clases: su Heavy Gunner lleva la MG42, su Engineer el Panzerschreck (antes un fusil) y su Flamethrower el lanzallamas (antes el molotov).
- **Lanzacohetes**: el directo es siempre 1000. La tabla cambia el dano cerca del impacto: Bazooka 170 y 10% mas rapida, Panzerschreck 190, y los que recargan antes un poco menos (PIAT y RPG-1 165, Panzerfaust 150). Hasta el 20% del radio es completo y de ahi baja a 0 (`rocket_full`, `rocket_radius` 225). Con 100 de vida se muere a menos de unas 120 unidades.
- **Lanzallamas**: igual para todos, con un tanque de repuesto.
- **Medic**: la Browning tiene 13 balas, como la real, y 4 cargadores.
- **Fire rate** acelera tambien el cerrojo y la mira del Sniper, y en los lanzacohetes todo el ciclo. Entre la tabla, las mejoras y Marksman, un arma no pasa del doble de su velocidad en D-Day.
- **Lo que supone el calculo**: que se acierta igual con todas las armas, y que uno corrige la mitad de lo que sube la mira con la BAR y la MP43 del Light Gunner. Quien no la corrige tarda bastante mas con esa MP43.
- **Prueba en el juego**: `tools/test/test_guns.py <puerto> <clase>` mide las armas de las dos naciones de un mapa y las compara con la tabla. `sv gun <id>` dice que lleva un jugador o un bot.

### Retroceso

D-Day Chile (`chile 1`) habia dejado casi todas las armas sin el retroceso del D-Day original: nada en el rifle del Sniper y la pistola, un cuadro en los fusiles, medio grado cada tres cuadros en los subfusiles. El dueno lo noto jugando (23-12).

- Cada tiro sube la vista los grados de la tabla (octavo numero) y un poco hacia un lado, y vuelve sola: en una decima de segundo queda el 72% (`recoil_back`). Una rafaga sube hasta 2,6 veces ese numero y ahi se queda.
- **La bala va donde esta la mira.** Quien baja el mouse mantiene el blanco: medido a 860 unidades con la MP40 o la Thompson, el doble de dano que quien no lo corrige. A 300 casi no cambia nada.
- Sin apuntar, 25% mas. Agachado, 20% menos; en el suelo, 40% menos.
- `recoil` lo multiplica todo; 0 vuelve a lo de antes. Los bots no lo tienen, porque no lo corregirian.
- Con 0 en la tabla queda el retroceso del codigo de esa arma: las ametralladoras pesadas, que ya saltaban, el lanzallamas, que no tiene, y algunas de otras naciones (Sten, PPSh41, Bren...), que ya tenian uno fuerte.
- La comparacion entre armas supone que uno corrige la mitad de lo que sube. Con eso, entre Estados Unidos y Alemania la diferencia mas grande es la del Officer: la Thompson tarda un 6% mas que la MP40.
- Las columnas "Comparada" y "Segundos para matar" de arriba son de antes del retroceso.
- Prueba: `tools/test/test_recoil.py <puerto> [kick] [aim]`.

## Base de datos

El progreso se guarda en PostgreSQL (`src/p_store.c`, tablas en `sql/schema.sql`): soldados, progreso por clase (nivel, XP, bajas, muertes) una fila por cada mejora comprada, con su nombre, asi que agregar o quitar habilidades no rompe lo guardado, y una por cada pieza de equipo (`soldier_gear`, version 3 de las tablas). Para el ranking estan las vistas `ranking` y `ranking_classes`.

- **Instalar**: `powershell -ExecutionPolicy Bypass -File scripts\setup-db.ps1`. Crea el contenedor `dday-pg` (solo en este PC, puerto 5435) y se puede repetir: no borra nada. La clave queda en `secrets/db_password`, fuera de git.
- **Servidor**: `+set db_host <maquina> +set db_port 5435` y el archivo `db_password` al lado del ejecutable (o la variable `DDAY_DB_PASSWORD`, o `DDAY_DB_PASSWORD_FILE` con la ruta). Sin `db_host` guarda en archivos de texto y sin claves: solo para pruebas. Para probar con la base: `DDAY_DB=1 tools/test/server.sh ...`; las pruebas estan en `tools/test/test_store.py` y usan una base aparte, `dday_zt`: la de los jugadores no se toca.
- **Claves**: el primero que usa un nombre con clave se lo queda. El jugador escribe `set soldier_pw "clave" u`, luego `reconnect`, y deja esa linea en su `autoexec.cfg`. Sin clave, o con una mala, juega como invitado: no se guarda nada y el juego se lo dice. La base solo tiene el hash. Quake manda la clave sin cifrar a cualquier servidor donde entre: que no sea una importante.
- **Limites por direccion**: cinco claves malas para un nombre (o veinte en total) y durante un minuto no se miran las que siguen desde esa direccion; al dueno no lo afecta si entra desde otra. Y `new_soldiers` (5) nombres nuevos por hora, para que nadie se quede con todos; 0 = sin limite. Si un dia muchos entran por la misma direccion (un cibercafe, un cliente web), hay que subirlo.
- **Cambiar una clave** (no hay comando en el juego): `docker exec dday-pg psql -U postgres -d dday -c "UPDATE soldiers SET password_hash = crypt('nueva', gen_salt('bf', 8)) WHERE key = 'nombre en minusculas'"`.
- **No frena el juego**: guardar es copiar los datos (menos de 0,1 ms) y un hilo aparte los escribe. Se guarda al morir, al subir de nivel, al comprar, al salir, al terminar el mapa, al cerrar el servidor y cada `save_interval` segundos (60) si algo cambio, un jugador por cuadro. Asi, si el servidor se cae, se pierde un minuto como maximo. Cargar a uno que entra toma unos 20 ms.
- **Si se le cae el juego a un jugador** y vuelve antes de que el servidor note que se fue, con su clave sigue donde estaba: la conexion vieja se cierra (con sus trampas) y pasa todo, tambien lo que no se habia guardado. Lo mismo si entra desde otro PC. El marcador de la partida empieza de cero.
- **Si la base se cae**: los que juegan siguen y su progreso espera en memoria hasta que vuelva. Los que entran juegan como invitados. Al cerrarse el servidor, lo primero que hace es dejar lo que falta en `db_spool/` (al lado del ejecutable, un archivo por jugador, sin claves), asi que no importa si lo matan apurado. Lo que no llego a la base entra al partir de nuevo, antes de que nadie cargue. Solo se pierde si el servidor se cae (no si se cierra) mientras la base tampoco esta.
- **Nunca se pisa algo mas nuevo**: cada guardado dice de que visita es y que numero (`session` y `revision`), y la base solo acepta el que sigue al que tiene. Un archivo viejo de `db_spool` queda como `.old`. Con dos servidores en la misma base, el mismo jugador en ambos conserva solo lo del primero que guarda; el otro avisa en su consola.
- **Respaldo**: `powershell -ExecutionPolicy Bypass -File scripts\backup-db.ps1 -Folder <carpeta> -Keep 14` deja un archivo con fecha y borra los mas viejos. No esta programado: hay que correrlo o ponerlo en el Programador de tareas. Como restaurar uno esta al comienzo del script.
- r1q2 rechaza al que trae letras raras (n con tilde, colores) en el nombre o la clave, y escribe toda su configuracion en el registro, clave incluida. Con `sv_strict_userinfo_check 0` los deja entrar y no la escribe.

## Cliente

- **Jugar**: `powershell -ExecutionPolicy Bypass -File D:\2022\dday-poc\play.ps1`. Levanta un servidor local con 6 bots, abre el cliente y al cerrarlo apaga el servidor. `-Tdm` equipos, `-Bots N`, `-Map dday1`, `-Lan` para que entren otros PC de la red, `-Server ip:puerto` para entrar a otro, `-NoDatabase` guarda en archivos.
- **Publicar una version** (compila el juego y el cliente y los deja donde los toma `play.ps1`): `powershell -ExecutionPolicy Bypass -File D:\2022\dday-poc\tools\client\publish.ps1`.
- **Codigo del cliente**: `engine/`, copia de nuestro r1q2 hecha el 23-12. Nombre del mod, version y servidor por defecto: `qcommon/product.h`. `r1q2.exe` y `ref_gl.dll` van siempre juntos.
- **Carpeta lista para jugar**: `D:\2022\dday-client`, hecha por `tools/client/make_client.py` con enlaces a los archivos originales: no escribir dentro de ellos, reemplazarlos. Lo del mod va en `zz_mod.pak`, que se carga ultimo.
- **Lo que se deja fuera de D-Day Chile**: 10 mapas danados o fuera de los limites del motor (Carentan, Austria, Vierville...), 31 modelos MD3 con nombre `.md2` (queda el MD2 original) y 70 texturas de armas hechas para Q2PRO, que en r1q2 salen quemadas, negras o mal puestas (queda la original). Las de mas de 1024 pixeles se achican.
- Camara en tercera persona bloqueada (deja ver por encima de los muros). Sin opcion de mira: D-Day la apaga cada vez que uno aparece.
- `tools/test/client.ps1` abre el r1q2 de antes, con los menus de texto, para revisar que sigan andando.
- `MAX_STATS` es 64, como en nuestro motor. Con 32, el servidor escribia el ping encima de los datos del jugador y el cliente mostraba numeros basura.
- El motor bota al jugador si un mensaje pasa de 1390 bytes: el killfeed con 4 lineas lo pasaba (`KF_BAR_MAX`).

## Publicar en internet (quake2.cl)

Pedido por el dueno el 24-12: el launcher, una seccion en la web como la de Vortex, y la API conectada a la base del servidor. En la web, la API y el launcher el mod se llama `dday-pvp` (el nombre visible puede cambiar). Todo esta en este repo (el dueno lo pidio el 25-12: nada del mod en el de Vortex): la web en `web/`, la API en `api/`, los scripts en `deploy/`. De Vortex solo se usa el launcher, que es uno para todos los juegos de quake2.cl, y su portada tiene el enlace. Se corren solo con el OK del dueno.

| Paso | Script | Que hace |
|---|---|---|
| 1 | `deploy\setup-dday-db.ps1` | base `dday` en el PostgreSQL de la VM, rol del juego, rol `dday_web` (solo lee las vistas del ranking), respaldo diario |
| 2 | `deploy\deploy-server.ps1` | servidor en `/home/l/ddayserver`, puerto UDP 27950, screen `dday`, programa `ddayded` (los scripts de Vortex matan todo lo que se llame r1q2ded) |
| 3 | `deploy\create-dday-secret.ps1` | lo corre el dueno: la clave de `dday_web` a Secret Manager |
| 4 | `deploy\deploy-client.ps1` | sube el cliente (`gs://quake2cl-downloads/dday/`) y al final `launcher.json`, que lo anuncia |
| 5 | `deploy\deploy-api.ps1` | la API, en Cloud Run como `kon-api`. Se ve en `api.quake2.cl/api/v1/dday-pvp/` |
| 6 | `deploy\deploy-web.ps1` | la web, en `/var/www/kings-of-normandy`, y sus rutas de nginx (`deploy/nginx/`) |

- **Version nueva del cliente**: subir `MOD_VERSION` en `product.h`, `publish.ps1`, `python tools/client/release.py <version>` (arma los zip y `launcher.json` en `D:\2022\dday-release`), y el paso 4. La API de Vortex lee ese archivo cada minuto (`GAME_CARDS` en su `launcher.ts`): ella no se toca. Si cambian los modelos o el protocolo, primero el cliente y despues el servidor.
- **El paquete** (`tools/client/pack_release.py`): 424 MB, y 16 la actualizacion. Lleva 15 mapas y solo las texturas, sonidos y modelos que ellos y el juego nombran; lo demas lo baja del servidor.
- **La primera vez** que alguien sin clave entra a un servidor, el cliente le pide nombre y clave antes de entrar (`M_AskSoldier`). Una sola vez.
- **Carpeta larga**: el motor no partia en una de mas de 64 letras; ahora aguanta 190 (`MAX_OSPATH`), y el launcher avisa.
- La base de internet parte vacia: el soldado de las pruebas locales no se pasa.

## Decidido el 23-12, despues de la primera version

- **Dano de las armas**: se queda como en D-Day.
- **Vida**: +2 por nivel (`level_health 2`), 140 al nivel 20 (desde el 24-12 se parte con la de la clase, de 80 a 120).
- **Naciones**: las armas de la misma clase no son iguales, pero valen lo mismo: la que pega menos lo compensa con recarga, cadencia o cargador.
- **Airborne** usa la MP43, en las dos naciones.
- **Quinto talento** en cada clase.
- **Puntos**: se ponen y se quitan cuando uno quiera, para probar otra cosa sin crear otro personaje. Quitar los de habilidad y de arma se paga con creditos: para eso son.
- **Mina y erizo** quedan como estan.
- **Medic** se puede curar a si mismo; a los demas no.
- **Cliente propio** con menus que se usan con el mouse (`docs/PANELES.md`).

## Por decidir

- Nivel maximo (hoy 20) y ritmo: el nivel 1 cuesta 1000 XP y cada uno 1000 mas; una baja de tu nivel da 100 y la de un bot 40.

## Reglas contra abusos

- Matar seguido a la misma persona paga cada vez menos: 100%, 100%, 75%, 50% y despues lo mismo que un bot. Vuelve a valer completo tras `xp_repeat_time` (180) segundos sin matarla.
- Quien se va (observador o desconexion) herido hace menos de 15 segundos cuenta como baja para quien lo hirio, con su XP y su bolso.
- Al cambiar de clase o pasar a observador se quitan las trampas propias y se cierra el menu.
- Una herida curada del todo ya no da puntos a quien la hizo.
- Nadie pierde su arma por un tiro en el pecho ni por el fuego: cada clase tiene una sola.
- El fuego dura `burn_time` (8) segundos; en D-Day son 30. Desde el 23-12 de verdad se apaga: antes cada quemadura del propio fuego lo empezaba de nuevo y los que ardian juntos se volvian a encender entre ellos, asi que solo terminaba con la muerte. Al que contagia otro le dura lo que le queda al primero. El suelo en llamas si lo reinicia. Prueba: `burnout` en `test_tdm.py`.

## Cambios sobre la base

- `Com_sprintf` no cerraba un texto que llenaba justo su espacio: lo que seguia en la memoria se pegaba al final.
- El sangrado del alambre es siempre del que puso la trampa: antes, si otro disparaba al herido, se llevaba la baja. Si el dueno se va, cuenta para el ultimo que lo hirio.
- `sv killplayer` sobre un observador botaba el servidor.
- Bolso de dinero (`src/p_moneybag.c`, modelo propio hecho con `tools/gen_moneybag.py`). Lo puede tomar cualquiera menos el muerto (con equipos, solo el rival); un suicidio no suelta bolso; hay uno por jugador en el suelo. Perillas: `bag_credits` 10 (0 = sin bolsos), `bag_credits_bot` 5, `bag_time` 30 segundos. Los creditos se ven en el marcador, bajo las bajas propias.
- `ffa_classes 1` (por defecto): en FFA cada jugador elige su clase y recibe solo el arma de esa clase. El FFA original les da a todos la misma arma.
- El Medic pelea con su pistola, porque su "arma" principal es la morfina.
- La faccion solo pone el uniforme y las armas; se reparte sola.
- Si falta la carpeta `dday/stats`, el servidor ya no se cae cuando un jugador se desconecta: solo avisa en la consola.
- `MAX_MOS_NAME_CHAR` de 15 a 32: "Browning Hi-Power" escribia fuera de su bloque de memoria.
- Un nombre o un mensaje con `%s%n` botaba el servidor: `safe_cprintf`, `safe_bprintf` y `safe_centerprintf` (`src/ai/bot_common.c`) y los avisos al centro (`src/g_utils.c`) leian el texto dos veces como formato.
- Bots: un nodo de navegacion aceptaba 17 enlaces donde caben 16 y el ultimo escribia sobre los primeros y sobre el nodo siguiente (`src/ai/ai_links.c`). Los archivos de `dday2` e `inland1` venian grabados asi: al cargarlos se corta en 16.
- La pantalla del Medic mandaba un mensaje fiable en cada cuadro, vacio incluso (10 por segundo): ahora solo si cambia. Ademas, sin equipos mostraba a los enemigos heridos de su misma faccion y donde estaban.
- Al bajar la velocidad maxima (una herida), el servidor dejaba al jugador caminando hasta que su cliente se enteraba. Ahora lo deja en su nuevo limite.
- Las listas de cuadros de disparo de casi todas las armas no terminaban en 0 y `Weapon_Generic` seguia leyendo memoria ajena.
- El tanque del lanzallamas no tiene modelo: al soltarlo (`drop ammo` o morir con uno de repuesto) se caia el servidor. Ya no se puede soltar.
