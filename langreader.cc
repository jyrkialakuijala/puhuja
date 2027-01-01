#include "langreader.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>

#include "inflate.h"
#include "language.h"
#include "params.h"

namespace puhuja {

// The tables tools/lang_build.py writes (<lang>_data.inc): tokens (IPA, a stressed vowel with its mark), the letters
// beyond a-z and their key bytes, the letter rules and the per-word edit scripts (both raw-deflate compressed).
struct LangTables {
  const char* code;
  const char* stress;  // where a word without a stressed vowel gets one: "penult", "final", "initial"
  const char* const* tokens;
  size_t tokenCount;
  const char* const (*letters)[2];
  size_t letterCount;
  const unsigned char* rules;
  size_t rulesZ, rulesSize;
  const unsigned char* exceptions;
  size_t exceptionsZ, exceptionsSize;
};

namespace {
#include "it_data.inc"
#include "de_data.inc"
#include "fr_data.inc"
}  // namespace

// ---------------------------------------------------------------------------
// Languages

// struct Language: language.h.

namespace {

// -------------------------------- Italian

const char* const kItUnits[20] = {"zero", "uno", "due", "tre", "quattro", "cinque", "sei", "sette", "otto", "nove",
                                  "dieci", "undici", "dodici", "tredici", "quattordici", "quindici", "sedici",
                                  "diciassette", "diciotto", "diciannove"};
const char* const kItTens[10] = {"", "", "venti", "trenta", "quaranta", "cinquanta", "sessanta", "settanta", "ottanta",
                                 "novanta"};

// 1-999 as one word (ventitré, centottanta, novecentonovantanove).
std::string itBelow1000(unsigned n) {
  std::string s;
  const unsigned h = n / 100, r = n % 100;
  if (h) s = h == 1 ? "cento" : std::string(kItUnits[h]) + "cento";
  if (r) {
    std::string t;
    if (r < 20) {
      t = kItUnits[r];
    } else {
      t = kItTens[r / 10];
      const unsigned u = r % 10;
      if (u == 1 || u == 8) t.pop_back();  // ventuno, ventotto
      if (u == 3) t += "tré";
      else if (u) t += kItUnits[u];
    }
    if (h && t.compare(0, 3, "ott") == 0) s.pop_back();  // centotto, centottanta
    if (h && r == 3) t = "tré";  // centotré
    s += t;
  }
  return s;
}

// 1-999 as words: the hundreds and the rest apart (novecento ottantaquattro), each a word of the lexicon.
void itBelow1000Words(unsigned n, std::vector<std::string>& out) {
  const unsigned h = n / 100, r = n % 100;
  if (h && r) {
    out.push_back(itBelow1000(h * 100));
    out.push_back(itBelow1000(r));
  } else {
    out.push_back(itBelow1000(n));
  }
}

void itSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back("zero"); return; }
  static const unsigned long long kBillion = 1000000000ull;
  if (n >= kBillion) {
    const unsigned long long b = n / kBillion;
    if (b == 1) { out.push_back("un"); out.push_back("miliardo"); }
    else { itSpell(b, out); out.push_back("miliardi"); }
    n %= kBillion;
    if (!n) return;
  }
  if (n >= 1000000) {
    const unsigned long long m = n / 1000000;
    if (m == 1) { out.push_back("un"); out.push_back("milione"); }
    else { itSpell(m, out); out.push_back("milioni"); }
    n %= 1000000;
    if (!n) return;
  }
  if (n >= 1000) {
    const unsigned k = static_cast<unsigned>(n / 1000);
    if (k == 1) {
      out.push_back("mille");
    } else {
      std::string s = itBelow1000(k);
      if (s.size() >= 3 && s.compare(s.size() - 3, 3, "uno") == 0) s.pop_back();  // ventunmila
      out.push_back(s + "mila");
    }
    n %= 1000;
    if (!n) return;
  }
  itBelow1000Words(static_cast<unsigned>(n), out);
}

const char* const kItAbbrev[][2] = {
    {"sig", "signor"}, {"sigg", "signori"}, {"sigra", "signora"}, {"dott", "dottor"}, {"dottssa", "dottoressa"},
    {"dr", "dottor"}, {"prof", "professor"}, {"ing", "ingegner"}, {"avv", "avvocato"},
    {"ecc", "eccetera"}, {"etc", "eccetera"}, {"es", "esempio"}, {"pag", "pagina"}, {"pagg", "pagine"},
    {"n", "numero"}, {"art", "articolo"}, {"tel", "telefono"}, {"vol", "volume"}, {"cap", "capitolo"},
    {"ca", "circa"}, {"sec", "secolo"}, {"s", "san"}, {"km", "chilometri"}, {"kg", "chili"}, {"cm", "centimetri"},
    {"mm", "millimetri"}, {"min", "minuti"}, {"h", "ore"}, {"spett", "spettabile"},
    {"gen", "gennaio"}, {"feb", "febbraio"}, {"mar", "marzo"}, {"apr", "aprile"}, {"giu", "giugno"},
    {"lug", "luglio"}, {"ago", "agosto"}, {"set", "settembre"}, {"ott", "ottobre"}, {"nov", "novembre"},
    {"dic", "dicembre"}};
const char* const kItLetterNames[26] = {"a", "bi", "ci", "di", "e", "effe", "gi", "acca", "i", "i lunga", "cappa",
                                        "elle", "emme", "enne", "o", "pi", "cu", "erre", "esse", "ti", "u", "vu",
                                        "doppia vu", "ics", "ipsilon", "zeta"};
// Words after which the next word's first consonant is long (raddoppiamento sintattico; standard Italian).
const char* const kItUnstressed[] = {
    "il", "lo", "la", "i", "gli", "le", "un", "uno", "una", "di", "a", "da", "in", "con", "su", "per", "tra", "fra",
    "e", "ed", "o", "od", "ma", "che", "se", "non", "mi", "ti", "si", "ci", "vi", "ne", "del", "dello", "della", "dei",
    "degli", "delle", "al", "allo", "alla", "ai", "agli", "alle", "dal", "dallo", "dalla", "dai", "dagli", "dalle",
    "nel", "nello", "nella", "nei", "negli", "nelle", "sul", "sullo", "sulla", "sui", "sugli", "sulle", "col", "coi",
    "ad", "anche", "come", "quando", "perché", "cui", "chi", nullptr};
const char* const kItRsTriggers[] = {"a", "e", "o", "da", "tra", "fra", "ma", "che", "se", "né", "è", "più", "può",
                                     "già", "là", "lì", "qui", "qua", "tre", "re", "blu", "su", "fu", "sì", "ciò",
                                     "chi", "ho", "ha", "fa", "va", "sta", "dà", "do", "so", "sa", "come", "dove",
                                     "qualche", "sopra", nullptr};

void itSetup(Synth& s) {
  s.setSpellingRules(false);  // the lexicon's phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);          // a clear l
  static const float kAsp = param("IT_ASPIRATE", 1.0f);  // 1: p t k released with a breath puff (0: unaspirated, as Italian is)
  s.setAspiration(kAsp > 0);  // unaspirated p t k
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);  // the frication level the English reader uses
  s.setFricationGain(kFric);
  Synth::IpaReadings r;
  r.closeMid = true;  // close e o, beside ɛ ɔ
  r.hissedV = true;  // v after a pause
  r.closeE = 0.5f;    // raised as far as the German e, final e is heard as i ("matrice" as "matrici")
  s.setIpaReadings(r);
}

// -------------------------------- German

const char* const kDeUnits[20] = {"null", "eins", "zwei", "drei", "vier", "fünf", "sechs", "sieben", "acht", "neun",
                                  "zehn", "elf", "zwölf", "dreizehn", "vierzehn", "fünfzehn", "sechzehn", "siebzehn",
                                  "achtzehn", "neunzehn"};
const char* const kDeTens[10] = {"", "", "zwanzig", "dreißig", "vierzig", "fünfzig", "sechzig", "siebzig", "achtzig",
                                 "neunzig"};

// 1-999 as one word of pieces joined by '+', each a word of the lexicon (drei+hundert+vier+und+zwanzig); a final
// one is "eins" (hunderteins), before a multiplier "ein" (einundzwanzigtausend).
std::string deBelow1000(unsigned n, bool beforeMultiplier) {
  std::string s;
  auto add = [&s](const char* w) {
    if (!s.empty()) s += '+';
    s += w;
  };
  const unsigned h = n / 100, r = n % 100;
  if (h) {
    if (h > 1) add(kDeUnits[h]);
    add("hundert");
  }
  if (r == 1) {
    add(beforeMultiplier ? "ein" : "eins");
  } else if (r && r < 20) {
    add(kDeUnits[r]);
  } else if (r) {
    const unsigned u = r % 10;
    if (u) {
      add(u == 1 ? "ein" : kDeUnits[u]);
      add("und");
    }
    add(kDeTens[r / 10]);
  }
  return s;
}

// Cardinals: a word per thousands group (zwei+tausend drei+hundert).
void deSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back("null"); return; }
  static const unsigned long long kBillion = 1000000000ull;
  auto big = [&out](unsigned long long m, const char* one, const char* many) {
    if (m == 1) {
      out.push_back("eine");
      out.push_back(one);
    } else {
      deSpell(m, out);
      out.push_back(many);
    }
  };
  if (n >= kBillion) {
    big(n / kBillion, "milliarde", "milliarden");
    n %= kBillion;
    if (!n) return;
  }
  if (n >= 1000000) {
    big(n / 1000000, "million", "millionen");
    n %= 1000000;
    if (!n) return;
  }
  if (n >= 1000) {
    const unsigned k = static_cast<unsigned>(n / 1000);
    out.push_back(k == 1 ? std::string("tausend") : deBelow1000(k, true) + "+tausend");
    n %= 1000;
    if (!n) return;
  }
  out.push_back(deBelow1000(static_cast<unsigned>(n), false));
}

// A year 1100-1999 (four digits without a separator) by the hundreds: neunzehn+hundert+neun+und+sechzig.
void deYear(unsigned long long n, std::vector<std::string>& out) {
  out.push_back(std::string(kDeUnits[n / 100]) + "+hundert" + (n % 100 ? "+" + deBelow1000(n % 100, false) : ""));
}

const char* const kDeAbbrev[][2] = {
    {"usw", "und so weiter"}, {"bzw", "beziehungsweise"}, {"dr", "doktor"}, {"nr", "nummer"}, {"ca", "zirka"},
    {"etc", "et cetera"}, {"evtl", "eventuell"}, {"ggf", "gegebenenfalls"}, {"inkl", "inklusive"},
    {"str", "straße"}, {"mio", "millionen"}, {"mrd", "milliarden"}, {"prof", "professor"}, {"hr", "herr"},
    {"hrn", "herrn"}, {"fr", "frau"}, {"jh", "jahrhundert"}, {"km", "kilometer"}, {"kg", "kilogramm"},
    {"cm", "zentimeter"}, {"mm", "millimeter"}, {"min", "minuten"}, {"h", "stunden"}, {"std", "stunden"},
    {"tel", "telefon"}, {"vgl", "vergleiche"}, {"bspw", "beispielsweise"}, {"sog", "sogenannte"},
    {"zzgl", "zuzüglich"}, {"st", "sankt"}, {"abs", "absatz"}, {"bd", "band"}, {"jan", "januar"},
    {"feb", "februar"}, {"aug", "august"}, {"sept", "september"}, {"okt", "oktober"}, {"nov", "november"},
    {"dez", "dezember"}};
const char* const kDeMultiAbbrev[][2] = {
    {"z.b.", "zum beispiel"}, {"d.h.", "das heißt"}, {"u.a.", "unter anderem"}, {"z.t.", "zum teil"},
    {"u.u.", "unter umständen"}, {"v.a.", "vor allem"}, {"s.o.", "siehe oben"}, {"s.u.", "siehe unten"},
    {"o.ä.", "oder ähnliches"}, {"i.d.r.", "in der regel"}, {"u.s.w.", "und so weiter"}, {"m.e.", "meines erachtens"},
    {"z.zt.", "zurzeit"}};
const char* const kDeLetterNames[26] = {"ah", "beh", "zeh", "deh", "eh", "eff", "geh", "hah", "ih", "jott", "kah",
                                        "ell", "emm", "enn", "oh", "peh", "kuh", "err", "ess", "teh", "uh", "fau",
                                        "weh", "ix", "ypsilon", "zett"};
const char* const kDeUnstressed[] = {
    "der", "die", "das", "den", "dem", "des", "ein", "eine", "einen", "einem", "einer", "eines", "und", "oder", "aber",
    "zu", "zum", "zur", "im", "in", "am", "an", "auf", "aus", "bei", "beim", "mit", "nach", "von", "vom", "für", "um",
    "ist", "sind", "war", "hat", "es", "er", "sie", "ich", "du", "wir", "ihr", "man", "sich", "mich", "mir", "dich",
    "dir", "uns", "euch", "ihm", "ihn", "als", "wie", "dass", "so", "wenn", "ob", "doch", nullptr};
const char* const kDeWh[] = {"wer", "wen", "wem", "wessen", "was", "wo", "wann", "warum", "wieso", "weshalb",
                             "weswegen", "wie", "welche", "welcher", "welches", "welchen", "welchem", "woher",
                             "wohin", "womit", "wozu", "wofür", "worüber", "wovon", "worauf", "woran", nullptr};

void deSetup(Synth& s) {
  s.setSpellingRules(false);  // the lexicon's phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);          // a clear l
  static const float kAsp = param("DE_ASPIRATE", 1.0f);  // p t k released with a breath puff, as German has them
  s.setAspiration(kAsp > 0);
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);
  s.setFricationGain(kFric);
  static const float kYI = param("DE_Y_I_MIX", 0.35f);  // ü's tongue toward i's
  s.setFrontRoundedI(kYI);
  Synth::IpaReadings r;
  r.closeMid = true;
  r.germanShort = true;  // ɔ ʊ ɛ
  r.germanSch = true;  // ʃ: LINE_DE_SH_LOWER, LINE_DE_SH_FORWARD
  r.hissedV = true;  // v after a pause
  s.setIpaReadings(r);
}

