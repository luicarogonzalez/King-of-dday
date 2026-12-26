// The queries of the ranking. The role of the API can only read the two views "ranking" and "ranking_classes"
// (sql/schema.sql): neither keys nor passwords are in them.
// rank(), sum() and round() reach Node as strings: every number is cast here.
import postgres from "postgres";

export const CLASSES = [
  "infantry", "officer", "light_gunner", "heavy_gunner", "sniper", "airborne", "engineer", "medic", "flamethrower",
] as const;

export const SORTS = ["place", "kills", "kd", "seconds_played"] as const;
export type Sort = (typeof SORTS)[number];

export interface Soldier {
  place: number;
  name: string;
  /** of the nine classes together */
  levels: number;
  best_class: string;
  best_level: number;
  kills: number;
  deaths: number;
  kd: number;
  seconds_played: number;
  last_seen: string;
}

export interface ClassEntry {
  place: number;
  class: string;
  name: string;
  level: number;
  xp: number;
  kills: number;
  deaths: number;
  kd: number;
  last_seen: string;
}

export interface Stats {
  soldiers: number;
  kills: number;
  seconds_played: number;
  best_level: number;
}

/** text for ILIKE: what the visitor types is never a pattern */
const like = (text: string) => `%${text.replace(/[\\%_]/g, "\\$&")}%`;

export function openRanking(url: string) {
  // the role dday_web has 25 connections, and Cloud Run may have three of these processes
  const sql = postgres(url, { max: 5, idle_timeout: 20, connect_timeout: 10, max_lifetime: 300 });

  const soldier = () => sql`
    place::int, name, levels::int, best_class, best_level::int, kills::int, deaths::int, kd::float8,
    seconds_played::float8, last_seen`;
  const entry = () => sql`place::int, class, name, level::int, xp::int, kills::int, deaths::int, kd::float8, last_seen`;
  // who came in once and left does not take a place on the page
  const played = () => sql`(levels > 0 OR kills > 0)`;
  const playedClass = () => sql`(level > 0 OR kills > 0)`;

  return {
    async leaderboard(search: string | undefined, sort: Sort, limit: number, offset: number) {
      const where = search ? sql`${played()} AND name ILIKE ${like(search)}` : played();
      const order =
        sort === "kills" ? sql`kills DESC, place`
        : sort === "kd" ? sql`kd DESC, place`
        : sort === "seconds_played" ? sql`seconds_played DESC, place`
        : sql`place`;
      const [[{ total }], data] = await Promise.all([
        sql<{ total: number }[]>`SELECT count(*)::int AS total FROM ranking WHERE ${where}`,
        sql<Soldier[]>`SELECT ${soldier()} FROM ranking WHERE ${where} ORDER BY ${order}, name LIMIT ${limit} OFFSET ${offset}`,
      ]);
      return { total, data };
    },

    async classLadder(cls: string, search: string | undefined, limit: number, offset: number) {
      const where = search
        ? sql`class = ${cls} AND ${playedClass()} AND name ILIKE ${like(search)}`
        : sql`class = ${cls} AND ${playedClass()}`;
      const [[{ total }], data] = await Promise.all([
        sql<{ total: number }[]>`SELECT count(*)::int AS total FROM ranking_classes WHERE ${where}`,
        sql<ClassEntry[]>`SELECT ${entry()} FROM ranking_classes WHERE ${where} ORDER BY place, name LIMIT ${limit} OFFSET ${offset}`,
      ]);
      return { total, data };
    },

    /** the best one of each class */
    champions: () =>
      sql<ClassEntry[]>`
        SELECT DISTINCT ON (class) ${entry()} FROM ranking_classes WHERE ${playedClass()} ORDER BY class, place, name`,

    async stats(): Promise<Stats> {
      const [row] = await sql<Stats[]>`
        SELECT count(*)::int AS soldiers, coalesce(sum(kills), 0)::float8 AS kills,
          coalesce(sum(seconds_played), 0)::float8 AS seconds_played, coalesce(max(best_level), 0)::int AS best_level
        FROM ranking WHERE ${played()}`;
      return row;
    },

    async player(name: string) {
      const [row] = await sql<Soldier[]>`SELECT ${soldier()} FROM ranking WHERE lower(name) = lower(${name}) LIMIT 1`;
      if (!row) return null;
      const classes = await sql<ClassEntry[]>`
        SELECT ${entry()} FROM ranking_classes WHERE name = ${row.name} AND ${playedClass()} ORDER BY level DESC, xp DESC`;
      return { ...row, classes };
    },

    close: () => sql.end({ timeout: 5 }),
  };
}
