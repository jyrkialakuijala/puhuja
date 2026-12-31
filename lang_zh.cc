// Mandarin for the text reader (langreader.h): Chinese characters (zh_table.inc: the commonest reading of 8836
// characters from the Unicode Han Database; a character not in it is not said) and Hanyu Pinyin with tone marks
// ("mǎ"), tone numbers ("ma3") or none, read syllable by syllable into IPA with the syllable's tone as tone
// letters; ported from pajupilli's singer (src/lyrics_zh.cc, 2026-12-08) without its singing parts (notes, the
// score's hints, the language's guessing, the head-belly-tail timing on a note).
//   Initials: p t k c ch q the voice's aspirated ones (setAspiration: a breath's noise after the burst), b d g z
//     zh j its lenis b d ɡ ʣ ɖ͡ʐ ʥ (an approximation: Mandarin's are voiceless and unaspirated; the singer's
//     PJ_LYRICS_ZH_STOPS 1); zh ch sh r the retroflex row (ɖ͡ʐ ʈ͡ʂ ʂ ɻ); j q x the alveolo-palatal row (ʥ ʨ ɕ);
//     h the velar fricative x; m f n l s as they are.
//   Finals: a o (ɔ; wɔ after b p m f) e (ɤ), ai ei ao ou as diphthongs (the tail ɪ̯ ʊ̯), an en ang eng ong, er (ɐɻ)
//     and the r of erhua ("huar": the tail i and the n give way to ɻ), the medials i u ü as the glides j w ɥ, ü
//     after j q x y, the apical vowels of zi ci si (ɿ) and of zhi chi shi ri (ʅ), ian and üan with ɛ, iu ui un
//     as iou uei uen.
//   Tones (langreader.h "Tones"): 1 ˥, 2 ˧˥, 3 ˨˩˦, 4 ˥˩ after the syllable; 5 (the neutral tone, a syllable
//     without a mark or number among toned ones) none. zhSandhi, over a phrase: 3 + 3 -> 2 + 3 (a run of them:
//     all but the last), a 3 not at the phrase's end the half third ˨˩, the neutral tone's pitch by the tone
//     before it (after 1 ˨, 2 ˧, 3 ˦, 4 ˩). 不 before a 4 is bú, 一 yí before a 4 and yì before the others (not
//     after 第 or a numeral, nor at the end). Pinyin without any tones: the reader's plain melody.
// The sounds: strict IPA (Synth::setIpaStrict); ɤ ɿ ʅ ɕ ʨ ʥ ʂ ʐ ʈ ɖ ɻ are puhuja.cc's rows for this language.
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "language.h"
#include "params.h"
#include "zh_table.inc"

