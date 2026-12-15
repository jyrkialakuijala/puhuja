// Yoruba, Bambara and Wolof for the text reader (langreader.h): pronunciation by the languages' spelling rules (no
// lexicon), ported from pajupilli's singer (src/lyrics_westafrican.cc, 2026-12-08) without its singing parts.
//   Yoruba (yo): ẹ ọ the open vowels ɛ ɔ, ṣ ʃ, p and gb the labial-velar stops k͡p ɡ͡b, j ʤ (the nearest to ɟ), r a
//     tap; a vowel before an n that closes its syllable (and with a tilde) nasal; an n or m before a consonant a
//     syllable of its own. The tones: the acute high, the grave low, no mark mid (a doubled vowel one long vowel, its
//     two tones a contour), written after the vowel as tone letters ˥ ˧ ˩, which the reader's melody turns into
//     pitch (langreader.h "Tones"; Language::toneQuestionRise); a word written without any mark takes a list of
//     common words' dots and tones. No stress.
//   Bambara (bm; Manding: Mandinka, Dyula): ɛ ɔ ɲ ŋ (the older spelling: è ò the open vowels, é ó the close ones; ou
//     u), c ʧ, j ʤ, tch dj ty dy, ch ʃ, kh x, gn ny ɲ, gb kp; a vowel before an n that closes its syllable nasal, the
//     n at the next consonant's place (a final ŋ: half nasal and the ŋ). A doubled vowel long. Stress on the first
//     syllable. Its tones are not written in the usual spelling and are left out.
//   Wolof (wo): e o open, é ó close, ë ə, à a; c ʧ, j ʤ, x x, ñ ɲ, ŋ, q k; a doubled vowel long, a doubled
//     consonant long; mb nd nj ng the prenasalized stops (a nasal at the stop's place and the stop). Stress on the
//     first syllable.
// The sounds: strict IPA; k͡p ɡ͡b are puhuja.cc's tie of a velar and a labial stop.
#include <algorithm>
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

enum class Kind { kBambara, kYoruba, kWolof };

Kind kindOf(const char* code) { return !std::strcmp(code, "yo") ? Kind::kYoruba : !std::strcmp(code, "wo") ? Kind::kWolof : Kind::kBambara; }

constexpr char32_t kEps = 0x25b, kOpenO = 0x254, kNy = 0x272, kEng = 0x14b;

// A written letter: its base letter in lower case and the marks on it.
enum { kTNone, kTHigh, kTLow, kTFall, kTRise, kTMid };
struct Let {
  char32_t c = 0;
  bool dot = false, tilde = false, diaer = false;
  int tone = kTNone;  // the mark over it: acute high, grave low, circumflex falling, caron rising, macron mid
};

