// Hindi for the text reader (langreader.h): pronunciation by Devanagari's letters, IAST, and the loose romanisation
// of everyday writing, ported from pajupilli's singer (src/lyrics_hindi.cc, 2026-12-08) without its singing parts
// (syllables on notes, sargam and tarana, the language's guess).
//   Scripts: Devanagari (the inherent a, the matras, the virama, anusvara and chandrabindu, the nukta letters);
//     IAST (ā ī ū ṛ ṅ ñ ṭ ḍ ṇ ś ṣ ṃ: "c" is च, "ch" छ; a word with one of these letters); and the loose romanisation
//     ("ch" is च, "chh" छ, "sh", "aa" "ee" "oo"; a word's last "a" and "i" long), with a list of common words whose
//     vowel lengths, nasal vowels and retroflexes the loose spelling does not show.
//   Schwa deletion (Devanagari): the inherent a is the neutral vowel [ə]; a word's last one is not said after a
//     consonant when the word has another vowel ("राम" raːm), and V C ə C V loses it inside a word ("सुनता" sʊntaː).
//   The stops four ways (p pʰ b bʱ, and so the others): the unaspirated ones without a breath puff; an aspirated one
//     is the stop and a short h after it (LINE_ASP_MS), a voiced one's breathy release the same after the voice
//     (LINE_MURMUR_MS): the voice has no breathy-voiced closure of its own.
//   Dental t̪ d̪: the tongue's tip at the teeth (LINE_DENTAL_X). Retroflex ʈ ɖ ɳ and the flap ɽ (ड़): the closure
//     behind the ridge (LINE_RETRO_X) with part of the English r's curled tongue (LINE_RETRO_MIX). ṣ as ʃ (as Hindi
//     says it). r one tap. v the lips' approximant ʋ. c j the affricates ʧ ʤ.
//   A nasal vowel (chandrabindu, an anusvara before no stop, the loose "main", "nahin", "haan"): the velum open
//     through the vowel; an anusvara before a stop is the stop's own nasal.
//   The vowels: i ɪ, u ʊ, aa aː, ii iː, uu uː (HI_LONG 0: without ː), e, o, ai ɛ, au ɔ, the inherent a ʌ (HI_SCHWA;
//     the dictionary words 15.8 % with ə, 24.0 % with ʌ, 22.5 % with ɐ; with ʌ and short aa ii uu 20.0 %).
//   Stress: the word's first long vowel, else its first vowel.
// The sounds: strict IPA; ʈ ɖ ɳ ɽ ʰ ʱ t̪ d̪ are puhuja.cc's rows for this language.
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

bool devanagari(char32_t c) { return c >= 0x900 && c <= 0x97f; }

// IAST's letters beyond Latin-1, lower case.
constexpr char32_t kAa = 0x101, kIi = 0x12b, kUu = 0x16b, kRi = 0x1e5b, kNg = 0x1e45, kTt = 0x1e6d, kDd = 0x1e0d,
                   kNn = 0x1e47, kSh = 0x15b, kSs = 0x1e63, kMm = 0x1e43, kMdot = 0x1e41, kHh = 0x1e25, kNy = 0xf1,
                   kEe = 0x113, kOo = 0x14d;

bool iastOnly(char32_t c) {
  return c == kRi || c == kNg || c == kTt || c == kDd || c == kNn || c == kSs || c == kMm || c == kMdot || c == kHh;
}
bool iastLetter(char32_t c) { return iastOnly(c) || c == kSh || c == kAa || c == kIi || c == kUu || c == kEe || c == kOo; }

// A sound as read: a consonant ("k", "kh", "T" ...) or a vowel ("a" the inherent one, "aa", "i", "ii", "u", "uu",
// "e", "ai", "o", "au").
struct Tok {
  std::string c;
  bool vowel = false;
  bool inherent = false;  // (Devanagari's unwritten a)
  bool nasal = false;     // (a vowel under anusvara or chandrabindu)
  bool bindu = false;     // (the chandrabindu: the vowel nasal before a stop too)
};

