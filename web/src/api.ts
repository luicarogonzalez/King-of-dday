import { LAUNCHER, LAUNCHER_API, LAUNCHER_BUCKET } from "./config";

// What api/ of this repository answers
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

export interface Player extends Soldier {
  classes: ClassEntry[];
}

export interface ServerStatus {
  online: boolean;
  name: string;
  map: string;
  maxclients: number;
  players: { name: string; score: number; ping: number }[];
}

interface Page<T> {
  data: T[];
  pagination: { page: number; pageSize: number; total: number; totalPages: number };
}

export type Sort = "place" | "kills" | "kd" | "seconds_played";

export class ApiError extends Error {
  constructor(public status: number) {
    super(`HTTP ${status}`);
  }
}

const BASE = import.meta.env.VITE_API_URL || "/api/v1/dday-pvp";

async function get<T>(path: string, params: Record<string, string | number | undefined> = {}): Promise<T> {
  const query = new URLSearchParams();
  for (const [k, v] of Object.entries(params)) if (v !== undefined && v !== "") query.set(k, String(v));
  const res = await fetch(`${BASE}${path}${query.size ? `?${query}` : ""}`);
  if (!res.ok) throw new ApiError(res.status);
  return res.json();
}

type PageParams = { page?: number; limit?: number; search?: string };

export const api = {
  leaderboard: (p: PageParams & { sort?: Sort }) => get<Page<Soldier>>("/rankings/leaderboard", p),
  classLadder: (cls: string, p: PageParams) => get<Page<ClassEntry>>(`/rankings/class/${cls}`, p),
  champions: () => get<{ data: ClassEntry[] }>("/rankings/champions"),
  player: (name: string) => get<{ data: Player }>(`/players/${encodeURIComponent(name)}`),
  server: () => get<{ data: ServerStatus }>("/server"),

  /** the last launcher; without an answer, the one this page knows */
  async launcher(): Promise<typeof LAUNCHER> {
    try {
      const { data } = await (await fetch(LAUNCHER_API)).json();
      const { launcherVersion: version, launcherUrl: url } = data;
      if (typeof version === "string" && typeof url === "string" && url.startsWith(LAUNCHER_BUCKET)) return { version, url };
    } catch {
      // the known one
    }
    return LAUNCHER;
  },
};