// The word's letters (lower case, the marks on them; what is no letter is left out).
std::vector<Let> lettersOf(const std::u32string& text) {
  std::vector<Let> out;
  for (char32_t v : text) {
    if (v == 0x1cd || v == 0x1cf || v == 0x1d1 || v == 0x1d3 || v == 0x1f8) ++v;  // (Ǎ Ǐ Ǒ Ǔ Ǹ)
    Let l;
    switch (v) {
      case 0x300: if (!out.empty()) out.back().tone = kTLow; continue;
      case 0x301: if (!out.empty()) out.back().tone = kTHigh; continue;
      case 0x302: if (!out.empty()) out.back().tone = kTFall; continue;
      case 0x30c: if (!out.empty()) out.back().tone = kTRise; continue;
      case 0x304: if (!out.empty()) out.back().tone = kTMid; continue;
      case 0x303: if (!out.empty()) out.back().tilde = true; continue;
      case 0x308: if (!out.empty()) out.back().diaer = true; continue;
      case 0x323: case 0x329: case 0x331: if (!out.empty()) out.back().dot = true; continue;
      case 0xe0: l.c = 'a', l.tone = kTLow; break;
      case 0xe1: l.c = 'a', l.tone = kTHigh; break;
      case 0xe2: l.c = 'a', l.tone = kTFall; break;
      case 0xe3: l.c = 'a', l.tilde = true; break;
      case 0xe8: l.c = 'e', l.tone = kTLow; break;
      case 0xe9: l.c = 'e', l.tone = kTHigh; break;
      case 0xea: l.c = 'e', l.tone = kTFall; break;
      case 0xeb: l.c = 'e', l.diaer = true; break;
      case 0xec: l.c = 'i', l.tone = kTLow; break;
      case 0xed: l.c = 'i', l.tone = kTHigh; break;
      case 0xee: l.c = 'i', l.tone = kTFall; break;
      case 0xf1: l.c = kNy; break;  // ñ
      case 0xf2: l.c = 'o', l.tone = kTLow; break;
      case 0xf3: l.c = 'o', l.tone = kTHigh; break;
      case 0xf4: l.c = 'o', l.tone = kTFall; break;
      case 0xf5: l.c = 'o', l.tilde = true; break;
      case 0xf9: l.c = 'u', l.tone = kTLow; break;
      case 0xfa: l.c = 'u', l.tone = kTHigh; break;
      case 0xfb: l.c = 'u', l.tone = kTFall; break;
      case 0x1ce: l.c = 'a', l.tone = kTRise; break;
      case 0x11b: l.c = 'e', l.tone = kTRise; break;
      case 0x1d0: l.c = 'i', l.tone = kTRise; break;
      case 0x1d2: l.c = 'o', l.tone = kTRise; break;
      case 0x1d4: l.c = 'u', l.tone = kTRise; break;
      case 0x101: l.c = 'a', l.tone = kTMid; break;
      case 0x113: l.c = 'e', l.tone = kTMid; break;
      case 0x12b: l.c = 'i', l.tone = kTMid; break;
      case 0x14d: l.c = 'o', l.tone = kTMid; break;
      case 0x16b: l.c = 'u', l.tone = kTMid; break;
      case 0x144: l.c = 'n', l.tone = kTHigh; break;
      case 0x1f9: l.c = 'n', l.tone = kTLow; break;
      case 0x1e3f: l.c = 'm', l.tone = kTHigh; break;
      case 0x1eb9: l.c = 'e', l.dot = true; break;
      case 0x1ecd: l.c = 'o', l.dot = true; break;
      case 0x1e63: l.c = 's', l.dot = true; break;
      case kEps: case kOpenO: case kNy: case kEng: l.c = v; break;
      default:
        if (v >= 'a' && v <= 'z') l.c = v;
        else continue;
    }
    out.push_back(l);
  }
  return out;
}

bool vowelLetter(char32_t c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == kEps || c == kOpenO; }

// One sound.
struct Seg {
  std::string ipa;
  bool vowel = false;
  bool syllabic = false;    // a nasal that is a syllable of its own
  bool labioVelar = false;  // k͡p ɡ͡b
  bool nasal = false;       // a nasal vowel
  bool isLong = false;      // a doubled vowel; a doubled consonant (Wolof)
  int tone = kTNone;
};

// The nasal at a consonant's place (the stop it stands before).
const char* nasalAt(char32_t next, bool nextIsLabioVelar) {
  if (nextIsLabioVelar) return "ŋ";
  switch (next) {
    case 'b': case 'p': case 'm': case 'f': return "m";
    case 'k': case 'g': case 'w': case kEng: case 'x': case 'q': return "ŋ";
    case 'j': case 'c': case 'y': case kNy: return "ɲ";
    default: return "n";
  }
}

int contour(int a, int b) {
  // (two tones in one syllable: from high down a fall, from low up a rise)
  auto level = [](int t) { return t == kTHigh ? 2 : t == kTLow ? 0 : 1; };
  if (a == kTNone) return b;
  if (b == kTNone || a == b) return a;
  if (a == kTFall || a == kTRise) return a;
  return level(a) > level(b) ? kTFall : level(a) < level(b) ? kTRise : a;
}

