"use client";
import Link from "next/link";
import { scenes } from "@/content/scenes";
import { units } from "@/content/units";
import { useLang } from "@/lib/i18n";
import { useStore } from "@/lib/store";
export default function Talk() {
  const { t, pick } = useLang();
  const s = useStore();
  return (
    <div>
      <h1>{t("Conversations", "گفتگو")}</h1>
      <p className="lead">{t("Pick a situation. They speak Saudi Arabic, you choose what to say back.", "کوئی موقع چنیں۔ وہ سعودی عربی بولیں گے، جواب آپ چنیں گے۔")}</p>
      <ul className="scenes">
        {scenes.map((x) => (
          <li key={x.id}><Link href={`/talk/${x.id}`}>
            <strong>{pick(x.title)}</strong><span>{pick(x.who)}{t(", ", "، ")}{pick(x.place)}</span>
            <span className="second">{s.scenes[x.id] ? t("Done", "مکمل") : t("Uses lesson: ", "متعلقہ سبق: ") + pick(units.find((u) => u.id === x.afterUnit)!.title)}</span>
          </Link></li>
        ))}
        <li><Link className="free" href="/talk/free">
          <strong>{t("Free chat", "کھلی گفتگو")}</strong><span>{t("Type anything to an AI partner and get your Arabic corrected.", "اے آئی ساتھی کو کچھ بھی لکھیں اور اپنی عربی کی اصلاح پائیں۔")}</span>
        </Link></li>
      </ul>
    </div>
  );
}