// -------------------------------- French

// A word starting with '/' is IPA as it stands (the number words whose sound depends on the next one: vingt-deux
// vɛ̃t, dix-sept dis, six cents si).
const char* const kFrUnits[20] = {"zéro", "un", "deux", "trois", "quatre", "cinq", "six", "sept", "huit", "neuf",
                                  "dix", "onze", "douze", "treize", "quatorze", "quinze", "seize", "", "", ""};
const char* const kFrTens[7] = {"", "", "vingt", "trente", "quarante", "cinquante", "soixante"};

// 1-99 (soixante et onze, quatre-vingt-dix-sept), each part a word.
void frBelow100(unsigned n, std::vector<std::string>& out) {
  auto teen = [&](unsigned r) {  // 0-19
    if (r < 17) { out.push_back(kFrUnits[r]); return; }
    out.push_back(r == 17 ? "/dis" : "/diz");  // dix-sept dissɛt, dix-huit dizɥit, dix-neuf diznœf
    out.push_back(kFrUnits[r - 10]);
  };
  if (n < 20) { teen(n); return; }
  if (n < 70) {
    const unsigned u = n % 10;
    out.push_back(n / 10 == 2 && u > 1 ? "/vɛ̃t" : kFrTens[n / 10]);  // vingt-deux: the t said
    if (u == 1) out.push_back("et");
    if (u) out.push_back(kFrUnits[u]);
    return;
  }
  if (n < 80) {
    out.push_back("soixante");
    if (n == 71) out.push_back("et");
    teen(n - 60);
    return;
  }
  out.push_back("/katʁə");  // quatre-vingts: katʁəvɛ̃
  out.push_back(n == 80 ? "vingts" : n == 81 ? "/vɛ̃" : "vingt");  // quatre-vingt-un: no liaison
  if (n > 80) teen(n - 80);
}

void frBelow1000(unsigned n, std::vector<std::string>& out) {
  const unsigned h = n / 100, r = n % 100;
  if (h) {
    if (h > 1) frBelow100(h, out);
    out.push_back(h > 1 && !r ? "cents" : (r == 1 || r == 11) ? "/sɑ̃" : "cent");  // cent un: no liaison
  }
  if (r) frBelow100(r, out);
}

// Six, huit and dix before a consonant lose their last sound (six cents, huit mille, dix mille).
void frBeforeConsonant(std::vector<std::string>& out, size_t from) {
  for (size_t i = from; i + 1 < out.size(); ++i) {
    const std::string& nx = out[i + 1];
    const bool cons = !nx.empty() && nx[0] != '/' && !strchr("aeiouyh", nx[0]) && nx.compare(0, strlen("é"), "é") != 0;
    if (!cons) continue;
    if (out[i] == "six") out[i] = "/si";
    else if (out[i] == "huit") out[i] = "/ɥi";
    else if (out[i] == "dix") out[i] = "/di";
  }
}

void frSpell(unsigned long long n, std::vector<std::string>& out) {
  const size_t from = out.size();
  if (n == 0) { out.push_back("zéro"); return; }
  static const unsigned long long kBillion = 1000000000ull;
  if (n >= kBillion) {
    const unsigned long long b = n / kBillion;
    frSpell(b, out);
    out.push_back(b == 1 ? "milliard" : "milliards");
    n %= kBillion;
  }
  if (n >= 1000000) {
    const unsigned long long m = n / 1000000;
    frSpell(m, out);
    out.push_back(m == 1 ? "million" : "millions");
    n %= 1000000;
  }
  if (n >= 1000) {
    const unsigned k = static_cast<unsigned>(n / 1000);
    if (k > 1) {
      frBelow1000(k, out);
      if (out.back() == "cents" || out.back() == "vingts") out.back().pop_back();  // deux cent mille
    }
    out.push_back("mille");
    n %= 1000;
  }
  if (n) frBelow1000(static_cast<unsigned>(n), out);
  frBeforeConsonant(out, from);
}

// 1er premier, 1re première, 2nd second, 2e deuxième, 21e vingt et unième, 80e quatre-vingtième.
void frOrdinal(unsigned long long n, const std::string& suffix, std::vector<std::string>& out) {
  const bool plural = suffix.size() > 1 && suffix.back() == 's';
  const std::string s = plural ? suffix.substr(0, suffix.size() - 1) : suffix;
  if (n == 1 && (s == "er" || s == "re" || s == "ère" || s == "ere")) {
    out.push_back(s == "er" ? "premier" : "première");
  } else if (n == 2 && (s == "nd" || s == "nde")) {
    out.push_back(s == "nd" ? "second" : "seconde");
  } else {
    frSpell(n, out);
    std::string& w = out.back();
    if (w == "cinq") w = "cinqu";
    else if (w == "neuf") w = "neuv";
    else if (w == "vingts" || w == "cents") w.pop_back();
    else if (!w.empty() && w.back() == 'e') w.pop_back();
    w += "ième";
  }
  if (plural) out.back() += "s";
}

const char* const kFrAbbrev[][2] = {
    // A key starting with '=' is read with or without its period (Mme Dupont, Mme. Dupont).
    {"m", "monsieur"}, {"=mme", "madame"}, {"=mmes", "mesdames"}, {"=mlle", "mademoiselle"}, {"=mr", "monsieur"},
    {"=dr", "docteur"}, {"pr", "professeur"}, {"=st", "saint"}, {"=ste", "sainte"}, {"etc", "et cetera"},
    {"av", "avenue"}, {"bd", "boulevard"}, {"env", "environ"}, {"cf", "confer"}, {"ex", "exemple"},
    {"tél", "téléphone"}, {"vol", "volume"}, {"chap", "chapitre"}, {"no", "numéro"},
    {"km", "kilomètres"}, {"kg", "kilos"}, {"cm", "centimètres"}, {"mm", "millimètres"}, {"min", "minutes"},
    {"h", "heures"}, {"janv", "janvier"}, {"févr", "février"}, {"avr", "avril"}, {"juil", "juillet"},
    {"oct", "octobre"}, {"nov", "novembre"}, {"déc", "décembre"}};
const char* const kFrLetterNames[26] = {"a", "bé", "cé", "dé", "e", "effe", "gé", "ache", "i", "ji", "ka", "elle",
                                        "emme", "enne", "o", "pé", "ku", "erre", "esse", "té", "u", "vé",
                                        "double vé", "ixe", "i grec", "zède"};
// Function words: said without an accent of their own, in the accentual phrase of the word after them.
const char* const kFrUnstressed[] = {
    "le", "la", "les", "un", "une", "des", "de", "du", "au", "aux", "à", "en", "et", "ou", "mais", "je", "tu", "il",
    "elle", "on", "nous", "vous", "ils", "elles", "me", "te", "se", "ne", "ce", "cette", "ces", "cet", "mon", "ton",
    "son", "ma", "ta", "sa", "mes", "tes", "ses", "notre", "votre", "nos", "vos", "leur", "leurs", "que", "qui",
    "dans", "par", "pour", "sur", "sous", "avec", "chez", "sans", "y", "est", "sont", "ai", "as", "a", "ont", "suis",
    "es", "très", "plus", "pas", "si", "quand", "comme", "dont", "lui", "quel", "quelle", "quels", "quelles", "tout",
    "tous", "toute", "toutes", nullptr};
const char* const kFrClitics[] = {"l", "d", "j", "qu", "n", "s", "c", "m", "t", "jusqu", "lorsqu", "puisqu",
                                  "quelqu", "presqu", nullptr};
const char* const kFrLiaison[][2] = {
    {"les", "z"}, {"des", "z"}, {"ces", "z"}, {"mes", "z"}, {"tes", "z"}, {"ses", "z"}, {"nos", "z"}, {"vos", "z"},
    {"leurs", "z"}, {"aux", "z"}, {"quelques", "z"}, {"plusieurs", "z"}, {"certains", "z"}, {"certaines", "z"},
    {"quels", "z"}, {"quelles", "z"}, {"toutes", "z"}, {"deux", "z"}, {"trois", "z"}, {"six", "-z"}, {"dix", "-z"},
    {"vingts", "z"}, {"cents", "z"}, {"nous", "z"}, {"vous", "z"}, {"ils", "z"}, {"elles", "z"}, {"dans", "z"},
    {"chez", "z"}, {"sans", "z"}, {"sous", "z"}, {"très", "z"}, {"plus", "z"}, {"moins", "z"}, {"bien", "n"},
    {"rien", "n"}, {"petits", "z"}, {"grands", "z"}, {"bons", "z"}, {"beaux", "z"}, {"nouveaux", "z"},
    {"anciens", "z"}, {"autres", "z"}, {"mauvais", "z"}, {"gros", "z"}, {"est", "t"}, {"sont", "t"}, {"ont", "t"},
    {"tout", "t"}, {"quand", "t"}, {"dont", "t"}, {"petit", "t"}, {"grand", "t"}, {"vingt", "t"}, {"cent", "t"},
    {"peut", "t"}, {"était", "t"}, {"font", "t"}, {"vont", "t"}, {"un", "n"}, {"aucun", "n"}, {"mon", "n"},
    {"ton", "n"}, {"son", "n"}, {"en", "n"}, {"on", "n"}, {"bon", "~n"}, {"certain", "~n"}, {"ancien", "~n"},
    {"moyen", "~n"}, {"plein", "~n"}, {"premier", "ʁ"}, {"dernier", "ʁ"}, {"trop", "p"}, {"beaucoup", "p"}};
const char* const kFrNoLiaison[] = {"huit", "huitième", "onze", "onzième", "oui", "héros", "haut", "haute", "hauts",
                                    "hautes", "hasard", "honte", "hors", "hache", "hall", "hibou", "hiboux",
                                    "haricot", "haricots", "handicap", "hangar", "hausse", "hâte", "haine", "hamac",
                                    "hockey", "homard", "hurler", "hérisson", "hollande", "hongrie", "yaourt", nullptr};
const char* const kFrCompounds[][2] = {{"est-ce", "ɛs"}, {"qu'est-ce", "kɛs"}, {"peut-être", "pøˈtɛtʁ"},
                                       {"c'est-à-dire", "sɛtaˈdiʁ"}, {"aujourd'hui", "oʒuʁˈdɥi"},
                                       {"quelqu'un", "kɛlˈkœ̃"}, {"au-dessus", "odəˈsy"}, {"au-delà", "odəˈla"}};
const char* const kFrSymbols[][2] = {{"%", "pour cent"}, {"€", "euros"}, {"$", "dollars"}, {"&", "et"},
                                     {"+", "plus"}, {"°", "degrés"}, {"=", "égale"}};
const char* const kFrWh[] = {"qui", "que", "quoi", "où", "quand", "comment", "pourquoi", "combien", "quel",
                             "quelle", "quels", "quelles", "lequel", "laquelle", "qu'est-ce", nullptr};

void frSetup(Synth& s) {
  s.setSpellingRules(false);  // the lexicon's phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);          // a clear l
  static const float kAsp = param("FR_ASPIRATE", 0.0f);  // 0: p t k released without a breath puff, as French
  s.setAspiration(kAsp > 0);
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);  // the frication level the English reader uses
  s.setFricationGain(kFric);
  Synth::IpaReadings r;
  r.closeMid = true;  // close o ø; e is said as ɪ (FR_VOWELS)
  r.hissedV = true;  // v after a pause
  s.setIpaReadings(r);
}

const Language kLanguages[] = {
    {"it", &kItTables, itSpell, "virgola", ',', '.', kItAbbrev, sizeof(kItAbbrev) / sizeof(kItAbbrev[0]),
     kItLetterNames, "e", true, kItRsTriggers, kItUnstressed, true, itSetup},
    {"fr", &kFrTables, frSpell, "virgule", ',', '.', kFrAbbrev, sizeof(kFrAbbrev) / sizeof(kFrAbbrev[0]),
     kFrLetterNames, "e", false, nullptr, kFrUnstressed, false, frSetup, "ə", kFrClitics, kFrLiaison,
     sizeof(kFrLiaison) / sizeof(kFrLiaison[0]), kFrNoLiaison, kFrCompounds,
     sizeof(kFrCompounds) / sizeof(kFrCompounds[0]), kFrSymbols, sizeof(kFrSymbols) / sizeof(kFrSymbols[0]), kFrWh,
     frOrdinal, true, true, true},
    {"de", &kDeTables, deSpell, "komma", ',', '.', kDeAbbrev, sizeof(kDeAbbrev) / sizeof(kDeAbbrev[0]),
     kDeLetterNames, nullptr, false, nullptr, kDeUnstressed, false, deSetup, nullptr, nullptr, nullptr, 0, nullptr, nullptr, 0, nullptr, 0,
     nullptr, nullptr, false, false, false, kDeKnown, sizeof(kDeKnown), kDeKnownSize,
     true, true, true, true, "prozent", "und", "plus", kDeMultiAbbrev,
     sizeof(kDeMultiAbbrev) / sizeof(kDeMultiAbbrev[0]), kDeWh, deYear, true, true},
};
const char* const kPlanned[] = {nullptr};  // (every language listed is available)

// ---------------------------------------------------------------------------
// Pronunciation

constexpr int kLevels = 9;
constexpr int kLadder[kLevels][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 2}, {2, 2}, {2, 3}, {3, 3}, {3, 4}, {4, 4}};
constexpr int kPad = 4;

using Table = std::unordered_map<std::string, std::string>;

// Front-coded entries: per entry, the length of the prefix shared with the previous key, the rest of the key
// (bytes 0x22-0x7f), the value (rules: tokens >= 0x80; exceptions: an edit script) and a 0 terminator.
Table decode(const std::string& data) {
  Table t;
  std::string key;
  size_t i = 0;
  const size_t size = data.size();
  auto at = [&](size_t k) { return static_cast<unsigned char>(data[k]); };
  while (i < size) {
    key.resize(at(i++));
    while (i < size && at(i) >= 0x22 && at(i) < 0x80) key += data[i++];
    std::string value;
    while (i < size && at(i) != 0) value += data[i++];
    ++i;
    t.emplace(key, std::move(value));
  }
  return t;
}

