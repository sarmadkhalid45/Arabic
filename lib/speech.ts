"use client";
import { useSyncExternalStore } from "react";
const synth = () => (typeof window !== "undefined" && "speechSynthesis" in window ? window.speechSynthesis : null);
function voice() {
  const all = synth()?.getVoices().filter((v) => v.lang.toLowerCase().startsWith("ar")) ?? [];
  return all.find((v) => v.lang.replace("_", "-").toLowerCase() === "ar-sa") ?? all[0];
}
export function speak(text: string, rate = 0.85) {
  const s = synth(); const v = voice();
  if (!s || !v) return;
  s.cancel();
  const u = new SpeechSynthesisUtterance(text);
  u.voice = v; u.lang = v.lang; u.rate = rate;
  s.speak(u);
}
const subscribe = (cb: () => void) => {
  const s = synth();
  s?.addEventListener?.("voiceschanged", cb);
  return () => s?.removeEventListener?.("voiceschanged", cb);
};
/** True once this device has an Arabic voice installed. */
export const useVoice = () => useSyncExternalStore(subscribe, () => Boolean(voice()), () => false);