void appendCp(std::string& s, char32_t c) { s += toUtf8(std::u32string(1, c)); }

// A word's sounds (said alone: nothing follows it).
std::vector<Seg> read(const std::vector<Let>& w, Kind kind) {
  const size_t n = w.size();
  std::vector<Seg> out;
  bool anyVowel = false;
  for (const Let& l : w) anyVowel = anyVowel || vowelLetter(l.c);
  auto letter = [&](size_t i) -> char32_t { return i < n ? w[i].c : 0; };
  auto isV = [&](size_t i) { return i < n && vowelLetter(w[i].c); };
  auto cons = [&](const char* ipa) {
    Seg s;
    s.ipa = ipa;
    out.push_back(s);
  };
  auto after = [&](size_t i) -> char32_t { return i + 1 < n ? w[i + 1].c : 0; };
  auto lvAfter = [&](size_t i) {  // (gb, kp, and Yoruba's p, next)
    const char32_t a = letter(i + 1), b = letter(i + 2);
    if (i + 1 >= n) return false;
    return (a == 'g' && b == 'b') || (a == 'k' && b == 'p') || (kind == Kind::kYoruba && a == 'p');
  };
  for (size_t i = 0; i < n;) {
    const Let& l = w[i];
    const char32_t c = l.c;
    if (vowelLetter(c)) {
      Seg s;
      s.vowel = true;
      s.tone = l.tone;
      size_t used = 1;
      char32_t q = c;  // (the vowel's quality as a letter: e or ɛ, o or ɔ)
      if (kind == Kind::kYoruba) {
        if (c == 'e' && l.dot) q = kEps;
        if (c == 'o' && l.dot) q = kOpenO;
      } else if (kind == Kind::kBambara) {
        // (the older spelling: è ò the open vowels, é ó the close ones; the mark is the vowel's, not a tone's)
        if (c == 'e' || c == 'o') {
          if (l.tone == kTLow) q = c == 'e' ? kEps : kOpenO;
          if (l.tone == kTLow || l.tone == kTHigh) s.tone = kTNone;
        }
        if (c == 'o' && l.tone == kTNone && letter(i + 1) == 'u' && w[i + 1].tone == kTNone) q = 'u', used = 2;  // (ou)
      } else {  // (Wolof: e o open, é ó close, ë the neutral vowel; à an a)
        s.tone = kTNone;
        if (c == 'e') q = l.diaer ? 0x259 : l.tone == kTHigh ? 'e' : kEps;
        if (c == 'o') q = l.tone == kTHigh ? 'o' : kOpenO;
      }
      // (a doubled vowel: one long one; its two tones a contour)
      auto same = [&](size_t j) {
        if (!isV(j)) return false;
        char32_t r = w[j].c;
        if (kind == Kind::kYoruba) r = r == 'e' && w[j].dot ? kEps : r == 'o' && w[j].dot ? kOpenO : r;
        if (kind == Kind::kBambara && (r == 'e' || r == 'o') && w[j].tone == kTLow) r = r == 'e' ? kEps : kOpenO;
        if (kind == Kind::kWolof) return w[j].c == c && (!w[j].diaer || l.diaer);  // (óo, ée, ëe: the first letter's)
        return r == q;
      };
      const size_t first = used;
      while (same(i + used)) {
        if (kind != Kind::kWolof && !(kind == Kind::kBambara && (w[i + used].c == 'e' || w[i + used].c == 'o')))
          s.tone = contour(s.tone, w[i + used].tone);
        ++used;
      }
      s.isLong = used > first;
      appendCp(s.ipa, q);
      const size_t j = i + used;  // (the letter after the vowel)
      if (l.tilde) s.nasal = true;
      // (a nasal that closes the syllable: the vowel nasal)
      const bool nLetter = letter(j) == 'n' || (kind != Kind::kYoruba && letter(j) == kEng);
      const bool ng = letter(j) == 'n' && letter(j + 1) == 'g' && !isV(j + 2) && kind != Kind::kYoruba;
      const bool closes = nLetter && !isV(j + 1) && !(letter(j) == 'n' && letter(j + 1) == 'y' && isV(j + 2)) &&
                          w[j].tone == kTNone;
      if (closes && kind == Kind::kYoruba) {
        s.nasal = true;
        out.push_back(s);
        i = j + 1;
        continue;
      }
      if (closes && kind == Kind::kBambara) {
        const bool velarEnd = letter(j) == kEng || ng;  // (Mandinka's final ŋ, written ŋ or ng)
        s.nasal = true;
        out.push_back(s);
        const size_t k = j + (ng ? 2 : 1);  // (the letter after the nasal)
        if (velarEnd) cons("ŋ");
        else if (k < n) cons(nasalAt(letter(k), lvAfter(k - 1)));
        i = k;
        continue;
      }
      out.push_back(s);
      i = j;
      continue;
    }
    // --- Consonants.
    const char32_t d = letter(i + 1), e = letter(i + 2);
    // (a nasal before another consonant, or alone: at that consonant's place; with no vowel in the word, or in
    // Yoruba, a syllable)
    const bool nasalLetter = c == 'n' || c == 'm';
    const bool beforeCons = i + 1 < n && !isV(i + 1) && !(c == 'n' && d == 'y' && isV(i + 2)) &&
                            !(c == 'n' && d == 'g' && kind != Kind::kYoruba && isV(i + 2) && i == 0) && d != c;
    if (nasalLetter && (beforeCons || (!anyVowel && i + 1 >= n))) {
      Seg s;
      s.ipa = c == 'm' && !beforeCons ? "m" : nasalAt(after(i), lvAfter(i));
      if (c == 'm' && beforeCons && (d == 'b' || d == 'p' || d == 'm' || d == 'f')) s.ipa = "m";
      // (Bambara, Wolof: the prenasalized stop at a word's start, mb nd nj, no syllable of its own)
      s.syllabic = !anyVowel || (kind == Kind::kYoruba);
      s.tone = l.tone;
      out.push_back(s);
      ++i;
      continue;
    }
    size_t at = i;
    if (kind != Kind::kYoruba) {
      if (c == 't' && d == 'c' && e == 'h') { cons("ʧ"); i += 3; }                       // tch
      else if (c == 'd' && (d == 'j' || (d == 'y' && isV(i + 2)))) { cons("ʤ"); i += 2; }  // dj, dy
      else if (c == 't' && d == 'y' && isV(i + 2)) { cons("ʧ"); i += 2; }                  // ty
      else if (c == 'c' && d == 'h') { cons("ʃ"); i += 2; }                                // ch
      else if (c == 'k' && d == 'h') { cons("x"); i += 2; }
      else if ((c == 'g' && d == 'n' && isV(i + 2)) || (c == 'n' && d == 'y' && isV(i + 2))) { cons("ɲ"); i += 2; }
      else if (c == 'n' && d == 'g' && isV(i + 2) && kind == Kind::kWolof) { cons("ŋ"); cons("ɡ"); i += 2; }  // (Wolof ng: ŋɡ)
      else if (c == 'n' && d == 'g' && (isV(i + 2) || i + 2 >= n)) { cons("ŋ"); i += 2; }
    }
    if (i != at) continue;
    if (c == 's' && d == 'h') { cons("ʃ"); i += 2; continue; }
    if ((c == 'g' && d == 'b') || (c == 'k' && d == 'p') || (kind == Kind::kYoruba && c == 'p')) {
      Seg s;
      s.ipa = c == 'g' ? "ɡ͡b" : "k͡p";
      s.labioVelar = true;
      out.push_back(s);
      i += c == 'p' ? 1 : 2;
      continue;
    }
    switch (c) {
      case 's': cons(l.dot ? "ʃ" : "s"); break;
      case 'c': cons(kind == Kind::kYoruba ? "k" : "ʧ"); break;
      case 'j': cons("ʤ"); break;
      case 'y': cons("j"); break;
      case 'r': cons("ɾ"); break;
      case 'g': cons("ɡ"); break;
      case 'q': cons("k"); break;
      case 'x': cons(kind == Kind::kWolof ? "x" : "s"); break;
      case kNy: cons("ɲ"); break;
      case kEng: cons("ŋ"); break;
      case 'b': case 'd': case 'f': case 'h': case 'k': case 'l': case 'm': case 'n': case 'p': case 't': case 'v':
      case 'w': case 'z': {
        std::string one(1, static_cast<char>(c));
        cons(one.c_str());
        break;
      }
      default: break;
    }
    ++i;
    if (letter(i) == c && !vowelLetter(c)) {  // (a doubled consonant: one; Wolof's a long one)
      if (kind == Kind::kWolof && !out.empty()) out.back().isLong = true;
      ++i;
    }
  }
  return out;
}

