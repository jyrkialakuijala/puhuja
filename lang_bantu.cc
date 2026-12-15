// Swahili, Zulu, Xhosa and Sotho for the text reader (langreader.h): pronunciation by the languages' spelling rules
// (no lexicon), ported from pajupilli's singer (src/lyrics_bantu.cc, 2026-12-08) without its singing parts.
//   Swahili (sw): five vowels (e o open: ɛ ɔ), ch ʧ, j ʤ, sh ʃ, ny ɲ, ng' ŋ, ng ŋɡ, th θ, dh ð, gh ɣ, kh x, r a tap;
//     a word-initial m before a consonant (mtoto, mzee; um- in umntwana) a syllable of its own (m̩).
//   Zulu (zu), Xhosa (xh): the clicks c q x (dental ǀ, alveolar ǃ, lateral ǁ with its side release ɬ̆), voiced
//     after g (gc: ǀ̬), aspirated with h (ch: ǀʰ), after a nasal (nc ngc); hl ɬ, dl ɮ, ph th kh aspirated, b the
//     implosive ɓ (ZU_IMPLOSIVE 1; bh a plain b), ty dy the palatal stops c ɟ (Xhosa), tsh ʧ (Xhosa ʧʰ), r a tap, gr ɣ,
//     kr rh x; e o open, raised to e o before a close vowel in the next syllable; the stressed (last but one)
//     syllable's vowel long (ZU_PENULT_LONG).
//   Sotho (st; South Africa's and Lesotho's spellings): tl tlh tš ts tsh tj tjh ch, kg kx, hl ɬ, g x, j ʒ, q ǃ, r the
//     trill, li lu as di du (Lesotho); e o at three heights: ɛ ɔ, raised before a close vowel, e̝ o̝ in the class
//     prefixes and a list of common words.
//   Prenasalized stops are a nasal at the stop's place and the stop (mb nd ŋɡ ɲʤ); stress on the last syllable
//   but one. The clicks are stand-ins (a short loud stop at the click's place; puhuja.cc's rows), as the singer's.
#include <cstring>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "language.h"
#include "params.h"

