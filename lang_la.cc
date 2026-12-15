// Latin for the text reader (langreader.h): pronunciation by the spelling rules (no lexicon), ported from pajupilli's
// singer (src/lyrics.cc, the Latin rules and LatinDiction, 2026-12-08) without its singing parts. pajupilli reads a
// word in the syllables a score writes; here the word is divided first (latinSyllables): a consonant between two
// vowels opens the next syllable, of two or more the last one does, a mute with l or r (b p d t g c f, ch ph th +
// l r) both; x closes the syllable before; ch ph th rh one consonant; the diphthongs ae oe au (eu, ei, ui in a few
// words) one vowel; i before a vowel at a word's start, between vowels or after the prefixes ad con in ob sub ab
// before u the glide j; u after q, after ng before a vowel and in suavis, suadeo, consuetudo the glide.
//   la (the Italian, Roman way: the Liber Usualis' "Rules for the proper pronunciation of liturgical Latin"): e as in
//     "red", o as in "for" (LA_ROMAN_OPEN 0: the closer e o); ae oe e; y i; au, eu one syllable with both vowels;
//     c before e ae oe i y t͡ʃ, cc there t-t͡ʃ, sc there ʃ, xc there k-ʃ; ch k; g before them d͡ʒ; gn ɲ; h silent
//     (k in mihi, nihil); j the glide; s between vowels z (LA_ROMAN_S 0: s); ti before a vowel after a letter but s
//     t x t͡si; th t; ph f; x ks, ex- before a vowel ɡz; z d͡z; qu, ngu with the glide w; doubled consonants long.
//   la-de (the German way, the church choirs' of the German-speaking lands): c before e i y ae oe ts, cc there k-ts,
//     sc s-ts, xc ks-ts; g always hard, gn ɡ-n, ng ŋɡ; ch ç, x after a o u, k at a word's start before a o u l r;
//     h sounded; qu kv; s voiced before a vowel at a word's start, after a vowel and after l m n r; ti before a vowel
//     tsi; x ks; z ts; v v; y ʏ / y; ae ɛ, oe ø; au aʊ̯, eu ɔʏ̯, ei aɪ̯ (in their one syllable); a closing b d g
//     voiceless; the vowels closed in an open syllable and open in a closed one ("Do-mi-nus", "sanc-tus"), non nos
//     vos res spes and the endings -es -os closed, a final e open.
//   la-classical (the restored pronunciation): c g always hard, v w, ae aɪ̯, oe oɪ̯, au aʊ̯, s t always s t, ch ph
//     th as k p t, gn ŋn, h sounded, z z, the vowels as written (their length unknown: the stress tells).
// The stress (all three): a written acute; else the last syllable but one when it is heavy (a diphthong, two
// consonants after its vowel; x z count two), the one before it when it is light: a vowel after its vowel (glo-ri-a,
// fi-li-us; not Ma-ri-a, to-ti-us) or one consonant and a word known to have it short there (Do-mi-nus, spi-ri-tus,
// the endings -ibus -ulus -icus -ilis ...; pajupilli's lists); else the last but one. A stressed vowel in an open
// syllable before the last is long (Language::longStressed, as Italian reads it).
// The sounds: the Italian reader's (la, la-classical) or the German reader's (la-de) settings and strict IPA.
#include <cstring>
#include <string>
#include <vector>

#include "langreader.h"
#include "language.h"
#include "params.h"