// Yoruba's common words as a text without marks has them, with their dots and tones.
const std::map<std::u32string, std::vector<Let>>& yorubaWords() {
  static const std::map<std::u32string, std::vector<Let>> m = [] {
    std::map<std::u32string, std::vector<Let>> r;
    for (const char* w : {"iṣẹ́", "olúwa", "kò", "lè", "bàjẹ́", "ọlọ́run", "ọba", "ọmọ", "ilé", "ẹ̀gbọ́n", "gbogbo", "àpàlà",
                          "bàbá", "ìyá", "yorùbá", "èkó", "owó", "dúpẹ́", "ọpẹ́", "ni", "ti", "sí", "fún", "jésù", "ayọ̀",
                          "ìfẹ́", "ọ̀rọ̀", "ọ̀run", "ayé", "orúkọ", "ọ̀rẹ́", "ènìyàn", "ọmọdé", "àgbà", "ìgbà", "ojúmọ́",
                          "kú", "ṣe", "jẹ́", "àwa", "àwọn", "èmi", "ìwọ", "òun", "lọ", "dé", "rí", "dára", "púpọ̀", "ńlá",
                          "kékeré", "títí", "láéláé", "òkè", "odò", "omi", "iná", "orí", "ojú", "ẹsẹ̀", "ọkàn", "ògo",
                          "mímọ́", "wá", "àṣẹ", "ẹ̀yin", "ọjọ́", "ìlú", "orin", "ìbùkún", "olùgbàlà", "mi", "wa", "rẹ", "yin",
                          "a", "kí", "tí", "pẹ̀lú", "àti", "ẹ", "jẹ", "gbà", "gbé", "fẹ́", "mọ̀", "ọ̀nà", "àánú", "ore",
                          "halelúyà", "àmín", "bẹ́ẹ̀ni", "rárá", "ẹ̀kọ́", "ilẹ̀", "owurọ̀", "alẹ́", "ọ̀sán", "oúnjẹ", "ọjà",
                          "ìwé", "ọkọ", "aya", "ọ̀rẹ́", "ilé-ìwé", "ṣé", "kíni", "níbo", "nígbà", "báwo", "tani", "èló"}) {
      const std::vector<Let> ls = lettersOf(lowerLetters(w));
      std::u32string bare;
      for (const Let& l : ls) bare.push_back(l.c);
      r.emplace(bare, ls);
    }
    return r;
  }();
  return m;
}

