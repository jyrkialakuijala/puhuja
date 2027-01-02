// Streaming front end: reads text from stdin (or the command line), writes
// mono float32 audio as a WAV file or as raw samples to stdout.
//
//   echo "aiaiai ouou" | ./puhuja -o out.wav
//   ./puhuja -r "aeiou" | aplay -f FLOAT_LE -r 48000 -c 1
//   ./puhuja -en -r "Hello, how are you?" | aplay -f FLOAT_LE -r 48000 -c 1
//
//   -en         read English text (default: Finnish spelling / IPA)
//   -lang it    read Italian text (fr: French, de: German, es: Spanish, es-es: Spain's, pt / pt-br: Brazil's
//               Portuguese, pt-pt: Portugal's)
//               ru: Russian (Cyrillic or a transliteration), cu: Church Slavonic
//               ja: Japanese (kana, rōmaji), zh: Mandarin (hanzi, pinyin)
//               ar / ar-eg: Arabic as Egypt says it, ar-fus / ar-msa: the classical, ar-lev: the Levant's; hi: Hindi
//               sw zu xh st yo bm wo: Swahili, Zulu, Xhosa, Sotho, Yoruba, Bambara, Wolof
//               et: Estonian; la: Latin the Italian way, la-de the German way, la-classical restored
//   -g2p        print English pronunciations of the words on stdin (with -lang: that language's)
//   -g2p-raw    the same from the letter-to-sound rules alone
//   -m planned|damped|spline  motion: planned (default; the sentence planner
//               optimizes the tract shapes and the pitch a phrase at a time),
//               damped target-following, or a spline through the targets

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <unistd.h>

#include "rng.h"
#include "prosody.h"

#include "english.h"
#include "finnish_numbers.h"
#include "langreader.h"
#include "params.h"
#include "puhuja.h"

#if defined(__SSE__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace {

// -room: a small, dry room. A few early reflections (7-23 ms, -14..-22 dB)
// and a short, quiet tail (Schroeder: 4 damped combs, 2 all-passes, RT60
// ~0.25 s, -24 dB), so the voice sits in a space and pauses are not
// digital silence.
class Room {
 public:
  explicit Room(float fs, bool warm = false, float level = 1.0f) : warm_(warm), level_(level) {
    const float tapMsDry[4] = {7, 11, 17, 23}, tapDbDry[4] = {-14, -17, -19, -22};
    const float tapMsWarm[4] = {4.2f, 7.8f, 12.6f, 17.9f}, tapDbWarm[4] = {-15, -18, -21, -24};
    const float* tapMs = warm ? tapMsWarm : tapMsDry;
    const float* tapDb = warm ? tapDbWarm : tapDbDry;
    for (int i = 0; i < 4; ++i) {
      tap_[i] = static_cast<int>(tapMs[i] * 0.001f * fs);
      tapGain_[i] = std::pow(10.0f, tapDb[i] / 20.0f);
    }
    const float rt60 = warm ? 0.20f : kRt60;
    tailGain_ = warm ? 0.045f : kTailGain;
    combDamp_ = warm ? 0.28f : 0.4f;
    const float combMs[4] = {29.7f, 37.1f, 41.1f, 43.7f};
    for (int i = 0; i < 4; ++i) {
      comb_[i].assign(static_cast<size_t>(combMs[i] * 0.001f * fs), 0.0f);
      fb_[i] = std::pow(10.0f, -3.0f * combMs[i] * 0.001f / rt60);
    }
    // Four all-passes (two were too few: a grainy, sparse tail).
    const float apMs[4] = {5.0f, 3.1f, 1.7f, 0.9f};
    for (int i = 0; i < 4; ++i) ap_[i].assign(static_cast<size_t>(apMs[i] * 0.001f * fs), 0.0f);
    earlyLpK_ = 1.0f - std::exp(-2.0f * 3.14159265f * (warm ? 2600.0f : 5000.0f) / fs);
    proxLpK_ = 1.0f - std::exp(-2.0f * 3.14159265f * 200.0f / fs);
    envLpK_ = 1.0f - std::exp(-1.0f / (0.08f * fs));
    line_.assign(static_cast<size_t>(0.03f * fs), 0.0f);
  }
  float process(float x) {
    line_[pos_] = x;
    // Early reflections with alternating signs (all positive, they made
    // a comb ripple of 11-19 dB above 300 Hz), softened above ~5 kHz (2.6 kHz in warm wood mode).
    float early = 0;
    for (int i = 0; i < 4; ++i)
      early += (i % 2 ? -1.0f : 1.0f) * tapGain_[i] * line_[(pos_ + line_.size() - tap_[i]) % line_.size()];
    earlyLp_ += earlyLpK_ * (early - earlyLp_);
    early = earlyLp_;
    pos_ = (pos_ + 1) % line_.size();
    float tail = 0;
    for (int i = 0; i < 4; ++i) {
      std::vector<float>& c = comb_[i];
      const float y = c[cp_[i]];
      lp_[i] += combDamp_ * (y - lp_[i]);  // damping: the highs die faster
      c[cp_[i]] = x + fb_[i] * lp_[i];
      cp_[i] = (cp_[i] + 1) % c.size();
      tail += y;
    }
    for (int i = 0; i < 4; ++i) {
      std::vector<float>& a = ap_[i];
      const float g = i < 2 ? 0.5f : 0.6f;
      const float d = a[ap_pos_[i]];
      const float v = tail + g * d;
      a[ap_pos_[i]] = v;
      ap_pos_[i] = (ap_pos_[i] + 1) % a.size();
      tail = d - g * v;
    }
    float prox = 0.0f;
    if (warm_) {
      // Intimate proximity warmth: subtle low-end chest body that rises gently on quiet asides.
      proxLp_ += proxLpK_ * (x - proxLp_);
      envLp_ += envLpK_ * (std::fabs(x) - envLp_);
      const float quiet = std::clamp((0.10f - envLp_) / 0.08f, 0.0f, 1.0f);
      prox = (0.06f + 0.18f * quiet) * proxLp_;
    }
    if (level_ != 1.0f) return x + level_ * (prox + early + tailGain_ * tail);
    return x + prox + early + tailGain_ * tail;
  }

