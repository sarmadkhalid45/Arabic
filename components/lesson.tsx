"use client";
import Link from "next/link";
import { useState } from "react";
import type { Unit } from "@/content/types";
import { units } from "@/content/units";
import { scenes } from "@/content/scenes";
import { useLang } from "@/lib/i18n";
import { finishUnit } from "@/lib/store";
import { Band } from "./band";
import { Deck } from "./deck";

export function Lesson({ unit }: { unit: Unit }) {
  const { t, pick } = useLang();
  const [score, setScore] = useState<number | null>(null);
  const n = unit.phrases.length;
  const index = units.indexOf(unit) >= 0 ? units.indexOf(unit) : units.findIndex((u) => u.id === unit.id);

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
  return <Deck title={pick(unit.title)} phrases={unit.phrases} onDone={(s) => { finishUnit(unit.id); setScore(s); }} />;
}
