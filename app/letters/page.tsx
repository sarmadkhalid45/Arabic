"use client";
import { useState } from "react";
import { forms, letters } from "@/content/letters";
import { Ar, Say, Tr } from "@/components/bits";
import { useLang } from "@/lib/i18n";

export default function Letters() {
  const { t, pick } = useLang();
  const [only, setOnly] = useState(false);
  const [open, setOpen] = useState(letters[20]);
  const f = forms(open.l);
  return (
    <div>
      <h1>{t("The 28 letters", "اٹھائیس حروف")}</h1>
      <p className="lead">{t(
        "Arabic reads right to left, and letters change shape as they join. If you read Urdu, you know the shapes already. The marked ones sound different.",
        "شکلیں آپ پہلے سے جانتے ہیں۔ فرق آواز کا ہے: نشان زدہ حروف عربی میں اردو سے مختلف بولے جاتے ہیں۔")}</p>
      <label className="check"><input type="checkbox" checked={only} onChange={(e) => setOnly(e.target.checked)} />
        {t("Only letters that sound different from Urdu", "صرف وہ حروف جن کی آواز اردو سے مختلف ہے")}</label>
      <div className="letters">
        <section className="letter-info" aria-live="polite">
          <Ar className="giant">{open.l}</Ar>
          <h2>{open.name} <Tr>{open.tr}</Tr></h2>
          <p>{pick(open.hint)}</p>
          <dl className="forms">
            <div><dt>{t("Start", "شروع")}</dt><dd><Ar>{f.start}</Ar></dd></div>
            <div><dt>{t("Middle", "درمیان")}</dt><dd><Ar>{f.middle}</Ar></dd></div>
            <div><dt>{t("End", "آخر")}</dt><dd><Ar>{f.end}</Ar></dd></div>
          </dl>
          {!f.joins && <p className="second">{t("Never joins the letter after it.", "اگلے حرف سے کبھی نہیں جڑتا۔")}</p>}
          <div className="example"><Ar>{open.ex}</Ar><Tr>{open.exTr}</Tr><span>{pick(open.exMean)}</span><Say text={open.ex} /></div>
        </section>
        <div className="letter-grid" dir="rtl">
          {letters.filter((x) => !only || x.changed).map((x) => (
            <button key={x.l} type="button" aria-pressed={x.l === open.l} aria-label={x.name} className={x.changed ? "changed" : ""} onClick={() => setOpen(x)}>
              <Ar>{x.l}</Ar><span dir="ltr">{x.tr}</span>
            </button>
          ))}
        </div>
      </div>
    </div>
  );
}
