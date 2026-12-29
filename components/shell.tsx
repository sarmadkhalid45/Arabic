"use client";
import Link from "next/link";
import { usePathname } from "next/navigation";
import { useEffect } from "react";
import { liveStreak, setLang, useMounted, useStore } from "@/lib/store";
import { useLang } from "@/lib/i18n";

export function Shell({ children }: { children: React.ReactNode }) {
  const path = usePathname();
  const s = useStore();
  const { lang, t } = useLang();
  const mounted = useMounted();
  useEffect(() => {
    document.documentElement.lang = lang;
    document.documentElement.dir = lang === "ur" ? "rtl" : "ltr";
  }, [lang]);
  const links = [
    { href: "/", label: t("Lessons", "اسباق"), on: path === "/" || path.startsWith("/learn") },
    { href: "/letters", label: t("Letters", "حروف"), on: path.startsWith("/letters") },
    { href: "/travel", label: t("Travel", "سفر"), on: path.startsWith("/travel") },
    { href: "/games", label: t("Games", "کھیل"), on: path.startsWith("/games") },
    { href: "/talk", label: t("Talk", "گفتگو"), on: path.startsWith("/talk") },
    { href: "/review", label: t("Review", "دہرائی"), on: path.startsWith("/review") },
  ];
  const streak = mounted ? liveStreak(s) : 0;
  return (
    <>
      <a className="skip" href="#main">{t("Skip to content", "مواد پر جائیں")}</a>
      <header className="top">
        <Link href="/" className="brand" aria-label="Hala"><span lang="ar" dir="rtl">هلا</span></Link>
        <nav className="nav" aria-label={t("Main", "مرکزی")}>
          {links.map((l) => <Link key={l.href} href={l.href} aria-current={l.on ? "page" : undefined}>{l.label}</Link>)}
        </nav>
        <p className="tally">
          {mounted && s.xp > 0 && <><span>{t(`${s.xp} points`, `${s.xp} پوائنٹس`)}</span>
            {streak > 0 && <span>{t(`${streak}-day streak`, `${streak} دن مسلسل`)}</span>}</>}
        </p>
        <div className="langs" role="group" aria-label="Language / زبان">
          <button type="button" lang="en" aria-pressed={lang === "en"} onClick={() => setLang("en")}>English</button>
          <button type="button" lang="ur" aria-pressed={lang === "ur"} onClick={() => setLang("ur")}>اردو</button>
        </div>
      </header>
      <main id="main">{children}</main>
    </>
  );
}
