// Arabic for the text reader (langreader.h): pronunciation by the script's letters and vowel marks, a lexicon of
// common words for text without them, and the romanisations; ported from pajupilli's singer (src/lyrics_arabic.cc,
// 2026-12-08) without its singing parts (syllables on notes, score hints, the dialect's guess, the layali).
//   The script: the letters and the harakat (fatha, damma, kasra, sukun; the shadda a doubled consonant; the tanwin
//     -an -un -in; the dagger alif); the long vowels by alif, waw and ya after their short vowel, the diphthongs ay
//     and aw; the hamza on its seats; alif madda; alif maqsura; the ta marbuta (-a; -at before a vowel ending or a
//     word with the article: arSandhi); the tatweel passed over. The article al-: its l taken into a sun letter (t
//     th d dh r z s sh, the emphatics, l n), its hamza and vowel (hamzat al-wasl) not said inside a phrase, its
//     vowel not after a word that ends in a vowel. Allah with its dark l.
//   Text without vowel marks: a lexicon of common words and particles (with the prefixes wa- fa- bi- li- ka- and the
//     article), then the pattern rules (alif, waw and ya between consonants long vowels, an a after every other
//     consonant: "qalb", "maktab"): the words read by the rules alone may well be wrong.
//   Case endings: a fully marked word's last short vowel or tanwin is said inside a phrase (AR_CASE 1; 0: never) and
//     dropped where the phrase stops (the pausal form; -an there a long a).
//   Romanised: sh kh gh th dh, the doubled vowels and ou as long ones, ei and ay, the scholars' letters (ṣ ḍ ṭ ẓ ḥ ā
//     ī ū š ġ ʿ ʾ), an apostrophe inside a word as the hamza, a capital S D T Z H inside a word as the emphatic; a
//     lexicon of words whose spelling hides a sound (habibi's ħ, albi). The chat alphabet's digits are numbers here.
//   The sounds: the emphatics sˤ dˤ tˤ zˤ ðˤ (the plain sound with the tongue's back drawn toward the throat's wall),
//     the a beside them dark (ɑ; i and u a little toward the middle); ħ ʕ as a narrowing low in the throat; q a stop
//     at the uvula; x ɣ at the soft palate; r one tap, doubled a trill; the hamza a hard onset of the vowel after it
//     (before a consonant or at a word's end not said). The a: in Egypt and the Levant fronted toward æ (a̟) beside
//     plain consonants, a̠ beside a back one.
//   The dialects: ar, ar-eg Egyptian (pajupilli's default: q as the hamza, the jim as g, th dh as s z, ay aw as long
//     e o), ar-fus, ar-msa the classical language (q, the jim as ʤ, θ ð, the diphthongs), ar-lev the Levant's (the
//     jim as ʒ, otherwise as Egypt's).
//   Stress: a last syllable with a long vowel and a consonant, or two consonants; else a heavy one before the last;
//     else the third from the end (Egypt and the Levant: the one before the last when a heavy one stands before it).
// The sounds: strict IPA; ħ ʕ q ˤ a̟ a̠ are puhuja.cc's rows for this language.
#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "language.h"
#include "params.h"