bool isVowelCode(const std::string& c) {
  static const std::set<std::string> v = {"a", "aa", "i", "ii", "u", "uu", "e", "ai", "o", "au"};
  return v.count(c) > 0;
}
Tok cons(const char* c) { return Tok{c, false, false, false}; }
Tok vow(const char* c, bool inherent = false) { return Tok{c, true, inherent, false}; }

// --- Devanagari.
std::vector<Tok> readDeva(const U& s) {
  static const char* kCons[] = {"k", "kh", "g", "gh", "ng", "c", "ch", "j", "jh", "ny", "T", "Th", "D",
                                "Dh", "N", "t", "th", "d", "dh", "n", "n", "p", "ph", "b", "bh", "m",
                                "y", "r", "r", "l", "l", "l", "v", "sh", "Sh", "s", "h"};  // (0x915 .. 0x939)
  static const char* kNukta[] = {"q", "x", "G", "z", "R", "Rh", "f", "y"};                  // (0x958 .. 0x95f)
  std::vector<Tok> out;
  bool pending = false;  // (a consonant's inherent a not yet written or cancelled)
  auto settle = [&]() {
    if (pending) out.push_back(vow("a", true));
    pending = false;
  };
  for (char32_t c : s) {
    if (c >= 0x915 && c <= 0x939) { settle(); out.push_back(cons(kCons[c - 0x915])); pending = true; continue; }
    if (c >= 0x958 && c <= 0x95f) { settle(); out.push_back(cons(kNukta[c - 0x958])); pending = true; continue; }
    if (c == 0x93c) {  // (the nukta under the consonant before)
      if (!out.empty() && !out.back().vowel) {
        std::string& k = out.back().c;
        k = k == "k" ? "q" : k == "kh" ? "x" : k == "g" ? "G" : k == "j" ? "z" : k == "D" ? "R" : k == "Dh" ? "Rh"
          : k == "ph" ? "f" : k;
      }
      continue;
    }
    if (c == 0x94d) { pending = false; continue; }  // (the virama)
    const char* v = nullptr;
    bool matra = false;
    switch (c) {
      case 0x905: v = "a"; break;
      case 0x906: v = "aa"; break;
      case 0x907: v = "i"; break;
      case 0x908: v = "ii"; break;
      case 0x909: v = "u"; break;
      case 0x90a: v = "uu"; break;
      case 0x90d: case 0x90e: case 0x90f: v = "e"; break;
      case 0x910: v = "ai"; break;
      case 0x911: v = "au"; break;  // (ऑ: the English loans' ɔ)
      case 0x912: case 0x913: v = "o"; break;
      case 0x914: v = "au"; break;
      case 0x93e: v = "aa", matra = true; break;
      case 0x93f: v = "i", matra = true; break;
      case 0x940: v = "ii", matra = true; break;
      case 0x941: v = "u", matra = true; break;
      case 0x942: v = "uu", matra = true; break;
      case 0x945: case 0x946: case 0x947: v = "e", matra = true; break;
      case 0x948: v = "ai", matra = true; break;
      case 0x949: v = "au", matra = true; break;  // (ॉ: ɔ)
      case 0x94a: case 0x94b: v = "o", matra = true; break;
      case 0x94c: v = "au", matra = true; break;
      default: break;
    }
    if (v) {
      if (matra) pending = false;
      else settle();
      out.push_back(vow(v));
      continue;
    }
    if (c == 0x90b) { settle(); out.push_back(cons("r")); out.push_back(vow("i")); continue; }  // (ऋ: ri)
    if (c == 0x943) { pending = false; out.push_back(cons("r")); out.push_back(vow("i")); continue; }
    if (c == 0x901 || c == 0x902 || c == 0x900) {  // (chandrabindu, anusvara: on the vowel before)
      settle();
      if (!out.empty() && out.back().vowel) out.back().nasal = true, out.back().bindu = c == 0x901;
      continue;
    }
    // (the visarga, the avagraha: not said)
  }
  settle();
  // (ज्ञ: g y, as Hindi says it)
  for (size_t q = 0; q + 1 < out.size(); ++q)
    if (out[q].c == "j" && out[q + 1].c == "ny") out[q].c = "g", out[q + 1].c = "y";
  return out;
}

