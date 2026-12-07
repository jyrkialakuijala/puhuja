#include "langreader.h"

#include <algorithm>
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

const Language kLanguages[] = {
    {"it", &kItTables, itSpell, "virgola", ',', '.', kItAbbrev, sizeof(kItAbbrev) / sizeof(kItAbbrev[0]),
     kItLetterNames, "e", true, kItRsTriggers, kItUnstressed, true, itSetup},
};
const char* const kPlanned[] = {"fr", "de"};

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
void fixStress(const LangTables& t, const Decoded& d, std::vector<uint8_t>& ph) {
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
    const size_t pick = initial ? vow.front() : final ? vow.back() : vow[vow.size() - 2];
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
  fixStress(t, d, out);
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

std::vector<uint8_t> pronounceCodes(const LangTables& t, std::string_view word, bool rulesOnly) {
  const Decoded& d = decoded(t);
  const std::string key = keyOf(t, word);
  std::vector<uint8_t> cand = ruleTokens(t, d, key);
  if (rulesOnly) return cand;
  auto it = d.exceptions.find(key);
  if (it != d.exceptions.end()) return applyEdit(cand, it->second);
  return cand;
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
  for (uint8_t c : pronounceCodes(*lang.tables, word, rulesOnly)) out.push_back(lang.tables->tokens[c - 0x80]);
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
  if (ap != std::string::npos && ap > 0) {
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
  phrase_.push_back({ipa, source});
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
  if (!intPart.empty()) spellDigits(intPart);
  if (!frac.empty()) {
    words.push_back(lang_.decimalWord);
    if (frac[0] == '0' || frac.size() > 2) {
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
      if (prev != 0x361 && isVowelText(u.c_str())) {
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
  const bool question = mark == '?', comma = mark == ',';
  const float ending = question ? kQuestionHigh : comma ? kContinuation : kFinalLow;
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
}

// Reads text up to its end; final: the last word may end there.
void LangReader::process(std::string_view text, bool final) {
  (void)final;
  size_t i = 0;
  const size_t n = text.size();
  while (i < n) {
    size_t j = i;
    const uint32_t cp = decodeUtf8(text, j);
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
      addNumber(num, source);
      i = k;
      continue;
    }
    i = j;
    switch (cp) {
      case ',': case ';': case ':': case '(': case ')': case 0x2013: case 0x2014: endPhrase(','); break;
      case '.': case '!': case '?': case 0x2026: endPhrase(cp == 0x2026 ? '.' : static_cast<char>(cp)); break;
      case '\n': endPhrase('.'); break;
      case '%': {
        const int source = ++sourceWord_;
        addWord("per", source);
        addWord("cento", source);
        break;
      }
      case 0x20ac: addWord("euro", ++sourceWord_); break;
      case '&': addWord("e", ++sourceWord_); break;
      case '+': addWord("più", ++sourceWord_); break;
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
    if (c == '\n' || ((c == ' ' || c == '\t') && i > 0 && strchr(".!?", buffer_[i - 1]))) {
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
