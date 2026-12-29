"use client";
import Link from "next/link";
import { units } from "@/content/units";
import { Ar } from "@/components/bits";
import { Band } from "@/components/band";
import { useLang } from "@/lib/i18n";
import { useStore } from "@/lib/store";

export default function Home() {
  const { t, pick } = useLang();
  const s = useStore();
  const done = units.filter((u) => s.units[u.id]).length;
  const next = units.find((u) => !s.units[u.id]);
  return (
    <div className="home">
      <section className="intro">
        <h1>{t("Speak Saudi Arabic, starting from zero", "سعودی عربی بولیں، بالکل شروع سے")}</h1>
        <p>{t(
          "The Arabic people use in Riyadh cafés, Jeddah taxis and offices, explained in English and Urdu.",
          "وہ عربی جو ریاض کے کیفوں، جدہ کی ٹیکسیوں اور دفتروں میں بولی جاتی ہے، اردو اور انگریزی میں سمجھائی گئی۔")}</p>
        <p className="free-note">{t("Every lesson is free. No sign-up.", "ہر سبق مفت ہے۔ اکاؤنٹ کی ضرورت نہیں۔")}</p>
        <div className="row">
          {next
            ? <Link className="go" href={`/learn/${next.id}`}>{done ? t("Continue: ", "جاری رکھیں: ") : t("Start: ", "شروع کریں: ")}{pick(next.title)}</Link>
            : <Link className="go" href="/talk">{t("Practise in conversation", "گفتگو کی مشق کریں")}</Link>}
          <Link className="quiet" href="/letters">{t("New to the script? See the letters", "حروف کا تلفظ دیکھیں")}</Link>
          <Link className="quiet" href="/travel">{t("Travel the 13 regions", "13 خطوں کی سیر کریں")}</Link>
        </div>
      </section>
      <section className="wall" aria-label={t("Lessons", "اسباق")}>
        <p className="wall-note">{t(
          `Each lesson paints one band of your wall, in the style of Asir's Al-Qatt murals. ${done} of ${units.length} painted.`,
          `ہر سبق آپ کی دیوار کی ایک پٹی رنگتا ہے، عسیر کے فنِ ”القط“ کے انداز میں۔ ${units.length} میں سے ${done} مکمل۔`)}</p>
        <ol>
          {units.map((u, i) => {
            const painted = Boolean(s.units[u.id]);
            return (
              <li key={u.id}>
                <Link href={`/learn/${u.id}`}>
                  <Band index={i} painted={painted} />
                  <span className="wall-row">
                    <span className="wall-text"><strong>{pick(u.title)}</strong><span>{pick(u.aim)}</span></span>
                    <Ar>{u.ar}</Ar>
                  </span>
                  {painted && <span className="sr">{t("Completed", "مکمل")}</span>}
                </Link>
              </li>
            );
          })}
        </ol>
      </section>
    </div>
  );
}
