"use client";
import Link from "next/link";
import { useState } from "react";
import type { Region } from "@/content/types";
import { regions } from "@/content/regions";
import { useLang } from "@/lib/i18n";
import { finishStop, useStore } from "@/lib/store";
import { Ar } from "./bits";
import { Deck } from "./deck";

export function Stop({ region }: { region: Region }) {
  const { t, pick } = useLang();
  const { stops } = useStore();
  const [started, setStarted] = useState(false);
  const [score, setScore] = useState<number | null>(null);
  const n = region.phrases.length;

  if (score !== null) {
    const next = regions.find((r) => !stops[r.id]);
    return (
      <div className="narrow finish">
        <div className="stamp" aria-hidden="true"><Ar>{region.ar}</Ar><span>{pick(region.name)}</span></div>
        <h1>{t("Passport stamped", "پاسپورٹ پر مہر لگ گئی")}</h1>
        <p>{t(`${score} of ${n} right the first time. These phrases will come back in Review.`, `${n} میں سے ${score} پہلی بار میں درست۔ یہ جملے ”دہرائی“ میں دوبارہ آئیں گے۔`)}</p>
        <div className="row">
          {next && <Link className="go" href={`/travel/${next.id}`}>{t("Next stop: ", "اگلا پڑاؤ: ")}{pick(next.name)}</Link>}
          <Link className={next ? "quiet" : "go"} href="/travel">{t("See the map", "نقشہ دیکھیں")}</Link>
        </div>
      </div>
    );
  }
  if (started) return <Deck title={pick(region.name)} phrases={region.phrases} onDone={(s) => { finishStop(region.id); setScore(s); }} />;
  return (
    <div className="narrow">
      <Link href="/travel">{t("Back to the map", "نقشے پر واپس")}</Link>
      <article className="story">
        <Ar>{region.ar}</Ar>
        <p className="second">{pick(region.name)}</p>
        <h1>{pick(region.place)}</h1>
        <p>{pick(region.story)}</p>
      </article>
      <button type="button" className="go" onClick={() => setStarted(true)}>{t(`Learn ${n} phrases`, `${n} جملے سیکھیں`)}</button>
    </div>
  );
}