// --- The Roman letters. iast: IAST as written ("c" च, "ch" छ, "a" always the short one); else the loose kind
// ("ch" च, "chh" छ, "sh", doubled vowels long).
std::vector<Tok> readRoman(const U& s, bool iast) {
  std::vector<Tok> out;
  auto at = [&](size_t i) -> char32_t { return i < s.size() ? s[i] : 0; };
  auto isV = [](char32_t c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == kAa || c == kIi || c == kUu || c == kEe ||
           c == kOo;
  };
  for (size_t i = 0; i < s.size();) {
    const char32_t c = s[i], d = at(i + 1), e = at(i + 2);
    auto take = [&](Tok t, size_t n) { out.push_back(std::move(t)); i += n; };
    if (c == 0x303 || c == 0x310 || c == '~') { if (!out.empty() && out.back().vowel) out.back().nasal = true; ++i; continue; }
    if (c == kMm || c == kMdot) { if (!out.empty() && out.back().vowel) out.back().nasal = true; ++i; continue; }
    if (c == kHh) { ++i; continue; }  // (the visarga)
    if (c == kAa || (c == 'a' && d == 'a')) { take(vow("aa"), c == kAa ? 1 : 2); continue; }
    if (c == 'a' && d == 'i') { take(vow("ai"), 2); continue; }
    if (c == 'a' && d == 'u') { take(vow("au"), 2); continue; }
    if (!iast && c == 'o' && d == 'u') { take(vow("au"), 2); continue; }
    if (c == kIi || (c == 'e' && d == 'e') || (c == 'i' && d == 'i')) { take(vow("ii"), c == kIi ? 1 : 2); continue; }
    if (c == kUu || (c == 'o' && d == 'o') || (c == 'u' && d == 'u')) { take(vow("uu"), c == kUu ? 1 : 2); continue; }
    if (c == 'a') { take(vow("a"), 1); continue; }
    if (c == 'i') { take(vow("i"), 1); continue; }
    if (c == 'u') { take(vow("u"), 1); continue; }
    if (c == 'e' || c == kEe) { take(vow("e"), 1); continue; }
    if (c == 'o' || c == kOo) { take(vow("o"), 1); continue; }
    if (c == kRi) {  // (IAST's vowel ṛ; before a vowel the flap of ड़)
      if (isV(d)) { take(cons("R"), 1); continue; }
      if (d == 'h' && isV(e)) { take(cons("Rh"), 2); continue; }
      out.push_back(cons("r"));
      out.push_back(vow("i"));
      ++i;
      continue;
    }
    if (c == 'c' && d == 'h' && e == 'h') { take(cons("ch"), 3); continue; }
    if (c == 'c' && d == 'h') { take(cons(iast ? "ch" : "c"), 2); continue; }
    if (c == 'c') { take(cons(iast ? "c" : "k"), 1); continue; }
    if (c == 'k' && d == 'h') { take(cons("kh"), 2); continue; }
    if (c == 'g' && d == 'h') { take(cons("gh"), 2); continue; }
    if (c == 'j' && d == 'h') { take(cons("jh"), 2); continue; }
    if (c == 'j' && d == kNy) { out.push_back(cons("g")); out.push_back(cons("y")); i += 2; continue; }  // (jñ: gy)
    if (c == kTt && d == 'h') { take(cons("Th"), 2); continue; }
    if (c == kDd && d == 'h') { take(cons("Dh"), 2); continue; }
    if (c == kTt) { take(cons("T"), 1); continue; }
    if (c == kDd) { take(cons("D"), 1); continue; }
    if (c == kNn) { take(cons("N"), 1); continue; }
    if (c == kNg) { take(cons("ng"), 1); continue; }
    if (c == kNy) { take(cons("ny"), 1); continue; }
    if (c == kSh) { take(cons("sh"), 1); continue; }
    if (c == kSs) { take(cons("Sh"), 1); continue; }
    if (c == 's' && d == 'h') { take(cons("sh"), 2); continue; }
    if (c == 't' && d == 'h') { take(cons("th"), 2); continue; }
    if (c == 'd' && d == 'h') { take(cons("dh"), 2); continue; }
    if (c == 'p' && d == 'h') { take(cons("ph"), 2); continue; }
    if (c == 'b' && d == 'h') { take(cons("bh"), 2); continue; }
    if (c == 'n' && d == 'g' && !isV(e) && e != 'h') { take(cons("ng"), 2); continue; }  // ("rang": ŋ)
    const char* one = nullptr;
    switch (c) {
      case 'k': one = "k"; break;   case 'g': one = "g"; break;   case 'j': one = "j"; break;
      case 't': one = "t"; break;   case 'd': one = "d"; break;   case 'n': one = "n"; break;
      case 'p': one = "p"; break;   case 'b': one = "b"; break;   case 'm': one = "m"; break;
      case 'y': one = "y"; break;   case 'r': one = "r"; break;   case 'l': one = "l"; break;
      case 'v': case 'w': one = "v"; break;
      case 's': one = "s"; break;   case 'h': one = "h"; break;   case 'q': one = "q"; break;
      case 'x': one = "x"; break;   case 'z': one = "z"; break;   case 'f': one = "f"; break;
      default: break;
    }
    if (one) { take(cons(one), 1); continue; }
    ++i;  // (an apostrophe, anything else)
  }
  return out;
}

