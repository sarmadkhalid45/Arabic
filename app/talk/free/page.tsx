"use client";
import Link from "next/link";
import { useEffect, useRef, useState } from "react";
import { LineView } from "@/components/bits";
import type { ChatError, Reply, topics } from "@/lib/chat";
import type { Pair } from "@/content/types";
import { useLang } from "@/lib/i18n";
import { addXp } from "@/lib/store";
import { speak } from "@/lib/speech";

type Topic = (typeof topics)[number];
type Msg = { role: "user"; text: string } | { role: "assistant"; reply: Reply };
const labels: Record<Topic, Pair> = {
  anything: { en: "Anything", ur: "کچھ بھی" }, cafe: { en: "In a café", ur: "کیفے میں" }, taxi: { en: "In a taxi", ur: "ٹیکسی میں" },
  souq: { en: "In the souq", ur: "بازار میں" }, office: { en: "At work", ur: "دفتر میں" }, family: { en: "Family", ur: "گھر والے" },
};
const errors: Record<ChatError, Pair> = {
  off: { en: "Free chat isn't switched on for this site yet.", ur: "اس سائٹ پر کھلی گفتگو ابھی فعال نہیں۔" },
  passcode: { en: "That passcode doesn't match. Check it and send again.", ur: "پاس کوڈ درست نہیں۔ دیکھ کر دوبارہ بھیجیں۔" },
  invalid: { en: "That message is too long, or empty. Shorten it and send again.", ur: "پیغام بہت لمبا یا خالی ہے۔ مختصر کر کے دوبارہ بھیجیں۔" },
  busy: { en: "Saad is busy. Wait a minute, then send again.", ur: "سعد مصروف ہے۔ ایک منٹ بعد دوبارہ بھیجیں۔" },
  declined: { en: "Saad can't answer that one. Try saying something else.", ur: "سعد اس کا جواب نہیں دے سکتا۔ کچھ اور کہیں۔" },
  failed: { en: "The reply didn't arrive. Send your message again.", ur: "جواب نہیں پہنچا۔ پیغام دوبارہ بھیجیں۔" },
};
const isError = (x: unknown): x is ChatError => typeof x === "string" && x in errors;