struct Decoded {
  Table rules, exceptions;
  std::vector<bool> vowel;        // per token
  std::vector<int> stressed;      // per token: its stressed (or, for a stressed one, unstressed) twin; -1: none
};

bool isVowelText(const char* s) {
  const char* t = s;
  if (!strncmp(t, "ˈ", strlen("ˈ"))) t += strlen("ˈ");
  if (strstr(t, "̯")) return false;  // non-syllabic
  static const char* const kVowels[] = {"a", "e", "i", "o", "u", "y", "ø", "œ", "ɛ", "ɔ", "ə", "ɐ", "ɪ", "ʊ", "ʏ", "ɑ",
                                        "æ", "ɜ", "ɒ", "ʌ", "ɨ", "ɯ", "ɶ", "ɤ", "ɵ", "ʉ",
                                        "ɿ", "ʅ"};  // (ɿ ʅ: Mandarin's apical vowels, zi and zhi)
  for (const char* v : kVowels)
    if (!strncmp(t, v, strlen(v))) return true;
  return false;
}

const Decoded& decoded(const LangTables& t) {
  static std::mutex mu;
  static std::map<const LangTables*, std::unique_ptr<Decoded>> cache;
  std::lock_guard<std::mutex> lock(mu);
  auto& d = cache[&t];
  if (!d) {
    d.reset(new Decoded);
    d->rules = decode(Inflater(t.rules, t.rulesZ).run(t.rulesSize));
    if (t.exceptionsSize) d->exceptions = decode(Inflater(t.exceptions, t.exceptionsZ).run(t.exceptionsSize));
    d->vowel.resize(t.tokenCount);
    d->stressed.assign(t.tokenCount, -1);
    const std::string mark = "ˈ";
    for (size_t i = 0; i < t.tokenCount; ++i) {
      d->vowel[i] = isVowelText(t.tokens[i]);
      const std::string s = t.tokens[i];
      const std::string twin = s.compare(0, mark.size(), mark) == 0 ? s.substr(mark.size()) : mark + s;
      for (size_t j = 0; j < t.tokenCount; ++j)
        if (twin == t.tokens[j]) d->stressed[i] = static_cast<int>(j);
    }
  }
  return *d;
}

bool isStressedToken(const LangTables& t, uint8_t c) { return !strncmp(t.tokens[c - 0x80], "ˈ", strlen("ˈ")); }

// At most one stressed vowel; a word of two or more vowels gets one (as tools/lang_build.py fix_stress).
// "initial" (German): a word without one is stressed on its first vowel that is not a schwa (ə ɐ), after an
// unstressed prefix of its spelling (be- ge- ver- zer- ent- emp- er-).
void fixStress(const LangTables& t, const Decoded& d, std::vector<uint8_t>& ph, const std::string& key) {
  std::vector<size_t> vow, prim;
  for (size_t i = 0; i < ph.size(); ++i) {
    if (!d.vowel[ph[i] - 0x80]) continue;
    vow.push_back(i);
    if (isStressedToken(t, ph[i])) prim.push_back(i);
  }
  const bool initial = !strcmp(t.stress, "initial"), final = !strcmp(t.stress, "final");
  if (prim.size() > 1) {
    const size_t keep = initial ? prim.front() : prim.back();
    for (size_t i : prim)
      if (i != keep && d.stressed[ph[i] - 0x80] >= 0) ph[i] = static_cast<uint8_t>(0x80 + d.stressed[ph[i] - 0x80]);
  } else if (prim.empty() && vow.size() >= 2) {
    size_t last = vow.back();  // final: the last full vowel (a French word's final ə takes no stress)
    for (size_t k = vow.size(); k-- > 0;)
      if (strcmp(t.tokens[ph[vow[k]] - 0x80], "ə")) { last = vow[k]; break; }
    size_t pick = initial ? vow.front() : final ? last : vow[vow.size() - 2];
    if (initial) {
      static const char* const kPrefixes[] = {"be", "ge", "ver", "zer", "ent", "emp", "er"};
      size_t first = 0;
      for (const char* pre : kPrefixes) {
        const size_t l = strlen(pre);
        if (key.size() > l + 2 && key.compare(0, l, pre) == 0 && !strchr("aeiouy", key[l])) first = 1;
      }
      for (size_t v = first; v < vow.size(); ++v) {
        const char* tok = t.tokens[ph[vow[v]] - 0x80];
        if (strncmp(tok, "ə", strlen("ə")) && strncmp(tok, "ɐ", strlen("ɐ"))) {
          pick = vow[v];
          break;
        }
      }
    }
    if (d.stressed[ph[pick] - 0x80] >= 0) ph[pick] = static_cast<uint8_t>(0x80 + d.stressed[ph[pick] - 0x80]);
  }
}

std::vector<uint8_t> ruleTokens(const LangTables& t, const Decoded& d, const std::string& key) {
  const std::string padded = std::string(kPad, '#') + key + std::string(kPad, '#');
  std::vector<uint8_t> out;
  std::string k;
  for (size_t i = 0; i < key.size(); ++i) {
    const int pi = static_cast<int>(i) + kPad;
    for (int lv = kLevels - 1; lv >= 0; --lv) {
      const int l = kLadder[lv][0], r = kLadder[lv][1];
      k.assign(1, static_cast<char>('1' + lv));
      k.append(padded, pi - l, l + 1 + r);
      auto it = d.rules.find(k);
      if (it != d.rules.end()) {
        for (unsigned char c : it->second) out.push_back(c);
        break;
      }
    }
  }
  fixStress(t, d, out, key);
  return out;
}

std::vector<uint8_t> applyEdit(const std::vector<uint8_t>& cand, const std::string& script) {
  std::vector<uint8_t> out;
  size_t i = 0;
  for (size_t k = 0; k < script.size(); ++k) {
    const uint8_t b = static_cast<uint8_t>(script[k]);
    if (b < 0x20) {
      for (int n = 0; n < b && i < cand.size(); ++n) out.push_back(cand[i++]);
    } else if (b == 0x20) {
      ++i;
    } else if (b == 0x21) {
      if (++k < script.size()) out.push_back(static_cast<uint8_t>(script[k]));
    } else {
      out.push_back(b);
      ++i;
    }
  }
  while (i < cand.size()) out.push_back(cand[i++]);
  return out;
}

// UTF-8 helpers.
uint32_t decodeUtf8(std::string_view s, size_t& i) {
  const unsigned char c = static_cast<unsigned char>(s[i++]);
  if (c < 0x80) return c;
  int n = (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : 0;
  uint32_t cp = n == 1 ? c & 0x1f : n == 2 ? c & 0x0f : c & 0x07;
  while (n-- > 0 && i < s.size() && (static_cast<unsigned char>(s[i]) & 0xc0) == 0x80)
    cp = (cp << 6) | (static_cast<unsigned char>(s[i++]) & 0x3f);
  return cp;
}
void appendUtf8(std::string& s, uint32_t cp) {
  if (cp < 0x80) {
    s += static_cast<char>(cp);
  } else if (cp < 0x800) {
    s += static_cast<char>(0xc0 | (cp >> 6));
    s += static_cast<char>(0x80 | (cp & 0x3f));
  } else if (cp < 0x10000) {
    s += static_cast<char>(0xe0 | (cp >> 12));
    s += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    s += static_cast<char>(0x80 | (cp & 0x3f));
  } else {
    s += static_cast<char>(0xf0 | (cp >> 18));
    s += static_cast<char>(0x80 | ((cp >> 12) & 0x3f));
    s += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    s += static_cast<char>(0x80 | (cp & 0x3f));
  }
}
uint32_t lowerCp(uint32_t cp) {
  if (cp >= 'A' && cp <= 'Z') return cp + 32;
  if (cp >= 0xc0 && cp <= 0xde && cp != 0xd7) return cp + 32;
  if (cp >= 0x100 && cp < 0x180 && cp != 0x130 && cp != 0x131 && cp != 0x138 && cp != 0x149 && cp != 0x17f) {
    // Latin Extended-A: capital and small in pairs (Ā ā), from Ĺ to Ň and Ź to Ž the capital odd.
    const bool oddCapital = (cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17e);
    if (cp == 0x178) return 0xff;  // Ÿ
    if ((cp & 1) == (oddCapital ? 1u : 0u)) return cp + 1;
    return cp;
  }
  // (the African letters: Ɔ Ɛ Ɲ; Greek, Cyrillic А-Я / Ѐ-Џ; Latin Extended Additional capitals Ẹ Ọ Ṣ Ḿ Ṭ)
  if (cp == 0x186) return 0x254;
  if (cp == 0x190) return 0x25b;
  if (cp == 0x19d) return 0x272;
  if ((cp >= 0x391 && cp <= 0x3ab && cp != 0x3a2) || (cp >= 0x410 && cp <= 0x42f)) return cp + 0x20;
  if (cp >= 0x400 && cp <= 0x40f) return cp + 0x50;
  if (cp >= 0x1e00 && cp <= 0x1eff && !(cp & 1) && (cp <= 0x1e94 || cp >= 0x1ea0)) return cp + 1;
  return cp;
}
std::string asciiLower(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size();) appendUtf8(out, lowerCp(decodeUtf8(s, i)));
  return out;
}
// Letters of the rule languages' other scripts (lang_arabic.cc, lang_hindi.cc, lang_westafrican.cc): Arabic's letters
// and vowel marks,
// Devanagari's letters, matras and signs (not the danda or the digits), Latin Extended Additional (IAST's ṭ ḍ ṇ ṛ ṣ ḥ ṃ,
// the transliterations' ḥ ṣ ẓ, Yoruba's ẹ ọ ṣ) and the ayn's and hamza's half rings ʿ ʾ.
bool otherScriptLetter(uint32_t cp) {
  return (cp >= 0x620 && cp <= 0x652) || cp == 0x670 || cp == 0x671 || cp == 0x67e || cp == 0x686 || cp == 0x6a4 ||
         cp == 0x6a9 || cp == 0x6af || cp == 0x6cc || (cp >= 0x900 && cp <= 0x963) || (cp >= 0x971 && cp <= 0x97f) ||
         (cp >= 0x1e00 && cp <= 0x1eff) || cp == 0x2be || cp == 0x2bf;
}
bool isLetterCp(uint32_t cp) {
  return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= 0xc0 && cp <= 0x24f && cp != 0xd7 && cp != 0xf7) ||
         (cp >= 0x400 && cp <= 0x4ff) || otherScriptLetter(cp) ||  // (Cyrillic: Russian)
         (cp >= 0x250 && cp <= 0x2af);  // (ɛ ɔ ɲ: Bambara, Yoruba; ẹ ọ ṣ: otherScriptLetter)
}
// A letter the language does not have, as the nearest one it has (é -> e, ñ -> n).
const char* foldLetter(uint32_t cp) {
  switch (cp) {
    case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: return "a";
    case 0xe6: return "ae";
    case 0xe7: return "c";
    case 0xe8: case 0xe9: case 0xea: case 0xeb: return "e";
    case 0xec: case 0xed: case 0xee: case 0xef: return "i";
    case 0xf1: return "n";
    case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: case 0xf8: return "o";
    case 0xf9: case 0xfa: case 0xfb: case 0xfc: return "u";
    case 0xfd: case 0xff: return "y";
    case 0xdf: return "ss";
    case 0x153: return "oe";
    default: return "";
  }
}

// The word (UTF-8, any case) as the rules' key: a-z and ' as they are, the language's other letters as their bytes.
std::string keyOf(const LangTables& t, std::string_view word) {
  std::string key;
  for (size_t i = 0; i < word.size();) {
    const uint32_t cp = lowerCp(decodeUtf8(word, i));
    if ((cp >= 'a' && cp <= 'z') || cp == '\'') { key += static_cast<char>(cp); continue; }
    if (cp == 0x2019) { key += '\''; continue; }
    std::string u;
    appendUtf8(u, cp);
    bool found = false;
    for (size_t k = 0; k < t.letterCount && !found; ++k)
      if (u == t.letters[k][0]) { key += t.letters[k][1]; found = true; }
    if (!found) key += foldLetter(cp);
  }
  return key;
}

std::vector<uint8_t> pronounceKey(const LangTables& t, const std::string& key, bool rulesOnly) {
  const Decoded& d = decoded(t);
  std::vector<uint8_t> cand = ruleTokens(t, d, key);
  if (rulesOnly) return cand;
  auto it = d.exceptions.find(key);
  if (it != d.exceptions.end()) return applyEdit(cand, it->second);
  return cand;
}

std::vector<uint8_t> pronounceCodes(const LangTables& t, std::string_view word, bool rulesOnly) {
  return pronounceKey(t, keyOf(t, word), rulesOnly);
}

// The known words of a language that splits compounds (Language::known), decoded once.
const Table& knownWords(const Language& lang) {
  static std::mutex mu;
  static std::map<const Language*, std::unique_ptr<Table>> cache;
  std::lock_guard<std::mutex> lock(mu);
  auto& k = cache[&lang];
  if (!k) {
    k.reset(new Table);
    if (lang.knownSize) *k = decode(Inflater(lang.known, lang.knownZ).run(lang.knownSize));
  }
  return *k;
}

// A compound (a key the tables do not know) as known words, each 3 letters or more, a part but the last one
// possibly with a linking s (Arbeit-s-amt): the fewest parts, then the fewest links and 3-letter parts. Returns the
// parts' end positions and whether each ends in a link; empty when there is no split into two or more.
// A token's text without its stress mark.
std::string unstressedText(const char* tok) {
  return strncmp(tok, "ˈ", strlen("ˈ")) ? std::string(tok) : std::string(tok + strlen("ˈ"));
}

