export type Pair = { en: string; ur: string };
export type Phrase = Pair & { id: string; ar: string; tr: string; note?: Pair };
export type Unit = { id: string; title: Pair; ar: string; aim: Pair; phrases: Phrase[] };
export type Region = { id: string; ar: string; name: Pair; at: [column: number, row: number]; place: Pair; story: Pair; phrases: Phrase[] };
export type Line = Pair & { ar: string; tr: string };
export type Choice = Line & { ok: boolean; why: Pair };
export type Turn = { npc: Line; task: Pair; choices: Choice[] };
export type Scene = {
  id: string; title: Pair; who: Pair; place: Pair; afterUnit: string; turns: Turn[]; end: Line;
};
