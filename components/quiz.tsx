"use client";
import { useEffect, useRef, useState } from "react";
import type { Question } from "@/lib/quiz";
import { useLang } from "@/lib/i18n";
import { recordAnswer } from "@/lib/store";
import { speak, useVoice } from "@/lib/speech";
import { Ar, Gloss, Meter, Say, Tr } from "./bits";

/** Missed questions go to the back of the line until each one is answered right. */
export function Quiz({ start, onDone }: { start: Question[]; onDone: (firstTry: number) => void }) {
  const { t, lang, pick } = useLang();
  const hasVoice = useVoice();
  const [queue, setQueue] = useState(start);
  const [missed, setMissed] = useState<string[]>([]);
  const [chosen, setChosen] = useState<string | null>(null);
  const next = useRef<HTMLButtonElement>(null);
  const q = queue[0];
  const dir = q?.dir === "listen" && !hasVoice ? "read" : q?.dir;
  useEffect(() => { if (dir === "listen" && q) speak(q.phrase.ar); }, [q, dir]);
  useEffect(() => { if (chosen) next.current?.focus(); }, [chosen]);
  if (!q) return null;
  const right = chosen === q.phrase.id;

  function choose(id: string) {
    if (chosen) return;
    setChosen(id);
    const ok = id === q.phrase.id;
    if (!missed.includes(q.phrase.id)) recordAnswer(q.phrase.id, ok); // only the first try counts for review
    if (!ok) setMissed((m) => (m.includes(q.phrase.id) ? m : [...m, q.phrase.id]));
    if (dir !== "listen") speak(q.phrase.ar);
  }
  function advance() {
    const rest = right ? queue.slice(1) : [...queue.slice(1), q];
    setChosen(null);
    setQueue(rest);
    if (!rest.length) onDone(start.length - missed.length);
  }
  return (
    <section className="quiz">
      <Meter value={start.length - queue.length} max={start.length} label={t("Progress", "پیش رفت")} />
      <div className="ask">
        {dir === "read" && <><p>{t("What does this mean?", "اس کا مطلب کیا ہے؟")}</p><h2><Ar className="huge">{q.phrase.ar}</Ar></h2><Tr>{q.phrase.tr}</Tr></>}
        {dir === "recall" && <><p>{t("How do you say this?", "یہ عربی میں کیسے کہیں گے؟")}</p><h2 className="mean">{pick(q.phrase)}</h2></>}
        {dir === "listen" && <><p>{t("Listen. What did you hear?", "سنیں۔ کیا کہا گیا؟")}</p><div className="big-say"><Say text={q.phrase.ar} /></div></>}
      </div>
      <div className="options">
        {q.options.map((o) => (
          <button key={o.id} type="button" onClick={() => choose(o.id)} aria-disabled={Boolean(chosen)}
            className={!chosen ? "" : o.id === q.phrase.id ? "right" : o.id === chosen ? "wrong" : "dim"}>
            {dir === "recall" ? <><Ar>{o.ar}</Ar><Tr>{o.tr}</Tr></> : <span lang={lang} dir="auto">{pick(o)}</span>}
          </button>
        ))}
      </div>
      <div className="feedback" aria-live="polite">
        {chosen && <>
          <div>
            <strong>{right ? t("Right", "درست") : t("Not quite. It comes back later.", "یہ درست نہیں۔ دوبارہ آئے گا۔")}</strong>
            <p><Ar>{q.phrase.ar}</Ar> <Tr>{q.phrase.tr}</Tr></p><Gloss of={q.phrase} />
          </div>
          <button ref={next} type="button" className="go" onClick={advance}>{t("Continue", "آگے بڑھیں")}</button>
        </>}
      </div>
    </section>
  );
}
