// Japanese for the text reader (langreader.h): kana, rōmaji and a small table of kanji read mora by mora into
// IPA, ported from pajupilli's singer (src/lyrics_ja.cc, 2026-12-08) without its singing parts (notes, the score's
// word division, the language's guessing, the min'yō manner's nasal g).
//   The writing: hiragana and katakana (one kana one mora; the small ゃ ゅ ょ and the small vowels joined to the
//     kana before), rōmaji in Hepburn's and the kunrei way (shi si, chi ti, tsu tu, fu hu, ji zi, sha sya; a long
//     vowel by its macron or circumflex), and kanji only by the singer's small table (an unknown kanji is not
//     said). A run of kana and kanji without spaces is one word to the reader.
//   The morae, as durations: a long vowel (ー, a macron, and おう えい as said, JA_LONG_OU) one vowel with the length
//     mark, two morae; っ (a doubled consonant in rōmaji) the next consonant's closure held, a long consonant; ん
//     its own mora, a long nasal at the place of what follows (m before p b m, n before t d n ts ch j z r, ɲ
//     before ny, ŋ before k g, the uvular ɴ at a pause; before a vowel, y, w, s, sh, h, f the vowel before it
//     again, nasal: jaSandhi does it across words).
//   The sounds: five vowels, u unrounded (ɯ); r one tap (ɾ); fu with both lips (ɸ); shi and the sh row ɕ; chi ʧ,
//     ji ʤ; tsu ʦ; hi and the hy row ç; ny ɲ; the y rows with the glide; wo o; は as wa at the end of a word of two
//     morae or more (わたしは こんにちは) and right after a kanji, as a word of its own after another word, へ as e
//     right after a kanji or as a word of its own after another word. The u of the polite endings です ます
//     (and the i of でした ました) is not said (JA_DEVOICE: the voiceless vowel of connected speech).
//   The melody (JA_TONE): Tokyo's unaccented pattern, the word's first mora low (˨), the rest high (˦), as tone
//     letters for the reader's tone melody (langreader.h "Tones"): a phrase declines from word to word; a
//     particle of one mora written as a word of its own goes on at the level before it. The words' own accents
//     (a fall after the accented mora) are not known without a lexicon.
// The sounds: strict IPA (Synth::setIpaStrict); ɯ ɕ ɸ ɴ are puhuja.cc's rows for this language.
#include <cstring>
#include <string>
#include <vector>

#include "language.h"
#include "params.h"