namespace puhuja {
namespace {

using U = std::u32string;

enum Dialect { kEg = 0, kFus = 1, kLev = 2 };

// Markers between the rules and arSandhi (private-use code points; arSandhi takes them all out before the synth
// sees the phrase): the ta marbuta's t, the article's hamzat al-wasl, the start of a case ending.
const char* const kMarbuta = "\xee\x80\x80";  // U+E000
const char* const kWasl = "\xee\x80\x81";     // U+E001
const char* const kEnding = "\xee\x80\x82";   // U+E002

std::string enc(const U& s) { return toUtf8(s); }

bool arLetter(char32_t c) {
  return (c >= 0x621 && c <= 0x63a) || (c >= 0x641 && c <= 0x64a) || c == 0x671 || c == 0x67e || c == 0x686 ||
         c == 0x6a4 || c == 0x6a9 || c == 0x6af || c == 0x6cc;
}
bool arMark(char32_t c) { return (c >= 0x64b && c <= 0x652) || c == 0x670; }
bool isV(char c) { return c && std::strchr("aiueoAIUEO", c) != nullptr; }
bool isLongV(char c) { return c && std::strchr("AIUEO", c) != nullptr; }
bool isC(char c) { return c && std::strchr("btdkgfszmnlrwyhcxGvVjqQH32SDTZLpJ", c) != nullptr; }
bool sunLetter(char c) { return c && std::strchr("tvdVrzscSDTZln", c) != nullptr; }
bool emphatic(char c) { return c == 'S' || c == 'D' || c == 'T' || c == 'Z' || c == 'L'; }

// ---------------------------------------------------------------------------------------------------------------
// The script. One inner ("strict") spelling for every writing: b t d k g f s z m n l r w y h; c sh, x kh, G gh,
// v th, V dh, j the jim, q the qaf, H ħ, 3 the ayn, 2 the hamza, S D T Z the emphatics, L the dark l; a i u e o
// short, A I U E O long; ^ after the article's l, # the ta marbuta, % a tanwin's n, ~ before a case ending.

// A letter with its marks. c: the strict consonant; '1' an alif, '!' the alif maqsura, '#' the ta marbuta.
// v: 'a' 'i' 'u', '0' the sukun, 0 none written.
struct Unit {
  char c = 0;
  bool shadda = false;
  char v = 0;
  bool tanwin = false;
  bool dagger = false;
};

char letterOf(char32_t c) {
  switch (c) {
    case 0x621: case 0x623: case 0x624: case 0x625: case 0x626: return '2';
    case 0x627: case 0x671: return '1';
    case 0x628: return 'b'; case 0x62a: return 't'; case 0x62b: return 'v'; case 0x62c: return 'j';
    case 0x62d: return 'H'; case 0x62e: return 'x'; case 0x62f: return 'd'; case 0x630: return 'V';
    case 0x631: return 'r'; case 0x632: return 'z'; case 0x633: return 's'; case 0x634: return 'c';
    case 0x635: return 'S'; case 0x636: return 'D'; case 0x637: return 'T'; case 0x638: return 'Z';
    case 0x639: return '3'; case 0x63a: return 'G'; case 0x641: return 'f'; case 0x642: return 'q';
    case 0x643: case 0x6a9: return 'k'; case 0x644: return 'l'; case 0x645: return 'm'; case 0x646: return 'n';
    case 0x647: return 'h'; case 0x648: return 'w'; case 0x64a: case 0x6cc: return 'y'; case 0x649: return '!';
    case 0x629: return '#'; case 0x67e: return 'p'; case 0x686: return 'c'; case 0x6a4: return 'f'; case 0x6af: return 'g';
    default: return 0;
  }
}

std::vector<Unit> unitsOf(const U& w) {
  std::vector<Unit> u;
  for (char32_t c : w) {
    if (c == 0x622) {  // (alif madda: a hamza and a long a)
      Unit h;
      h.c = '2';
      h.v = 'a';
      u.push_back(h);
      Unit a;
      a.c = '1';
      u.push_back(a);
    } else if (arLetter(c)) {
      Unit x;
      x.c = letterOf(c);
      if (c == 0x625) x.v = 'i';
      if (x.c) u.push_back(x);
    } else if (arMark(c) && !u.empty()) {
      Unit& x = u.back();
      switch (c) {
        case 0x64b: x.v = 'a'; x.tanwin = true; break;
        case 0x64c: x.v = 'u'; x.tanwin = true; break;
        case 0x64d: x.v = 'i'; x.tanwin = true; break;
        case 0x64e: x.v = 'a'; break;
        case 0x64f: x.v = 'u'; break;
        case 0x650: x.v = 'i'; break;
        case 0x651: x.shadda = true; break;
        case 0x652: x.v = '0'; break;
        case 0x670: x.dagger = true; break;
        default: break;
      }
    }
  }
  return u;
}

// The letters alone, the hamza's seats on an alif as a plain alif (the lexicon's key).
U bareOf(const U& w) {
  U b;
  for (char32_t c : w)
    if (arLetter(c) || c == 0x622)
      b.push_back(c == 0x623 || c == 0x625 || c == 0x622 || c == 0x671 ? char32_t(0x627)
                  : c == 0x6cc                                         ? char32_t(0x64a)
                  : c == 0x6a9                                         ? char32_t(0x643)
                                                                       : c);
  return b;
}

// Common words and particles as written without marks (the hamza's seats as a plain alif), in the strict spelling:
// the speech's (classical) forms first, then pajupilli's song words.
const std::map<std::string, const char*>& scriptLexicon() {
  static const std::map<std::string, const char*> m = [] {
    std::map<std::string, const char*> r = {
        {"لا", "lA"}, {"من", "min"}, {"في", "fI"}, {"فى", "fI"}, {"ان", "2an"}, {"هذا", "hAVA"}, {"على", "3alA"},
        {"ما", "mA"}, {"انا", "2anA"}, {"هل", "hal"}, {"و", "wa"}, {"يا", "yA"}, {"ذلك", "VAlika"}, {"لقد", "laqad"},
        {"لم", "lam"}, {"ماذا", "mAVA"}, {"كان", "kAna"}, {"هنا", "hunA"}, {"الى", "2ilA"}, {"انت", "2anta"},
        {"هو", "huwa"}, {"هذه", "hAVihi"}, {"عن", "3an"}, {"نعم", "na3am"}, {"هناك", "hunAka"}, {"كل", "kull"},
        {"ليس", "laysa"}, {"كنت", "kuntu"}, {"فقط", "faqaT"}, {"شيء", "cay2"}, {"شئ", "cay2"}, {"الان", "2al^2An"},
        {"مع", "ma3a"}, {"الذي", "2al^laVI"}, {"الذى", "2al^laVI"}, {"لكن", "lAkin"}, {"اجل", "2ajal"}, {"لك", "laka"},
        {"يجب", "yajib"}, {"لن", "lan"}, {"كيف", "kayfa"}, {"حسنا", "Hasanan"}, {"لي", "lI"}, {"انه", "2innahu"},
        {"سوف", "sawfa"}, {"نحن", "naHnu"}, {"اذا", "2iVA"}, {"كانت", "kAnat"}, {"عندما", "3indamA"}, {"اي", "2ayy"},
        {"قد", "qad"}, {"لماذا", "limAVA"}, {"هي", "hiya"}, {"الامر", "2al^2amr"}, {"حتى", "HattA"}, {"بعد", "ba3da"},
        {"كذلك", "kaVAlika"}, {"او", "2aw"}, {"ولكن", "walAkin"}, {"قبل", "qabla"}, {"التي", "2al^latI"},
        {"انها", "2innahA"}, {"لو", "law"}, {"ربما", "rubbamA"}, {"اين", "2ayna"}, {"هيا", "hayyA"}, {"تلك", "tilka"},
        {"اعرف", "2a3rif"}, {"يكون", "yakUn"}, {"بعض", "ba3D"}, {"اريد", "2urId"}, {"اعتقد", "2a3taqid"},
        {"عليك", "3alayk"}, {"مثل", "mivl"}, {"صحيح", "SaHIH"}, {"به", "bihi"}, {"انك", "2innak"},
        {"الوقت", "2al^waqt"}, {"بخير", "bixayr"}, {"اعلم", "2a3lam"}, {"احد", "2aHad"}, {"شخص", "caxS"},
        {"رجل", "rajul"}, {"لذا", "liVA"}, {"يمكن", "yumkin"}, {"كما", "kamA"}, {"كلا", "kallA"}, {"اكثر", "2akvar"},
        {"يبدو", "yabdU"}, {"جيد", "jayyid"}, {"تكون", "takUn"}, {"علي", "3alayya"}, {"اليوم", "2al^yawm"},
        {"يمكنك", "yumkinuk"}, {"اليس", "2alaysa"}, {"لدي", "ladayya"}, {"عليه", "3alayhi"}, {"اخر", "2Axar"},
        {"لست", "lastu"}, {"منذ", "munVu"}, {"غير", "Gayr"}, {"ايها", "2ayyuhA"}, {"لديك", "ladayk"},
        {"تريد", "turId"}, {"استطيع", "2astaTI3"}, {"الرجل", "2al^rajul"}, {"تعرف", "ta3rif"}, {"له", "lahu"},
        {"مرة", "marra#"}, {"لدينا", "ladaynA"}, {"يمكنني", "yumkinunI"}, {"بان", "bi2anna"}, {"واحد", "wAHid"},
        {"انني", "2innanI"}, {"اوه", "2Uh"}, {"سيكون", "sayakUn"}, {"الناس", "2al^nAs"}, {"ليست", "laysat"},
        {"حدث", "Hadava"}, {"بها", "bihA"}, {"افضل", "2afDal"}, {"الكثير", "2al^kavIr"}, {"علينا", "3alaynA"},
        {"سيدي", "sayyidI"}, {"مكان", "makAn"}, {"تفعل", "taf3al"}, {"وقت", "waqt"}, {"يكن", "yakun"},
        {"بهذا", "bihAVA"}, {"جدا", "jiddan"}, {"بي", "bI"}, {"اخرى", "2uxrA"}, {"اسف", "2Asif"}, {"بك", "bika"},
        {"رائع", "rA2i3"}, {"بذلك", "biVAlik"}, {"كم", "kam"}, {"ثم", "vumma"}, {"يوجد", "yUjad"},
        {"واحدة", "wAHida#"}, {"قلت", "qultu"}, {"يحدث", "yaHduv"}, {"بالطبع", "bil^Tab3"}, {"شكرا", "cukran"},
        {"مرحبا", "marHaban"}, {"يوم", "yawm"}, {"ابي", "2abI"}, {"معك", "ma3ak"}, {"لها", "lahA"}, {"معي", "ma3I"},
        {"سيد", "sayyid"}, {"تعلم", "ta3lam"}, {"اذن", "2iVan"}, {"العمل", "2al^3amal"}, {"تم", "tamma"},
        {"المكان", "2al^makAn"}, {"الليلة", "2al^layla#"}, {"الهي", "2ilAhI"}, {"لهذا", "lihAVA"}, {"فعل", "fa3ala"},
        {"هكذا", "hAkaVA"}, {"امي", "2ummI"}, {"لذلك", "liVAlik"}, {"الا", "2illA"}, {"حول", "Hawla"},
        {"بما", "bimA"}, {"حقا", "Haqqan"}, {"الحقيقة", "2al^HaqIqa#"}, {"الجميع", "2al^jamI3"},
        {"يمكننا", "yumkinunA"}, {"بالتاكيد", "bil^ta2kId"}, {"لان", "li2anna"}, {"لديه", "ladayhi"}, {"لنا", "lanA"},
        {"خلال", "xilAl"}, {"بشكل", "bicakl"}, {"العالم", "2al^3Alam"}, {"فحسب", "faHasb"}, {"حال", "HAl"},
        {"الذهاب", "2al^VahAb"}, {"عليها", "3alayhA"}, {"اعني", "2a3nI"}, {"فعلت", "fa3altu"}, {"قال", "qAla"},
        {"هم", "hum"}, {"المنزل", "2al^manzil"}, {"عنه", "3anhu"}, {"ها", "hA"}, {"بشان", "bica2n"},
        {"افعل", "2af3al"}, {"اكون", "2akUn"}, {"للغاية", "lil^GAya#"}, {"فيه", "fIhi"}, {"بين", "bayna"},
        {"اننا", "2innanA"}, {"منك", "minka"}, {"جيدة", "jayyida#"}, {"يعني", "ya3nI"}, {"مجرد", "mujarrad"},
        {"اظن", "2aZunn"}, {"مني", "minnI"}, {"بالنسبة", "bil^nisba#"}, {"الامور", "2al^2umUr"}, {"فكرة", "fikra#"},
        {"ام", "2am"}, {"متى", "matA"}, {"الشيء", "2al^cay2"}, {"المال", "2al^mAl"}, {"كنا", "kunnA"},
        {"اقول", "2aqUl"}, {"عمل", "3amal"}, {"ستكون", "satakUn"}, {"امر", "2amr"}, {"تقول", "taqUl"},
        {"توقف", "tawaqqaf"}, {"هؤلاء", "hA2ulA2"}, {"هءلاء", "hA2ulA2"}, {"السيد", "2al^sayyid"},
        {"انظر", "2unZur"}, {"لما", "limA"}, {"منه", "minhu"}, {"الطريق", "2al^TarIq"}, {"اشعر", "2ac3ur"},
        {"حصلت", "HaSaltu"}, {"الحياة", "2al^HayA#"}, {"اني", "2innI"}, {"نفس", "nafs"}, {"معه", "ma3ahu"},
        {"بحاجة", "biHAja#"}, {"بسبب", "bisabab"}, {"الذين", "2al^laVIna"}, {"تستطيع", "tastaTI3"}, {"باس", "ba2s"},
        {"بدون", "bidUn"}, {"لكم", "lakum"}, {"تبدو", "tabdU"}, {"ارى", "2arA"}, {"الجحيم", "2al^jaHIm"},
        {"تكن", "takun"}, {"عند", "3inda"}, {"اسفة", "2Asifa#"}, {"حيث", "Hayvu"}, {"تحت", "taHt"}, {"تعال", "ta3Al"},
        {"بالفعل", "bil^fi3l"}, {"بل", "bal"}, {"فضلك", "faDlik"}, {"الاشياء", "2al^2acyA2"}, {"ليلة", "layla#"},
        {"نفسك", "nafsak"}, {"لكي", "likay"}, {"تعتقد", "ta3taqid"}, {"بحق", "biHaqq"}, {"مشكلة", "muckila#"},
        {"شيئا", "cay2an"}, {"ارجوك", "2arjUk"}, {"اذهب", "2iVhab"}, {"يريد", "yurId"}, {"الوحيد", "2al^waHId"},
        {"قتل", "qatala"}, {"انهم", "2innahum"}, {"الشخص", "2al^caxS"}, {"رايت", "ra2aytu"}, {"عزيزتي", "3azIzatI"},
        {"طوال", "TiwAl"}, {"بهذه", "bihAVihi"}, {"الشرطة", "2al^curTa#"}, {"احب", "2uHibb"}, {"ايضا", "2ayDan"},
        {"بنا", "binA"}, {"اردت", "2aradtu"}, {"النار", "2al^nAr"}, {"سمعت", "sami3tu"}, {"جميع", "jamI3"},
        {"انتظر", "2intaZir"}, {"فتاة", "fatA#"}, {"كبير", "kabIr"}, {"يعرف", "ya3rif"}, {"فيها", "fIhA"},
        {"الرجال", "2al^rijAl"}, {"لانه", "li2annahu"}, {"السبب", "2al^sabab"}, {"سنوات", "sanawAt"},
        {"الباب", "2al^bAb"}, {"نذهب", "naVhab"}, {"دون", "dUna"}, {"حياتي", "HayAtI"}, {"لابد", "lAbudd"},
        {"السيارة", "2al^sayyAra#"}, {"خارج", "xArij"}, {"ثلاثة", "valAva#"}, {"كانوا", "kAnU"},
        {"الحصول", "2al^HuSUl"}, {"يقول", "yaqUl"}, {"الواقع", "2al^wAqi3"}, {"سبب", "sabab"}, {"كبيرة", "kabIra#"},
        {"مما", "mimmA"}, {"احتاج", "2aHtAj"}, {"منها", "minhA"}, {"للتو", "lil^taww"}, {"نوع", "naw3"},
        {"جميلة", "jamIla#"}, {"دائما", "dA2iman"}, {"جديد", "jadId"}, {"بالضبط", "bil^DabT"}, {"دعنا", "da3nA"},
        {"المدينة", "2al^madIna#"}, {"الخاص", "2al^xASS"}, {"جميل", "jamIl"}, {"بسرعة", "bisur3a#"},
        {"الارض", "2al^2arD"}, {"لحظة", "laHZa#"}, {"الطريقة", "2al^TarIqa#"}, {"طريقة", "TarIqa#"},
        {"رائعة", "rA2i3a#"}, {"سعيد", "sa3Id"}, {"دقيقة", "daqIqa#"}, {"غرفة", "Gurfa#"}, {"ثانية", "vAniya#"},
        {"عظيم", "3aZIm"}, {"نفسي", "nafsI"}, {"عام", "3Am"}, {"عيد", "3Id"}, {"انتم", "2antum"}, {"بينما", "baynamA"},
        {"لكنه", "lAkinnahu"}, {"لكنني", "lAkinnanI"}, {"اليه", "2ilayhi"}, {"اليك", "2ilayk"}, {"التحدث", "2al^taHadduv"},
        {"دعني", "da3nI"}, {"الفتاة", "2al^fatA#"}, {"اعلم", "2a3lam"}, {"قام", "qAma"}, {"لديها", "ladayhA"},
        {"يعمل", "ya3mal"}, {"سأكون", "sa2akUn"}, {"ساكون", "sa2akUn"}, {"رفاق", "rifAq"}, {"الم", "2alam"},
        {"لهم", "lahum"}, {"تعمل", "ta3mal"}, {"هنالك", "hunAlika"}, {"تعرفين", "ta3rifIn"}, {"بكل", "bikull"},
        {"دولار", "dUlAr"}, {"بانك", "bi2annak"}, {"لانني", "li2annanI"}, {"الافضل", "2al^2afDal"},
        {"الخاصة", "2al^xASSa#"}, {"تعلمين", "ta3lamIn"}, {"بسرعة", "bisur3a#"}, {"المرة", "2al^marra#"},
        {"العربية", "2al^3arabiyya#"}, {"عربي", "3arabI"}, {"مصر", "miSr"}, {"بيت", "bayt"}, {"البيت", "2al^bayt"},
        {"كتاب", "kitAb"}, {"الكتاب", "2al^kitAb"}, {"ماء", "mA2"}, {"الماء", "2al^mA2"}, {"اسمي", "2ismI"},
        {"اسم", "2ism"}, {"ابن", "2ibn"}, {"بنت", "bint"}, {"ولد", "walad"}, {"امراة", "2imra2a#"},
        {"اليوم", "2al^yawm"}, {"غدا", "Gadan"}, {"امس", "2ams"}, {"صباح", "SabAH"}, {"مساء", "masA2"},
        {"الخير", "2al^xayr"}, {"السلام", "2al^salAm"}, {"عليكم", "3alaykum"}, {"اهلا", "2ahlan"},
        {"وسهلا", "wasahlan"}, {"كيفك", "kayfak"}, {"حالك", "HAluk"}, {"الحمد", "2al^Hamd"}, {"لله", "lillAh"},
{"والله", "waLLAhi"}, {"بالله", "biLLAhi"}, {"شاء", "cA2a"}, {"اللغة", "2al^luGa#"}, {"لغة", "luGa#"}, {"مدرسة", "madrasa#"},
        {"المدرسة", "2al^madrasa#"}, {"جامعة", "jAmi3a#"}, {"الجامعة", "2al^jAmi3a#"}, {"سيارة", "sayyAra#"},
        {"طعام", "Ta3Am"}, {"الطعام", "2al^Ta3Am"}, {"خبز", "xubz"}, {"قهوة", "qahwa#"}, {"شاي", "cAy"},
        {"باب", "bAb"}, {"شمال", "camAl"}, {"جنوب", "janUb"}, {"شرق", "carq"}, {"غرب", "Garb"}, {"كبير", "kabIr"},
        {"صغير", "SaGIr"}, {"كثير", "kavIr"}, {"قليل", "qalIl"}, {"جديدة", "jadIda#"}, {"قديم", "qadIm"},
        {"الناس", "2al^nAs"}, {"العمل", "2al^3amal"}, {"الدولة", "2al^dawla#"}, {"الحكومة", "2al^HukUma#"},
        {"الرئيس", "2al^ra2Is"}, {"الشعب", "2al^ca3b"}, {"الوطن", "2al^waTan"}, {"العرب", "2al^3arab"},
        {"عربية", "3arabiyya#"}, {"عندي", "3indI"}, {"عندك", "3indak"}, {"عنده", "3indahu"}, {"عندها", "3indahA"},
        {"عندنا", "3indanA"}, {"كتب", "kutub"}, {"قلبي", "qalbI"}, {"ابدا", "2abadan"}, {"ايضا", "2ayDan"}, {"دائما", "dA2iman"}, {"معا", "ma3an"},
        {"مثلا", "maValan"}, {"طبعا", "Tab3an"}, {"فورا", "fawran"}, {"قليلا", "qalIlan"}, {"كثيرا", "kavIran"},
        {"لماذا", "limAVA"}, {"كيف", "kayfa"}, {"متى", "matA"}, {"كم", "kam"}, {"الله", "2aLLAh"},
    };
    // (pajupilli's song words, where the speech's list has none)
    const std::pair<const char*, const char*> songs[] = {
        {"ليل", "layl"}, {"ليلي", "laylI"}, {"عين", "3ayn"}, {"عيني", "3aynI"}, {"حبيبي", "HabIbI"},
        {"حبيب", "HabIb"}, {"حبيبتي", "HabIbatI"}, {"قلبي", "qalbI"}, {"قلب", "qalb"}, {"انتي", "2anti"},
        {"الي", "2ilA"}, {"لما", "lammA"}, {"بدا", "badA"}, {"يتثني", "yatavannA"}, {"يتثنى", "yatavannA"},
        {"حبي", "HubbI"}, {"حب", "Hubb"}, {"جماله", "jamAluh"}, {"فتنا", "fatannA"}, {"بلحظة", "bilaHZatin"},
        {"اسرنا", "2asarnA"}, {"غصن", "GuSn"}, {"ثنى", "vanA"}, {"حين", "HIna"}, {"مال", "mAl"},
        {"وعدي", "wa3dI"}, {"حيرتي", "HIratI"}, {"رحيم", "raHIm"}, {"شكوتي", "cakwatI"}, {"لوعتي", "law3atI"},
        {"مليك", "malIk"}, {"جمال", "jamAl"}, {"امان", "2amAn"}, {"اه", "2Ah"}, {"روحي", "rUHI"}, {"روح", "rUH"},
        {"عمري", "3umrI"}, {"عمر", "3umr"}, {"حياة", "HayA#"}, {"هوى", "hawA"}, {"نور", "nUr"}, {"قمر", "qamar"},
        {"حلو", "Hulw"}, {"حلوة", "Hulwa#"}, {"سهر", "sahar"}, {"شوق", "cawq"}, {"نار", "nAr"}, {"دمع", "dam3"},
        {"دموع", "dumU3"}, {"سلام", "salAm"}, {"لو", "law"}, {"قال", "qAla"}, {"ايه", "2Eh"}, {"ليه", "lEh"},
        {"مش", "muc"}, {"ده", "da"}, {"دي", "dI"}, {"اللي", "2illI"}, {"يلا", "yaLLa"}, {"يللا", "yaLLa"},
        {"طرب", "Tarab"}, {"غصون", "GuSUn"}, {"مايلة", "mAyila#"}, {"زين", "zayn"}, {"ليالي", "layAlI"},
        {"غرام", "GarAm"}, {"وصال", "wiSAl"}, {"هجر", "hajr"}, {"صبر", "Sabr"}, {"فوادي", "fu2AdI"},
        {"فؤادي", "fu2AdI"}, {"وحدي", "waHdI"}, {"قبل", "qabl"}, {"طال", "TAl"}, {"زمان", "zamAn"},
        {"شمس", "cams"}, {"بدر", "badr"}, {"ورد", "ward"}, {"وردة", "warda#"}, {"دنيا", "dunyA"}, {"ناس", "nAs"},
        {"سنة", "sana#"}, {"الف", "2alf"}, {"اهل", "2ahl"}, {"خير", "xayr"}, {"عود", "3Ud"}, {"سمر", "samar"},
        {"اسمر", "2asmar"}, {"حلم", "Hulm"}, {"ذكرى", "VikrA"}, {"غني", "GannI"}, {"قولي", "qUlI"}, {"قل", "qul"},
    };
    for (const auto& s : songs) r.emplace(s.first, s.second);
    return r;
  }();
  return m;
}

// A fully marked word whose last short vowel is not a case ending (pronouns, particles): said whole at a pause.
bool keepsFinalVowel(const std::string& bare) {
  static const std::set<std::string> k = {"هو", "هي", "انا", "انت", "نحن", "هما", "انتم", "لكن", "ثم", "ان",
                                          "حيث", "منذ", "كيف", "اين", "متى", "ليس", "قد", "بل", "لا", "ما"};
  return k.count(bare) > 0;
}

// The units from `from` on as strict sounds; the marks written are kept, a consonant with none gets '?'.
std::string unitsToStrict(const std::vector<Unit>& u, size_t from, bool* open) {
  std::string s;
  const size_t n = u.size();
  for (size_t i = from; i < n; ++i) {
    const Unit& x = u[i];
    const char last = s.empty() ? 0 : s.back();
    if (x.c == '1' || x.c == '!') {
      if (i == from && x.c == '1') {  // (a word's first alif: the seat of its vowel)
        s += '2';
        s += x.v == 'a' || x.v == 'i' || x.v == 'u' ? x.v : 'a';
        continue;
      }
      if (last == 'a' || last == '?') s.back() = 'A';
      else if (last == '%' || isLongV(last)) {}
      else s += 'A';
      continue;
    }
    if ((x.c == 'w' || x.c == 'y') && !x.shadda && (x.v == 0 || x.v == '0') && !x.tanwin && i > from) {
      const char want = x.c == 'w' ? 'u' : 'i';
      const bool nextAlif = i + 1 < n && (u[i + 1].c == '1' || u[i + 1].c == '!');
      if (last == want) { s.back() = x.c == 'w' ? 'U' : 'I'; continue; }
      if (last == '?' && !nextAlif && x.v == 0) { s.back() = x.c == 'w' ? 'U' : 'I'; continue; }  // (a long vowel)
      if (last == 'a') { s += x.c; continue; }                                                     // (a diphthong)
    }
    if (x.c == '#') {
      if (last == '?') s.back() = 'a';
      else if (!isV(last)) s += 'a';
      s += '#';
      if (x.v == 'a' || x.v == 'i' || x.v == 'u') {
        s += x.v;
        if (x.tanwin) s += '%';
      }
      continue;
    }
    s += x.c;
    if (x.shadda) s += x.c;
    if (x.dagger) { s += 'A'; continue; }
    if (x.v == 'a' || x.v == 'i' || x.v == 'u') {
      s += x.v;
      if (x.tanwin) s += '%';
    } else if (x.v == 0) {
      s += '?';
      if (i + 1 < n) *open = true;
    }
  }
  return s;
}

// The '?' places by the pattern rules: an a after every other consonant, none after the last ("qalb", "maktab").
std::string fillPattern(const std::string& s) {
  std::string out;
  int sinceV = 0;  // consonants since the last vowel
  bool anyV = false;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (c != '?') {
      out += c;
      if (isV(c)) { sinceV = 0; anyV = true; }
      else if (isC(c)) ++sinceV;
      continue;
    }
    bool lastCons = true;
    for (size_t k = i + 1; k < s.size(); ++k)
      if (isC(s[k]) || isV(s[k])) lastCons = false;
    if (lastCons) continue;
    // (after a long vowel: an i, as the participle has it, kAtib, qAbil; else it closes the syllable before)
    const bool afterLong = sinceV == 1 && out.size() >= 2 && isLongV(out[out.size() - 2]);
    if (sinceV == 1 && anyV && i + 1 < s.size() && isC(s[i + 1]) && !afterLong) continue;
    out += afterLong ? 'i' : 'a';
    sinceV = 0;
    anyV = true;
  }
  return out;
}

// A written word in the script as strict sounds. *article: it begins with the article (its vowel a hamzat al-wasl).
std::string scriptToStrict(const U& w, Dialect dia, bool* article) {
  const std::vector<Unit> u = unitsOf(w);
  const U bare = bareOf(w);
  *article = false;
  if (u.empty()) return "";
  const std::string key = enc(bare);
  if (key == "الله") return "2aLLAh";
  if (key == "لله") return "lillAh";
  const char* artV = dia == kFus ? "2al^" : "2el^";
  bool open = false;
  // (where the article is: at the start, or after one of wa- fa- bi- ka-; li- takes its alif away)
  auto articleAt = [&](size_t k) {
    return k + 2 < u.size() && u[k].c == '1' && u[k].v == 0 && u[k + 1].c == 'l' && !u[k + 1].shadda &&
           (u[k + 1].v == 0 || u[k + 1].v == '0');
  };
  std::string marked;
  {
    size_t from = 0;
    std::string head;
    if (articleAt(0)) {
      head = artV;
      from = 2;
      *article = true;
    } else if (u.size() >= 5 && std::strchr("wfbk", u[0].c) && !u[0].shadda && articleAt(1)) {
      head = std::string(1, u[0].c) + (u[0].v == 'i' || u[0].c == 'b' ? "il^" : "al^");
      from = 3;
    } else if (u.size() >= 4 && u[0].c == 'l' && (u[0].v == 'i' || u[0].v == 0) && u[1].c == 'l' && !u[1].shadda &&
               (u[1].v == 0 || u[1].v == '0')) {
      head = "lil^";
      from = 2;
    }
    marked = head + unitsToStrict(u, from, &open);
    bool anyV = false;  // (no vowel at all: a word written without marks, "و")
    for (char c : marked) anyV = anyV || isV(c);
    if (!anyV) open = true;
  }
  if (!open) {
    // (its marks say it all: a last short vowel or tanwin after a consonant is its case ending)
    static const int kCase = static_cast<int>(param("AR_CASE", 1.0f));
    size_t e = marked.size();
    if (e && marked[e - 1] == '%') --e;
    if (kCase >= 0 && e >= 2 && (marked[e - 1] == 'a' || marked[e - 1] == 'i' || marked[e - 1] == 'u') &&
        (isC(marked[e - 2]) || marked[e - 2] == '#') && !keepsFinalVowel(key)) {
      int vowels = 0;
      for (char c : marked) vowels += isV(c);
      if (vowels >= 2) marked.insert(e - 1, "~");
    }
    return marked;
  }
  // (not fully marked: the lexicon, the word whole or under its prefixes and the article)
  const auto& lex = scriptLexicon();
  auto look = [&](const U& b) -> const char* {
    auto it = lex.find(enc(b));
    return it == lex.end() ? nullptr : it->second;
  };
  auto colloquialArticle = [&](std::string h) {
    if (dia != kFus && h.compare(0, 4, "2al^") == 0) h[1] = 'e';
    return h;
  };
  if (const char* hit = look(bare)) {
    std::string h = colloquialArticle(hit);
    if (h.compare(0, 4, "2al^") == 0 || h.compare(0, 4, "2el^") == 0) *article = true;
    return h;
  }
  auto starts = [&](const U& b, const char32_t* p) {
    return b.compare(0, std::char_traits<char32_t>::length(p), p) == 0;
  };
  struct Pre {
    const char32_t* letters;
    const char* strict;
    bool art;
  };
  const Pre pres[] = {{U"\x648\x627\x644", "wal^", true}, {U"\x628\x627\x644", "bil^", true},
                      {U"\x641\x627\x644", "fal^", true}, {U"\x643\x627\x644", "kal^", true},
                      {U"\x627\x644", artV, true},        {U"\x644\x644", "lil^", true},
                      {U"\x648", "wa", false},            {U"\x641", "fa", false},
                      {U"\x628", "bi", false},            {U"\x644", "li", false},
                      {U"\x643", "ka", false}};
  for (const Pre& p : pres) {
    const size_t k = std::char_traits<char32_t>::length(p.letters);
    if (bare.size() < k + 2 || !starts(bare, p.letters)) continue;
    if (const char* hit = look(bare.substr(k))) {
      std::string h = hit;
      if (p.art && h.compare(0, 4, "2al^") == 0) continue;  // (an article on an article: not this reading)
      if (!p.art && h.compare(0, 4, "2al^") == 0) h = h.substr(2);  // (wa + al-: wal-)
      if (p.letters[0] == 0x627 && k == 2) *article = true;
      return std::string(p.strict) + h;
    }
  }
  return fillPattern(marked);
}

// ---------------------------------------------------------------------------------------------------------------
// The romanisations.

bool romanVowel(char32_t c) {
  return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 0x101 || c == 0x12b || c == 0x16b ||
         c == 0x113 || c == 0x14d || c == 0xe2 || c == 0xee || c == 0xfb || c == 0xea || c == 0xf4 || c == 0xe9 ||
         c == 0xe8;
}
bool romanApostrophe(char32_t c) {
  return c == '\'' || c == 0x2019 || c == 0x2018 || c == '`' || c == 0x2bf || c == 0x2be || c == 0x2bb ||
         c == 0x2bc || c == 0xb4;
}

// The words whose usual spelling hides a sound (a plain apostrophe for any of the apostrophes).
const std::map<std::string, const char*>& romanLexicon() {
  static const std::map<std::string, const char*> m = {
      {"habibi", "HabIbI"}, {"habeebi", "HabIbI"}, {"habiby", "HabIbI"}, {"habibti", "HabIbtI"}, {"habib", "HabIb"},
      {"ya", "yA"}, {"yaa", "yA"}, {"leil", "lEl"}, {"lel", "lEl"}, {"leyl", "lEl"}, {"layl", "layl"},
      {"leili", "lElI"}, {"layli", "laylI"}, {"'ein", "3En"}, {"ein", "3En"}, {"'ain", "3ayn"}, {"'ayn", "3ayn"},
      {"ain", "3ayn"}, {"ayn", "3ayn"}, {"eini", "3EnI"}, {"'eini", "3EnI"}, {"'aini", "3aynI"}, {"ayni", "3aynI"},
      {"albi", "2albI"}, {"alby", "2albI"}, {"qalbi", "qalbI"}, {"qalb", "qalb"}, {"alb", "2alb"},
      {"ana", "2anA"}, {"enta", "2inta"}, {"inta", "2inta"}, {"enti", "2inti"}, {"inti", "2inti"},
      {"anta", "2anta"}, {"anti", "2anti"}, {"wa", "wa"}, {"we", "wi"}, {"w", "wi"}, {"fi", "fI"}, {"min", "min"},
      {"ala", "3alA"}, {"'ala", "3alA"}, {"ila", "2ilA"}, {"hobb", "Hubb"}, {"hubb", "Hubb"}, {"hob", "Hubb"},
      {"hub", "Hubb"}, {"hubbi", "HubbI"}, {"hobbi", "HubbI"}, {"hayati", "HayAtI"}, {"rouhi", "rUHI"},
      {"ruhi", "rUHI"}, {"rouh", "rUH"}, {"ruh", "rUH"}, {"omri", "3umrI"}, {"'omri", "3umrI"}, {"'umri", "3umrI"},
      {"ah", "2Ah"}, {"aman", "2amAn"}, {"lamma", "lammA"}, {"ma", "mA"}, {"allah", "2aLLAh"}, {"yalla", "yaLLa"},
      {"yallah", "yaLLa"}, {"helwa", "Hilwa"}, {"helw", "Hilw"}, {"hilwa", "Hilwa"}, {"hilw", "Hilw"},
      {"layali", "layAlI"}, {"tarab", "Tarab"}, {"sabah", "SabAH"}, {"salam", "salAm"}, {"nour", "nUr"},
      {"nur", "nUr"}, {"noor", "nUr"}, {"wahdi", "waHdI"}, {"zein", "zEn"}, {"zayn", "zayn"}, {"zain", "zayn"},
      {"la", "lA"}, {"hawa", "hawA"}, {"gharam", "GarAm"}, {"gamil", "gamIl"}, {"jamil", "jamIl"},
      {"asmar", "2asmar"}, {"bahebbak", "baHibbak"}, {"bahibbak", "baHibbak"}, {"ahebbak", "2aHibbak"},
      {"uhibbuka", "2uHibbuka"}, {"rahim", "raHIm"}, {"illa", "2illA"}, {"jamal", "jamAl"}, {"man", "man"},
      {"li", "lI"}, {"hayat", "HayAt"}, {"ahlan", "2ahlan"}, {"marhaba", "marHaba"}, {"hal", "hal"},
      {"sabr", "Sabr"}, {"tal", "TAl"}, {"ba'd", "ba3d"}, {"ma'a", "ma3a"}, {"alf", "2alf"},
      {"shukran", "cukran"}, {"inshallah", "2incA2aLLAh"}, {"mashallah", "mAcA2aLLAh"},
      {"wallah", "waLLAhi"}, {"salaam", "salAm"}, {"alaikum", "3alaykum"}, {"alaykum", "3alaykum"},
      {"habibati", "HabIbatI"}, {"sahbi", "SAHbI"}, {"sadiqi", "SadIqI"}, {"masr", "maSr"}, {"misr", "miSr"},
  };
  return m;
}

// A romanised word (letters and apostrophes as written) as strict sounds. *article: it begins with the article
// written with its own vowel.
std::string romanToStrict(const U& word, bool* article) {
  *article = false;
  // (lower case; a capital S D T Z H inside a word, not all of it in capitals, is the emphatic)
  bool allCaps = true;
  for (char32_t c : word)
    if (c >= 'a' && c <= 'z') allCaps = false;
  U w;
  std::vector<char> inner;
  for (size_t i = 0; i < word.size(); ++i) {
    char32_t c = word[i];
    bool cap = false;
    if (c >= 'A' && c <= 'Z') {
      cap = !allCaps && i > 0 && word[i - 1] >= 'a' && word[i - 1] <= 'z';
      c += 32;
    } else if (c >= 0x1e00 && c <= 0x1eff && (c < 0x1e96 || c > 0x1e9f) && !(c & 1)) {
      ++c;  // (Ṣ ṣ)
    } else if (c >= 0x100 && c < 0x17f && !(c & 1)) {
      ++c;  // (Ā ā)
    }
    if (romanApostrophe(c)) c = (c == 0x2bf || c == 0x2018 || c == '`' || c == 0x2bb) ? U'\x2bf' : (c == 0x2be) ? U'\x2be' : U'\'';
    w.push_back(c);
    inner.push_back(cap);
  }
  std::string key;
  for (char32_t c : w) key += c == 0x2bf || c == 0x2be ? '\'' : c < 0x80 ? char(c) : '?';
  const auto& lex = romanLexicon();
  if (auto it = lex.find(key); it != lex.end()) return it->second;
  // (the article written on the word: al-, el-, il-, and the same taken into a sun letter: ash-shams)
  size_t from = 0;
  std::string head;
  if (w.size() >= 5 && (w[0] == 'a' || w[0] == 'e' || w[0] == 'i') && w[1] == 'l' && !romanVowel(w[2]) &&
      w[2] != 'l' && !romanApostrophe(w[2])) {
    const std::string rest = key.substr(2);
    head = std::string("2") + char(w[0] == 'i' ? 'i' : w[0]) + "l^";
    from = 2;
    *article = true;
    if (auto it = lex.find(rest); it != lex.end()) return head + it->second;
  }
  std::string s = head;
  const size_t n = w.size();
  auto at = [&](size_t i) { return i < n ? w[i] : char32_t(0); };
  for (size_t i = from; i < n;) {
    const char32_t c = w[i], d = at(i + 1);
    const bool nextV = romanVowel(d);
    const bool endOrCons = i + 2 >= n || !romanVowel(at(i + 2));
    auto two = [&](const char* out) { s += out; i += 2; };
    auto one = [&](const char* out) { s += out; i += 1; };
    if (c == 's' && d == 'h') { two("c"); continue; }
    if (c == 'c' && d == 'h') { two("c"); continue; }
    if (c == 'k' && d == 'h') { two("x"); continue; }
    if (c == 'g' && d == 'h') { two("G"); continue; }
    if (c == 't' && d == 'h') { two("v"); continue; }
    if (c == 'd' && d == 'h') { two("V"); continue; }
    if (c == 'd' && d == 'j') { two("j"); continue; }
    if (c == 'a' && d == 'a') { two("A"); continue; }
    if (c == 'e' && d == 'e') { two("I"); continue; }
    if (c == 'i' && d == 'i') { two("I"); continue; }
    if (c == 'o' && (d == 'o' || d == 'u')) { two("U"); continue; }
    if (c == 'u' && d == 'u') { two("U"); continue; }
    if (c == 'e' && (d == 'i' || d == 'y') && endOrCons) { two("E"); continue; }
    if (c == 'a' && (d == 'i' || d == 'y') && endOrCons && at(i + 2) != 'y') { two("ay"); continue; }
    if (c == 'a' && (d == 'u' || d == 'w') && endOrCons && at(i + 2) != 'w') { two("aw"); continue; }
    switch (c) {
      case 'a': one("a"); continue;
      case 'i': one("i"); continue;
      case 'u': one("u"); continue;
      case 'e': case 0xe9: case 0xe8: one("e"); continue;
      case 'o': one("o"); continue;
      case 0x101: case 0xe2: one("A"); continue;
      case 0x12b: case 0xee: one("I"); continue;
      case 0x16b: case 0xfb: one("U"); continue;
      case 0x113: case 0xea: one("E"); continue;
      case 0x14d: case 0xf4: one("O"); continue;
      case 'y':
        if (i + 1 == n && i > 0 && !romanVowel(w[i - 1])) { one("I"); continue; }  // ("alby")
        one("y");
        continue;
      case 0x2bf: one("3"); continue;
      case 0x2be: one("2"); continue;
      case '\'':  // (a plain apostrophe: the ayn where a word begins, the hamza inside it)
        one(i == 0 ? "3" : nextV || i + 1 == n ? "2" : "");
        continue;
      case 0x1e63: one("S"); continue;               // ṣ
      case 0x1e0d: one("D"); continue;               // ḍ
      case 0x1e6d: one("T"); continue;               // ṭ
      case 0x1e93: one("Z"); continue;               // ẓ
      case 0x1e25: one("H"); continue;               // ḥ
      case 0x161: one("c"); continue;                // š
      case 0x1e7: case 0x11f: one("j"); continue;    // ǧ ğ
      case 0x121: one("G"); continue;                // ġ
      case 0x1e2b: case 0x1e96: one("x"); continue;  // ḫ ẖ
      case 0x1e6f: one("v"); continue;               // ṯ
      case 0x1e0f: one("V"); continue;               // ḏ
      case 'c': one("k"); continue;
      case 'x': one("x"); continue;
      case 'v': one("f"); continue;
      default: break;
    }
    if (c < 0x80 && std::strchr("btdkgfszmnlrwhjqp", int(c))) {
      const char em = c == 's' ? 'S' : c == 'd' ? 'D' : c == 't' ? 'T' : c == 'z' ? 'Z' : c == 'h' ? 'H' : 0;
      s += inner[i] && em ? em : char(c);
    }
    ++i;
  }
  return s;
}

// ---------------------------------------------------------------------------------------------------------------
// From strict sounds to the dialect's, the stress, the IPA.

struct Seg {
  char s = 0;  // consonants as strict, after the dialect ('J' ʤ, 'j' ʒ, 'g', 'Q' q, '2'); vowels a i u e o;
               // '#' the ta marbuta's marker (after its t), '~' a case ending's
  bool vowel = false, lng = false;
  int dark = 0;  // a vowel: 2 beside an emphatic, 1 beside a back consonant, -1 beside the ayn or ħ
};

// The strict word said in the dialect: its sounds in order.
std::vector<Seg> say(const std::string& in, Dialect dia) {
  // (the ta marbuta: its t, then its marker; the tanwin's n)
  std::string t;
  for (char c : in) {
    if (c == '#') t += "t#";
    else if (c == '%') t += 'n';
    else t += c;
  }
  // (the article's l into a sun letter)
  std::string s;
  for (size_t i = 0; i < t.size(); ++i) {
    if (t[i] != '^') { s += t[i]; continue; }
    const char next = i + 1 < t.size() ? t[i + 1] : 0;
    if (!s.empty() && s.back() == 'l' && sunLetter(next) && next != 'l') {
      s.back() = next;
      if (i + 2 < t.size() && t[i + 2] == next) ++i;  // (already doubled by its shadda)
    } else if (!s.empty() && s.back() == 'l' && next == 'l' && i + 2 < t.size() && t[i + 2] == 'l') {
      ++i;
    }
  }
  std::vector<Seg> out;
  const bool colloquial = dia != kFus;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i], d = i + 1 < s.size() ? s[i + 1] : 0, e = i + 2 < s.size() ? s[i + 2] : 0;
    Seg g;
    if (c == '#' || c == '~') {
      g.s = c;
      out.push_back(g);
      continue;
    }
    if (isV(c)) {
      g.vowel = true;
      g.lng = isLongV(c);
      g.s = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      // (ay and aw before a consonant or the end: in Egypt and the Levant a long e, a long o)
      if (colloquial && c == 'a' && (d == 'y' || d == 'w') && !isV(e) && e != d) {
        g.s = d == 'y' ? 'e' : 'o';
        g.lng = true;
        ++i;
      }
      out.push_back(g);
      continue;
    }
    if (!isC(c)) continue;
    switch (c) {
      case 'q': g.s = colloquial ? '2' : 'Q'; break;
      case 'j': g.s = dia == kEg ? 'g' : dia == kLev ? 'j' : 'J'; break;
      case 'v': g.s = colloquial ? 's' : 'v'; break;
      case 'V': g.s = colloquial ? 'z' : 'V'; break;
      default: g.s = c; break;
    }
    out.push_back(g);
  }
  // (the vowels' colour by their neighbours)
  const int n = static_cast<int>(out.size());
  for (int i = 0; i < n; ++i) {
    if (!out[i].vowel) continue;
    int dark = 0;
    const int reach = colloquial ? 3 : 1;
    for (int k = std::max(0, i - reach); k <= std::min(n - 1, i + reach); ++k)
      if (emphatic(out[k].s) && !out[k].vowel) dark = 2;
    if (!dark)
      for (int k = std::max(0, i - 1); k <= std::min(n - 1, i + 1); ++k) {
        const char x = out[k].s;
        if (!out[k].vowel && (x == 'Q' || x == 'x' || x == 'G' || (x == 'r' && out[i].s != 'i'))) dark = 1;
      }
    if (!dark)
      for (int k = std::max(0, i - 1); k <= std::min(n - 1, i + 1); ++k)
        if (!out[k].vowel && (out[k].s == '3' || out[k].s == 'H')) dark = -1;
    out[i].dark = dark;
  }
  return out;
}

