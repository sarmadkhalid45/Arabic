"use client";
import { useSyncExternalStore } from "react";
import { applyAnswer, streakAfter, type Card } from "./srs.ts";

export type Lang = "en" | "ur";
export type State = {
  lang: Lang; xp: number; streak: number; lastDay: string;
  units: Record<string, true>; scenes: Record<string, true>; stops: Record<string, true>; cards: Record<string, Card>;
};
const initial: State = { lang: "en", xp: 0, streak: 0, lastDay: "", units: {}, scenes: {}, stops: {}, cards: {} };
const KEY = "hala-v1";
let state = initial;
let loaded = false;
const listeners = new Set<() => void>();

function load() {
  try { state = { ...initial, ...JSON.parse(localStorage.getItem(KEY) ?? "{}") }; } catch { state = initial; }
  loaded = true;
}
const snapshot = () => { if (!loaded) load(); return state; };
function subscribe(cb: () => void) {
  const onStorage = (e: StorageEvent) => { if (e.key === KEY) { load(); cb(); } };
  listeners.add(cb);
  window.addEventListener("storage", onStorage);
  return () => { listeners.delete(cb); window.removeEventListener("storage", onStorage); };
}
function set(next: State) {
  state = next;
  try { localStorage.setItem(KEY, JSON.stringify(state)); } catch { /* private mode: keep going in memory */ }
  listeners.forEach((l) => l());
}
const localDay = (d = new Date()) => `${d.getFullYear()}-${d.getMonth() + 1}-${d.getDate()}`;
const yesterday = () => { const d = new Date(); d.setDate(d.getDate() - 1); return localDay(d); };
const active = (s: State, xp: number): State => ({
  ...s, xp: s.xp + xp, streak: streakAfter(s.streak, s.lastDay, localDay(), yesterday()), lastDay: localDay(),
});

export const useStore = () => useSyncExternalStore(subscribe, snapshot, () => initial);
const noop = () => () => {};
/** False on the server and during hydration, so saved progress and shuffles never mismatch. */
export const useMounted = () => useSyncExternalStore(noop, () => true, () => false);
/** The streak only counts if it reaches today or yesterday. */
export const liveStreak = (s: State) => (s.lastDay === localDay() || s.lastDay === yesterday() ? s.streak : 0);

export const setLang = (lang: Lang) => set({ ...snapshot(), lang });
export const finishUnit = (id: string) => { const s = snapshot(); set({ ...active(s, 20), units: { ...s.units, [id]: true } }); };
export const finishScene = (id: string) => { const s = snapshot(); set({ ...active(s, 15), scenes: { ...s.scenes, [id]: true } }); };
export const finishStop = (id: string) => { const s = snapshot(); set({ ...active(s, 15), stops: { ...s.stops, [id]: true } }); };
export const addXp = (n: number) => set(active(snapshot(), n));
export const recordAnswer = (id: string, ok: boolean) => {
  const s = active(snapshot(), ok ? 2 : 0);
  set({ ...s, cards: { ...s.cards, [id]: applyAnswer(s.cards[id], ok, Date.now()) } });
};
