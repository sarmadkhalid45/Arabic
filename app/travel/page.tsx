"use client";
import Link from "next/link";
import { Ar } from "@/components/bits";
import { regions } from "@/content/regions";
import { useLang } from "@/lib/i18n";
import { useStore } from "@/lib/store";

// Tab order follows the map, top left to bottom right.
const onMap = [...regions].sort((a, b) => a.at[1] - b.at[1] || a.at[0] - b.at[0]);

export default function Travel() {
  const { t, pick, lang } = useLang();
  const { stops } = useStore();
  const n = regions.filter((r) => stops[r.id]).length;
  const next = regions.find((r) => !stops[r.id]);
  return (
    <div>
      <h1>{t("Travel Saudi Arabia", "سعودی عرب کی سیر")}</h1>
      <p className="lead">{t(
        "Visit all 13 regions in any order. Each stop has a short story, four phrases and a stamp for your passport.",
        "تمام 13 خطے کسی بھی ترتیب سے دیکھیں۔ ہر پڑاؤ پر ایک مختصر کہانی، چار جملے اور آپ کے پاسپورٹ کی مہر ہے۔")}</p>
      <div className="row">
        {next
          ? <Link className="go" href={`/travel/${next.id}`}>{n ? t("Next stop: ", "اگلا پڑاؤ: ") : t("Start in ", "یہاں سے شروع کریں: ")}{pick(next.name)}</Link>
          : <Link className="go" href="/review">{t("Review your phrases", "اپنے جملے دہرائیں")}</Link>}
        <span>{next ? t(`${n} of 13 stamps`, `13 میں سے ${n} مہریں`) : t("All 13 stamps collected", "تمام 13 مہریں مکمل")}</span>
      </div>
      <ul className="map">
        {onMap.map((r) => (
          <li key={r.id} style={{ gridColumn: r.at[0], gridRow: r.at[1] }}>
            <Link href={`/travel/${r.id}`} className={stops[r.id] ? "stamped" : r === next ? "upnext" : ""}>
              <Ar>{r.ar}</Ar>
              <strong lang={lang} dir="auto">{pick(r.name)}</strong>
              {stops[r.id] && <small lang={lang}>{t("Stamped", "مہر لگ گئی")}</small>}
            </Link>
          </li>
        ))}
      </ul>
      <p className="hint">{t("Tiles show roughly where each region is, not its real size or borders.", "خانے ہر خطے کی اندازاً جگہ دکھاتے ہیں، اصل رقبہ یا سرحدیں نہیں۔")}</p>
    </div>
  );
}
