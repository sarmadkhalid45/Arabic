"use client";
import Link from "next/link";
import { useEffect, useState } from "react";
import { cousins } from "@/content/cousins";
import { letters } from "@/content/letters";
import type { Phrase } from "@/content/types";
import { units } from "@/content/units";
import { shuffle, words } from "@/lib/quiz";
import { useLang } from "@/lib/i18n";
import { addXp, recordAnswer, useStore } from "@/lib/store";
import { speak } from "@/lib/speech";
import { Ar, ClientOnly, Gloss, Meter, Say, Tr } from "./bits";
import { games } from "./game-list";

type Finish = (en: string, ur: string, xp: number) => void;

export function GamePage({ id }: { id: string }) { return <ClientOnly>{() => <Game id={id} />}</ClientOnly>; }

function Game({ id }: { id: string }) {
  const { t, pick } = useLang();
  const s = useStore();
  const [round, setRound] = useState(0);
  const [result, setResult] = useState<{ en: string; ur: string } | null>(null);
  // Frozen per round so answering doesn't change the pool mid-game.
  const [pool, setPool] = useState(() => poolFrom(s.units));
  const info = games.find((g) => g.id === id)!;
  const finish: Finish = (en, ur, xp) => { addXp(xp); setResult({ en, ur }); };
  if (result) return (
    <div className="narrow finish">
      <h1>{pick(info.title)}</h1>
      <p className="lead" role="status">{pick(result)}</p>
      <div className="row">
        <button type="button" className="go" autoFocus onClick={() => { setPool(poolFrom(s.units)); setResult(null); setRound(round + 1); }}>{t("Play again", "دوبارہ کھیلیں")}</button>
        <Link className="quiet" href="/games">{t("All games", "تمام کھیل")}</Link>
      </div>
    </div>
  );
  const props = { pool, finish };
  return (
    <div className="narrow">
      <h1 className="small">{pick(info.title)}</h1>
      {id === "match" && <Match {...props} key={round} />}
      {id === "build" && <Build {...props} key={round} />}
      {id === "sprint" && <Sprint {...props} key={round} />}
      {id === "cousins" && <Cousins finish={finish} key={round} />}
      {id === "letters" && <LetterSounds finish={finish} key={round} />}
    </div>
  );
}
function poolFrom(done: Record<string, true>): Phrase[] {
  const current = units.find((u) => !done[u.id]);
  return units.filter((u) => done[u.id] || u === current).flatMap((u) => u.phrases);
}

function Match({ pool, finish }: { pool: Phrase[]; finish: Finish }) {
  const { lang, pick } = useLang();
  const [six] = useState(() => shuffle(pool).slice(0, 6));
  const [right] = useState(() => shuffle(six));
  const [a, setA] = useState<string | null>(null);
  const [b, setB] = useState<string | null>(null);
  const [solved, setSolved] = useState<string[]>([]);
  const [bad, setBad] = useState<[string, string] | null>(null);
  const [misses, setMisses] = useState(0);
  function pickOne(side: "a" | "b", id: string) {
    setBad(null);
    const na = side === "a" ? id : a; const nb = side === "b" ? id : b;
    if (side === "a") speak(six.find((p) => p.id === id)!.ar);
    if (!na || !nb) { setA(na); setB(nb); return; }
    setA(null); setB(null);
    if (na !== nb) { setBad([na, nb]); setMisses(misses + 1); recordAnswer(na, false); return; }
    recordAnswer(na, true);
    const now = [...solved, na];
    setSolved(now);
    if (now.length === six.length) finish(misses ? `All six matched, with ${misses} wrong ${misses === 1 ? "try" : "tries"}.` : "All six matched without a mistake.", misses ? `چھ کے چھ مل گئے، ${misses} غلط کوشش کے ساتھ۔` : "چھ کے چھ مل گئے، بغیر کسی غلطی کے۔", 5);
  }
  const cls = (sel: string | null, id: string, side: 0 | 1) => solved.includes(id) ? "solved" : sel === id ? "picked" : bad?.[side] === id ? "wrong" : "";
  return (
    <div className="match">
      <div>{right.map((p) => <button key={p.id} type="button" disabled={solved.includes(p.id)} aria-pressed={b === p.id} className={cls(b, p.id, 1)} onClick={() => pickOne("b", p.id)}><span lang={lang} dir="auto">{pick(p)}</span></button>)}</div>
      <div>{six.map((p) => <button key={p.id} type="button" disabled={solved.includes(p.id)} aria-pressed={a === p.id} className={cls(a, p.id, 0)} onClick={() => pickOne("a", p.id)}><Ar>{p.ar}</Ar></button>)}</div>
    </div>
  );
}