// German inflection: an unknown word as a known form of the same stem with its ending exchanged (gehe from gehen,
// bleibt from bleiben, Jahren from Jahre), a participle's ge- before a known or so inflected form (gekommen, getötet).
// The endings' sounds are regular; the stem's last obstruent is voiceless before a voiceless ending or at the word's
// end (bleib-t: p) and voiced before a vowel when its letter is (Tag-e: ɡ). Empty when nothing fits.
std::vector<std::string> inflect(const LangTables& t, const Table& known, const std::string& key, int depth = 0) {
  struct Ending { const char* letters; const char* tokens[4]; };
  static const Ending kEndings[] = {
      {"", {}}, {"e", {"ə"}}, {"n", {"n"}}, {"s", {"s"}}, {"t", {"t"}}, {"en", {"ə", "n"}}, {"er", {"ɐ"}},
      {"es", {"ə", "s"}}, {"em", {"ə", "m"}}, {"st", {"s", "t"}}, {"et", {"ə", "t"}}, {"te", {"t", "ə"}},
      {"ern", {"ɐ", "n"}}, {"est", {"ə", "s", "t"}}, {"ten", {"t", "ə", "n"}}, {"tet", {"t", "ə", "t"}},
      {"test", {"t", "ə", "s", "t"}}, {"in", {"ɪ", "n"}}, {"innen", {"ɪ", "n", "ə", "n"}}};
  std::vector<std::string> out;
  if (key.size() < 4) return out;
  // The ending of the word: the shortest first (the longest stem).
  for (const Ending& w : kEndings) {
    const size_t lw = strlen(w.letters);
    if (lw == 0 || key.size() < lw + 3 || key.compare(key.size() - lw, lw, w.letters) != 0) continue;
    const std::string stem = key.substr(0, key.size() - lw);
    for (int ki : {5, 0, 1, 6, 2, 7, 3, 4, 10, 8, 9, 11, 14, 12, 13, 15, 16, 17, 18}) {  // en, -, e, er, n, es, s, t, et ...
      const Ending& k = kEndings[ki];
      if (k.letters == w.letters) continue;
      const std::string form = stem + k.letters;
      if (!known.count(form)) continue;
      std::vector<uint8_t> codes = pronounceKey(t, form, false);
      size_t nk = 0;
      while (nk < 4 && k.tokens[nk]) ++nk;
      if (codes.size() <= nk) continue;
      bool match = true;
      for (size_t q = 0; q < nk && match; ++q)
        match = unstressedText(t.tokens[codes[codes.size() - nk + q] - 0x80]) == k.tokens[q];
      if (!match) continue;
      for (size_t q = 0; q + nk < codes.size(); ++q) out.push_back(t.tokens[codes[q] - 0x80]);
      std::string& last = out.back();
      const char* next = w.tokens[0];
      const bool vowelNext = next && isVowelText(next);
      const bool voicelessNext = next && (next[0] == 't' || next[0] == 's');
      struct Pair { const char* voiced; const char* voiceless; const char* letters; };
      static const Pair kPairs[] = {{"b", "p", "b"}, {"d", "t", "d"}, {"ɡ", "k", "g"}, {"v", "f", "vw"}, {"z", "s", "s"}};
      // A stem's -er before a vowel: ə + a consonantal r (unser-e), a vocalized r a consonant again (Uhr-en).
      if (vowelNext && last == "ɐ̯") last = "ʁ";
      for (const Pair& pr : kPairs) {
        if (voicelessNext && last == pr.voiced) last = pr.voiceless;
        else if (vowelNext && last == pr.voiceless && strchr(pr.letters, stem.back()) &&
                 !(stem.size() >= 2 && stem[stem.size() - 2] == stem.back()))  // (Kuss-es keeps its s)
          last = pr.voiced;
      }
      const bool ig = stem.size() >= 2 && stem.compare(stem.size() - 2, 2, "ig") == 0;
      if (ig && vowelNext && last == "ç") last = "ɡ";        // (elendig-er)
      else if (ig && !vowelNext && last == "ɡ") last = "ç";  // (erledig-t)
      if (vowelNext && last == "ɐ") {
        last = "ə";
        out.push_back("ʁ");
      }
      // A stem's r after a vowel before a consonant or the end is vocalized: ɐ̯ after a long vowel (hör-t), ɐ after ə.
      if (!vowelNext && last == "ʁ" && out.size() >= 2 && isVowelText(out[out.size() - 2].c_str())) {
        std::string& v = out[out.size() - 2];
        if (v == "ə") {
          v = "ɐ";
          out.pop_back();
        } else if (v.find("ː") != std::string::npos) {
          out.back() = "ɐ̯";
        }
      }
      size_t q0 = 0;
      if (out.back() == "t" && w.tokens[0] && !strcmp(w.tokens[0], "s")) {  // (Draht-s: one affricate)
        out.back() = "t͡s";
        q0 = 1;
      }
      for (size_t q = q0; q < 4 && w.tokens[q]; ++q) out.push_back(w.tokens[q]);
      // A form of two or more vowels from a one-vowel one (komm-e): stressed on its first vowel not a schwa.
      bool stressed = false;
      int vowels = 0;
      for (const std::string& x : out) {
        stressed = stressed || x.compare(0, strlen("ˈ"), "ˈ") == 0;
        vowels += isVowelText(x.c_str());
      }
      for (size_t q = 0; q < out.size() && !stressed && vowels >= 2; ++q)
        if (isVowelText(out[q].c_str()) && out[q].compare(0, strlen("ə"), "ə") && out[q].compare(0, strlen("ɐ"), "ɐ")) {
          out[q] = "ˈ" + out[q];
          stressed = true;
        }
      return out;
    }
  }
  // ge- + a known or inflected form, the stem stressed.
  const bool participle = key.back() == 't' || (key.size() > 2 && key.compare(key.size() - 2, 2, "en") == 0);
  if (depth == 0 && participle && key.size() >= 6 && key.compare(0, 2, "ge") == 0 && !strchr("aeiouy", key[2])) {
    const std::string rest = key.substr(2);
    std::vector<std::string> r;
    if (known.count(rest)) {
      for (uint8_t c : pronounceKey(t, rest, false)) r.push_back(t.tokens[c - 0x80]);
    } else {
      r = inflect(t, known, rest, depth + 1);
    }
    if (r.empty()) return out;
    bool stressed = false;
    for (const std::string& x : r) stressed = stressed || x.compare(0, strlen("ˈ"), "ˈ") == 0;
    out = {"ɡ", "ə"};
    for (std::string& x : r) {
      if (!stressed && isVowelText(x.c_str())) {
        x = "ˈ" + x;
        stressed = true;
      }
      out.push_back(x);
    }
  }
  return out;
}

std::vector<std::pair<size_t, bool>> splitCompound(const LangTables& t, const Table& known, const std::string& key) {
  const size_t n = key.size();
  std::vector<std::pair<size_t, bool>> parts;
  if (n < 6) return parts;
  constexpr int kInf = 1 << 29;
  std::vector<int> cost(n + 1, kInf), from(n + 1, -1);
  std::vector<char> link(n + 1, 0);
  cost[0] = 0;
  for (size_t i = 3; i <= n; ++i) {
    for (size_t j = 0; j + 3 <= i; ++j) {
      if (cost[j] >= kInf) continue;
      const std::string part = key.substr(j, i - j);
      int c = -1;
      char l = 0;
      if (known.count(part)) {
        c = 100;
      } else if (i - j >= 5 && !inflect(t, known, part, 1).empty()) {
        c = 125;  // an inflected form or a linking element (Katze-n-, Arbeit-s-, Tag-es-)
      }
      if (c < 0) continue;
      // Not parts: the last one under 4 letters, endings that are words of their own too (-innen, -ern, -ers).
      static const char* const kNotParts[] = {"innen", "inne", "erinnen", "ern", "ers", "ens", "eln", "ene", "ener",
                                              "chen", "lein", "lich", "isch", "ung", "ungen"};
      bool notPart = i == n && i - j < 4;
      for (const char* np : kNotParts)
        notPart = notPart || (part.size() - l == strlen(np) && part.compare(0, part.size() - l, np) == 0 &&
                              (j > 0 || strncmp(np, "inne", 4)));  // (Innen-stadt)
      if (notPart) continue;
      if (i - j - l == 3) c += 20;
      if (cost[j] + c < cost[i]) {
        cost[i] = cost[j] + c;
        from[i] = static_cast<int>(j);
        link[i] = l;
      }
    }
  }
  if (cost[n] >= kInf || from[n] <= 0) return parts;
  for (int i = static_cast<int>(n); i > 0; i = from[i]) parts.push_back({static_cast<size_t>(i), link[i] != 0});
  std::reverse(parts.begin(), parts.end());
  return parts;
}

// Sonority for the onset (where the stress mark goes): 1 obstruents, 2 nasals, 3 liquids, 4 glides.
int sonority(const std::string& tok) {
  if (tok.size() > 2 && !tok.compare(tok.size() - 2, 2, "ʲ")) return sonority(tok.substr(0, tok.size() - 2));  // (lʲ)
  if (tok == "j̆") return 4;  // (Russian: the short j after a soft consonant)
  static const char* const kGlides[] = {"j", "w", "ɥ"};
  static const char* const kLiquids[] = {"l", "ɫ", "lˤ", "r", "ʁ", "ʎ", "ɾ", "ʀ", "ɻ", "ɽ"};
  static const char* const kNasals[] = {"m", "n", "ɲ", "ŋ", "ɱ", "ɳ"};
  for (const char* g : kGlides) if (tok == g) return 4;
  for (const char* g : kLiquids) if (tok == g) return 3;
  for (const char* g : kNasals) if (tok == g) return 2;
  return 1;
}

}  // namespace

namespace {
// The rule-based languages (language.h), built on first use.
const std::vector<Language>& ruleLanguages() {
  static const std::vector<Language> k = {
      spanishLanguage("es", false), spanishLanguage("es-es", true),
      portugueseLanguage("pt", false), portugueseLanguage("pt-br", false), portugueseLanguage("pt-pt", true),
      russianLanguage("ru", false), russianLanguage("cu", true),
      japaneseLanguage("ja"), mandarinLanguage("zh"),
      arabicLanguage("ar", 0), arabicLanguage("ar-eg", 0), arabicLanguage("ar-fus", 1), arabicLanguage("ar-msa", 1),
      arabicLanguage("ar-lev", 2),
      hindiLanguage("hi"),
      bantuLanguage("sw"), bantuLanguage("zu"), bantuLanguage("xh"), bantuLanguage("st"),
      westAfricanLanguage("yo"), westAfricanLanguage("bm"), westAfricanLanguage("wo"),
      estonianLanguage("et"),
      latinLanguage("la", 0), latinLanguage("la-de", 1), latinLanguage("la-classical", 2),
  };
  return k;
}
}  // namespace

const Language* findLanguage(std::string_view code) {
  for (const Language& l : kLanguages)
    if (code == l.code) return &l;
  for (const Language& l : ruleLanguages())
    if (code == l.code) return &l;
  return nullptr;
}

std::u32string lowerLetters(std::string_view utf8) {
  std::u32string out;
  for (size_t i = 0; i < utf8.size();) out.push_back(lowerCp(decodeUtf8(utf8, i)));
  return out;
}

std::string toUtf8(std::u32string_view s) {
  std::string out;
  for (char32_t c : s) appendUtf8(out, c);
  return out;
}

std::vector<std::string> splitIpa(std::string_view ipa) {
  std::vector<std::string> out;
  bool tie = false;
  for (size_t i = 0; i < ipa.size();) {
    const size_t at = i;
    const uint32_t cp = decodeUtf8(ipa, i);
    const bool mark = (cp >= 0x300 && cp <= 0x36f) || cp == 0x2d0 || cp == 0x2d1 || cp == 0x2b2 || cp == 0x2b0 || cp == 0x2b1 ||
                      cp == 0x2e4;  // (ʲ: Russian; ʰ ʱ ˤ: Hindi, Arabic)
    if (!out.empty() && (mark || tie)) {
      out.back().append(ipa.substr(at, i - at));
      tie = cp == 0x361 || cp == 0x35c;
      continue;
    }
    out.emplace_back(ipa.substr(at, i - at));
    tie = false;
  }
  return out;
}

bool ipaVowel(std::string_view sound) { return isVowelText(std::string(sound).c_str()); }

void languageSetup(const Language& lang, Synth& synth) { lang.setup(synth); }

std::vector<Synth::Sound> langSounds(const Language& lang, std::string_view word) {
  // A synth of the language's settings per thread, kept: building one per word would cost more than the word.
  struct Reading { const Language* lang = nullptr; std::unique_ptr<Synth> synth; };
  thread_local Reading r;
  if (r.lang != &lang || !r.synth) {
    r.synth = std::make_unique<Synth>(48000.0f);
    r.lang = &lang;
  }
  LangReader reader(*r.synth, lang);
  return r.synth->ipaSounds(reader.ipaOf(word));
}

bool languagePlanned(std::string_view code) {
  for (const char* c : kPlanned)
    if (c && code == c) return true;
  return false;
}