// The stressed vowel (its index in segs; -1 none): a last syllable with a long vowel and a consonant, or two
// consonants; else a heavy one before the last; else the third from the end (Cairo's and the Levant's: the one
// before the last when a heavy syllable stands before it). The ta marbuta's t at the word's end does not count.
// skip: the vowels of the article or a prefix with it (wal- bil-), never stressed.
int stressOf(const std::vector<Seg>& segs, Dialect dia, int skip) {
  std::vector<int> vow;
  std::vector<int> coda;  // consonants after each vowel that close its syllable
  std::vector<int> cons;
  for (size_t i = 0; i < segs.size(); ++i) {
    if (segs[i].s == '#' || segs[i].s == '~') continue;
    if (segs[i].s == 't' && i + 1 < segs.size() && segs[i + 1].s == '#') {
      bool after = false;
      for (size_t k = i + 2; k < segs.size(); ++k) after = after || segs[k].vowel;
      if (!after) continue;
    }
    if (segs[i].vowel) {
      vow.push_back(static_cast<int>(i));
      cons.push_back(0);
    } else if (!cons.empty()) {
      ++cons.back();
    }
  }
  if (static_cast<int>(vow.size()) > skip && skip > 0) {
    vow.erase(vow.begin(), vow.begin() + skip);
    cons.erase(cons.begin(), cons.begin() + skip);
  }
  const int nv = static_cast<int>(vow.size());
  if (nv == 0) return -1;
  coda.resize(nv);
  for (int k = 0; k < nv; ++k) coda[k] = k + 1 < nv ? std::max(0, cons[k] - 1) : cons[k];
  auto heavy = [&](int k) { return segs[vow[k]].lng || coda[k] > 0; };
  auto super = [&](int k) { return (segs[vow[k]].lng && coda[k] > 0) || coda[k] >= 2; };
  int at;
  if (nv == 1) at = 0;
  else if (super(nv - 1)) at = nv - 1;
  else if (heavy(nv - 2) || nv == 2) at = nv - 2;
  else if (dia != kFus && nv >= 3 && heavy(nv - 3)) at = nv - 2;
  else at = nv - 3;
  return vow[at];
}