namespace puhuja {
namespace {

using U = std::u32string;

constexpr char32_t kLongMark = 0x30fc;
bool isKana(char32_t c) { return (c >= 0x3041 && c <= 0x3096) || (c >= 0x30a1 && c <= 0x30fa); }
bool isKanji(char32_t c) { return (c >= 0x4e00 && c <= 0x9fff) || (c >= 0x3400 && c <= 0x4dbf) || c == 0x3005; }
bool jaLetter(uint32_t c) { return isKana(c) || isKanji(c) || c == kLongMark || c == 0xff70 || (c >= 0xff21 && c <= 0xff5a); }

// (a vowel with a macron or a circumflex: rōmaji's long vowel; 0: not one)
char longVowel(char32_t c) {
  switch (c) {
    case 0x101: case 0xe2: return 'a';
    case 0x12b: case 0xee: return 'i';
    case 0x16b: case 0xfb: return 'u';
    case 0x113: case 0xea: return 'e';
    case 0x14d: case 0xf4: return 'o';
    default: return 0;
  }
}
bool vowel(char c) { return c == 'a' || c == 'i' || c == 'u' || c == 'e' || c == 'o'; }

// One mora. c: its consonant ("", k, g, s, sh, z, j, t, ch, ts, d, n, h, hy, f, b, p, m, y, r, w, ky, gy, ny, my,
// ry, by, py); v: its vowel, or 'N' the moraic nasal, 'Q' the doubled consonant's closure, '-' a long vowel's
// second mora.
struct Mora {
  std::string c;
  char v = 'a';
};

// The consonant as it is before this vowel (Hepburn's and the kunrei way alike).
Mora settle(std::string c, char v) {
  if (c == "sy" || c == "shy") c = "sh";
  else if (c == "ty" || c == "chy" || c == "cy") c = "ch";
  else if (c == "jy" || c == "zy" || c == "dy") c = "j";
  else if (c == "v") c = "b";
  if (c == "s" && v == 'i') c = "sh";
  else if (c == "t" && v == 'i') c = "ch";
  else if (c == "t" && v == 'u') c = "ts";
  else if (c == "h" && v == 'u') c = "f";
  else if (c == "h" && v == 'i') c = "hy";
  else if ((c == "z" || c == "d") && v == 'i') c = "j";
  else if (c == "d" && v == 'u') c = "z";
  else if (c == "w" && v == 'o') c = "";
  else if (c == "y" && (v == 'e' || v == 'i')) c = "";
  else if (c == "w" && v == 'u') c = "";
  return {c, v};
}

// Rōmaji (lower case; ':' a long vowel's mark) into morae; a letter of no Japanese shape is passed over.
void romaji(const std::string& w, std::vector<Mora>* out) {
  static const char* const kCons[] = {"shy", "chy", "ky", "gy", "sh", "sy", "ch", "ty", "ts", "jy", "zy", "dy", "ny",
                                      "hy", "my", "ry", "by", "py", "cy", "k", "g", "s", "z", "j", "t", "d", "n",
                                      "h", "f", "b", "p", "m", "y", "r", "w", "v", "l", "c"};
  for (size_t i = 0; i < w.size();) {
    const char c = w[i];
    if (vowel(c)) { out->push_back({"", c}); ++i; continue; }
    if (c == ':') { out->push_back({"", '-'}); ++i; continue; }
    if (c == '\'') { ++i; continue; }
    const char nx = i + 1 < w.size() ? w[i + 1] : 0, nx2 = i + 2 < w.size() ? w[i + 2] : 0;
    if (c == 'n' && !vowel(nx) && !(nx == 'y' && vowel(nx2))) { out->push_back({"", 'N'}); ++i; continue; }
    if (c == 'm' && (nx == 'b' || nx == 'p' || nx == 'm')) { out->push_back({"", 'N'}); ++i; continue; }
    if ((c == nx && c != 'n' && !vowel(c)) || (c == 't' && nx == 'c' && nx2 == 'h')) { out->push_back({"", 'Q'}); ++i; continue; }
    bool found = false;
    for (const char* k : kCons) {
      const size_t n = std::strlen(k);
      if (w.compare(i, n, k) == 0 && i + n < w.size() && vowel(w[i + n])) {
        std::string cc = k;
        if (cc == "l") cc = "r";        // (a foreign l: the tap)
        else if (cc == "c") cc = "k";
        out->push_back(settle(cc, w[i + n]));
        i += n + 1;
        found = true;
        break;
      }
    }
    if (!found) ++i;
  }
}

// A kana's reading in Hepburn's rōmaji (hiragana; katakana are 0x60 further on). "": not a plain kana.
const char* kanaReading(char32_t c) {
  struct Row { char32_t c; const char* r; };
  static const Row k[] = {
      {0x3042, "a"}, {0x3044, "i"}, {0x3046, "u"}, {0x3048, "e"}, {0x304a, "o"},
      {0x304b, "ka"}, {0x304d, "ki"}, {0x304f, "ku"}, {0x3051, "ke"}, {0x3053, "ko"},
      {0x304c, "ga"}, {0x304e, "gi"}, {0x3050, "gu"}, {0x3052, "ge"}, {0x3054, "go"},
      {0x3055, "sa"}, {0x3057, "shi"}, {0x3059, "su"}, {0x305b, "se"}, {0x305d, "so"},
      {0x3056, "za"}, {0x3058, "ji"}, {0x305a, "zu"}, {0x305c, "ze"}, {0x305e, "zo"},
      {0x305f, "ta"}, {0x3061, "chi"}, {0x3064, "tsu"}, {0x3066, "te"}, {0x3068, "to"},
      {0x3060, "da"}, {0x3062, "ji"}, {0x3065, "zu"}, {0x3067, "de"}, {0x3069, "do"},
      {0x306a, "na"}, {0x306b, "ni"}, {0x306c, "nu"}, {0x306d, "ne"}, {0x306e, "no"},
      {0x306f, "ha"}, {0x3072, "hi"}, {0x3075, "fu"}, {0x3078, "he"}, {0x307b, "ho"},
      {0x3070, "ba"}, {0x3073, "bi"}, {0x3076, "bu"}, {0x3079, "be"}, {0x307c, "bo"},
      {0x3071, "pa"}, {0x3074, "pi"}, {0x3077, "pu"}, {0x307a, "pe"}, {0x307d, "po"},
      {0x307e, "ma"}, {0x307f, "mi"}, {0x3080, "mu"}, {0x3081, "me"}, {0x3082, "mo"},
      {0x3084, "ya"}, {0x3086, "yu"}, {0x3088, "yo"},
      {0x3089, "ra"}, {0x308a, "ri"}, {0x308b, "ru"}, {0x308c, "re"}, {0x308d, "ro"},
      {0x308f, "wa"}, {0x3090, "i"}, {0x3091, "e"}, {0x3092, "o"}, {0x3094, "bu"}, {0x308e, "wa"},
      {0x3095, "ka"}, {0x3096, "ke"}};
  for (const Row& r : k)
    if (r.c == c) return r.r;
  return "";
}

// The singer's small table of kanji (the test songs' words and a few of the songs' commonest), longest first.
const std::vector<std::pair<U, U>>& kanjiTable() {
  static const std::vector<std::pair<U, U>> t = [] {
    const std::pair<const char*, const char*> raw[] = {
        {"弥生", "やよい"}, {"野山", "のやま"}, {"朝日", "あさひ"}, {"民謡", "みんよう"}, {"演歌", "えんか"},
        {"桜", "さくら"}, {"櫻", "さくら"}, {"空", "そら"}, {"見", "み"}, {"渡", "わた"}, {"限", "かぎ"}, {"霞", "かすみ"}, {"雲", "くも"},
        {"匂", "にお"}, {"出", "い"}, {"行", "ゆ"}, {"野", "の"}, {"山", "やま"}, {"里", "さと"}, {"花", "はな"}, {"盛", "ざか"},
        {"節", "ぶし"}, {"鰊", "にしん"}, {"来", "き"}, {"鴎", "かもめ"}, {"問", "と"}, {"私", "わたし"}, {"立", "た"}, {"鳥", "とり"},
        {"波", "なみ"}, {"聞", "き"}, {"沖", "おき"}, {"涙", "なみだ"}, {"雪", "ゆき"}, {"北", "きた"}, {"港", "みなと"}, {"夜", "よる"},
        {"酒", "さけ"}, {"海", "うみ"}, {"風", "かぜ"}, {"恋", "こい"}, {"心", "こころ"}, {"人", "ひと"}, {"夢", "ゆめ"}, {"雨", "あめ"},
        {"月", "つき"}, {"川", "かわ"}, {"春", "はる"}, {"秋", "あき"}, {"冬", "ふゆ"}, {"夏", "なつ"}};
    std::vector<std::pair<U, U>> o;
    for (const auto& r : raw) o.push_back({lowerLetters(r.first), lowerLetters(r.second)});
    return o;
  }();
  return t;
}

// A word's morae. kana: it has kana (the particles は へ are known by their kana).
std::vector<Mora> readWord(std::string_view word, bool* kanaWord) {
  U s = lowerLetters(word);
  for (char32_t& c : s)  // (full-width Latin)
    if (c >= 0xff21 && c <= 0xff3a) c = c - 0xff21 + 'a';
    else if (c >= 0xff41 && c <= 0xff5a) c = c - 0xff41 + 'a';
  // (は へ right after a kanji: the particles wa e, 私は 東京へ)
  for (size_t i = 0; i + 1 < s.size(); ++i)
    if (isKanji(s[i]) && (s[i + 1] == 0x306f || s[i + 1] == 0x3078)) s[i + 1] = s[i + 1] == 0x306f ? 0x308f : 0x3048;
  for (size_t i = 0; i < s.size(); ++i) {
    if (!isKanji(s[i])) continue;
    bool done = false;
    for (const auto& kv : kanjiTable())
      if (s.compare(i, kv.first.size(), kv.first) == 0) {
        s.replace(i, kv.first.size(), kv.second);
        i += kv.second.size() - 1;
        done = true;
        break;
      }
    if (!done) s.erase(i--, 1);  // (a kanji not in the table: not said)
  }
  std::vector<Mora> mora;
  bool kana = false;
  std::string latin;  // (a run of rōmaji waiting to be read)
  auto flush = [&]() {
    if (!latin.empty()) romaji(latin, &mora);
    latin.clear();
  };
  for (char32_t c : s) {
    if (c == kLongMark || c == 0xff70) {
      flush();
      if (!mora.empty()) mora.push_back({"", '-'});
      continue;
    }
    if (isKana(c)) {
      flush();
      kana = true;
      if (c >= 0x30a1) c -= 0x60;
      if (c == 0x3093) { mora.push_back({"", 'N'}); continue; }
      if (c == 0x3063) { mora.push_back({"", 'Q'}); continue; }
      if (c == 0x3083 || c == 0x3085 || c == 0x3087) {  // (small ya yu yo: with the kana before)
        const char v = c == 0x3083 ? 'a' : c == 0x3085 ? 'u' : 'o';
        if (!mora.empty() && mora.back().v == 'i') {
          Mora& m = mora.back();
          m.c = m.c.empty() ? "y" : m.c == "sh" || m.c == "ch" || m.c == "j" || m.c == "hy" ? m.c : m.c.size() == 1 ? m.c + "y" : m.c;
          m.v = v;
        } else {
          mora.push_back({"y", v});
        }
        continue;
      }
      if (c == 0x3041 || c == 0x3043 || c == 0x3045 || c == 0x3047 || c == 0x3049) {  // (a small vowel)
        const char v = c == 0x3041 ? 'a' : c == 0x3043 ? 'i' : c == 0x3045 ? 'u' : c == 0x3047 ? 'e' : 'o';
        if (!mora.empty() && vowel(mora.back().v) && mora.back().v != v) {
          Mora& m = mora.back();
          if (m.c.empty() && m.v == 'u') m.c = "w";
          else if (m.c == "ch" && m.v == 'e') m.c = "t";
          m.v = v;
        } else if (!mora.empty() && mora.back().v == v) {
          mora.push_back({"", '-'});  // (はぁ: the vowel drawn out)
        } else {
          mora.push_back({"", v});
        }
        continue;
      }
      const char* k = kanaReading(c);
      if (*k) romaji(k, &mora);
      continue;
    }
    if (const char lv = longVowel(c)) { latin.push_back(lv); latin.push_back(':'); continue; }
    if (c >= 'a' && c <= 'z') { latin.push_back(static_cast<char>(c)); continue; }
    if (c == '\'') { latin.push_back('\''); continue; }
    flush();
  }
  flush();
  if (kanaWord) *kanaWord = kana;
  return mora;
}

// A word said on with the word before it (a particle, the copula, a polite ending written apart): no rise of its own.
bool particle(const std::vector<Mora>& m) {
  std::string r;
  for (const Mora& x : m) r += x.c + x.v;
  static const char* const k[] = {"no", "wa", "ga", "o", "ni", "to", "de", "yo", "ne", "mo", "ka", "e", "ya", "ba",
                                  "sa", "zo", "na", "da", "desu", "deshita", "desho-", "masu", "mashita", "kara",
                                  "made", "yori", "dake", "nano", "desuka", "masuka", "desune", "desuyo", "masune",
                                  "masuyo", "dane", "dayo"};
  for (const char* p : k)
    if (r == p) return true;
  return false;
}

const char* vowelIpa(char v) { return v == 'a' ? "a" : v == 'i' ? "i" : v == 'u' ? "ɯ" : v == 'e' ? "e" : "o"; }

void consonantIpa(const std::string& c, std::vector<std::string>& out) {
  static const char* const k[][3] = {
      {"g", "ɡ", ""}, {"gy", "ɡ", "j"}, {"sh", "ɕ", ""}, {"ch", "ʧ", ""}, {"j", "ʤ", ""}, {"ts", "ʦ", ""},
      {"hy", "ç", ""}, {"f", "ɸ", ""}, {"ny", "ɲ", ""}, {"y", "j", ""}, {"r", "ɾ", ""}, {"ky", "k", "j"},
      {"my", "m", "j"}, {"ry", "ɾ", "j"}, {"by", "b", "j"}, {"py", "p", "j"}};
  if (c.empty()) return;
  for (const auto& r : k)
    if (c == r[0]) {
      out.push_back(r[1]);
      if (*r[2]) out.push_back(r[2]);
      return;
    }
  out.push_back(c);
}

// The moraic nasal before the sound s (an IPA token; "" a pause): the nasal (with its length), or "" for the
// vowel before it said again, nasal.
std::string nasalBefore(const std::string& s) {
  if (s.empty()) return "ɴː";
  if (s == "p" || s == "b" || s == "m") return "mː";
  if (s == "t" || s == "d" || s == "n" || s == "ʦ" || s == "ʧ" || s == "ʤ" || s == "z" || s == "ɾ") return "nː";
  if (s == "ɲ") return "ɲː";
  if (s == "k" || s == "ɡ") return "ŋː";
  return "";
}

std::vector<std::string> japanese(std::string_view word, std::string_view prev) {
  bool kana = false;
  std::vector<Mora> m = readWord(word, &kana);
  // (the particles は へ written as a word of their own after another word)
  if (kana && !prev.empty() && m.size() == 1 && m[0].c == "h" && (m[0].v == 'a' || m[0].v == 'e'))
    m[0] = m[0].v == 'a' ? Mora{"w", 'a'} : Mora{"", 'e'};
  // (a word-final は after two or more morae: the particle, わたしは こんにちは では; not はは)
  if (kana && m.size() >= 2 && m.back().c == "h" && m.back().v == 'a' && !(m.size() == 2 && m[0].c == "h" && m[0].v == 'a'))
    m.back() = {"w", 'a'};
  // おう えい as said: a long o, a long e (JA_LONG_OU 0: as written).
  static const float kLongOu = param("JA_LONG_OU", 1.0f);
  if (kLongOu > 0)
    for (size_t i = 1; i < m.size(); ++i)
      if (m[i].c.empty() && ((m[i].v == 'u' && m[i - 1].v == 'o') || (m[i].v == 'i' && m[i - 1].v == 'e')) &&
          vowel(m[i - 1].v))
        m[i].v = '-';
  for (size_t i = 1; i < m.size(); ++i)  // (the same vowel twice: one long vowel, juu, kuuki)
    if (m[i].c.empty() && vowel(m[i].v) && m[i].v == m[i - 1].v) m[i].v = '-';
  // The polite endings' voiceless vowels: です ます (desu masu: des mas), でした ました (deshita: deɕta).
  static const float kDevoice = param("JA_DEVOICE", 1.0f);
  std::vector<bool> silent(m.size(), false);
  if (kDevoice > 0)
    for (size_t i = 1; i < m.size(); ++i) {
      const bool polite = (m[i - 1].c == "d" && m[i - 1].v == 'e') || (m[i - 1].c == "m" && m[i - 1].v == 'a');
      if (polite && m[i].c == "s" && m[i].v == 'u' && (i + 1 == m.size() || !m[i + 1].c.empty())) silent[i] = true;
      if (polite && m[i].c == "sh" && m[i].v == 'i' && i + 1 < m.size() && m[i + 1].c == "t") silent[i] = true;
    }
  // The sounds, the vowels of each syllable noted for the melody.
  std::vector<std::string> out;
  std::vector<size_t> vowels;  // (out's index of each syllable's vowel)
  auto firstSound = [&](size_t i) -> std::string {  // (the first sound of mora i, "" none)
    if (i >= m.size()) return "";
    if (!vowel(m[i].v) && m[i].v != '-') return m[i].v == 'N' ? "n" : "";
    std::vector<std::string> c;
    consonantIpa(m[i].c, c);
    return c.empty() ? vowelIpa(m[i].v) : c[0];
  };
  char prevVowel = 0;
  for (size_t i = 0; i < m.size(); ++i) {
    const Mora& x = m[i];
    if (x.v == 'N') {
      std::string n = nasalBefore(firstSound(i + 1));
      if (n.empty() && prevVowel) {
        static const char* const kTilde = "\xcc\x83";
        out.push_back(std::string(vowelIpa(prevVowel)) + kTilde);
      } else {
        // (before the same nasal, n m ɲ: that nasal, long with it)
        const std::string bare = n.empty() ? "" : n.substr(0, n.size() - strlen("ː"));
        out.push_back(n.empty() ? "ɴː" : bare == firstSound(i + 1) ? bare : n);
      }
      continue;
    }
    if (x.v == 'Q') {  // (the next consonant's closure, held)
      std::string c = firstSound(i + 1);
      if (c == "ʧ" || c == "ʦ") c = "t";
      else if (c == "ʤ") c = "d";
      if (c.empty() || c == "a" || c == "i" || c == "ɯ" || c == "e" || c == "o") c = "ʔ";
      out.push_back(c);
      continue;
    }
    if (x.v == '-') {
      if (!vowels.empty() && vowels.back() + 1 == out.size() && out.back().find("ː") == std::string::npos)
        out.back() += "ː";
      else if (prevVowel)
        out.push_back(vowelIpa(prevVowel)), vowels.push_back(out.size() - 1);
      continue;
    }
    consonantIpa(x.c, out);
    prevVowel = x.v;
    if (silent[i]) continue;
    out.push_back(vowelIpa(x.v));
    vowels.push_back(out.size() - 1);
  }
  // The melody: the first mora low, the rest high (a long first vowel rises); a particle goes on.
  static const float kTone = param("JA_TONE", 1.0f);
  if (kTone > 0 && !vowels.empty() && !(particle(m) && !prev.empty())) {
    int morae = 0;
    for (const Mora& x : m) morae += x.v != 'Q' ? 1 : 0;
    for (size_t v = 0; v < vowels.size(); ++v) {
      std::string& t = out[vowels[v]];
      const bool longV = t.find("ː") != std::string::npos;
      t += v > 0 || morae < 2 ? "˦" : longV ? "˨˦" : "˨";
    }
  }
  return out;
}

// Across words: a word-final ん takes the place of the next word's first sound (or nasalizes its vowel: then ɴ).
void jaSandhi(std::vector<std::vector<std::string>>& words) {
  for (size_t w = 0; w + 1 < words.size(); ++w) {
    std::vector<std::string>& a = words[w];
    if (a.empty() || a.back() != "ɴː" || words[w + 1].empty()) continue;
    std::string next = words[w + 1][0];
    const std::string n = nasalBefore(next);
    if (!n.empty()) a.back() = n == next + "ː" ? next : n;  // (before the same nasal: that nasal, long with it)
  }
}

// Numbers: ichi ni san yon go roku nana hachi kyuu; juu, hyaku, sen, man, oku, chou with their sound changes.
const char* const kDigit[] = {"zero", "ichi", "ni", "san", "yon", "go", "roku", "nana", "hachi", "kyuu"};
void below10000(unsigned n, std::vector<std::string>& out) {
  const unsigned th = n / 1000, h = n / 100 % 10, t = n / 10 % 10, o = n % 10;
  if (th) {
    static const char* const k[] = {"", "sen", "nisen", "sanzen", "yonsen", "gosen", "rokusen", "nanasen", "hassen", "kyuusen"};
    out.push_back(k[th]);
  }
  if (h) {
    static const char* const k[] = {"", "hyaku", "nihyaku", "sanbyaku", "yonhyaku", "gohyaku", "roppyaku", "nanahyaku",
                                    "happyaku", "kyuuhyaku"};
    out.push_back(k[h]);
  }
  if (t) out.push_back(t == 1 ? "juu" : std::string(kDigit[t]) + "juu");
  if (o) out.push_back(kDigit[o]);
}
void jaSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back("zero"); return; }
  if (n >= 10000000000000000ULL) {  // (beyond the units: digit by digit)
    for (char c : std::to_string(n)) out.push_back(kDigit[c - '0']);
    return;
  }
  static const char* const kUnits[] = {"", "man", "oku", "chou"};
  unsigned groups[4];
  for (int g = 0; g < 4; ++g) groups[g] = static_cast<unsigned>(n % 10000), n /= 10000;
  for (int g = 3; g >= 0; --g) {
    if (!groups[g]) continue;
    if (g > 0 && groups[g] == 1) out.push_back(g == 3 ? "itchou" : g == 2 ? "ichioku" : "ichiman");
    else {
      below10000(groups[g], out);
      if (g > 0) out.back() += kUnits[g];
    }
  }
}