std::vector<std::string> langPronounce(const Language& lang, std::string_view word, bool rulesOnly,
                                       std::string_view prev) {
  if (lang.rules) return lang.rules(word, prev);
  std::vector<std::string> out;
  const LangTables& t = *lang.tables;
  if (lang.knownSize && !rulesOnly) {
    // A word the tables do not know: an inflected form of a known one (inflect), else a compound of known or
    // inflected words, its parts as they are said alone, the first one stressed (on its first vowel when it has
    // no stress mark), the others unstressed, a vowel-initial one after a glottal stop; else the letter rules.
    const std::string key = keyOf(t, word);
    const Table& known = knownWords(lang);
    if (!known.count(key)) {
      out = inflect(t, known, key);
      if (!out.empty()) return out;
    }
    const std::vector<std::pair<size_t, bool>> parts = known.count(key) ? std::vector<std::pair<size_t, bool>>()
                                                                        : splitCompound(t, known, key);
    if (!parts.empty()) {
      const Decoded& d = decoded(t);
      size_t from = 0;
      for (size_t p = 0; p < parts.size(); ++p) {
        const size_t len = parts[p].first - from - (parts[p].second ? 1 : 0);
        const std::string partKey = key.substr(from, len);
        std::vector<uint8_t> codes;
        if (known.count(partKey)) {
          codes = pronounceKey(t, partKey, false);
        } else {
          for (const std::string& x : inflect(t, known, partKey, 1))
            for (size_t c = 0; c < t.tokenCount; ++c)
              if (x == t.tokens[c]) codes.push_back(static_cast<uint8_t>(0x80 + c));
        }
        // Arbeit-s: t + s one affricate.
        if (p + 1 < parts.size() && codes.size() >= 2 && !strcmp(t.tokens[codes[codes.size() - 2] - 0x80], "t") &&
            !strcmp(t.tokens[codes.back() - 0x80], "s")) {
          for (size_t c = 0; c < t.tokenCount; ++c)
            if (!strcmp(t.tokens[c], "t͡s")) {
              codes.pop_back();
              codes.back() = static_cast<uint8_t>(0x80 + c);
            }
        }
        bool hasStress = false;
        for (uint8_t c : codes) hasStress = hasStress || isStressedToken(t, c);
        for (size_t i = 0; i < codes.size(); ++i) {
          uint8_t c = codes[i];
          if (p > 0 && isStressedToken(t, c) && d.stressed[c - 0x80] >= 0) c = static_cast<uint8_t>(0x80 + d.stressed[c - 0x80]);
          if (p == 0 && !hasStress && d.vowel[c - 0x80] && d.stressed[c - 0x80] >= 0) {
            c = static_cast<uint8_t>(0x80 + d.stressed[c - 0x80]);
            hasStress = true;
          }
          if (p > 0 && i == 0 && d.vowel[c - 0x80]) out.push_back("ʔ");
          out.push_back(t.tokens[c - 0x80]);
        }
        if (parts[p].second) {
          if (!out.empty() && out.back() == "t") out.back() = "t͡s";  // (Arbeit-s: one affricate)
          else out.push_back("s");
        }
        from = parts[p].first;
      }
      return out;
    }
  }
  for (uint8_t c : pronounceCodes(t, word, rulesOnly)) out.push_back(t.tokens[c - 0x80]);
  return out;
}

// ---------------------------------------------------------------------------
// Reader

LangReader::LangReader(Synth& synth, const Language& lang) : synth_(&synth), lang_(lang) { lang.setup(synth); }

// The word's IPA: its tokens with the stress mark moved before the stressed syllable's onset (the longest rising
// sonority run before the vowel, s + consonant included, a geminate split); a stressed vowel in an open syllable
// before the last one long (longStressed).
std::string LangReader::wordIpa(const std::string& word, bool stressed, bool* stressFinal) {
  std::vector<std::string> toks = langPronounce(lang_, word, false, prevWord_);
  const std::string mark = "ˈ";
  int sv = -1;
  std::vector<bool> vowel(toks.size());
  for (size_t i = 0; i < toks.size(); ++i) {
    vowel[i] = isVowelText(toks[i].c_str());
    if (toks[i].compare(0, mark.size(), mark) == 0) {
      toks[i] = toks[i].substr(mark.size());
      sv = static_cast<int>(i);
    }
  }
  int nv = 0, lastV = -1;
  for (size_t i = 0; i < toks.size(); ++i)
    if (vowel[i]) ++nv, lastV = static_cast<int>(i);
  if (stressFinal) *stressFinal = nv >= 2 && sv >= 0 && sv == lastV && sv == static_cast<int>(toks.size()) - 1;
  if (lang_.stressMonosyllables && stressed && sv < 0 && nv == 1) sv = lastV;
  if (lang_.finalStress && stressed && sv < 0 && nv == 1) sv = lastV;  // a content word of one syllable: its accent
  // Nasal place assimilation inside the word: n before k g is ŋ.
  for (size_t i = 0; i + 1 < toks.size(); ++i)
    if (toks[i] == "n" && (toks[i + 1] == "k" || toks[i + 1] == "ɡ")) toks[i] = "ŋ";
  int onset = sv;
  if (sv > 0) {
    int j = sv - 1;
    int prevSon = 5;
    while (j >= 0 && !vowel[j] && toks[j].find("̯") == std::string::npos) {
      const int son = sonority(toks[j]);
      const bool geminate = j + 1 < sv && toks[j] == toks[j + 1];
      const bool sCluster = lang_.sOnset && toks[j] == "s" && j + 1 < sv && son <= sonority(toks[j + 1]);
      if (geminate || (son >= prevSon && !sCluster)) break;
      prevSon = son;
      onset = j--;
      if (sv - onset >= 3) break;
    }
  }
  const bool lengthen = stressed && lang_.longStressed && sv >= 0 && sv + 1 < static_cast<int>(toks.size()) && sv != lastV &&
                        toks[sv].find("ː") == std::string::npos && toks[sv + 1].find("̯") == std::string::npos &&  // (Latin ai̯: not aː)
                        (sv + 1 < static_cast<int>(toks.size()) && (vowel[sv + 1] ||
                         (sv + 2 < static_cast<int>(toks.size()) && vowel[sv + 2] && sonority(toks[sv + 1]) < 4) ||
                         (sv + 2 < static_cast<int>(toks.size()) && sonority(toks[sv + 2]) == 3 && sonority(toks[sv + 1]) == 1 &&
                          toks[sv + 1] != "s")));
  std::string s;
  for (size_t i = 0; i < toks.size(); ++i) {
    if (stressed && static_cast<int>(i) == onset && nv >= 1) s += mark;
    s += toks[i];
    // ʎ released into a vowel other than i through a j glide: the tongue front leaves the palate gradually
    // (IT_GLI_GLIDE 0: the lateral alone).
    static const float kGliGlide = param("IT_GLI_GLIDE", 1.0f);
    if (kGliGlide > 0 && toks[i] == "ʎ" && i + 1 < toks.size() && vowel[i + 1] && toks[i + 1] != "i") s += "j";
    if (lengthen && static_cast<int>(i) == sv) s += "ː";
  }
  return s;
}

namespace {
bool inList(const char* const* list, const std::string& w) {
  for (const char* const* u = list; u && *u; ++u)
    if (w == *u) return true;
  return false;
}
}  // namespace

void LangReader::addWord(const std::string& raw, int source) {
  if (raw.empty()) return;
  std::string key = asciiLower(raw);  // the word as the liaison and question-word tables know it
  std::string ipa;
  bool stressFinal = false;
  bool done = false;
  const std::string lw0 = asciiLower(raw);
  if (sentenceStart_) {  // a question starting with a question word falls (whFall)
    sentenceStart_ = false;
    whSentence_ = false;
    for (const char* const* w = lang_.whFall; w && *w; ++w)
      if (lw0 == *w || (!std::strcmp(*w, "que") && lw0.compare(0, 3, "qu'") == 0)) whSentence_ = true;
  }
  // Hyphenated words (French): one said as a whole (est-ce ɛs), else each part; the inversion's t (a-t-il, dit-il)
  // is a liaison into the pronoun.
  if (lang_.compounds) {
    for (size_t c = 0; c < lang_.compoundCount && !done; ++c)
      if (key == lang_.compounds[c][0]) ipa = lang_.compounds[c][1], done = true;
    if (!done && key.find('-') != std::string::npos) {
      std::vector<std::string> parts;
      for (size_t at = 0; at <= raw.size();) {
        size_t e = raw.find('-', at);
        if (e == std::string::npos) e = raw.size();
        if (e > at) parts.push_back(raw.substr(at, e - at));
        at = e + 1;
      }
      std::string prev;
      for (size_t p = 0; p < parts.size(); ++p) {
        std::string part = parts[p];
        const std::string lp = asciiLower(part), next = p + 1 < parts.size() ? asciiLower(parts[p + 1]) : "";
        if (lp == "t") { liaison_ = "t"; prev.clear(); continue; }
        const bool pron = lp == "il" || lp == "elle" || lp == "on" || lp == "ils" || lp == "elles";
        if (pron && !prev.empty() && (prev.back() == 't' || prev.back() == 'd')) liaison_ = "t";
        // Number words: vingt-deux vɛ̃t (not in quatre-vingt-deux; quatre-vingt-un has no liaison), quatre-vingts katʁə, dix-sept dis, dix-huit diz.
        if (lp == "vingt" && !next.empty() && prev != "quatre") part = "/vɛ̃t";
        else if (lp == "vingt" && prev == "quatre" && next == "un") part = "/vɛ̃";
        else if (lp == "quatre" && next.compare(0, 5, "vingt") == 0) part = "/katʁə";
        else if (lp == "dix" && next == "sept") part = "/dis";
        else if (lp == "dix" && (next == "huit" || next == "neuf")) part = "/diz";
        unaccented_ = p + 1 < parts.size();  // the accent on the last part (vient-il, quatre-vingt-dix)
        addWord(part, source);
        unaccented_ = false;
        prev = lp;
      }
      return;
    }
  }
  // IPA as it stands (a number word whose sound depends on the next one).
  if (!done && raw[0] == '/') ipa = raw.substr(1), done = true;
  // Elision (l'anno, dell'acqua, c'è; French l'ami, qu'il): the clitic is said with its host. Where the language
  // lists its clitics, a word with another apostrophe is a word of its own (aujourd'hui).
  size_t ap = std::string::npos;
  for (size_t i = 0; i + 1 < raw.size() && !done; ++i)
    if (raw[i] == '\'') { ap = i; break; }
  if (ap != std::string::npos && lang_.clitics && !inList(lang_.clitics, key.substr(0, ap))) ap = std::string::npos;
  if (done) {
  } else if (raw.find('+') != std::string::npos) {
    // A number word in pieces (drei+hundert+vier+und+zwanzig): one word, stressed on its first piece.
    size_t from = 0;
    for (bool firstPiece = true; from <= raw.size(); firstPiece = false) {
      size_t to = raw.find('+', from);
      if (to == std::string::npos) to = raw.size();
      ipa += wordIpa(raw.substr(from, to - from), firstPiece);
      from = to + 1;
    }
  } else if (ap != std::string::npos && !lang_.elidedVowel) {
    // (German geht's: one word; a rule language's rules see the apostrophe, Swahili ng'ombe)
    ipa = wordIpa(lang_.rules ? raw : raw.substr(0, ap) + raw.substr(ap + 1), true, &stressFinal);
  } else if (ap != std::string::npos && ap > 0) {
    std::string clitic = raw.substr(0, ap), host = raw.substr(ap + 1);
    if (phrase_.empty() && lang_.whWords && asciiLower(clitic) == "qu") whPhrase_ = true;
    std::string c = wordIpa(clitic + (lang_.elidedVowel ? lang_.elidedVowel : ""), false);
    if (lang_.elidedVowel) {  // less the vowel: the last character(s) of its IPA, a vowel and any length mark
      std::string v = lang_.elidedIpa ? lang_.elidedIpa : lang_.elidedVowel;
      if (c.size() >= v.size() && c.compare(c.size() - v.size(), v.size(), v) == 0) c.erase(c.size() - v.size());
    }
    key = asciiLower(host);
    // (French: a function word for host, qu'il, c'est, is unaccented too)
    ipa = c + wordIpa(host, !(lang_.clitics && inList(lang_.unstressed, key)), &stressFinal);
  } else {
    bool stress = !unaccented_;
    const std::string lw = asciiLower(raw);
    for (const char* const* u = lang_.unstressed; u && *u && stress; ++u)
      if (lw == *u) stress = false;
    ipa = wordIpa(raw, stress, &stressFinal);
  }
  // Raddoppiamento sintattico: double this word's first consonant if the last word asked for it.
  static const float kRs = param("IT_RS", 1.0f);
  if (doubleNext_ && kRs > 0 && !ipa.empty()) {
    size_t i = 0;
    if (ipa.compare(0, strlen("ˈ"), "ˈ") == 0) i = strlen("ˈ");
    if (i < ipa.size()) {
      size_t j = i;
      const uint32_t c0 = decodeUtf8(ipa, j);
      std::string first0;
      appendUtf8(first0, c0);
      const bool cons = !isVowelText(first0.c_str()) && c0 != 's' && c0 != 'j' && c0 != 'w' && c0 != 0x2c8;
      // (a plosive of an affricate doubles its closure: "t" + "t͡ʃ")
      if (cons) ipa.insert(0, first0);
    }
  }
  doubleNext_ = false;
  if (lang_.raddoppiamento) {
    const std::string lw = asciiLower(raw);
    bool trig = stressFinal && ipa.find("ˈ") != std::string::npos;
    for (const char* const* t = lang_.rsTriggers; t && *t && !trig; ++t)
      if (lw == *t) trig = true;
    doubleNext_ = trig;
  }
  if (lang_.germanSounds) {
    // German sound choices (each 0: the lexicon's symbol): DE_R_TRILL 1 r as the tongue tip's trill instead of the
    // uvular fricative ʁ (as southern speakers say it); DE_TS_SPLIT 1 t͡s as t + s; DE_V_APPROX 1 v as the
    // approximant ʋ (the lip near the teeth without friction).
    static const float kTrill = param("DE_R_TRILL", 2.0f), kTs = param("DE_TS_SPLIT", 1.0f),
                       kV = param("DE_V_APPROX", 0.0f);
    auto replaceAll = [&ipa](const std::string& a, const std::string& b) {
      for (size_t p = ipa.find(a); p != std::string::npos; p = ipa.find(a, p + b.size())) ipa.replace(p, a.size(), b);
    };
    if (kTrill > 1.5f) {  // 2: only before a vowel (the onset; a coda keeps its ʁ)
      for (size_t p = ipa.find("ʁ"); p != std::string::npos; p = ipa.find("ʁ", p + 1)) {
        size_t q = p + strlen("ʁ");
        std::string next;
        if (q < ipa.size()) appendUtf8(next, decodeUtf8(ipa, q));
        if (isVowelText(next.c_str())) ipa.replace(p, strlen("ʁ"), "r");
      }
    } else if (kTrill > 0) {
      replaceAll("ʁ", "r");
    }
    // DE_R_LOWERED 1: the ʁ left (after a vowel) as the lowered ʁ̞, a wider slit with less noise (0: ʁ).
    static const float kLowered = param("DE_R_LOWERED", 1.0f);
    if (kLowered > 0) replaceAll("ʁ", "ʁ̞");
    if (kTs > 0) replaceAll("t͡s", "ts");
    if (kV > 0) replaceAll("v", "ʋ");
  }
  // A vowel-initial word starts with the folds pressed shut (German Neueinsatz): ʔ (LANG_GLOTTAL 0: none).
  static const float kGlottal = param("LANG_GLOTTAL", 1.0f);
  if (lang_.glottalOnset && kGlottal > 0 && !ipa.empty()) {
    size_t j = ipa.compare(0, strlen("ˈ"), "ˈ") == 0 ? strlen("ˈ") : 0;
    if (j < ipa.size()) {
      std::string c0;
      appendUtf8(c0, decodeUtf8(ipa, j));
      if (isVowelText(c0.c_str())) ipa.insert(0, "ʔ");
    }
  }
  // Liaison: the last word's latent consonant becomes this word's onset when this word starts with a vowel.
  if (lang_.liaison) {
    if (phrase_.empty() && lang_.whWords) whPhrase_ = whPhrase_ || inList(lang_.whWords, key);
    size_t v0 = ipa.compare(0, strlen("ˈ"), "ˈ") == 0 ? strlen("ˈ") : 0;
    size_t v1 = v0;
    std::string firstSound;
    if (v0 < ipa.size()) appendUtf8(firstSound, decodeUtf8(ipa, v1));
    static const float kLiaison = param("FR_LIAISON", 1.0f);
    if (kLiaison > 0 && !liaison_.empty() && !phrase_.empty() && isVowelText(firstSound.c_str()) &&
        !inList(lang_.noLiaison, key)) {
      std::string c = liaison_;
      std::string& prev = phrase_.back().ipa;
      if (c[0] == '-' && !prev.empty()) {  // the last sound (its base letter and any marks) goes
        size_t k = prev.size();
        while (k > 0 && ((static_cast<unsigned char>(prev[k - 1]) & 0xc0) == 0x80)) --k;
        prev.erase(k > 0 ? k - 1 : 0);
        c.erase(0, 1);
      } else if (c[0] == '~') {  // the vowel loses its nasality (bon ami: bɔn)
        const size_t t = prev.rfind("̃");
        if (t != std::string::npos) prev.erase(t, strlen("̃"));
        c.erase(0, 1);
      }
      ipa.insert(v0, c);
    }
    liaison_.clear();
    for (size_t l = 0; l < lang_.liaisonCount; ++l)
      if (key == lang_.liaison[l][0]) liaison_ = lang_.liaison[l][1];
  }
  phrase_.push_back({ipa, source});
  prevWord_ = raw;
}

