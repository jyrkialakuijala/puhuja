// Spanish and Portuguese for the text reader (langreader.h): pronunciation by the languages' spelling rules (no
// lexicon), ported from pajupilli's singer (src/lyrics_iberian.cc, 2026-12-08) without its singing parts.
//   Spanish (es: Latin America, seseo; es-es: Spain, θ): five pure vowels; b d g as stops after a pause or a nasal
//     (d after l too), else β ð ɣ (ES_APPROX 1: ð̞ ɣ̞; across words too: esSandhi); c before e i and z as s or θ;
//     j and g before e i as x; ch ʧ; ll and y ʝ (ES_LL 1: ll ʎ); ñ ɲ; r one tap, rr and the r that begins a word
//     or follows n l s the trill; h silent; qu, gu, gü; x. Stress by the written accent and the ending.
//     Diphthongs and hiatus by the strong and weak vowels.
//   Portuguese (pt, pt-br: Brazil; pt-pt: Portugal): the nasal vowels and diphthongs (ã õ, -ão -ãe -õe, a vowel
//     before an m n that closes its syllable, -am -em), the unstressed vowels reduced (Brazil: final -o u, -e i,
//     -a ɐ; Portugal: e ɨ, a ɐ, o u), t d before i as ʧ ʤ in Brazil, lh ʎ, nh ɲ, ch ʃ, x by its place and a list
//     of words, s z by place (a final one s in Brazil, ʃ in Portugal; before a vowel or a voiced sound of the next
//     word z, Portugal ʒ: ptSandhi), r (one tap; rr and the r that begins a word h in Brazil, ʁ in Portugal), l
//     closing a syllable as the glide u̯ in Brazil, ç, the open and closed e and o by the accents, the endings and
//     lists of common words (the word before: a verb's cue).
//   Across words (LANG_SINALEFA 1): an unstressed vowel meeting the next word's same vowel is one vowel, an
//     unstressed final i u before the next word's vowel its glide j w (mi alma), and Portuguese's unstressed final
//     ɐ before a vowel goes (minha alma).
// The sounds: strict IPA (Synth::setIpaStrict); β ʝ ɾ ɨ are puhuja.cc's rows for these languages.
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "language.h"
#include "params.h"