// Common words whose loose spelling hides a vowel's length, a nasal vowel or a retroflex (pajupilli's song words and
// everyday ones): the word, its sounds in this file's code ("~": the vowel nasal).
const std::map<std::string, const char*>& lexicon() {
  static const std::map<std::string, const char*> m = {
      {"ram", "r aa m"}, {"rama", "r aa m a"}, {"raja", "r aa j aa"}, {"raghupati", "r a gh u p a t i"},
      {"sita", "s ii t aa"}, {"patit", "p a t i t"}, {"pavan", "p aa v a n"}, {"bhaj", "bh a j"},
      {"pyare", "p y aa r e"}, {"tu", "t uu"}, {"ishwar", "ii sh v a r"}, {"allah", "a l l aa h"},
      {"tero", "t e r o"}, {"nam", "n aa m"}, {"naam", "n aa m"}, {"sab", "s a b"}, {"bhagwan", "bh a g v aa n"},
      {"piya", "p i y aa"}, {"bin", "b i n"}, {"bina", "b i n aa"}, {"sakhi", "s a kh ii"}, {"kal", "k a l"},
      {"na", "n a"}, {"mohe", "m o h e"}, {"pal", "p a l"}, {"din", "d i n"}, {"jab", "j a b"}, {"tab", "t a b"},
      {"hari", "h a r i"}, {"krishna", "k r i Sh N a"}, {"shyam", "sh y aa m"}, {"radha", "r aa dh aa"},
      {"tum", "t u m"}, {"main", "m ai~"}, {"mein", "m e~"}, {"men", "m e~"}, {"nahin", "n a h ii~"},
      {"nahi", "n a h ii~"}, {"nahee", "n a h ii~"}, {"haan", "h aa~"}, {"han", "h aa~"}, {"hain", "h ai~"},
      {"hoon", "h uu~"}, {"hun", "h uu~"}, {"hu", "h uu~"}, {"kyun", "k y uu~"}, {"kyon", "k y o~"},
      {"man", "m a n"}, {"prabhu", "p r a bh u"}, {"guru", "g u r u"}, {"ka", "k aa"}, {"ki", "k ii"},
      {"ke", "k e"}, {"ko", "k o"}, {"se", "s e"}, {"ne", "n e"}, {"par", "p a r"}, {"pe", "p e"},
      {"hai", "h ai"}, {"ho", "h o"}, {"tha", "th aa"}, {"thi", "th ii"}, {"the", "th e"}, {"to", "t o"},
      {"bhi", "bh ii"}, {"hi", "h ii"}, {"aur", "au r"}, {"ya", "y aa"}, {"kya", "k y aa"}, {"aap", "aa p"},
      {"ap", "aa p"}, {"hum", "h a m"}, {"ham", "h a m"}, {"yeh", "y e"}, {"ye", "y e"}, {"woh", "v o"},
      {"wo", "v o"}, {"vo", "v o"}, {"accha", "a c ch aa"}, {"acha", "a c ch aa"}, {"achha", "a c ch aa"},
      {"bahut", "b a h u t"}, {"kaise", "k ai s e"}, {"theek", "T ii k"}, {"thik", "T ii k"}, {"ghar", "gh a r"},
      {"pyar", "p y aa r"}, {"pyaar", "p y aa r"}, {"dil", "d i l"}, {"dost", "d o s t"}, {"kaam", "k aa m"},
      {"kam", "k aa m"}, {"log", "l o g"}, {"aaj", "aa j"}, {"aj", "aa j"}, {"abhi", "a bh ii"},
      {"sirf", "s i r f"}, {"mera", "m e r aa"}, {"meri", "m e r ii"}, {"mere", "m e r e"}, {"tera", "t e r aa"},
      {"teri", "t e r ii"}, {"tere", "t e r e"}, {"mujhe", "m u jh e"}, {"tujhe", "t u jh e"},
      {"tumhe", "t u m h e~"}, {"tumhen", "t u m h e~"}, {"kuch", "k u ch"}, {"kuchh", "k u ch"},
      {"koi", "k o ii"}, {"kaun", "k au n"}, {"kahan", "k a h aa~"}, {"kab", "k a b"}, {"kitna", "k i t n aa"},
      {"chalo", "c a l o"}, {"dekho", "d e kh o"}, {"suno", "s u n o"}, {"pani", "p aa n ii"},
      {"paani", "p aa n ii"}, {"rang", "r a ng"}, {"namaste", "n a m a s t e"}, {"dhanyavad", "dh a n y a v aa d"},
      {"shukriya", "sh u k r i y aa"}, {"bharat", "bh aa r a t"}, {"hindi", "h i n d ii"},
      {"hindustan", "h i n d u s t aa n"}, {"duniya", "d u n i y aa"}, {"zindagi", "z i n d a g ii"},
      {"bhai", "bh aa ii"}, {"behen", "b a h a n"}, {"maa", "m aa~"}, {"pita", "p i t aa"}, {"beta", "b e T aa"},
      {"beti", "b e T ii"}, {"ladka", "l a R k aa"}, {"ladki", "l a R k ii"}, {"bada", "b a D aa"},
      {"badi", "b a D ii"}, {"chhota", "ch o T aa"}, {"chota", "ch o T aa"}, {"thoda", "th o D aa"},
      {"paisa", "p ai s aa"}, {"paise", "p ai s e"}, {"samay", "s a m a y"}, {"waqt", "v a q t"},
      {"saal", "s aa l"}, {"raat", "r aa t"}, {"subah", "s u b a h"}, {"shaam", "sh aa m"}, {"khana", "kh aa n aa"},
      {"jana", "j aa n aa"}, {"aana", "aa n aa"}, {"karna", "k a r n aa"}, {"hona", "h o n aa"},
  };
  return m;
}

