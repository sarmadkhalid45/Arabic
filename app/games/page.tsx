"use client";
import Link from "next/link";
import { games } from "@/components/game-list";
import { Ar } from "@/components/bits";
import { useLang } from "@/lib/i18n";
export default function Games() {
  const { t, pick } = useLang();
  return (
    <div>
      <h1>{t("Games", "کھیل")}</h1>
      <p className="lead">{t("Games use phrases from the lessons you've finished, plus the one you're on.", "کھیلوں میں آپ کے مکمل کیے ہوئے اور جاری سبق کے جملے آتے ہیں۔")}</p>
      <ul className="tiles">
        {games.map((g, i) => (
          <li key={g.id}><Link href={`/games/${g.id}`} className={`tile c${i}`}><Ar>{g.ar}</Ar><strong>{pick(g.title)}</strong><span>{pick(g.about)}</span></Link></li>
        ))}
      </ul>
    </div>
  );
}
