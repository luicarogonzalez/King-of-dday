# Reglas para trabajar en este mod

Kings of Normandy: mod PvP arcade basado en D-Day Chile. Que es y que se decidio: `DISENO.md`. El codigo nuevo esta en `src/p_soldier.*` (experiencia, niveles, menu, mejoras del arma), `p_store.c` (guardado), `p_traps.c` (trampas y vendajes), `p_talents.c` (talentos, y la vida y la pasiva de cada clase), `p_moneybag.c` y `p_blood.c` (sangre), `p_death.c` (que te mato), `p_spree.c` (bandera de racha), `p_smoke.c` (humo), `p_gear.c` (casco, armadura... y la mochila), `p_tdm.c` (team deathmatch, y las preguntas `Mode_Classes`, `Mode_Teams`...).

- Commits, push y deploys, solo con el OK del dueno. El repo es publico: ni claves, ni datos de jugadores, ni los del servidor (`deploy/target.ps1`). No tocar `D:\2022\Vortex-master`, su servidor (contenedor `vortex-server`, UDP 27910) ni su base (contenedor `vortex-pg`, puerto 5434; el 5432 es de otro proyecto).
- Varios trabajan a la vez en el mismo arbol. Cada uno cambia sus archivos; en los demas, solo el enganche minimo. Volver a leer un archivo justo antes de editarlo. Si no compila por un archivo ajeno, esperar un minuto y repetir.
- El cliente propio se hace en `engine/` (copia de nuestro r1q2, aparte de la de Vortex). Lo que hablan los menus entre el juego y el cliente esta en `docs/PANELES.md`: si hay que cambiarlo, se cambia ahi primero y se avisa al otro lado.
- Codigo y textos del juego en ingles, con el estilo de los archivos `p_*.c` nuevos. Los archivos viejos son latin-1 y algunos CRLF: no convertirlos.
- Los numeros de balance van en cvars.
- Compilar: `tools/build.sh <carpeta>`. Probar: `tools/test/server.sh` y `tools/test/player.py`. El motor no arranca como root.
- El PC se cuelga con muchos servidores: uno por persona, corto, y siempre con cierre automatico. Cada prueba, cerca de un minuto.
- Archivos temporales en el scratchpad, en una carpeta propia y nueva. No usar `rm -rf`.
- Decir la verdad en el informe: que se probo, como, y que no.
