import { useEffect, useState } from "react";
import { Link } from "react-router-dom";
import { api, type ClassEntry, type Soldier } from "../api";
import hero from "../assets/hero.jpg";
import { CLASSES, className } from "../classes";
import ServerPanel from "../components/ServerPanel";
import { DISCORD, LAUNCHER } from "../config";
import { number } from "../format";
import { useLang } from "../lang";

export default function Home() {
  const { t } = useLang();
  const [best, setBest] = useState<Record<string, ClassEntry>>({});
  const [top, setTop] = useState<Soldier[]>([]);
  const [launcher, setLauncher] = useState(LAUNCHER);

  useEffect(() => {
    document.title = "Kings of Normandy";
    api.launcher().then(setLauncher);
    api
      .champions()
      .then((res) => setBest(Object.fromEntries(res.data.map((e) => [e.class, e]))))
      .catch(() => {});
    api
      .leaderboard({ limit: 5 })
      .then((res) => setTop(res.data))
      .catch(() => {});
  }, []);

  return (
    <div className="space-y-12">
      <section
        className="overflow-hidden rounded-sm border border-[#4a4a32]"
        style={{
          backgroundImage: `linear-gradient(90deg, rgba(14,15,9,.9) 0%, rgba(14,15,9,.55) 50%, rgba(14,15,9,.2) 100%), url(${hero})`,
          backgroundSize: "cover",
          backgroundPosition: "70% 60%",
        }}
      >
        <div className="grid grid-cols-1 items-center gap-8 p-6 sm:p-10 lg:grid-cols-[minmax(0,1fr)_minmax(320px,26rem)] lg:gap-12">
          <div>
            <h1 className="stencil mb-4 text-[clamp(34px,5vw,64px)] leading-[1.02] text-gold-title [text-shadow:0_3px_0_rgba(0,0,0,.55)]">
              Kings of Normandy
            </h1>
            <p className="mb-7 max-w-[40ch] text-base text-[#e0dcc8]">
              {t(
                "World War II, players against players. Nine classes that level up slowly. Free and non-profit.",
                "La Segunda Guerra Mundial, solo entre jugadores. Nueve clases que suben de nivel de a poco. Gratis y sin fines de lucro.",
              )}
            </p>
            <div className="flex flex-wrap items-center gap-3">
              <a href={launcher.url} className="btn-main">
                {t("Download the launcher", "Descargar el launcher")}
              </a>
              <a href={DISCORD} target="_blank" rel="noopener noreferrer" className="btn-plain">
                Discord
              </a>
            </div>
            <p className="mt-4 text-[13px] text-[#b5b196]">Windows · v{launcher.version}</p>
          </div>
          <ServerPanel />
        </div>
      </section>

      <section>
        <Head title={t("Nine classes", "Nueve clases")} />
        <div className="grid grid-cols-1 gap-3 sm:grid-cols-2 lg:grid-cols-3">
          {CLASSES.map((c) => {
            const e = best[c.id];
            return (
              <Link key={c.id} to={`/rankings?class=${c.id}`} className="panel flex overflow-hidden transition-colors hover:border-gold">
                <img src={c.image} alt={c.weapon} className="w-[38%] max-w-[148px] object-cover" />
                <div className="min-w-0 flex-1 px-4 py-3">
                  <h3 className="stencil text-lg leading-tight text-gold-title">{c.name}</h3>
                  <p className="mt-1 text-[13px] leading-snug text-soft">{t(...c.perk)}</p>
                  <p className="mt-2 truncate text-xs text-muted">
                    {e ? (
                      <>
                        N.º 1: <b className="font-semibold text-[#e8e3cc]">{e.name}</b> · {t("level", "nivel")} {e.level}
                      </>
                    ) : (
                      t("Nobody leads it yet", "Nadie la lidera todavía")
                    )}
                  </p>
                </div>
              </Link>
            );
          })}
        </div>
      </section>

      {top.length > 0 && (
        <section>
          <Head title="Ranking" link={{ to: "/rankings", label: t("Full ranking →", "Ranking completo →") }} />
          <div className="panel overflow-x-auto">
            <table className="w-full">
              <thead>
                <tr>
                  <th className="th w-12">#</th>
                  <th className="th">{t("Soldier", "Soldado")}</th>
                  <th className="th max-sm:hidden">{t("Best class", "Mejor clase")}</th>
                  <th className="th !text-right">{t("Levels", "Niveles")}</th>
                  <th className="th !text-right">{t("Kills", "Bajas")}</th>
                </tr>
              </thead>
              <tbody>
                {top.map((p) => (
                  <tr key={p.name} className="row">
                    <td className="td tabular-nums text-muted">{p.place}</td>
                    <td className="td">
                      <Link to={`/player/${encodeURIComponent(p.name)}`} className="font-medium hover:text-gold">
                        {p.name}
                      </Link>
                    </td>
                    <td className="td text-muted max-sm:hidden">
                      {className(p.best_class)} {p.best_level}
                    </td>
                    <td className="td text-right tabular-nums text-gold">{p.levels}</td>
                    <td className="td text-right tabular-nums">{number(p.kills)}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </section>
      )}
    </div>
  );
}

function Head({ title, link }: { title: string; link?: { to: string; label: string } }) {
  return (
    <div className="mb-4 flex items-baseline justify-between gap-3">
      <h2 className="stencil text-xl">{title}</h2>
      {link && (
        <Link to={link.to} className="whitespace-nowrap text-sm text-gold hover:text-gold-light">
          {link.label}
        </Link>
      )}
    </div>
  );
}
