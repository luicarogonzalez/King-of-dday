import { useEffect, useState } from "react";
import { api, type ServerStatus } from "../api";
import hero from "../assets/hero.jpg";
import { GAME_HOST, GAME_PORT } from "../config";
import { useLang } from "../lang";

/* The live server, dressed as the console of the game: map, who is on, and the connect command */

const maps = import.meta.glob<string>("../assets/maps/*.jpg", { eager: true, import: "default" });
const COMMAND = `connect ${GAME_HOST}:${GAME_PORT}`;

/** null while the first answer comes */
function useServer(): ServerStatus | null {
  const [server, setServer] = useState<ServerStatus | null>(null);
  useEffect(() => {
    let gone = false;
    const ask = () =>
      api
        .server()
        .then((res) => !gone && setServer(res.data))
        .catch(() => !gone && setServer((old) => old ?? { online: false, name: "", map: "", maxclients: 0, players: [] }));
    ask();
    const id = setInterval(ask, 30_000);
    return () => {
      gone = true;
      clearInterval(id);
    };
  }, []);
  return server;
}

export default function ServerPanel() {
  const { t } = useLang();
  const server = useServer();
  const [copied, setCopied] = useState<"ok" | "fail" | null>(null);

  const copy = () => {
    const done = (r: "ok" | "fail") => {
      setCopied(r);
      setTimeout(() => setCopied(null), 2000);
    };
    if (!navigator.clipboard) return done("fail");
    navigator.clipboard.writeText(COMMAND).then(() => done("ok"), () => done("fail"));
  };

  return (
    <aside aria-label={t("Live server", "Servidor en vivo")} className="overflow-hidden rounded-sm border border-[#2a3a2a] bg-[#0a0c0a]/90 shadow-2xl">
      <div className="relative">
        <img
          src={maps[`../assets/maps/${server?.map || "ffa_juno"}.jpg`] ?? hero}
          alt={server?.map ? t(`The map ${server.map}`, `El mapa ${server.map}`) : ""}
          className="h-32 w-full object-cover brightness-110"
        />
        <div className="absolute inset-x-0 bottom-0 flex items-center gap-2.5 bg-gradient-to-t from-black/90 to-transparent px-4 pb-2 pt-7 font-mono text-xs">
          {server === null ? (
            <span className="text-con-text">{t("Checking…", "Consultando…")}</span>
          ) : server.online ? (
            <>
              <span className="h-2 w-2 rounded-full bg-con" />
              <b className="text-base text-white">{server.map}</b>
              <span className="ml-auto text-con">
                {server.players.length}/{server.maxclients}
              </span>
            </>
          ) : (
            <>
              <span className="h-2 w-2 rounded-full bg-red-400" />
              <b className="text-red-400">{t("Offline", "Apagado")}</b>
            </>
          )}
        </div>
      </div>

      <div className="px-4 py-2 font-mono text-[13px] leading-7 text-con-text">
        {server?.players.map((p, i) => (
          <div key={`${p.name}-${i}`} className="flex justify-between gap-3">
            <span className="truncate">{p.name}</span>
            <span className="tabular-nums">{p.score}</span>
          </div>
        ))}
        {!server?.players.length && (
          <p className="py-1 leading-6 text-con-dim">
            {server === null
              ? t("Checking the server…", "Consultando el servidor…")
              : server.online
                ? t("Nobody on. Be the first!", "No hay nadie. ¡Entra primero!")
                : t("The server is not answering.", "El servidor no responde.")}
          </p>
        )}
      </div>

      <div className="flex items-center gap-2 border-t border-con-line px-4 py-2.5">
        <code className="min-w-0 flex-1 select-all truncate font-mono text-[13px] text-con">{COMMAND}</code>
        <button
          type="button"
          onClick={copy}
          className="shrink-0 rounded-sm border border-[#2f4a2f] bg-[#1a2a1a] px-3 py-1.5 font-mono text-xs font-semibold text-[#bff5bf] hover:border-con"
        >
          {copied === "ok" ? t("Copied", "Copiado") : copied === "fail" ? t("Select it", "Selecciónalo") : t("Copy", "Copiar")}
        </button>
      </div>
    </aside>
  );
}