// Words separated by spaces ("zum beispiel"), each from the same input word.
void LangReader::addWords(const std::string& text, int source) {
  size_t from = 0;
  while (from <= text.size()) {
    size_t to = text.find(' ', from);
    if (to == std::string::npos) to = text.size();
    if (to > from) addWord(text.substr(from, to - from), source);
    from = to + 1;
  }
}

void LangReader::addNumber(const std::string& text, int source) {
  // Digits with group separators (1.000.000) and a decimal separator (3,14).
  std::string intPart, frac;
  bool inFrac = false;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c >= '0' && c <= '9') {
      (inFrac ? frac : intPart) += c;
    } else if (c == lang_.groupSep && !inFrac) {
      // a group separator when three digits follow, or Indian 2-digit grouping followed by another comma (1,00,000); else decimal
      size_t k = i + 1, n = 0;
      while (k < text.size() && text[k] >= '0' && text[k] <= '9') ++k, ++n;
      const bool indianGroup = c == ',' && n == 2 && k < text.size() && text[k] == ',';
      if (n != 3 && !indianGroup) inFrac = true;
    } else if (c == lang_.decimalSep || c == '.' || c == ',') {
      inFrac = true;
    }
  }
  std::vector<std::string> words;
  auto spellDigits = [&](const std::string& d) {
    if (d.size() > 15) {
      for (char c : d) lang_.spell(static_cast<unsigned long long>(c - '0'), words);
      return;
    }
    lang_.spell(std::stoull(d), words);
  };
  if (lang_.spellYear && frac.empty() && text.size() == 4 && intPart.size() == 4 && intPart[0] == '1' && intPart[1] != '0')
    lang_.spellYear(std::stoull(intPart), words);
  else if (!intPart.empty())
    spellDigits(intPart);
  if (!frac.empty()) {
    words.push_back(lang_.decimalWord);
    if (frac[0] == '0' || frac.size() > 2 || lang_.fracDigits) {
      for (char c : frac) lang_.spell(static_cast<unsigned long long>(c - '0'), words);
    } else {
      spellDigits(frac);
    }
  }
  for (size_t wi = 0; wi < words.size(); ++wi) {
    // (French: a number is one accentual phrase, its last word accented)
    unaccented_ = lang_.finalStress && wi + 1 < words.size();
    size_t sp;
    std::string rest = words[wi];
    while ((sp = rest.find(' ')) != std::string::npos) {
      addWord(rest.substr(0, sp), source);
      rest = rest.substr(sp + 1);
    }
    addWord(rest, source);
  }
  unaccented_ = false;
}

// The phrase's melody (semitones from the base pitch), one value per vowel: a declining baseline, a rise on the
// stressed vowel of each stressed word, and at the last stressed vowel (the nucleus) the phrase's ending: a fall
// to low for a statement, a rise for a question, a small fall to above the baseline before a comma. The vowels after
// the nucleus stay at the ending's level.
// French connected speech, over a phrase's words: a mute e (ə) after a single consonant that follows a vowel is
// dropped before a consonant or a vowel (la petite: lapətit -> laptit; je ne sais pas: ʒən sɛ pa), the phrase's
// first word keeping its own; the phrase's last full vowel is long (the phrase-final lengthening).
void LangReader::frenchPhrase() {
  static const float kDrop = param("FR_SCHWA_DROP", 1.0f), kLong = param("FR_FINAL_LONG", 1.0f);
  // The phrase as sounds: a base letter with its marks (◌̃ ː, a tie bar with the next letter); ˈ apart.
  struct U { size_t item; std::string text; int kind; };  // kind 0 consonant, 1 vowel, 2 stress mark
  std::vector<U> u;
  for (size_t i = 0; i < phrase_.size(); ++i) {
    const std::string& t = phrase_[i].ipa;
    for (size_t k = 0; k < t.size();) {
      const size_t at = k;
      const uint32_t cp = decodeUtf8(t, k);
      const std::string one(t, at, k - at);
      const bool attach = (cp >= 0x300 && cp <= 0x36f) || cp == 0x2d0;
      if (attach && !u.empty() && u.back().item == i && u.back().kind != 2) {
        u.back().text += one;
        if (cp == 0x361 && k < t.size()) {  // the tied letter
          const size_t b = k;
          decodeUtf8(t, k);
          u.back().text.append(t, b, k - b);
        }
        continue;
      }
      u.push_back({i, one, cp == 0x2c8 ? 2 : isVowelText(one.c_str()) ? 1 : 0});
    }
  }
  std::vector<bool> gone(u.size(), false);
  if (kDrop > 0) {
    for (size_t s = 0; s < u.size(); ++s) {
      if (u[s].text != "ə" || u[s].item == 0) continue;
      int cons = 0;
      bool vowelBefore = false;
      for (size_t b = s; b-- > 0;) {
        if (gone[b] || u[b].kind == 2) continue;
        if (u[b].kind == 1) { vowelBefore = true; break; }
        ++cons;
      }
      size_t a = s + 1;
      while (a < u.size() && (gone[a] || u[a].kind == 2)) ++a;
      if (cons == 1 && vowelBefore && a < u.size()) gone[s] = true;
    }
  }
  // The phrase's last full vowel: long, and accented even in a function word (je ne sais pas; pas alone).
  static const float kLastAccent = param("FR_LAST_ACCENT", 1.0f);
  for (size_t s = u.size(); s-- > 0;) {
    if (gone[s] || u[s].kind != 1 || u[s].text == "ə") continue;
    if (kLong > 0 && u[s].text.find("ː") == std::string::npos) u[s].text += "ː";
    bool marked = false;
    for (const U& x : u)
      if (x.item == u[s].item && x.kind == 2) marked = true;
    if (kLastAccent > 0 && !marked) {  // the mark before the vowel's onset consonant (in its word)
      const size_t at = s > 0 && u[s - 1].item == u[s].item && u[s - 1].kind == 0 && !gone[s - 1] ? s - 1 : s;
      u.insert(u.begin() + at, U{u[s].item, "ˈ", 2});
      gone.insert(gone.begin() + at, false);
    }
    break;
  }
  // The r (FR_R): 3 ʁ̞, the uvular fricative lowered (a wide slit: voiced, weak noise); 0 the plain ʁ (a strong
  // hiss); 1 the tapped r; 2 ɣ, a velar fricative.
  static const int kR = static_cast<int>(param("FR_R", 3.0f));
  // The nasal vowels' mouth (FR_NASAL_Q; 0: the oral vowels' shapes, heard as a): Parisian ɑ̃ is rounded toward ɒ, ɔ̃ close to o, ɛ̃ open toward æ.
  static const float kNasalQ = param("FR_NASAL_Q", 1.0f);
  for (U& x : u) {
    if (x.text == "ʁ" && kR == 1) x.text = "ɾ";
    else if (x.text == "ʁ" && kR == 3) x.text = "ʁ̞";
    else if (x.text == "ʁ" && kR == 2) x.text = "ɣ";
    // The close vowels said closer and fronter than the shared shapes, which sit low for French (FR_VOWELS, bits;
    // default 3): 1 y fronted (y̟, F2 1.6 -> 2 kHz), 2 e in ɪ's tongue shape (F1 490 -> 410 Hz, F2 1.7 -> 1.9 kHz),
    // 4 e raised (e̝), 8 o raised (o̝), 16 ø raised (ø̝).
    static const int kVow = static_cast<int>(param("FR_VOWELS", 3.0f));
    if (x.kind == 1 && x.text.find("̃") == std::string::npos) {
      const std::string b = x.text.substr(0, x.text[0] & 0x80 ? 2 : 1), rest = x.text.substr(b.size());
      if ((kVow & 1) && b == "y") x.text = "y̟" + rest;
      else if ((kVow & 2) && b == "e") x.text = "ɪ" + rest;
      else if ((kVow & 4) && b == "e") x.text = "e̝" + rest;
      else if ((kVow & 8) && b == "o") x.text = "o̝" + rest;
      else if ((kVow & 16) && b == "ø") x.text = "ø̝" + rest;
    }
    if (kNasalQ > 0 && x.kind == 1 && x.text.find("̃") != std::string::npos) {
      static const char* const kQ[][2] = {{"ɑ", "ɒ"}, {"ɔ", "o"}, {"ɛ", "æ"}};
      for (const auto& q : kQ)
        if (!x.text.compare(0, strlen(q[0]), q[0])) { x.text.replace(0, strlen(q[0]), q[1]); break; }
    }
  }
  for (Item& it : phrase_) it.ipa.clear();
  for (size_t s = 0; s < u.size(); ++s)
    if (!gone[s]) phrase_[u[s].item].ipa += u[s].text;
}

// German phrase-final lengthening (owner 2026-12-07, "'weg' the e could be longer in German"): the phrase's last
// stressed vowel, when short, gets the half-long mark ˑ (DE_FINAL_HALF_LONG 0: off).
template <class Items> static void halfLongLast(Items& phrase) {
  for (size_t i = phrase.size(); i-- > 0;) {
    std::string& t = phrase[i].ipa;
    const size_t st = t.rfind("ˈ");
    if (st == std::string::npos) continue;
    for (size_t k = st + std::string("ˈ").size(); k < t.size();) {
      const size_t at = k;
      decodeUtf8(t, k);
      if (!isVowelText(t.substr(at, k - at).c_str())) continue;
      size_t peek = k;
      if (k < t.size() && decodeUtf8(t, peek) == 0x32f) { k = peek; continue; }  // non-syllabic offglide
      size_t e = k;  // past the vowel's combining marks
      while (e < t.size()) {
        size_t n = e;
        const uint32_t cp = decodeUtf8(t, n);
        if (!((cp >= 0x300 && cp <= 0x36f) || cp == 0x2d0 || cp == 0x2d1)) break;
        if (cp == 0x2d0 || cp == 0x2d1) return;  // already long
        e = n;
      }
      t.insert(e, "ˑ");
      return;
    }
    return;
  }
}

namespace {
// Tone letters (˥ ˦ ˧ ˨ ˩, U+02E5-U+02E9; langreader.h "Tones").
bool isToneLetter(uint32_t cp) { return cp >= 0x2e5 && cp <= 0x2e9; }
// The tone letters of the syllable whose vowel ends at byte k of the IPA t, as levels '5' (˥) to '1' (˩): the
// first run of them before the next syllabic vowel ("" none).
std::string toneAfter(const std::string& t, size_t k) {
  std::string levels;
  while (k < t.size()) {
    const uint32_t cp = decodeUtf8(t, k);
    if (isToneLetter(cp)) {
      levels += static_cast<char>('5' - (cp - 0x2e5));
      continue;
    }
    if (!levels.empty()) break;
    std::string u;
    appendUtf8(u, cp);
    size_t peek = k;
    if (isVowelText(u.c_str()) && !(k < t.size() && decodeUtf8(t, peek) == 0x32f)) break;
  }
  return levels;
}
}  // namespace

