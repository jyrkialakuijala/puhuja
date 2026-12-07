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
}  // namespace

// ---------------------------------------------------------------------------
// Languages

struct Language {
  const char* code;
  const LangTables* tables;
  // Cardinal number n as words (each pronounced as a word of the language).
  void (*spell)(unsigned long long n, std::vector<std::string>& out);
  const char* decimalWord;  // the decimal separator read out ("virgola")
  char decimalSep, groupSep;  // written: 3,5 and 1.000.000 (Italian, French, German)
  const char* const (*abbrev)[2];  // abbreviation (lower case, without its period) -> words
  size_t abbrevCount;
  const char* const* letterNames;  // a-z, for acronyms without vowels
  // Elided clitics (l'anno, c'è, dov'è): the clitic is said unstressed with its host as one word, as the word it
  // was cut from with this vowel (Italian "e": c' as in "ce", dov' as in "dove") less that vowel.
  const char* elidedVowel;
  bool raddoppiamento;  // Italian: a word-initial consonant after a stressed final vowel or a trigger word is long
  const char* const* rsTriggers;  // the trigger words (besides words ending in a stressed vowel)
  const char* const* unstressed;  // function words said without stress (articles, prepositions, clitics)
  bool longStressed;    // a stressed vowel in an open non-final syllable is long (Italian)
  void (*setup)(Synth& synth);
  // (German) A word the tables do not know is split into known words (compounds, with a linking s), the first
  // part stressed: the known words' keys (front-coded, raw-deflate compressed, as the tables).
  const unsigned char* known = nullptr;
  size_t knownZ = 0, knownSize = 0;
  bool glottalOnset = false;        // a vowel-initial word starts with ʔ (German)
  bool stressMonosyllables = false;  // a stressed one-vowel word gets the stress mark (its accent in the melody)
  bool fracDigits = false;           // the decimals read digit by digit (German drei Komma eins vier)
  bool ordinalDot = false;           // "3. Mai": an ordinal (German)
  const char* percentWords = "per cento";
  const char* andWord = "e";
  const char* plusWord = "più";
  const char* const (*multiAbbrev)[2] = nullptr;  // abbreviations of several letters with periods (z. B.), keys
  size_t multiAbbrevCount = 0;                     // without spaces, lower case
  const char* const* whWords = nullptr;  // a question that starts with one of these falls (a yes / no question rises)
  void (*spellYear)(unsigned long long n, std::vector<std::string>& out) = nullptr;  // 1100-1999 written as 4 digits
  bool risingContinuation = false;       // a comma's phrase ends rising (LANG_CONT_RISE_ST)
  bool germanSounds = false;             // the DE_* sound choices (German)
};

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
}

const Language kLanguages[] = {
    {"it", &kItTables, itSpell, "virgola", ',', '.', kItAbbrev, sizeof(kItAbbrev) / sizeof(kItAbbrev[0]),
     kItLetterNames, "e", true, kItRsTriggers, kItUnstressed, true, itSetup},
    {"de", &kDeTables, deSpell, "komma", ',', '.', kDeAbbrev, sizeof(kDeAbbrev) / sizeof(kDeAbbrev[0]),
     kDeLetterNames, nullptr, false, nullptr, kDeUnstressed, false, deSetup, kDeKnown, sizeof(kDeKnown), kDeKnownSize,
     true, true, true, true, "prozent", "und", "plus", kDeMultiAbbrev,
     sizeof(kDeMultiAbbrev) / sizeof(kDeMultiAbbrev[0]), kDeWh, deYear, true, true},
};
const char* const kPlanned[] = {"fr"};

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
                                        "æ", "ɜ", "ɒ", "ʌ", "ɨ", "ɯ", "ɶ", "ɤ", "ɵ", "ʉ"};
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
    size_t pick = initial ? vow.front() : final ? vow.back() : vow[vow.size() - 2];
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
  } else {
    s += static_cast<char>(0xe0 | (cp >> 12));
    s += static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    s += static_cast<char>(0x80 | (cp & 0x3f));
  }
}
std::string asciiLower(const std::string& s) {
  std::string out = s;
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  return out;
}
uint32_t lowerCp(uint32_t cp) {
  if (cp >= 'A' && cp <= 'Z') return cp + 32;
  if (cp >= 0xc0 && cp <= 0xde && cp != 0xd7) return cp + 32;
  if (cp == 0x152) return 0x153;  // Œ
  return cp;
}
bool isLetterCp(uint32_t cp) {
  return (cp >= 'a' && cp <= 'z') || (cp >= 'A' && cp <= 'Z') || (cp >= 0xc0 && cp <= 0x24f && cp != 0xd7 && cp != 0xf7);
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
  static const char* const kGlides[] = {"j", "w", "ɥ"};
  static const char* const kLiquids[] = {"l", "r", "ʁ", "ʎ", "ɾ", "ʀ"};
  static const char* const kNasals[] = {"m", "n", "ɲ", "ŋ", "ɱ"};
  for (const char* g : kGlides) if (tok == g) return 4;
  for (const char* g : kLiquids) if (tok == g) return 3;
  for (const char* g : kNasals) if (tok == g) return 2;
  return 1;
}

}  // namespace

