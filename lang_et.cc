// Estonian for the text reader (langreader.h): pronunciation by the language's spelling rules (no lexicon), ported
// from pajupilli's singer (src/lyrics_finnic.cc, 2026-12-08) without its singing parts. The voice is natively a
// Finnish one: Estonian's a e i o u ä ö ü and most of its consonants are Finnish's own, read with the Finnish
// reading's settings (p t k without a breath puff, a clear l, the frication gain 1 as the Finnish reading has it),
// and the length the same way: a doubled letter is one long sound (aa, kk, ll: the second letter joins the
// first, as the Finnish reading does).
//   õ: the unrounded mid back vowel ɤ (puhuja.cc: o's tongue and lips drawn half-way to the neutral vowel's).
//   The three quantity degrees, as the spelling shows them on the stops: b d g short and without voice (b̥ d̥ ɡ̥: a
//     short lax closure; the first degree), a single p t k after the first syllable's vowel or sonorant and before a
//     vowel half-long (pˑ tˑ kˑ: the second degree; later in the word short), pp tt kk long (the third). The other
//     consonants and the vowels: single short, doubled long (the spelling does not tell the second degree from the
//     third there), but a word of one syllable with a doubled vowel is of the third degree: the vowel overlong (maa,
//     suur, mees: half-long again, ET_OVERLONG 1; the dictionary words 39.9 -> 41.9 %).
//   Palatalisation (ʲ: the tongue front raised toward i's): l n s t d after the word's first vowel before i or j
//     (through the cluster before it), and in a list of common words whose i is lost (õnn, kass, pall, kott ...).
//   ng ŋ + ɡ̥, n before k ŋ; š ž ʃ; v the fricative v (ET_V 0: ʋ); z s; the stress on the first syllable; small
//     words (ja, on, ma, see ...) without it.
// The sounds: strict IPA (Synth::setIpaStrict); ɤ, ʲ, the voiceless mark ̥ on b d g and the half-long mark ˑ on a
// plosive are puhuja.cc's rows for this language.
#include <set>
#include <string>
#include <vector>

#include "language.h"
#include "params.h"