 private:
  static constexpr float kRt60 = 0.25f, kTailGain = 0.063f;  // -24 dB
  bool warm_ = false;
  float level_ = 1.0f;  // of the reflections and the tail
  float tailGain_ = kTailGain, combDamp_ = 0.4f;
  float proxLp_ = 0, proxLpK_ = 0, envLp_ = 0, envLpK_ = 0;
  std::vector<float> line_, comb_[4], ap_[4];
  size_t pos_ = 0, cp_[4] = {0, 0, 0, 0}, ap_pos_[4] = {0, 0, 0, 0};
  float earlyLp_ = 0, earlyLpK_ = 1;
  int tap_[4];
  float tapGain_[4], fb_[4], lp_[4] = {0, 0, 0, 0};
};

void usage(FILE* f) {
  fputs(
      "puhuja: a streaming speech synthesizer with physical vocal folds and a vocal tract.\n"
      "Reads text from the command line or stdin and writes mono float32 audio\n"
      "at 48 kHz.\n"
      "\n"
      "usage: puhuja [options] [text]\n"
      "       echo text | puhuja [options]\n"
      "\n"
      "  -en           read English text (default: Finnish spelling or IPA)\n"
      "  -lang xx      read text in language xx: it (Italian), fr (French), de (German),\n"
      "                es (Spanish, Latin America), es-es (Spain), pt or pt-br (Portuguese, Brazil),\n"
      "                pt-pt (Portugal)\n"
      "                ru (Russian), cu (Church Slavonic)\n"
      "                ja (Japanese: kana, romaji), zh (Mandarin: hanzi, pinyin)\n"
      "                ar or ar-eg (Arabic, Egypt), ar-fus or ar-msa (classical), ar-lev (Levant),\n"
      "                hi (Hindi: Devanagari, IAST or romanised)\n"
      "                sw (Swahili), zu (Zulu), xh (Xhosa), st (Sotho), yo (Yoruba), bm (Bambara), wo (Wolof)\n"
      "                et (Estonian), la (Latin, the Italian way), la-de (the German way),\n"
      "                la-classical (restored)\n"
      "  -ipa          print the IPA the -lang reader says for each line of stdin\n"
      "  -o file       output WAV file (default out.wav)\n"
      "  -r            raw float32 samples to stdout instead of a WAV file\n"
      "  -female       female voice\n"
      "  -duet TEXT    the other voice (female; with -female the male) says TEXT at the same time, in\n"
      "                the same language: two voices in one process, each on its own thread, mixed\n"
      "                (-l, -a, -words: the first voice's)\n"
      "  -f0 Hz        base pitch (default 105 Hz male, 215 Hz female)\n"
      "  -prosody FILE a reference reading's profile (JSON, tools/prosody_extract.py or\n"
      "                prosody_from_ref.py --json) guides rhythm, pitch and level: Kokoro mode\n"
      "                Word alignment buffers stdin until EOF.\n"
      "  -prosody-mode L,L  which layers of it (rhythm, pitch, level; default all)\n"
      "  -rate x       English speaking rate, 0.9 = 10 % slower (default 0.95)\n"
      "  -practice 2|3 deliberate practice: sounds and pauses 2x or 3x as long (not with -rate)\n"
      "  -room         a small room: early reflections and a short tail (default: at half this level)\n"
      "  -dry          no room: the voice alone\n"
      "  -warm-room    an intimate wooden room: closer damped early reflections and soft-voice proximity warmth\n"
      "  -story        storytelling / folk-prosody delivery (living vocal grain, rubato, stanza arcs, warm room)\n"
      "  -l file       write phoneme timings (start, end, symbol)\n"
      "  -a file       write the articulation every 5 ms (t f0 glottis velum place constriction length n areas...)\n"
      "  -words file   write word timings (start, end, word number from 1)\n"
      "  -w source     voice source: string (default; one fold of two 16-lane strings against a mirror wall),\n"
      "                grid (4x8 multi-mass folds), block (2x2x6 body-cover folds), physical,\n"
      "                shaped, glottal, triangle, square\n"
      "  -t tract      vocal tract: line (default; a transmission line driven by the source's flow),\n"
      "                formant (a cascade of formant resonators)\n"
      "  PUHUJA_PARAMS=file  research parameters (\"name value\" lines, see params.h); without it a\n"
      "                puhuja.params in the working directory or next to the binary is read (a running\n"
      "                tools/word_opt.py keeps its best state there)\n"
      "  -m motion     motion: planned (default; tract shapes and pitch planned per phrase), damped or spline\n"
      "  -leak x       part of the source that bypasses the formants (default 0.03)\n"
      "  -dict FILE    English pronunciations of your own: lines word<TAB>[[ARPAbet]] or word<TAB>respelling\n"
      "                (give it before -g2p); in the text itself [[HH AH0 L OW1]] is a word in ARPAbet\n"
      "  -g2p          print English pronunciations of the words on stdin (after -lang: that language's)\n"
      "  -g2p-raw      the candidate before the stored corrections (letter rules, prefixes)\n"
      "  -chunk N      feed the text N bytes at a time (for testing streaming)\n"
      "  -chunk-seed S feed the text in pieces of 1-16 bytes drawn from seed S (testing streaming)\n"
      "  PUHUJA_STOP_AFTER=s  end the output s seconds after the last sound (the samples before unchanged;\n"
      "                not with -duet)\n"
      "  PUHUJA_SEED=n the noise and fold jitter start from seed n (not 0), and start over at each\n"
      "                stdin line from n and the line's text (PUHUJA_SEED_LINES=0: only at the start)\n"
      "  PUHUJA_NOSE=n  the nose's uneven cells drawn on seed n: a speaker's own nose (unset: 2; 0: the old fixed one)\n"
      "  -h, --help    this help\n"
      "\n"
      "examples:\n"
      "  puhuja -en -o hello.wav \"Hello, how are you?\"\n"
      "  puhuja -en -r \"Hello.\" | aplay -f FLOAT_LE -r 48000 -c 1\n"
      "  puhuja \"Hyvää huomenta.\"\n",
      f);
}