std::vector<Tok> coded(const char* code) {
  std::vector<Tok> out;
  std::string cur;
  auto flush = [&]() {
    if (cur.empty()) return;
    Tok t;
    if (cur.back() == '~') { t.nasal = true; cur.pop_back(); }
    t.c = cur;
    t.vowel = isVowelCode(cur);
    out.push_back(t);
    cur.clear();
  };
  for (const char* p = code; *p; ++p) {
    if (*p == ' ') flush();
    else cur.push_back(*p);
  }
  flush();
  return out;
}

std::string ascii(const U& u) {
  std::string s;
  for (char32_t c : u) s.push_back(c < 0x80 ? static_cast<char>(c) : '?');
  return s;
}

// A word's sounds in this file's code: by its script, the inherent a dropped where speech drops it, an anusvara
// before a stop as its nasal.
std::vector<Tok> readWord(std::string_view word) {
  U letters;
  bool deva = false, iast = false;
  for (char32_t c : lowerLetters(word)) {
    if (devanagari(c)) deva = true;
    if (iastLetter(c)) iast = true;
    if (c == '\'' || c == 0x2019 || c == '-') continue;
    letters.push_back(c);
  }
  std::vector<Tok> x;
  if (deva) {
    x = readDeva(letters);
    int vowels = 0;
    for (const Tok& y : x) vowels += y.vowel;
    // (the last inherent a after a consonant, when the word has another vowel; keep if nasalized)
    if (vowels >= 2 && !x.empty() && x.back().vowel && x.back().inherent && !x.back().nasal && x.size() >= 2 && !x[x.size() - 2].vowel) {
      x.pop_back();
      --vowels;
    }
    // (V C ə C V: the ə not said; keep if nasalized)
    for (size_t q = x.size(); q-- > 2 && vowels >= 3;) {
      if (!(x[q].vowel && x[q].inherent && !x[q].nasal)) continue;
      if (q + 2 < x.size() && !x[q + 1].vowel && x[q + 2].vowel && !x[q - 1].vowel && x[q - 2].vowel) {
        x.erase(x.begin() + static_cast<long>(q));
        --vowels;
      }
    }
  } else if (iast) {
    x = readRoman(letters, true);
    // (Hindi says a Sanskrit word's last a as it drops the inherent one)
    int vowels = 0;
    for (const Tok& y : x) vowels += y.vowel;
    if (vowels >= 2 && x.size() >= 2 && x.back().c == "a" && !x[x.size() - 2].vowel) x.pop_back();
  } else {
    const auto it = lexicon().find(ascii(letters));
    if (it != lexicon().end()) return coded(it->second);
    x = readRoman(letters, false);
    // (the loose spelling: a word's last "a" and "i" are long ones; a doubled consonant one long one)
    if (x.size() >= 2 && x.back().vowel && !x[x.size() - 2].vowel) {
      if (x.back().c == "a") x.back().c = "aa";
      else if (x.back().c == "i") x.back().c = "ii";
    }
  }
  // (an anusvara before a stop is the stop's own nasal)
  for (size_t q = 0; q + 1 < x.size(); ++q) {
    if (!x[q].vowel || !x[q].nasal || x[q].bindu || x[q + 1].vowel) continue;
    const std::string& n = x[q + 1].c;
    const char* nasal = n == "k" || n == "kh" || n == "g" || n == "gh" ? "ng"
                      : n == "c" || n == "ch" || n == "j" || n == "jh" ? "ny"
                      : n == "T" || n == "Th" || n == "D" || n == "Dh" ? "N"
                      : n == "t" || n == "th" || n == "d" || n == "dh" ? "n"
                      : n == "p" || n == "ph" || n == "b" || n == "bh" ? "m"
                                                                       : nullptr;
    if (!nasal) continue;
    x[q].nasal = false;
    x.insert(x.begin() + static_cast<long>(q) + 1, cons(nasal));
  }
  return x;
}