namespace puhuja {
namespace {

enum class Kind { kSwahili, kZulu, kXhosa, kSotho };

Kind kindOf(const char* code) {
  return !std::strcmp(code, "zu") ? Kind::kZulu : !std::strcmp(code, "xh") ? Kind::kXhosa
         : !std::strcmp(code, "st") ? Kind::kSotho : Kind::kSwahili;
}

struct Rule { const char* letters; const char* sounds; };

// Zulu and Xhosa (the longest match wins). "B" stands for b (ɓ, or b with ZU_IMPLOSIVE 0).
const Rule kNguni[] = {
    {"ntsh", "n ʧ"}, {"ngc", "n ǀ̬"}, {"ngq", "n ǃ̬"}, {"ngx", "n ǁ̬ɮ̆"}, {"nkc", "n ǀ"}, {"nkq", "n ǃ"},
    {"nkx", "n ǁɬ̆"}, {"ndl", "n ɮ"}, {"nhl", "n t ɬ"}, {"nty", "ɲ c"}, {"ndy", "ɲ ɟ"}, {"tyh", "cʰ"}, {"tsh", "ʧ"},
    {"nc", "n ǀ"}, {"nq", "n ǃ"}, {"nx", "n ǁɬ̆"}, {"gc", "ǀ̬"}, {"gq", "ǃ̬"}, {"gx", "ǁ̬ɮ̆"}, {"ch", "ǀʰ"},
    {"qh", "ǃʰ"}, {"xh", "ǁɬ̆ʰ"}, {"hl", "ɬ"}, {"dl", "ɮ"}, {"tl", "t ɬ"}, {"kl", "k ɬ"}, {"ng", "ŋ ɡ"},
    {"nk", "ŋ k"}, {"ny", "ɲ"}, {"nj", "ɲ ʤ"}, {"ph", "pʰ"}, {"th", "tʰ"}, {"kh", "kʰ"}, {"bh", "b"}, {"hh", "h"},
    {"sh", "ʃ"}, {"ts", "ʦ"}, {"dz", "ʣ"}, {"ty", "c"}, {"dy", "ɟ"}, {"kr", "k x"}, {"rh", "x"}, {"gr", "ɣ"},
    {"c", "ǀ"}, {"q", "ǃ"}, {"x", "ǁɬ̆"}, {"j", "ʤ"}, {"y", "j"}, {"r", "ɾ"}, {"p", "p"}, {"t", "t"}, {"k", "k"},
    {"b", "B"}, {"d", "d"}, {"g", "ɡ"}, {"f", "f"}, {"v", "v"}, {"s", "s"}, {"z", "z"}, {"h", "h"}, {"m", "m"},
    {"n", "n"}, {"l", "l"}, {"w", "w"}};

// Sotho ("S" is the letter š).
const Rule kSotho[] = {
    {"tlh", "t ɬʰ"}, {"tsh", "ʦʰ"}, {"tSh", "ʦʰ"}, {"tjh", "ʧʰ"}, {"tl", "t ɬ"}, {"hl", "ɬ"}, {"ts", "ʦ"},
    {"tS", "ʦʰ"}, {"tj", "ʧ"}, {"ch", "ʧʰ"}, {"kg", "k x"}, {"kh", "kʰ"}, {"ph", "pʰ"}, {"th", "tʰ"}, {"sh", "ʃ"},
    {"S", "ʃ"}, {"ny", "ɲ"}, {"nq", "ŋ ǃ"}, {"ng", "ŋ"}, {"qh", "ǃʰ"}, {"q", "ǃ"}, {"pj", "p ʃ"}, {"bj", "b ʒ"},
    {"fj", "f ʃ"}, {"nj", "n ʤ"}, {"j", "ʒ"}, {"g", "x"}, {"r", "r"}, {"y", "j"}, {"p", "p"}, {"t", "t"},
    {"k", "k"}, {"b", "b"}, {"d", "d"}, {"f", "f"}, {"v", "v"}, {"s", "s"}, {"z", "z"}, {"h", "h"}, {"m", "m"},
    {"n", "n"}, {"l", "l"}, {"w", "w"}};

// Swahili.
const Rule kSwahili[] = {
    {"ng'", "ŋ"}, {"ng", "ŋ ɡ"}, {"ny", "ɲ"}, {"nj", "ɲ ʤ"}, {"ch", "ʧ"}, {"sh", "ʃ"}, {"th", "θ"}, {"dh", "ð"},
    {"gh", "ɣ"}, {"kh", "x"}, {"nk", "ŋ k"}, {"j", "ʤ"}, {"y", "j"}, {"r", "ɾ"}, {"p", "p"}, {"t", "t"},
    {"k", "k"}, {"b", "b"}, {"d", "d"}, {"g", "ɡ"}, {"f", "f"}, {"v", "v"}, {"s", "s"}, {"z", "z"}, {"h", "h"},
    {"m", "m"}, {"n", "n"}, {"l", "l"}, {"w", "w"}};

bool isVowelLetter(char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u'; }

// Sotho's e and o of common words, in order (the letters do not tell the three heights apart).
const std::map<std::string, std::vector<const char*>>& sothoWords() {
  static const char* const E = "ɛ", *const O = "ɔ", *const EN = "e̝", *const ON = "o̝";
  static const std::map<std::string, std::vector<const char*>> k = {
      {"morena", {ON, E}}, {"boloka", {ON, O}}, {"sechaba", {EN}}, {"setjhaba", {EN}}, {"heso", {E, ON}},
      {"modimo", {ON, ON}}, {"lefatshe", {EN, EN}}, {"batho", {ON}}, {"khotso", {O, O}}, {"lerato", {EN, O}},
      {"thapelo", {E, O}}, {"rona", {O}}, {"moya", {O}}, {"leboha", {EN, O}}, {"lumela", {E}}, {"dumela", {E}},
      {"ntate", {EN}}, {"mme", {E}}, {"tsohle", {O, E}}, {"bohle", {O, E}}, {"jeso", {EN, ON}}, {"jesu", {EN}},
      {"ho", {ON}}, {"ke", {EN}}, {"le", {EN}}, {"re", {EN}}, {"se", {EN}}, {"o", {ON}}, {"e", {EN}}, {"ea", {EN}},
      {"oa", {ON}}, {"hae", {E}}, {"boloke", {ON, O, E}}, {"felise", {E, EN}}, {"lintoa", {ON}},
      {"matshwenyeho", {E, E, O}}, {"matsoenyeho", {ON, E, E, O}}, {"oho", {O, O}}, {"bolokoe", {ON, O, ON, E}}};
  return k;
}

struct Seg {
  std::string ipa;
  bool vowel = false, syllable = false;  // syllable: a vowel or a syllabic m
  char letter = 0;                       // a vowel's letter
};

// The word's letters: a-z, š as "S", the apostrophe of Swahili's ng' (accented vowels as the bare ones).
std::string lettersOf(std::string_view word, Kind kind) {
  std::string w;
  for (char32_t c : lowerLetters(word)) {
    if (c >= 'a' && c <= 'z') w.push_back(static_cast<char>(c));
    else if (c == 0x161) w.push_back('S');
    else if (c >= 0xe0 && c <= 0xe5) w.push_back('a');
    else if (c >= 0xe8 && c <= 0xeb) w.push_back('e');
    else if (c >= 0xec && c <= 0xef) w.push_back('i');
    else if (c >= 0xf2 && c <= 0xf6) w.push_back('o');
    else if (c >= 0xf9 && c <= 0xfc) w.push_back('u');
    else if ((c == '\'' || c == 0x2019) && kind == Kind::kSwahili && w.size() >= 2 && !w.compare(w.size() - 2, 2, "ng"))
      w.push_back('\'');
  }
  return w;
}

std::vector<Seg> readWord(const std::string& w, Kind kind) {
  static const bool kImplosive = param("ZU_IMPLOSIVE", 1.0f) > 0;
  static const bool kSwMid = param("SW_MID", 0.0f) > 0;
  const bool sotho = kind == Kind::kSotho, swahili = kind == Kind::kSwahili, xhosa = kind == Kind::kXhosa;
  const Rule* rules = sotho ? kSotho : swahili ? kSwahili : kNguni;
  const size_t nRules = sotho ? std::size(kSotho) : swahili ? std::size(kSwahili) : std::size(kNguni);
  std::vector<Seg> out;
  for (size_t i = 0; i < w.size();) {
    const char c = w[i];
    if (isVowelLetter(c)) {
      Seg s;
      s.vowel = s.syllable = true, s.letter = c;
      // (Swahili SW_MID 1: e o the close-mid vowels, else the open ɛ ɔ)
      const bool mid = swahili && kSwMid;
      s.ipa = c == 'e' ? (mid ? "e" : "ɛ") : c == 'o' ? (mid ? "o" : "ɔ") : std::string(1, c);
      out.push_back(s);
      ++i;
      continue;
    }
    if (sotho && c == 'l' && i + 1 < w.size() && (w[i + 1] == 'i' || w[i + 1] == 'u')) {  // (Lesotho's li, lu)
      Seg s;
      s.ipa = "d";
      out.push_back(s);
      ++i;
      continue;
    }
    // A syllabic m: at the word's start, or after its first vowel (umntwana), before a consonant other than b p f
    // v w.
    if (c == 'm' && (i == 0 || (i == 1 && isVowelLetter(w[0]))) && i + 1 < w.size() && !isVowelLetter(w[i + 1]) &&
        !std::strchr("bpfvw'", w[i + 1])) {
      Seg s;
      s.ipa = "m̩", s.syllable = true;
      out.push_back(s);
      ++i;
      continue;
    }
    const Rule* hit = nullptr;
    size_t len = 0;
    for (size_t r = 0; r < nRules; ++r) {
      const size_t l = std::strlen(rules[r].letters);
      if (l > len && w.compare(i, l, rules[r].letters) == 0) hit = &rules[r], len = l;
    }
    if (!hit) { ++i; continue; }  // (an apostrophe, a letter the language does not have)
    std::istringstream in(hit->sounds);
    std::string name;
    while (in >> name) {
      Seg s;
      s.ipa = name == "B" ? (kImplosive ? "ɓ" : "b") : name;
      out.push_back(s);
    }
    if (xhosa && !std::strcmp(hit->letters, "tsh")) out.back().ipa += "ʰ";  // (Xhosa's tsh has a breath)
    i += len;
  }
  if (swahili) return out;
  // The vowels' heights: e o raised before a close vowel in the next syllable.
  std::vector<size_t> v;
  for (size_t k = 0; k < out.size(); ++k)
    if (out[k].vowel) v.push_back(k);
  for (size_t q = 0; q < v.size(); ++q) {
    Seg& s = out[v[q]];
    if (s.letter != 'e' && s.letter != 'o') continue;
    const char next = q + 1 < v.size() ? out[v[q + 1]].letter : 0;
    if (next == 'i' || next == 'u') s.ipa = s.letter == 'e' ? "e" : "o";
  }
  if (sotho) {
    auto it = sothoWords().find(w);
    if (it != sothoWords().end()) {
      size_t q = 0;
      for (size_t k : v)
        if ((out[k].letter == 'e' || out[k].letter == 'o') && q < it->second.size()) out[k].ipa = it->second[q++];
    } else if (v.size() >= 2) {  // (the class prefixes: mo- bo- lo- ho-, se- le- ke- re- me-)
      Seg& s = out[v[0]];
      const bool oneCons = v[0] == 1 && !out[0].vowel && w.size() >= 2 && std::strchr("aeiou", w[1]) != nullptr;
      if (oneCons && s.letter == 'o' && std::strchr("mblh", w[0])) s.ipa = "o̝";
      if (oneCons && s.letter == 'e' && std::strchr("slkrm", w[0])) s.ipa = "e̝";
    }
    // (two vowels: oa oe ea eo, ua ia, the first the glide w or j before the second: joang ʒwaŋ)
    for (size_t k = 0; k + 1 < out.size(); ++k)
      if (out[k].vowel && out[k + 1].vowel && out[k].letter != out[k + 1].letter && out[k].letter != 'a') {
        const char c = out[k].letter;
        out[k].ipa = c == 'o' || c == 'u' ? "w" : "j";
        out[k].vowel = out[k].syllable = false;
      }
  }
  return out;
}

std::vector<std::string> bantu(std::string_view word, Kind kind) {
  static const bool kLong = param("ZU_PENULT_LONG", 1.0f) > 0;
  std::vector<Seg> segs = readWord(lettersOf(word, kind), kind);
  std::vector<size_t> syl;
  for (size_t k = 0; k < segs.size(); ++k)
    if (segs[k].syllable) syl.push_back(k);
  // The stress: on the last syllable but one (a word of one syllable: on it; the reader leaves a function word's out).
  if (!syl.empty()) {
    const size_t s = syl[syl.size() >= 2 ? syl.size() - 2 : 0];
    if (segs[s].vowel && syl.size() >= 2 && kLong && (kind == Kind::kZulu || kind == Kind::kXhosa)) segs[s].ipa += "ː";
    segs[s].ipa = "ˈ" + segs[s].ipa;
  }
  std::vector<std::string> out;
  for (const Seg& s : segs) out.push_back(s.ipa);
  return out;
}

std::vector<std::string> swRules(std::string_view word, std::string_view) { return bantu(word, Kind::kSwahili); }
std::vector<std::string> zuRules(std::string_view word, std::string_view) { return bantu(word, Kind::kZulu); }
std::vector<std::string> xhRules(std::string_view word, std::string_view) { return bantu(word, Kind::kXhosa); }
std::vector<std::string> stRules(std::string_view word, std::string_view) { return bantu(word, Kind::kSotho); }

// ---------------------------------------------------------------------------------------------------------------
// Numbers (the counting forms; Zulu's, Xhosa's and Sotho's agreement with the counted noun left out).

struct Numerals {
  const char* zero;
  const char* units[10];      // 1-9 (units[0] unused)
  const char* withAnd[10];    // 1-9 after a ten, a hundred ... ("na moja"; Zulu "nanye")
  const char* ten;            // 10
  const char* tens[10];       // 20-90 (as words, maybe several)
  const char* hundred;        // 100
  const char* hundreds;       // the plural before a count (Zulu "amakhulu"; Swahili "mia")
  const char* thousand;
  const char* thousands;
  const char* million;
  const char* millions;
  bool countBefore;           // Swahili: mia mbili; the others: amakhulu amabili (both: the word, then the count)
};

const Numerals kSw = {"sifuri",
                      {"", "moja", "mbili", "tatu", "nne", "tano", "sita", "saba", "nane", "tisa"},
                      {"", "na moja", "na mbili", "na tatu", "na nne", "na tano", "na sita", "na saba", "na nane", "na tisa"},
                      "kumi",
                      {"", "", "ishirini", "thelathini", "arobaini", "hamsini", "sitini", "sabini", "themanini", "tisini"},
                      "mia moja", "mia", "elfu moja", "elfu", "milioni moja", "milioni", true};
const Numerals kZu = {"iqanda",
                      {"", "kunye", "kubili", "kuthathu", "kune", "kuhlanu", "isithupha", "isikhombisa",
                       "isishiyagalombili", "isishiyagalolunye"},
                      {"", "nanye", "nambili", "nantathu", "nane", "nanhlanu", "nesithupha", "nesikhombisa",
                       "nesishiyagalombili", "nesishiyagalolunye"},
                      "ishumi",
                      {"", "", "amashumi amabili", "amashumi amathathu", "amashumi amane", "amashumi amahlanu",
                       "amashumi ayisithupha", "amashumi ayisikhombisa", "amashumi ayisishiyagalombili",
                       "amashumi ayisishiyagalolunye"},
                      "ikhulu", "amakhulu", "inkulungwane", "izinkulungwane", "isigidi", "izigidi", false};
const Numerals kXh = {"iqanda",
                      {"", "inye", "zimbini", "zintathu", "zine", "zintlanu", "zintandathu", "sixhenxe", "sibhozo", "lithoba"},
                      {"", "ananye", "anesibini", "anesithathu", "anesine", "anesihlanu", "anesithandathu",
                       "anesixhenxe", "anesibhozo", "anethoba"},
                      "ishumi",
                      {"", "", "amashumi amabini", "amashumi amathathu", "amashumi amane", "amashumi amahlanu",
                       "amashumi amathandathu", "amashumi asixhenxe", "amashumi asibhozo", "amashumi alithoba"},
                      "ikhulu", "amakhulu", "iwaka", "amawaka", "isigidi", "izigidi", false};
const Numerals kSt = {"lefela",
                      {"", "nngwe", "pedi", "tharo", "nne", "hlano", "tshelela", "supa", "robedi", "robong"},
                      {"", "le nngwe", "le pedi", "le tharo", "le nne", "le hlano", "le tshelela", "le supa",
                       "le robedi", "le robong"},
                      "leshome",
                      {"", "", "mashome a mabedi", "mashome a mararo", "mashome a mane", "mashome a mahlano",
                       "mashome a tsheletseng", "mashome a supileng", "mashome a robedi", "mashome a robong"},
                      "lekgolo", "makgolo", "sekete", "dikete", "milione", "dimilione", false};

void addWords(const std::string& s, std::vector<std::string>& out) {
  std::istringstream in(s);
  std::string w;
  while (in >> w) out.push_back(w);
}

void below1000(const Numerals& N, unsigned n, std::vector<std::string>& out, bool joined) {
  // joined: something came before (a thousand, a hundred): the next part with "and" (Swahili na, Zulu na-, Sotho le)
  const unsigned h = n / 100, r = n % 100;
  if (h) {
    if (joined && N.countBefore) out.push_back("na");  // (Swahili: elfu moja na mia tano)
    if (h == 1) addWords(N.hundred, out);
    else { addWords(N.hundreds, out); addWords(N.units[h], out); }
    joined = true;
  }
  if (!r) return;
  const unsigned t = r / 10, u = r % 10;
  if (t == 0) {
    if (joined) addWords(N.withAnd[u], out);
    else addWords(N.units[u], out);
    return;
  }
  if (joined && N.countBefore) out.push_back("na");
  addWords(t == 1 ? N.ten : N.tens[t], out);
  if (u) addWords(N.withAnd[u], out);
}

void spellWith(const Numerals& N, unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { addWords(N.zero, out); return; }
  bool joined = false;
  if (n >= 1000000) {
    const unsigned long long m = n / 1000000;
    if (m == 1) addWords(N.million, out);
    else { addWords(N.millions, out); spellWith(N, m, out); }
    n %= 1000000;
    joined = true;
  }
  if (n >= 1000) {
    const unsigned k = static_cast<unsigned>(n / 1000);
    if (k == 1) addWords(N.thousand, out);
    else { addWords(N.thousands, out); below1000(N, k, out, false); }
    n %= 1000;
    joined = true;
  }
  if (n) below1000(N, static_cast<unsigned>(n), out, joined);
}

void swSpell(unsigned long long n, std::vector<std::string>& out) { spellWith(kSw, n, out); }
void zuSpell(unsigned long long n, std::vector<std::string>& out) { spellWith(kZu, n, out); }
void xhSpell(unsigned long long n, std::vector<std::string>& out) { spellWith(kXh, n, out); }
void stSpell(unsigned long long n, std::vector<std::string>& out) { spellWith(kSt, n, out); }

// ---------------------------------------------------------------------------------------------------------------
// Abbreviations, letters, function words, question words, settings.

const char* const kSwAbbrev[][2] = {
    {"bw", "bwana"}, {"bi", "bibi"}, {"dkt", "daktari"}, {"mh", "mheshimiwa"}, {"nk", "na kadhalika"},
    {"km", "kilomita"}, {"kg", "kilo"}, {"cm", "sentimita"}, {"min", "dakika"}, {"h", "saa"}};
const char* const kZuAbbrev[][2] = {{"km", "amakhilomitha"}, {"kg", "amakhilogremu"}, {"min", "imizuzu"}, {"h", "amahora"}};
const char* const kStAbbrev[][2] = {{"km", "dikhilomitara"}, {"kg", "dikhilokrama"}, {"min", "metsotso"}, {"h", "dihora"}};
const char* const kLetterNames[26] = {"a", "be", "che", "de", "e", "efu", "ge", "he", "i", "je", "ke", "le", "me",
                                      "ne", "o", "pe", "kyu", "re", "se", "te", "u", "ve", "we", "eksi", "ye", "ze"};
const char* const kSwUnstressed[] = {"na", "ya", "wa", "kwa", "ni", "la", "za", "cha", "vya", "si", "tu", "ku", "pa",
                                     "ka", nullptr};
const char* const kNguniUnstressed[] = {"na", "no", "ne", "ku", "nga", "ngo", "ka", "ke", "ba", "be", "si", "ni", "u",
                                        "e", "o", "ye", "ya", "wa", "la", "za", "lo", nullptr};
const char* const kStUnstressed[] = {"ke", "le", "ho", "ka", "sa", "se", "re", "ha", "ba", "o", "e", "a", "ea",
                                     "oa", "la", "tsa", "u", "me", nullptr};
const char* const kSwWh[] = {"nani", "nini", "wapi", "lini", "vipi", "kwa", "je", "mbona", nullptr};

void bantuSetup(Synth& s) {
  s.setSpellingRules(false);  // the rules' phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);
  s.setAspiration(param("BANTU_ASPIRATE", 0.0f) > 0);  // p t k unaspirated; the written h adds the breath (ʰ)
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);
  s.setFricationGain(kFric);
  Synth::IpaReadings r;
  r.bantuAspiration = true;  // ʰ: LINE_BANTU_ASP_MS
  s.setIpaReadings(r);
}

}  // namespace

Language bantuLanguage(const char* code) {
  const Kind kind = kindOf(code);
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = kind == Kind::kZulu ? zuRules : kind == Kind::kXhosa ? xhRules : kind == Kind::kSotho ? stRules : swRules;
  l.sOnset = false;
  l.spell = kind == Kind::kZulu ? zuSpell : kind == Kind::kXhosa ? xhSpell : kind == Kind::kSotho ? stSpell : swSpell;
  l.decimalWord = kind == Kind::kSwahili ? "nukta" : kind == Kind::kSotho ? "ntlha" : "iphoyinti";
  l.decimalSep = kind == Kind::kSwahili ? '.' : ',';
  l.groupSep = kind == Kind::kSwahili ? ',' : ' ';
  l.groupSpace = kind != Kind::kSwahili;
  if (kind == Kind::kSwahili) {
    l.abbrev = kSwAbbrev;
    l.abbrevCount = std::size(kSwAbbrev);
  } else if (kind == Kind::kSotho) {
    l.abbrev = kStAbbrev;
    l.abbrevCount = std::size(kStAbbrev);
  } else {
    l.abbrev = kZuAbbrev;
    l.abbrevCount = std::size(kZuAbbrev);
  }
  l.letterNames = kLetterNames;
  l.unstressed = kind == Kind::kSwahili ? kSwUnstressed : kind == Kind::kSotho ? kStUnstressed : kNguniUnstressed;
  l.whFall = kind == Kind::kSwahili ? kSwWh : nullptr;
  l.setup = bantuSetup;
  l.percentWords = kind == Kind::kSwahili ? "asilimia" : kind == Kind::kSotho ? "phesente" : "iphesenti";
  l.andWord = kind == Kind::kSwahili ? "na" : kind == Kind::kSotho ? "le" : "na";
  l.plusWord = kind == Kind::kSwahili ? "jumlisha" : kind == Kind::kSotho ? "le" : "kuhlanganisa";
  return l;
}

}  // namespace puhuja