const char* toneLetters(int t) {
  switch (t) {
    case kTHigh: return "˥";
    case kTLow: return "˩";
    case kTFall: return "˥˩";
    case kTRise: return "˩˥";
    default: return "˧";
  }
}

std::vector<std::string> westAfrican(std::string_view word, Kind kind) {
  std::vector<Let> ls = lettersOf(lowerLetters(word));
  if (kind == Kind::kYoruba) {  // (a word without any mark: a common word's dots and tones)
    bool plain = true;
    std::u32string bare;
    for (const Let& l : ls) bare.push_back(l.c), plain = plain && !l.dot && l.tone == kTNone;
    auto it = yorubaWords().find(bare);
    if (plain && it != yorubaWords().end()) ls = it->second;
  }
  const std::vector<Seg> segs = read(ls, kind);
  std::vector<std::string> out;
  bool stressed = kind == Kind::kYoruba;  // (Yoruba: no stress; the others: on the first syllable)
  for (const Seg& s : segs) {
    std::string t = s.ipa;
    if (s.vowel) {
      if (!stressed) t = "ˈ" + t, stressed = true;
      if (s.nasal) t += "̃";
      if (s.isLong) t += "ː";
      if (kind == Kind::kYoruba) t += toneLetters(s.tone);
    } else {
      if (s.syllabic) t += "̩";
      if (s.isLong) t += t;  // (a long consonant: the reader's two in a row)
    }
    out.push_back(t);
  }
  return out;
}

