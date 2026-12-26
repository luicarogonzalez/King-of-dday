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
| `web/` | la página, https://quake2.cl/kings-of-normandy/ (React) |
| `api/` | lo que la página pregunta: ranking, soldados y servidor (Node) |
| `deploy/` | publicar: servidor, base, cliente, web y API |
| `play.ps1` | jugar en este PC, con bots |

Los modelos, texturas y sonidos de D-Day: Normandy no están aquí: salen de su instalador.

- Qué es el mod y qué se decidió: `DISENO.md`. Reglas para trabajar en él: `TRABAJO.md`.
- El launcher es el de quake2.cl, para todos sus juegos, y está en el repositorio de Vortex. Lo que muestra y descarga de este sale de `tools/client/launcher.json`.
- La web en este PC: `npm install` y `npm run dev` en `api/` (puerto 8788, con `DDAY_PVP_DATABASE_URL`) y en `web/` (http://localhost:5174/kings-of-normandy/).
- `deploy/` necesita `deploy/target.ps1`, que no está en git: copiar `target.example.ps1`.

## De dónde viene

- Juego: [D-Day: Normandy, versión Chile](https://github.com/ddaychile/release-dll), de Pablo Carmona A., Hans y otros, sobre el original de Vipersoft. Su README: `docs/README-dday-chile.md`. Licencias: `LICENSE.TXT` y `GNU.TXT`.
- Cliente: r1q2, de R1CH, sobre el código de Quake 2 de id Software (GPL). Ver `engine/r1q2.md`.