function Build({ pool, finish }: { pool: Phrase[]; finish: Finish }) {
  const { t, pick } = useLang();
  const [list] = useState(() => shuffle(pool.filter((p) => words(p.ar).length > 1 && !/[٠-٩]/.test(p.ar))).slice(0, 6));
  const [i, setI] = useState(0);
  const makeTiles = (p: Phrase) => {
    const own = words(p.ar);
    const extra = shuffle(pool.flatMap((x) => words(x.ar)).filter((w) => !own.includes(w) && !/[٠-٩]/.test(w))).slice(0, 2);
    return shuffle([...own, ...extra]);
  };
  const [tiles, setTiles] = useState(() => (list[0] ? makeTiles(list[0]) : []));
  const [used, setUsed] = useState<number[]>([]);
  const [state, setState] = useState<"" | "right" | "wrong">("");
  const [good, setGood] = useState(0);
  const p = list[i];
  if (!p) return null;
  function check() {
    const ok = used.map((k) => tiles[k]).join(" ") === words(p.ar).join(" ");
    recordAnswer(p.id, ok); setState(ok ? "right" : "wrong"); if (ok) setGood(good + 1); speak(p.ar);
  }
  function next() {
    if (i + 1 === list.length) return finish(`${good} of ${list.length} sentences built.`, `${list.length} میں سے ${good} جملے درست بنے۔`, 5);
    setTiles(makeTiles(list[i + 1])); setI(i + 1); setUsed([]); setState("");
  }
  return (
    <div>
      <Meter value={i} max={list.length} label={t("Progress", "پیش رفت")} />
      <h2 className="mean">{pick(p)}</h2>
      <div className={`tray ${state}`} dir="rtl" aria-label={t("Your sentence", "آپ کا جملہ")}>
        {used.map((k) => <button key={k} type="button" disabled={!!state} onClick={() => setUsed(used.filter((u) => u !== k))}><Ar>{tiles[k]}</Ar></button>)}
      </div>
      <div className="bank" dir="rtl">
        {tiles.map((w, k) => <button key={k} type="button" disabled={used.includes(k) || !!state} onClick={() => setUsed([...used, k])}><Ar>{w}</Ar></button>)}
      </div>
      <div className="feedback" aria-live="polite">
        {state && <div><strong>{state === "right" ? t("Right", "درست") : t("The order is:", "صحیح ترتیب:")}</strong><p><Ar>{p.ar}</Ar> <Tr>{p.tr}</Tr></p><Gloss of={p} /></div>}
        {state ? <button type="button" className="go" autoFocus onClick={next}>{t("Continue", "آگے بڑھیں")}</button>
          : <button type="button" className="go" disabled={!used.length} onClick={check}>{t("Check", "جانچیں")}</button>}
      </div>
    </div>
  );
}

function Sprint({ pool, finish }: { pool: Phrase[]; finish: Finish }) {
  const { t, pick } = useLang();
  const deal = (not?: string) => {
    const p = shuffle(pool.filter((x) => x.id !== not))[0];
    const shown = Math.random() < 0.5 ? p : shuffle(pool.filter((x) => x.id !== p.id))[0];
    return { p, shown };
  };
  const [on, setOn] = useState(false);
  const [left, setLeft] = useState(60);
  const [q, setQ] = useState(() => deal());
  const [good, setGood] = useState(0);
  const [total, setTotal] = useState(0);
  const [last, setLast] = useState<{ ok: boolean; p: Phrase } | null>(null);
  useEffect(() => {
    if (!on) return;
    const end = Date.now() + 60_000;
    const timer = setInterval(() => setLeft(Math.max(0, Math.ceil((end - Date.now()) / 1000))), 250);
    return () => clearInterval(timer);
  }, [on]);
  useEffect(() => {
    if (on && left === 0) finish(`${good} right out of ${total} in sixty seconds.`, `ساٹھ سیکنڈ میں ${total} میں سے ${good} درست۔`, Math.min(good, 20));
  // eslint-disable-next-line react-hooks/exhaustive-deps -- fires once, when the clock hits zero
  }, [on, left]);
  function answer(same: boolean) {
    const ok = same === (q.p.id === q.shown.id);
    setTotal(total + 1); if (ok) setGood(good + 1);
    setLast({ ok, p: q.p }); setQ(deal(q.p.id));
  }
  if (!on) return <div><p className="lead">{t("You'll see an Arabic phrase and a meaning. Say whether they match.", "ایک عربی جملہ اور ایک مطلب آئے گا۔ بتائیں کہ دونوں ملتے ہیں یا نہیں۔")}</p><button type="button" className="go" onClick={() => setOn(true)}>{t("Start the clock", "وقت شروع کریں")}</button></div>;
  return (
    <div className="sprint">
      <p className="clock"><b>{left}</b> <span>{t(`${good} right`, `${good} درست`)}</span></p>
      <div className="ask"><h2><Ar className="huge">{q.p.ar}</Ar></h2><Tr>{q.p.tr}</Tr><p className="mean">{pick(q.shown)}</p></div>
      <div className="options two">
        <button type="button" onClick={() => answer(false)}>{t("Doesn't match", "نہیں ملتا")}</button>
        <button type="button" onClick={() => answer(true)}>{t("Matches", "ملتا ہے")}</button>
      </div>
      <p className={`last ${last?.ok ? "ok" : "no"}`} aria-live="polite">{last && <>{last.ok ? t("Right: ", "درست: ") : t("No: ", "نہیں: ")}<Ar>{last.p.ar}</Ar> = {pick(last.p)}</>}</p>
    </div>
  );
}

