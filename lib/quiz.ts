import type { Phrase } from "../content/types.ts";
export type Dir = "read" | "recall" | "listen";
export type Question = { phrase: Phrase; dir: Dir; options: Phrase[] };

export function shuffle<T>(items: readonly T[]): T[] {
  const a = [...items];
  for (let i = a.length - 1; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [a[i], a[j]] = [a[j], a[i]]; }
  return a;
}
export function question(phrase: Phrase, pool: readonly Phrase[], dir: Dir): Question {
  const wrong = shuffle(pool.filter((x) => x.id !== phrase.id && x.en !== phrase.en && x.ur !== phrase.ur)).slice(0, 3);
  return { phrase, dir, options: shuffle([phrase, ...wrong]) };
}
export const questions = (phrases: readonly Phrase[], pool: readonly Phrase[], dirs: readonly Dir[]) =>
  shuffle(phrases).map((x, i) => question(x, pool, dirs[i % dirs.length]));
/** Words of a phrase without punctuation, for the sentence builder. */
export const words = (ar: string) => ar.replace(/[؟،.!]/g, "").split(/\s+/).filter(Boolean);
