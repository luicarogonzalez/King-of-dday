// Asks the game server how it is, with the "status" packet of Quake 2
import dgram from "node:dgram";

export interface ServerStatus {
  online: boolean;
  name: string;
  map: string;
  maxclients: number;
  players: { name: string; score: number; ping: number }[];
}

const OFFLINE: ServerStatus = { online: false, name: "", map: "", maxclients: 0, players: [] };
const TIMEOUT_MS = 2500;
const CACHE_MS = 10_000;

function query(host: string, port: number): Promise<string> {
  return new Promise((resolve, reject) => {
    const socket = dgram.createSocket("udp4");
    const end = (error: Error | null, text = "") => {
      clearTimeout(timer);
      socket.close();
      if (error) reject(error);
      else resolve(text);
    };
    const timer = setTimeout(() => end(new Error("timeout")), TIMEOUT_MS);
    socket.once("error", (error) => end(error));
    // connected, so an answer from another address does not count
    socket.connect(port, host, () => {
      socket.once("message", (message) => end(null, message.toString("latin1")));
      socket.send(Buffer.from("\xff\xff\xff\xffstatus\n", "latin1"));
    });
  });
}

/** \xff\xff\xff\xffprint\n  \key\value\...\n  score ping "name"\n ... */
export function parseStatus(text: string): ServerStatus {
  const lines = text.split("\n");
  const at = lines.findIndex((l) => l.startsWith("\\"));
  if (at < 0) return OFFLINE;
  const info: Record<string, string> = {};
  const parts = lines[at].slice(1).split("\\");
  for (let i = 0; i + 1 < parts.length; i += 2) info[parts[i]] = parts[i + 1];
  const players = lines.slice(at + 1).flatMap((l) => {
    const m = l.match(/^(-?\d+)\s+(\d+)\s+"(.*)"\s*$/);
    return m ? [{ score: Number(m[1]), ping: Number(m[2]), name: m[3] }] : [];
  });
  return {
    online: true,
    name: info.hostname ?? "",
    map: info.mapname ?? "",
    maxclients: Number(info.maxclients) || 0,
    players: players.sort((a, b) => b.score - a.score),
  };
}

let last: { until: number; status: Promise<ServerStatus> } | null = null;

/** one packet every ten seconds at most, however many ask */
export function gameServer(host: string, port: number): Promise<ServerStatus> {
  const now = Date.now();
  if (!last || now >= last.until) {
    last = { until: now + CACHE_MS, status: query(host, port).then(parseStatus).catch(() => OFFLINE) };
  }
  return last.status;
}
