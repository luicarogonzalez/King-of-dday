// The routes, under /api/v1/dday-pvp: "dday-pvp" is the id of the mod for the web, the API and the launcher
import { zValidator } from "@hono/zod-validator";
import { Hono } from "hono";
import { compress } from "hono/compress";
import { cors } from "hono/cors";
import { secureHeaders } from "hono/secure-headers";
import { z } from "zod";
import { gameServer } from "./gameserver";
import { CLASSES, SORTS, openRanking } from "./ranking";

export interface Config {
  databaseUrl: string;
  serverHost: string;
  serverPort: number;
}

const page = {
  page: z.coerce.number().int().min(1).max(10000).default(1),
  limit: z.coerce.number().int().min(1).max(100).default(25),
  search: z.string().trim().max(32).optional(),
};

const paged = <T>(data: T[], total: number, page: number, pageSize: number) => ({
  data,
  pagination: {
    page,
    pageSize,
    total,
    totalPages: Math.ceil(total / pageSize),
    hasNext: page * pageSize < total,
    hasPrev: page > 1,
  },
});

export function createApp(config: Config) {
  const ranking = config.databaseUrl ? openRanking(config.databaseUrl) : null;

  const soldiers = new Hono();
  soldiers.use("*", async (c, next) => {
    if (!ranking) return c.json({ error: "The database is not configured" }, 503);
    await next();
    if (c.res.ok) c.header("Cache-Control", "public, max-age=30");
  });

  soldiers.get(
    "/rankings/leaderboard",
    zValidator("query", z.object({ ...page, sort: z.enum(SORTS).default("place") })),
    async (c) => {
      const q = c.req.valid("query");
      const { total, data } = await ranking!.leaderboard(q.search, q.sort, q.limit, (q.page - 1) * q.limit);
      return c.json(paged(data, total, q.page, q.limit));
    },
  );
  soldiers.get(
    "/rankings/class/:class",
    zValidator("param", z.object({ class: z.enum(CLASSES) })),
    zValidator("query", z.object(page)),
    async (c) => {
      const q = c.req.valid("query");
      const { total, data } = await ranking!.classLadder(c.req.valid("param").class, q.search, q.limit, (q.page - 1) * q.limit);
      return c.json(paged(data, total, q.page, q.limit));
    },
  );
  soldiers.get("/rankings/champions", async (c) => c.json({ data: await ranking!.champions() }));
  soldiers.get("/rankings/stats", async (c) => c.json({ data: await ranking!.stats() }));
  soldiers.get("/players/:name", async (c) => {
    const player = await ranking!.player(c.req.param("name").slice(0, 32));
    return player ? c.json({ data: player }) : c.json({ error: "Soldier not found" }, 404);
  });

  const app = new Hono();
  app.use("*", cors({ origin: "*", allowMethods: ["GET"], maxAge: 86400 }), secureHeaders({ crossOriginResourcePolicy: "cross-origin" }), compress());
  app.get("/health", (c) => c.json({ status: "ok" }));
  app.get("/api/v1/dday-pvp/server", async (c) => {
    c.header("Cache-Control", "public, max-age=10");
    return c.json({ data: await gameServer(config.serverHost, config.serverPort) });
  });
  app.route("/api/v1/dday-pvp", soldiers);
  app.notFound((c) => c.json({ error: "Not found" }, 404));
  app.onError((error, c) => {
    console.error(`${c.req.method} ${c.req.path}:`, error.message);
    return c.json({ error: "Internal error" }, 500);
  });
  return { app, close: async () => ranking?.close() };
}