namespace puhuja {
namespace {

using U = std::u32string;

constexpr char32_t kAGr = 0xe0, kAAc = 0xe1, kACi = 0xe2, kATi = 0xe3, kCed = 0xe7, kEGr = 0xe8, kEAc = 0xe9,
                   kECi = 0xea, kIGr = 0xec, kIAc = 0xed, kNTi = 0xf1, kOGr = 0xf2, kOAc = 0xf3, kOCi = 0xf4,
                   kOTi = 0xf5, kUGr = 0xf9, kUAc = 0xfa, kUDi = 0xfc;

U decode(std::string_view s) { return lowerLetters(s); }

// The vowel a letter is, without its accent ('a' 'e' 'i' 'o' 'u'; 0: not a vowel letter).
char baseOf(char32_t c) {
  switch (c) {
    case 'a': case kAGr: case kAAc: case kACi: case kATi: return 'a';
    case 'e': case kEGr: case kEAc: case kECi: case 0xeb: return 'e';
    case 'i': case kIGr: case kIAc: case 0xee: case 0xef: return 'i';
    case 'o': case kOGr: case kOAc: case kOCi: case kOTi: return 'o';
    case 'u': case kUGr: case kUAc: case 0xfb: case kUDi: return 'u';
    default: return 0;
  }
}
// A written accent that marks the stress (the acute, the circumflex; the grave on e i o u).
bool accentMark(char32_t c) {
  return c == kAAc || c == kACi || c == kEAc || c == kECi || c == kEGr || c == kIAc || c == kIGr || c == kOAc ||
         c == kOCi || c == kOGr || c == kUAc || c == kUGr;
}
bool in(char32_t c, const char* set) { return c && c < 0x80 && std::strchr(set, static_cast<int>(c)) != nullptr; }
bool isLetter(char32_t c) { return (c >= 'a' && c <= 'z') || (c >= 0xdf && c <= 0xff && c != 0xf7); }

// The word's letters, lower case (an apostrophe and anything else not a letter dropped).
U lettersOf(std::string_view word) {
  U out;
  for (char32_t c : decode(word))
    if (isLetter(c)) out.push_back(c);
  return out;
}

std::set<U> wordSet(std::initializer_list<const char*> ws) {
  std::set<U> r;
  for (const char* w : ws) r.insert(decode(w));
  return r;
}

// One sound of a word: its IPA, and for a vowel whether it is a syllable's own (else a glide) and stressed.
struct Seg {
  std::string ipa;
  bool vowel = false;
  bool nuc = false;
  bool stressed = false;
};

Seg cons(const char* ipa) {
  Seg s;
  s.ipa = ipa;
  return s;
}

// The sounds as tokens: a syllable's vowel with its stress mark; a glide before the syllable's vowel j or w, one
// after it the vowel with the non-syllabic mark (i̯ u̯; the mark before a nasal's tilde: ũ̯).
std::vector<std::string> tokensOf(const std::vector<Seg>& segs) {
  std::vector<std::string> out;
  for (size_t k = 0; k < segs.size(); ++k) {
    const Seg& s = segs[k];
    if (!s.vowel) {
      out.push_back(s.ipa);
      continue;
    }
    if (s.nuc) {
      out.push_back((s.stressed ? "ˈ" : "") + s.ipa);
      continue;
    }
    const bool onglide = k + 1 < segs.size() && segs[k + 1].vowel && segs[k + 1].nuc;
    const bool front = s.ipa[0] == 'i';
    if (onglide) {
      out.push_back(front ? "j" : "w");
    } else {
      std::string g = s.ipa.substr(0, 1) + "̯" + s.ipa.substr(1);
      out.push_back(g);
    }
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// Spanish.

const char* const kEsUnstressed[] = {"el", "la", "los", "las", "lo", "le", "les", "un", "me", "te", "se", "nos", "os",
                                     "mi", "tu", "su", "mis", "tus", "sus", "de", "del", "al", "a", "en", "con", "por",
                                     "sin", "y", "e", "o", "u", "ni", "que", "si", "pues", "tan", "para", "como",
                                     "cuando", "donde", "porque", "pero", nullptr};

// Spanish d and g softened (after a vowel or a consonant other than a nasal): ES_APPROX 0 the fricatives ð ɣ, 1
// the approximants ð̞ ɣ̞ (the lowered fricatives: a wider slit, little noise; the dictionary words heard their d as
// l and g as r: 59.2 % against 66.1 % of the 400 most frequent words, benchmarking.md section 5).
const char* esSoftD() {
  static const bool kApprox = param("ES_APPROX", 0.0f) > 0;
  return kApprox ? "ð̞" : "ð";
}
const char* esSoftG() {
  static const bool kApprox = param("ES_APPROX", 0.0f) > 0;
  return kApprox ? "ɣ̞" : "ɣ";
}

std::vector<std::string> spanish(std::string_view word, bool castilian) {
  // ll: 0 ʝ (yeísmo, most speakers of both varieties), 1 ʎ.
  static const bool kPalatalL = param("ES_LL", 0.0f) > 0;
  const U w = lettersOf(word);
  const size_t n = w.size();
  std::vector<char> isV(n, 0), silent(n, 0), weak(n, 0), nuc(n, 0), onglide(n, 0);
  for (size_t i = 0; i < n; ++i) {
    if (baseOf(w[i])) isV[i] = 1;
    else if (w[i] == 'y' && !(i + 1 < n && baseOf(w[i + 1]))) isV[i] = 1;  // (y not before a vowel: "y", "muy", "hoy")
  }
  for (size_t i = 1; i + 1 < n; ++i)  // (que, qui, gue, gui: the u silent)
    if (w[i] == 'u' && (w[i - 1] == 'q' || w[i - 1] == 'g') && (baseOf(w[i + 1]) == 'e' || baseOf(w[i + 1]) == 'i'))
      silent[i] = 1, isV[i] = 0;
  for (size_t i = 0; i < n; ++i) weak[i] = isV[i] && (w[i] == 'i' || w[i] == 'u' || w[i] == kUDi || w[i] == 'y');
  // (the vowels that meet, an h between them no wall: a strong one a syllable's own; a weak one the glide into the
  // strong one after it, or out of the one before it; two weak ones: the second the syllable's)
  std::vector<size_t> nuclei;
  for (size_t i = 0; i < n;) {
    if (!isV[i]) { ++i; continue; }
    std::vector<size_t> run{i};
    size_t j = i + 1;
    for (; j < n; ++j) {
      if (isV[j]) run.push_back(j);
      else if (w[j] == 'h' && j + 1 < n && isV[j + 1]) continue;
      else break;
    }
    for (size_t k = 0; k < run.size(); ++k) {
      const size_t p = run[k];
      if (!weak[p] || accentMark(w[p])) { nuc[p] = 1; continue; }  // (an accented i u is its own: día, baúl)
      if (k + 1 < run.size() && !weak[run[k + 1]]) onglide[p] = 1;
      else if (k > 0 && nuc[run[k - 1]]) {}  // (the glide out of the vowel before)
      else if (k + 1 < run.size()) onglide[p] = 1;
      else nuc[p] = 1;
    }
    for (size_t p : run)
      if (nuc[p]) nuclei.push_back(p);
    i = j;
  }
  int stressAt = -1;
  for (size_t p : nuclei)
    if (accentMark(w[p])) stressAt = static_cast<int>(p);
  if (stressAt < 0 && !nuclei.empty()) {
    const char32_t last = w.back();
    const bool penult = (baseOf(last) && last != 'y') || last == 'n' || last == 's';
    const size_t m = nuclei.size();
    stressAt = static_cast<int>(nuclei[penult && m >= 2 ? m - 2 : m - 1]);
  }
  static const std::set<U> kXasJ = wordSet({"méxico", "mexico", "mexicano", "mexicana", "mexicanos", "mexicanas",
                                            "oaxaca", "texas", "xalapa"});
  // (the sound before: a pause, a nasal, a lateral or another: b d g's stop or approximant; a word starts as after
  // a pause, esSandhi softens it after the word before)
  enum { kPause, kVowel, kNasal, kLateral, kOther };
  std::vector<Seg> out;
  int prev = kPause;
  auto put = [&](const char* ipa, int cls) { out.push_back(cons(ipa)); prev = cls; };
  auto nextLetter = [&](size_t i) -> char32_t {  // (the next sounded letter)
    for (size_t j = i + 1; j < n; ++j)
      if (w[j] != 'h' && !silent[j]) return w[j];
    return 0;
  };
  auto soft = [&](size_t i) { return i + 1 < n && (baseOf(w[i + 1]) == 'e' || baseOf(w[i + 1]) == 'i'); };
  for (size_t i = 0; i < n; ++i) {
    const char32_t c = w[i];
    const char32_t nx = i + 1 < n ? w[i + 1] : 0;
    if (silent[i]) continue;
    if (isV[i]) {
      const char b = c == 'y' ? 'i' : baseOf(c);
      // (hie-, hia-, a word's first i before its vowel: the consonant, "hielo", "hierba")
      if (weak[i] && b == 'i' && onglide[i] && (i == 0 || (i == 1 && w[0] == 'h'))) { put("ʝ", kOther); continue; }
      Seg s;
      s.ipa = std::string(1, b);
      s.vowel = true;
      s.nuc = nuc[i];
      s.stressed = static_cast<int>(i) == stressAt;
      out.push_back(s);
      prev = kVowel;
      continue;
    }
    switch (c) {
      case 'b': case 'v': put(prev == kPause || prev == kNasal ? "b" : "β", kOther); break;
      case 'd': put(prev == kPause || prev == kNasal || prev == kLateral ? "d" : esSoftD(), kOther); break;
      case 'g':
        if (soft(i)) put("x", kOther);
        else put(prev == kPause || prev == kNasal ? "ɡ" : esSoftG(), kOther);
        break;
      case 'c':
        if (nx == 'h') { put("ʧ", kOther); ++i; }
        else if (soft(i)) put(castilian ? "θ" : "s", kOther);
        else put("k", kOther);
        break;
      case 'z': put(castilian ? "θ" : "s", kOther); break;
      case 'q': case 'k': put("k", kOther); break;
      case 'j': put("x", kOther); break;
      case 'h': break;
      case 'l':
        if (nx == 'l') { put(kPalatalL ? "ʎ" : "ʝ", kPalatalL ? kLateral : kOther); ++i; }
        else put("l", kLateral);
        break;
      case kNTi: put("ɲ", kNasal); break;
      case 'm': put("m", kNasal); break;
      case 'n': {
        const char32_t nl = nextLetter(i);
        const bool velar = in(nl, "kqgj") || (nl == 'c' && i + 2 < n && w[i + 1] == 'c' &&
                                              !(baseOf(w[i + 2]) == 'e' || baseOf(w[i + 2]) == 'i') && w[i + 2] != 'h');
        put(in(nl, "pbvm") ? "m" : velar ? "ŋ" : "n", kNasal);
        break;
      }
      case 'r':
        if (nx == 'r') { put("r", kOther); ++i; }
        else if (i == 0 || in(w[i - 1], "nls")) put("r", kOther);
        else put("ɾ", kOther);
        break;
      case 's': put(in(nextLetter(i), "bdgvmnlr") ? "z" : "s", kOther); break;
      case 'x':
        if (kXasJ.count(w)) put("x", kOther);
        else if (i == 0) put("s", kOther);
        else { put("k", kOther); put("s", kOther); }
        break;
      case 'y': put("ʝ", kOther); break;
      case 'p':
        if (i == 0 && nx == 's') break;  // (psicología)
        put("p", kOther);
        break;
      case 't': put("t", kOther); break;
      case 'f': put("f", kOther); break;
      case 'w': put("w", kOther); break;
      case kCed: put("s", kOther); break;
      default: break;
    }
  }
  return tokensOf(out);
}

std::vector<std::string> esLatinAmerica(std::string_view word, std::string_view) { return spanish(word, false); }
std::vector<std::string> esSpain(std::string_view word, std::string_view) { return spanish(word, true); }

// ---------------------------------------------------------------------------------------------------------------
// Portuguese.

// The words said without stress (a final e, o of theirs reduced as an unstressed word's last vowel).
const char* const kPtClitic[] = {"o", "a", "os", "as", "um", "uns", "de", "do", "da", "dos", "das", "em", "no", "na",
                                 "nos", "nas", "num", "por", "ao", "aos", "à", "às", "me", "te", "se", "lhe", "lhes",
                                 "vos", "que", "e", "mas", "ou", "nem", "com", "pra", "pro", nullptr};
const std::set<U>& ptClitic() {
  static const std::set<U> s = [] {
    std::set<U> r;
    for (const char* const* w = kPtClitic; *w; ++w) r.insert(decode(*w));
    return r;
  }();
  return s;
}

bool endsWith(const U& w, const char* t) {
  const U u = decode(t);
  return w.size() >= u.size() && w.compare(w.size() - u.size(), u.size(), u) == 0;
}
bool hasAt(const U& w, size_t at, const char* t) {
  const U u = decode(t);
  return at + u.size() <= w.size() && w.compare(at, u.size(), u) == 0;
}

// A stressed e or o without an accent, not nasal and not in a diphthong: open (ɛ ɔ) or closed (e o)? By a list of
// common words, the word before (a verb's cue: "eu gosto" ɔ, "o gosto" o), the ending, and the masculine -o's
// closing (novo o, nova ɔ).
bool ptOpen(const U& w, size_t p, const U& prevWord) {
  const bool isE = baseOf(w[p]) == 'e';
  static const std::set<U> kOpenE = wordSet(
      {"belo", "belos", "velho", "velha", "velhos", "velhas", "credo", "levo", "eco", "martelo", "castelo", "castelos",
       "amarelo", "amarelos", "chinelo", "singelo", "anelo", "elo", "duelo", "flagelo", "paralelo", "violoncelo",
       "peço", "meço", "impeço", "dez", "mulher", "mulheres", "colher", "qualquer", "quer", "talher", "sequer",
       "requer", "sete", "fizer", "quiser", "puder", "tiver", "estiver", "disser", "vier", "der", "souber", "trouxer",
       "couber", "puser", "fizeram", "disseram", "puderam", "tiveram", "estiveram", "quiseram", "vieram", "deram",
       "souberam", "trouxeram", "eram", "reza", "rezo", "preza", "despreza", "pesa", "inveja", "invejo", "começa",
       "começam", "peça", "meça", "impeça", "tropeça", "pede", "pedem", "mede", "impede", "despede", "sucede", "cede",
       "excede", "concede", "procede", "erva", "ingresso", "sexo", "nexo", "complexo", "reflexo", "anexo", "ferro",
       "terra", "guerra", "serra", "ela", "elas", "dela", "delas", "nela", "nelas", "aquela", "aquelas", "esta",
       "estas", "essa", "essas", "desta", "dessa", "nesta", "nessa", "certo", "certa", "perto", "aberto", "aberta",
       "deserto", "eterno", "eterna", "inverno", "moderno", "inferno", "universo", "verso", "versos", "resto",
       "gesto", "secreto", "completo", "completa", "discreto", "concreto", "direto", "direta", "objeto", "projeto",
       "afeto", "teto", "neto", "neta", "inseto", "quieto", "quieta", "sincero", "zero", "quero", "espero", "céu",
       "mel", "papel", "cruel", "fiel", "pele", "leve", "neve", "breve", "deve", "devem", "bebe", "recebe", "percebe",
       "festa", "sucesso", "progresso", "regresso", "confesso", "pressa", "promessa", "conversa", "pedra", "pedras",
       "febre"});
  static const std::set<U> kClosedE = wordSet(
      {"ele", "eles", "este", "estes", "esse", "esses", "aquele", "aqueles", "dele", "deles", "nele", "neles", "deste",
       "desse", "neste", "nesse", "daquele", "naquele", "sede", "rede", "redes", "parede", "paredes", "verde",
       "verdes", "esquerda", "esquerdo", "cerca", "cerco", "berço", "terço", "nervo", "acervo", "termo", "enfermo",
       "ermo", "perda", "perdas", "estrela", "estrelas", "seda", "vereda", "alameda", "labareda", "preto", "preta",
       "pretos", "pretas", "violeta", "borboleta", "borboletas", "planeta", "caneta", "gaveta", "careta", "chupeta",
       "cometa", "trombeta", "soneto", "coreto", "esqueleto", "amuleto", "folheto", "libreto", "chega", "chegam",
       "seco", "seca", "beco", "cesto", "cesta", "teve", "esteve", "obteve", "manteve", "deteve", "cera", "pera",
       "medo", "letra", "letras", "negro", "negra", "mesmo", "mesma", "sexta", "texto", "ser", "ter", "ver", "ler",
       "crer", "fez", "vez", "talvez", "três", "cabelo", "cabelos", "gelo", "pelo", "zelo", "apelo", "modelo",
       "camelo", "cotovelo", "pesadelo", "novelo", "cedo", "dedo", "segredo", "brinquedo", "enredo", "desejo",
       "beijo", "vejo", "seja", "esteja", "deseja", "igreja", "cereja", "cerveja", "veja", "mesa", "beleza",
       "tristeza", "certeza", "natureza", "pureza", "cabeça", "pareça", "esqueça", "mereça", "conheça", "fresco",
       "fresca", "desde", "besta", "crespo", "gesso", "comeram", "viveram", "beberam"});
  static const std::set<U> kOpenO = wordSet(
      {"nosso", "nossos", "vosso", "vossos", "posso", "modo", "modos", "logo", "copo", "copos", "foco", "adoro",
       "imploro", "moro", "demoro", "volto", "colo", "solo", "polo", "novos", "olhos", "fogos", "corpos", "portos",
       "ovos", "povos", "jogos", "mortos", "tortos", "ossos", "poços", "postos", "esforços", "socorros", "fornos",
       "grossos", "miolos", "caroços", "destroços", "reforços", "corvos", "porcos", "troços", "melhor", "pior",
       "maior", "menor", "redor", "suor", "arredor", "melhores", "maiores", "piores", "menores", "olha", "olham",
       "molha", "pode", "podem", "sol", "voz", "hora", "horas", "agora", "fora", "embora", "bossa", "nossa",
       "nossas", "vossa", "rosa", "rosas", "prosa", "nova", "novas", "porta", "portas", "morte", "sorte", "forte",
       "fortes", "norte", "gosta", "gostam", "chora", "choram", "mora", "volta", "voltam", "roda", "moda", "nota",
       "notas"});
  static const std::set<U> kClosedO = wordSet(
      {"boca", "bocas", "moça", "moças", "força", "forças", "toda", "todas", "todo", "todos", "doce", "doces", "hoje",
       "sobre", "torre", "torres", "bolsa", "folha", "folhas", "escolha", "sopa", "gota", "gotas", "garota", "garotas",
       "cebola", "poça", "rolha", "mosca", "gorda", "ostra", "loba", "boba", "esposa", "esposas", "raposa",
       "mariposa", "arroz", "algoz", "foram", "outra", "outro", "roxa", "coxa", "moscas", "lobos", "bobos", "rostos",
       "gostos", "bolos", "esposos", "moços", "flores", "amores", "dores", "cores", "senhores", "cantores", "pela",
       "pelas"});
  // (a word that is a noun with the closed vowel and a verb's first person with the open one: the verb after eu,
  // não, me, te, se, já, só, que, quando, sempre, nunca)
  static const std::set<U> kNounOrVerb = wordSet({"choro", "gosto", "olho", "jogo", "toco", "acordo", "troco", "sopro",
                                                  "namoro", "começo", "peso", "erro", "governo", "apelo", "sossego",
                                                  "emprego", "desespero", "apego", "aperto", "conserto", "esforço",
                                                  "almoço", "consolo", "gozo", "rogo"});
  static const std::set<U> kVerbCue = wordSet({"eu", "não", "me", "te", "se", "já", "só", "que", "quando", "sempre",
                                               "nunca", "nem", "também", "lhe", "ainda", "tanto", "como"});
  if (kNounOrVerb.count(w)) return kVerbCue.count(prevWord) > 0;
  if ((isE ? kOpenE : kOpenO).count(w)) return true;
  if ((isE ? kClosedE : kClosedO).count(w)) return false;
  const size_t n = w.size();
  const char32_t nx = p + 1 < n ? w[p + 1] : 0, nx2 = p + 2 < n ? w[p + 2] : 0;
  if (nx == 'm' || nx == 'n') return false;  // (before a nasal: closed; "tenho", "sonho", "nome", "pena")
  U t = w.substr(p);  // (from the vowel to the word's end)
  auto tail = [&](std::initializer_list<const char*> ts) {
    for (const char* x : ts)
      if (t == decode(x)) return true;
    return false;
  };
  if (isE) {
    if (tail({"er", "ez", "ês", "es"})) return false;
    if (tail({"el", "éis"})) return true;
    if (!t.empty() && t.back() == 's' && t.size() > 2) t.pop_back();  // (a plural's s)
    if (tail({"eza", "esa", "eja", "ejo", "elho", "elha", "eça", "eço", "ede", "edo", "esmo", "esma", "ete", "eram",
              "elo"}))
      return false;
    if (tail({"ela", "era", "ero", "erra", "erro", "eve", "eva", "ebre", "esta", "este", "esto", "ece", "eca", "eco",
              "ega", "eta", "eto", "ebe", "essa", "esso", "esse", "edra", "eda", "ele"}))
      return true;
    if (nx == 'r' && nx2 && !baseOf(nx2) && nx2 != 'r') return true;  // (certo, perto, eterno, verso)
    if (nx == 'l' && nx2 && !baseOf(nx2) && nx2 != 'h') return true;  // (selva)
    if (nx == 'x') return nx2 && baseOf(nx2);                        // (mexe ɛ; sexta, texto e)
    return !(w.back() == 'o' || endsWith(w, "os"));                  // (medo e; festa, leve ɛ)
  }
  if (tail({"osos", "osas", "osa"})) return true;
  if (tail({"or", "ores", "oso"})) return false;
  if (tail({"ol", "oz", "óis"})) return true;
  if (nx == 'a') return false;          // (boa, pessoa, voa, Lisboa)
  if (w.back() == 'o') return false;    // (novo, fogo, corpo, porto, morto)
  if (endsWith(w, "os")) return false;  // (todos, lobos; the plurals that open are listed)
  return true;                          // (nova, porta, sorte, hora, pode)
}

// x between vowels or before a vowel: ʃ, s, z or ks.
const char* ptX(const U& w, size_t i) {
  static const std::set<U> kKs = wordSet({"táxi", "taxi", "sexo", "fixo", "fixa", "fixar", "nexo", "complexo",
                                          "complexa", "reflexo", "anexo", "oxigênio", "tóxico", "boxe", "flexão",
                                          "crucifixo", "ortodoxo", "paradoxo", "léxico", "axila", "conexão", "fluxo",
                                          "sufixo", "prefixo", "sexual", "maxilar", "saxofone"});
  static const std::set<U> kS = wordSet({"próximo", "próxima", "próximos", "máximo", "máxima", "auxílio", "auxiliar",
                                         "trouxe", "trouxeram", "trouxer", "sintaxe", "aproximar", "aproxima"});
  if (kKs.count(w)) return "ks";
  if (kS.count(w)) return "s";
  if (i == 0) return "ʃ";
  if (i == 1 && w[0] == 'e' && w.size() > 2 && baseOf(w[2])) return "z";  // (exame, exemplo, existe)
  if (i == 1 && w[0] == kECi) return "z";                                 // (êxito)
  if (i == 3 && hasAt(w, 0, "inex")) return "z";
  return "ʃ";
}

std::vector<std::string> portuguese(std::string_view word, std::string_view prevText, bool eu) {
  // The strong r (rr, a word's first r, r after n l s): Brazil 0 h, 1 x; Portugal's is ʁ.
  static const int kStrongR = static_cast<int>(param("PT_STRONG_R", 0.0f));
  // Brazil's r closing a syllable: 0 the tap (São Paulo, the South), 1 as the strong r (Rio).
  static const int kCodaR = static_cast<int>(param("PT_CODA_R", 0.0f));
  // Brazil's s closing a syllable: 0 s (most of Brazil), 1 ʃ (Rio's chiado).
  static const int kChiado = static_cast<int>(param("PT_CODA_S", 0.0f));
  const U w = lettersOf(word), prevWord = lettersOf(prevText);
  const bool clitic = ptClitic().count(w) > 0;
  const size_t n = w.size();
  const char* const strongR = eu ? "ʁ" : kStrongR ? "x" : "h";
  std::vector<char> isV(n, 0), silent(n, 0), glideU(n, 0), nasalCoda(n, 0), nuc(n, 0);
  for (size_t i = 0; i < n; ++i) isV[i] = baseOf(w[i]) != 0 || w[i] == 'y';
  static const char* const kKw[] = {"tranquil", "cinquent", "frequen", "sequên", "sequen", "eloquen", "aguent",
                                    "linguiç", "pinguim", "sagui", "arguir", "delinqu", "equestre", "ubiqu"};
  for (size_t i = 1; i + 1 < n; ++i) {
    if (!(w[i] == 'u' || w[i] == kUDi) || !(w[i - 1] == 'q' || w[i - 1] == 'g')) continue;
    const char b = baseOf(w[i + 1]);
    if (!b) continue;
    bool kw = w[i] == kUDi || b == 'a' || b == 'o';
    for (const char* stem : kKw) {
      const U s = decode(stem);
      const size_t at = w.find(s);
      if (at != U::npos && i >= at && i < at + s.size()) kw = true;
    }
    if (kw) glideU[i] = 1;  // (qua, quo, gua; tranquilo: the glide)
    else silent[i] = 1;     // (que, qui, gue, gui)
  }
  for (size_t i = 1; i < n; ++i)  // (m, n closing a syllable: the vowel before nasal, no consonant said)
    if ((w[i] == 'm' || w[i] == 'n') && isV[i - 1] && (i + 1 == n || (!isV[i + 1] && w[i + 1] != 'h'))) nasalCoda[i] = 1;
  auto vowelAt = [&](size_t j) { return j < n && isV[j] && !silent[j]; };
  auto codaAt = [&](size_t j) { return j < n && !isV[j] && (j + 1 == n || (!isV[j + 1] && w[j + 1] != 'h')); };
  // (the syllables' own vowels: every vowel letter, but an i or u after a vowel its glide (not before nh, a nasal
  // that closes the syllable, or an l r z that does: ra-i-nha, a-in-da, ca-ir, ju-iz), the e o after ã õ, the u of
  // qua)
  std::vector<size_t> nuclei;
  for (size_t i = 0; i < n; ++i) {
    if (!vowelAt(i)) continue;
    nuc[i] = 1;
    if (glideU[i]) { nuc[i] = 0; continue; }
    if (i == 0 || !vowelAt(i - 1) || !nuc[i - 1]) continue;
    const char32_t c = w[i], pv = w[i - 1];
    const char b = c == 'y' ? 'i' : baseOf(c);
    if ((pv == kATi || pv == kOTi) && (c == 'e' || c == 'o' || c == 'i')) { nuc[i] = 0; continue; }
    if (!(c == 'i' || c == 'u' || c == 'y')) continue;
    if (b == baseOf(pv)) continue;
    if (i + 2 < n && w[i + 1] == 'n' && w[i + 2] == 'h') continue;
    if (i + 1 < n && nasalCoda[i + 1]) continue;
    if (i + 1 < n && in(w[i + 1], "lrz") && codaAt(i + 1)) continue;
    if (c == 'i' && i + 2 == n && w[i + 1] == 'u') continue;  // (caiu, saiu)
    nuc[i] = 0;
  }
  for (size_t i = 0; i < n; ++i)
    if (nuc[i]) nuclei.push_back(i);
  int stressAt = -1;
  for (size_t p : nuclei)
    if (accentMark(w[p])) { stressAt = static_cast<int>(p); break; }
  if (stressAt < 0)
    for (size_t p : nuclei)
      if (w[p] == kATi || w[p] == kOTi) stressAt = static_cast<int>(p);
  if (stressAt < 0 && !nuclei.empty()) {
    U t = w;
    if (t.size() > 1 && t.back() == 's') t.pop_back();
    const char32_t last = t.back();
    const bool penult = last == 'a' || last == 'e' || last == 'o' || endsWith(t, "am") || endsWith(t, "em") ||
                        endsWith(t, "en");
    const size_t m = nuclei.size();
    stressAt = static_cast<int>(nuclei[penult && m >= 2 ? m - 2 : m - 1]);
  }
  const bool mono = nuclei.size() <= 1;
  if (clitic && mono) stressAt = -1;
  const size_t lastNuc = nuclei.empty() ? 0 : nuclei.back();
  const bool muito = hasAt(w, 0, "muit") && n <= 6;
  // --- The vowels.
  std::vector<std::vector<Seg>> at(n);
  auto vowel = [](const char* ipa, bool nucleus = true) {
    Seg s;
    s.ipa = ipa;
    s.vowel = true;
    s.nuc = nucleus;
    return s;
  };
  auto offglideAfter = [&](size_t i, char which) {  // (the vowel at i has the glide i or u after it)
    return i + 1 < n && vowelAt(i + 1) && !nuc[i + 1] && !glideU[i + 1] && baseOf(w[i + 1]) == which;
  };
  auto lastOrBeforeS = [&](size_t i) { return i + 1 == n || (i + 2 == n && w[i + 1] == 's'); };
  for (size_t i = 0; i < n; ++i) {
    if (!vowelAt(i)) continue;
    const char32_t c = w[i];
    const char b = c == 'y' ? 'i' : baseOf(c);
    const bool stressed = static_cast<int>(i) == stressAt;
    const bool nasal = c == kATi || c == kOTi || (i + 1 < n && nasalCoda[i + 1]) || (muito && (i == 1 || i == 2));
    const bool finalNuc = nuc[i] && i == lastNuc && !stressed;
    const bool nasalOnset = i + 1 < n && (w[i + 1] == 'm' || w[i + 1] == 'n') && !nasalCoda[i + 1];
    Seg s;
    if (!nuc[i]) {  // (a glide: the u of qua, the i or u after a vowel, the e or o after ã õ)
      const bool afterTilde = i > 0 && (w[i - 1] == kATi || w[i - 1] == kOTi);
      const char g = glideU[i] ? 'u' : afterTilde ? (c == 'o' ? 'u' : 'i') : b;
      if (eu && g == 'u' && !glideU[i] && i > 0 && baseOf(w[i - 1]) == 'o' && !afterTilde) continue;  // (Portugal: ou is o)
      at[i].push_back(vowel(g == 'u' ? (afterTilde ? "ũ" : "u") : (afterTilde || muito ? "ĩ" : "i"), false));
      continue;
    }
    switch (b) {
      case 'a':
        if (nasal) {
          s = vowel("ʌ̃");
          s.stressed = stressed;
          at[i].push_back(s);
          if (c == 'a' && i + 2 == n && w[i + 1] == 'm' && !stressed) at[i].push_back(vowel("ũ", false));  // (-am: ɐ̃w̃, "falam")
          continue;
        }
        if (c == kAAc || c == kAGr) s = vowel("a");
        else if (c == kACi || (stressed && nasalOnset)) s = vowel("ʌ");  // (â; a stressed a before m n nh: cama, ano, banho)
        else if (stressed) s = vowel("a");
        else if (eu) s = (i + 1 < n && w[i + 1] == 'l' && codaAt(i + 1)) || offglideAfter(i, 'i') || offglideAfter(i, 'u') ? vowel("a") : vowel("ɐ");
        else s = finalNuc && !(mono && clitic) && lastOrBeforeS(i) ? vowel("ɐ") : vowel("a");
        break;
      case 'e': {
        const bool finalEm = i + 1 < n && nasalCoda[i + 1] && (i + 2 == n || (i + 3 == n && w[i + 2] == 's'));
        if (nasal) {
          s = vowel(finalEm && eu ? "ʌ̃" : "ẽ");
          s.stressed = stressed;
          at[i].push_back(s);
          if (finalEm) at[i].push_back(vowel("ĩ", false));  // (-em, -ens: ẽj̃; Portugal ɐ̃j̃)
          continue;
        }
        if (c == kEAc || c == kEGr) s = vowel("ɛ");
        else if (c == kECi) s = vowel("e");
        else if (offglideAfter(i, 'i')) s = eu ? vowel("ʌ") : vowel("e");  // (ei; Lisbon's ɐj)
        else if (offglideAfter(i, 'u')) s = vowel("e");
        else if (stressed) {
          const bool open = ptOpen(w, i, prevWord);
          if (eu && !open && i + 2 < n && (w[i + 1] == 'n' || w[i + 1] == 'l') && w[i + 2] == 'h') s = vowel("ʌ");  // (tenho, espelho: Lisbon; velho ɛ)
          else s = vowel(open ? "ɛ" : "e");
        } else if (!eu) {
          const bool raised = ((finalNuc || (mono && clitic)) && lastOrBeforeS(i)) ||
                              (i == 0 && n > 2 && (w[1] == 's' || w[1] == 'x') && !isV[2]);
          s = vowel(raised ? "i" : "e");
        } else {
          const bool initialS = i == 0 && n > 2 && (w[1] == 's' || w[1] == 'x') && !isV[2];
          const bool toI = (i == 0 && !initialS) || (i + 1 < n && vowelAt(i + 1));
          s = vowel(toI ? "i" : "ɨ");
        }
        break;
      }
      case 'i': s = vowel(nasal ? "ĩ" : "i"); break;
      case 'o':
        if (nasal) s = vowel("õ");
        else if (c == kOAc || c == kOGr) s = vowel("ɔ");
        else if (c == kOCi) s = vowel("o");
        else if (offglideAfter(i, 'u') || offglideAfter(i, 'i')) s = vowel("o");
        else if (stressed) s = vowel(ptOpen(w, i, prevWord) ? "ɔ" : "o");
        else {
          const bool final = (finalNuc || (mono && clitic)) && lastOrBeforeS(i);
          const bool toU = final || (eu && i != 0 && !(i + 1 < n && w[i + 1] == 'l' && codaAt(i + 1)));
          s = vowel(toU ? "u" : "o");
        }
        break;
      default: s = vowel(nasal ? "ũ" : "u"); break;
    }
    s.stressed = stressed;
    at[i].push_back(s);
  }
  // --- The consonants, and all in order.
  auto startsI = [&](size_t j) { return j < n && !at[j].empty() && at[j].front().ipa[0] == 'i'; };
  auto codaSib = [&](size_t i) -> const char* {  // (s z x closing a syllable, by the sound after it in the word)
    char32_t nl = 0;
    for (size_t j = i + 1; j < n && !nl; ++j)
      if (w[j] != 'h') nl = w[j];
    if (nl && (baseOf(nl) || nl == 'y')) return "z";
    const bool voiced = in(nl, "bdgvmnlrzj");
    if (eu || kChiado) return voiced ? "ʒ" : "ʃ";
    return voiced ? "z" : "s";
  };
  std::vector<Seg> out;
  auto put = [&](const char* ipa) { out.push_back(cons(ipa)); };
  for (size_t i = 0; i < n; ++i) {
    const char32_t c = w[i];
    const char32_t nx = i + 1 < n ? w[i + 1] : 0;
    if (isV[i]) {
      for (const Seg& s : at[i]) out.push_back(s);
      continue;
    }
    const bool coda = codaAt(i);
    switch (c) {
      case 'b': put("b"); break;
      case 'p': put("p"); break;
      case 'f': put("f"); break;
      case 'v': case 'w': put("v"); break;
      case 'k': case 'q': put("k"); break;
      case 't': put(!eu && startsI(i + 1) ? "ʧ" : "t"); break;
      case 'd': put(!eu && startsI(i + 1) ? "ʤ" : "d"); break;
      case 'c':
        if (nx == 'h') { put("ʃ"); ++i; }
        else if (baseOf(nx) == 'e' || baseOf(nx) == 'i') put("s");
        else put("k");
        break;
      case kCed: put("s"); break;
      case 'g': put(baseOf(nx) == 'e' || baseOf(nx) == 'i' ? "ʒ" : "ɡ"); break;
      case 'j': put("ʒ"); break;
      case 'h': break;
      case 'l':
        if (nx == 'h') { put("ʎ"); ++i; }
        else if (coda && !eu) {  // (Brazil: the l that closes a syllable is the glide u̯; after u it is lost in it)
          if (i > 0 && baseOf(w[i - 1]) != 'u' && !out.empty() && out.back().vowel && out.back().nuc)
            out.push_back(vowel("u", false));
        } else {
          put("l");
        }
        break;
      case 'm':
        if (!nasalCoda[i]) put("m");
        break;
      case 'n':
        if (nx == 'h') { put("ɲ"); ++i; }
        else if (!nasalCoda[i]) put("n");
        break;
      case 'r':
        if (nx == 'r') { put(strongR); ++i; }
        else if (i == 0 || in(w[i - 1], "nls")) put(strongR);
        else if (coda) put(!eu && kCodaR ? strongR : "ɾ");
        else put("ɾ");
        break;
      case 's':
        if (nx == 's') { put("s"); ++i; }
        else if ((nx == 'c' && i + 2 < n && (baseOf(w[i + 2]) == 'e' || baseOf(w[i + 2]) == 'i')) || nx == kCed) {
          if (eu) put("ʃ");  // (Portugal: nascer ʃs; Brazil: s)
        } else if (coda) put(codaSib(i));
        else if (i == 0) put("s");
        else put(isV[i - 1] && !silent[i - 1] ? "z" : "s");  // (between vowels z: casa, rosa)
        break;
      case 'z': put(coda ? codaSib(i) : "z"); break;
      case 'x':
        if (i + 1 == n) { put("k"); put("s"); }
        else if (coda) {
          if (nx == 'c' && i + 2 < n && (baseOf(w[i + 2]) == 'e' || baseOf(w[i + 2]) == 'i')) { if (eu) put("ʃ"); }  // (exceto)
          else put(codaSib(i));
        } else {
          const std::string x = ptX(w, i);
          if (x == "ks") { put("k"); put("s"); }
          else put(x == "s" ? "s" : x == "z" ? "z" : "ʃ");
        }
        break;
      default: break;
    }
  }
  return tokensOf(out);
}

std::vector<std::string> ptBrazil(std::string_view word, std::string_view prev) { return portuguese(word, prev, false); }
std::vector<std::string> ptPortugal(std::string_view word, std::string_view prev) { return portuguese(word, prev, true); }

// ---------------------------------------------------------------------------------------------------------------
// Across words.

// The first sound of a word's sounds past its stress mark (its index; the size if none).
size_t firstSound(const std::vector<std::string>& w) {
  size_t f = 0;
  while (f < w.size() && (w[f] == "ˈ" || w[f] == "ˌ")) ++f;
  return f;
}
// Whether the last sound (a vowel) is the word's stressed one: the mark after the vowel before it.
bool lastStressed(const std::vector<std::string>& w) {
  for (size_t k = w.size() - 1; k-- > 0;) {
    if (w[k] == "ˈ") return true;
    if (ipaVowel(w[k])) return false;
  }
  return false;
}
std::string bare(const std::string& v) {  // (a vowel without its nasal tilde)
  const size_t t = v.find("̃");
  return t == std::string::npos ? v : v.substr(0, t);
}

// Sinalefa: an unstressed vowel at a's end meeting b's first vowel (LANG_SINALEFA 0: each word's vowels its own).
void sinalefa(std::vector<std::string>& a, std::vector<std::string>& b, bool portuguese) {
  static const float kOn = param("LANG_SINALEFA", 1.0f);
  if (kOn <= 0 || a.empty() || !ipaVowel(a.back())) return;
  const size_t f = firstSound(b);
  if (f >= b.size() || !ipaVowel(b[f])) return;
  const bool aStressed = lastStressed(a), bStressed = f > 0;
  if (portuguese && a.back() == "ɐ" && !aStressed) { a.pop_back(); return; }  // (minha alma)
  if (bare(a.back()) == bare(b[f])) {  // (the same vowel twice: one; the stressed one stays)
    if (!aStressed) a.pop_back();
    else if (!bStressed) b.erase(b.begin() + static_cast<long>(f));
    return;
  }
  if (!aStressed && (a.back() == "i" || a.back() == "u")) a.back() = a.back() == "i" ? "j" : "w";  // (mi alma, de amor)
}

bool oneOf(const std::string& s, std::initializer_list<const char*> set) {
  for (const char* x : set)
    if (s == x) return true;
  return false;
}

// Spanish: b d g after a sound other than a pause or a nasal (d: or l) the approximants; a final s before a voiced
// consonant z; a final n by the next consonant's place; sinalefa.
void esSandhi(std::vector<std::vector<std::string>>& words) {
  for (size_t i = 1; i < words.size(); ++i) {
    size_t p = i;
    while (p > 0 && words[p - 1].empty()) --p;
    if (p == 0 || words[i].empty()) continue;
    std::vector<std::string>& a = words[p - 1];
    std::vector<std::string>& b = words[i];
    const size_t f = firstSound(b);
    if (f >= b.size()) continue;
    std::string& first = b[f];
    const std::string& last = a.back();
    const bool nasal = oneOf(last, {"m", "n", "ɲ", "ŋ"});
    if (oneOf(first, {"b", "d", "ɡ"}) && !nasal && !(first == "d" && oneOf(last, {"l", "ʎ"})))
      first = first == "b" ? "β" : first == "d" ? esSoftD() : esSoftG();
    if (last == "s" && oneOf(first, {"b", "d", "ɡ", "β", "ð̞", "ɣ̞", "ð", "ɣ", "m", "n", "ɲ", "l", "ʎ", "r", "ɾ", "ʝ"})) a.back() = "z";
    if (last == "n" && oneOf(first, {"p", "b", "β", "m"})) a.back() = "m";
    if (last == "n" && oneOf(first, {"k", "ɡ", "ɣ̞", "ɣ", "x"})) a.back() = "ŋ";
    sinalefa(a, b, false);
  }
}

// Portuguese: a final s (ʃ) before the next word's vowel z, before its voiced consonant z (Portugal, Rio: ʒ);
// sinalefa.
void ptSandhi(std::vector<std::vector<std::string>>& words, bool eu) {
  static const int kChiado = static_cast<int>(param("PT_CODA_S", 0.0f));
  for (size_t i = 1; i < words.size(); ++i) {
    size_t p = i;
    while (p > 0 && words[p - 1].empty()) --p;
    if (p == 0 || words[i].empty()) continue;
    std::vector<std::string>& a = words[p - 1];
    std::vector<std::string>& b = words[i];
    const size_t f = firstSound(b);
    if (f >= b.size()) continue;
    if (a.back() == "s" || a.back() == "ʃ") {
      if (ipaVowel(b[f]) || b[f] == "j" || b[f] == "w") a.back() = "z";
      else if (oneOf(b[f], {"b", "d", "ɡ", "v", "z", "ʒ", "m", "n", "ɲ", "l", "ʎ", "ɾ", "r", "ʁ", "ʤ"}))
        a.back() = eu || kChiado ? "ʒ" : "z";
    }
    sinalefa(a, b, true);
  }
}
void ptBrSandhi(std::vector<std::vector<std::string>>& words) { ptSandhi(words, false); }
void ptPtSandhi(std::vector<std::vector<std::string>>& words) { ptSandhi(words, true); }

// ---------------------------------------------------------------------------------------------------------------
// Numbers.

const char* const kEsUnits[30] = {"cero", "uno", "dos", "tres", "cuatro", "cinco", "seis", "siete", "ocho", "nueve",
                                  "diez", "once", "doce", "trece", "catorce", "quince", "dieciséis", "diecisiete",
                                  "dieciocho", "diecinueve", "veinte", "veintiuno", "veintidós", "veintitrés",
                                  "veinticuatro", "veinticinco", "veintiséis", "veintisiete", "veintiocho",
                                  "veintinueve"};
const char* const kEsTens[10] = {"", "", "", "treinta", "cuarenta", "cincuenta", "sesenta", "setenta", "ochenta",
                                 "noventa"};
const char* const kEsHundreds[10] = {"", "ciento", "doscientos", "trescientos", "cuatrocientos", "quinientos",
                                     "seiscientos", "setecientos", "ochocientos", "novecientos"};

void esBelow1000(unsigned n, std::vector<std::string>& out) {
  const unsigned h = n / 100, r = n % 100;
  if (h) out.push_back(h == 1 && r == 0 ? "cien" : kEsHundreds[h]);
  if (!r) return;
  if (r < 30) {
    out.push_back(kEsUnits[r]);
  } else {
    out.push_back(kEsTens[r / 10]);
    if (r % 10) { out.push_back("y"); out.push_back(kEsUnits[r % 10]); }
  }
}
// (before mil, millón: uno is un, veintiuno veintiún)
void esApocope(std::vector<std::string>& out, size_t from) {
  if (out.size() <= from) return;
  if (out.back() == "uno") out.back() = "un";
  else if (out.back() == "veintiuno") out.back() = "veintiún";
}

void esSpell(unsigned long long n, std::vector<std::string>& out) {
  if (n == 0) { out.push_back("cero"); return; }
  if (n >= 1000000) {
    const unsigned long long m = n / 1000000;
    if (m == 1) { out.push_back("un"); out.push_back("millón"); }
    else { const size_t from = out.size(); esSpell(m, out); esApocope(out, from); out.push_back("millones"); }
    n %= 1000000;
    if (!n) return;
  }
  if (n >= 1000) {
    const unsigned k = static_cast<unsigned>(n / 1000);
    if (k > 1) { const size_t from = out.size(); esBelow1000(k, out); esApocope(out, from); }
    out.push_back("mil");
    n %= 1000;
    if (!n) return;
  }
  esBelow1000(static_cast<unsigned>(n), out);
}

void ptSpell(unsigned long long n, std::vector<std::string>& out, bool eu) {
  static const char* const kBr[20] = {"zero", "um", "dois", "três", "quatro", "cinco", "seis", "sete", "oito", "nove",
                                      "dez", "onze", "doze", "treze", "catorze", "quinze", "dezesseis", "dezessete",
                                      "dezoito", "dezenove"};
  static const char* const kTens[10] = {"", "", "vinte", "trinta", "quarenta", "cinquenta", "sessenta", "setenta",
                                        "oitenta", "noventa"};
  static const char* const kHundreds[10] = {"", "cento", "duzentos", "trezentos", "quatrocentos", "quinhentos",
                                            "seiscentos", "setecentos", "oitocentos", "novecentos"};
  auto unit = [&](unsigned u) -> const char* {
    if (eu && u == 16) return "dezasseis";
    if (eu && u == 17) return "dezassete";
    if (eu && u == 19) return "dezanove";
    return kBr[u];
  };
  auto below1000 = [&](unsigned v) {
    const unsigned h = v / 100, r = v % 100;
    if (h) out.push_back(h == 1 && r == 0 ? "cem" : kHundreds[h]);
    if (!r) return;
    if (h) out.push_back("e");
    if (r < 20) {
      out.push_back(unit(r));
    } else {
      out.push_back(kTens[r / 10]);
      if (r % 10) { out.push_back("e"); out.push_back(unit(r % 10)); }
    }
  };
  // ("e" before the rest when it is under 100 or whole hundreds: mil e quinhentos, mil duzentos e trinta)
  auto joinRest = [&](unsigned long long rest) {
    if (rest && (rest < 100 || (rest < 1000 && rest % 100 == 0))) out.push_back("e");
  };
  if (n == 0) { out.push_back("zero"); return; }
  if (!eu && n >= 1000000000ull) {
    const unsigned long long b = n / 1000000000ull;
    if (b == 1) { out.push_back("um"); out.push_back("bilhão"); }
    else { ptSpell(b, out, eu); out.push_back("bilhões"); }
    n %= 1000000000ull;
    joinRest(n);
    if (!n) return;
  }
  if (n >= 1000000) {
    const unsigned long long m = n / 1000000;
    if (m == 1) { out.push_back("um"); out.push_back("milhão"); }
    else { ptSpell(m, out, eu); out.push_back("milhões"); }
    n %= 1000000;
    joinRest(n);
    if (!n) return;
  }
  if (n >= 1000) {
    const unsigned k = static_cast<unsigned>(n / 1000);
    if (k > 1) below1000(k);
    out.push_back("mil");
    n %= 1000;
    joinRest(n);
    if (!n) return;
  }
  below1000(static_cast<unsigned>(n));
}
void ptBrSpell(unsigned long long n, std::vector<std::string>& out) { ptSpell(n, out, false); }
void ptPtSpell(unsigned long long n, std::vector<std::string>& out) { ptSpell(n, out, true); }

// ---------------------------------------------------------------------------------------------------------------
// Abbreviations, letters, question words, settings.

const char* const kEsAbbrev[][2] = {
    {"sr", "señor"}, {"sra", "señora"}, {"srta", "señorita"}, {"sres", "señores"}, {"dr", "doctor"},
    {"dra", "doctora"}, {"ud", "usted"}, {"uds", "ustedes"}, {"etc", "etcétera"}, {"pág", "página"},
    {"núm", "número"}, {"tel", "teléfono"}, {"av", "avenida"}, {"aprox", "aproximadamente"}, {"prof", "profesor"},
    {"km", "kilómetros"}, {"kg", "kilos"}, {"cm", "centímetros"}, {"mm", "milímetros"}, {"min", "minutos"},
    {"h", "horas"}, {"ej", "ejemplo"}, {"sto", "santo"}, {"sta", "santa"}, {"dto", "departamento"}};
const char* const kEsMultiAbbrev[][2] = {{"p.ej.", "por ejemplo"}, {"ee.uu.", "estados unidos"}};
const char* const kEsLetterNames[26] = {"a", "be", "ce", "de", "e", "efe", "ge", "hache", "i", "jota", "ka", "ele",
                                        "eme", "ene", "o", "pe", "cu", "erre", "ese", "te", "u", "uve", "uve doble",
                                        "equis", "ye", "zeta"};
const char* const kEsWh[] = {"qué", "quién", "quiénes", "cuál", "cuáles", "dónde", "adónde", "cuándo", "cómo",
                             "cuánto", "cuánta", "cuántos", "cuántas", nullptr};

const char* const kPtAbbrev[][2] = {
    {"sr", "senhor"}, {"sra", "senhora"}, {"srta", "senhorita"}, {"dr", "doutor"}, {"dra", "doutora"},
    {"prof", "professor"}, {"profa", "professora"}, {"etc", "etcétera"}, {"pág", "página"}, {"n", "número"},
    {"nº", "número"}, {"tel", "telefone"}, {"av", "avenida"}, {"km", "quilômetros"}, {"kg", "quilos"},
    {"cm", "centímetros"}, {"mm", "milímetros"}, {"min", "minutos"}, {"h", "horas"}, {"ex", "exemplo"},
    {"sto", "santo"}, {"sta", "santa"}};
const char* const kPtMultiAbbrev[][2] = {{"v.exa.", "vossa excelência"}, {"p.ex.", "por exemplo"}};
const char* const kPtLetterNames[26] = {"a", "bê", "cê", "dê", "é", "efe", "gê", "agá", "i", "jota", "cá", "ele",
                                        "eme", "ene", "ó", "pê", "quê", "erre", "esse", "tê", "u", "vê", "dáblio",
                                        "xis", "ípsilon", "zê"};
const char* const kPtWh[] = {"quem", "qual", "quais", "onde", "aonde", "quando", "como", "quanto", "quanta",
                             "quantos", "quantas", "porquê", nullptr};

// The settings of both languages: strict IPA, a clear l, p t k without a breath puff.
void iberianSetup(Synth& s, const char* aspirateKnob) {
  s.setSpellingRules(false);  // the rules' phonemes come ready-made
  s.setIpaStrict(true);
  s.setDarkL(false);
  const float asp = param(aspirateKnob, 0.0f);  // 0: p t k unaspirated, as both languages have them
  s.setAspiration(asp > 0);
  static const float kFric = param("LANG_FRIC_GAIN", 4.5f);  // the frication level the English reader uses
  s.setFricationGain(kFric);
}
void esSetup(Synth& s) { iberianSetup(s, "ES_ASPIRATE"); }
void ptBrSetup(Synth& s) { iberianSetup(s, "PT_ASPIRATE"); }
void ptPtSetup(Synth& s) {
  iberianSetup(s, "PT_ASPIRATE");
  static const float kDark = param("PT_DARK_L", 1.0f);  // Portugal's l dark in every place (0: clear)
  if (kDark > 0) s.setDarkL(true);
}

}  // namespace

Language spanishLanguage(const char* code, bool spain) {
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = spain ? esSpain : esLatinAmerica;
  l.sandhi = esSandhi;
  l.sOnset = false;
  l.spell = esSpell;
  l.decimalWord = "coma";
  l.decimalSep = ',';
  l.groupSep = '.';
  l.abbrev = kEsAbbrev;
  l.abbrevCount = sizeof(kEsAbbrev) / sizeof(kEsAbbrev[0]);
  l.multiAbbrev = kEsMultiAbbrev;
  l.multiAbbrevCount = sizeof(kEsMultiAbbrev) / sizeof(kEsMultiAbbrev[0]);
  l.letterNames = kEsLetterNames;
  l.unstressed = kEsUnstressed;
  l.whFall = kEsWh;
  l.setup = esSetup;
  l.percentWords = "por ciento";
  l.andWord = "y";
  l.plusWord = "más";
  return l;
}

Language portugueseLanguage(const char* code, bool portugal) {
  Language l{};
  l.code = code;
  l.tables = nullptr;
  l.rules = portugal ? ptPortugal : ptBrazil;
  l.sandhi = portugal ? ptPtSandhi : ptBrSandhi;
  l.sOnset = false;
  l.spell = portugal ? ptPtSpell : ptBrSpell;
  l.decimalWord = "vírgula";
  l.decimalSep = ',';
  l.groupSep = '.';
  l.abbrev = kPtAbbrev;
  l.abbrevCount = sizeof(kPtAbbrev) / sizeof(kPtAbbrev[0]);
  l.multiAbbrev = kPtMultiAbbrev;
  l.multiAbbrevCount = sizeof(kPtMultiAbbrev) / sizeof(kPtMultiAbbrev[0]);
  l.letterNames = kPtLetterNames;
  l.unstressed = kPtClitic;
  l.whFall = kPtWh;
  l.setup = portugal ? ptPtSetup : ptBrSetup;
  l.percentWords = "por cento";
  l.andWord = "e";
  l.plusWord = "mais";
  return l;
}

}  // namespace puhuja
