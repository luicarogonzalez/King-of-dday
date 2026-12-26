// Settings, all of them environment variables:
//   DDAY_PVP_DATABASE_URL     postgres://dday_web:...  (without it, the ranking answers 503 and the rest works)
//   GAME_HOST, GAME_PORT      the game server
//   PORT                      8788
import { serve } from "@hono/node-server";
import { createApp } from "./app";

const { app, close } = createApp({
  databaseUrl: process.env.DDAY_PVP_DATABASE_URL ?? "",
  serverHost: process.env.GAME_HOST ?? "34.0.63.141",
  serverPort: Number(process.env.GAME_PORT ?? 27950),
});
const port = Number(process.env.PORT ?? 8788);
const server = serve({ fetch: app.fetch, port }, () => console.log(`Kings of Normandy API: http://localhost:${port}/api/v1/dday-pvp`));

for (const signal of ["SIGINT", "SIGTERM"] as const) {
  process.on(signal, () => {
    server.close();
    close().finally(() => process.exit(0));
  });
}
