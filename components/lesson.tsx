"use client";
import Link from "next/link";
import { useState } from "react";
import type { Unit } from "@/content/types";
import { allPhrases, units } from "@/content/units";
import { scenes } from "@/content/scenes";
import { questions, type Question } from "@/lib/quiz";
import { useLang } from "@/lib/i18n";
import { finishUnit } from "@/lib/store";
import { speak, useVoice } from "@/lib/speech";
import { Band } from "./band";
import { Ar, Gloss, Meter, Say, Tr } from "./bits";
import { Quiz } from "./quiz";

export function Lesson({ unit }: { unit: Unit }) {
  const { t, pick } = useLang();
  const hasVoice = useVoice();
  const [i, setI] = useState(0);
  const [quiz, setQuiz] = useState<Question[] | null>(null);
  const [score, setScore] = useState<number | null>(null);
  const n = unit.phrases.length;
  const p = unit.phrases[i];
  const index = units.indexOf(unit) >= 0 ? units.indexOf(unit) : units.findIndex((u) => u.id === unit.id);
  const show = (to: number) => { setI(to); speak(unit.phrases[to].ar); };

  if (score !== null) {
    const after = units[index + 1]; const scene = scenes.find((s) => s.afterUnit === unit.id);
    return (
      <div className="narrow finish">
        <Band index={index} painted />
        <h1>{t("Band painted", "پٹی مکمل ہو گئی")}</h1>
        <p>{t(`${score} of ${n} right the first time. These phrases will come back in Review.`, `${n} میں سے ${score} پہلی بار میں درست۔ یہ جملے ”دہرائی“ میں دوبارہ آئیں گے۔`)}</p>
        <div className="row">
          {scene && <Link className="go" href={`/talk/${scene.id}`}>{t("Use them: ", "استعمال کریں: ")}{pick(scene.title)}</Link>}
          {after && <Link className={scene ? "quiet" : "go"} href={`/learn/${after.id}`}>{t("Next: ", "اگلا: ")}{pick(after.title)}</Link>}
          <Link className="quiet" href="/">{t("See your wall", "اپنی دیوار دیکھیں")}</Link>
        </div>
      </div>
    );
  }
  if (quiz) return <div className="narrow"><Quiz start={quiz} onDone={(s) => { finishUnit(unit.id); setScore(s); }} /></div>;
  return (
    <div className="narrow">
      <h1 className="small">{pick(unit.title)}</h1>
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
          : <button type="button" className="go" onClick={() => setQuiz(questions(unit.phrases, allPhrases, ["read", "recall", "listen"]))}>{t("Check what stuck", "دیکھیں کیا یاد رہا")}</button>}
      </div>
      <p className="hint">{hasVoice
        ? t("Your device's voice reads formal Arabic, so it may say q where Saudis say g. Trust the spelling under the Arabic.", "آپ کے آلے کی آواز فصیح عربی پڑھتی ہے، اس لیے ”گ“ کی جگہ ”ق“ سنائی دے سکتا ہے۔ عربی کے نیچے لکھے تلفظ پر بھروسا کریں۔")
        : t("No Arabic voice found on this device. Add one in your system's text-to-speech settings to hear the phrases.", "اس آلے پر عربی آواز نہیں ملی۔ جملے سننے کے لیے سسٹم کی ٹیکسٹ ٹو اسپیچ سیٹنگ میں عربی شامل کریں۔")}</p>
    </div>
  );
}
