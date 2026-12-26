import { test } from "node:test";
import assert from "node:assert/strict";
import { allPhrases, units } from "../content/units.ts";
import { scenes } from "../content/scenes.ts";
import { letters } from "../content/letters.ts";
import { question, words } from "../lib/quiz.ts";
import { applyAnswer, dueIds, streakAfter } from "../lib/srs.ts";

test("phrase ids and meanings are unique, so every quiz has one right answer", () => {
  for (const key of ["id", "ar", "en", "ur"] as const)
    assert.equal(new Set(allPhrases.map((x) => x[key])).size, allPhrases.length, key);
});
test("no Urdu or Persian code points in Arabic text", () => {
  const ar = [...allPhrases.map((x) => x.ar), ...letters.flatMap((x) => [x.l, x.ex]), ...scenes.flatMap((s) => [s.end.ar, ...s.turns.flatMap((t) => [t.npc.ar, ...t.choices.map((c) => c.ar)])])];
  for (const s of ar) assert.doesNotMatch(s, /[یکہھےںپچڑٹڈگ۰-۹]/, s);
});
test("no Arabic-only yeh, kaf or heh in Urdu meanings", () => {
  for (const x of allPhrases) assert.doesNotMatch(x.ur, /[يكةى]/, x.id);
});
test("every scene turn has exactly one right reply and links to a unit", () => {
  assert.equal(letters.length, 28);
  for (const s of scenes) {
    assert.ok(units.some((u) => u.id === s.afterUnit));
    for (const t of s.turns) assert.equal(t.choices.filter((c) => c.ok).length, 1);
  }
});
test("questions contain the answer once among four options", () => {
  for (const x of allPhrases) {
    const q = question(x, allPhrases, "read");
    assert.equal(q.options.length, 4);
    assert.equal(q.options.filter((o) => o.id === x.id).length, 1);
  }
  assert.deepEqual(words("كيف حالك؟"), ["كيف", "حالك"]);
});
test("spaced repetition", () => {
  const a = applyAnswer(undefined, true, 0);
  assert.equal(a.box, 1);
  assert.deepEqual(applyAnswer(a, true, 1), a); // not due yet: no free climb
  assert.equal(applyAnswer(a, true, a.due).box, 2);
  assert.deepEqual(applyAnswer(a, false, 5), { box: 0, due: 5 });
  assert.deepEqual(dueIds({ a, b: { box: 0, due: 0 } }, 10), ["b"]);
  assert.equal(streakAfter(3, "d2", "d2", "d1"), 3);
  assert.equal(streakAfter(3, "d1", "d2", "d1"), 4);
  assert.equal(streakAfter(3, "d0", "d2", "d1"), 1);
});