namespace puhuja {
namespace {

using U = std::u32string;

enum class Diction { kItalianate, kGerman, kClassical };

bool laVowel(char32_t c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y'; }
bool in(char32_t c, const char* set) { return c && c < 0x80 && std::strchr(set, static_cast<int>(c)) != nullptr; }
bool starts(const U& w, size_t at, const char* t) {
  const size_t n = std::strlen(t);
  if (at + n > w.size()) return false;
  for (size_t k = 0; k < n; ++k)
    if (w[at + k] != static_cast<unsigned char>(t[k])) return false;
  return true;
}
bool laIs(const U& w, std::initializer_list<const char*> ws) {
  for (const char* t : ws)
    if (w.size() == std::strlen(t) && starts(w, 0, t)) return true;
  return false;
}
bool contains(const U& w, const char* t) {
  for (size_t i = 0; i < w.size(); ++i)
    if (starts(w, i, t)) return true;
  return false;
}

struct LatinWord {
  U w;                    // its letters, the ligatures written out, the accents taken off
  std::vector<int> syl;   // each letter's syllable
  std::vector<char> sep;  // a vowel with a diaeresis: not one sound with the vowel before it
  int accent = -1;        // the syllable with a written acute
  int accentAt = -1;      // (its letter)
  int n = 0;
  std::vector<char> gi, gu;  // an i that is the glide j, a u that is a glide (set before the division)
  char32_t at(size_t i) const { return i < w.size() ? w[i] : 0; }
  bool same(size_t i, size_t j) const { return i < w.size() && j < w.size() && syl[i] == syl[j]; }
  bool digraph(size_t i) const {
    return (at(i) == 'a' || at(i) == 'o') && at(i + 1) == 'e' && !sep[i + 1] && same(i, i + 1);
  }
  bool front(size_t i) const { return at(i) == 'e' || at(i) == 'i' || at(i) == 'y' || digraph(i); }
  bool glideU(size_t i) const { return i < w.size() && gu[i]; }
  bool glideI(size_t i) const { return i < w.size() && gi[i]; }
};

// The word's letters (lower case; æ œ written out, the accents off, a diaeresis kept as sep).
LatinWord latinLetters(std::string_view word) {
  LatinWord x;
  for (char32_t c : lowerLetters(word)) {
    auto put = [&](char32_t l, bool sep = false) { x.w.push_back(l); x.sep.push_back(sep); };
    auto acute = [&](char32_t l) { x.accentAt = static_cast<int>(x.w.size()); put(l); };
    switch (c) {
      case 0xe6: put('a'); put('e'); break;
      case 0x1fd: acute('a'); put('e'); break;
      case 0x153: put('o'); put('e'); break;
      case 0xe1: acute('a'); break;
      case 0xe9: acute('e'); break;
      case 0xed: acute('i'); break;
      case 0xf3: acute('o'); break;
      case 0xfa: acute('u'); break;
      case 0xfd: acute('y'); break;
      case 0xe0: case 0xe2: case 0xe3: case 0x101: case 0x103: put('a'); break;
      case 0xe8: case 0xea: case 0x113: case 0x115: put('e'); break;
      case 0xec: case 0xee: case 0x12b: case 0x12d: put('i'); break;
      case 0xf2: case 0xf4: case 0xf5: case 0x14d: case 0x14f: put('o'); break;
      case 0xf9: case 0xfb: case 0x16b: case 0x16d: put('u'); break;
      case 0xe4: put('a', true); break;
      case 0xeb: put('e', true); break;
      case 0xef: put('i', true); break;
      case 0xf6: put('o', true); break;
      case 0xfc: put('u', true); break;
      case 0xff: put('y', true); break;
      case 'w': put('v'); break;
      default: if (c >= 'a' && c <= 'z') put(c); break;
    }
  }
  return x;
}

// The word divided into syllables (see the top): x.syl, x.n, x.accent, the glides.
void latinSyllables(LatinWord& x) {
  const U& w = x.w;
  const size_t m = w.size();
  x.gi.assign(m, 0);
  x.gu.assign(m, 0);
  x.syl.assign(m, 0);
  // (Is-ra-el, Mi-cha-el, Ra-pha-el: two vowels)
  if (m >= 4 && w[m - 3] == 'a' && w[m - 2] == 'e' && w[m - 1] == 'l') x.sep[m - 2] = 1;
  const bool suaGlide = contains(w, "suav") || contains(w, "suad") || contains(w, "suas") || contains(w, "suet") ||
                        contains(w, "suesc");
  for (size_t i = 0; i < m; ++i) {
    const char32_t nx = x.at(i + 1);
    if (w[i] == 'u' && i > 0 && laVowel(nx) && !x.sep[i + 1]) {
      if (w[i - 1] == 'q') x.gu[i] = 1;
      else if (w[i - 1] == 'g' && i >= 2 && w[i - 2] == 'n') x.gu[i] = 1;
      else if (w[i - 1] == 's' && suaGlide && (nx == 'a' || nx == 'e')) x.gu[i] = 1;
    }
    if (w[i] == 'i' && laVowel(nx) && nx != 'i' && !x.sep[i + 1]) {
      bool g = i == 0;
      if (i > 0 && laVowel(w[i - 1]) && !x.gu[i - 1]) g = true;  // (e-ius, cu-ius, al-le-lu-ia, ma-ior)
      for (const char* pre : {"ad", "con", "in", "ob", "sub", "ab"})
        if (nx == 'u' && i == std::strlen(pre) && starts(w, 0, pre)) g = true;  // (ad-iu-va, in-iu-ri-a)
      if (i > 0 && w[i - 1] == 'u' && i >= 2 && w[i - 2] == 'q') g = false;
      x.gi[i] = g;
    }
  }
  // The nuclei: [start, end) of each.
  std::vector<std::pair<size_t, size_t>> nuc;
  for (size_t i = 0; i < m;) {
    if (!laVowel(w[i]) || x.gi[i] || x.gu[i]) { ++i; continue; }
    size_t e = i + 1;
    const char32_t a = w[i], b = x.at(i + 1);
    if (e < m && !x.sep[e] && !x.gi[e] && !x.gu[e]) {
      bool two = false;
      if ((a == 'a' || a == 'o') && b == 'e') two = true;
      else if (a == 'a' && b == 'u') two = true;
      else if (a == 'e' && b == 'u')
        two = laIs(w, {"seu", "ceu", "heu", "neu", "neuter", "neutrum", "neutra"}) ||
              (i == 0 && !(x.at(2) == 'n')) || contains(w, "euch") || contains(w, "euang");
      else if (a == 'e' && b == 'i') two = contains(w, "eleison") || laIs(w, {"dein", "deinde", "hei"});
      else if (a == 'u' && b == 'i') two = laIs(w, {"cui", "huic"});
      if (two) e = i + 2;
    }
    nuc.emplace_back(i, e);
    i = e;
  }
  if (nuc.empty()) { x.n = 1; return; }
  x.n = static_cast<int>(nuc.size());
  // The consonants between nucleus k and k+1: which of them open k+1.
  for (size_t k = 0; k < nuc.size(); ++k) {
    const size_t from = k == 0 ? 0 : nuc[k].first, to = k + 1 < nuc.size() ? nuc[k + 1].first : m;
    for (size_t i = from; i < to; ++i) x.syl[i] = static_cast<int>(k);
    if (k + 1 >= nuc.size()) break;
    // the consonant units after nucleus k (a glide goes with the vowel after it)
    const size_t c0 = nuc[k].second, c1 = nuc[k + 1].first;
    std::vector<size_t> unit;  // each unit's first letter
    for (size_t i = c0; i < c1;) {
      unit.push_back(i);
      if (x.gi[i] || x.gu[i]) { ++i; continue; }
      if (x.at(i + 1) == 'h' && in(w[i], "cptr")) { i += 2; continue; }
      if ((w[i] == 'q' || w[i] == 'g' || w[i] == 's') && i + 1 < c1 && x.gu[i + 1]) { i += 2; continue; }
      ++i;
    }
    // the glide u of a qu / ngu belongs to its consonant's unit, so the units are consonants and the glide i
    size_t open = c1;  // the first letter of syllable k+1
    if (unit.size() == 1) {
      open = w[unit[0]] == 'x' ? c1 : unit[0];
    } else if (unit.size() >= 2) {
      const size_t last = unit.back(), before = unit[unit.size() - 2];
      const bool liquid = (w[last] == 'l' || w[last] == 'r') && (in(w[before], "bpdtgcf"));
      open = liquid ? before : last;
      if (w[open] == 'x') open = c1;
    }
    for (size_t i = open; i < c1; ++i) x.syl[i] = static_cast<int>(k + 1);
  }
  if (x.accentAt >= 0) x.accent = x.syl[static_cast<size_t>(x.accentAt)];
}

// The stressed syllable of a word of three or more (pajupilli's latinStress). nuc: where each syllable's vowel
// begins and ends.
int latinStress(const LatinWord& x, const std::vector<size_t>& nucAt, const std::vector<size_t>& nucEnd) {
  const int n = x.n;
  if (x.accent >= 0) return x.accent;
  if (n <= 2) return 0;
  const U& w = x.w;
  const int pen = n - 2;
  const size_t pv = nucAt[static_cast<size_t>(pen)], pe = nucEnd[static_cast<size_t>(pen)];
  if (pv >= w.size()) return pen;
  // (short there, by the word)
  for (const auto& [t, count] : {std::pair<const char*, int>{"eleison", 4}, {"benedicite", 5}, {"benedic", 3},
                                 {"crederis", 3}, {"subveni", 3}, {"jerusalem", 4}, {"ierusalem", 4},
                                 {"hierusalem", 4}, {"quemadmodum", 4}})
    if (n == count && laIs(w, {t})) return n - 3;
  // (a vowel before a vowel long all the same)
  for (const char* t : {"maria", "sophi", "messia", "elia", "isaia", "jeremia", "ieremia", "zacharia", "tobia", "totius",
                        "illius", "ipsius", "unius", "solius", "diei", "kyrieleison"})
    if (starts(w, 0, t)) return pen;
  if (pe - pv >= 2) return pen;  // (ae, oe, au, eu)
  int cons = 0;
  size_t j = pe;
  for (; j < w.size(); ++j) {
    const char32_t c = w[j];
    if (laVowel(c) && !x.glideU(j) && !x.glideI(j)) break;
    if (x.glideU(j)) continue;                    // (qu: one consonant)
    if (x.glideI(j)) { cons += 2; continue; }     // (e-ius: the j long)
    if (c == 'h') continue;                       // (ch, ph, th one consonant; an h alone none: mi-hi)
    if (c == 'x' || c == 'z') { cons += 2; continue; }
    if ((c == 'l' || c == 'r') && j > pe && std::strchr("bpdtgcf", static_cast<int>(w[j - 1])) && cons == 1) continue;
    ++cons;
  }
  if (j >= w.size()) return pen;
  if (cons >= 2) return pen;
  if (cons == 0) return n - 3;
  const U tail = w.substr(pv);
  bool shortPen = false;
  for (const char* t : {"ibus", "imus", "umus", "ulus", "ulum", "ula", "uli", "ulo", "ulis", "ulos", "ulae", "ulam",
                        "ulas", "icus", "ica", "icum", "icam", "ici", "ico", "icae", "icis", "icos", "icas", "idus",
                        "ida", "idum", "idi", "ido", "idam", "idae", "ilis", "ile", "ili", "ilem", "iter", "itur"})
    shortPen = shortPen || (tail.size() == std::strlen(t) && starts(tail, 0, t));
  if (shortPen)  // (a long i there all the same)
    for (const char* t : {"amic", "inimic", "pudic", "mendic", "benedic", "maledic", "praedic", "dic", "audi", "senti",
                          "dormi", "custodi", "gentil", "civil", "viril", "subtil", "hostil", "ovil", "sedil", "cubil",
                          "largit"})
      if (starts(w, 0, t) && std::strlen(t) + 3 >= w.size()) shortPen = false;
  if (!shortPen)
    for (const char* t :
         {"domin", "homin", "virgin", "nomin", "lumin", "sanguin", "carmin", "termin", "crimin", "semin", "flumin",
          "numin", "ordin", "imagin", "origin", "femin", "germin", "culmin", "spirit", "exercit", "paraclit",
          "unigenit", "genit", "primogenit", "merit", "debit", "dexter", "uter", "viscer", "oper", "muner", "vulner",
          "sider", "sceler", "funer", "gener", "oner", "pauper", "miser", "prosper", "liber", "tener", "asper", "numer",
          "vesper", "lucifer", "iter", "angel", "archangel", "apostol", "diabol", "cherub", "seraph", "martyr", "arbor",
          "tempor", "corpor", "pector", "memor", "anim", "lacrim", "lacrym", "maxim", "optim", "ultim", "proxim",
          "minim", "altissim", "sanctissim", "omnipot", "suscip", "accip", "recip", "excip", "respic", "aspic",
          "despic", "erip", "effic", "perfic", "credid", "tradid", "perdid", "reddid", "sabbat", "simil", "humil",
          "facil", "nobil", "psallit", "plaudit", "tollit", "surgit", "quaerit", "credit", "dicit", "accipit",
          "comedit", "bibit", "currit", "sumit", "catholic", "apostolic", "unic", "cantic", "public", "dominic",
          "angelic", "mirabil", "laudabil", "terribil", "admirabil", "incessabil", "visibil", "amabil", "venerabil",
          "stabil", "trinit", "unit", "verit", "carit", "charit", "bonit", "sanctit", "posit"}) {
      const size_t len = std::strlen(t);
      if (starts(w, 0, t) && pv < len) {  // (the stem's last vowel is this one)
        bool last = true;
        for (size_t q = pe; q < len; ++q) last = last && !laVowel(w[q]);
        if (last) shortPen = true;
      }
    }
  return shortPen ? n - 3 : pen;
}

const char* const kLight[] = {"et", "in", "ad", "de", "ex", "e", "a", "ab", "cum", "per", "pro", "sub", "ut", "sed",
                              "nec", "aut", "vel", "ac", "at", "si", nullptr};

std::vector<std::string> latin(std::string_view word, Diction diction) {
  // LA_ROMAN_OPEN 0: the Italian way's e o closer; LA_ROMAN_S 0: its s between vowels unvoiced; LA_DE_VOICED_S 0:
  // the German way's s never voiced (as in Austria).
  static const bool kRomanOpen = param("LA_ROMAN_OPEN", 1.0f) > 0, kRomanSoftS = param("LA_ROMAN_S", 1.0f) > 0;
  static const bool kDeVoicedS = param("LA_DE_VOICED_S", 1.0f) > 0;
  const bool de = diction == Diction::kGerman, cl = diction == Diction::kClassical, voicedS = de && kDeVoicedS;
  LatinWord x = latinLetters(word);
  if (x.w.empty()) return {};
  latinSyllables(x);
  const U& w = x.w;
  const int n = x.n;
  struct Part { std::vector<std::string> on, nuc, coda; };
  std::vector<Part> part(static_cast<size_t>(n));
  std::vector<size_t> nucAt(static_cast<size_t>(n), w.size()), nucEnd(static_cast<size_t>(n), w.size());
  const bool mihi = starts(w, 0, "mihi") || starts(w, 0, "nihil");
  // A consonant at i: its sounds put to o, the letters it takes returned.
  auto cons = [&](size_t i, bool onset, std::vector<std::string>* o) -> size_t {
    const char32_t c = w[i], prev = i > 0 ? w[i - 1] : 0, nx = x.at(i + 1);
    auto put = [&](std::initializer_list<const char*> ph) { for (const char* p : ph) o->push_back(p); };
    const char* glide = de ? "v" : "w";
    const bool unvoice = de && !onset && !laVowel(nx);  // (German: a closing b d g)
    switch (c) {
      case 'c':
        if (nx == 'h') {
          const char32_t after = x.at(i + 2);
          if (!de) put({"k"});
          else if (i == 0 && !(after == 'e' || after == 'i' || after == 'y')) put({"k"});
          else if (in(prev, "aou")) put({"x"});
          else put({"ç"});
          return 2;
        }
        if (cl) { put({"k"}); return nx == 'c' && x.same(i, i + 1) ? 2 : 1; }
        if (x.front(i + 1)) {
          if (de) put({"t͡s"});
          else if (prev == 's' || prev == 'x') put({"ʃ"});
          else put({"t͡ʃ"});
          return 1;
        }
        if (nx == 'c' && x.front(i + 2)) { put({de ? "k" : "t"}); return 1; }
        put({"k"});
        return nx == 'c' && x.same(i, i + 1) ? 2 : 1;
      case 'q':
        put({"k"});
        if (x.glideU(i + 1)) { put({glide}); return 2; }
        return 1;
      case 'g':
        if (nx == 'n' && cl) { put({"ŋ"}); return 1; }
        if (nx == 'n' && !de) { put({"ɲ"}); return x.same(i, i + 1) ? 2 : 1; }
        if (x.glideU(i + 1)) { put({"ɡ", glide}); return 2; }
        if (!de && !cl && x.front(i + 1)) { put({"d͡ʒ"}); return 1; }
        if (!de && !cl && nx == 'g' && x.front(i + 2)) { put({"d"}); return 1; }
        put({unvoice && !in(nx, "lrn") ? "k" : "ɡ"});
        return nx == 'g' && x.same(i, i + 1) ? 2 : 1;
      case 'h':
        if (in(prev, "cptr") && i > 0) return 1;  // (ch, ph, th, rh across a division)
        if (cl) { if (onset) put({"h"}); }
        else if (!de) { if (mihi && i == 2) put({"k"}); }
        else if (onset) put({"h"});
        return 1;
      case 's': {
        if (!de && !cl && nx == 'c' && x.front(i + 2)) {  // (sc before a front vowel: ʃ, long when divided)
          if (!x.same(i, i + 1)) put({"ʃ"});
          return 1;
        }
        if (x.glideU(i + 1)) { put({"s", glide}); return 2; }
        const bool beforeVowel = laVowel(nx);
        bool z = false;
        if (de) z = voicedS && beforeVowel && (i == 0 || laVowel(prev) || in(prev, "lmnr"));
        else if (!cl) z = kRomanSoftS && beforeVowel && i > 0 && laVowel(prev);
        put({z ? "z" : "s"});
        return nx == 's' && x.same(i, i + 1) ? 2 : 1;
      }
      case 't':
        if (nx == 'h') { put({"t"}); return 2; }
        if (!cl && nx == 'i' && laVowel(x.at(i + 2)) && !x.sep[i + 2] && i > 0 && !in(prev, "stx") &&
            !starts(w, 0, "totius")) {
          if (de) put({"t͡s"});
          else put({"t͡s"});
          return 1;
        }
        put({"t"});
        return nx == 't' && x.same(i, i + 1) ? 2 : 1;
      case 'x':
        if (!de && !cl && nx == 'c' && x.front(i + 2)) { put({"k"}); return 1; }
        if (!de && !cl && i == 1 && w[0] == 'e' && (laVowel(nx) || nx == 'h')) { put({"ɡ", "z"}); return 1; }
        put({"k", "s"});
        return 1;
      case 'z':
        if (de) put({"t͡s"});
        else if (cl) put({"z"});
        else put({"d͡z"});
        return nx == 'z' && x.same(i, i + 1) ? 2 : 1;
      case 'n': {
        if (!de && !cl && prev == 'g' && i > 0 && !x.same(i - 1, i)) { put({"ɲ"}); return 1; }
        const bool hardC = nx == 'c' && (cl || !x.front(i + 2)) && (!de || x.at(i + 2) != 'h');
        const bool hardG = nx == 'g' && (de || cl || !x.front(i + 2));
        put({nx == 'q' || nx == 'x' || hardC || hardG ? "ŋ" : "n"});
        return nx == 'n' && x.same(i, i + 1) ? 2 : 1;
      }
      case 'p':
        if (nx == 'h') { put({cl ? "p" : "f"}); return 2; }
        put({"p"});
        return nx == 'p' && x.same(i, i + 1) ? 2 : 1;
      case 'r':
        put({"r"});
        return (nx == 'h' || nx == 'r') && x.same(i, i + 1) ? 2 : 1;
      case 'b': put({unvoice && !in(nx, "lr") ? "p" : "b"}); return nx == 'b' && x.same(i, i + 1) ? 2 : 1;
      case 'd': put({unvoice && nx != 'r' ? "t" : "d"}); return nx == 'd' && x.same(i, i + 1) ? 2 : 1;
      case 'f': put({"f"}); return nx == 'f' && x.same(i, i + 1) ? 2 : 1;
      case 'j': put({"j"}); return 1;
      case 'k': put({"k"}); return 1;
      case 'l': put({"l"}); return nx == 'l' && x.same(i, i + 1) ? 2 : 1;
      case 'm': put({"m"}); return nx == 'm' && x.same(i, i + 1) ? 2 : 1;
      case 'v': put({cl ? "w" : "v"}); return 1;
      default: return 1;
    }
  };
  // German: whether the vowel ending before j stands in a closed syllable.
  auto closed = [&](size_t j) {
    const char32_t c1 = x.at(j), c2 = x.at(j + 1), c3 = x.at(j + 2);
    if (!c1 || laVowel(c1)) return false;
    if (c1 == 'x' || c1 == 'z') return true;
    if (!c2) return true;
    if (c1 == 'h') return false;
    if (laVowel(c2)) return false;
    if (c2 == 'h' && in(c1, "cptr")) return !(c3 && laVowel(c3)) && !(c3 && in(c3, "lr"));
    if (in(c1, "bpdtgcf") && in(c2, "lr") && laVowel(c3)) return false;
    return true;
  };
  auto vowel = [&](char32_t c, bool shut) -> const char* {
    if (cl) {
      switch (c) {
        case 'a': return "a";
        case 'e': return "e";
        case 'o': return "o";
        case 'u': return "u";
        case 'y': return "y";
        default: return "i";
      }
    }
    if (!de) {
      switch (c) {
        case 'a': return "a";
        case 'e': return kRomanOpen ? "ɛ" : "e";
        case 'o': return kRomanOpen ? "ɔ" : "o";
        case 'u': return "u";
        default: return "i";
      }
    }
    switch (c) {
      case 'a': return "a";
      case 'e': return shut ? "ɛ" : "e";
      case 'o': return shut ? "ɔ" : "o";
      case 'u': return shut ? "ʊ" : "u";
      case 'y': return shut ? "ʏ" : "y";
      default: return shut ? "ɪ" : "i";
    }
  };
  const bool longOne = n == 1 && laIs(w, {"non", "nos", "vos", "res", "spes"});
  size_t i = 0;
  for (int k = 0; k < n; ++k) {
    Part& p = part[static_cast<size_t>(k)];
    size_t e = i;
    while (e < w.size() && x.syl[e] == k) ++e;
    while (i < e && (!laVowel(w[i]) || x.glideU(i) || x.glideI(i))) {
      if (x.glideI(i)) { p.on.push_back("j"); ++i; }
      else if (laVowel(w[i])) ++i;  // (a glide u its consonant took)
      else i += cons(i, true, &p.on);
    }
    if (i >= e) { p.nuc.push_back("ə"); i = e; continue; }  // (no vowel written: the neutral one)
    nucAt[static_cast<size_t>(k)] = i;
    const char32_t a = w[i], b = i + 1 < e && laVowel(w[i + 1]) && !x.sep[i + 1] && !x.glideI(i + 1) ? w[i + 1] : 0;
    const size_t len = b ? 2 : 1;
    if (x.digraph(i)) {
      if (cl) p.nuc = {a == 'a' ? "a" : "o", "i̯"};  // (ae ai̯, oe oi̯)
      else p.nuc.push_back(a == 'a' ? (de ? "ɛ" : vowel('e', false)) : (de ? "ø" : vowel('e', false)));
    } else if (a == 'a' && b == 'u') {
      p.nuc = {"a", de ? "ʊ̯" : "u̯"};
    } else if (a == 'e' && b == 'u') {
      if (de) p.nuc = {"ɔ", "ʏ̯"};
      else p.nuc = {vowel('e', false), "u̯"};
    } else if (a == 'e' && b == 'i') {
      if (de) p.nuc = {"a", "ɪ̯"};
      else p.nuc = {vowel('e', false), "i̯"};
    } else if (a == 'u' && b == 'i') {
      p.nuc = {"u", "i̯"};
    } else {
      size_t end = i + len;
      while (end < e && laVowel(w[end])) ++end;
      bool shut = closed(end);
      if (de && !b) {
        if (longOne) shut = false;
        if (n > 1 && k + 1 == n && end + 1 == w.size() && w[end] == 's' && (a == 'e' || a == 'o')) shut = false;
        if (n > 1 && k + 1 == n && end == w.size() && a == 'e') shut = true;  // (a final e)
      }
      p.nuc.push_back(vowel(a, shut));
      if (b) p.nuc.push_back(vowel(b, shut));
    }
    i += len;
    while (i < e && laVowel(w[i]) && !x.glideI(i)) ++i;
    nucEnd[static_cast<size_t>(k)] = i;
    while (i < e) {
      if (laVowel(w[i])) ++i;
      else i += cons(i, false, &p.coda);
    }
    i = e;
  }
  const int stress = latinStress(x, nucAt, nucEnd);
  std::vector<std::string> out;
  for (int k = 0; k < n; ++k) {
    const Part& p = part[static_cast<size_t>(k)];
    out.insert(out.end(), p.on.begin(), p.on.end());
    for (size_t q = 0; q < p.nuc.size(); ++q) out.push_back((q == 0 && k == stress ? "ˈ" : "") + p.nuc[q]);
    out.insert(out.end(), p.coda.begin(), p.coda.end());
  }
  return out;
}

std::vector<std::string> laItalianate(std::string_view word, std::string_view) { return latin(word, Diction::kItalianate); }
std::vector<std::string> laGerman(std::string_view word, std::string_view) { return latin(word, Diction::kGerman); }
std::vector<std::string> laClassical(std::string_view word, std::string_view) { return latin(word, Diction::kClassical); }

// ---------------------------------------------------------------------------------------------------------------
// Numbers.

const char* const kUnits[20] = {"nihil", "unus", "duo", "tres", "quattuor", "quinque", "sex", "septem", "octo",
                                "novem", "decem", "undecim", "duodecim", "tredecim", "quattuordecim", "quindecim",
                                "sedecim", "septendecim", "duodeviginti", "undeviginti"};
const char* const kTens[10] = {"", "", "viginti", "triginta", "quadraginta", "quinquaginta", "sexaginta",
                               "septuaginta", "octoginta", "nonaginta"};
const char* const kHundreds[10] = {"", "centum", "ducenti", "trecenti", "quadringenti", "quingenti", "sescenti",
                                   "septingenti", "octingenti", "nongenti"};

void below1000(unsigned n, std::vector<std::string>& out) {
  const unsigned h = n / 100, r = n % 100;
  if (h) out.push_back(kHundreds[h]);
  if (!r) return;
  if (r < 20) out.push_back(kUnits[r]);
  else {
    out.push_back(kTens[r / 10]);
    if (r % 10) out.push_back(kUnits[r % 10]);
  }
}

void laSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back("nihil"); return; }
  if (n >= 1000000) {
    const unsigned long long m = n / 1000000;
    if (m == 1) out.push_back("unus");
    else laSpell(m, out);
    out.push_back(m == 1 ? "millio" : "milliones");
    n %= 1000000;
    if (!n) return;
  }
  if (n >= 1000) {
    const unsigned k = static_cast<unsigned>(n / 1000);
    if (k > 1) below1000(k, out);
    out.push_back(k == 1 ? "mille" : "milia");
    n %= 1000;
    if (!n) return;
  }
  below1000(static_cast<unsigned>(n), out);
}

// ---------------------------------------------------------------------------------------------------------------
// Abbreviations, letters, question words, settings.

const char* const kAbbrev[][2] = {{"etc", "et cetera"}, {"cf", "confer"}, {"viz", "videlicet"}, {"ca", "circa"},
                                  {"op", "opus"}, {"sc", "scilicet"}, {"ps", "post scriptum"}};
const char* const kMultiAbbrev[][2] = {{"a.d.", "anno domini"}, {"i.e.", "id est"}, {"e.g.", "exempli gratia"},
                                       {"a.c.", "ante christum"}, {"p.s.", "post scriptum"}, {"n.b.", "nota bene"}};
const char* const kLetterNames[26] = {"a", "be", "ce", "de", "e", "ef", "ge", "ha", "i", "iota", "ka", "el", "em",
                                      "en", "o", "pe", "qu", "er", "es", "te", "u", "ve", "ve", "ix", "ypsilon",
                                      "zeta"};
const char* const kWh[] = {"quis", "quid", "ubi", "quando", "cur", "quomodo", "quare", "unde", "quo", "qualis",
                           "quantus", "quanta", "quantum", "quot", "quem", "quae", "quam", nullptr};

void setupAs(Synth& s, const char* code) {
  if (const Language* l = findLanguage(code)) l->setup(s);
}
void laItSetup(Synth& s) { setupAs(s, "it"); }
void laDeSetup(Synth& s) { setupAs(s, "de"); }

}  // namespace