export default function Free() {
  const { t, pick } = useLang();
  const [enabled, setEnabled] = useState<boolean | null>(null);
  const [passcode, setPasscode] = useState("");
  const [topic, setTopic] = useState<Topic>("anything");
  const [log, setLog] = useState<Msg[]>([]);
  const [text, setText] = useState("");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState<ChatError | null>(null);
  const foot = useRef<HTMLDivElement>(null);
  useEffect(() => {
    let live = true;
    fetch("/api/chat").then((r) => r.json()).then((d) => live && setEnabled(Boolean(d.enabled))).catch(() => live && setEnabled(false));
    return () => { live = false; };
  }, []);
  useEffect(() => { if (log.length) foot.current?.scrollIntoView({ block: "end" }); }, [log.length, busy]);

  async function send(message: string) {
    const said = message.trim();
    if (!said || busy) return;
    const next: Msg[] = [...log, { role: "user", text: said }];
    setLog(next); setText(""); setBusy(true); setError(null);
    let problem: ChatError = "failed";
    try {
      // Keep the most recent turns, starting on a learner message.
      const messages = next.slice(-21).map((m) => ({ role: m.role, content: m.role === "user" ? m.text : m.reply.arabic.slice(0, 600) }));
      if (messages[0].role !== "user") messages.shift();
      const r = await fetch("/api/chat", { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify({ passcode, topic, messages }) });
      const data = await r.json();
      if (r.ok) { setLog([...next, { role: "assistant", reply: data }]); addXp(2); speak(data.arabic); setBusy(false); return; }
      if (isError(data.error)) problem = data.error;
    } catch { /* network failure: reported below */ }
    setLog(log); setText(said); setError(problem); setBusy(false);
  }
  const last = log.at(-1);
  if (enabled === false) return (
    <div className="narrow"><h1>{t("Free chat", "کھلی گفتگو")}</h1>
      <p className="lead">{t("Free chat isn't switched on for this site yet. The site owner can turn it on with the steps in the README. The guided conversations work without it.", "اس سائٹ پر کھلی گفتگو ابھی فعال نہیں۔ سائٹ کا مالک README میں دیے گئے مراحل سے اسے فعال کر سکتا ہے۔ باقی گفتگو اس کے بغیر بھی چلتی ہے۔")}</p>
      <Link className="go" href="/talk">{t("See guided conversations", "گفتگو کی فہرست دیکھیں")}</Link></div>
  );
  return (
    <div className="narrow">
      <h1>{t("Chat with Saad", "سعد سے بات کریں")}</h1>
      <p className="lead">{t("Saad is an AI partner who writes like someone from Riyadh. Use Arabic, Latin letters, Urdu or English. AI makes mistakes, so check anything important.", "سعد ایک اے آئی ساتھی ہے جو ریاض کے لہجے میں لکھتا ہے۔ عربی، رومن، اردو یا انگریزی میں لکھیں۔ اے آئی سے غلطی ہو سکتی ہے، اہم بات کی تصدیق کر لیں۔")}</p>
      {!log.length && <div className="setup">
        <label>{t("Passcode", "پاس کوڈ")}<input type="password" autoComplete="off" value={passcode} onChange={(e) => setPasscode(e.target.value)} /></label>
        <label>{t("Topic", "موضوع")}<select value={topic} onChange={(e) => setTopic(e.target.value as Topic)}>{(Object.keys(labels) as Topic[]).map((k) => <option key={k} value={k}>{pick(labels[k])}</option>)}</select></label>
      </div>}
      <div className="chat" aria-live="polite">
        {log.map((m, i) => m.role === "user"
          ? <div key={i} className="me"><p dir="auto" className="typed">{m.text}</p></div>
          : <div key={i} className="turn">
              {m.reply.correction && <div className="fix"><b>{t("More natural:", "زیادہ فطری:")}</b> <span className="ar" lang="ar" dir="rtl">{m.reply.correction.better}</span><p>{t(m.reply.correction.english, m.reply.correction.urdu)}</p></div>}
              <div className="them"><LineView line={{ ar: m.reply.arabic, tr: m.reply.transliteration, en: m.reply.english, ur: m.reply.urdu }} /></div>
            </div>)}
        {busy && <div className="them typing" role="status">{t("Saad is typing…", "سعد لکھ رہا ہے…")}</div>}
      </div>
      {last?.role === "assistant" && !busy && <div className="options one">
        {last.reply.suggestions.slice(0, 2).map((s, i) => <button key={i} type="button" onClick={() => send(s.arabic)}><LineText ar={s.arabic} tr={s.transliteration} mean={t(s.english, s.urdu)} /></button>)}
      </div>}
      {error && <p className="error" role="alert">{pick(errors[error])}</p>}
      <form className="compose" onSubmit={(e) => { e.preventDefault(); send(text); }}>
        <input dir="auto" value={text} maxLength={600} onChange={(e) => setText(e.target.value)} aria-label={t("Your message", "آپ کا پیغام")} placeholder={t("Try: hala, kayf ḥaalak?", "مثلاً: هلا، كيف حالك؟")} />
        <button className="go" disabled={busy || !text.trim() || !passcode || !enabled}>{t("Send", "بھیجیں")}</button>
      </form>
      {!passcode && !!enabled && <p className="hint">{t("Enter the passcode to start.", "شروع کرنے کے لیے پاس کوڈ لکھیں۔")}</p>}
      <div ref={foot} />
    </div>
  );
}
const LineText = ({ ar, tr, mean }: { ar: string; tr: string; mean: string }) => <><span className="ar" lang="ar" dir="rtl">{ar}</span><span className="tr" dir="ltr">{tr}</span><span dir="auto">{mean}</span></>;