function Cousins({ finish }: { finish: Finish }) {
  const { t, pick } = useLang();
  const [list] = useState(() => shuffle(cousins).slice(0, 10));
  const [i, setI] = useState(0);
  const [ans, setAns] = useState<boolean | null>(null);
  const [good, setGood] = useState(0);
  const c = list[i]; const ok = ans === c.same;
  const next = () => {
    if (i + 1 === list.length) return finish(`${good} of ${list.length} judged correctly.`, `${list.length} میں سے ${good} درست پہچانے۔`, 5);
    setI(i + 1); setAns(null);
  };
  return (
    <div>
      <Meter value={i} max={list.length} label={t("Progress", "پیش رفت")} />
      <div className="ask">
        <p>{t("In Urdu it means:", "اردو میں مطلب:")} <b>{pick(c.urdu)}</b></p>
        <h2 className="pair"><span lang="ur" dir="rtl">{c.urWord}</span><Ar className="huge">{c.ar}</Ar></h2>
        <Say text={c.ar} />
      </div>
      {ans === null && <div className="options two">
        {[true, false].map((v) => <button key={String(v)} type="button" onClick={() => { setAns(v); if (v === c.same) setGood(good + 1); }}>{v ? t("Same in Arabic", "عربی میں بھی یہی") : t("Different in Arabic", "عربی میں مختلف")}</button>)}
      </div>}
      <div className="feedback" aria-live="polite">
        {ans !== null && <><div><strong>{ok ? t("Right", "درست") : t("Not this one", "یہ درست نہیں")}</strong><p>{t("In Arabic it means:", "عربی میں مطلب:")} <b>{pick(c.arabic)}</b></p></div>
          <button type="button" className="go" autoFocus onClick={next}>{t("Continue", "آگے بڑھیں")}</button></>}
      </div>
    </div>
  );
}

function LetterSounds({ finish }: { finish: Finish }) {
  const { t, pick } = useLang();
  const [list] = useState(() => shuffle(letters).slice(0, 10).map((l) => ({ l, options: shuffle([l, ...shuffle(letters.filter((x) => x !== l)).slice(0, 3)]) })));
  const [i, setI] = useState(0);
  const [ans, setAns] = useState<string | null>(null);
  const [good, setGood] = useState(0);
  const { l, options } = list[i];
  const next = () => {
    if (i + 1 === list.length) return finish(`${good} of ${list.length} letters right.`, `${list.length} میں سے ${good} حروف درست۔`, 5);
    setI(i + 1); setAns(null);
  };
  return (
    <div>
      <Meter value={i} max={list.length} label={t("Progress", "پیش رفت")} />
      <div className="ask"><p>{t("Which sound is this?", "یہ کون سی آواز ہے؟")}</p><h2><Ar className="giant">{l.l}</Ar></h2></div>
      <div className="options">
        {options.map((o) => <button key={o.l} type="button" aria-disabled={ans !== null} className={ans === null ? "" : o === l ? "right" : ans === o.l ? "wrong" : "dim"}
          onClick={() => { if (ans !== null) return; setAns(o.l); if (o === l) setGood(good + 1); speak(l.ex); }}><b dir="ltr">{o.tr}</b></button>)}
      </div>
      <div className="feedback" aria-live="polite">
        {ans !== null && <><div><strong>{l.name}</strong><p>{pick(l.hint)}</p><p><Ar>{l.ex}</Ar> <Tr>{l.exTr}</Tr> {pick(l.exMean)}</p></div>
          <button type="button" className="go" autoFocus onClick={next}>{t("Continue", "آگے بڑھیں")}</button></>}
      </div>
    </div>
  );
}