std::vector<std::string> yoRules(std::string_view word, std::string_view) { return westAfrican(word, Kind::kYoruba); }
std::vector<std::string> bmRules(std::string_view word, std::string_view) { return westAfrican(word, Kind::kBambara); }
std::vector<std::string> woRules(std::string_view word, std::string_view) { return westAfrican(word, Kind::kWolof); }

// ---------------------------------------------------------------------------------------------------------------
// Numbers.

void addWords(const std::string& s, std::vector<std::string>& out) {
  std::istringstream in(s);
  std::string w;
  while (in >> w) out.push_back(w);
}

// Yoruba: the counting numbers to 100 by twenties less and more (21 ọ̀kànlélógún "one on twenty", 25 "five off
// thirty"); above 100 simplified: ọgọ́rùn and the count, ẹgbẹ̀rún (1000), with àti between the parts.
void yoBelow100(unsigned n, std::vector<std::string>& out) {
  static const char* const kUnits[] = {"", "ọ̀kan", "èjì", "ẹ̀ta", "ẹ̀rin", "àrún", "ẹ̀fà", "èje", "ẹ̀jọ", "ẹ̀sán", "ẹ̀wá"};
  static const char* const kTeens[] = {"", "ọ̀kanlá", "èjìlá", "ẹ̀tàlá", "ẹ̀rìnlá"};
  static const char* const kTens[] = {"", "ẹ̀wá", "ogún", "ọgbọ̀n", "ogójì", "àádọ́ta", "ọgọ́ta", "àádọ́rin", "ọgọ́rin",
                                      "àádọ́rùn", "ọgọ́rùn"};
  static const char* const kOn[] = {"", "", "lógún", "lọ́gbọ̀n", "lógójì", "láàádọ́ta", "lọ́gọ́ta", "láàádọ́rin",
                                    "lọ́gọ́rin", "láàádọ́rùn", "lọ́gọ́rùn"};
  static const char* const kStem[] = {"", "ọ̀kàn", "èjì", "ẹ̀tà", "ẹ̀rìn", "ẹ̀ẹ́"};
  if (n <= 10) { out.push_back(kUnits[n]); return; }
  if (n < 15) { out.push_back(kTeens[n - 10]); return; }
  const unsigned t = n / 10, u = n % 10;
  if (u == 0) { out.push_back(kTens[t]); return; }
  if (u < 5) { out.push_back(std::string(kStem[u]) + "lé" + kOn[t]); return; }
  out.push_back(std::string(kStem[10 - u]) + "dín" + kOn[t + 1]);  // (5-9: so many less than the next ten)
}

void yoSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back("òdo"); return; }
  bool joined = false;
  auto part = [&](unsigned long long count, const char* word) {
    if (joined) out.push_back("àti");
    out.push_back(word);
    if (count > 1) yoSpell(count, out);
    joined = true;
  };
  if (n >= 1000000) { part(n / 1000000, "mílíọ̀nù"); n %= 1000000; }
  if (n >= 1000) { part(n / 1000, "ẹgbẹ̀rún"); n %= 1000; }
  if (n > 100) { part(n / 100, "ọgọ́rùn"); n %= 100; }
  if (n) {
    if (joined) out.push_back("àti");
    yoBelow100(static_cast<unsigned>(n), out);
  }
}

