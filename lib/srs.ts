export type Card = { box: number; due: number };
const DAY = 86_400_000;
const GAPS = [0, 1, 3, 7, 16, 35]; // days until a card in each box comes back

/** Leitner boxes: right moves up one box, wrong goes back to the start. A card only climbs once it is due. */
export function applyAnswer(card: Card | undefined, ok: boolean, now: number): Card {
  if (!ok) return { box: 0, due: now };
  if (card && card.box > 0 && card.due > now) return card;
  const box = Math.min((card?.box ?? 0) + 1, GAPS.length - 1);
  return { box, due: now + GAPS[box] * DAY };
}
export const dueIds = (cards: Record<string, Card>, now: number) =>
  Object.entries(cards).filter(([, c]) => c.due <= now).sort((a, b) => a[1].due - b[1].due).map(([id]) => id);
export const streakAfter = (streak: number, last: string, today: string, yesterday: string) =>
  last === today ? streak : last === yesterday ? streak + 1 : 1;
