import { useEffect, useState } from "react";
import { Link, useSearchParams } from "react-router-dom";
import { api, type Sort } from "../api";
import { CLASSES, className } from "../classes";
import { number, played } from "../format";
import { useLang } from "../lang";

/** a row of either table: the whole soldier, or one of the classes */
interface Row {
  place: number;
  name: string;
  level: number;
  detail: string;
  kills: number;
  deaths: number;
  kd: number;
  played: number | null;
}

const LIMIT = 25;
const SORTS: Sort[] = ["place", "kills", "kd", "seconds_played"];

export default function Ranking() {
  const { t } = useLang();
  // the class, the order, the search and the page live in the address: they can be shared, and "back" works
  const [params, setParams] = useSearchParams();
  const cls = CLASSES.some((c) => c.id === params.get("class")) ? params.get("class")! : "";
  const sort = SORTS.find((s) => s === params.get("sort")) ?? "place";
  const search = params.get("search") ?? "";
  const page = Math.max(1, Math.floor(Number(params.get("page"))) || 1);

  const [typed, setTyped] = useState(search);
  const [rows, setRows] = useState<Row[]>([]);
  const [pages, setPages] = useState(1);
  const [state, setState] = useState<"loading" | "ok" | "error">("loading");

  const change = (next: Record<string, string>) => {
    const sp = new URLSearchParams(params);
    sp.delete("page");
    for (const [k, v] of Object.entries(next)) {
      if (v) sp.set(k, v);
      else sp.delete(k);
    }
    setParams(sp, { replace: true });
  };

  useEffect(() => {
    document.title = `${cls ? className(cls) : "Ranking"} · Kings of Normandy`;
  }, [cls]);

  useEffect(() => {
    if (typed.trim() === search) return;
    const id = setTimeout(() => change({ search: typed.trim() }), 300);
    return () => clearTimeout(id);
  });

  useEffect(() => {
    let old = false; // an answer that arrives after another click is not of this table
    setState("loading");
    const p = { page, limit: LIMIT, search };
    const load = cls
      ? api.classLadder(cls, p).then((res) => ({
          pages: res.pagination.totalPages,
          rows: res.data.map((e): Row => ({ ...e, detail: "", played: null })),
        }))
      : api.leaderboard({ ...p, sort }).then((res) => ({
          pages: res.pagination.totalPages,
          rows: res.data.map((s): Row => ({
            ...s,
            level: s.levels,
            detail: `${className(s.best_class)} ${s.best_level}`,
            played: s.seconds_played,
          })),
        }));
    load
      .then((res) => {
        if (old) return;
        setRows(res.rows);
        setPages(res.pages);
        setState("ok");
      })
      .catch(() => {
        if (old) return;
        setRows([]);
        setPages(1);
        setState("error");
      });
    return () => {
      old = true;
    };
  }, [cls, sort, search, page]);

  const head = (key: Sort, label: string, extra = "") => (
    <th className={`th !text-right ${extra}`} aria-sort={!cls && sort === key ? "descending" : undefined}>
      {cls ? (
        label
      ) : (
        <button
          type="button"
          onClick={() => change({ sort: sort === key ? "" : key })}
          className={`uppercase tracking-wider hover:text-text ${sort === key ? "text-gold" : ""}`}
        >
          {label}
          {sort === key ? " ↓" : ""}
        </button>
      )}
    </th>
  );

  return (
    <div className="space-y-6">
      <div className="flex flex-wrap items-end justify-between gap-4">
        <h1 className="stencil text-3xl text-gold-title">{cls ? className(cls) : "Ranking"}</h1>
        <input
          type="search"
          value={typed}
          onChange={(e) => setTyped(e.target.value)}
          maxLength={32}
          placeholder={t("Search a soldier…", "Buscar un soldado…")}
          aria-label={t("Search a soldier", "Buscar un soldado")}
          className="w-full max-w-xs rounded-sm border border-line bg-card px-4 py-2.5 text-sm placeholder:text-muted"
        />
      </div>

      <div className="flex gap-1 overflow-x-auto pb-1">
        {[{ id: "", name: t("All", "General") }, ...CLASSES].map((c) => (
          <button
            key={c.id}
            type="button"
            onClick={() => change({ class: c.id, sort: "" })}
            aria-pressed={cls === c.id}
            className={`whitespace-nowrap rounded-sm px-3.5 py-2 text-sm font-medium transition-colors ${
              cls === c.id ? "bg-gold text-gold-ink" : "bg-card text-muted hover:text-text"
            }`}
          >
            {c.name}
          </button>
        ))}
      </div>

      <div className={`panel overflow-x-auto transition-opacity ${state === "loading" ? "opacity-60" : ""}`}>
        <table className="w-full">
          <thead>
            <tr>
              <th className="th w-12">#</th>
              <th className="th">{t("Soldier", "Soldado")}</th>
              {!cls && <th className="th max-md:hidden">{t("Best class", "Mejor clase")}</th>}
              <th className="th !text-right">{cls ? t("Level", "Nivel") : t("Levels", "Niveles")}</th>
              {head("kills", t("Kills", "Bajas"))}
              <th className="th !text-right max-sm:hidden">{t("Deaths", "Muertes")}</th>
              {head("kd", "K/D")}
              {!cls && head("seconds_played", t("Played", "Jugado"), "max-md:hidden")}
            </tr>
          </thead>
          <tbody>
            {rows.map((r) => (
              <tr key={r.name} className="row">
                <td className="td tabular-nums text-muted">{r.place}</td>
                <td className="td">
                  <Link to={`/player/${encodeURIComponent(r.name)}`} className="font-medium hover:text-gold">
                    {r.name}
                  </Link>
                </td>
                {!cls && <td className="td text-muted max-md:hidden">{r.detail}</td>}
                <td className="td text-right tabular-nums text-gold">{r.level}</td>
                <td className="td text-right tabular-nums">{number(r.kills)}</td>
                <td className="td text-right tabular-nums max-sm:hidden">{number(r.deaths)}</td>
                <td className="td text-right tabular-nums">{r.kd.toFixed(2)}</td>
                {!cls && <td className="td text-right tabular-nums text-muted max-md:hidden">{r.played !== null && played(r.played)}</td>}
              </tr>
            ))}
          </tbody>
        </table>
        {rows.length === 0 && state !== "loading" && (
          <p className="px-4 py-8 text-center text-muted">
            {state === "error"
              ? t("The ranking is not available right now.", "El ranking no está disponible en este momento.")
              : search
                ? t("No soldier with that name.", "No hay soldados con ese nombre.")
                : t("Nobody yet. The first place is free.", "Nadie todavía. El primer lugar está libre.")}
          </p>
        )}
      </div>

      {pages > 1 && (
        <nav className="flex items-center justify-center gap-4 text-sm" aria-label={t("Pages", "Páginas")}>
          <button type="button" className="btn-plain !px-4 !py-2" disabled={page <= 1} onClick={() => change({ page: page > 2 ? String(page - 1) : "" })}>
            {t("Previous", "Anterior")}
          </button>
          <span className="tabular-nums text-muted">
            {t(`${page} of ${pages}`, `${page} de ${pages}`)}
          </span>
          <button type="button" className="btn-plain !px-4 !py-2" disabled={page >= pages} onClick={() => change({ page: String(page + 1) })}>
            {t("Next", "Siguiente")}
          </button>
        </nav>
      )}
    </div>
  );
}
