import type { Pair } from "./types.ts";
// Words shared by Urdu and Arabic. `same` = the meaning carries over.
export type Cousin = { ar: string; urWord: string; same: boolean; arabic: Pair; urdu: Pair };
const c = (ar: string, urWord: string, same: boolean, aEn: string, aUr: string, uEn = aEn, uUr = aUr): Cousin =>
  ({ ar, urWord, same, arabic: { en: aEn, ur: aUr }, urdu: { en: uEn, ur: uUr } });
export const cousins: Cousin[] = [
  c("كتاب", "کتاب", true, "book", "کتاب"),
  c("غريب", "غریب", false, "strange", "عجیب", "poor", "مفلس"),
  c("وقت", "وقت", true, "time", "وقت"),
  c("رقم", "رقم", false, "number", "نمبر", "sum of money", "پیسے"),
  c("جواب", "جواب", true, "answer", "جواب"),
  c("جلوس", "جلوس", false, "sitting", "بیٹھنا", "procession", "ریلی"),
  c("موسم", "موسم", false, "season", "سیزن", "weather", "آب و ہوا کی کیفیت"),
  c("جديد", "جدید", true, "new", "نیا"),
  c("طبيعة", "طبیعت", false, "nature", "فطرت، قدرتی مناظر", "health or mood", "صحت یا مزاج"),
  c("سفر", "سفر", true, "travel", "سفر"),
  c("فرصة", "فرصت", false, "opportunity", "موقع", "free time", "فارغ وقت"),
  c("مسجد", "مسجد", true, "mosque", "مسجد"),
  c("أخبار", "اخبار", false, "news", "خبریں", "newspaper", "روزنامہ"),
  c("صبر", "صبر", true, "patience", "صبر"),
  c("تكليف", "تکلیف", false, "assignment, duty", "ذمہ داری سونپنا", "pain, trouble", "درد، پریشانی"),
  c("سؤال", "سوال", true, "question", "سوال"),
  c("شراب", "شراب", false, "a drink, any drink", "کوئی بھی مشروب", "alcohol", "نشہ آور مشروب"),
  c("دنيا", "دنیا", true, "world", "دنیا"),
];
