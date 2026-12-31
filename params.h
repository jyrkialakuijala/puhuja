// Research parameters: a tunable constant is written
//   const float kName = param("kName", default);
// and an optimizer (tools/word_opt.py, tools/larynx_opt.py) overrides it
// through PUHUJA_PARAMS=file, a file of "name value" lines, or NAME=value
// in the environment. GRID_PARAMS is read the same way (the grid larynx's
// knobs and per-mass multipliers), so one file can carry both. With neither
// variable set, a file "puhuja.params" in the working directory or next to
// the binary is read: a running search keeps its best state there, so
// ./puhuja from the command line always speaks with the best parameters so
// far (Jyrki, 2026-10-30), and the file goes away when the result is
// written into the defaults. Read once.
#ifndef PUHUJA_PARAMS_H_
#define PUHUJA_PARAMS_H_

#include <unistd.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>

#include "tuned_defaults.h"

inline std::string liveParamFile() {
  if (FILE* fp = std::fopen("puhuja.params", "r")) {
    std::fclose(fp);
    return "puhuja.params";
  }
  char buf[4096];
  const ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
  if (n <= 0) return "";
  buf[n] = 0;
  std::string p(buf);
  p = p.substr(0, p.rfind('/') + 1) + "puhuja.params";
  if (FILE* fp = std::fopen(p.c_str(), "r")) {
    std::fclose(fp);
    return p;
  }
  return "";
}

// The voice of this process for per-voice knob values ("NAME@f" / "NAME@m" in a params file or in tuned_defaults.h):
// female when the command line has -female (VOWDICT agent36, 2026-11-17). Knobs are read once, many at static
// initialisation before main(), so the command line is the one place the voice is known that early. A knob with a
// value per voice is read as a VoiceKnob (below), which holds both: the voice of each Synth chooses.
inline bool paramVoiceFemale() {
  static const bool female = [] {
    bool f = false;
    if (FILE* cf = std::fopen("/proc/self/cmdline", "rb")) {
      // The whole command line: a long text before -female must not hide it (a 4 KB buffer did).
      std::string buf;
      char chunk[4096];
      for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, cf)) > 0;) buf.append(chunk, n);
      std::fclose(cf);
      const size_t got = buf.size();
      for (size_t i = 0; i < got;) {
        const char* a = buf.data() + i;
        size_t len = 0;
        while (i + len < got && a[len]) ++len;
        if (std::string(a, len) == "-female") f = true;
        i += len + 1;
      }
    }
    return f;
  }();
  return female;
}

// The params files' lines: "NAME value" in plain; "NAME@f value" / "NAME@m value" (VOWDICT agent36, lab) for one
// voice only, which win over a plain line for that voice.
struct ParamFiles {
  std::map<std::string, float> plain, voice[2];  // voice[0] male, voice[1] female
};
inline const ParamFiles& paramFiles() {
  static const ParamFiles m = [] {
    ParamFiles out;
    std::string files[2];
    int n = 0;
    for (const char* env : {"GRID_PARAMS", "PUHUJA_PARAMS"}) {
      if (const char* f = std::getenv(env)) files[n++] = f;
    }
    if (n == 0) {
      files[n++] = liveParamFile();
      // Nobody asked for this file on the command line: say that the voice is not the default one.
      if (!files[0].empty()) std::fprintf(stderr, "puhuja: knobs from %s\n", files[0].c_str());
    }
    for (int i = 0; i < n; ++i) {
      if (files[i].empty()) continue;
      if (FILE* fp = std::fopen(files[i].c_str(), "r")) {
        char line[512], name[64];
        double v;
        while (std::fgets(line, sizeof line, fp)) {
          // Discard the rest of any line longer than sizeof(line) - 1 so continuation chunks are not misparsed.
          if (std::strchr(line, '\n') == nullptr) {
            int ch;
            while ((ch = std::fgetc(fp)) != EOF && ch != '\n') {}
          }
          if (line[0] == '#') continue;  // "# cost 0.0391... stops-c32-mf": the optimizer's header
          char value[64];
          const int fields = std::sscanf(line, "%63s %63s", name, value);
          if (fields < 1) continue;  // an empty line
          char* end = value;
          v = fields == 2 ? std::strtod(value, &end) : 0;
          if (fields < 2 || end == value || *end || !std::isfinite(static_cast<float>(v))) {  // ("NAME = 1", "NAME 0.5x", "NAME nan": the default would play as if it were the trial)
            line[std::strcspn(line, "\r\n")] = 0;
            std::fprintf(stderr, "puhuja: warning: %s: not a \"NAME value\" line with a finite value (ignored): %s\n", files[i].c_str(), line);
          } else {
            std::string s(name);
            const size_t at = s.size() > 2 ? s.size() - 2 : 0;
            if (at > 0 && s[at] == '@' && (s[at + 1] == 'f' || s[at + 1] == 'm'))
              out.voice[s[at + 1] == 'f'][s.substr(0, at)] = static_cast<float>(v);
            else
              out.plain[s] = static_cast<float>(v);
          }
        }
        std::fclose(fp);
      }
    }
    return out;
  }();
  return m;
}