void put32(FILE* f, uint32_t v) { fwrite(&v, 4, 1, f); }
void put16(FILE* f, uint16_t v) { fwrite(&v, 2, 1, f); }

// IEEE float WAV header. Sizes are patched at the end if the file is seekable.
// A non-PCM format needs the 18-byte fmt chunk (cbSize 0) and a fact chunk
// with the sample count; without them Praat refuses the file and sox warns
// (Jyrki 2026-11-06: "praat cannot open those wav files").
constexpr uint32_t kWavHeaderBytes = 58;  // RIFF(12) + fmt(8 + 18) + fact(8 + 4) + data(8)
// Largest 4-byte-aligned (float32 frame-aligned) data chunk payload that fits in RIFF uint32 size.
constexpr uint32_t kMaxWavDataBytes = (0xffffffffu - (kWavHeaderBytes - 8)) & ~3u;
void writeWavHeader(FILE* f, uint32_t rate, uint32_t dataBytes) {
  fwrite("RIFF", 1, 4, f);
  put32(f, kWavHeaderBytes - 8 + dataBytes);
  fwrite("WAVEfmt ", 1, 8, f);
  put32(f, 18);
  put16(f, 3);  // WAVE_FORMAT_IEEE_FLOAT
  put16(f, 1);  // mono
  put32(f, rate);
  put32(f, rate * 4);
  put16(f, 4);
  put16(f, 32);
  put16(f, 0);  // cbSize
  fwrite("fact", 1, 4, f);
  put32(f, 4);
  put32(f, dataBytes / 4);  // samples per channel
  fwrite("data", 1, 4, f);
  put32(f, dataBytes);
}

// A whole number from 0 up, or exit 2: a mistyped seed or size must not turn into "off".
uint64_t wholeNumber(const char* what, const char* s, int base) {
  char* end = nullptr;
  errno = 0;
  const uint64_t v = std::strtoull(s, &end, base);
  if (!(*s >= '0' && *s <= '9') || *end || errno) {
    fprintf(stderr, "puhuja: invalid %s %s (a whole number)\n", what, s);
    std::exit(2);
  }
  return v;
}

// The pronunciations printed so far are out (a full disk or a closed pipe is a failure).
bool stdoutOk() {
  if (fflush(stdout) == 0 && !ferror(stdout)) return true;
  perror("stdout");
  return false;
}

// Replaces NaNs and infinities by 0 so that they never reach the room or the file.
inline float denan(float x, uint64_t* dropped = nullptr) {
  if (std::isfinite(x)) return x;
  if (dropped) ++(*dropped);
  return 0.0f;
}

}  // namespace