void LangReader::endPhrase(char mark) {
  if (phrase_.empty()) return;
  if (lang_.schwaDrop) frenchPhrase();
  prevWord_.clear();
  if (lang_.sandhi) {  // (the rule-based languages: the sounds across words)
    std::vector<std::vector<std::string>> words;
    for (const Item& it : phrase_) words.push_back(splitIpa(it.ipa));
    lang_.sandhi(words);
    for (size_t i = 0; i < phrase_.size(); ++i) {
      phrase_[i].ipa.clear();
      for (const std::string& u : words[i]) phrase_[i].ipa += u;
    }
  }
  static const float kDeHalfLong = param("DE_FINAL_HALF_LONG", 1.0f);
  if (kDeHalfLong > 0 && !std::strcmp(lang_.code, "de")) halfLongLast(phrase_);
  // Collapse modifier-bearing geminate consonants (<C><mod>[ˈ]<C><mod> -> [ˈ]<C><mod>ː)
  // so Synth::push lengthens the modified consonant instead of emitting two separate bursts.
  {
    auto hasModifier = [](const std::string& tok) {
      size_t k = 0;
      const uint32_t cp = decodeUtf8(tok, k);
      if (k >= tok.size() || cp == 0x2c8 || cp == 0x2cc) return false;
      if (tok.find("ː") != std::string::npos || tok.find("͡") != std::string::npos || tok.find("͜") != std::string::npos) return false;
      return !isVowelText(tok.c_str());
    };
    for (Item& it : phrase_) {
      auto toks = splitIpa(it.ipa);
      bool changed = false;
      std::string out;
      for (size_t i = 0; i < toks.size(); ++i) {
        if (i + 1 < toks.size() && toks[i] == toks[i + 1] && hasModifier(toks[i])) {
          out += toks[i];
          out += "ː";
          ++i;
          changed = true;
          continue;
        }
        if (i + 2 < toks.size() && toks[i + 1] == "ˈ" && toks[i] == toks[i + 2] && hasModifier(toks[i])) {
          out += "ˈ";
          out += toks[i];
          out += "ː";
          i += 2;
          changed = true;
          continue;
        }
        out += toks[i];
      }
      if (changed) it.ipa = std::move(out);
    }
  }
  const bool wh = whPhrase_;
  whPhrase_ = false;
  liaison_.clear();
  if (capture_) {
    for (size_t i = 0; i < phrase_.size(); ++i) *capture_ += (i ? " " : "") + phrase_[i].ipa;
    *capture_ += std::string(" ") + (mark == '?' || mark == '!' ? mark : mark == ',' ? ',' : '.') + "\n";
    phrase_.clear();
    doubleNext_ = false;
    if (mark != ',') sentenceStart_ = true;
    return;
  }
  static const float kMelody = param("LANG_MELODY", 1.0f);  // 0: the stress marks' own pitch (flat otherwise)
  static const float kDecl = param("LANG_DECL_ST", -0.25f), kDeclMax = param("LANG_DECL_MAX_ST", -4.0f);
  static const float kAccent = param("LANG_ACCENT_ST", 3.5f), kFirstAccent = param("LANG_FIRST_ACCENT_ST", 1.0f);
  static const float kFinalLow = param("LANG_FINAL_LOW_ST", -5.5f), kQuestionHigh = param("LANG_QUESTION_ST", 5.0f);
  static const float kContinuation = param("LANG_CONT_ST", -1.0f);
  // The vowels: count them, find the nucleus.
  struct V { size_t item, byte; bool stressed; std::string tone; };
  std::vector<V> vowels;
  bool toned = false;  // (a tone letter in the phrase: the tone melody below)
  for (size_t i = 0; i < phrase_.size(); ++i) {
    const std::string& t = phrase_[i].ipa;
    bool mark2 = false;
    uint32_t prev = 0;
    for (size_t k = 0; k < t.size();) {
      const size_t at = k;
      const uint32_t cp = decodeUtf8(t, k);
      if (cp == 0x2c8) mark2 = true;
      std::string u;
      appendUtf8(u, cp);
      size_t peek = k;
      const bool nonSyllabic = k < t.size() && decodeUtf8(t, peek) == 0x32f;  // ɪ̯ ɐ̯: a glide, not a nucleus
      if (prev != 0x361 && isVowelText(u.c_str()) && !nonSyllabic) {
        vowels.push_back({i, at, mark2, toneAfter(t, k)});
        toned = toned || !vowels.back().tone.empty();
        mark2 = false;
      }
      prev = cp;
    }
  }
  int nucleus = -1;
  for (size_t v = 0; v < vowels.size(); ++v)
    if (vowels[v].stressed) nucleus = static_cast<int>(v);
  if (nucleus < 0 && !vowels.empty()) nucleus = static_cast<int>(vowels.size()) - 1;
  const float n = static_cast<float>(vowels.size());
  const float declTotal = std::max(kDecl * n, kDeclMax);
  // A question with a question word falls as a statement does; a rising continuation (risingContinuation) ends a
  // comma's phrase as a question rises, to LANG_CONT_RISE_ST.
  static const float kContRise = param("LANG_CONT_RISE_ST", 2.5f);
  const bool comma = mark == ',', riseCont = comma && lang_.risingContinuation;
  const bool question = (mark == '?' && !whSentence_) || riseCont;
  const float ending = riseCont ? kContRise : question ? kQuestionHigh : comma ? kContinuation : kFinalLow;
  // French: the phrase's last full vowel (not a mute e) carries the ending.
  int frNucleus = static_cast<int>(vowels.size()) - 1;
  while (frNucleus > 0 && !phrase_[vowels[frNucleus].item].ipa.compare(vowels[frNucleus].byte, strlen("ə"), "ə"))
    --frNucleus;
  size_t vi = 0;
  bool firstAccent = true;
  for (size_t i = 0; i < phrase_.size(); ++i) {
    const std::string& t = phrase_[i].ipa;
    synth_->setWord(phrase_[i].source);
    if (i) synth_->pushText("-");
    for (size_t k = 0; k < t.size();) {
      const size_t at = k;
      const uint32_t cp = decodeUtf8(t, k);
      if (isToneLetter(cp)) continue;  // (said as the vowel's pitch)
      if (kMelody > 0 && vi < vowels.size() && vowels[vi].item == i && vowels[vi].byte == at) {
        const float x = n > 1 ? static_cast<float>(vi) / (n - 1) : 0.0f;
        const float base = declTotal * x;
        const int v = static_cast<int>(vi);
        static const float kFrMelody = param("FR_MELODY", 1.0f);  // 0: the generic melody
        if (toned) {
          // Tones (langreader.h, "Tones"): each tone letter a level LANG_TONE_STEP_ST apart, ˧ the declining
          // baseline; a contour from its second-to-last letter (at a quarter of the vowel) to its last (at 0.9);
          // a vowel without tone letters goes on at the level the syllable before ended on. The phrase's last
          // vowel ends LANG_TONE_FINAL_ST lower in a statement, LANG_TONE_QUESTION_ST higher in a question; with
          // Language::toneQuestionRise (Yoruba) level in a statement and by the stress melody's question ending
          // (LANG_QUESTION_ST) higher in a question.
          static const float kStep = param("LANG_TONE_STEP_ST", 3.0f);
          static const float kToneFinal = param("LANG_TONE_FINAL_ST", -1.5f), kToneQ = param("LANG_TONE_QUESTION_ST", 3.0f);
          const std::string& tone = vowels[vi].tone;
          const auto level = [](char c) { return static_cast<float>(c - '3'); };
          float from = toneLevel_, to = toneLevel_;
          if (!tone.empty()) from = level(tone.size() >= 2 ? tone[tone.size() - 2] : tone[0]), to = level(tone.back());
          const bool last = v + 1 == static_cast<int>(vowels.size());
          const float close = lang_.toneQuestionRise ? (last && question ? ending : 0.0f)
                                                     : !last || comma ? 0.0f : question ? kToneQ : kToneFinal;
          const float end = to * kStep + close;
          synth_->setPitch(base + from * kStep);
          if (from != to || end != to * kStep) synth_->setPitchEnd(base + end);
          toneLevel_ = to;
        } else if (lang_.finalStress && kFrMelody > 0) {
          // French: each accentual phrase (a content word and the function words before it) rises to its last
          // syllable; the phrase's last full syllable carries its ending: a fall in a statement or a question that
          // starts with a question word, a rise before a comma (continuation), a higher rise in a yes/no question.
          static const float kAp = param("FR_AP_RISE_ST", 3.0f), kNucStart = param("FR_NUC_ST", 1.0f);
          static const float kFrLow = param("FR_FINAL_LOW_ST", -3.0f), kFrCont = param("FR_CONT_ST", 4.0f);
          static const float kFrQ = param("FR_QUESTION_ST", 7.0f), kWhFirst = param("FR_WH_FIRST_ST", 2.5f);
          const bool rise = (question && !wh) || comma;
          if (v == frNucleus) {
            synth_->setPitch(base + kNucStart);
            synth_->setPitchEnd(rise ? base + (question ? kFrQ : kFrCont) : kFrLow);
          } else if (v > frNucleus) {
            synth_->setPitch(rise ? base + (question ? kFrQ : kFrCont) : kFrLow);
          } else if (vowels[vi].stressed) {
            const float top = base + kAp + (firstAccent && wh ? kWhFirst : 0.0f);
            synth_->setPitch(base + 0.4f * (top - base));
            synth_->setPitchEnd(top);
            firstAccent = false;
          } else {
            synth_->setPitch(base);
          }
        } else if (v == nucleus) {
          synth_->setPitch(base + (question ? 0.0f : kAccent * 0.7f));
          synth_->setPitchEnd(v + 1 == static_cast<int>(vowels.size()) || !question ? ending : base + 2.0f);
        } else if (v > nucleus) {
          synth_->setPitch(question ? ending : ending + (comma ? 0.0f : 0.5f));
        } else if (vowels[vi].stressed) {
          synth_->setPitch(base + kAccent + (firstAccent ? kFirstAccent : 0.0f));
          firstAccent = false;
        } else {
          synth_->setPitch(base);
        }
        ++vi;
      }
      synth_->pushText(std::string_view(t).substr(at, k - at));
    }
  }
  synth_->pushText(mark == '?' || mark == '!' ? (mark == '?' ? "?" : "!") : comma ? "," : ".");
  toneLevel_ = 0;
  phrase_.clear();
  doubleNext_ = false;
  if (!comma) sentenceStart_ = true;
}

// The text with the Arabic-Indic and Devanagari digits as 0-9 (Arabic's decimal and thousands separators as the
// language's), everything else as it is.
static void appendDigits(std::string& out, std::string_view text, const Language& lang) {
  for (size_t i = 0; i < text.size();) {
    const size_t at = i;
    const unsigned char lead = static_cast<unsigned char>(text[i]);
    const size_t need = lead < 0x80 ? 1 : (lead & 0xe0) == 0xc0 ? 2 : (lead & 0xf0) == 0xe0 ? 3 : (lead & 0xf8) == 0xf0 ? 4 : 1;
    const uint32_t cp = decodeUtf8(text, i);
    if (i - at != need) out.append(text.substr(at, i - at));
    else if (cp >= 0x660 && cp <= 0x669) out += static_cast<char>('0' + (cp - 0x660));
    else if (cp >= 0x6f0 && cp <= 0x6f9) out += static_cast<char>('0' + (cp - 0x6f0));
    else if (cp >= 0x966 && cp <= 0x96f) out += static_cast<char>('0' + (cp - 0x966));
    else if (cp == 0x66b) out += lang.decimalSep;
    else if (cp == 0x66c && lang.groupSep) out += lang.groupSep;
    else out.append(text.substr(at, i - at));
  }
}

