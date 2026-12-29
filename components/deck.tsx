"use client";
import { useState } from "react";
import type { Phrase } from "@/content/types";
import { allPhrases } from "@/content/phrases";
import { questions, type Question } from "@/lib/quiz";
import { useLang } from "@/lib/i18n";
import { speak, useVoice } from "@/lib/speech";
import { Ar, Gloss, Meter, Say, Tr } from "./bits";
import { Quiz } from "./quiz";

/** Phrase cards one at a time, then a check on all of them. */
export function Deck({ title, phrases, onDone }: { title: string; phrases: Phrase[]; onDone: (firstTry: number) => void }) {
  const { t, pick } = useLang();
  const hasVoice = useVoice();
  const [i, setI] = useState(0);
  const [quiz, setQuiz] = useState<Question[] | null>(null);
  const n = phrases.length;
  const p = phrases[i];
  const show = (to: number) => { setI(to); speak(phrases[to].ar); };
  if (quiz) return <div className="narrow"><Quiz start={quiz} onDone={onDone} /></div>;
  return (
    <div className="narrow">
      <h1 className="small">{title}</h1>
      <Meter value={i + 1} max={n} label={t("Phrases", "جملے")} />
      <article className="card" key={p.id}>
        <h2><Ar className="huge">{p.ar}</Ar></h2>
        <div className="card-say"><Tr>{p.tr}</Tr><Say text={p.ar} /></div>
        <Gloss of={p} />
        {p.note && <p className="note">{pick(p.note)}</p>}
      </article>
      <div className="row between">
        <button type="button" className="quiet" disabled={i === 0} onClick={() => show(i - 1)}>{t("Back", "پیچھے")}</button>
        {i < n - 1
          ? <button type="button" className="go" onClick={() => show(i + 1)}>{t("Next phrase", "اگلا جملہ")}</button>
          : <button type="button" className="go" onClick={() => setQuiz(questions(phrases, allPhrases, ["read", "recall", "listen"]))}>{t("Check what stuck", "دیکھیں کیا یاد رہا")}</button>}
      </div>
      <p className="hint">{hasVoice
        ? t("Your device's voice reads formal Arabic, so it may say q where Saudis say g. Trust the spelling under the Arabic.", "آپ کے آلے کی آواز فصیح عربی پڑھتی ہے، اس لیے ”گ“ کی جگہ ”ق“ سنائی دے سکتا ہے۔ عربی کے نیچے لکھے تلفظ پر بھروسا کریں۔")
        : t("No Arabic voice found on this device. Add one in your system's text-to-speech settings to hear the phrases.", "اس آلے پر عربی آواز نہیں ملی۔ جملے سننے کے لیے سسٹم کی ٹیکسٹ ٹو اسپیچ سیٹنگ میں عربی شامل کریں۔")}</p>
    </div>
  );
}
