import { createContext, useCallback, useContext, useEffect, useState, type ReactNode } from "react";

/* Texts are written in place, in both languages: const { t } = useLang(); t("Kills", "Bajas")
   The choice is kept under the same key as in the rest of quake2.cl, so it goes along. */

export type Lang = "en" | "es";
const KEY = "q2cl_lang";

interface LangValue {
  lang: Lang;
  setLang: (lang: Lang) => void;
  t: (en: string, es: string) => string;
}

const LangContext = createContext<LangValue | null>(null);

function first(): Lang {
  try {
    const saved = localStorage.getItem(KEY);
    if (saved === "en" || saved === "es") return saved;
  } catch {
    // storage blocked: the language of the browser
  }
  return navigator.language?.toLowerCase().startsWith("es") ? "es" : "en";
}

export function LangProvider({ children }: { children: ReactNode }) {
  const [lang, change] = useState<Lang>(first);
  useEffect(() => {
    document.documentElement.lang = lang;
  }, [lang]);
  const setLang = useCallback((next: Lang) => {
    change(next);
    try {
      localStorage.setItem(KEY, next);
    } catch {
      // not remembered, it still changes for this visit
    }
  }, []);
  const t = useCallback((en: string, es: string) => (lang === "es" ? es : en), [lang]);
  return <LangContext.Provider value={{ lang, setLang, t }}>{children}</LangContext.Provider>;
}

export function useLang(): LangValue {
  const value = useContext(LangContext);
  if (!value) throw new Error("useLang needs <LangProvider>");
  return value;
}