// A sound's IPA. trilled: one half of a doubled r.
std::string ipaOf(const Seg& g, Dialect dia, bool trilled) {
  if (g.vowel) {
    static const float kFront = param("AR_A_FRONT", 1.0f);  // 1: Egypt's and the Levant's a fronted beside plain sounds
    std::string v;
    switch (g.s) {
      case 'a':
        if (g.dark == 2) v = "ɑ";
        else if (g.dark == 1) v = "a̠";
        else if (g.dark == 0 && dia != kFus && kFront > 0) v = "a̟";
        else v = "a";
        break;
      case 'i': v = g.lng ? "i" : "ɪ"; if (g.dark == 2) v += "̠"; break;
      case 'u': v = g.lng ? "u" : "ʊ"; if (g.dark == 2) v += "̞"; break;
      case 'e': v = "e"; break;
      case 'o': v = "o"; break;
      default: return "";
    }
    if (g.lng) v += "ː";
    return v;
  }
  switch (g.s) {
    case 'b': return "b";
    case 'p': return "p";
    case 't': return "t";
    case 'd': return "d";
    case 'k': return "k";
    case 'g': return "ɡ";
    case 'f': return "f";
    case 's': return "s";
    case 'z': return "z";
    case 'c': return "ʃ";
    case 'j': return "ʒ";
    case 'J': return "ʤ";
    case 'm': return "m";
    case 'n': return "n";
    case 'l': return "l";
    case 'L': return "lˤ";
    case 'r': return trilled ? "r" : "ɾ";
    case 'w': return "w";
    case 'y': return "j";
    case 'h': return "h";
    case 'x': return "x";
    case 'G': return "ɣ";
    case 'v': return "θ";
    case 'V': return "ð";
    case 'S': return "sˤ";
    case 'D': return "dˤ";
    case 'T': return "tˤ";
    case 'Z': return dia == kFus ? "ðˤ" : "zˤ";
    case 'Q': return "q";
    case 'H': return "ħ";
    case '3': return "ʕ";
    case '2': return "ʔ";
    default: return "";
  }
}