// Bambara and Wolof: by tens.
struct Numerals {
  const char* zero;
  const char* units[10];
  const char* tens[10];  // 10-90
  const char* hundred;
  const char* thousand;
  const char* million;
  const char* andWord;
  bool countFirst;  // Wolof: ñaari téeméer (the count, -i, the word); Bambara: kɛmɛ fila
};
const Numerals kBm = {"fu",
                      {"", "kelen", "fila", "saba", "naani", "duuru", "wɔɔrɔ", "wolonwula", "seegin", "kɔnɔntɔn"},
                      {"", "tan", "mugan", "bisaba", "binaani", "biduuru", "biwɔɔrɔ", "biwolonwula", "biseegin",
                       "bikɔnɔntɔn"},
                      "kɛmɛ", "waa", "miliyɔn", "ni", false};
const Numerals kWo = {"tus",
                      {"", "benn", "ñaar", "ñett", "ñeent", "juróom", "juróom benn", "juróom ñaar", "juróom ñett",
                       "juróom ñeent"},
                      {"", "fukk", "ñaar fukk", "fanweer", "ñeent fukk", "juróom fukk", "juróom benn fukk",
                       "juróom ñaar fukk", "juróom ñett fukk", "juróom ñeent fukk"},
                      "téeméer", "junni", "milyoŋ", "ak", true};

void spellBy(const Numerals& N, unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { addWords(N.zero, out); return; }
  bool joined = false;
  auto big = [&](unsigned long long count, const char* word) {
    if (joined) addWords(N.andWord, out);
    if (count == 1) {
      out.push_back(word);
    } else if (N.countFirst) {
      std::vector<std::string> c;
      spellBy(N, count, c);
      c.back() += "i";  // (ñaar -> ñaari téeméer)
      out.insert(out.end(), c.begin(), c.end());
      out.push_back(word);
    } else {
      out.push_back(word);
      spellBy(N, count, out);
    }
    joined = true;
  };
  if (n >= 1000000) { big(n / 1000000, N.million); n %= 1000000; }
  if (n >= 1000) { big(n / 1000, N.thousand); n %= 1000; }
  if (n >= 100) { big(n / 100, N.hundred); n %= 100; }
  if (!n) return;
  if (joined) addWords(N.andWord, out);
  const unsigned t = static_cast<unsigned>(n / 10), u = static_cast<unsigned>(n % 10);
  if (t) addWords(N.tens[t], out);
  if (t && u) addWords(N.andWord, out);
  if (u) addWords(N.units[u], out);
}

void bmSpell(unsigned long long n, std::vector<std::string>& out) { spellBy(kBm, n, out); }
void woSpell(unsigned long long n, std::vector<std::string>& out) { spellBy(kWo, n, out); }

// ---------------------------------------------------------------------------------------------------------------
// Abbreviations, letters, function words, question words, settings.

const char* const kYoAbbrev[][2] = {{"km", "kìlómítà"}, {"kg", "kìlógíráàmù"}, {"min", "ìṣẹ́jú"}, {"h", "wákàtí"}};
const char* const kBmAbbrev[][2] = {{"km", "kilomɛtɛrɛ"}, {"kg", "kilo"}, {"min", "miniti"}, {"h", "lɛrɛ"}};
const char* const kWoAbbrev[][2] = {{"km", "kilomeetar"}, {"kg", "kilo"}, {"min", "simili"}, {"h", "waxtu"}};
const char* const kYoLetters[26] = {"a", "bí", "sí", "dí", "e", "fí", "gí", "hí", "i", "jí", "kí", "lí", "mí", "ní",
                                    "o", "pí", "kú", "rí", "sí", "tí", "u", "fí", "wí", "ẹ́ẹ́sì", "yí", "sẹ́ẹ̀dì"};