// The params files' lines for the process's voice (plain, its own "@" lines winning): for knobs found by name
// (grid.cc's per-mass table, english.cc's DUR_CS_P_ family).
inline const std::map<std::string, float>& paramFile() {
  static const std::map<std::string, float> m = [] {
    const ParamFiles& pf = paramFiles();
    std::map<std::string, float> out = pf.plain;
    for (const auto& kv : pf.voice[paramVoiceFemale()]) out[kv.first] = kv.second;
    return out;
  }();
  return m;
}

// Every knob name actually read, for the unused-knob warning below: a
// misspelled name in a params file otherwise changes nothing, silently, so
// an experiment can run as a placebo while believed to be a treatment.
inline std::set<std::string>& usedParams() {
  static std::set<std::string> s;
  return s;
}
inline void noteParamUsed(const char* name) {
  static std::mutex mu;
  std::lock_guard<std::mutex> lock(mu);
  usedParams().insert(name);
}

// Warn (once, on stderr) about every params-file knob that nothing read
// during this run. Keys consumed through paramFile() by generated name
// families (the grid's M_/K_ cell tables) count as read. Returns the count.
inline int reportUnusedParams() {
  const ParamFiles& pf = paramFiles();
  std::set<std::string> keys;
  for (const auto& kv : pf.plain) keys.insert(kv.first);
  for (int v = 0; v < 2; ++v)
    for (const auto& kv : pf.voice[v]) keys.insert(kv.first);
  int bad = 0;
  for (const std::string& k : keys) {
    if (usedParams().count(k)) continue;
    if ((k.size() > 2 && (k[0] == 'M' || k[0] == 'K') && k[1] == '_') ||
        k.compare(0, 9, "DUR_CS_P_") == 0)
      continue;  // read by generated name through paramFile(), above
    std::fprintf(stderr, "puhuja: warning: params knob %s was never read (ignored)\n", k.c_str());
    ++bad;
  }
  return bad;
}

// The default in effect for a voice: tuned_defaults.h's "NAME@f" / "NAME@m", else its "NAME", else the code's.
inline float tunedDefault(const char* name, float def, bool female) {
  const auto& td = tunedDefaults();
  auto t = td.find(std::string(name) + (female ? "@f" : "@m"));
  if (t == td.end()) t = td.find(name);
  return t != td.end() ? t->second : def;
}
inline float tunedDefault(const char* name, float def) { return tunedDefault(name, def, paramVoiceFemale()); }

// PUHUJA_PARAM_LOG=file: append "NAME default" for each knob the first time it is read (tools/knob_search.py
// finds the knobs a text touches this way; the audio does not change).
inline void paramLog(const char* name, float def) {
  static FILE* f = [] { const char* p = std::getenv("PUHUJA_PARAM_LOG"); return p ? std::fopen(p, "a") : nullptr; }();
  if (!f) return;
  static std::mutex mu;
  static std::set<std::string> seen;
  std::lock_guard<std::mutex> lock(mu);
  if (seen.insert(name).second) std::fprintf(f, "%s %.9g\n", name, def), std::fflush(f);
}