namespace puhuja {
namespace {

using U = std::u32string;

constexpr char32_t kAe = 0xe4, kOe = 0xf6, kUe = 0xfc, kOt = 0xf5, kSh = 0x161, kZh = 0x17e;

U decode(std::string_view s) { return lowerLetters(s); }

// The vowel a letter is, as IPA (nullptr: not a vowel letter).
const char* vowelIpa(char32_t c) {
  switch (c) {
    case 'a': case 0xe0: case 0xe1: case 0xe2: return "a";
    case 'e': case 0xe8: case 0xe9: case 0xea: case 0xeb: return "e";
    case 'i': case 0xec: case 0xed: case 0xee: case 0xef: return "i";
    case 'o': case 0xe5: case 0xf2: case 0xf3: case 0xf4: return "o";
    case 'u': case 0xf9: case 0xfa: case 0xfb: return "u";
    case 'y': case kUe: return "y";
    case kAe: return "æ";
    case kOe: case 0xf8: return "ø";
    case kOt: return "ɤ";
    default: return nullptr;
  }
}
bool isVowelLetter(char32_t c) { return vowelIpa(c) != nullptr; }
bool isLetter(char32_t c) { return (c >= 'a' && c <= 'z') || (c >= 0xdf && c <= 0xff && c != 0xf7) || c == kSh || c == kZh; }

std::set<U> wordSet(std::initializer_list<const char*> ws) {
  std::set<U> r;
  for (const char* w : ws) r.insert(decode(w));
  return r;
}

// Words whose consonants after the first vowel are palatalised with no i written after them.
const std::set<U>& palatalWords() {
  static const std::set<U> s = wordSet({"õnn", "kass", "pall", "kott", "hunt", "vann", "tall", "kull", "palk", "null",
                                        "pann", "loss", "tund", "sant", "polt", "kast", "kunst", "kant", "hall", "sall",
                                        "tass", "pats", "kann", "mall", "rull", "post", "kõrts", "valts", "kurss"});
  return s;
}

int vowelRuns(const U& w) {
  int n = 0;
  for (size_t i = 0; i < w.size(); ++i)
    if (isVowelLetter(w[i]) && (i == 0 || !isVowelLetter(w[i - 1]))) ++n;
  return n;
}

std::vector<std::string> estonian(std::string_view word, std::string_view) {
  // ET_PALATAL 0: no palatalisation.
  static const bool kPalatal = param("ET_PALATAL", 1.0f) > 0;
  // ET_LENIS 0: b d g said voiced (b d ɡ) instead of short and voiceless.
  static const bool kLenis = param("ET_LENIS", 1.0f) > 0;
  // ET_V 1: v as the fricative v (0: the approximant ʋ, as Finnish says it; the dictionary words heard it as l:
  // 35.6 % with ʋ, 39.9 % with v of the 400 most frequent words, benchmarking.md section 5).
  static const bool kV = param("ET_V", 1.0f) > 0;
  static const int kOverlong = static_cast<int>(param("ET_OVERLONG", 1.0f));
  U w;
  for (char32_t c : decode(word))
    if (isLetter(c)) w.push_back(c);
  const size_t n = w.size();
  std::vector<std::string> out;
  const bool palWord = palatalWords().count(w) > 0;
  size_t firstVowel = n;
  for (size_t i = 0; i < n && firstVowel == n; ++i)
    if (isVowelLetter(w[i])) firstVowel = i;
  auto voiced = [&](size_t i) {
    return i < n && (isVowelLetter(w[i]) || w[i] == 'l' || w[i] == 'm' || w[i] == 'n' || w[i] == 'r' || w[i] == 'j' || w[i] == 'v');
  };
  for (size_t i = 0; i < n; ++i) {
    const char32_t c = w[i], nx = i + 1 < n ? w[i + 1] : 0, pv = i > 0 ? w[i - 1] : 0;
    if (const char* v = vowelIpa(c)) {
      out.push_back(i == firstVowel ? std::string("ˈ") + v : std::string(v));  // (a doubled vowel: the two join)
      // (the third degree's overlong vowel: the first syllable's doubled vowel half-long again, in a word of one
      // syllable (ET_OVERLONG 1: maa, suur, mees, saaks are all of the third degree) or in every word (2))
      if (kOverlong > 0 && i == firstVowel + 1 && pv == c && (kOverlong > 1 || vowelRuns(w) == 1)) out.back() += "ˑ";
      continue;
    }
    const size_t before = out.size();
    switch (c) {
      case 'p': case 't': case 'k': {
        std::string s(1, static_cast<char>(c));
        // (the second degree: one p t k after the stressed first syllable's vowel or sonorant and before a vowel,
        // half-long; later in the word a single p t k is short)
        size_t runs = 0;
        for (size_t q = 0; q < i; ++q)
          if (isVowelLetter(w[q]) && (q == 0 || !isVowelLetter(w[q - 1]))) ++runs;
        if (i > 0 && runs == 1 && pv != c && nx != c && voiced(i - 1) && isVowelLetter(nx)) s += "ˑ";
        out.push_back(s);
        break;
      }
      case 'b': out.push_back(kLenis ? "b̥" : "b"); break;
      case 'd': out.push_back(kLenis ? "d̥" : "d"); break;
      case 'g': out.push_back(kLenis ? "ɡ̥" : "ɡ"); break;
      case 'n': out.push_back(nx == 'k' || nx == 'g' ? "ŋ" : "n"); break;
      case 'm': out.push_back("m"); break;
      case 'l': out.push_back("l"); break;
      case 'r': out.push_back("r"); break;
      case 's': case 'z': out.push_back("s"); break;
      case kSh: case kZh: out.push_back("ʃ"); break;
      case 'h': out.push_back("h"); break;
      case 'j': out.push_back("j"); break;
      case 'v': case 'w': out.push_back(kV ? "v" : "ʋ"); break;
      case 'f': out.push_back("f"); break;
      case 'c': out.push_back(nx == 'e' || nx == 'i' || nx == 'y' ? "s" : "k"); break;
      case 'q': out.push_back("k"); break;
      case 'x': out.push_back("k"); out.push_back("s"); break;
      default: break;
    }
    // (l n s t d before i or j, also through a doubled letter and the cluster before it; the listed words)
    if (kPalatal && out.size() > before && (c == 'l' || c == 'n' || c == 's' || c == 't' || c == 'd')) {
      size_t j = i + 1;
      while (j < n && (w[j] == 'l' || w[j] == 'n' || w[j] == 's' || w[j] == 't' || w[j] == 'd')) ++j;
      const bool beforeI = j < n && (w[j] == 'i' || w[j] == 'j') && i > firstVowel;
      if (beforeI || (palWord && i > firstVowel)) {
        std::string& t = out.back();
        const size_t hl = t.find("ˑ");  // (the mark before the half-long one: tʲˑ)
        if (hl == std::string::npos) t += "ʲ";
        else t.insert(hl, "ʲ");
      }
    }
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// Numbers.

const char* const kUnits[10] = {"null", "üks", "kaks", "kolm", "neli", "viis", "kuus", "seitse", "kaheksa", "üheksa"};

void below1000(unsigned n, std::vector<std::string>& out) {
  const unsigned h = n / 100, r = n % 100;
  if (h) out.push_back(h == 1 ? "sada" : std::string(kUnits[h]) + "sada");
  if (!r) return;
  if (r < 10) out.push_back(kUnits[r]);
  else if (r == 10) out.push_back("kümme");
  else if (r < 20) out.push_back(std::string(kUnits[r - 10]) + "teist");
  else {
    out.push_back(std::string(kUnits[r / 10]) + "kümmend");
    if (r % 10) out.push_back(kUnits[r % 10]);
  }
}

void etSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back("null"); return; }
  if (n >= 1000000000ull) {
    const unsigned long long b = n / 1000000000ull;
    if (b == 1) out.push_back("miljard");
    else { etSpell(b, out); out.push_back("miljardit"); }
    n %= 1000000000ull;
    if (!n) return;
  }
  if (n >= 1000000) {
    const unsigned long long m = n / 1000000;
    if (m == 1) out.push_back("miljon");
    else { etSpell(m, out); out.push_back("miljonit"); }
    n %= 1000000;
    if (!n) return;
  }
  if (n >= 1000) {
    const unsigned k = static_cast<unsigned>(n / 1000);
    if (k > 1) below1000(k, out);
    out.push_back("tuhat");
    n %= 1000;
    if (!n) return;
  }
  below1000(static_cast<unsigned>(n), out);
}

// ---------------------------------------------------------------------------------------------------------------
// Abbreviations, letters, question words, settings.

const char* const kAbbrev[][2] = {
    {"nt", "näiteks"}, {"jne", "ja nii edasi"}, {"jm", "ja muud"}, {"vt", "vaata"}, {"hr", "härra"},
    {"pr", "proua"}, {"dr", "doktor"}, {"prof", "professor"}, {"lk", "lehekülg"}, {"tk", "tükki"},
    {"u", "umbes"}, {"km", "kilomeetrit"}, {"kg", "kilogrammi"}, {"cm", "sentimeetrit"}, {"mm", "millimeetrit"},
    {"min", "minutit"}, {"tn", "tänav"}, {"nr", "number"}, {"tel", "telefon"}, {"sh", "sealhulgas"},
    {"st", "see tähendab"}, {"ca", "umbes"}, {"kl", "kell"}};
const char* const kLetterNames[26] = {"aa", "bee", "tsee", "dee", "ee", "eff", "gee", "haa", "ii", "jott", "kaa",
                                      "ell", "emm", "enn", "oo", "pee", "kuu", "err", "ess", "tee", "uu", "vee",
                                      "kaksisvee", "iks", "igrek", "tsett"};
const char* const kUnstressed[] = {"ja", "on", "ei", "see", "ma", "sa", "ta", "mu", "su", "me", "te", "nad", "kui",
                                   "et", "ning", "ka", "ju", "aga", "või", "ega", "ehk", "kas", "siis", nullptr};
const char* const kWh[] = {"kes", "mis", "kus", "kuhu", "kust", "millal", "miks", "kuidas", "milline", "missugune",
                           "mitu", "kumb", "kelle", "mida", "keda", nullptr};

// The Finnish reading's settings: strict IPA, a clear l, p t k without a breath puff, the Finnish frication.
void etSetup(Synth& s) {
  s.setSpellingRules(false);  // the rules' phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);
  static const float kAsp = param("ET_ASPIRATE", 0.0f);  // 0: p t k unaspirated, as Estonian (and Finnish) have them
  s.setAspiration(kAsp > 0);
  s.setFricationGain(1);  // the Finnish reading's (with the line tract it changed no Estonian render: 4.5 the same)
  Synth::IpaReadings r;
  r.estonianO = true;  // ɤ: õ
  s.setIpaReadings(r);
}

}  // namespace

Language estonianLanguage(const char* code) {
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = estonian;
  l.sOnset = false;
  l.spell = etSpell;
  l.decimalWord = "koma";
  l.decimalSep = ',';
  l.groupSep = '.';
  l.groupSpace = true;
  l.abbrev = kAbbrev;
  l.abbrevCount = sizeof(kAbbrev) / sizeof(kAbbrev[0]);
  l.letterNames = kLetterNames;
  l.unstressed = kUnstressed;
  l.whFall = kWh;
  l.setup = etSetup;
  l.percentWords = "protsenti";
  l.andWord = "ja";
  l.plusWord = "pluss";
  return l;
}

}  // namespace puhuja