Language latinLanguage(const char* code, int diction) {
  const Diction d = diction == 1 ? Diction::kGerman : diction == 2 ? Diction::kClassical : Diction::kItalianate;
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = d == Diction::kGerman ? laGerman : d == Diction::kClassical ? laClassical : laItalianate;
  l.sOnset = true;  // (s + consonant may open the stressed syllable: ˈspiritus, not sˈpiritus)
  l.longStressed = true;
  l.spell = laSpell;
  l.decimalWord = "punctum";
  l.decimalSep = '.';
  l.groupSep = ',';
  l.abbrev = kAbbrev;
  l.abbrevCount = sizeof(kAbbrev) / sizeof(kAbbrev[0]);
  l.multiAbbrev = kMultiAbbrev;
  l.multiAbbrevCount = sizeof(kMultiAbbrev) / sizeof(kMultiAbbrev[0]);
  l.letterNames = kLetterNames;
  l.unstressed = kLight;
  l.whFall = kWh;
  l.setup = d == Diction::kGerman ? laDeSetup : laItSetup;
  l.glottalOnset = d == Diction::kGerman;
  l.germanSounds = d == Diction::kGerman;  // (t͡s said as t + s, DE_TS_SPLIT)
  l.stressMonosyllables = d == Diction::kGerman;
  l.percentWords = "per centum";
  l.andWord = "et";
  l.plusWord = "plus";
  return l;
}

}  // namespace puhuja
