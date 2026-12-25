# Kings of Normandy

Mod de Quake 2, solo PvP, con las armas y los modelos de D-Day: Normandy. Nueve clases, niveles lentos, habilidades, talentos y equipo. Modos: todos contra todos y team deathmatch. Sin fines comerciales.

| Carpeta | Qué hay |
|---|---|
| `src/` | el juego (`gamex86_64.so`), en C |
| `engine/` | el cliente (`r1q2.exe` y `ref_gl.dll`), derivado de r1q2 |
| `maps/`, `navigation/`, `ents/` | los mapas propios y las rutas de los bots |
| `models/`, `pics/`, `sound/` | lo que agrega el mod |
| `tools/maps/` | los scripts que hacen los mapas |
| `tools/client/` | compilar y empaquetar el cliente |
| `tools/test/` | pruebas |
| `sql/` | la base de datos de los soldados |
| `deploy/` | el servidor de internet |
| `play.ps1` | jugar en este PC, con bots |

Los modelos, texturas y sonidos de D-Day: Normandy no están aquí: salen de su instalador.

- Qué es el mod y qué se decidió: `DISENO.md`. Reglas para trabajar en él: `TRABAJO.md`.
- La web, la API y el launcher son los de quake2.cl y viven en el repositorio de Vortex.

## De dónde viene

- Juego: [D-Day: Normandy, versión Chile](https://github.com/ddaychile/release-dll), de Pablo Carmona A., Hans y otros, sobre el original de Vipersoft. Su README: `docs/README-dday-chile.md`. Licencias: `LICENSE.TXT` y `GNU.TXT`.
- Cliente: r1q2, de R1CH, sobre el código de Quake 2 de id Software (GPL). Ver `engine/r1q2.md`.
