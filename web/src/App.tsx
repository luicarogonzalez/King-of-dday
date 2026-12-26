import { useEffect } from "react";
import { BrowserRouter, Link, NavLink, Outlet, Route, Routes, useLocation } from "react-router-dom";
import { LangProvider, useLang } from "./lang";
import Home from "./pages/Home";
import Player from "./pages/Player";
import Ranking from "./pages/Ranking";

export default function App() {
  return (
    <LangProvider>
      <BrowserRouter basename={import.meta.env.BASE_URL}>
        <Routes>
          <Route element={<Layout />}>
            <Route index element={<Home />} />
            <Route path="rankings" element={<Ranking />} />
            <Route path="player/:name" element={<Player />} />
            <Route path="*" element={<NotFound />} />
          </Route>
        </Routes>
      </BrowserRouter>
    </LangProvider>
  );
}

function Layout() {
  const { lang, setLang, t } = useLang();
  const { pathname } = useLocation();
  useEffect(() => window.scrollTo(0, 0), [pathname]);

  return (
    <div className="flex min-h-screen flex-col">
      <header className="border-b border-line bg-black/30">
        <div className="mx-auto flex max-w-7xl flex-wrap items-center gap-x-6 gap-y-2 px-4 py-3">
          <Link to="/" className="stencil text-xl text-gold-title hover:text-gold-light">
            Kings of Normandy
          </Link>
          <NavLink
            to="/rankings"
            className={({ isActive }) => `text-sm font-medium ${isActive ? "text-gold" : "text-muted hover:text-text"}`}
          >
            Ranking
          </NavLink>
          <div className="ml-auto flex items-center gap-5">
            {/* another page: not a route of this one */}
            <a href="/" className="text-sm text-muted hover:text-text">
              Quake2.cl
            </a>
            <div className="flex overflow-hidden rounded-sm border border-line" role="group" aria-label={t("Language", "Idioma")}>
              {(["es", "en"] as const).map((l) => (
                <button
                  key={l}
                  type="button"
                  onClick={() => setLang(l)}
                  aria-pressed={lang === l}
                  className={`px-2.5 py-1.5 text-xs font-semibold uppercase ${lang === l ? "bg-card text-gold" : "text-muted hover:text-text"}`}
                >
                  {l}
                </button>
              ))}
            </div>
          </div>
        </div>
      </header>
      <main className="mx-auto w-full max-w-7xl flex-1 px-4 py-8">
        <Outlet />
      </main>
      <footer className="border-t border-line py-6">
        <p className="mx-auto max-w-7xl px-4 text-xs text-muted">
          {t("Based on D-Day: Normandy, by its Chilean community. Free and non-profit.", "Basado en D-Day: Normandy, de su comunidad chilena. Gratis y sin fines de lucro.")}
        </p>
      </footer>
    </div>
  );
}

function NotFound() {
  const { t } = useLang();
  return (
    <div className="py-20 text-center text-muted">
      <p>{t("This page does not exist.", "Esta página no existe.")}</p>
      <Link to="/" className="mt-3 inline-block text-gold hover:text-gold-light">
        {t("Go to the start", "Ir al inicio")}
      </Link>
    </div>
  );
}