const char* consIpa(const std::string& c) {
  static const std::map<std::string, const char*> m = {
      {"k", "k"}, {"kh", "kʰ"}, {"g", "ɡ"}, {"gh", "ɡʱ"}, {"ng", "ŋ"}, {"c", "ʧ"}, {"ch", "ʧʰ"}, {"j", "ʤ"},
      {"jh", "ʤʱ"}, {"ny", "ɲ"}, {"T", "ʈ"}, {"Th", "ʈʰ"}, {"D", "ɖ"}, {"Dh", "ɖʱ"}, {"N", "ɳ"}, {"t", "t̪"},
      {"th", "t̪ʰ"}, {"d", "d̪"}, {"dh", "d̪ʱ"}, {"n", "n"}, {"p", "p"}, {"ph", "pʰ"}, {"b", "b"}, {"bh", "bʱ"},
      {"m", "m"}, {"y", "j"}, {"r", "ɾ"}, {"l", "l"}, {"v", "ʋ"}, {"sh", "ʃ"}, {"Sh", "ʃ"}, {"s", "s"},
      {"h", "h"}, {"R", "ɽ"}, {"Rh", "ɽʱ"}, {"q", "k"}, {"x", "x"}, {"G", "ɡ"}, {"z", "z"}, {"f", "f"},
  };
  const auto it = m.find(c);
  return it == m.end() ? "" : it->second;
}