namespace puhuja {
namespace {

using U = std::u32string;

bool han(uint32_t c) { return (c >= 0x4e00 && c <= 0x9fff) || (c >= 0x3400 && c <= 0x4dbf) || (c >= 0xf900 && c <= 0xfaff) || (c >= 0x20000 && c <= 0x323af); }
bool zhLetter(uint32_t c) { return han(c) || c == 0x1e3f; }

U decode(std::string_view s) {
  U out;
  for (size_t i = 0; i < s.size();) {
    const uint8_t c = static_cast<uint8_t>(s[i]);
    char32_t v;
    int n;
    if (c < 0x80) { v = c; n = 1; }
    else if ((c & 0xe0) == 0xc0) { v = c & 0x1f; n = 2; }
    else if ((c & 0xf0) == 0xe0) { v = c & 0x0f; n = 3; }
    else { v = c & 0x07; n = 4; }
    for (int k = 1; k < n && i + static_cast<size_t>(k) < s.size(); ++k) v = v << 6 | (static_cast<uint8_t>(s[i + k]) & 0x3f);
    i += static_cast<size_t>(n);
    out.push_back(v);
  }
  return out;
}

// A pinyin letter: its plain letter ('v' for ü; 0: not one) and the tone its mark gives (0: none).
struct Letter { char base; int tone; };
Letter letterOf(char32_t c) {
  if (c >= 'A' && c <= 'Z') c += 0x20;
  if (c >= 'a' && c <= 'z') return {static_cast<char>(c), 0};
  struct Row { char32_t c; char base; int tone; };
  static const Row kRows[] = {
      {0x101, 'a', 1}, {0xe1, 'a', 2}, {0x1ce, 'a', 3}, {0xe0, 'a', 4}, {0x100, 'a', 1}, {0xc1, 'a', 2}, {0x1cd, 'a', 3}, {0xc0, 'a', 4},
      {0x113, 'e', 1}, {0xe9, 'e', 2}, {0x11b, 'e', 3}, {0xe8, 'e', 4}, {0x112, 'e', 1}, {0xc9, 'e', 2}, {0x11a, 'e', 3}, {0xc8, 'e', 4},
      {0x12b, 'i', 1}, {0xed, 'i', 2}, {0x1d0, 'i', 3}, {0xec, 'i', 4}, {0x12a, 'i', 1}, {0xcd, 'i', 2}, {0x1cf, 'i', 3}, {0xcc, 'i', 4},
      {0x14d, 'o', 1}, {0xf3, 'o', 2}, {0x1d2, 'o', 3}, {0xf2, 'o', 4}, {0x14c, 'o', 1}, {0xd3, 'o', 2}, {0x1d1, 'o', 3}, {0xd2, 'o', 4},
      {0x16b, 'u', 1}, {0xfa, 'u', 2}, {0x1d4, 'u', 3}, {0xf9, 'u', 4}, {0x16a, 'u', 1}, {0xda, 'u', 2}, {0x1d3, 'u', 3}, {0xd9, 'u', 4},
      {0xfc, 'v', 0}, {0xdc, 'v', 0}, {0x1d6, 'v', 1}, {0x1d8, 'v', 2}, {0x1da, 'v', 3}, {0x1dc, 'v', 4},
      {0x1d5, 'v', 1}, {0x1d7, 'v', 2}, {0x1d9, 'v', 3}, {0x1db, 'v', 4},
      {0xea, 'e', 0}, {0x144, 'n', 2}, {0x148, 'n', 3}, {0x1f9, 'n', 4}, {0x1e3f, 'm', 2}};
  for (const Row& r : kRows)
    if (r.c == c) return {r.base, r.tone};
  return {0, 0};
}
// A combining tone mark after its letter (decomposed text): the tone (0: not one); the two dots of ü: -1.
int combiningTone(char32_t c) { return c == 0x304 ? 1 : c == 0x301 ? 2 : c == 0x30c ? 3 : c == 0x300 ? 4 : c == 0x308 ? -1 : 0; }

// --- One syllable of pinyin, taken apart.
struct Parts {
  std::string initial;  // "" b p m f d t n l g k h j q x zh ch sh r z c s
  std::string final;    // the full form, ü as v; "I" the apical vowel after z c s, "R" the one after zh ch sh r
  bool erhua = false;
};

const std::set<std::string>& finals() {
  static const std::set<std::string> k = {"a", "o", "e", "ai", "ei", "ao", "ou", "an", "en", "ang", "eng", "ong", "er", "i", "ia", "ie", "iao", "iou",
                                          "ian", "in", "iang", "ing", "iong", "io", "u", "ua", "uo", "uai", "uei", "uan", "uen", "uang", "ueng", "v",
                                          "ve", "van", "vn"};
  return k;
}

bool in(const std::string& s, std::initializer_list<const char*> set) {
  for (const char* t : set)
    if (s == t) return true;
  return false;
}

// The syllable's parts, by pinyin's spelling rules; false: not a syllable of Mandarin.
bool parse(std::string s, Parts* out) {
  Parts p;
  if (s.empty() || s == "r" || s == "y" || s == "w") return false;
  if (s.size() > 2 && s.back() == 'r' && s != "er") {  // erhua: "huar", "dianr"
    Parts inner;
    if (!parse(s.substr(0, s.size() - 1), &inner) || inner.erhua || inner.final == "er") return false;
    inner.erhua = true;
    *out = inner;
    return true;
  }
  std::string rest;
  if (s[0] == 'y') {
    if (s.rfind("yu", 0) == 0) rest = "v" + s.substr(2);
    else if (s.rfind("yi", 0) == 0) rest = s.substr(1);
    else rest = "i" + s.substr(1);
  } else if (s[0] == 'w') {
    rest = s.rfind("wu", 0) == 0 ? s.substr(1) : "u" + s.substr(1);
  } else {
    if (s.size() >= 2 && s[1] == 'h' && (s[0] == 'z' || s[0] == 'c' || s[0] == 's')) p.initial = s.substr(0, 2);
    else if (std::strchr("bpmfdtnlgkhjqxrzcs", s[0])) p.initial = s.substr(0, 1);
    rest = s.substr(p.initial.size());
  }
  if (rest.empty()) return false;
  const bool palatal = in(p.initial, {"j", "q", "x"});
  if ((palatal || s[0] == 'y') && rest[0] == 'u') rest[0] = 'v';  // (ü after j q x: ju, que, xuan, qun)
  if (rest == "ue") rest = "ve";                                  // (nue, lue: nüe, lüe)
  if (s[0] != 'y' && s[0] != 'w') {  // (the short spellings after an initial)
    if (rest == "iu") rest = "iou";
    else if (rest == "ui") rest = "uei";
    else if (rest == "un") rest = "uen";
  } else if (rest == "iu") {
    return false;
  }
  if (!finals().count(rest)) return false;
  // What goes with what.
  const std::string& i = p.initial;
  const bool iMedial = rest[0] == 'i', uMedial = rest[0] == 'u' && rest.size() > 1, yFinal = rest[0] == 'v';
  if (palatal && !(iMedial || yFinal)) return false;
  if (in(i, {"zh", "ch", "sh", "r", "z", "c", "s"})) {
    if (yFinal || (iMedial && rest != "i")) return false;
    if (rest == "i") rest = i.size() == 2 || i == "r" ? "R" : "I";
    if (i == "r" && in(rest, {"a", "ai", "ei", "o", "ua", "uai", "uang", "er"})) return false;
  }
  if (in(i, {"g", "k", "h"}) && (iMedial || yFinal)) return false;
  if (in(i, {"b", "p", "m", "f"}) && (yFinal || uMedial || rest == "e" || rest == "ong" || rest == "er" || rest == "ia" || rest == "iang" || rest == "iong")) {
    if (!(i == "m" && rest == "e")) return false;
  }
  if (i == "f" && iMedial) return false;
  if (in(i, {"d", "t"}) && (yFinal || rest == "in" || rest == "iang" || rest == "io" || rest == "ua" || rest == "uai" || rest == "uang")) return false;
  if (yFinal && !(palatal || i.empty() || i == "n" || i == "l")) return false;
  if (in(i, {"n", "l"}) && (rest == "van" || rest == "vn" || rest == "ueng" || rest == "uai" || rest == "ua" || rest == "uang" || rest == "io"))
    if (!(i == "l" && rest == "io")) return false;
  if (rest == "ong" && i.empty()) return false;
  if (rest == "ueng" && !i.empty()) return false;
  if (rest == "er" && !i.empty()) return false;
  if (rest == "io" && !(i.empty() || i == "l")) return false;
  if (rest == "o" && !(i.empty() || in(i, {"b", "p", "m", "f", "l"}))) return false;
  p.final = rest;
  *out = p;
  return true;
}

// --- A word's syllables: characters by the table, letters as pinyin.
struct Item {
  std::string letters;  // pinyin without its tone ("" for a character not in the table)
  int tone = 0;         // 1 to 5; 0: not given
  bool known = true;
  bool character = false;
  char32_t ch = 0;      // the character
};

bool readingOf(char32_t c, std::string* letters, int* tone) {
  if (c > 0xffff) return false;
  const size_t n = sizeof(kZhChars) / sizeof(kZhChars[0]);
  size_t lo = 0, hi = n;
  while (lo < hi) {
    const size_t mid = (lo + hi) / 2;
    if (kZhChars[mid][0] < c) lo = mid + 1;
    else hi = mid;
  }
  if (lo >= n || kZhChars[lo][0] != c) return false;
  const std::string r = kZhReadings[kZhChars[lo][1]];
  *letters = r.substr(0, r.size() - 1);
  *tone = r.back() - '0';
  return true;
}

// A run of pinyin letters split into syllables (the longest first syllable after which the rest still divides);
// false: no division. From the end of the run to its start, without recursion: the run is as long as the text makes it.
bool split(const std::string& run, std::vector<std::string>* out) {
  std::vector<unsigned char> first(run.size(), 0);  // the length of the first syllable of the rest from here; 0: no division
  for (size_t at = run.size(); at-- > 0;) {
    for (size_t len = std::min<size_t>(7, run.size() - at); len >= 1; --len) {
      Parts p;
      if ((at + len == run.size() || first[at + len]) && parse(run.substr(at, len), &p)) {
        first[at] = static_cast<unsigned char>(len);
        break;
      }
    }
  }
  if (!run.empty() && !first[0]) return false;
  for (size_t at = 0; at < run.size(); at += first[at]) out->push_back(run.substr(at, first[at]));
  return true;
}

std::vector<Item> itemsOf(std::string_view text) {
  std::vector<Item> items;
  const U u = decode(text);
  std::string run;
  std::vector<int> tones;  // per letter of the run
  int digit = 0;
  auto flush = [&]() {
    if (run.empty()) return;
    std::vector<std::string> syl;
    if (split(run, &syl)) {
      size_t at = 0;
      for (size_t k = 0; k < syl.size(); ++k) {
        Item it;
        it.letters = syl[k];
        for (size_t q = at; q < at + syl[k].size(); ++q)
          if (tones[q]) it.tone = tones[q];
        if (k + 1 == syl.size() && digit) it.tone = digit;
        items.push_back(it);
        at += syl[k].size();
      }
    } else {
      Item it;
      it.letters = run;
      it.known = false;
      items.push_back(it);
    }
    run.clear();
    tones.clear();
    digit = 0;
  };
  for (size_t i = 0; i < u.size(); ++i) {
    const char32_t c = u[i];
    if (han(c)) {
      flush();
      Item it;
      it.character = true;
      it.ch = c;
      it.known = readingOf(c, &it.letters, &it.tone);
      if (it.known) items.push_back(it);  // (a character not in the table: not said)
      continue;
    }
    const Letter l = letterOf(c);
    if (l.base) {
      if (digit) flush();
      run.push_back(l.base);
      tones.push_back(l.tone);
      continue;
    }
    const int ct = combiningTone(c);
    if (ct && !run.empty()) {
      if (ct < 0) { if (run.back() == 'u') run.back() = 'v'; }
      else tones.back() = ct;
      continue;
    }
    if (c == ':' && !run.empty() && run.back() == 'u') { run.back() = 'v'; continue; }
    if (c >= '0' && c <= '5' && !run.empty()) { digit = c == '0' ? 5 : static_cast<int>(c - '0'); flush(); continue; }
    flush();
  }
  flush();
  return items;
}

// --- The sounds.
const char* initialIpa(const std::string& i) {
  static const char* const k[][2] = {{"b", "b"}, {"p", "p"}, {"m", "m"}, {"f", "f"}, {"d", "d"}, {"t", "t"}, {"n", "n"},
                                     {"l", "l"}, {"g", "ɡ"}, {"k", "k"}, {"h", "x"}, {"j", "ʥ"}, {"q", "ʨ"}, {"x", "ɕ"},
                                     {"zh", "ɖ͡ʐ"}, {"ch", "ʈ͡ʂ"}, {"sh", "ʂ"}, {"r", "ɻ"}, {"z", "ʣ"}, {"c", "ʦ"}, {"s", "s"}};
  for (const auto& r : k)
    if (i == r[0]) return r[1];
  return "";
}

// A final's sounds: the medial glide, the belly, the tail (a non-syllabic vowel), the coda.
struct Final { const char* medial; const char* belly; const char* tail; const char* coda; };
const std::map<std::string, Final>& finalTable() {
  static const std::map<std::string, Final> k = {
      {"a", {"", "a", "", ""}}, {"o", {"", "ɔ", "", ""}}, {"e", {"", "ɤ", "", ""}}, {"ai", {"", "a", "ɪ̯", ""}},
      {"ei", {"", "e", "ɪ̯", ""}}, {"ao", {"", "ɑ", "ʊ̯", ""}}, {"ou", {"", "o", "ʊ̯", ""}}, {"an", {"", "a", "", "n"}},
      {"en", {"", "ə", "", "n"}}, {"ang", {"", "ɑ", "", "ŋ"}}, {"eng", {"", "ɤ", "", "ŋ"}}, {"ong", {"", "ʊ", "", "ŋ"}},
      {"er", {"", "ɐ", "", "ɻ"}}, {"i", {"", "i", "", ""}}, {"ia", {"j", "a", "", ""}}, {"ie", {"j", "ɛ", "", ""}},
      {"iao", {"j", "ɑ", "ʊ̯", ""}}, {"iou", {"j", "o", "ʊ̯", ""}}, {"ian", {"j", "ɛ", "", "n"}}, {"in", {"", "i", "", "n"}},
      {"iang", {"j", "ɑ", "", "ŋ"}}, {"ing", {"", "i", "", "ŋ"}}, {"iong", {"j", "ʊ", "", "ŋ"}}, {"io", {"j", "ɔ", "", ""}},
      {"u", {"", "u", "", ""}}, {"ua", {"w", "a", "", ""}}, {"uo", {"w", "ɔ", "", ""}}, {"uai", {"w", "a", "ɪ̯", ""}},
      {"uei", {"w", "e", "ɪ̯", ""}}, {"uan", {"w", "a", "", "n"}}, {"uen", {"w", "ə", "", "n"}}, {"uang", {"w", "ɑ", "", "ŋ"}},
      {"ueng", {"w", "ɤ", "", "ŋ"}}, {"v", {"", "y", "", ""}}, {"ve", {"ɥ", "ɛ", "", ""}}, {"van", {"ɥ", "ɛ", "", "n"}},
      {"vn", {"", "y", "", "n"}}, {"I", {"", "ɿ", "", ""}}, {"R", {"", "ʅ", "", ""}}};
  return k;
}

const char* toneLetters(int tone) {
  switch (tone) {
    case 1: return "˥";
    case 2: return "˧˥";
    case 3: return "˨˩˦";
    case 4: return "˥˩";
    default: return "";
  }
}

const char* const kZhLetterNames[26] = {"ei1", "bi4", "xi1", "di4", "yi4", "ai2fu5", "ji4", "ai1qi1", "ai4", "jie4",
                                        "kai4", "ai2le5", "ai2mu5", "en1", "ou1", "pi4", "qiu1", "a4er3", "ai1si1",
                                        "ti4", "you1", "wei1", "da2bu5liu5", "ai1ke4si1", "wai4", "zei4"};

std::vector<std::string> mandarin(std::string_view word, std::string_view prev);

void syllableIpa(const Parts& p, int tone, std::vector<std::string>& out) {
  if (const char* i = initialIpa(p.initial); *i) out.push_back(i);
  const Final& f = finalTable().at(p.final);
  std::string medial = f.medial;
  if (p.final == "o" && !p.initial.empty() && p.initial != "l") medial = "w";  // (bo po mo fo: wɔ)
  if (!medial.empty()) out.push_back(medial);
  std::string belly = f.belly, tail = f.tail, coda = f.coda;
  if (p.erhua) {  // (the r takes the place of the tail i and of the n; the ng's vowel stays, the r after it)
    if (tail == "ɪ̯") tail.clear();
    if (coda == "n" || coda == "ŋ") coda.clear();
    if (p.final == "I" || p.final == "R") belly = "ɤ";
    coda += "ɻ";
  }
  out.push_back(belly);
  if (!tail.empty()) out.push_back(tail);
  if (!coda.empty()) out.push_back(coda);
  if (*toneLetters(tone)) out.push_back(toneLetters(tone));
}

std::vector<std::string> mandarin(std::string_view word, std::string_view) {
  std::vector<Item> items = itemsOf(word);
  // 不 and 一 by the tone after them.
  static const float kBuYi = param("ZH_BU_YI", 1.0f);
  for (size_t k = 0; kBuYi > 0 && k < items.size(); ++k) {
    if (!items[k].character || (items[k].ch != 0x4e0d && items[k].ch != 0x4e00)) continue;
    const int next = k + 1 < items.size() ? items[k + 1].tone : 0;
    if (items[k].ch == 0x4e0d) {
      if (next == 4) items[k].tone = 2;
    } else {
      static const std::u32string kNumeral = U"第零一二三四五六七八九十百千万亿两";
      const bool counted = k > 0 && items[k - 1].character && kNumeral.find(items[k - 1].ch) != std::u32string::npos;
      if (!counted && next >= 1 && next <= 4) items[k].tone = next == 4 ? 2 : 4;
    }
  }
  std::vector<std::string> out;
  for (const Item& it : items) {
    Parts p;
    if (it.known && parse(it.letters, &p)) {
      syllableIpa(p, it.tone, out);
      continue;
    }
    // (letters that are no pinyin: their names, as in an acronym)
    for (char c : it.letters)
      if (c >= 'a' && c <= 'z')
        for (const std::string& s : mandarin(kZhLetterNames[c - 'a'], "")) out.push_back(s);
  }
  return out;
}

// --- Across the phrase: the third tone's sandhi and the neutral tone's pitch.
bool toneToken(const std::string& s) {
  return s.size() >= 2 && static_cast<unsigned char>(s[0]) == 0xcb && static_cast<unsigned char>(s[1]) >= 0xa5 &&
         static_cast<unsigned char>(s[1]) <= 0xa9;
}

void zhSandhi(std::vector<std::vector<std::string>>& words) {
  // The syllables: each syllabic vowel, its tone tokens (until the next syllabic vowel).
  struct Syl { size_t w, v; std::string tone; };
  std::vector<Syl> syl;
  for (size_t w = 0; w < words.size(); ++w)
    for (size_t i = 0; i < words[w].size(); ++i) {
      const std::string& s = words[w][i];
      if (toneToken(s)) {
        if (!syl.empty()) syl.back().tone += s;
      } else if (ipaVowel(s)) {
        syl.push_back({w, i, ""});
      }
    }
  bool any = false;
  for (const Syl& s : syl) any = any || !s.tone.empty();
  if (!any) return;  // (pinyin without tones: the plain melody)
  const std::string t1 = "˥", t2 = "˧˥", t3 = "˨˩˦", t4 = "˥˩", half3 = "˨˩";
  static const float kSandhi = param("ZH_TONE_SANDHI", 1.0f);
  if (kSandhi > 0) {
    for (size_t k = 0; k + 1 < syl.size(); ++k)  // 3 + 3: 2 + 3 (a run: all but the last)
      if (syl[k].tone == t3 && syl[k + 1].tone == t3) syl[k].tone = t2;
    for (size_t k = 0; k + 1 < syl.size(); ++k)  // a 3 inside the phrase: the half third
      if (syl[k].tone == t3) syl[k].tone = half3;
  }
  for (size_t k = 0; k < syl.size(); ++k) {  // the neutral tone, by the tone before it
    if (!syl[k].tone.empty()) continue;
    const std::string before = k > 0 ? syl[k - 1].tone : "";
    syl[k].tone = before == t1 ? "˨" : before == t2 ? "˧" : before == half3 || before == t3 ? "˦" : before == t4 ? "˩"
                : before.empty() ? "˧" : before.substr(before.size() - 2);
  }
  // Written back: each syllable's tone right after its vowel (and its tail), the old tone tokens gone.
  std::vector<std::vector<std::string>> out(words.size());
  size_t next = 0;
  for (size_t w = 0; w < words.size(); ++w)
    for (size_t i = 0; i < words[w].size(); ++i) {
      const std::string& s = words[w][i];
      if (toneToken(s)) continue;
      out[w].push_back(s);
      if (next < syl.size() && syl[next].w == w && syl[next].v == i) {
        size_t j = i + 1;  // (after the tail glide and the coda of the syllable, up to the next syllable's sound)
        auto isVocalic = [](const std::string& tok) {
          return ipaVowel(tok) || tok == "j" || tok == "w" || tok == "ɥ";
        };
        if (j < words[w].size() && !toneToken(words[w][j]) && words[w][j].find("̯") != std::string::npos)
          out[w].push_back(words[w][j++]);
        if (j < words[w].size() && !toneToken(words[w][j]) &&
            (words[w][j] == "n" || words[w][j] == "ŋ" || words[w][j] == "ɻ") &&
            (j + 1 >= words[w].size() || !isVocalic(words[w][j + 1])))
          out[w].push_back(words[w][j++]);
        out[w].push_back(syl[next].tone);
        i = j - 1;
        ++next;
      }
    }
  words.swap(out);
}

// Numbers: ling yi er san si wu liu qi ba jiu; shi bai qian wan yi(亿), liang before the big units.
const char* const kZhDigit[] = {"ling2", "yi1", "er4", "san1", "si4", "wu3", "liu4", "qi1", "ba1", "jiu3"};
void below10000(unsigned n, bool alone, std::vector<std::string>& out) {
  static const char* const kUnit[] = {"", "shi2", "bai3", "qian1"};
  bool zero = false, any = false;
  for (int place = 3; place >= 0; --place) {
    unsigned d = n;
    for (int q = 0; q < place; ++q) d /= 10;
    d %= 10;
    if (d == 0) { zero = zero || any; continue; }
    if (zero) out.push_back("ling2"), zero = false;
    if (!(place == 1 && d == 1 && !any && alone)) out.push_back(d == 2 && place >= 2 ? "liang3" : kZhDigit[d]);
    if (place > 0) out.push_back(kUnit[place]);
    any = true;
  }
}
void zhSpell(unsigned long long n, std::vector<std::string>& out) {
  const size_t from = out.size();
  if (n == 0) { out.push_back("ling2"); return; }
  if (n >= 10000000000000000ULL) {
    for (char c : std::to_string(n)) out.push_back(kZhDigit[c - '0']);
    return;
  }
  const unsigned groups[] = {static_cast<unsigned>(n / 1000000000000ULL), static_cast<unsigned>(n / 100000000 % 10000),
                             static_cast<unsigned>(n / 10000 % 10000), static_cast<unsigned>(n % 10000)};
  static const char* const kBig[] = {"wan4 yi4", "yi4", "wan4", ""};
  bool spoken = false, gap = false;
  for (int g = 0; g < 4; ++g) {
    if (!groups[g]) { gap = gap || spoken; continue; }
    if (spoken && (gap || groups[g] < 1000)) out.push_back("ling2");
    if (groups[g] == 2 && g < 3) out.push_back("liang3");
    else below10000(groups[g], !spoken, out);
    for (std::string u = kBig[g]; !u.empty();) {
      const size_t sp = u.find(' ');
      out.push_back(u.substr(0, sp));
      u = sp == std::string::npos ? "" : u.substr(sp + 1);
    }
    spoken = true;
    gap = false;
  }
  // 一 before bai qian wan yi: yì, before a fourth tone yí (yīshí as counted).
  for (size_t k = from; k + 1 < out.size(); ++k)
    if (out[k] == "yi1" && (out[k + 1] == "bai3" || out[k + 1] == "qian1" || out[k + 1] == "wan4" || out[k + 1] == "yi4"))
      out[k] = out[k + 1].back() == '4' ? "yi2" : "yi4";
}

const char* const kZhAbbrev[][2] = {{"km", "gong1li3"}, {"kg", "gong1jin1"}, {"cm", "li2mi3"}, {"mm", "hao2mi3"}};
const char* const kZhSymbols[][2] = {{"¥", "yuan2"}, {"％", "bai3fen1zhi1"}, {"$", "mei3yuan2"}};

void zhSetup(Synth& s) {
  s.setSpellingRules(false);
  s.setIpaStrict(true);
  s.setDarkL(false);
  s.setAspiration(param("ZH_ASPIRATE", 1.0f) > 0);  // (1: p t k c ch q with their breath; b d g as lenis)
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);
  s.setFricationGain(kFric);
}

}  // namespace

Language mandarinLanguage(const char* code) {
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = mandarin;
  l.sandhi = zhSandhi;
  l.spell = zhSpell;
  l.decimalWord = "dian3";
  l.decimalSep = '.';
  l.groupSep = ',';
  l.fracDigits = true;
  l.abbrev = kZhAbbrev;
  l.abbrevCount = sizeof(kZhAbbrev) / sizeof(kZhAbbrev[0]);
  l.symbols = kZhSymbols;
  l.symbolCount = sizeof(kZhSymbols) / sizeof(kZhSymbols[0]);
  l.letterNames = kZhLetterNames;
  l.setup = zhSetup;
  l.percentWords = "bai3fen1zhi1";
  l.andWord = "he2";
  l.plusWord = "jia1";
  l.extraLetter = zhLetter;
  l.toneDigits = true;
  return l;
}

}  // namespace puhuja
