"use client";
import type { Line, Pair } from "@/content/types";
import { useLang } from "@/lib/i18n";
import { useMounted } from "@/lib/store";
import { speak, useVoice } from "@/lib/speech";

export const Ar = ({ children, className = "" }: { children: React.ReactNode; className?: string }) =>
  <span lang="ar" dir="rtl" className={`ar ${className}`}>{children}</span>;
export const Tr = ({ children }: { children: React.ReactNode }) => <span lang="ar-Latn" dir="ltr" className="tr">{children}</span>;

export function Say({ text }: { text: string }) {
  const has = useVoice(); const { t } = useLang();
  if (!has) return null;
  return (
    <button type="button" className="say" onClick={() => speak(text)} aria-label={t("Play sound", "آواز سنیں")}>
      <svg viewBox="0 0 24 24" width="22" height="22" aria-hidden="true"><path d="M4 9v6h4l5 4V5L8 9z" fill="currentColor" /><path d="M16 8.5a5 5 0 0 1 0 7M18.5 6a8.5 8.5 0 0 1 0 12" fill="none" stroke="currentColor" strokeWidth="2" strokeLinecap="round" /></svg>
    </button>
  );
}
/** Meaning in the learner's language first, the other one beneath it. */
export function Gloss({ of }: { of: Pair }) {
  const { lang, other } = useLang();
  return (
    <span className="gloss">
      <span lang={lang} dir="auto">{of[lang]}</span>
      <span lang={other} dir="auto" className="second">{of[other]}</span>
    </span>
  );
}
export const LineView = ({ line, meaning = true }: { line: Line; meaning?: boolean }) => (
  <div className="line">
    <div className="line-ar"><Ar>{line.ar}</Ar><Say text={line.ar} /></div>
    <Tr>{line.tr}</Tr>
    {meaning && <Gloss of={line} />}
  </div>
);
export function Meter({ value, max, label }: { value: number; max: number; label: string }) {
  return (
    <div className="meter" role="progressbar" aria-label={label} aria-valuemin={0} aria-valuemax={max} aria-valuenow={value}>
      {Array.from({ length: max }, (_, i) => <i key={i} className={i < value ? "on" : ""} />)}
    </div>
  );
}
export function ClientOnly({ children }: { children: () => React.ReactNode }) {
  return useMounted() ? <>{children()}</> : <div className="wait" aria-busy="true" />;
}