const char* vowelIpa(const std::string& c) {
  // HI_SCHWA: the inherent a as 0 ə (pajupilli's), 1 ʌ (lower and further back, as Hindi's is), 2 ɐ
  static const int kSchwa = static_cast<int>(param("HI_SCHWA", 1.0f));
  if (c == "a") return kSchwa == 1 ? "ʌ" : kSchwa == 2 ? "ɐ" : "ə";
  return c == "a" ? "ə" : c == "aa" ? "a" : c == "i" ? "ɪ" : c == "ii" ? "i" : c == "u" ? "ʊ" : c == "uu" ? "u"
       : c == "e" ? "e" : c == "ai" ? "ɛ" : c == "o" ? "o" : c == "au" ? "ɔ" : "ə";
}
bool longVowel(const std::string& c) {
  return c == "aa" || c == "ii" || c == "uu" || c == "e" || c == "ai" || c == "o" || c == "au";
}

std::vector<std::string> hiRules(std::string_view word, std::string_view) {
  static const float kLong = param("HI_LONG", 1.0f);  // 1: aa ii uu with ː (0: pajupilli's, none)
  const std::vector<Tok> x = readWord(word);
  // (the stress: the first long vowel, else the first vowel)
  int sv = -1;
  for (size_t q = 0; q < x.size() && sv < 0; ++q)
    if (x[q].vowel && longVowel(x[q].c)) sv = static_cast<int>(q);
  for (size_t q = 0; q < x.size() && sv < 0; ++q)
    if (x[q].vowel) sv = static_cast<int>(q);
  std::vector<std::string> out;
  for (size_t q = 0; q < x.size(); ++q) {
    const Tok& t = x[q];
    if (!t.vowel) {
      const std::string ipa = consIpa(t.c);
      if (!ipa.empty()) out.push_back(ipa);
      continue;
    }
    std::string v = vowelIpa(t.c);
    if (t.nasal) v += "̃";
    if (kLong > 0 && (t.c == "aa" || t.c == "ii" || t.c == "uu")) v += "ː";
    if (static_cast<int>(q) == sv) v = "ˈ" + v;
    out.push_back(v);
  }
  return out;
}

// The stress mark before the stressed syllable's one consonant (the reader's onset by sonority would take the m of
// kəm.ˈɾa into it), but in the word's first syllable (pɾəˈbʱu: its onset is all of the cluster).
void hiSandhi(std::vector<std::vector<std::string>>& words) {
  for (std::vector<std::string>& w : words) {
    size_t m = 0;
    while (m < w.size() && w[m] != "ˈ") ++m;
    if (m >= w.size()) continue;
    size_t v = m + 1;
    while (v < w.size() && !ipaVowel(w[v])) ++v;
    if (v >= w.size()) continue;
    bool before = false;
    for (size_t k = 0; k < m; ++k) before = before || ipaVowel(w[k]);
    const size_t want = v > m + 1 ? v - 1 : v;
    if (!before || want == m + 1) continue;
    w.erase(w.begin() + static_cast<long>(m));
    w.insert(w.begin() + static_cast<long>(want - 1), "ˈ");
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Numbers.

const char* const kHiBelow100[100] = {
    "शून्य", "एक", "दो", "तीन", "चार", "पाँच", "छह", "सात", "आठ", "नौ", "दस", "ग्यारह", "बारह", "तेरह", "चौदह",
    "पंद्रह", "सोलह", "सत्रह", "अठारह", "उन्नीस", "बीस", "इक्कीस", "बाईस", "तेईस", "चौबीस", "पच्चीस", "छब्बीस",
    "सत्ताईस", "अट्ठाईस", "उनतीस", "तीस", "इकतीस", "बत्तीस", "तैंतीस", "चौंतीस", "पैंतीस", "छत्तीस", "सैंतीस",
    "अड़तीस", "उनतालीस", "चालीस", "इकतालीस", "बयालीस", "तैंतालीस", "चवालीस", "पैंतालीस", "छियालीस", "सैंतालीस",
    "अड़तालीस", "उनचास", "पचास", "इक्यावन", "बावन", "तिरपन", "चौवन", "पचपन", "छप्पन", "सत्तावन", "अट्ठावन",
    "उनसठ", "साठ", "इकसठ", "बासठ", "तिरसठ", "चौंसठ", "पैंसठ", "छियासठ", "सड़सठ", "अड़सठ", "उनहत्तर", "सत्तर",
    "इकहत्तर", "बहत्तर", "तिहत्तर", "चौहत्तर", "पचहत्तर", "छिहत्तर", "सतहत्तर", "अठहत्तर", "उन्यासी", "अस्सी",
    "इक्यासी", "बयासी", "तिरासी", "चौरासी", "पचासी", "छियासी", "सत्तासी", "अट्ठासी", "नवासी", "नब्बे", "इक्यानबे",
    "बानबे", "तिरानबे", "चौरानबे", "पंचानबे", "छियानबे", "सत्तानबे", "अट्ठानबे", "निन्यानबे"};

void hiSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back(kHiBelow100[0]); return; }
  struct Scale {
    unsigned long long v;
    const char* word;
  };
  static const Scale kScales[] = {{1000000000ull, "अरब"}, {10000000ull, "करोड़"}, {100000ull, "लाख"},
                                  {1000ull, "हज़ार"}, {100ull, "सौ"}};
  for (const Scale& s : kScales) {
    if (n < s.v) continue;
    hiSpell(n / s.v, out);
    out.push_back(s.word);
    n %= s.v;
    if (!n) return;
  }
  out.push_back(kHiBelow100[n]);
}

