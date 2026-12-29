"use client";
import Link from "next/link";
import { useState } from "react";
import { allPhrases, phraseById } from "@/content/phrases";
import { ClientOnly } from "@/components/bits";
import { Quiz } from "@/components/quiz";
import { useLang } from "@/lib/i18n";
import { questions, type Question } from "@/lib/quiz";
import { dueIds } from "@/lib/srs";
import { useStore } from "@/lib/store";

function Review() {
  const { t } = useLang();
  const { cards } = useStore();
  const [now, setNow] = useState(() => Date.now());
  const [round, setRound] = useState<Question[] | null>(null);
  const due = dueIds(cards, now).flatMap((id) => phraseById.get(id) ?? []);
  const known = Object.keys(cards).length;
  if (round) return <div className="narrow"><Quiz start={round} onDone={() => { setNow(Date.now()); setRound(null); }} /></div>;
  return (
    <div className="narrow">
      <h1>{t("Review", "دہرائی")}</h1>
      {due.length ? <>
        <p className="lead">{t(`${due.length} of your ${known} phrases ${due.length === 1 ? "is" : "are"} ready to practise again.`, `آپ کے ${known} میں سے ${due.length} جملے دوبارہ مشق کے لیے تیار ہیں۔`)}</p>
        <button type="button" className="go" onClick={() => setRound(questions(due.slice(0, 12), allPhrases, ["recall", "read", "listen"]))}>{t("Start review", "دہرائی شروع کریں")}</button>
      </> : known ? <>
        <p className="lead">{t("Nothing is due. Phrases you get right come back after 1, 3, 7, 16, then 35 days.", "ابھی کچھ باقی نہیں۔ درست جملے 1، 3، 7، 16 اور پھر 35 دن بعد واپس آتے ہیں۔")}</p>
        <Link className="go" href="/games">{t("Play a game", "کوئی کھیل کھیلیں")}</Link>
      </> : <>
        <p className="lead">{t("Phrases you learn show up here just before you'd forget them. Finish a lesson to fill it.", "سیکھے ہوئے جملے بھولنے سے ذرا پہلے یہاں آتے ہیں۔ شروع کرنے کے لیے ایک سبق مکمل کریں۔")}</p>
        <Link className="go" href="/">{t("Go to lessons", "اسباق پر جائیں")}</Link>
      </>}
    </div>
  );
}
export default function Page() { return <ClientOnly>{() => <Review />}</ClientOnly>; }