bool hasArabicLetters(std::string_view word) {
  for (char32_t c : lowerLetters(word))
    if (arLetter(c) || arMark(c) || c == 0x622) return true;
  return false;
}

std::vector<std::string> arRules(std::string_view word, Dialect dia) {
  bool article = false;
  std::string strict;
  if (!word.empty() && word[0] == '@') {  // (the number speller's and the tables' words: strict as they stand)
    strict = std::string(word.substr(1));
    if (dia != kFus && strict.compare(0, 4, "2al^") == 0) strict[1] = 'e';
    article = strict.compare(0, 4, "2al^") == 0 || strict.compare(0, 4, "2el^") == 0;
  } else if (hasArabicLetters(word)) {
    U w;
    for (char32_t c : lowerLetters(word))
      if (arLetter(c) || arMark(c) || c == 0x622) w.push_back(c);
    strict = scriptToStrict(w, dia, &article);
  } else {
    U w;
    for (char32_t c : lowerLetters(word)) w.push_back(c);
    // (the reader lowers nothing for the rules: the capitals as written)
    U raw;
    for (size_t i = 0; i < word.size();) {
      const unsigned char b = static_cast<unsigned char>(word[i]);
      const size_t len = b < 0x80 ? 1 : b < 0xe0 ? 2 : b < 0xf0 ? 3 : 4;
      const U part = lowerLetters(word.substr(i, len));
      char32_t c = part.empty() ? 0 : part[0];
      if (b >= 'A' && b <= 'Z') c = b;  // (keep an ASCII capital: an emphatic inside a word)
      raw.push_back(c);
      i += len;
    }
    strict = romanToStrict(raw, &article);
  }
  const std::vector<Seg> segs = say(strict, dia);
  int skip = 0;  // (the vowels before the article's ^)
  if (const size_t c = strict.find('^'); c != std::string::npos)
    for (size_t k = 0; k < c; ++k) skip += isV(strict[k]);
  const int sv = stressOf(segs, dia, skip);
  std::vector<std::string> out;
  if (article && !segs.empty() && segs[0].s == '2') out.push_back(kWasl);
  for (size_t i = 0; i < segs.size(); ++i) {
    const Seg& g = segs[i];
    if (g.s == '#') { out.push_back(kMarbuta); continue; }
    if (g.s == '~') { out.push_back(kEnding); continue; }
    if (g.s == '2' && !g.vowel) {
      // (the hamza: a hard onset of the vowel after it; before a consonant or at the end not said)
      size_t k = i + 1;
      while (k < segs.size() && (segs[k].s == '#' || segs[k].s == '~')) ++k;
      if (k >= segs.size() || !segs[k].vowel) continue;
    }
    const bool trilled = g.s == 'r' && ((i > 0 && segs[i - 1].s == 'r') || (i + 1 < segs.size() && segs[i + 1].s == 'r'));
    std::string ipa = ipaOf(g, dia, trilled);
    if (ipa.empty()) continue;
    if (static_cast<int>(i) == sv) ipa = "ˈ" + ipa;
    out.push_back(ipa);
  }
  return out;
}