// ---------------------------------------------------------------------------------------------------------------
// Abbreviations, letters, question words, settings.

const char* const kHiAbbrev[][2] = {
    {"डॉ", "डॉक्टर"}, {"dr", "डॉक्टर"}, {"km", "किलोमीटर"}, {"kg", "किलो"}, {"cm", "सेंटीमीटर"},
    {"mm", "मिलीमीटर"}, {"min", "मिनट"}, {"h", "घंटे"}, {"rs", "रुपये"}, {"etc", "इत्यादि"}};
const char* const kHiLetterNames[26] = {"ए", "बी", "सी", "डी", "ई", "एफ़", "जी", "एच", "आई", "जे", "के", "एल", "एम",
                                        "एन", "ओ", "पी", "क्यू", "आर", "एस", "टी", "यू", "वी", "डब्ल्यू", "एक्स", "वाई",
                                        "ज़ेड"};
const char* const kHiWh[] = {"कौन", "कहाँ", "कहां", "कब", "कैसे", "कैसा", "कैसी", "क्यों", "कितना", "कितने", "कितनी",
                             "किसने", "किसको", "किसका", "किसकी", "किसके", "kaun", "kahan", "kab", "kaise", "kyon",
                             "kyun", "kitna", "kitne", "kitni", nullptr};
const char* const kHiUnstressed[] = {
    "के", "की", "का", "को", "से", "ने", "में", "पर", "है", "हैं", "हूँ", "हूं", "हो", "था", "थी", "थे", "तो", "भी",
    "ही", "न", "और", "कि", "या", "ke", "ki", "ka", "ko", "se", "ne", "mein", "men", "par", "hai", "hain", "hoon",
    "ho", "tha", "thi", "the", "to", "bhi", "hi", "na", "aur", "ya", nullptr};

void hiSetup(Synth& s) {
  s.setSpellingRules(false);  // the rules' phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);
  static const float kAsp = param("HI_ASPIRATE", 0.0f);  // 0: the plain p t k without a breath puff (Hindi's)
  s.setAspiration(kAsp > 0);
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);  // the frication level the English reader uses
  s.setFricationGain(kFric);
  Synth::IpaReadings r;
  r.hindiRetroflex = true;  // ʈ ɖ: Hindi's, as ɳ ɽ
  s.setIpaReadings(r);
}

}  // namespace

Language hindiLanguage(const char* code) {
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = hiRules;
  l.sandhi = hiSandhi;
  l.spell = hiSpell;
  l.decimalWord = "दशमलव";
  l.decimalSep = '.';
  l.groupSep = ',';
  l.abbrev = kHiAbbrev;
  l.abbrevCount = sizeof(kHiAbbrev) / sizeof(kHiAbbrev[0]);
  l.letterNames = kHiLetterNames;
  l.unstressed = kHiUnstressed;
  l.whFall = kHiWh;
  l.setup = hiSetup;
  l.percentWords = "प्रतिशत";
  l.andWord = "और";
  l.plusWord = "प्लस";
  return l;
}

}  // namespace puhuja