// Reads text up to its end; final: the last word may end there.
void LangReader::process(std::string_view text, bool final) {
  (void)final;
  // (a language's other script: Language::extraLetter)
  const auto isLetterCp = [this](uint32_t c) { return puhuja::isLetterCp(c) || (lang_.extraLetter && lang_.extraLetter(c)); };
  size_t i = 0;
  const size_t n = text.size();
  while (i < n) {
    size_t j = i;
    const uint32_t cp = decodeUtf8(text, j);
    if (isLetterCp(cp) && lang_.multiAbbrev) {
      // An abbreviation of several letters, each with its period, spaces between or not (z. B., d.h.).
      bool hit = false;
      for (size_t a = 0; a < lang_.multiAbbrevCount && !hit; ++a) {
        const std::string_view pat = lang_.multiAbbrev[a][0];
        size_t k = i, q = 0;
        while (q < pat.size() && k < n) {
          if (text[k] == ' ' && q > 0 && pat[q - 1] == '.') { ++k; continue; }
          size_t k2 = k, q2 = q;
          if (lowerCp(decodeUtf8(text, k2)) != decodeUtf8(pat, q2)) break;
          k = k2;
          q = q2;
        }
        size_t k3 = k;
        if (q < pat.size() || (k < n && isLetterCp(decodeUtf8(text, k3)))) continue;
        addWords(lang_.multiAbbrev[a][1], ++sourceWord_);
        i = k;
        hit = true;
      }
      if (hit) continue;
    }
    if (isLetterCp(cp)) {
      // A word: letters and inner apostrophes (l'anno, po').
      size_t k = i;
      std::string word;
      int caps = 0, letters = 0;
      uint32_t lastCp = 0;
      while (k < n) {
        size_t m = k;
        const uint32_t c = decodeUtf8(text, m);
        if ((c == 0x301 || c == 0x300) && !word.empty() && isLetterCp(lastCp) && lastCp >= 0x400) {
          word.append(text.substr(k, m - k));  // (a stress mark on a Cyrillic vowel: моло́ко)
          k = m;
        } else if (isLetterCp(c)) {
          ++letters;
          lastCp = c;
          if (c >= 'A' && c <= 'Z') ++caps;
          word.append(text.substr(k, m - k));
          k = m;
        } else if (c == '\'' || c == 0x2019) {
          word += '\'';
          k = m;
          size_t q = m;
          if (q >= n || !isLetterCp(decodeUtf8(text, q))) break;  // a final apostrophe (po')
        } else if (lang_.toneDigits && c >= '1' && c <= '5' && !word.empty()) {  // pinyin's tone numbers (ni3)
          word += static_cast<char>(c);
          k = m;
        } else if (c == '-' && lang_.compounds && !word.empty()) {  // French: hyphenated words (est-ce, a-t-il)
          size_t q = m;
          if (q >= n || !isLetterCp(decodeUtf8(text, q))) break;
          word += '-';
          k = m;
        } else if (c >= 0x300 && c <= 0x36f && !word.empty()) {  // a combining mark on the letter (Yoruba ẹ́ ọ̀)
          word.append(text.substr(k, m - k));
          k = m;
        } else {
          break;
        }
      }
      const int source = ++sourceWord_;
      // An abbreviation with its period (sig. dott. ecc.) or a unit (km).
      const std::string lw = asciiLower(word);
      bool done = false;
      const bool period = k < n && text[k] == '.';
      size_t kOrd = k;
      const bool ordSign = k < n && decodeUtf8(text, kOrd) == 0xba;  // Portuguese nº
      for (size_t a = 0; a < lang_.abbrevCount && !done; ++a) {
        const char* abbr = lang_.abbrev[a][0];
        const bool bare = abbr[0] == '=';  // read with or without its period (Mme)
        const std::string_view keyA(abbr + (bare ? 1 : 0));
        const bool matchOrd = ordSign && keyA == lw + "º";
        if (!matchOrd && lw != keyA) continue;
        const bool unit = lw == "km" || lw == "kg" || lw == "cm" || lw == "mm" || lw == "min" || lw == "h";
        if (!matchOrd && !period && !unit && !bare) continue;
        if (!matchOrd && !unit && period && lw.size() == 1 && word[0] >= 'a' && word[0] <= 'z' && lw != "n" && lw != "u") continue;
        std::string rest = lang_.abbrev[a][1];
        size_t sp;
        while ((sp = rest.find(' ')) != std::string::npos) {
          addWord(rest.substr(0, sp), source);
          rest = rest.substr(sp + 1);
        }
        addWord(rest, source);
        if (matchOrd) {
          k = kOrd;
        } else if (period && !unit) {
          // The period ends the sentence too when a capital or the end follows a line end.
          ++k;
        }
        done = true;
      }
      if (!done && caps == letters && letters >= 2 && lang_.letterNames) {
        bool hasVowel = false;
        for (char c : lw) hasVowel = hasVowel || strchr("aeiouy", c);
        if (!hasVowel) {
          for (char c : lw)
            if (c >= 'a' && c <= 'z') {
              std::string name = lang_.letterNames[c - 'a'];
              size_t sp;
              while ((sp = name.find(' ')) != std::string::npos) {
                addWord(name.substr(0, sp), source);
                name = name.substr(sp + 1);
              }
              addWord(name, source);
            }
          done = true;
        }
      }
      if (!done) addWord(word, source);
      lastWord_ = lw;
      i = k;
      continue;
    }
    if (cp >= '0' && cp <= '9') {
      size_t k = i;
      while (k < n && ((text[k] >= '0' && text[k] <= '9') ||
                       ((text[k] == '.' || text[k] == ',') && k + 1 < n && text[k + 1] >= '0' && text[k + 1] <= '9')))
        ++k;
      // Digit groups apart by a space (French 1 000 000; also a no-break or narrow no-break space): a group of three
      // digits after a space joins the number (only when the head is 1-3 plain digits, and stop after a decimal comma).
      const bool canGroup = lang_.groupSpace && k - i <= 3 &&
                            text.substr(i, k - i).find_first_of(".,") == std::string_view::npos;
      while (canGroup && k < n) {
        size_t m = k;
        const uint32_t sp = decodeUtf8(text, m);
        if (sp != ' ' && sp != 0xa0 && sp != 0x202f) break;
        size_t e = m;
        while (e < n && text[e] >= '0' && text[e] <= '9') ++e;
        if (e - m != 3) break;
        k = e;
        if (k < n && text[k] == ',' && k + 1 < n && text[k + 1] >= '0' && text[k + 1] <= '9') {
          ++k;
          while (k < n && text[k] >= '0' && text[k] <= '9') ++k;
          break;
        }
      }
      const int source = ++sourceWord_;
      const std::string num(text.substr(i, k - i));
      // French ordinals (1er, 1re, 2e, 3ème, 2nd, XXe excepted): the letters right after the digits.
      if (lang_.ordinal && num.size() <= 9 && num.find_first_not_of("0123456789") == std::string::npos) {
        size_t m = k;
        std::string suf;
        while (m < n) {
          size_t q = m;
          const uint32_t c = decodeUtf8(text, q);
          if (!isLetterCp(c)) break;
          appendUtf8(suf, lowerCp(c));
          m = q;
        }
        static const char* const kSuffixes[] = {"er", "re", "ère", "ere", "e", "ème", "eme", "è", "nd", "nde", "ers",
                                                "res", "ères", "es", "èmes", "emes", "nds", "ndes", nullptr};
        if (!suf.empty() && inList(kSuffixes, suf)) {
          std::vector<std::string> ws;
          lang_.ordinal(std::stoull(num), suf, ws);
          for (size_t wi = 0; wi < ws.size(); ++wi) {
            unaccented_ = lang_.finalStress && wi + 1 < ws.size();
            addWord(ws[wi], source);
          }
          unaccented_ = false;
          i = m;
          continue;
        }
      }
      // Ordinals (1º 2ª): Italian primo, seconda ...
      size_t m = k;
      const uint32_t after = k < n ? decodeUtf8(text, m) : 0;
      if ((after == 0xba || after == 0xaa) && !strcmp(lang_.code, "it") && num.size() <= 3 &&
          num.find_first_of(".,") == std::string::npos) {
        static const char* const kOrd[] = {"", "prim", "second", "terz", "quart", "quint", "sest", "settim", "ottav",
                                           "non", "decim"};
        const unsigned v = static_cast<unsigned>(std::stoul(num));
        std::string w;
        if (v >= 1 && v <= 10) {
          w = kOrd[v];
        } else {
          std::vector<std::string> ws;
          lang_.spell(v, ws);
          for (size_t q = 0; q + 1 < ws.size(); ++q) addWord(ws[q], source);
          w = ws.back();
          constexpr size_t kTre = sizeof("tré") - 1;  // 4 bytes in UTF-8
          if (w.size() >= kTre && w.compare(w.size() - kTre, kTre, "tré") == 0)
            w = w.substr(0, w.size() - kTre) + "tre";
          else if (!w.empty() && w.back() != 'e')
            w.pop_back();
          w += "esim";
        }
        w += after == 0xaa ? "a" : "o";
        addWord(w, source);
        i = m;
        continue;
      }
      // German ordinals: "am 3. Mai", "der 2. Platz", "zum 21. Mal" (a period, then a month, a lower-case word or
      // after an article or a preposition with one): dritten, zweite, einundzwanzigsten.
      if (lang_.ordinalDot && k + 1 < n && text[k] == '.' && text[k + 1] == ' ' && num.size() <= 3 &&
          num.find_first_of(".,") == std::string::npos) {
        size_t w0 = k + 1;
        while (w0 < n && text[w0] == ' ') ++w0;
        std::string next;
        for (size_t q = w0; q < n;) {
          size_t q2 = q;
          const uint32_t c = decodeUtf8(text, q2);
          if (!isLetterCp(c)) break;
          appendUtf8(next, lowerCp(c));
          q = q2;
        }
        static const char* const kMonths[] = {"januar", "februar", "märz", "april", "mai", "juni", "juli", "august",
                                               "september", "oktober", "november", "dezember", "jan", "feb", "aug",
                                               "sept", "okt", "nov", "dez", nullptr};
        static const char* const kWeak[] = {"am", "im", "vom", "zum", "beim", "zur", "den", "dem", "des", nullptr};
        static const char* const kStrong[] = {"der", "die", "das", nullptr};
        auto in = [](const std::string& w, const char* const* list) {
          for (; *list; ++list)
            if (w == *list) return true;
          return false;
        };
        size_t w1 = w0;
        const uint32_t c0 = w0 < n ? decodeUtf8(text, w1) : 0;
        const bool lower = !next.empty() && lowerCp(c0) == c0;
        if (!next.empty() && (in(next, kMonths) || lower || in(lastWord_, kWeak) || in(lastWord_, kStrong))) {
          std::vector<std::string> ws;
          lang_.spell(std::stoull(num), ws);
          std::string& w = ws.back();
          const size_t plus = w.rfind('+');
          const std::string piece = plus == std::string::npos ? w : w.substr(plus + 1);
          std::string ord;
          if (piece == "eins") ord = "erst";
          else if (piece == "drei") ord = "dritt";
          else if (piece == "sieben") ord = "siebt";
          else if (piece == "acht") ord = "acht";
          else if ((piece.size() >= 3 && piece.compare(piece.size() - 3, 3, "zig") == 0) ||
                   (piece.size() >= 4 && piece.compare(piece.size() - 4, 4, "ßig") == 0) ||
                   piece == "hundert" || piece == "tausend")
            ord = piece + "st";
          else ord = piece + "t";
          ord += in(lastWord_, kStrong) ? "e" : "en";
          w = (plus == std::string::npos ? std::string() : w.substr(0, plus + 1)) + ord;
          for (const std::string& x : ws) addWord(x, source);
          lastWord_.clear();
          i = k + 1;
          continue;
        }
      }
      addNumber(num, source);
      lastWord_.clear();
      i = k;
      continue;
    }
    i = j;
    if (lang_.symbols) {  // the language's words for symbols (% € &)
      std::string sym;
      appendUtf8(sym, cp);
      bool said = false;
      for (size_t y = 0; y < lang_.symbolCount && !said; ++y) {
        if (sym != lang_.symbols[y][0]) continue;
        const int source = ++sourceWord_;
        std::string rest = lang_.symbols[y][1];
        size_t sp;
        while ((sp = rest.find(' ')) != std::string::npos) {
          addWord(rest.substr(0, sp), source);
          rest = rest.substr(sp + 1);
        }
        addWord(rest, source);
        said = true;
      }
      if (said) continue;
    }
    switch (cp) {
      case ',': case ';': case ':': case '(': case ')': case 0x2013: case 0x2014: endPhrase(','); break;
      case '.': case '!': case '?': case 0x2026: endPhrase(cp == 0x2026 ? '.' : static_cast<char>(cp)); break;
      // (Chinese and Japanese punctuation: 、，；： and 。！？, full width)
      case 0x3001: case 0xff0c: case 0xff1b: case 0xff1a: endPhrase(','); break;
      case 0x3002: case 0xff0e: endPhrase('.'); break;
      case 0xff01: endPhrase('!'); break;
      case 0xff1f: endPhrase('?'); break;
      case 0x60c: case 0x61b: endPhrase(','); break;              // Arabic comma, semicolon
      case 0x61f: endPhrase('?'); break;                          // Arabic question mark
      case 0x6d4: case 0x964: case 0x965: endPhrase('.'); break;  // Arabic full stop, the danda
      case '\n': endPhrase('.'); break;
      case '%': addWords(lang_.percentWords, ++sourceWord_); break;
      case 0x20ac: addWord("euro", ++sourceWord_); break;
      case '&': addWord(lang_.andWord, ++sourceWord_); break;
      case '+': addWord(lang_.plusWord, ++sourceWord_); break;
      default: break;
    }
  }
}

void LangReader::push(std::string_view text) {
  buffer_.append(text);
  {  // (the other scripts' digits; a digit split between two pieces is whole by the second)
    std::string t;
    appendDigits(t, buffer_, lang_);
    buffer_.swap(t);
  }
  // Read up to the last whitespace after a sentence mark or a line end (whole sentences, as the English reader:
  // the synth plans a sentence's phrases together, so a text fed in pieces renders the same); the rest may grow.
  size_t cut = std::string::npos;
  for (size_t i = buffer_.size(); i-- > 0;) {
    const char c = buffer_[i];
    // Do not cut after a German ordinal ("3.") or a short abbreviation token ("z. B.", "p. ej.", "т. е.").
    bool deferDot = false;
    if (i >= 2 && buffer_[i - 1] == '.') {
      if (lang_.ordinalDot && buffer_[i - 2] >= '0' && buffer_[i - 2] <= '9') deferDot = true;
      if (!deferDot && (lang_.ordinalDot || lang_.multiAbbrev)) {
        size_t w0 = i - 1;
        while (w0 > 0 && buffer_[w0 - 1] != ' ' && buffer_[w0 - 1] != '\t' && buffer_[w0 - 1] != '\n' && buffer_[w0 - 1] != '.') --w0;
        size_t cpCount = 0;
        for (size_t p = w0; p < i - 1;) {
          if (!isLetterCp(decodeUtf8(buffer_, p))) { cpCount = 99; break; }
          ++cpCount;
        }
        if (cpCount >= 1 && cpCount <= 2) deferDot = true;
      }
    }
    if (c == '\n' || ((c == ' ' || c == '\t') && i > 0 && strchr(".!?", buffer_[i - 1]) && !deferDot)) {
      cut = i + 1;
      break;
    }
  }
  if (cut == std::string::npos) return;
  const std::string head = buffer_.substr(0, cut);
  buffer_.erase(0, cut);
  process(head, false);
}

void LangReader::flush() {
  const std::string rest = buffer_;
  buffer_.clear();
  process(rest, true);
  endPhrase('.');
}

std::string LangReader::ipaOf(std::string_view text) {
  std::string out;
  capture_ = &out;
  push(text);
  flush();
  capture_ = nullptr;
  return out;
}

}  // namespace puhuja
