"use client";
import Link from "next/link";
import { useEffect, useRef, useState } from "react";
import type { Choice, Scene } from "@/content/types";
import { shuffle } from "@/lib/quiz";
import { useLang } from "@/lib/i18n";
import { finishScene } from "@/lib/store";
import { speak } from "@/lib/speech";
import { Ar, LineView, Tr } from "./bits";

export function ScenePlay({ scene }: { scene: Scene }) {
  const { t, pick } = useLang();
  const [said, setSaid] = useState<Choice[]>([]);
  const [order, setOrder] = useState<Choice[] | null>(null);
  const [tried, setTried] = useState<Choice[]>([]);
  const [slips, setSlips] = useState(0);
  const [meaning, setMeaning] = useState(true);
  const foot = useRef<HTMLDivElement>(null);
  const turn = scene.turns[said.length];
  const over = !turn;
  useEffect(() => { if (order) foot.current?.scrollIntoView({ block: "end", behavior: matchMedia("(prefers-reduced-motion: reduce)").matches ? "auto" : "smooth" }); }, [order, said.length]);

  const begin = () => { setSaid([]); setTried([]); setSlips(0); setOrder(shuffle(scene.turns[0].choices)); speak(scene.turns[0].npc.ar); };
  function choose(c: Choice) {
    if (!c.ok) { setTried([...tried, c]); setSlips(slips + 1); return; }
    const n = said.length + 1; const following = scene.turns[n];
    setSaid([...said, c]); setTried([]);
    speak((following?.npc ?? scene.end).ar);
    if (following) setOrder(shuffle(following.choices)); else finishScene(scene.id);
  }
  if (!order) return (
    <div className="narrow">
      <h1>{pick(scene.title)}</h1>
      <p className="lead">{pick(scene.who)}{t(", ", "، ")}{pick(scene.place)}</p>
      <p>{t("Read what they say, check your goal, and choose your reply. A wrong reply costs nothing: you'll see why, then try again.", "ان کی بات پڑھیں، اپنا مقصد دیکھیں اور جواب چنیں۔ غلط جواب پر وجہ بتائی جائے گی، پھر دوبارہ کوشش کریں۔")}</p>
      <button type="button" className="go" onClick={begin}>{t("Start talking", "بات شروع کریں")}</button>
    </div>
  );
  const why = tried.at(-1);
  return (
    <div className="narrow">
      <div className="row between"><h1 className="small">{pick(scene.title)}</h1>
        <label className="check"><input type="checkbox" checked={meaning} onChange={(e) => setMeaning(e.target.checked)} />{t("Show meanings", "مطلب دکھائیں")}</label></div>
      <div className="chat" aria-live="polite">
        {scene.turns.slice(0, said.length + 1).map((x, i) => (
          <div key={i} className="turn">
            <div className="them"><LineView line={x.npc} meaning={meaning} /></div>
            {said[i] && <div className="me"><LineView line={said[i]} meaning={meaning} /><p className="note">{pick(said[i].why)}</p></div>}
          </div>
        ))}
        {over && <div className="them"><LineView line={scene.end} meaning={meaning} /></div>}
      </div>
      {!over ? <div className="reply">
        <p className="goal"><b>{t("Your goal:", "آپ کا مقصد:")}</b> {pick(turn.task)}</p>
        <div className="options one">
          {order.map((c) => { const no = tried.includes(c); return (
            <button key={c.ar} type="button" disabled={no} className={no ? "wrong" : ""} onClick={() => choose(c)}><Ar>{c.ar}</Ar><Tr>{c.tr}</Tr>{no && <span dir="auto">{pick(c)}</span>}</button>
          ); })}
        </div>
        <p className="why" aria-live="polite">{why && pick(why.why)}</p>
      </div> : <div className="reply">
        <p className="lead">{slips ? t(`You made it through, with ${slips} wrong ${slips === 1 ? "turn" : "turns"}. Try it again without meanings.`, `گفتگو مکمل، ${slips} غلط جواب کے ساتھ۔ اب مطلب چھپا کر دوبارہ کوشش کریں۔`) : t("A whole conversation without a slip.", "پوری گفتگو، ایک بھی غلطی نہیں۔")}</p>
        <div className="row"><Link className="go" href="/talk">{t("Another conversation", "ایک اور گفتگو")}</Link>
          <button type="button" className="quiet" onClick={begin}>{t("Do it again", "دوبارہ کریں")}</button></div>
      </div>}
      <div ref={foot} />
    </div>
  );
}