std::vector<std::string> arEgypt(std::string_view w, std::string_view) { return arRules(w, kEg); }
std::vector<std::string> arFusha(std::string_view w, std::string_view) { return arRules(w, kFus); }
std::vector<std::string> arLevant(std::string_view w, std::string_view) { return arRules(w, kLev); }

bool isMarker(const std::string& s) { return s == kMarbuta || s == kWasl || s == kEnding; }

// Across the words of a phrase: the case endings (said inside the phrase, the pausal form at its end), the ta
// marbuta's t (said before a vowel ending or a word with the article), the article's hamza and vowel (not said
// inside a phrase; its vowel not after a vowel, the long vowel before it short); the markers out.
void arSandhi(std::vector<std::vector<std::string>>& words) {
  static const int kCase = static_cast<int>(param("AR_CASE", 1.0f));  // 1: the written case endings inside a phrase
  const size_t n = words.size();
  auto firstSound = [](const std::vector<std::string>& w) {
    size_t f = 0;
    while (f < w.size() && (w[f] == "ˈ" || w[f] == kWasl)) ++f;
    return f;
  };
  for (size_t i = 0; i < n; ++i) {
    std::vector<std::string>& w = words[i];
    const bool last = i + 1 == n;
    bool nextArticle = false;
    if (!last)
      for (const std::string& s : words[i + 1]) {
        if (s == "ˈ") continue;
        nextArticle = s == kWasl;
        break;
      }
    // (the case ending)
    bool vowelEnding = false;
    for (size_t k = 0; k < w.size(); ++k) {
      if (w[k] != kEnding) continue;
      const bool marbuta = k > 0 && w[k - 1] == kMarbuta;
      if (last || kCase <= 0) {
        // (the pausal form: -an a long a, unless on a ta marbuta; any other ending gone)
        const bool an = k + 2 < w.size() && (w[k + 1].compare(0, 1, "a") == 0 || w[k + 1].compare(0, 2, "ɑ") == 0) &&
                        w[k + 2] == "n";
        w.resize(k);
        if (an && !marbuta) w.push_back("aː");
      } else {
        vowelEnding = true;
        w.erase(w.begin() + static_cast<long>(k));
      }
      break;
    }
    // (the ta marbuta: its t before a vowel ending or the article's word; else -a)
    for (size_t k = 0; k < w.size(); ++k) {
      if (w[k] != kMarbuta) continue;
      const bool keep = vowelEnding || (nextArticle && !last);
      w.erase(w.begin() + static_cast<long>(k));
      if (!keep && k > 0 && w[k - 1] == "t" && k == w.size()) w.erase(w.begin() + static_cast<long>(k - 1));
      break;
    }
    // (the article's hamzat al-wasl inside the phrase)
    if (!w.empty() && w[0] == kWasl) {
      w.erase(w.begin());
      if (i > 0) {
        const size_t f = firstSound(w);
        if (f < w.size() && w[f] == "ʔ") {
          w.erase(w.begin() + static_cast<long>(f));
          std::vector<std::string>& p = words[i - 1];
          if (!p.empty() && ipaVowel(p.back()) && f < w.size() && ipaVowel(w[f])) {
            w.erase(w.begin() + static_cast<long>(f));
            const size_t len = p.back().size();
            if (len > 2 && p.back().compare(len - 2, 2, "ː") == 0) p.back().resize(len - 2);
          }
        }
      }
    }
    for (size_t k = w.size(); k-- > 0;)
      if (isMarker(w[k])) w.erase(w.begin() + static_cast<long>(k));
  }
  // (the stress mark before the stressed syllable's one consonant: the reader's onset by sonority took l w as one)
  for (std::vector<std::string>& w : words) {
    size_t m = 0;
    while (m < w.size() && w[m] != "ˈ") ++m;
    if (m >= w.size()) continue;
    size_t v = m + 1;
    while (v < w.size() && !ipaVowel(w[v])) ++v;
    if (v >= w.size()) continue;
    bool before = false;  // (a vowel before the mark: not the word's first syllable, whose onset is all of it)
    for (size_t k = 0; k < m; ++k) before = before || ipaVowel(w[k]);
    const size_t want = v > m + 1 ? v - 1 : v;
    if (!before || want == m + 1) continue;
    w.erase(w.begin() + static_cast<long>(m));
    w.insert(w.begin() + static_cast<long>(want - 1), "ˈ");
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Numbers (the classical language's, as counted; each word strict after '@').

const char* const kArUnits[10] = {"@Sifr", "@wAHid", "@2ivnAn", "@valAva", "@2arba3a", "@xamsa", "@sitta", "@sab3a",
                                  "@vamAniya", "@tis3a"};
const char* const kArTeens[10] = {"@3acara", "@2aHada", "@2ivnA", "@valAvata", "@2arba3ata", "@xamsata", "@sittata",
                                  "@sab3ata", "@vamAniyata", "@tis3ata"};
const char* const kArTens[10] = {"", "", "@3icrUn", "@valAvUn", "@2arba3Un", "@xamsUn", "@sittUn", "@sab3Un",
                                 "@vamAnUn", "@tis3Un"};
const char* const kArHundreds[10] = {"", "@mi2a", "@mi2atAn", "@valAvumi2a", "@2arba3umi2a", "@xamsumi2a",
                                     "@sittumi2a", "@sab3umi2a", "@vamAnimi2a", "@tis3umi2a"};

void arBelow1000(unsigned v, std::vector<std::string>& out) {
  const unsigned h = v / 100, r = v % 100;
  if (h) out.push_back(kArHundreds[h]);
  if (!r) return;
  if (h) out.push_back("@wa");
  if (r < 10) {
    out.push_back(kArUnits[r]);
  } else if (r < 20) {
    out.push_back(kArTeens[r - 10]);
    if (r > 10) out.push_back("@3acar");
  } else {
    if (r % 10) { out.push_back(kArUnits[r % 10]); out.push_back("@wa"); }
    out.push_back(kArTens[r / 10]);
  }
}

// A count of thousands or millions: 1 the word, 2 its dual, 3-10 the unit with the plural, more the singular.
void arScale(unsigned long long k, const char* one, const char* two, const char* plural, std::vector<std::string>& out) {
  if (k == 1) { out.push_back(one); return; }
  if (k == 2) { out.push_back(two); return; }
  if (k <= 10) {
    out.push_back(std::string(k == 10 ? "@3acar" : kArUnits[k]) + (k == 10 ? "at" : "t"));
    out.push_back(plural);
    return;
  }
  arBelow1000(static_cast<unsigned>(k % 1000), out);
  out.push_back(one);
}

void arSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back(kArUnits[0]); return; }
  bool any = false;
  if (n >= 1000000000ull) {
    arScale(n / 1000000000ull, "@milyAr", "@milyArAn", "@milyArAt", out);
    n %= 1000000000ull;
    any = true;
  }
  if (n >= 1000000) {
    if (any) out.push_back("@wa");
    arScale(n / 1000000, "@milyUn", "@milyUnAn", "@malAyIn", out);
    n %= 1000000;
    any = true;
  }
  if (n >= 1000) {
    if (any) out.push_back("@wa");
    arScale(n / 1000, "@2alf", "@2alfAn", "@2AlAf", out);
    n %= 1000;
    any = true;
  }
  if (n) {
    if (any) out.push_back("@wa");
    arBelow1000(static_cast<unsigned>(n), out);
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Abbreviations, letters, question words, settings.

const char* const kArAbbrev[][2] = {
    {"د", "@duktUr"}, {"ص", "@SafHa#"}, {"م", "@mIlAdI"}, {"هـ", "@hijrI"}, {"km", "@kIlUmitr"},
    {"kg", "@kIlUgrAm"}, {"cm", "@santImitr"}, {"mm", "@millImitr"}, {"min", "@daqIqa#"}, {"h", "@sA3a#"}};
const char* const kArLetterNames[26] = {"@2ay", "@bI", "@sI", "@dI", "@2I", "@2if", "@jI", "@2itc", "@2Ay", "@jAy",
                                        "@kAy", "@2il", "@2im", "@2in", "@2U", "@pI", "@kyU", "@2Ar", "@2is", "@tI",
                                        "@yU", "@fI", "@dablyU", "@2iks", "@wAy", "@zId"};
const char* const kArWh[] = {"ماذا", "لماذا", "متى", "أين", "اين", "كيف", "كم", "من", "ما", "أي", "اي", "ايه", "ليه",
                             nullptr};
const char* const kArUnstressed[] = {"@wa", "و", "في", "فى", "من", "على", "إلى", "الى", "عن", "لا", "ما", "يا", "أن",
                                     "ان", "إن", "قد", "لم", "لن", "هل", "أو", "او", "ثم", "بل", "مع", nullptr};

void arSetup(Synth& s) {
  s.setSpellingRules(false);  // the rules' phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);
  // 1: t k released with a breath puff, as Arabic's are (the dictionary words 20.4 % against 18.8 % without, within
  // the noise; 0: pajupilli's unaspirated ones)
  static const float kAsp = param("AR_ASPIRATE", 1.0f);
  s.setAspiration(kAsp > 0);
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);  // the frication level the English reader uses
  s.setFricationGain(kFric);
}

}  // namespace

Language arabicLanguage(const char* code, int dialect) {
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = dialect == kFus ? arFusha : dialect == kLev ? arLevant : arEgypt;
  l.sandhi = arSandhi;
  l.spell = arSpell;
  l.decimalWord = "@fASila#";
  l.decimalSep = '.';
  l.groupSep = ',';
  l.abbrev = kArAbbrev;
  l.abbrevCount = sizeof(kArAbbrev) / sizeof(kArAbbrev[0]);
  l.letterNames = kArLetterNames;
  l.unstressed = kArUnstressed;
  l.whFall = kArWh;
  l.setup = arSetup;
  l.percentWords = "@bil^mi2a#";
  l.andWord = "@wa";
  l.plusWord = "@zA2id";
  return l;
}

}  // namespace puhuja