const char* const kBmLetters[26] = {"a", "be", "se", "de", "e", "ɛfu", "ge", "asi", "i", "ji", "ka", "ɛli", "ɛmu",
                                    "ɛnu", "o", "pe", "ku", "ɛri", "ɛsi", "te", "u", "ve", "wu", "iksi", "ye", "zɛdi"};
const char* const kWoLetters[26] = {"a", "be", "se", "de", "e", "ef", "je", "aas", "i", "ji", "ka", "el", "em", "en",
                                    "o", "pe", "ku", "er", "es", "te", "u", "we", "wu", "iks", "yeg", "sed"};
const char* const kYoUnstressed[] = {"ni", "ti", "o", "a", "si", "ki", "fi", nullptr};
const char* const kBmUnstressed[] = {"ye", "ka", "ni", "la", "na", "ma", "bɛ", "tɛ", "ko", "o", "i", "a", "n", "u",
                                     "an", "aw", "fɛ", "de", "wa", "k", nullptr};
const char* const kWoUnstressed[] = {"ak", "ci", "bi", "yi", "gi", "la", "na", "ma", "di", "te", "mu", nullptr};
const char* const kYoWh[] = {"kí", "kíni", "níbo", "nígbà", "báwo", "ta", "tani", "èló", "mélòó", "ṣé", nullptr};
const char* const kBmWh[] = {"jɔn", "mun", "min", "tuma", "cogo", nullptr};
const char* const kWoWh[] = {"kan", "lan", "fan", "kañ", "naka", "ñaata", "ana", nullptr};

void westAfricanSetup(Synth& s) {
  s.setSpellingRules(false);  // the rules' phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);
  s.setAspiration(false);  // p t k unaspirated
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);
  s.setFricationGain(kFric);
}

}  // namespace

Language westAfricanLanguage(const char* code) {
  const Kind kind = kindOf(code);
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = kind == Kind::kYoruba ? yoRules : kind == Kind::kWolof ? woRules : bmRules;
  l.sOnset = false;
  l.toneQuestionRise = kind == Kind::kYoruba;  // (no final fall: the tones carry the statement)
  l.spell = kind == Kind::kYoruba ? yoSpell : kind == Kind::kWolof ? woSpell : bmSpell;
  l.decimalWord = kind == Kind::kYoruba ? "pọ́ìntì" : kind == Kind::kWolof ? "fàdd" : "tomi";
  l.decimalSep = kind == Kind::kYoruba ? '.' : ',';
  l.groupSep = kind == Kind::kYoruba ? ',' : ' ';
  l.groupSpace = kind != Kind::kYoruba;
  if (kind == Kind::kYoruba) {
    l.abbrev = kYoAbbrev;
    l.abbrevCount = std::size(kYoAbbrev);
    l.letterNames = kYoLetters;
    l.unstressed = kYoUnstressed;
    l.whFall = kYoWh;
    l.percentWords = "ìdá ọgọ́rùn";
    l.andWord = "àti";
    l.plusWord = "àti";
  } else if (kind == Kind::kWolof) {
    l.abbrev = kWoAbbrev;
    l.abbrevCount = std::size(kWoAbbrev);
    l.letterNames = kWoLetters;
    l.unstressed = kWoUnstressed;
    l.whFall = kWoWh;
    l.percentWords = "ci téeméer";
    l.andWord = "ak";
    l.plusWord = "ak";
  } else {
    l.abbrev = kBmAbbrev;
    l.abbrevCount = std::size(kBmAbbrev);
    l.letterNames = kBmLetters;
    l.unstressed = kBmUnstressed;
    l.whFall = kBmWh;
    l.percentWords = "kɛmɛ la";
    l.andWord = "ni";
    l.plusWord = "ni";
  }
  l.setup = westAfricanSetup;
  return l;
}

}  // namespace puhuja
