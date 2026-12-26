import { useEffect, useState } from "react";
import { Link, useParams } from "react-router-dom";
import { ApiError, api, type Player as Soldier } from "../api";
import { LEVEL_MAX, classById, className } from "../classes";
import { number, played } from "../format";
import { useLang } from "../lang";

export default function Player() {
  const { name = "" } = useParams();
  const { t, lang } = useLang();
  const [player, setPlayer] = useState<Soldier | null>(null);
  const [error, setError] = useState<"missing" | "down" | null>(null);

  useEffect(() => {
    let old = false;
    document.title = `${name} · Kings of Normandy`;
    setPlayer(null);
    setError(null);
    api
      .player(name)
      .then((res) => !old && setPlayer(res.data))
      .catch((e) => !old && setError(e instanceof ApiError && e.status === 404 ? "missing" : "down"));
    return () => {
      old = true;
    };
  }, [name]);

  if (error)
    return (
      <div className="py-16 text-center text-muted">
        <p>
          {error === "missing"
            ? t("There is no soldier with that name.", "No hay un soldado con ese nombre.")
            : t("The soldiers are not available right now.", "Los soldados no están disponibles en este momento.")}
        </p>
        <Link to="/rankings" className="mt-3 inline-block text-gold hover:text-gold-light">
          {t("See the ranking", "Ver el ranking")}
        </Link>
      </div>
    );
  if (!player) return <p className="py-16 text-center text-muted">{t("Loading…", "Cargando…")}</p>;

  const seen = new Date(player.last_seen).toLocaleDateString(lang === "es" ? "es-CL" : "en-US", { day: "numeric", month: "long" });
  const facts: [string, string][] = [
    [t("Levels", "Niveles"), String(player.levels)],
    [t("Kills", "Bajas"), number(player.kills)],
    [t("Deaths", "Muertes"), number(player.deaths)],
    ["K/D", player.kd.toFixed(2)],
    [t("Played", "Jugado"), played(player.seconds_played)],
  ];

  return (
    <div className="space-y-8">
      <header className="panel p-6">
        <p className="text-sm text-muted">
          {t(`No. ${player.place} in the ranking`, `N.º ${player.place} del ranking`)} · {t(`last seen ${seen}`, `visto el ${seen}`)}
        </p>
        <h1 className="mt-1 break-words text-4xl font-bold text-[#e8e3cc]">{player.name}</h1>
        <dl className="mt-5 flex flex-wrap gap-x-10 gap-y-4">
          {facts.map(([label, value]) => (
            <div key={label}>
              <dt className="text-xs text-muted">{label}</dt>
              <dd className="text-2xl font-semibold tabular-nums text-gold-title">{value}</dd>
            </div>
          ))}
        </dl>
      </header>

      <section>
        <h2 className="stencil mb-4 text-xl">{t("Classes", "Sus clases")}</h2>
        <div className="grid grid-cols-1 gap-3 md:grid-cols-2">
          {player.classes.map((c) => (
            <Link key={c.class} to={`/rankings?class=${c.class}`} className="panel flex overflow-hidden transition-colors hover:border-gold">
              <img src={classById(c.class)?.image} alt="" className="hidden w-28 object-cover sm:block" />
              <div className="min-w-0 flex-1 px-4 py-3">
                <div className="flex items-baseline justify-between gap-3">
                  <h3 className="stencil text-lg text-gold-title">{className(c.class)}</h3>
                  <span className="whitespace-nowrap text-sm text-soft">
                    {t("level", "nivel")} <b className="text-[#e8e3cc]">{c.level}</b>
                  </span>
                </div>
                <div className="my-2 h-1.5 overflow-hidden rounded-full bg-black/50">
                  <div className="h-full rounded-full bg-gold" style={{ width: `${Math.min(100, (100 * c.level) / LEVEL_MAX)}%` }} />
                </div>
                <p className="text-[13px] text-muted">
                  {t(`No. ${c.place} of the class`, `N.º ${c.place} de su clase`)} · {number(c.kills)} {t("kills", "bajas")} · K/D {c.kd.toFixed(2)}
                </p>
              </div>
            </Link>
          ))}
        </div>
      </section>
    </div>
  );
}