// A knob's value for one voice: the params file's line for that voice, its plain line, NAME=value in the
// environment, tuned_defaults.h (for that voice, then plain), the code's default.
inline float param(const char* name, float def, bool female) {
  noteParamUsed(name);
  paramLog(name, tunedDefault(name, def, female));  // the default in effect (tuned_defaults.h first)
  const ParamFiles& pf = paramFiles();
  auto it = pf.voice[female].find(name);
  if (it != pf.voice[female].end()) return it->second;
  it = pf.plain.find(name);
  if (it != pf.plain.end()) return it->second;
  if (const char* v = std::getenv(name)) {
    char* end = nullptr;
    const float x = std::strtof(v, &end);
    if (end != v && !*end && std::isfinite(x)) return x;
    static std::mutex mu;
    static std::set<std::string> told;
    std::lock_guard<std::mutex> lock(mu);
    if (told.insert(name).second) std::fprintf(stderr, "puhuja: warning: %s=%s in the environment is not a finite number (ignored)\n", name, v);
  }
  return tunedDefault(name, def, female);
}

// A knob for the process's voice (paramVoiceFemale: -female on the command line). Most knobs have one value for
// both voices; one that has a value per voice (an "@f" / "@m" entry) is read as a VoiceKnob instead, so that two voices
// in one process (a duet: Synth objects of either voice side by side) each get their own.
inline float param(const char* name, float def) { return param(name, def, paramVoiceFemale()); }

// A knob with a value per voice, both read once: static const VoiceKnob kX("NAME", def); ... kX(female_).
struct VoiceKnob {
  float m = 0, f = 0;
  VoiceKnob(const char* name, float def) {  // (the process's voice read first: PUHUJA_PARAM_LOG logs its default)
    const bool pf = paramVoiceFemale();
    (pf ? f : m) = param(name, def, pf);
    (pf ? m : f) = param(name, def, !pf);
  }
  float operator()(bool female) const { return female ? f : m; }
};

// PUHUJA_PARAM_SCHEMA=file: log typed parameter metadata ("name\tkind\tdefault\tlo\thi\tsearchable")
// so optimizers never treat flags, enums, or pinned voice-identity knobs (e.g., F0) as unconstrained floats.
inline void paramSchemaLog(const char* name, const char* kind, float def, float lo, float hi, bool searchable) {
  static FILE* f = [] { const char* p = std::getenv("PUHUJA_PARAM_SCHEMA"); return p ? std::fopen(p, "a") : nullptr; }();
  if (!f) return;
  static std::mutex mu;
  static std::set<std::string> seen;
  std::lock_guard<std::mutex> lock(mu);
  if (seen.insert(name).second) {
    std::fprintf(f, "%s\t%s\t%.9g\t%.9g\t%.9g\t%d\n", name, kind, def, lo, hi, searchable ? 1 : 0);
    std::fflush(f);
  }
}

// Boolean switch knob (never searched as a continuous float).
inline bool paramFlag(const char* name, bool def) {
  const float d = def ? 1.0f : 0.0f;
  paramSchemaLog(name, "flag", tunedDefault(name, d), 0.0f, 1.0f, false);
  return param(name, d) > 0.5f;
}

// Discrete integer mode / index knob clamped to [lo, hi] (never searched continuously).
inline int paramEnum(const char* name, int def, int lo, int hi) {
  const float d = static_cast<float>(def);
  paramSchemaLog(name, "enum", tunedDefault(name, d), static_cast<float>(lo), static_cast<float>(hi), false);
  const int v = static_cast<int>(std::lround(param(name, d)));
  return std::clamp(v, lo, hi);
}

// Continuous physiological / acoustic parameter clamped to [lo, hi].
// Set searchable=false for speaker-identity anchors (such as base F0) that optimizers must not drift.
inline float paramPhysVoice(const char* name, float def, float lo, float hi, bool female, bool searchable = true) {
  paramSchemaLog(name, "phys", tunedDefault(name, def, female), lo, hi, searchable);
  return std::clamp(param(name, def, female), lo, hi);
}
inline float paramPhys(const char* name, float def, float lo, float hi, bool searchable = true) {
  return paramPhysVoice(name, def, lo, hi, paramVoiceFemale(), searchable);
}

#endif  // PUHUJA_PARAMS_H_