int main(int argc, char** argv) {
#if defined(__SSE__) || defined(_M_X64)
  // Flush denormals to zero: decaying filter states in long silences.
  _mm_setcsr(_mm_getcsr() | 0x8040);
#endif
  // A params file that is asked for but cannot be read: the defaults would play as if they were the trial.
  for (const char* env : {"GRID_PARAMS", "PUHUJA_PARAMS"}) {
    const char* path = std::getenv(env);
    if (!path || !*path) continue;
    FILE* f = fopen(path, "r");
    if (!f) {
      fprintf(stderr, "puhuja: %s: ", env);
      perror(path);
      return 2;
    }
    fclose(f);
  }
  const char* outPath = "out.wav";
  bool raw = false;
  float f0 = 0;  // -f0 Hz: overrides the voice's base pitch
  std::string prosodyPath;
  int prosodyLayers = puhuja::ProsodyGuide::kAll;
  bool female = false;  // -female: female voice preset
  const char* duetText = nullptr;  // -duet TEXT: the other voice says TEXT at the same time
  const char* labelPath = nullptr;  // -l file: phoneme timings (start end symbol)
  const char* artPath = nullptr;    // -a file: the articulation (Synth::articulation), every 5 ms
  const char* wordsPath = nullptr;  // -words file: word timings (start end number)
  float leak = 0.03f;    // -leak x: part of the source bypassing the formants
  // -w string|grid|block|physical|triangle|square|glottal: voice source (default string).
  puhuja::Carrier carrier = puhuja::Carrier::String;
  std::string text;
  bool english = false;
  const puhuja::Language* lang = nullptr;  // -lang
  bool dry = false;  // -dry: no room at all
  bool useRoom = false;  // -room: early reflections and a short tail
  bool warmRoom = false;  // -warm-room: intimate wooden room with proximity warmth
  bool story = false;     // -story: storytelling / folk-prosody delivery mode
  // -rate x: English speaking rate (0.9 = 10 % slower). The default is a
  // little slower than the voice-over reference it is fitted to.
  float rate = 0.95f;
  bool rateSet = false;  // -rate was given (it and -practice mean different slowings)
  float practice = 1.0f;  // -practice 2|3: uniform deliberate slow-down of sounds and pauses
  size_t chunk = 0;  // -chunk N: feed the text N bytes at a time (testing streaming)
  uint64_t chunkSeed = 0;  // -chunk-seed S: pieces of 1-16 bytes drawn from the project's Rng (0: off)
  puhuja::FormantMotion motion = puhuja::FormantMotion::Planned;  // (Jyrki 2026-11-03)
  puhuja::Tract tract = puhuja::Tract::Line;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "-?") || !strcmp(argv[i], "--help") ||
        !strcmp(argv[i], "-help")) {
      usage(stdout);
      return 0;
    }
    if (argv[i][0] == '-' && argv[i][1] && !(argv[i][1] >= '0' && argv[i][1] <= '9') &&
        strcmp(argv[i], "-o") && strcmp(argv[i], "-r") && strcmp(argv[i], "-w") &&
        strcmp(argv[i], "-l") && strcmp(argv[i], "-a") && strcmp(argv[i], "-words") && strcmp(argv[i], "-leak") && strcmp(argv[i], "-m") && strcmp(argv[i], "-t") &&
        strcmp(argv[i], "-room") && strcmp(argv[i], "-dry") && strcmp(argv[i], "-warm-room") && strcmp(argv[i], "-story") && strcmp(argv[i], "-rate") && strcmp(argv[i], "-practice") && strcmp(argv[i], "-en") && strcmp(argv[i], "-lang") && strcmp(argv[i], "-ipa") &&
        strcmp(argv[i], "-g2p") && strcmp(argv[i], "-g2p-raw") && strcmp(argv[i], "-female") && strcmp(argv[i], "-duet") &&
        strcmp(argv[i], "-f0") && strcmp(argv[i], "-chunk") && strcmp(argv[i], "-chunk-seed") && strcmp(argv[i], "-dict") && strcmp(argv[i], "-prosody") && strcmp(argv[i], "-prosody-mode")) {
      fprintf(stderr, "puhuja: unknown option %s\n\n", argv[i]);
      usage(stderr);
      return 2;
    }
    auto needArg = [&](const char* opt) -> bool {
      if (strcmp(argv[i], opt) != 0) return false;
      if (i + 1 >= argc) {
        fprintf(stderr, "puhuja: option %s requires an argument\n", opt);
        std::exit(2);
      }
      return true;
    };
    if (needArg("-o")) {
      outPath = argv[++i];
    } else if (!strcmp(argv[i], "-r")) {
      raw = true;
    } else if (needArg("-w")) {
      const char* s = argv[++i];
      if (!strcmp(s, "physical")) carrier = puhuja::Carrier::Physical;
      else if (!strcmp(s, "glottal")) carrier = puhuja::Carrier::Glottal;
      else if (!strcmp(s, "shaped")) carrier = puhuja::Carrier::Shaped;
      else if (!strcmp(s, "grid")) carrier = puhuja::Carrier::Grid;
      else if (!strcmp(s, "block")) carrier = puhuja::Carrier::Block;
      else if (!strcmp(s, "string")) carrier = puhuja::Carrier::String;
      else if (!strcmp(s, "square")) carrier = puhuja::Carrier::Square;
      else if (!strcmp(s, "triangle")) carrier = puhuja::Carrier::Triangle;
      else {
        fprintf(stderr, "puhuja: invalid -w %s (string, grid, block, physical, shaped, glottal, triangle, square)\n", s);
        return 2;
      }
    } else if (needArg("-t")) {
      // -t formant|line: the vocal tract (the formant cascade, or the transmission line).
      const char* s = argv[++i];
      if (!strcmp(s, "line")) tract = puhuja::Tract::Line;
      else if (!strcmp(s, "formant")) tract = puhuja::Tract::Formant;
      else {
        fprintf(stderr, "puhuja: invalid -t %s (line, formant)\n", s);
        return 2;
      }
    } else if (needArg("-words")) {
      wordsPath = argv[++i];
    } else if (needArg("-l")) {
      labelPath = argv[++i];
    } else if (needArg("-a")) {
      artPath = argv[++i];
    } else if (needArg("-leak")) {
      const char* s = argv[++i];
      char* end = nullptr;
      const double v = std::strtod(s, &end);
      if (end == s || *end != '\0' || !std::isfinite(v) || v < 0.0 || v > 10.0) {
        fprintf(stderr, "puhuja: invalid -leak %s\n", s);
        return 2;
      }
      leak = static_cast<float>(v);
    } else if (needArg("-m")) {
      // -m planned|damped|spline: how the formants move between targets.
      const char* s = argv[++i];
      if (!strcmp(s, "planned")) motion = puhuja::FormantMotion::Planned;
      else if (!strcmp(s, "damped")) motion = puhuja::FormantMotion::Damped;
      else if (!strcmp(s, "spline")) motion = puhuja::FormantMotion::Spline;
      else {
        fprintf(stderr, "puhuja: invalid -m %s (planned, damped, spline)\n", s);
        return 2;
      }
    } else if (!strcmp(argv[i], "-dry")) {
      dry = true;
    } else if (!strcmp(argv[i], "-room")) {
      useRoom = true;
    } else if (!strcmp(argv[i], "-warm-room")) {
      warmRoom = true;
    } else if (!strcmp(argv[i], "-story")) {
      story = true;
    } else if (needArg("-rate")) {
      const char* s = argv[++i];
      char* end = nullptr;
      const double v = std::strtod(s, &end);
      if (end == s || *end != '\0' || !std::isfinite(v) || v <= 0.1 || v > 10.0) {
        fprintf(stderr, "puhuja: invalid -rate %s\n", s);
        return 2;
      }
      rate = static_cast<float>(v);
      rateSet = true;
    } else if (needArg("-practice")) {
      const char* s = argv[++i];
      if (!strcmp(s, "2")) practice = 2.0f;
      else if (!strcmp(s, "3")) practice = 3.0f;
      else {
        fprintf(stderr, "puhuja: invalid -practice %s (2 or 3)\n", s);
        return 2;
      }
    } else if (!strcmp(argv[i], "-en")) {
      english = true;
      lang = nullptr;
    } else if (needArg("-lang")) {
      const char* code = argv[++i];
      if (!strcmp(code, "en")) {
        english = true;
        lang = nullptr;
      } else if (!(lang = puhuja::findLanguage(code))) {
        fprintf(stderr, puhuja::languagePlanned(code) ? "puhuja: -lang %s: not yet available\n"
                                                      : "puhuja: -lang %s: unknown language\n", code);
        return 2;
      } else {
        english = false;
      }
    } else if (!strcmp(argv[i], "-ipa")) {
      if (!lang) {
        fprintf(stderr, "puhuja: -ipa needs -lang before it\n");
        return 2;
      }
      puhuja::Synth dummy(48000);
      puhuja::LangReader lr(dummy, *lang);
      std::string line;
      while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        printf("%s", lr.ipaOf(line).c_str());
      }
      return stdoutOk() && !std::cin.bad() ? 0 : 1;
    } else if (needArg("-chunk-seed")) {
      chunkSeed = wholeNumber("-chunk-seed", argv[++i], 10);  // testing: random piece sizes
    } else if (needArg("-chunk")) {
      chunk = static_cast<size_t>(wholeNumber("-chunk", argv[++i], 10));  // testing: feed the text in pieces
    } else if (needArg("-dict")) {
      std::string error;
      if (!puhuja::loadEnglishDictionary(argv[++i], &error)) {
        fprintf(stderr, "puhuja: -dict: %s\n", error.c_str());
        return 1;
      }
    } else if (!strcmp(argv[i], "-g2p") || !strcmp(argv[i], "-g2p-raw")) {
      const bool rawG2p = !strcmp(argv[i], "-g2p-raw");
      std::string line;
      while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        // Pronounce word by word: the rules take one word, so sentence
        // punctuation attached to a word ("Hello.") must not reach them
        // (it used to drop the word's last phoneme).
        std::vector<std::string> all;
        for (size_t p = 0; p < line.size();) {
          std::string word;
          if (line.compare(p, 2, "[[") == 0) {
            const size_t q = line.find("]]", p + 2);
            if (q == std::string::npos) break;
            word = line.substr(p, q + 2 - p);
            p = q + 2;
          } else {
            while (p < line.size()) {
              const unsigned char c = static_cast<unsigned char>(line[p]);
              if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '\'' || c >= 0x80)
                word += line[p++];
              else
                break;
            }
            if (word.empty()) { ++p; continue; }
            const size_t a = word.find_first_not_of('\''), b = word.find_last_not_of('\'');
            word = a == std::string::npos ? "" : word.substr(a, b - a + 1);
          }
          if (word.empty()) continue;
          auto ph = lang ? puhuja::langPronounce(*lang, word, rawG2p)
                    : rawG2p ? puhuja::englishRules(word) : puhuja::englishPronounce(word);
          all.insert(all.end(), ph.begin(), ph.end());
        }
        for (size_t k = 0; k < all.size(); ++k) printf(k ? " %s" : "%s", all[k].c_str());
        printf("\n");
      }
      return stdoutOk() && !std::cin.bad() ? 0 : 1;
    } else if (!strcmp(argv[i], "-female")) {
      female = true;
    } else if (needArg("-duet")) {
      duetText = argv[++i];
    } else if (needArg("-f0")) {
      const char* s = argv[++i];
      char* end = nullptr;
      const double v = std::strtod(s, &end);
      if (end == s || *end != '\0' || !std::isfinite(v) || v < 20.0 || v > 2000.0) {
        fprintf(stderr, "puhuja: invalid -f0 %s\n", s);
        return 2;
      }
      f0 = static_cast<float>(v);
    } else if (needArg("-prosody")) {
      prosodyPath = argv[++i];
    } else if (needArg("-prosody-mode")) {
      prosodyLayers = 0;
      for (const char* m = argv[++i]; *m;) {
        const char* e = strchr(m, ',');
        const std::string name(m, e ? static_cast<size_t>(e - m) : strlen(m));
        if (name == "rhythm") prosodyLayers |= puhuja::ProsodyGuide::kRhythm;
        else if (name == "pitch") prosodyLayers |= puhuja::ProsodyGuide::kPitch;
        else if (name == "level") prosodyLayers |= puhuja::ProsodyGuide::kLevel;
        else { fprintf(stderr, "puhuja: -prosody-mode: unknown layer %s (rhythm, pitch, level)\n", name.c_str()); return 2; }
        m = e ? e + 1 : m + strlen(m);
      }
    } else {
      if (!text.empty()) text += ' ';
      text += argv[i];
    }
  }

  if (practice != 1.0f && rateSet) {
    fprintf(stderr, "puhuja: -practice cannot be combined with -rate\n");
    return 2;
  }

  // Nothing to say and nothing piped in: show how to use it instead of
  // silently waiting for typed text.
  if (text.empty() && isatty(fileno(stdin))) {
    usage(stderr);
    return 2;
  }

  puhuja::Synth synth(48000);
  if (female) synth.setVoice(puhuja::VoicePreset::Female);
  if (f0 > 0) synth.setBaseF0(f0);
  puhuja::ProsodyProfile prosodyProfile;
  std::unique_ptr<puhuja::ProsodyGuide> prosodyGuide;
  std::deque<std::string> bufferedInput;
  char line[4096];
  if (!prosodyPath.empty()) {
    std::string err;
    if (!prosodyProfile.load(prosodyPath, &err)) { fprintf(stderr, "puhuja: -prosody: %s\n", err.c_str()); return 2; }
    prosodyGuide.reset(new puhuja::ProsodyGuide(prosodyProfile, prosodyLayers));
    // Word alignment needs the whole utterance. Replay the original chunks
    // through the stdin path to preserve line seeds and streaming tests.
    if (!prosodyProfile.words.empty()) {
      std::vector<std::string> words;
      std::string cur;
      auto collect = [&](std::string_view chunk) {
        for (char c : chunk) {
          if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
            if (!cur.empty()) words.push_back(cur);
            cur.clear();
          } else cur.push_back(c);
        }
      };
      if (text.empty()) {
        while (fgets(line, sizeof line, stdin)) {
          bufferedInput.emplace_back(line);
          collect(bufferedInput.back());
        }
        if (ferror(stdin)) { perror("stdin"); return 1; }
      } else collect(text);
      if (!cur.empty()) words.push_back(cur);
      prosodyGuide->setInputWords(words);
    }
    synth.setProsodyGuide(prosodyGuide.get());
  }
  // PUHUJA_SEED / PUHUJA_SEED_LINES / PUHUJA_NOSE: see below.
  const char* seedEnv = std::getenv("PUHUJA_SEED");
  const uint64_t seed = seedEnv && *seedEnv ? wholeNumber("PUHUJA_SEED", seedEnv, 0) : 0;
  const char* noseEnv = std::getenv("PUHUJA_NOSE");
  const uint64_t nose = noseEnv && *noseEnv ? wholeNumber("PUHUJA_NOSE", noseEnv, 0) : 0;
  const char* stopEnv = duetText ? nullptr : std::getenv("PUHUJA_STOP_AFTER");
  double stopAfter = 0;
  if (stopEnv) {
    char* end = nullptr;
    stopAfter = std::strtod(stopEnv, &end);
    if (end == stopEnv || *end || !std::isfinite(stopAfter)) {
      fprintf(stderr, "puhuja: invalid PUHUJA_STOP_AFTER %s\n", stopEnv);
      return 2;
    }
  }
  // The settings every voice of this run shares (the -duet voice too).
  auto configure = [&](puhuja::Synth& s) {
    s.setCarrier(carrier);
    s.setFormantMotion(motion);
    s.setTract(tract);
    s.setPractice(practice);
    if (story) s.setStoryMode(true);
    if (seed) s.seedNoise(seed);
    if (noseEnv) s.seedNose(nose);
  };
  configure(synth);
  // PUHUJA_SEED=n (n != 0): the render's noise and fold jitter start from n, and (PUHUJA_SEED_LINES, default 1)
  // start over at each line of stdin from n and the line's text: the same word draws the same random numbers
  // wherever it stands in a word list (Synth::markInputLine). Unset: the built-in states, as before.
  const char* seedLinesEnv = std::getenv("PUHUJA_SEED_LINES");
  const bool seedLines = seed && (!seedLinesEnv || std::atoi(seedLinesEnv) != 0);
  // PUHUJA_NOSE=n: the nose's uneven cells drawn on n, a speaker's own nose (Synth::seedNose; 0: the fixed nose
  // before 2026-12-10). Unset: the default nose, 2.
  if (artPath) synth.recordArticulation(5.0f);
  synth.setLeak(leak);
  FILE* out = raw ? stdout : fopen(outPath, "wb");
  if (!out) {
    perror(outPath);
    return 1;
  }
  if (!raw) writeWavHeader(out, 48000, kMaxWavDataBytes);

  uint64_t total = 0, nanCount = 0;
  std::unique_ptr<Room> room;
  const char* warmEnv = std::getenv("STORY_WARM_ROOM");
  const bool storyWarm = synth.storyMode() && (!warmEnv || std::atoi(warmEnv) != 0);
  const bool envWarm = warmEnv && std::atoi(warmEnv) != 0;
  if (warmRoom || envWarm || (!useRoom && !dry && storyWarm)) room = std::make_unique<Room>(48000.0f, true);
  else if (useRoom) room = std::make_unique<Room>(48000.0f, false);
  else if (!dry) {
    // The default: the small room at half level (owner 2026-12-22, by ear), so that phrase ends die away. Tests and
    // measurements set ROOM_LEVEL=0 (a room hides clicks and changes the word test).
    const float level = param("ROOM_LEVEL", 0.5f);
    if (level > 0) room = std::make_unique<Room>(48000.0f, false, level);
  }
  auto emit = [&](float* b, size_t n) {
    for (size_t k = 0; k < n; ++k) b[k] = denan(b[k], &nanCount);
    if (room)
      for (size_t k = 0; k < n; ++k) b[k] = denan(room->process(b[k]), &nanCount);
    fwrite(b, sizeof(float), n, out);
    total += n;
  };
  // -duet: the other voice, its own Synth and reader on its own thread, while this one speaks; both are kept and
  // mixed at the end.
  std::vector<float> firstOut, duetOut;
  std::thread duetThread;
  if (duetText) {
    duetThread = std::thread([&] {
      puhuja::Synth s2(48000);
      s2.setVoice(female ? puhuja::VoicePreset::Male : puhuja::VoicePreset::Female);
      configure(s2);
      s2.setLeak(leak);
      std::unique_ptr<puhuja::EnglishReader> r2;
      std::unique_ptr<puhuja::LangReader> l2;
      if (english) {
        r2 = std::make_unique<puhuja::EnglishReader>(s2);
        r2->setRate(rate);
      } else if (lang) {
        l2 = std::make_unique<puhuja::LangReader>(s2, *lang);
      }
      s2.pushText(" ");
      if (r2) r2->push(duetText), r2->flush();
      else if (l2) l2->push(duetText), l2->flush();
      else {
        puhuja::FinnishNumbers numbers;
        s2.pushText(numbers.push(duetText)), s2.pushText(numbers.flush());
      }
      s2.pushText(" ");
      s2.finish();
      float b[1024];
      for (size_t n; (n = s2.pull(b, 1024)) > 0;) duetOut.insert(duetOut.end(), b, b + n);
    });
  }
  float buf[1024];
  auto drain = [&] {
    size_t n;
    while ((n = synth.pull(buf, 1024)) > 0) {
      if (duetText) firstOut.insert(firstOut.end(), buf, buf + n);
      else emit(buf, n);
    }
    fflush(out);
  };

  std::unique_ptr<puhuja::EnglishReader> reader;
  std::unique_ptr<puhuja::LangReader> langReader;
  if (english) {
    reader = std::make_unique<puhuja::EnglishReader>(synth);
    reader->setRate(rate);
  } else if (lang) {
    langReader = std::make_unique<puhuja::LangReader>(synth, *lang);
  }
  puhuja::FinnishNumbers finnishNumbers;  // (here, not in Synth::pushText, which also reads phonemes)
  bool openEnd = false;  // (the text so far ends in a word, not in punctuation or a line end)
  auto feed = [&](const char* s) {
    for (const char* p = s; *p; ++p) {
      const unsigned char c = *p;
      if (c != ' ') openEnd = std::isalnum(c) || c >= 0x80 || c == ']';
    }
    if (reader) reader->push(s); else if (langReader) langReader->push(s); else synth.pushText(finnishNumbers.push(s));
  };
  synth.pushText(" ");  // short lead-in silence
  bool inputOk = true;
  if (!text.empty()) {
    feed(text.c_str());
    if (reader) reader->flush();
    if (langReader) langReader->flush();
    drain();
  } else {
    bool lineStart = true;  // (a line longer than the buffer comes in several pieces)
    auto nextChunk = [&]() {
      if (bufferedInput.empty()) return fgets(line, sizeof line, stdin) != nullptr;
      std::memcpy(line, bufferedInput.front().c_str(), bufferedInput.front().size() + 1);
      bufferedInput.pop_front();
      return true;
    };
    while (nextChunk()) {
      if (seedLines && lineStart) {  // FNV-1a of the line without its line end
        uint64_t h = 0xcbf29ce484222325ull;
        for (const char* p = line; *p && *p != '\n' && *p != '\r'; ++p) h = (h ^ static_cast<unsigned char>(*p)) * 0x100000001b3ull;
        synth.markInputLine(h);
      }
      lineStart = strchr(line, '\n') != nullptr;
      if (!english && !langReader)  // the readers use line ends (headings, paragraphs)
        for (char* p = line; *p; ++p)
          if (*p == '\n') *p = ' ';
      if (chunkSeed > 0) {  // random piece sizes: streaming must not depend on where the text is cut
        static puhuja::Rng pieces(chunkSeed);
        for (size_t k = 0, n = strlen(line); k < n;) {
          const size_t len = std::min<size_t>(1 + pieces.next() % 16, n - k);
          const std::string piece(line + k, len);
          feed(piece.c_str());
          drain();
          k += len;
        }
      } else if (chunk > 0) {
        for (size_t k = 0, n = strlen(line); k < n; k += chunk) {
          const std::string piece(line + k, std::min(chunk, n - k));
          feed(piece.c_str());
          drain();
        }
      } else {
        feed(line);
        drain();
      }
    }
    if (ferror(stdin)) {  // (what was read is still spoken)
      perror("stdin");
      inputOk = false;
    }
    if (reader) reader->flush();
    if (langReader) langReader->flush();
  }
  if (!reader && !langReader) synth.pushText(finnishNumbers.flush());
  // A Finnish or English text without an end mark (puhuja -en "hand") ends with the pause of a full stop: without it the output stopped inside the last
  // sound, 0.2 s short, and a final d or t was never let go.
  if (openEnd && !langReader) synth.pushText(".");
  synth.pushText(" ");  // let the last vowel fade out
  synth.finish();
  // PUHUJA_STOP_AFTER=s: end the output s seconds after the last sound's label (the fade-out after it is not
  // rendered). The samples before are the same as without it; for the knob search, which cuts each word at its end
  // + 0.10 s and never uses the rest (tools/knob_fast.py, 2026-12-12).
  if (stopEnv) {
    double last = 0;
    for (const auto& l : synth.labels())
      if (l.symbol != "_" && l.end > last) last = l.end;
    const uint64_t limit = static_cast<uint64_t>(std::max(0.0, (last + stopAfter) * 48000.0));
    size_t n;
    while (total < limit && (n = synth.pull(buf, static_cast<size_t>(std::min<uint64_t>(1024, limit - total)))) > 0)
      emit(buf, n);
    fflush(out);
  } else {
    drain();
  }
  if (duetText) {  // the two voices summed, as two speakers in one place
    duetThread.join();
    firstOut.resize(std::max(firstOut.size(), duetOut.size()), 0.0f);
    for (size_t k = 0; k < duetOut.size(); ++k) firstOut[k] += duetOut[k];
    for (size_t k = 0; k < firstOut.size(); k += 1024) emit(firstOut.data() + k, std::min<size_t>(1024, firstOut.size() - k));
    fflush(out);
  }
  if (room) {  // let the room's tail ring out
    for (int k = 0; k < 48000 / 3; ++k) {
      const float y = denan(room->process(0.0f), &nanCount);
      fwrite(&y, sizeof(float), 1, out);
      ++total;
    }
  }

  auto closeOutput = [](FILE* file, const char* path) {
    const bool failed = ferror(file);
    if (fclose(file) != 0 || failed) {
      perror(path);
      return false;
    }
    return true;
  };
  bool auxiliaryOk = true;
  if (artPath) {
    FILE* af = fopen(artPath, "w");
    if (!af) {  // (the audio's header is still to be written)
      perror(artPath);
      auxiliaryOk = false;
    } else {
      // One frame per line: t f0 glottis velum place constriction length n area_0 .. area_n-1 (glottis to lips).
      fprintf(af, "# t\tf0\tglottis\tvelum\tplace\tconstriction\tlength\tn\tareas (cm^2, glottis to lips)\n");
      for (const auto& f : synth.articulation()) {
        fprintf(af, "%.4f\t%.1f\t%.4f\t%.4f\t%.3f\t%.4f\t%.2f\t%zu", f.t, f.f0, f.glottis, f.velum, f.place, f.constriction,
                f.length, f.areas.size());
        for (float a : f.areas) fprintf(af, "\t%.3f", a);
        fputc('\n', af);
      }
      if (!closeOutput(af, artPath)) auxiliaryOk = false;
    }
  }
  if (labelPath) {
    FILE* lf = fopen(labelPath, "w");
    if (!lf) {  // (the audio's header is still to be written)
      perror(labelPath);
      auxiliaryOk = false;
    } else {
      for (const auto& l : synth.labels())
        fprintf(lf, "%.4f\t%.4f\t%s\n", l.start, l.end, l.symbol.c_str());
      if (!closeOutput(lf, labelPath)) auxiliaryOk = false;
    }
  }
  if (wordsPath) {
    FILE* wf = fopen(wordsPath, "w");
    if (!wf) {  // (the audio's header is still to be written)
      perror(wordsPath);
      auxiliaryOk = false;
    } else {
      // A word runs from its first phoneme to the next word's first phoneme or
      // the next pause, whichever comes first; a consonant shared across the
      // boundary ("this century") is split in the middle.
      const auto labels = synth.labels();
      auto startOf = [&](size_t i) { return labels[i].wordJoin ? 0.5 * (labels[i].start + labels[i].end) : labels[i].start; };
      bool tagged = false;
      for (const auto& l : labels) tagged = tagged || l.word >= 0;
      if (tagged) {
        // English: the labels carry the input word's number; a word's span runs
        // from its first label to its last (a word puhuja splits, like a
        // spelled abbreviation, stays one span), pauses left out.
        int cur = -1;
        double a = 0, b = 0;
        auto flush = [&] { if (cur >= 0) fprintf(wf, "%.4f\t%.4f\t%d\n", a, b, cur); };
        for (size_t i = 0; i < labels.size(); ++i) {
          if (labels[i].word < 0) continue;
          if (labels[i].word != cur) {
            flush();
            cur = labels[i].word;
            a = startOf(i);
            b = labels[i].end;
          } else {
            b = labels[i].end;
          }
          if (i + 1 < labels.size() && labels[i + 1].wordJoin && labels[i + 1].word != cur) b = startOf(i + 1);
        }
        flush();
      } else {
        int n = 0;
        for (size_t i = 0; i < labels.size(); ++i) {
          if (!labels[i].wordStart) continue;
          size_t j = i + 1;
          while (j < labels.size() && !labels[j].wordStart && labels[j].symbol != "_") ++j;
          fprintf(wf, "%.4f\t%.4f\t%d\n", startOf(i), j < labels.size() ? startOf(j) : labels[j - 1].end, ++n);
        }
      }
      if (!closeOutput(wf, wordsPath)) auxiliaryOk = false;
    }
  }

  if (!raw && fseek(out, 0, SEEK_SET) == 0)
    writeWavHeader(out, 48000, static_cast<uint32_t>(std::min<uint64_t>(total * 4, kMaxWavDataBytes)));
  const bool writeErr = ferror(out) != 0;
  const bool closeErr = raw ? fflush(out) != 0 : fclose(out) != 0;
  if (nanCount > 0)
    fprintf(stderr, "puhuja: replaced %llu non-finite sample(s) with 0\n", static_cast<unsigned long long>(nanCount));
  if (writeErr || closeErr) {
    perror(raw ? "stdout" : outPath);
    return 1;
  }
  reportUnusedParams();  // a params-file knob nothing read was a silent no-op
  return auxiliaryOk && inputOk ? 0 : 1;
}
