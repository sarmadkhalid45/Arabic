"use client";
import type { Pair } from "@/content/types";
import { useStore } from "./store";
export function useLang() {
  const { lang } = useStore();
  return { lang, other: lang === "en" ? ("ur" as const) : ("en" as const), t: (en: string, ur: string) => (lang === "en" ? en : ur), pick: (p: Pair) => p[lang] };
}