const Language* findLanguage(std::string_view code) {
  for (const Language& l : kLanguages)
    if (code == l.code) return &l;
  return nullptr;
}

bool languagePlanned(std::string_view code) {
  for (const char* c : kPlanned)
    if (code == c) return true;
  return false;
}

std::vector<std::string> langPronounce(const Language& lang, std::string_view word, bool rulesOnly) {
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
  std::vector<std::string> toks = langPronounce(lang_, word);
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
  // Nasal place assimilation inside the word: n before k g is ŋ.
  for (size_t i = 0; i + 1 < toks.size(); ++i)
    if (toks[i] == "n" && (toks[i + 1] == "k" || toks[i + 1] == "ɡ")) toks[i] = "ŋ";
  int onset = sv;
  if (sv > 0) {
    int j = sv - 1;
    int prevSon = 5;
    while (j >= 0 && !vowel[j]) {
      const int son = sonority(toks[j]);
      const bool geminate = j + 1 < sv && toks[j] == toks[j + 1];
      const bool sCluster = toks[j] == "s" && j + 1 < sv && son <= sonority(toks[j + 1]);
      if (geminate || (son >= prevSon && !sCluster)) break;
      prevSon = son;
      onset = j--;
      if (sv - onset >= 3) break;
    }
  }
  const bool lengthen = stressed && lang_.longStressed && sv >= 0 && sv + 1 < static_cast<int>(toks.size()) && sv != lastV &&
                        toks[sv].find("ː") == std::string::npos &&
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

void LangReader::addWord(const std::string& raw, int source) {
  if (raw.empty()) return;
  // Elision (l'anno, dell'acqua, c'è): the clitic is said with its host.
  size_t ap = std::string::npos;
  for (size_t i = 0; i + 1 < raw.size(); ++i)
    if (raw[i] == '\'') { ap = i; break; }
  std::string ipa;
  bool stressFinal = false;
  std::string first = raw;
  const std::string lw0 = asciiLower(raw);
  if (sentenceStart_) {  // a question starting with a question word falls (whWords)
    sentenceStart_ = false;
    whSentence_ = false;
    for (const char* const* w = lang_.whWords; w && *w; ++w)
      if (lw0 == *w) whSentence_ = true;
  }
  if (raw.find('+') != std::string::npos) {
    // A number word in pieces (drei+hundert+vier+und+zwanzig): one word, stressed on its first piece.
    size_t from = 0;
    for (bool firstPiece = true; from <= raw.size(); firstPiece = false) {
      size_t to = raw.find('+', from);
      if (to == std::string::npos) to = raw.size();
      ipa += wordIpa(raw.substr(from, to - from), firstPiece);
      from = to + 1;
    }
  } else if (ap != std::string::npos && !lang_.elidedVowel) {
    ipa = wordIpa(raw.substr(0, ap) + raw.substr(ap + 1), true, &stressFinal);  // German geht's: one word
  } else if (ap != std::string::npos && ap > 0) {
    std::string clitic = raw.substr(0, ap), host = raw.substr(ap + 1);
    std::string c = wordIpa(clitic + (lang_.elidedVowel ? lang_.elidedVowel : ""), false);
    if (lang_.elidedVowel) {  // less the vowel: the last character(s) of its IPA, a vowel and any length mark
      std::string v = lang_.elidedVowel;
      if (c.size() >= v.size() && c.compare(c.size() - v.size(), v.size(), v) == 0) c.erase(c.size() - v.size());
    }
    ipa = c + wordIpa(host, true, &stressFinal);
  } else {
    bool stress = true;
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
    size_t j = i;
    const uint32_t c0 = decodeUtf8(ipa, j);
    std::string first0;
    appendUtf8(first0, c0);
    const bool cons = !isVowelText(first0.c_str()) && c0 != 's' && c0 != 'j' && c0 != 'w' && c0 != 0x2c8;
    // (a plosive of an affricate doubles its closure: "t" + "t͡ʃ")
    if (cons) ipa.insert(0, first0);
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
    if (kTs > 0) replaceAll("t͡s", "ts");
    if (kV > 0) replaceAll("v", "ʋ");
  }
  // A vowel-initial word starts with the folds pressed shut (German Neueinsatz): ʔ (LANG_GLOTTAL 0: none).
  static const float kGlottal = param("LANG_GLOTTAL", 1.0f);
  if (lang_.glottalOnset && kGlottal > 0 && !ipa.empty()) {
    size_t j = ipa.compare(0, strlen("ˈ"), "ˈ") == 0 ? strlen("ˈ") : 0;
    std::string c0;
    appendUtf8(c0, decodeUtf8(ipa, j));
    if (isVowelText(c0.c_str())) ipa.insert(0, "ʔ");
  }
  phrase_.push_back({ipa, source});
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
      // a group separator only when exactly three digits follow; else it is a decimal point
      size_t k = i + 1, n = 0;
      while (k < text.size() && text[k] >= '0' && text[k] <= '9') ++k, ++n;
      if (n != 3) inFrac = true;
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
  for (const std::string& w : words) {
    size_t sp;
    std::string rest = w;
    while ((sp = rest.find(' ')) != std::string::npos) {
      addWord(rest.substr(0, sp), source);
      rest = rest.substr(sp + 1);
    }
    addWord(rest, source);
  }
}

// The phrase's melody (semitones from the base pitch), one value per vowel: a declining baseline, a rise on the
// stressed vowel of each stressed word, and at the last stressed vowel (the nucleus) the phrase's ending: a fall
// to low for a statement, a rise for a question, a small fall to above the baseline before a comma. The vowels after
// the nucleus stay at the ending's level.
void LangReader::endPhrase(char mark) {
  if (phrase_.empty()) return;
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
  struct V { size_t item, byte; bool stressed; };
  std::vector<V> vowels;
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
        vowels.push_back({i, at, mark2});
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
  size_t vi = 0;
  bool firstAccent = true;
  for (size_t i = 0; i < phrase_.size(); ++i) {
    const std::string& t = phrase_[i].ipa;
    synth_->setWord(phrase_[i].source);
    if (i) synth_->pushText("-");
    for (size_t k = 0; k < t.size();) {
      const size_t at = k;
      const uint32_t cp = decodeUtf8(t, k);
      (void)cp;
      if (kMelody > 0 && vi < vowels.size() && vowels[vi].item == i && vowels[vi].byte == at) {
        const float x = n > 1 ? static_cast<float>(vi) / (n - 1) : 0.0f;
        const float base = declTotal * x;
        const int v = static_cast<int>(vi);
        if (v == nucleus) {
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
  phrase_.clear();
  doubleNext_ = false;
  if (!comma) sentenceStart_ = true;
}

// Reads text up to its end; final: the last word may end there.
void LangReader::process(std::string_view text, bool final) {
  (void)final;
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
      while (k < n) {
        size_t m = k;
        const uint32_t c = decodeUtf8(text, m);
        if (isLetterCp(c)) {
          ++letters;
          if ((c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde)) ++caps;
          word.append(text.substr(k, m - k));
          k = m;
        } else if (c == '\'' || c == 0x2019) {
          word += '\'';
          k = m;
          size_t q = m;
          if (q >= n || !isLetterCp(decodeUtf8(text, q))) break;  // a final apostrophe (po')
        } else {
          break;
        }
      }
      const int source = ++sourceWord_;
      // An abbreviation with its period (sig. dott. ecc.) or a unit (km).
      const std::string lw = asciiLower(word);
      bool done = false;
      const bool period = k < n && text[k] == '.';
      for (size_t a = 0; a < lang_.abbrevCount && !done; ++a) {
        if (lw != lang_.abbrev[a][0]) continue;
        const bool unit = lw == "km" || lw == "kg" || lw == "cm" || lw == "mm" || lw == "min" || lw == "h";
        if (!period && !unit) continue;
        if (period && lw.size() == 1 && word[0] >= 'a' && word[0] <= 'z' && lw != "n") continue;
        std::string rest = lang_.abbrev[a][1];
        size_t sp;
        while ((sp = rest.find(' ')) != std::string::npos) {
          addWord(rest.substr(0, sp), source);
          rest = rest.substr(sp + 1);
        }
        addWord(rest, source);
        if (period) {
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
      const int source = ++sourceWord_;
      const std::string num(text.substr(i, k - i));
      // Ordinals (1º 2ª): Italian primo, seconda ...
      size_t m = k;
      const uint32_t after = k < n ? decodeUtf8(text, m) : 0;
      if ((after == 0xba || after == 0xaa) && !strcmp(lang_.code, "it") && num.size() <= 3) {
        static const char* const kOrd[] = {"", "prim", "second", "terz", "quart", "quint", "sest", "settim", "ottav",
                                           "non", "decim"};
        const unsigned v = static_cast<unsigned>(std::stoul(num));
        std::string w;
        if (v >= 1 && v <= 10) {
          w = kOrd[v];
        } else {
          std::vector<std::string> ws;
          lang_.spell(v, ws);
          w = ws.back();
          if (!w.empty() && w.back() != 'e' && w.compare(w.size() - 3, 3, "tré") != 0) w.pop_back();
          if (w.size() >= 3 && w.compare(w.size() - 3, 3, "tré") == 0) w = w.substr(0, w.size() - 3) + "tre";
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
          else if (piece.size() >= 3 && (piece.compare(piece.size() - 3, 3, "zig") == 0 ||
                                         piece.compare(piece.size() - 3, 3, "ßig") == 0 ||
                                         piece == "hundert" || piece == "tausend"))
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
    switch (cp) {
      case ',': case ';': case ':': case '(': case ')': case 0x2013: case 0x2014: endPhrase(','); break;
      case '.': case '!': case '?': case 0x2026: endPhrase(cp == 0x2026 ? '.' : static_cast<char>(cp)); break;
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
  // Read up to the last whitespace after a sentence mark or a line end (whole sentences, as the English reader:
  // the synth plans a sentence's phrases together, so a text fed in pieces renders the same); the rest may grow.
  size_t cut = std::string::npos;
  for (size_t i = buffer_.size(); i-- > 0;) {
    const char c = buffer_[i];
    // (German: not after "3." or "z." either, an ordinal or an abbreviation's letter: the word after decides.)
    const bool ordinalOrLetter = lang_.ordinalDot && i >= 2 && buffer_[i - 1] == '.' &&
                                 ((buffer_[i - 2] >= '0' && buffer_[i - 2] <= '9') ||
                                  (isalpha(static_cast<unsigned char>(buffer_[i - 2])) &&
                                   (i < 3 || buffer_[i - 3] == ' ' || buffer_[i - 3] == '.')));
    if (c == '\n' || ((c == ' ' || c == '\t') && i > 0 && strchr(".!?", buffer_[i - 1]) && !ordinalOrLetter)) {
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
