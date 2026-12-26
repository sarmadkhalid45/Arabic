import type { Phrase, Unit } from "./types.ts";

const p = (id: string, ar: string, tr: string, en: string, ur: string, noteEn?: string, noteUr?: string): Phrase => ({
  id, ar, tr, en, ur, ...(noteEn && noteUr ? { note: { en: noteEn, ur: noteUr } } : {}),
});

export const units: Unit[] = [
  {
    id: "greetings", ar: "هلا", title: { en: "Greetings", ur: "سلام دعا" },
    aim: { en: "Say hello, ask how someone is, and leave politely.", ur: "سلام کریں، حال پوچھیں اور ادب سے رخصت ہوں۔" },
    phrases: [
      p("g1", "السلام عليكم", "as-salaamu ʿalaykum", "Peace be upon you", "السلام علیکم", "Works everywhere: shops, lifts, offices, taxis.", "ہر جگہ چلتا ہے: دکان، لفٹ، دفتر، ٹیکسی۔"),
      p("g2", "وعليكم السلام", "wa ʿalaykum as-salaam", "And peace be upon you", "وعلیکم السلام"),
      p("g3", "هلا والله", "hala wallah", "Hey, welcome!", "ارے، خوش آمدید!", "The warm, everyday Saudi hello.", "سعودی عرب کا روزمرہ، گرم جوش سلام۔"),
      p("g4", "صباح الخير", "ṣabaaḥ al-khayr", "Good morning", "صبح بخیر", "The reply is ṣabaaḥ an-noor (صباح النور).", "جواب ہے: صباح النور۔"),
      p("g5", "مساء الخير", "masaa' al-khayr", "Good evening", "شام بخیر", "The reply is masaa' an-noor (مساء النور).", "جواب ہے: مساء النور۔"),
      p("g6", "كيف حالك؟", "kayf ḥaalak?", "How are you?", "آپ کیسے ہیں؟", "To a woman, say kayf ḥaalik.", "عورت سے کہیں: کیف حالِک۔"),
      p("g7", "الحمد لله، بخير", "al-ḥamdu lillah, bkhayr", "Praise God, I'm well", "الحمد للہ، خیریت سے ہوں"),
      p("g8", "مع السلامة", "maʿ as-salaama", "Goodbye", "خدا حافظ", "Literally “with safety”.", "لفظی مطلب: سلامتی کے ساتھ۔"),
    ],
  },
  {
    id: "essentials", ar: "لو سمحت", title: { en: "First words", ur: "ضروری الفاظ" },
    aim: { en: "Yes, no, please, thanks, and “I didn't get that”.", ur: "ہاں، نہیں، مہربانی، شکریہ، اور ”سمجھ نہیں آئی“۔" },
    phrases: [
      p("e1", "إيه", "eeh", "Yes", "ہاں", "You'll also hear aywa (أيوه), especially in Jeddah.", "”أيوه“ بھی سنیں گے، خاص طور پر جدہ میں۔"),
      p("e2", "لا", "laa", "No", "نہیں"),
      p("e3", "شكرًا", "shukran", "Thank you", "شکریہ"),
      p("e4", "عفوًا", "ʿafwan", "You're welcome", "کوئی بات نہیں", "Not the Urdu “forgiveness” here: it answers a thank-you.", "یہاں ”معافی“ نہیں، بلکہ شکریے کا جواب ہے۔"),
      p("e5", "لو سمحت", "law samaḥt", "Excuse me, please", "براہِ مہربانی", "To a woman, say law samaḥti.", "عورت سے کہیں: لو سمحتِ۔"),
      p("e6", "آسف", "aasif", "Sorry", "معذرت", "A woman says aasfa (آسفة).", "عورت کہے گی: آسفہ۔"),
      p("e7", "ما فهمت", "ma fhimt", "I didn't understand", "مجھے سمجھ نہیں آئی", "Put ma before a verb to make it negative.", "فعل سے پہلے ”ما“ لگانے سے جملہ منفی ہو جاتا ہے۔"),
      p("e8", "شوي شوي", "shway shway", "Slowly, slowly", "آہستہ آہستہ", "Shway alone means “a little”.", "اکیلا ”شوي“ یعنی ”تھوڑا سا“۔"),
    ],
  },
  {
    id: "people", ar: "وش اسمك؟", title: { en: "Meeting people", ur: "تعارف" },
    aim: { en: "Swap names, say where you're from and where you live.", ur: "نام پوچھیں، بتائیں کہاں سے ہیں اور کہاں رہتے ہیں۔" },
    phrases: [
      p("p1", "وش اسمك؟", "wesh ismak?", "What's your name?", "آپ کا نام کیا ہے؟", "Wesh is Riyadh and central Saudi. In Jeddah it's eesh (إيش).", "”وش“ ریاض اور وسطی علاقے کا ہے۔ جدہ میں ”إيش“ کہتے ہیں۔"),
      p("p2", "اسمي أحمد", "ismi aḥmad", "My name is Ahmad", "میرا نام احمد ہے"),
      p("p3", "من وين أنت؟", "min wayn int?", "Where are you from?", "آپ کہاں سے ہیں؟"),
      p("p4", "أنا من باكستان", "ana min baakistaan", "I'm from Pakistan", "میں پاکستان سے ہوں", "Arabic has no p, so it becomes b.", "عربی میں ”پ“ نہیں، اس لیے ”ب“ بولتے ہیں۔"),
      p("p5", "تشرفنا", "tsharrafna", "Pleased to meet you", "آپ سے مل کر خوشی ہوئی"),
      p("p6", "أتعلم عربي", "atʿallam ʿarabi", "I'm learning Arabic", "میں عربی سیکھ رہا ہوں"),
      p("p7", "تتكلم إنجليزي؟", "titkallam ingleezi?", "Do you speak English?", "کیا آپ انگریزی بولتے ہیں؟"),
      p("p8", "أسكن في الرياض", "askun fir-riyaaḍ", "I live in Riyadh", "میں ریاض میں رہتا ہوں"),
    ],
  },
  {
    id: "numbers", ar: "١٢٣", title: { en: "Numbers", ur: "گنتی" },
    aim: { en: "Count to ten and read prices.", ur: "دس تک گنیں اور قیمتیں پڑھیں۔" },
    phrases: [
      p("n1", "واحد ١", "waaḥid", "One", "ایک"),
      p("n2", "اثنين ٢", "ithnayn", "Two", "دو"),
      p("n3", "ثلاثة ٣", "thalaatha", "Three", "تین"),
      p("n4", "أربعة ٤", "arbaʿa", "Four", "چار", "The digit is ٤ in Arabic, ۴ in Urdu.", "عربی ہندسہ ٤ ہے، اردو والا ۴ نہیں۔"),
      p("n5", "خمسة ٥", "khamsa", "Five", "پانچ", "The digit ٥ looks like a zero. The Arabic zero is a dot: ٠.", "ہندسہ ٥ گول ہے۔ عربی صفر صرف ایک نقطہ ہے: ٠"),
      p("n6", "ستة ٦", "sitta", "Six", "چھ", "The digit is ٦ in Arabic, ۶ in Urdu.", "عربی ہندسہ ٦ ہے، اردو والا ۶ نہیں۔"),
      p("n7", "سبعة ٧", "sabʿa", "Seven", "سات"),
      p("n8", "ثمانية ٨", "thamaanya", "Eight", "آٹھ"),
      p("n9", "تسعة ٩", "tisʿa", "Nine", "نو"),
      p("n10", "عشرة ١٠", "ʿashara", "Ten", "دس", "Numbers read left to right, as in Urdu.", "ہندسے بائیں سے دائیں پڑھے جاتے ہیں، جیسے اردو میں۔"),
    ],
  },
  {
    id: "coffee", ar: "قهوة", title: { en: "Coffee and food", ur: "قہوہ اور کھانا" },
    aim: { en: "Order what you want, how you want it, and pay.", ur: "اپنی پسند کا آرڈر دیں اور بل ادا کریں۔" },
    phrases: [
      p("c1", "قهوة", "gahwa", "Coffee", "کافی", "Saudis say ق as a hard g: gahwa, not qahwa.", "سعودی ”ق“ کو ”گ“ بولتے ہیں: گہوہ۔"),
      p("c2", "موية", "moya", "Water", "پانی", "Formal Arabic is maa' (ماء). Nobody orders it that way.", "فصیح عربی میں ”ماء“ ہے، مگر بول چال میں ”مویہ“۔"),
      p("c3", "أبغى قهوة", "abgha gahwa", "I want a coffee", "مجھے کافی چاہیے", "Abgha + anything = I want it. Your most useful word.", "”أبغى“ کے ساتھ کچھ بھی لگائیں: مجھے چاہیے۔ سب سے کارآمد لفظ۔"),
      p("c4", "وش عندكم؟", "wesh ʿindakum?", "What do you have?", "آپ کے پاس کیا کیا ہے؟"),
      p("c5", "بدون سكر", "bidoon sukkar", "Without sugar", "چینی کے بغیر"),
      p("c6", "أنا جوعان", "ana jooʿaan", "I'm hungry", "مجھے بھوک لگی ہے"),
      p("c7", "لذيذ", "ladheedh", "Delicious", "مزیدار"),
      p("c8", "الحساب لو سمحت", "al-ḥisaab law samaḥt", "The bill, please", "بل دے دیجیے"),
    ],
  },
  {
    id: "shopping", ar: "بكم؟", title: { en: "Shopping", ur: "خریداری" },
    aim: { en: "Ask prices, haggle a little, and get a receipt.", ur: "قیمت پوچھیں، بھاؤ کریں اور رسید لیں۔" },
    phrases: [
      p("s1", "بكم هذا؟", "bikam haadha?", "How much is this?", "یہ کتنے کا ہے؟"),
      p("s2", "غالي", "ghaali", "Expensive", "مہنگا"),
      p("s3", "رخيص", "rakheeṣ", "Cheap", "سستا"),
      p("s4", "نزّل السعر شوي", "nazzil as-siʿr shway", "Lower the price a bit", "قیمت تھوڑی کم کریں", "Fine in a souq. Not in a mall.", "بازار میں ٹھیک ہے، مال میں نہیں۔"),
      p("s5", "آخذ هذا", "aakhudh haadha", "I'll take this", "میں یہ لوں گا"),
      p("s6", "عندك مقاس أكبر؟", "ʿindak magaas akbar?", "Do you have a bigger size?", "کیا بڑا سائز ہے؟"),
      p("s7", "كاش ولا بطاقة؟", "kaash walla biṭaaga?", "Cash or card?", "نقد یا کارڈ؟", "The cashier asks you this one.", "یہ سوال کیشیئر آپ سے پوچھے گا۔"),
      p("s8", "أبغى الفاتورة", "abgha al-faatoora", "I want the receipt", "مجھے رسید چاہیے"),
    ],
  },
  {
    id: "around", ar: "وين؟", title: { en: "Getting around", ur: "راستہ اور سفر" },
    aim: { en: "Direct a driver and find what you need.", ur: "ڈرائیور کو راستہ بتائیں اور جگہیں ڈھونڈیں۔" },
    phrases: [
      p("r1", "وين الحمام؟", "wayn al-ḥammaam?", "Where's the toilet?", "بیت الخلا کہاں ہے؟"),
      p("r2", "يمين", "yameen", "Right", "دائیں"),
      p("r3", "يسار", "yasaar", "Left", "بائیں"),
      p("r4", "على طول", "ʿala ṭool", "Straight ahead", "سیدھا"),
      p("r5", "وقّف هنا", "waggif hina", "Stop here", "یہاں روک دیں"),
      p("r6", "أبغى أروح المطار", "abgha arooḥ al-maṭaar", "I want to go to the airport", "مجھے ہوائی اڈے جانا ہے"),
      p("r7", "قريب من هنا", "gareeb min hina", "Near here", "یہاں سے قریب"),
      p("r8", "فيه زحمة", "feeh zaḥma", "There's traffic", "رش ہے", "Feeh = there is. Zaḥma is a crowd, not “trouble” as in Urdu.", "”فيه“ یعنی ”ہے“۔ یہاں ”زحمة“ کا مطلب رش ہے، تکلیف نہیں۔"),
    ],
  },
  {
    id: "time", ar: "الحين", title: { en: "Time and plans", ur: "وقت اور ارادے" },
    aim: { en: "Say when, now or later.", ur: "بتائیں کب: ابھی یا بعد میں۔" },
    phrases: [
      p("t1", "اليوم", "al-yawm", "Today", "آج"),
      p("t2", "بكرة", "bukra", "Tomorrow", "آنے والا کل"),
      p("t3", "أمس", "ams", "Yesterday", "گزرا ہوا کل", "Urdu uses “kal” for both. Arabic keeps them apart.", "اردو میں دونوں ”کل“ ہیں، عربی میں الگ الگ لفظ ہیں۔"),
      p("t4", "الحين", "al-ḥeen", "Now", "ابھی", "Very Saudi and Gulf. In Jeddah also daḥeen (دحين).", "خالص سعودی اور خلیجی لفظ۔ جدہ میں ”دحين“ بھی۔"),
      p("t5", "بعدين", "baʿdayn", "Later", "بعد میں"),
      p("t6", "كم الساعة؟", "kam as-saaʿa?", "What time is it?", "کیا وقت ہوا ہے؟"),
      p("t7", "متى نروح؟", "mita nrooḥ?", "When do we go?", "ہم کب جائیں گے؟"),
      p("t8", "إن شاء الله", "in shaa' allah", "God willing", "ان شاء اللہ"),
    ],
  },
  {
    id: "work", ar: "تمام", title: { en: "Work talk", ur: "دفتر کی باتیں" },
    aim: { en: "Get through an office day with goodwill.", ur: "دفتر کا دن خوش اسلوبی سے گزاریں۔" },
    phrases: [
      p("w1", "وين تشتغل؟", "wayn tishtaghil?", "Where do you work?", "آپ کہاں کام کرتے ہیں؟"),
      p("w2", "أشتغل في شركة", "ashtaghil fi sharika", "I work at a company", "میں ایک کمپنی میں کام کرتا ہوں"),
      p("w3", "عندي اجتماع", "ʿindi ijtimaaʿ", "I have a meeting", "میری میٹنگ ہے", "ʿIndi (at me) is how you say “I have”.", "”عندي“ یعنی ”میرے پاس ہے“۔"),
      p("w4", "أنا مشغول", "ana mashghool", "I'm busy", "میں مصروف ہوں"),
      p("w5", "ما عندي وقت", "ma ʿindi wagt", "I don't have time", "میرے پاس وقت نہیں"),
      p("w6", "تمام", "tamaam", "All good", "بالکل ٹھیک"),
      p("w7", "خلاص", "khalaaṣ", "Done, enough", "بس، ہو گیا"),
      p("w8", "يعطيك العافية", "yaʿṭeek al-ʿaafya", "May God give you strength", "اللہ آپ کو عافیت دے", "Say it to anyone who is working or has helped you.", "کام کرنے والے یا مدد کرنے والے ہر شخص سے کہیں۔"),
    ],
  },
  {
    id: "health", ar: "سلامتك", title: { en: "Health and help", ur: "صحت اور مدد" },
    aim: { en: "Explain what's wrong and get help quickly.", ur: "تکلیف بتائیں اور جلدی مدد حاصل کریں۔" },
    phrases: [
      p("h1", "ساعدني", "saaʿidni", "Help me", "میری مدد کریں"),
      p("h2", "أنا تعبان", "ana taʿbaan", "I'm unwell", "میری طبیعت خراب ہے", "Also means “I'm tired”.", "”میں تھکا ہوا ہوں“ بھی یہی ہے۔"),
      p("h3", "راسي يوجعني", "raasi yoojaʿni", "My head hurts", "میرے سر میں درد ہے"),
      p("h4", "أبغى دكتور", "abgha duktoor", "I want a doctor", "مجھے ڈاکٹر چاہیے"),
      p("h5", "وين الصيدلية؟", "wayn aṣ-ṣaydaliyya?", "Where's the pharmacy?", "دواخانہ کہاں ہے؟"),
      p("h6", "عندي حساسية", "ʿindi ḥasaasiyya", "I have an allergy", "مجھے الرجی ہے"),
      p("h7", "اتصل بالإسعاف", "ittaṣil bil-isʿaaf", "Call an ambulance", "ایمبولینس بلائیں", "The Saudi Red Crescent ambulance number is 997.", "سعودی ہلالِ احمر کی ایمبولینس کا نمبر 997 ہے۔"),
      p("h8", "سلامتك", "salaamtak", "Get well soon", "اللہ آپ کو صحت دے", "To a woman, salaamtik.", "عورت سے کہیں: سلامتِک۔"),
    ],
  },
];

export const allPhrases = units.flatMap((u) => u.phrases);
export const phraseById = new Map(allPhrases.map((x) => [x.id, x]));
