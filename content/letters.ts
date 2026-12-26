import type { Pair } from "./types.ts";
// `group`: how an Urdu reader should treat the letter.
export type Letter = { l: string; name: string; tr: string; hint: Pair; ex: string; exTr: string; exMean: Pair; changed: boolean };
const x = (l: string, name: string, tr: string, en: string, ur: string, ex: string, exTr: string, mEn: string, mUr: string, changed = false): Letter =>
  ({ l, name, tr, hint: { en, ur }, ex, exTr, exMean: { en: mEn, ur: mUr }, changed });
export const letters: Letter[] = [
  x("ا", "alif", "aa", "Long a, as in father.", "لمبا آ۔", "أنا", "ana", "I", "میں"),
  x("ب", "baa", "b", "As in bed. It also stands in for p.", "ب، اور ”پ“ کی جگہ بھی یہی۔", "باب", "baab", "door", "دروازہ"),
  x("ت", "taa", "t", "A light t, tongue on the teeth.", "اردو والا ت۔", "تمر", "tamr", "dates", "کھجور"),
  x("ث", "thaa", "th", "As in think.", "”س“ نہیں! زبان دانتوں کے بیچ، انگریزی think والا th۔", "ثلاثة", "thalaatha", "three", "تین", true),
  x("ج", "jeem", "j", "As in jam.", "اردو والا ج۔", "جوال", "jawwaal", "mobile phone", "موبائل فون"),
  x("ح", "ḥaa", "ḥ", "A breathy h from the throat, like fogging a mirror.", "”ہ“ نہیں، حلق سے نکلنے والی سانس، جیسے شیشے پر بھاپ ڈالتے ہیں۔", "حليب", "ḥaleeb", "milk", "دودھ", true),
  x("خ", "khaa", "kh", "As in Scottish loch.", "اردو والا خ۔", "خبز", "khubz", "bread", "روٹی"),
  x("د", "daal", "d", "A light d, tongue on the teeth.", "اردو والا د۔", "دكتور", "duktoor", "doctor", "ڈاکٹر"),
  x("ذ", "dhaal", "dh", "As in this.", "”ز“ نہیں! انگریزی this والا th۔", "هذا", "haadha", "this", "یہ", true),
  x("ر", "raa", "r", "A tapped r, as in Spanish pero.", "اردو والا ر۔", "رز", "ruzz", "rice", "چاول"),
  x("ز", "zaay", "z", "As in zoo.", "اردو والا ز۔", "زحمة", "zaḥma", "traffic", "رش"),
  x("س", "seen", "s", "As in sun.", "اردو والا س۔", "سيارة", "sayyaara", "car", "گاڑی"),
  x("ش", "sheen", "sh", "As in shop.", "اردو والا ش۔", "شاي", "shaay", "tea", "چائے"),
  x("ص", "ṣaad", "ṣ", "A heavy s: drop the back of the tongue. It darkens the vowel.", "بھاری س: زبان کا پچھلا حصہ اوپر، آواز موٹی۔", "صباح", "ṣabaaḥ", "morning", "صبح", true),
  x("ض", "ḍaad", "ḍ", "A heavy d. Many Saudis say it like ظ.", "”ز“ نہیں، بھاری د۔ بہت سے سعودی اسے ظ کی طرح بولتے ہیں۔", "الرياض", "ar-riyaaḍ", "Riyadh", "ریاض", true),
  x("ط", "ṭaa", "ṭ", "A heavy t.", "”ت“ سے موٹی، بھاری آواز۔", "مطار", "maṭaar", "airport", "ہوائی اڈہ", true),
  x("ظ", "ẓaa", "ẓ", "A heavy version of the th in this.", "”ز“ نہیں، بھاری ذ، زبان دانتوں کے بیچ۔", "ظهر", "ẓuhr", "noon", "دوپہر", true),
  x("ع", "ʿayn", "ʿ", "A squeeze deep in the throat. No English match.", "”الف“ نہیں، حلق کو بھینچ کر آواز نکالیں۔", "عربي", "ʿarabi", "Arabic", "عربی", true),
  x("غ", "ghayn", "gh", "Like a French r.", "اردو والا غ۔", "غالي", "ghaali", "expensive", "مہنگا"),
  x("ف", "faa", "f", "As in fan.", "اردو والا ف۔", "فندق", "fundug", "hotel", "ہوٹل"),
  x("ق", "gaaf", "g", "Formal Arabic says q. Everyday Saudi says g, as in go.", "فصیح میں ق، مگر سعودی بول چال میں ”گ“۔", "قهوة", "gahwa", "coffee", "کافی", true),
  x("ك", "kaaf", "k", "As in kite.", "اردو والا ک۔", "كم", "kam", "how many", "کتنے"),
  x("ل", "laam", "l", "As in leaf.", "اردو والا ل۔", "لا", "laa", "no", "نہیں"),
  x("م", "meem", "m", "As in moon.", "اردو والا م۔", "موية", "moya", "water", "پانی"),
  x("ن", "noon", "n", "As in net.", "اردو والا ن۔", "نعم", "naʿam", "yes (formal)", "جی ہاں (رسمی)"),
  x("ه", "haa", "h", "As in hat.", "اردو والی ہ۔", "هنا", "hina", "here", "یہاں"),
  x("و", "waaw", "w / oo", "W as in wet, or a long oo.", "”و“ نہیں بلکہ ہونٹ گول کر کے w، یا لمبا اُو۔", "وين", "wayn", "where", "کہاں", true),
  x("ي", "yaa", "y / ee", "Y as in yes, or a long ee.", "اردو والی ی۔", "يمين", "yameen", "right", "دائیں"),
];
const nonJoining = new Set(["ا", "د", "ذ", "ر", "ز", "و"]);
export function forms(l: string) {
  const joins = !nonJoining.has(l);
  return { start: joins ? l + "ـ" : l, middle: joins ? "ـ" + l + "ـ" : "ـ" + l, end: "ـ" + l, joins };
}