const char* const kJaLetterNames[26] = {"ee", "bii", "shii", "dii", "ii", "efu", "jii", "eichi", "ai", "jee", "kee",
                                        "eru", "emu", "enu", "oo", "pii", "kyuu", "aaru", "esu", "tii", "yuu", "bui",
                                        "daburyuu", "ekkusu", "wai", "zetto"};
const char* const kJaAbbrev[][2] = {
    {"km", "kiromeetoru"}, {"kg", "kiroguramu"}, {"cm", "senchi"}, {"mm", "miri"}, {"min", "fun"}, {"h", "jikan"}};
const char* const kJaSymbols[][2] = {{"¥", "en"}, {"％", "paasento"}};

void jaSetup(Synth& s) {
  s.setSpellingRules(false);
  s.setIpaStrict(true);
  s.setDarkL(false);
  s.setAspiration(param("JA_ASPIRATE", 0.0f) > 0);  // (0: p t k with little breath, as the singer's)
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);
  s.setFricationGain(kFric);
}

}  // namespace

Language japaneseLanguage(const char* code) {
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = japanese;
  l.sandhi = jaSandhi;
  l.spell = jaSpell;
  l.decimalWord = "ten";
  l.decimalSep = '.';
  l.groupSep = ',';
  l.fracDigits = true;
  l.abbrev = kJaAbbrev;
  l.abbrevCount = sizeof(kJaAbbrev) / sizeof(kJaAbbrev[0]);
  l.symbols = kJaSymbols;
  l.symbolCount = sizeof(kJaSymbols) / sizeof(kJaSymbols[0]);
  l.letterNames = kJaLetterNames;
  l.setup = jaSetup;
  l.percentWords = "paasento";
  l.andWord = "to";
  l.plusWord = "purasu";
  l.extraLetter = jaLetter;
  return l;
}

}  // namespace puhuja
