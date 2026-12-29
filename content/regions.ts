import type { Pair, Phrase, Region } from "./types.ts";

const p = (id: string, ar: string, tr: string, en: string, ur: string, noteEn?: string, noteUr?: string): Phrase => ({
  id, ar, tr, en, ur, ...(noteEn && noteUr ? { note: { en: noteEn, ur: noteUr } } : {}),
});
const b = (en: string, ur: string): Pair => ({ en, ur });

/** In travel order. `at` is [column, row] on the tile map: roughly where the region sits, not its real shape. */
export const regions: Region[] = [
  {
    id: "riyadh", ar: "الرياض", name: b("Riyadh", "ریاض"), at: [3, 3],
    place: b("The mud-brick city of Diriyah", "درعیہ کا کچی اینٹوں کا شہر"),
    story: b("On the edge of today's capital stands At-Turaif, the mud-brick quarter where the first Saudi state had its seat in the 1700s. It has been a World Heritage Site since 2010.", "آج کے دارالحکومت کے کنارے الطریف ہے، کچی اینٹوں کا وہ محلہ جو اٹھارہویں صدی میں پہلی سعودی ریاست کا مرکز تھا۔ یہ 2010 سے عالمی ورثہ ہے۔"),
    phrases: [
      p("ri1", "وين الدرعية؟", "wayn ad-dirʿiyya?", "Where is Diriyah?", "درعیہ کہاں ہے؟"),
      p("ri2", "أبغى تذكرتين", "abgha tadhkartayn", "I want two tickets", "مجھے دو ٹکٹ چاہییں", "The ending -ayn means two of something, so no number is needed.", "آخر میں ”ین“ کا مطلب ہے دو، اس لیے الگ عدد کی ضرورت نہیں۔"),
      p("ri3", "ممكن أصور؟", "mumkin aṣawwir?", "May I take photos?", "کیا میں تصویر لے سکتا ہوں؟", "Always ask before photographing people.", "لوگوں کی تصویر لینے سے پہلے ہمیشہ پوچھیں۔"),
      p("ri4", "المكان حلو", "al-makaan ḥilu", "The place is beautiful", "جگہ خوبصورت ہے", "Ḥilu is literally “sweet”.", "”حلو“ کا لفظی مطلب ہے میٹھا۔"),
    ],
  },
  {
    id: "qassim", ar: "القصيم", name: b("Qassim", "قصیم"), at: [3, 2],
    place: b("Buraydah's date market", "بریدہ کی کھجور منڈی"),
    story: b("In late summer, trucks loaded with fresh dates fill Buraydah before sunrise and whole harvests are sold by auction. Sukkari, soft and golden, is the local favourite.", "گرمیوں کے آخر میں سورج نکلنے سے پہلے تازہ کھجوروں سے لدے ٹرک بریدہ پہنچتے ہیں اور فصلیں نیلام ہوتی ہیں۔ نرم، سنہری ”سکری“ یہاں کی پسندیدہ کھجور ہے۔"),
    phrases: [
      p("qa1", "تمر", "tamr", "Dates", "کھجوریں"),
      p("qa2", "كم الكيلو؟", "kam al-keelu?", "How much is a kilo?", "ایک کلو کتنے کا ہے؟"),
      p("qa3", "نص كيلو", "nuṣṣ keelu", "Half a kilo", "آدھا کلو", "Formal Arabic has niṣf (نصف). Everyday speech has nuṣṣ.", "فصیح عربی میں ”نصف“ ہے، روزمرہ میں ”نُص“۔"),
      p("qa4", "ممكن أذوق؟", "mumkin adhoog?", "May I taste?", "کیا میں چکھ سکتا ہوں؟"),
    ],
  },
  {
    id: "hail", ar: "حائل", name: b("Hail", "حائل"), at: [2, 2],
    place: b("The home of Hatim al-Tai", "حاتم طائی کا وطن"),
    story: b("Hatim al-Tai, whose name still means generosity in Arabic and Urdu, was a poet and chief of the Tayy tribe here before Islam. Refusing a guest's first cup of coffee can still look cold.", "حاتم طائی، جن کا نام عربی اور اردو دونوں میں سخاوت کی مثال ہے، اسلام سے پہلے یہیں قبیلہ طے کے سردار اور شاعر تھے۔ آج بھی قہوے کی پہلی پیالی سے انکار بے رخی لگ سکتا ہے۔"),
    phrases: [
      p("ha1", "تفضل", "tfaḍḍal", "Please, go ahead", "تشریف لائیے", "Said when offering a seat, a coffee or a doorway. To a woman, tfaḍḍali.", "نشست، قہوہ یا راستہ پیش کرتے ہوئے کہتے ہیں۔ عورت سے: تفضلی۔"),
      p("ha2", "الله يحييك", "allah yḥayyeek", "You're most welcome here", "اللہ آپ کو سلامت رکھے", "A warm answer to a greeting. Literally “God give you life”.", "سلام کا گرم جوش جواب۔ لفظی مطلب: اللہ آپ کو زندگی دے۔"),
      p("ha3", "تسلم", "tislam", "Bless you, thanks", "سلامت رہیں", "To a woman, tislameen.", "عورت سے کہیں: تسلمین۔"),
      p("ha4", "بس، مشكور", "bas, mashkoor", "That's enough, thank you", "بس، شکریہ", "Tilt the little cup from side to side as you hand it back, or it gets refilled.", "پیالی واپس دیتے ہوئے ہلکی سی ہلائیں، ورنہ دوبارہ بھر دی جائے گی۔"),
    ],
  },
  {
    id: "jouf", ar: "الجوف", name: b("Al-Jouf", "الجوف"), at: [2, 1],
    place: b("Olive groves in the north", "شمال میں زیتون کے باغ"),
    story: b("Millions of olive trees grow in Al-Jouf, and Sakaka holds a yearly olive festival. Nearby stand the Rajajil, groups of stone pillars set up thousands of years ago.", "الجوف میں زیتون کے لاکھوں درخت ہیں اور سکاکا میں ہر سال زیتون میلہ لگتا ہے۔ قریب ہی ”الرجاجیل“ ہیں، پتھر کے ستون جو ہزاروں سال پہلے کھڑے کیے گئے۔"),
    phrases: [
      p("jo1", "زيتون", "zaytoon", "Olives", "زیتون"),
      p("jo2", "زيت زيتون", "zayt zaytoon", "Olive oil", "زیتون کا تیل"),
      p("jo3", "عطني واحد", "ʿaṭni waaḥid", "Give me one", "ایک دے دیجیے"),
      p("jo4", "من هنا؟", "min hina?", "Is it from here?", "کیا یہ یہیں کا ہے؟", "Handy in any market, for asking if something is local.", "بازار میں پوچھنے کے لیے کہ چیز مقامی ہے یا نہیں۔"),
    ],
  },
  {
    id: "north", ar: "الحدود الشمالية", name: b("Northern Borders", "حدودِ شمالیہ"), at: [3, 1],
    place: b("Truffle season near Arar", "عرعر کے قریب صحرائی کھمبی کا موسم"),
    story: b("After good autumn rain, families drive out to the desert in winter to look for truffles. They hide just under the sand and give themselves away with a small crack.", "خزاں کی اچھی بارش کے بعد لوگ سردیوں میں صحرائی کھمبی ڈھونڈنے نکلتے ہیں۔ یہ ریت کے ذرا نیچے چھپی ہوتی ہے اور ایک چھوٹی سی دراڑ اس کا پتا دیتی ہے۔"),
    phrases: [
      p("no1", "فقع", "fagʿ", "Desert truffles", "صحرائی کھمبی"),
      p("no2", "مطر", "maṭar", "Rain", "بارش"),
      p("no3", "الجو بارد", "al-jaww baarid", "The weather is cold", "موسم ٹھنڈا ہے"),
      p("no4", "البر", "al-barr", "The open desert", "کھلا صحرا", "“Going to the barr” is a favourite Saudi winter weekend.", "سردیوں کی چھٹی میں ”بَر“ جانا سعودیوں کا پسندیدہ مشغلہ ہے۔"),
    ],
  },
  {
    id: "tabuk", ar: "تبوك", name: b("Tabuk", "تبوک"), at: [1, 2],
    place: b("From the Red Sea to a snowy peak", "بحیرۂ احمر سے برفیلی چوٹی تک"),
    story: b("Tabuk has coral reefs on its coast and Jabal al-Lawz, the almond mountain, inland. Some winters it snows there, and people drive for hours to see it.", "تبوک کے ساحل پر مونگے کی چٹانیں ہیں اور اندر کی طرف جبل اللوز، یعنی بادام کا پہاڑ۔ کسی کسی سردی میں یہاں برف پڑتی ہے اور لوگ گھنٹوں سفر کر کے دیکھنے آتے ہیں۔"),
    phrases: [
      p("ta1", "البحر", "al-baḥar", "The sea", "سمندر"),
      p("ta2", "الجبل", "al-jabal", "The mountain", "پہاڑ"),
      p("ta3", "ثلج", "thalj", "Snow or ice", "برف", "Also what you ask for in a cold drink.", "ٹھنڈے مشروب میں ڈالنے والی برف بھی یہی ہے۔"),
      p("ta4", "نروح البحر؟", "nrooḥ al-baḥar?", "Shall we go to the sea?", "کیا ہم سمندر پر چلیں؟"),
    ],
  },
  {
    id: "madinah", ar: "المدينة المنورة", name: b("Madinah", "مدینہ منورہ"), at: [1, 3],
    place: b("The Prophet's city, and Hegra's tombs", "شہرِ نبوی، اور الحِجر کے مقبرے"),
    story: b("Millions visit the Prophet's Mosque each year. Far to the north of the same region is Hegra in AlUla, where the Nabataeans carved tombs into sandstone. In 2008 it became the first World Heritage Site in Saudi Arabia.", "ہر سال لاکھوں لوگ مسجدِ نبوی آتے ہیں۔ اسی خطے کے شمال میں العلا کا الحِجر ہے، جہاں نبطیوں نے چٹانوں میں مقبرے تراشے۔ 2008 میں یہ سعودی عرب کا پہلا عالمی ورثہ بنا۔"),
    phrases: [
      p("ma1", "المسجد النبوي", "al-masjid an-nabawi", "The Prophet's Mosque", "مسجدِ نبوی"),
      p("ma2", "متى الصلاة؟", "mita aṣ-ṣalaah?", "When is the prayer?", "نماز کب ہے؟"),
      p("ma3", "تقبل الله", "tagabbal allah", "May God accept it", "اللہ قبول فرمائے", "Said to someone who has just prayed.", "نماز پڑھنے والے سے نماز کے بعد کہتے ہیں۔"),
      p("ma4", "محطة القطار", "maḥaṭṭat al-giṭaar", "The train station", "ریلوے اسٹیشن", "A fast train links Madinah, Jeddah and Makkah.", "ایک تیز رفتار ٹرین مدینہ، جدہ اور مکہ کو ملاتی ہے۔"),
    ],
  },
  {
    id: "makkah", ar: "مكة المكرمة", name: b("Makkah", "مکہ مکرمہ"), at: [1, 4],
    place: b("Makkah, and old Jeddah by the sea", "مکہ، اور ساحل پر پرانا جدہ"),
    story: b("For centuries pilgrims came ashore at Jeddah on their way to Makkah, and many stayed. In Al-Balad, the old town, tall coral-stone houses wear carved wooden windows called rawasheen.", "صدیوں تک حاجی مکہ جاتے ہوئے جدہ کے ساحل پر اترتے رہے اور بہت سے یہیں بس گئے۔ پرانے شہر ”البلد“ میں مونگے کے پتھر کے اونچے گھروں پر لکڑی کی نقش دار کھڑکیاں ہیں، جنہیں رواشین کہتے ہیں۔"),
    phrases: [
      p("mk1", "إيش هذا؟", "eesh haada?", "What is this?", "یہ کیا ہے؟", "The Jeddah way. In Riyadh it's wesh haadha (وش هذا).", "یہ جدہ کا انداز ہے۔ ریاض میں کہیں گے: وش ہذا۔"),
      p("mk2", "البلد", "al-balad", "The old town", "پرانا شہر", "In Jeddah it means the historic centre. Elsewhere balad is “country”.", "جدہ میں مراد تاریخی مرکز ہے۔ عام طور پر ”بلد“ ملک کو کہتے ہیں۔"),
      p("mk3", "عمرة مقبولة", "ʿumra magboola", "May your umrah be accepted", "آپ کا عمرہ قبول ہو"),
      p("mk4", "سمك", "samak", "Fish", "مچھلی"),
    ],
  },
  {
    id: "bahah", ar: "الباحة", name: b("Al-Bahah", "الباحہ"), at: [2, 4],
    place: b("Thee Ain, the village on white rock", "ذی عین، سفید چٹان پر گاؤں"),
    story: b("Thee Ain's stone houses climb a hill of pale marble above a spring that waters banana and basil plots. Up in the cool juniper forests, beekeepers make prized honey.", "ذی عین کے پتھر کے گھر ہلکے رنگ کے سنگِ مرمر کی پہاڑی پر بنے ہیں، جس کے نیچے ایک چشمہ کیلے اور تلسی کے کھیت سیراب کرتا ہے۔ اوپر صنوبر کے ٹھنڈے جنگلوں میں عمدہ شہد بنتا ہے۔"),
    phrases: [
      p("ba1", "عسل", "ʿasal", "Honey", "شہد"),
      p("ba2", "قرية", "garya", "Village", "گاؤں"),
      p("ba3", "غابة", "ghaaba", "Forest", "جنگل"),
      p("ba4", "الجو حلو", "al-jaww ḥilu", "The weather is lovely", "موسم خوشگوار ہے"),
    ],
  },
  {
    id: "asir", ar: "عسير", name: b("Asir", "عسیر"), at: [2, 5],
    place: b("Painted houses in the mountains", "پہاڑوں میں رنگے ہوئے گھر"),
    story: b("Women in Asir paint the inside walls of their homes with bands of bright geometry called Al-Qatt. UNESCO listed the art in 2017, and it inspired the wall you paint in this app.", "عسیر کی خواتین گھروں کی اندرونی دیواروں پر شوخ رنگوں کی پٹیاں بناتی ہیں، جسے ”القط“ کہتے ہیں۔ یونیسکو نے 2017 میں اس فن کو فہرست میں شامل کیا، اور اس ایپ کی دیوار اسی سے متاثر ہے۔"),
    phrases: [
      p("as1", "لون", "loon", "Colour", "رنگ"),
      p("as2", "أحمر", "aḥmar", "Red", "سرخ"),
      p("as3", "أزرق", "azrag", "Blue", "نیلا"),
      p("as4", "أصفر", "aṣfar", "Yellow", "پیلا"),
    ],
  },
  {
    id: "jazan", ar: "جازان", name: b("Jazan", "جازان"), at: [2, 6],
    place: b("The Farasan Islands", "جزائرِ فرسان"),
    story: b("A ferry from Jazan reaches the Farasan Islands, home to wild gazelles and quiet beaches. On the mainland, mangoes grow in the plains and Khawlani coffee on mountain terraces.", "جازان سے فیری جزائرِ فرسان جاتی ہے، جہاں جنگلی ہرن اور پرسکون ساحل ہیں۔ خشکی پر میدانوں میں آم اور پہاڑی کھیتوں میں خولانی کافی اگتی ہے۔"),
    phrases: [
      p("ja1", "جزيرة", "jazeera", "Island", "جزیرہ"),
      p("ja2", "قارب", "gaarib", "Boat", "کشتی"),
      p("ja3", "منقا", "manga", "Mango", "آم", "Written with ق because Saudis say it as g.", "”ق“ سے لکھتے ہیں کیونکہ سعودی اسے ”گ“ بولتے ہیں۔"),
      p("ja4", "متى نرجع؟", "mita nirjaʿ?", "When do we go back?", "ہم کب واپس جائیں گے؟"),
    ],
  },
  {
    id: "najran", ar: "نجران", name: b("Najran", "نجران"), at: [3, 5],
    place: b("Rock carvings at Hima", "حمیٰ کے چٹانی نقوش"),
    story: b("Caravans stopped at the wells of Hima for thousands of years, and travellers carved camels, hunters and words into the cliffs. It became a World Heritage Site in 2021.", "ہزاروں سال قافلے حمیٰ کے کنوؤں پر رکتے رہے اور مسافر چٹانوں پر اونٹ، شکاری اور تحریریں کندہ کرتے گئے۔ یہ 2021 میں عالمی ورثہ بنا۔"),
    phrases: [
      p("na1", "قديم", "gadeem", "Old", "پرانا", "For things. An old person is kabeer (كبير).", "چیزوں کے لیے۔ بوڑھے شخص کو ”کبیر“ کہتے ہیں۔"),
      p("na2", "كم عمره؟", "kam ʿumrah?", "How old is it?", "یہ کتنا پرانا ہے؟", "The same words also ask “How old is he?”", "یہی الفاظ ”اس کی عمر کیا ہے؟“ کے لیے بھی ہیں۔"),
      p("na3", "بير", "beer", "A well", "کنواں"),
      p("na4", "جمل", "jamal", "Camel", "اونٹ"),
    ],
  },
  {
    id: "eastern", ar: "المنطقة الشرقية", name: b("Eastern Province", "مشرقی صوبہ"), at: [4, 3],
    place: b("The palms of Al-Ahsa", "الاحساء کے نخلستان"),
    story: b("Al-Ahsa is among the largest oases on earth, with around 2.5 million date palms fed by springs. On the Gulf coast close by, divers once made their living from pearls.", "الاحساء دنیا کے سب سے بڑے نخلستانوں میں سے ہے، جہاں چشموں سے سیراب ہونے والے تقریباً 25 لاکھ کھجور کے درخت ہیں۔ قریب ہی خلیج کے ساحل پر غوطہ خور کبھی موتیوں سے روزی کماتے تھے۔"),
    phrases: [
      p("ea1", "نخل", "nakhal", "Palm trees", "کھجور کے درخت"),
      p("ea2", "لؤلؤ", "lu'lu'", "Pearls", "موتی"),
      p("ea3", "واحة", "waaḥa", "Oasis", "نخلستان"),
      p("ea4", "يلا نمشي", "yalla nimshi", "Come on, let's go", "چلیں، چلتے ہیں"),
    ],
  },
];
