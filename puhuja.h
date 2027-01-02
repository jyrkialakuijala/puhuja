// puhuja: a small streaming formant speech synthesizer.
//
// Source-filter model with an aerodynamic source:
//
//   lungs --> glottis (area Ag) --> mouth cavity (pressure Po) --> constriction
//                                                   |             (area Ac)
//                                                   +--> nasal port (area An)
//
// Each phoneme sets targets for the three areas, which move smoothly like
// articulators. The mouth pressure follows from the airflow in through the
// glottis and out through the mouth and nose, and drives everything else:
//
//   voicing: triangle wave, its strength set by the pressure drop across a
//            nearly closed glottis; pitch rises with that drop. The
//            vibration builds up over a few cycles whenever it starts.
//   breath noise at the glottis (h, aspiration): from the glottal opening
//   noise at the constriction (fricatives, bursts): from mouth pressure and
//            the constriction opening, shaped per place of articulation
//   release transient: the change in airflow out of the mouth
//
// So at p t k the voice stops because pressure builds behind the closure,
// the burst is the trapped air escaping, and voicing returns once the
// pressure has fallen and the glottis has closed again.
//
//   voicing + breath noise --> nasal pole/zero --> F5..F1 --> radiation --+--> out
//   constriction noise (labials: into the tract) -------------------------+
//
// The mixed output goes through a 250 Hz high-pass (-6 dB/octave).
//
// Slow parameters: each phoneme places keyframes (parameter targets) on a
// timeline. Between keyframes the formant frequencies, bandwidths, nasal
// zero, voicing amplitude, trill depth and pitch follow Catmull-Rom splines,
// passing exactly through each target. Resonator coefficients are recomputed
// every sample.
//
// Input: Finnish spelling or IPA, as UTF-8 (see pushText). The stream holds
// one phoneme back (to merge "kk", "aa", "ng" and to know which vowel a
// plosive releases into), and a spline segment needs one keyframe of
// lookahead. Call finish() at end of input.
#pragma once

#include <algorithm>
#include <limits>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "filters.h"
#include "larynx.h"
#include "line.h"
#include "tract.h"

namespace puhuja {

class ProsodyGuide;  // prosody.h

enum class Ph : uint8_t {
  // Vowels: Finnish (and shared), then the English-only ones
  // ɪ ɛ ʊ ɔ ʌ ɑ ɒ ɜ.
  A, E, I, O, U, Y, AE, OE, Schwa,
  IH, EH, UH, AO, AH, AA, OH, ER,
  // Plosives, then the affricates ʧ ʤ (a plosive released into a fricative).
  P, T, K, B, D, G, CH, JH,
  // Nasals.
  M, N, NG,
  // Liquids and glides (RR: English approximant ɹ; R is the trilled r).
  L, R, J, V, RR, W,
  // Fricatives (Z, TH, DH, VV: English z θ ð v; V above is the Finnish
  // approximant ʋ).
  S, SH, ZH, F, Z, TH, DH, VV, H,
  // Silence.
  Stop,
  Count
};

// Indices into the parameter vector that the splines interpolate.
enum Param {
  kF1, kF2, kF3,  // formant frequencies (Hz)
  kB1, kB2, kB3,  // formant bandwidths (Hz)
  kFNZ,           // nasal zero (Hz); equal to the nasal pole when oral
  kAV,            // voicing amplitude
  kTrill,         // depth of the r trill amplitude modulation
  kF0Mul,         // pitch relative to the base pitch
  kNumParams
};

struct Params {
  float v[kNumParams] = {500, 1500, 2500, 80, 100, 150, 270, 1, 0, 1};
  float& operator[](int i) { return v[i]; }
  float operator[](int i) const { return v[i]; }
};

struct Keyframe {
  Params p;
  double t;  // time in samples
  bool vowel = false;  // a vowel's target
  bool edge = false;   // a held target's edge: not a formant point (see splineAt)
  bool sung = false;   // part of a sung note (its f0 spline kept monotone, SUNG_F0_MONOTONE: no overshoot at a long note's onset)
  float f0Mod = 1;     // micro-intonation on top of the pitch line
  Ph ph = Ph::Stop;    // the phoneme it belongs to (the sentence planner's demands)
};

// Planning and rendering (Synth): pushText() plans; it appends keyframes (k_, the formant / pitch / voicing
// spline) and events (events_, the articulators' and the breath's movements, sorted by time) along the plan's
// timeline (timeline_: where the next phoneme starts). pull() renders: tick() applies the events that are due and
// startSegment() drops the keyframes it has passed. The two run interleaved when text is streamed, and the output
// must not depend on where the text was cut (tools/chunktest.sh: English and Finnish, both voices, pieces of 1-16
// bytes). The rules that keep it so (2026-12-13):
// - The planner may still change what it has queued: it redraws keyframes when a later sound comes (the pitch back
//   to the last vowel's centre, a phrase's onset pitch back to the pause, the h's formants, a consonant waiting for
//   the next vowel's formants), moves a pause's waiting breath-stop event, and dates events up to ~90 ms before
//   their sound. pull() therefore renders only up to what is final: Synth::frozenBefore(), keysCover() (the spline
//   reads two keyframes past its look-ahead), the pause event, and kEventLeadMs (250 ms) behind timeline_.
// - The planner's look-backs into the events (addEvent's per-field clamp, addPressPulse) see the applied ones too
//   (pastEvents_), trimmed by plan time only, never by how far rendering has got.
// - Plan-time code must not read render state (t_, pressTo_, the filters, the folds). The one exception is the
//   learned drain scale (drainScale_), pinned by SYNTH_DRAIN_SCALE in the tests. The t_ + 1 clamps on event times
//   are safety nets; PUHUJA_LATE_TRACE lists any event planned behind rendering.
//
// Articulatory event: starts movements of the airway openings at time t,
// and/or changes the constriction noise.
struct Event {
  double t = 0;  // time in samples
  float planAir = 0;  // air this sound was planned to use (cm^3), for the drain scale
  // Area targets (cm^2), each with its movement time (ms). < 0: no change.
  float ac = -1, ag = -1, an = -1;
  float acMs = 0, agMs = 0, anMs = 0;
  float acLog = 0;  // SH agent30: the ac glide's geometric share (0: the raised-cosine path in area)
  float shFall = -1;  // SH agent30: >= 0: a voiceless s / ʃ -> vowel offset window starts here (its class: 1 s, 1.25 ʃ)
  // Constriction noise: spectrum, strength, and the share of its energy
  // that goes through the vocal tract (the cavity behind the constriction
  // resonating); the rest is added in parallel (the front cavity).
  bool setNoise = false;
  FricShape shape{};
  float noiseGain = 0;
  float noiseTract = 0;
  float noiseTractGain = 1;  // gain of the tract part
  float noisePost = 1;  // level after the turbulence ceiling (English per-phoneme level)
  // Strength of the release transient (pop) from now on; < 0: no change.
  float pop = -1;
  // Relative lung pressure (phrase endings ease off), reached over pressMs;
  // < 0: no change.
  float press = -1, pressMs = 0;
  float aspGain = -1;  // breath-noise strength from now on (< 0: unchanged)
  float lineAspMul = -1;  // the glottal noise gain factor on the line (a stop's puff; < 0: unchanged)
  float liqShelf = -1;  // LIQ agent31: the source shelf's extra dB share from now on (an ɹ / l; < 0: unchanged)
  float lineGlotFc = -1;  // the glottal noise band's corner x this on the line (an h's breath colour, LINE_H_GFC; < 0: unchanged)
  // LINE_EXPAND_OFF_FRIC: this closure ends into a fricative (1) or not (0); < 0: unchanged. Set at the closure, not when
  // the stop is planned: the planner runs ahead of the sound by as much as the input allows, and the flag set at plan
  // time belonged to whichever stop was planned last (fed 7 bytes at a time, other samples: chunk invariance, 2026-12-10)
  int8_t lineExpOffFric = -1;
  float lineExpandRad = -1;  // how much of the flow into the yielding wall behind a closure radiates (< 0: unchanged; LINE_EN_VD_RADIATE)
  float lineExpandC = -1, lineExpandR = 0;  // this closure's own yielding wall (0: the shared one; C < 0: unchanged; LINE_EN_FIN_HUM_C, _R)
  float lineExpandLp = -2;  // the voiced closure's expansion low-pass (Hz; -1: LINE_EXPAND_LP again; < -1: unchanged; BDG-Z agent20)
  float lineNoiseForce = -1;  // the jet noise as a force (LINE_NOISE_FORCE_HZ; 1: on, 0: off; < 0: unchanged)
  float lineHumpNorm = -2;  // the hump's sampling norm power on the line (-1: LINE_HUMP_NORM again; < -1: unchanged; P agent 10)
  float linePuffLpr = -1;  // the glottal noise low-pass ratio on the line during a stop's puff (0: off; < 0: unchanged)
  float lineFricFade = -1;  // the frication source's fade-out areas x this (voiced fricatives; < 0: unchanged)
  float lineFricReBoth = -1;  // > 0: the jet's Reynolds number low-passed both ways, 0: only its rise (LINE_Z_RE_BOTH; < 0: unchanged)
  float lineFricReSmooth = -1;  // the frication jet's Re pulled this share toward its pitch-period mean (LINE_V_RE_SMOOTH; < 0: unchanged)
  float lineFricReMul = -1;  // the frication jet's Reynolds number x this (LINE_Z_RE_SCALE; < 0: unchanged)
  float lineFricMul = -1;  // the slit noise gain factor on the line (v; < 0: unchanged)
  float hissDip = -1;    // the hiss while the tongue moves between two slits: to this share over hissDipMs (< 0: unchanged)
  float hissDipMs = 10;
  float hissFill = -1;   // the gain on a weak hiss (< 0: unchanged; 1: none), up to LINE_HISS_FILL_MAX
  float lineLevel = -1;  // the prosodic level as a lung-pressure factor on the line (< 0: unchanged)
  float lineRaise = -1;  // the larynx raised by this many cm from this token on (< 0: unchanged)
  float lineSoft = -1, lineExtra = -1;  // a voiced closure's softness and extra length on the line (< 0: unchanged)
  float lineExpand = -1;  // a voiced closure's expansion flow on the line (cm^3/s; 0: the shared knobs; < 0: unchanged)
  float lineSink = -1;  // a sink flow through an open (fricative) tract on the line, the cavity walls yielding (cm^3/s; 0: none; < 0: unchanged)
  float lineHw = -1, lineLip = -1;  // the constriction's half-width and lip cap on the line (< 0: unchanged / none)
  float lineAspHp = -1;  // the aspiration's high-pass on the line (Hz; 0: LINE_ASP_HP; < 0: unchanged)
  float lineNoiseLp = -1;  // the turbulence noise's low-pass on the line (Hz; 0: the voice's default; < 0: unchanged; BLEND agent28)
  float gapOn = -1;  // > 0: a vowel -> voiceless fricative onset envelope starts here (GAP agent29; its class: 1 s ʃ, 2 f θ)
  double gapAt = 0;  // ... the fricative's start (samples), the envelope's time origin
  float lineFricLpr = -1;  // the frication band's low-pass ratio on the line (0: LINE_NOISE_LPR; < 0: unchanged)
  float lineJetD = -1;  // the frication jet's thickness for its noise band on the line (cm; 0: slit area / width; < 0: unchanged)
  float lineJetMix = 1;  // ... how much of that fixed thickness the jet uses (1: fixed; 0: the slit's height; between: geometric blend), applied with lineJetD
  float lineSlitScale = 1;  // ... x the slit's height when it is followed, applied with lineJetD
  float lineJetSmoothMs = -1;  // ... the noise corner's smoothing for this jet (ms; < 0: the global LINE_NOISE_ST_SMOOTH_F_MS), applied with lineJetD
  float lineJetFcMin = 0, lineJetFcMax = 0;  // ... and the corner's range for this jet (Hz; 0: the global 200 / LINE_NOISE_FC_MAX), applied with lineJetD
  float lineX = -1;    // the constriction's place for the line tract (share of its length; < 0: keep)
  bool lineXClosure = false;  // the place is a closure's (a stop, a nasal): LINE_X_SNAP_CLOSURES
  bool lineXShut = false;  // an unburst release into a fricative: the closure moves to the new place while shut
  bool aspBurst = false;  // an aspirated release: the puff's noise starts
  float creak = -1;       // creaky voice from now on (0..1; < 0: unchanged)
  float lineTrill = -1;   // the tongue tip's trill closes the line's constriction this deep (0..1; < 0: unchanged)
  float lineLateral = -1, lineSublingual = -1;  // lateral /l/ supralingual pocket & /r, er/ sublingual cavity (0..1; < 0: unchanged)
  // NASAL agent32: the nasal walls' radiation scale / the nasal HF loss bandwidth from now on; lineNasGeom 1: the
  // connected-speech nasal areas (NAS_*_A_CS, NAS_END_X_CS), 0: the base ones (< 0: unchanged)
  float lineNasRad = -1, lineNasHf = -1, lineNasGeom = -1;
  float lineNasSin = -1;  // NASAL2 agent33: 1 the connected-speech sinus scales (NAS_SIN*_CS), 0 the base ones
  float lineNasK = -1;  // NASAL2 agent33: the velum's coupling point (share of the oral tract; 2: back to the base one; < 0: unchanged)
  float endQ = -1, endQMs = 0;  // round AC CREAK agent31: the phrase-end voice quality envelope target (0..1) and its ramp (ms); < 0: unchanged
  float noiseFadeMs = -1;  // with setNoise: fade-in from silence (< 0: the default)
  // Cavity compliance multiplier (active expansion during voiced closures),
  // reached over expandMs; < 0: no change.
  float expand = -1, expandMs = 0;
  // Breathe in over this many ms (lungs refill, inhaling noise); 0: no.
  float inhaleMs = 0;
  bool inhaleSnatched = false;  // the quick between-words breath (see breathPoint)
  float aspBurstGain = 1;        // the aspiration puff's strength (a stressed word's initial p t k)
  // Speech level target: 0 at a pause (fades out exponentially), 1 when
  // speaking; < 0: no change.
  float speech = -1;
  float speechAttackMs = -1;  // with speech: its rise time (< 0: the default)
};

// How the formants move between the phonemes' targets: a Catmull-Rom spline
// through the keyframes (each target reached on time), or a critically
// damped follower (a spring and damper chasing the current target, as
// articulators do: short sounds undershoot, nothing overshoots).
// Spline: the keyframe spline as it is. Damped: through a critically damped
// follower per formant. Planned: a sentence-level iterative planner (see
// planSentence) replaces the formant and pitch paths by optimised ones.
// The vocal tract: the formant cascade (filters.h resonators on the voice
// source), or the transmission line (line.h; Jyrki 2026-11-01, the fresh
// start): the folds' flow runs through 64 sections of the airway shaped by
// the fitted vowel shapes and the consonant's constriction.
enum class Tract { Formant, Line };

enum class FormantMotion { Spline, Damped, Planned };

// Speaker presets. Male is calibrated to a Finnish male reader (CSS10);
// female to the female speakers of FLEURS Finnish.
enum class VoicePreset { Male, Female };

struct Voice {
  float f0;              // base pitch (Hz)
  float formant[3];      // scale of F1, F2, F3 (shorter vocal tract: higher)
  float highFormants;    // scale of F4, F5 and the higher tract resonances
  float rate;            // duration multiplier (< 1: faster)
  float doubledVowel;    // length of "aa" relative to "a"
  float breathiness;     // multiplier of the breath noise in voicing
  float gain;            // output level
  float treble;          // output treble shelf above 2.5 kHz (dB)
  float air;             // multiplier of the high breath noise (above ~4 kHz)
  float bw[3];           // scale of the F1-F3 bandwidths
  float noiseScale = 1;  // frequency scale of the fricative noise shapes (shorter front cavity)
  float shGain = 1;      // ʃ ʒ noise multiplier
  float glottalGap = 0;  // posterior glottal gap kept open while voicing (cm^2)
  float f4 = 3500, f5 = 4500;  // F4, F5 (Hz) at a neutral F3 and the base pitch
  float microGain = 3;         // the folds' slow micro-variation (kMicro2Gain scale)
  float cycleJitter = 1, cycleShimmer = 1;  // scale of the per-cycle jitter and shimmer (kCycleJitter, kCycleShimmer)
  float sourceTiltDb = -2, sourceUpperCutDb = -1.5f, sourceMidLiftDb = 4;  // the physical source's spectral shaping (dB)
};

class Synth {
 public:
  explicit Synth(float sampleRate = 48000, float baseF0 = 0);  // 0: the voice preset's pitch

  void setCarrier(Carrier c);  // (the shaped pulse gets its own treble shelf)
  void setFormantMotion(FormantMotion m) { motion_ = m; }
  void setTract(Tract t);
  // Deliberate practice delivery: every phoneme and pause lasts this many
  // times as long, while pitch and articulation targets stay as planned.
  // 1 (the default) is ordinary speech; the command line exposes 2 and 3.
  void setPractice(float factor) { practiceScale_ = std::clamp(factor, 1.0f, 3.0f); }
  void updateCarrierGain();  // carrierGain_ from carrier_ and tract_ (setCarrier, setTract)
  // Plans the formant and pitch paths of the keyframes queued since the last
  // call (one sentence; the English reader calls it at each sentence end).
  void planSentence();

  // Select a speaker preset (pitch, formant scaling, tempo, breathiness).
  // Call before pushing text; setBaseF0 afterwards overrides the pitch.
  void setVoice(VoicePreset preset);
  // (pajupilli, singing: CHANGES.md 2026-11-26) A voice between or beyond the two presets: every value of the
  // preset `woman` of the way from the male's to the female's (0 the male, 1 the female, 1.1 a little past her,
  // -0.1 a little past him); what is one or the other (the pulse, the per-voice knobs and filters) from the
  // nearer. 0 and 1 are the presets themselves.
  void setVoiceBlend(float woman);
  void setBaseF0(float f0) { baseF0_ = voice_.f0 = f0; if (larynx_) larynx_->setBaseF0(f0); }
  // (pajupilli, singing: CHANGES.md 2026-11-25) The folds' pitch controller for this voice: the share of the pitch
  // error corrected per cycle, and the flow fluctuation (cm^3/s) from which it learns. A singer holds the pitch
  // asked; a speaker's loose control (PITCH_CONTROL 0.30, kPitchLearnVib 98) does not engage at sung pitches, where
  // the folds swing less. < 0: the speaker's.
  void setPitchControl(float share, float learnVib) { pitchControl_ = share; pitchLearnVib_ = learnVib; }
  // The mean glottal flow from which the pitch controller times the voice's cycles (cm^3/s; < 0: 5, the speaker's).
  // A singer's pianissimo flows less than that and was left uncontrolled, 50 to 80 cents flat (pajupilli, 2026-12-07).
  void setPitchFlowMin(float flow) { pitchFlowMin_ = flow; }
  // The first breath in, given: this long (ms) and this much air (cm^3; the lungs begin that far under full), in place
  // of the speaker's own (always the same from rest). Before the first sound is pushed. (pajupilli, 2026-12-08: a singer's
  // breath by what the phrase to come needs.)
  // holdMs: the breath held that long after it, silent, before the first sound (pajupilli, 2026-12-10: a quick breath
  // taken at the release of the phrase before, the next phrase begun later).
  void setFirstBreath(float ms, float cm3, float holdMs = 0);
  // (pajupilli's copy) Sung: a vowel before a nasal consonant keeps the velum shut until this long before the nasal
  // (ms; <= 0: speech's nasalization through a share of the vowel).
  void setSungNasalLead(float ms) { sungNasalLeadMs_ = ms; }
  // The corner of Expr::tilt's shelf on the folds' flow (Hz; pajupilli, 2026-12-07: the colour by the level).
  void setTiltHz(float hz) { tiltHz_ = hz; }
  // (from pajupilli's copy, singing, 2026-12-14) The folds' layers' coupling x shearX for this voice
  // (LarynxControl::shearX): a singer's, stiffer than speech's. 1: as built.
  void setFoldShear(float shearX) { foldShear_ = shearX; }
  // The same as an absolute coupling (STRING_SHEAR's unit), whatever speech's is; after the voice is set (setVoice,
  // setVoiceBlend). So a new STRING_SHEAR fitted to speech leaves the singers as they were (pajupilli, 2026-12-24).
  void setFoldShearTo(float shear);
  // (from pajupilli's copy, singing, 2026-12-19) the glottal slit's viscous drag x this for this voice
  // (LarynxControl::viscousX; 1: as speech has it).
  void setGlottalViscosity(float x) { glottalViscous_ = x; }
  // (from pajupilli's copy, singing, 2026-12-18) The per-cycle jitter and shimmer (the voice's cycleJitter and
  // cycleShimmer) x these for this voice: a trained singer's cycles vary far less than speech's. 1, 1: speech's.
  void setCycleVariation(float jitterX, float shimmerX) { cycleJitterX_ = jitterX, cycleShimmerX_ = shimmerX; }
  // (from pajupilli's copy, singing, 2026-12-14) A vowel asks for its own shape over a share of its length (0.3 to
  // 0.7 of it) and leans toward the next consonant over its last third (TRANS_ANT_FROM): speech's, where a vowel is
  // 60 to 200 ms. A sung vowel longer than `refMs` keeps the edges of one that long, in ms: its shape asked for from
  // 0.3 x refMs after its beginning to 0.3 x refMs before its end, the lean toward the consonant over the last
  // (1 - TRANS_ANT_FROM) x refMs. 0: speech's shares whatever the length.
  void setSungVowelEdges(float refMs) { sungVowelRefMs_ = refMs; }
  // (pajupilli, singing: CHANGES.md 2026-11-25) What the singer knows of the folds' tension by pitch, so a note
  // starts near its pitch and the controller (the ear) only trims: x[i] multiplies the tension at loHz x 2^(i/12),
  // between the entries by the pitch's logarithm, the end ones beyond. Empty: nothing known (1).
  void setTensionMap(float loHz, std::vector<float> x) { tensionLoHz_ = loHz; tensionMap_ = std::move(x); }
  // ... and the controller's correction right now (1: none), to learn that map from: sing each pitch, read this
  // once it has settled.
  float pitchCorrection() const;
  // (pajupilli, singing: CHANGES.md 2026-11-25) The larynx's place: lowerCm, the whole tract this much longer (a
  // singer's low larynx); raiseScale x the consonants' larynx rise (LINE_RAISE_*; 0: it stays where it is through
  // s k g r). 0 and 1: the speaker's.
  void setLarynx(float lowerCm, float raiseScale) { larynxLow_ = lowerCm; larynxRaiseX_ = raiseScale; }
  // (pajupilli, singing: CHANGES.md 2026-12-08, the trained singer's throat) The throat held as a classical singer
  // holds it, laid on every shape after the vowel's own (all at their defaults: the speaker's, nothing changes):
  //   epiArea: the larynx tube (the epilarynx, from the folds to where the throat widens) this wide on every vowel
  //     (cm^2; 0: each vowel's fitted one); epiLen: its length (cm; 0: LINE_LARYNX_LEN).
  //   hypoArea, hypoLen: the space above the tube (the hypopharynx, with the piriform recesses beside it) at least
  //     this wide and long (cm^2, cm; 0: LINE_HYPO_MUL x the tube's area, LINE_HYPO_LEN). Six times the tube's
  //     opening or more, and the tube rings by itself near 3 kHz: the singer's formant (Sundberg 1974).
  //   rootArea: the tongue's root kept off the throat's back wall: the pharynx, and a vowel's narrowing where it lies
  //     in the pharynx ("ah", "oh"), no narrower than this (cm^2; 0: as fitted from speech).
  //   velum: the port to the nose left this far open through the vowels (cm^2; 0: shut), shut as before where the
  //     mouth is closed or narrowed for a consonant.
  //   piriHz: the piriform recesses as a side branch of piriCm3 cm^3 through a neck of piriNeck cm^2, piriAt cm above
  //     the folds, tuned to this (Hz; 0: LINE_PIRIFORM_HZ's, none by default), its loss piriQ.
  struct SingTract {
    float epiArea = 0, epiLen = 0, hypoArea = 0, hypoLen = 0, rootArea = 0, velum = 0;
    float piriHz = 0, piriCm3 = 2.0f, piriNeck = 1.0f, piriQ = 4.0f, piriAt = 1.5f;
  };
  void setSingTract(const SingTract& s);
  // (pajupilli, singing: CHANGES.md 2026-12-08, the resonance aims) The tract's shape as it is sung, for a practice
  // that computes its resonances: every 10 ms the time (s), the tract's length (cm) and its areas in 44 sections
  // from the folds to the lips (cm^2), as PUHUJA_CAVITY_TRACE prints them. Reads only; nullptr (the default): none.
  struct ShapeProbe { std::vector<float> t, len; std::vector<std::vector<float>> areas; };
  void setShapeProbe(ShapeProbe* p) { shapeProbe_ = p; }
  // (pajupilli, singing: CHANGES.md 2026-11-26) Lighter vocal folds, for a higher voice: their mass x `scale`;
  // and above `kneeHz` (0: nowhere) also x (kneeHz / pitch)^power, so that with power 2 the folds' stiffness
  // stops growing with the pitch from there up. The larynx follows a change within 3 ms. 1, 0: as built.
  // (knee2Hz, power2: a second pivot above the first, from where the mass falls as (knee2Hz / pitch)^power2
  // instead: the crossover between the two is one law, the head voice above it another. 0: one law throughout.
  // The first pivot is rounded over a semitone either side, so the mass has no corner there.)
  void setFoldMass(float scale, float kneeHz = 0, float power = 2, float knee2Hz = 0, float power2 = 2) {
    foldMass_ = scale; foldKneeHz_ = kneeHz; foldPower_ = power; foldKnee2Hz_ = knee2Hz; foldPower2_ = power2;
  }
  // (pajupilli, singing: CHANGES.md 2026-11-26) How firmly the folds are brought together while voicing: their
  // rest gap and the posterior chink x `rest` (1: the speaker's; less: firmer, the flow shut sharply each
  // cycle, the overtones stronger; a trained singer's closure against a speaker's).
  void setAdduction(float rest) { adduction_ = rest; }
  // (pajupilli, singing: CHANGES.md 2026-11-26, the tract shield) The folds shielded from the tract's sound
  // pressure: `share` of it, low-passed at `hz`, no longer pushes on the folds' layers. Where the sung pitch meets
  // the vowel's first resonance the full pressure throws the folds into a rough, flat swing; with half of it taken
  // off (0.5 at 3000 Hz) they hold. share < 0: as built (STRING_P1SUP).
  void setTractShield(float share, float hz) { shield_ = share; shieldHz_ = hz; }
  // (pajupilli, singing: CHANGES.md 2026-11-29, the collision's thickening) Where the folds are pressed on each
  // other the tissue gives way into a thickening, which takes this share of the squeeze, rings at hz with the
  // damping ratio zeta and gives the energy back as the folds part. share < 0: the knobs' (off for speech).
  void setFoldBulge(float share, float hz = 600, float zeta = 0.2f) { bulge_ = share; bulgeHz_ = hz; bulgeZeta_ = zeta; }
  // (pajupilli, singing: CHANGES.md 2026-11-29, the plain closure) The folds' closure without four helpers that
  // shape its waveform: the extra damping while touching (STRING_ZCLOSED), the closed lanes' shared velocity
  // (STRING_CSMOOTHMS), the rounding of the heard area (STRING_ROUND) and the smoothing of the forces along the
  // cord (STRING_FSMOOTH). Off: as built, for speech.
  void setPlainClosure(bool on) { plainClosure_ = on; }
  // (pajupilli, singing: CHANGES.md 2026-12-08, the folds' drive) The share of the air's pressure on the folds'
  // surfaces that moves them (STRING_KAPPA, 0.42 as fitted for speech: the folds open to 0.03-0.05 cm^2 and pass a
  // mean 30-60 cm^3/s at a sung mezzo forte, a fifth of a singer's flow). 1: the whole pressure; the folds swing
  // wider, meet harder, and the flow is cut off more sharply. < 0 (the default): the knob's.
  void setFoldDrive(float share) { foldDrive_ = share; }
  // (pajupilli, singing: CHANGES.md 2026-11-26, a held pitch) The motion plan's smoothness weight for the pitch line
  // alone (PLAN_EPS, 0.05, for all four lines otherwise). A speaker's pitch never rests; a singer's note is to hold
  // still, and with 0.05 a held note wandered 20 to 30 cents around its pitch. < 0: as built.
  void setPitchSmoothing(float eps) { planPitchEps_ = eps; }
  // (pajupilli, singing: CHANGES.md 2026-12-08, the registers) The motion plan's speed limit for the pitch line alone
  // (PLAN_F0VMAX, 3.3 octaves a second: a speaker's; a fifth then takes 180 ms and an octave 300). A yodel's flip
  // between the registers is a leap with no glide. < 0: as built.
  void setPitchSpeed(float octPerS) { planPitchVmax_ = octPerS; }
  // (pajupilli, singing: CHANGES.md 2026-11-26, a held pitch) The speaker's slow random pitch drift (1.2 %, about
  // 20 cents) x this. 1: as built.
  void setPitchDrift(float x) { pitchDriftX_ = x; }
  // Period doubling throughout (0: none): alternate glottal cycles' breath pressure +-x and tension +- a share of
  // it (LarynxControl::diplo), which puts a partial at half the pitch under the voice.
  void setDiplo(float x) { diploX_ = x; }
  // (pajupilli, singing: CHANGES.md 2026-11-26) An expression line over the output's time: at each point (t in s
  // from the first sample pulled, ascending) the lung pressure x `press`, and a vibrato of `vibCents` (the pitch's
  // swing either way) at `vibHz`; straight lines between the points, the first and the last held outside them. A
  // hairpin, a swell, a vibrato beginning late in a note: the singer's, where speech has one level a sound. Empty
  // (the default): none.
  // (cents: the pitch itself moved this far, e.g. a brief aim past a note on arriving at it)
  // (open: the mouth opened for a high note, 0 .. 1: the vowel's shape that far towards "ah"'s, the jaw dropped
  // and the lips flared, which raises the tract's first resonance; a soprano keeps it at or above her pitch)
  // (adduct: the folds' rest gap and chink x this at that moment, on top of setAdduction: < 1 pressed together
  // for a stressed syllable, > 1 let apart for a breathy ghost note)
  // (prior: the folds' tension known beforehand for this moment, cents on top of setTensionMap's: unlike `cents`
  // it does not move the pitch meant, so the pitch controller does not steer towards it; it only has less to correct)
  // (neutral: the vowel's shape this far towards the neutral vowel's, 0 .. 1: a quick or unstressed sung
  // syllable, whose articulators do not reach the vowel)
  struct Expr { double t; float press, vibCents, vibHz; float cents = 0; float open = 0; float adduct = 1; float neutral = 0; float front = 0; float tall = 0; float tilt = 0; float shield = -1; float prior = 0;
    // (pajupilli, singing: CHANGES.md 2026-12-08, the registers) thin: the folds' mechanism at that moment, 0 the
    // thick fold (chest, M1), 1 the thin (falsetto, head: M2), between them a mix; squeeze: the thick fold's medial
    // compression, > 0 a longer closed phase (a loud chest note), < 0 a shorter. LarynxControl::thin, squeeze.
    float thin = 0; float squeeze = 0;
    // (pajupilli, singing: CHANGES.md 2026-12-08, the cover) cover: the vowel closed and rounded with the larynx let
    // down, 0 .. 1: the lips' opening narrower and their tube longer, the jaw a little less open, the tract longer
    // (LINE_COVER_*). It lowers the tract's first resonance, as `open` raises it: a man's voice through its passaggio
    // lets the first resonance fall under the note's second partial this way.
    float cover = 0;
    // (pajupilli, singing: CHANGES.md 2026-12-10, fry) fry: the creaky mechanism (M0), 0 .. 1: the folds slack and
    // pressed, the breath low, alternate cycles strong and weak and every cycle irregular (LINE_FRY_*): a fry onset,
    // a creaky release, the oktavist's lowest notes.
    float fry = 0;
    // (pajupilli, singing: CHANGES.md 2026-12-12, the word-level palette) ring: the larynx tube (the epilarynx)
    // narrowed, 0 .. 1: that share of the way, in log area, from the vowel's own or the throat's to LINE_RING_AREA
    // (0.3 cm^2, a twang's; never widened) (twang, the 2.5-4 kHz ring, on one word); nasal: the port to the nose
    // opened this much more, cm^2 (shut as before where the mouth closes for a consonant); grit: alternate cycles strong
    // and weak this much more (setDiplo's, at that moment): the false folds' growl at half the pitch, on one vowel.
    float ring = 0; float nasal = 0; float grit = 0; };
  void setExpression(std::vector<Expr> e) {
    expr_ = std::move(e);
    exprI_ = 0;
    exprPhase_ = 0;
    vibRateLfo_ = vibDepthLfo_ = 0;
    exprShield_ = -1;
    exprPrior_ = exprThin_ = exprSqueeze_ = exprTilt_ = 0;
    exprOpen_ = exprNeutral_ = exprFront_ = exprTall_ = exprCover_ = exprFry_ = 0;
    exprRing_ = exprNasal_ = exprGrit_ = 0;
    exprAdduct_ = 1;
  }
  // Organic vibrato (singing): slow (~1.5 Hz) fractional wander on vibrato rate and depth,
  // plus respiratory/adduction coupling into subglottal pressure (psCouple per 100 cents)
  // and source spectral tilt (tiltCoupleDb per 100 cents). All 0 = pure steady FM as before.
  void setVibratoOrganic(float rateWander, float depthWander, float psCouple = 0.0f, float tiltCoupleDb = 0.0f) {
    vibRateWander_ = std::max(0.0f, rateWander);
    vibDepthWander_ = std::max(0.0f, depthWander);
    vibPsCouple_ = psCouple;
    vibTiltCoupleDb_ = tiltCoupleDb;
  }
  // Breath support (appoggio): 0 = natural speech lung recoil sag, 1 = trained singer's
  // constant subglottal support all the way down to kLungEmpty; < 0 = BREATH_SUPPORT knob.
  void setBreathSupport(float support) { breathSupport_ = support < 0.0f ? -1.0f : std::clamp(support, 0.0f, 1.0f); }
  // Explicit vocal onset styles for phrase-initial vowels/sonorants (Default: existing soft onset).
  enum class OnsetStyle : uint8_t { Default = 0, Balanced = 1, Breathy = 2, Glottal = 3, Fry = 4 };
  void setOnsetStyle(OnsetStyle s) { onsetStyle_ = s; }
  // Storytelling / folk-prosody delivery mode (STORY_MODE / -story): living vocal grain
  // coupled to phrase effort, phrase-level rubato & agogic focus, multi-sentence arcs,
  // and organic pause/breath phrasing. Off by default (bit-exact baseline).
  void setStoryMode(bool on) { storyMode_ = on ? 1 : 0; }
  bool storyMode() const;
  // Reference prosody: a reference reading's profile guides rhythm, pitch and level (prosody.h); nullptr: puhuja's own.
  void setProsodyGuide(ProsodyGuide* g) { prosodyGuide_ = g; }
  // Reference prosody: the reference's gap after the given input word (1-based as setWord; 0: before the first word), ms; < 0: none.
  float prosodyPauseMs(int sourceWord) const;
  float baseF0() const { return baseF0_; }

  // The head's resonances: six broad fixed resonances added after the voice (1.9 ... 7.2 kHz; after pajupilli's
  // singer, where the owner found them "very good" for classical singing; 2026-12-08: "sometimes we don't want to
  // use so much head resonance in singing (e.g. blues or folk)"). amount: 0 none, 1 the full ring, between and
  // above scale it linearly; negative: back to the knob HEAD_RES (0 by default, so speech has none). db: the level
  // of their sum at amount 1 (default -4.5, the singer's; below -900: the knob HEAD_RES_DB). May be called at any
  // time, per instance; a change glides over about 30 ms, so it can follow a phrase or a note without a click.
  void setHeadResonance(float amount, float db = -1000.0f) { headRes_ = amount; headResDb_ = db; }
  float headResonance() const { return headRes_; }
  // Gate head resonance by voiced oral openness so mask/head ring warms vowels without ringing on /s/, /t/, or inhales.
  void setHeadResonanceVoiceGate(bool on) { headVoiceGate_ = on ? 1 : 0; }

  // Part of the source that bypasses the formant cascade, relative to the
  // cascade's low-frequency gain of 1. 0 is a pure cascade; 0.03 keeps the
  // highs about 35 dB down instead of vanishing.
  void setLeak(float leak) { leak_ = leak; }

  // Queue one phoneme. wordStart marks the first phoneme of a word
  // (used for the Finnish-like raised first syllable). Two equal phonemes
  // in a row ("kk", "aa") become one long phoneme: a doubled vowel is 1.7x
  // a single one (female voice 1.45x), a doubled consonant 1.4x (plosives:
  // longer closure); ː makes a sound 1.55x.
  void push(Ph ph, bool wordStart = false);
  // The input word number the next pushed phonemes belong to (labels carry it).
  void setWord(int w) { curWord_ = w; }
  // (CSW agent32) the words left in the reader's phrase from the next pushed word on (itself included; 0: unknown):
  // a lookahead for CSW_FIRST (the first word of a phrase of 2+ words counts as connected speech).
  void setPhraseLeft(int n) { phraseLeft_ = n; }

  // Finnish spelling merges in push(): "ng" -> long ŋ, "nk" -> ŋk, "np" ->
  // mp, "tʃ"/"dʒ" -> affricates. On by default; the English reader turns
  // them off since its phonemes are already exact.
  void setSpellingRules(bool on) { spellingRules_ = on; }
  // IPA as written, for the readers of other languages (langreader.h): z is a voiced z (not Finnish "ts"), x a
  // voiceless velar fricative (not "ks"), v a labiodental fricative (not the Finnish approximant ʋ). Off by default.
  void setIpaStrict(bool on) { ipaStrict_ = on; }
  // (pajupilli, singing: CHANGES.md 2026-12-08, the sounds of Spanish and Portuguese) The IPA reader also reads
  // β (the lips' approximant), ʝ (the voiced palatal fricative), ɾ as one tap of the tongue tip and ɨ as the close
  // central vowel. Off (the default): those symbols as before (β ʝ not read, ɾ the untrilled r, ɨ as i).
  void setIpaIberian(bool on) { ipaIberian_ = on; }
  // Strict IPA: y said with its tongue this share of the way to i's (German ü, fronter than the Finnish y; 0: y).
  void setFrontRoundedI(float mix) { frontRoundedI_ = mix; }
  // Strict IPA: the symbols two rule languages say differently, each language's reading (its Language::setup
  // picks it; the defaults: the first named).
  struct IpaReadings {
    // ɕ: the alveolo-palatal sibilant (Japanese shi, Mandarin x: LINE_ALVPAL_*); true: Russian's long, soft щ
    // (LINE_SHCH_MS).
    bool longShch = false;
    // ʈ ɖ: Mandarin's (ɚ's body, LINE_RETROFLEX_*); true: Hindi's (r's curled tongue, LINE_RETRO_*).
    bool hindiRetroflex = false;
    // ʰ: Hindi's breath (LINE_ASP_MS); true: the Bantu languages' (LINE_BANTU_ASP_MS, LINE_BANTU_ASP_LEVEL).
    bool bantuAspiration = false;
    // ʲ: the tongue front raised toward i's (Estonian, LINE_PALATALIZED_MIX); true: Russian's soft consonant (j's
    // shape, LINE_SOFT_MIX; t d released through s z, LINE_SOFT_T).
    bool softPalatal = false;
    // ɤ: Mandarin's e (ʌ toward the neutral vowel, LINE_BACK_UNROUNDED_MIX); true: Estonian õ (o toward it,
    // LINE_RAMSHORN_MIX).
    bool estonianO = false;
    // ʃ: German's sch, the tongue lower and further forward (LINE_DE_SH_LOWER, LINE_DE_SH_FORWARD).
    bool germanSch = false;
    bool germanShort = false;  // short ɔ ʊ darker, ɛ less open than the English ones (LINE_DE_AO_*, LINE_DE_UH_*, LINE_DE_EH_APH)
    // e o ø: the close vowels of German, French, Italian (LINE_CLOSE_E_MIX, _O_, _OE_); false: the rows, e and o as English begins eɪ and oʊ.
    bool closeMid = false;
    bool hissedV = false;  // v after a pause: the English narrow slit (LINE_HISSED_V_AC_START); false: LINE_V_AC_INIT
    float closeE = 1.0f;  // closeMid: the share of LINE_CLOSE_E_MIX that e is raised
  };
  void setIpaReadings(const IpaReadings& r) { ipaReadings_ = r; }

  // Intonation: pitch of the next pushed phoneme (if a vowel), in semitones
  // relative to the base pitch. Overrides the built-in stress / first-syllable
  // pitch for that vowel; the English reader sets every vowel this way.
  // The shared table's formant k (0-2) of a phoneme.
  static float tableFormant(Ph ph, int k);
  void setPitch(float semitones) { nextPitch_ = semitones; }
  // A second pitch for the next vowel, reached at 3/4 of it (a fall
  // inside a final accented word).
  void setPitchEnd(float semitones) { nextPitchEnd_ = semitones; }
  static constexpr float kNoPitch = -1000.0f;

  // Adjust the next pushed phoneme only (language-specific variants of the
  // shared table): formant targets (0 = keep), duration and level factors.
  struct Shape {
    float f1 = 0, f2 = 0, f3 = 0;
    float length = 1;  // duration multiplier
    float level = 1;   // voicing (and frication noise) multiplier
    float prosody = 1;  // the prosodic part of the level alone (arc, accent, stress, function word): the line's lung-pressure factor
    float ms = 0;      // absolute duration (plosives: closure), 0 = table
    float wordMs = 0;  // the planned total of the word's tokens (same units; the reference profile's word rhythm, 0 unknown)
    float ag = -1;     // the glottal opening of the sound (cm^2; < 0: its phoneme's own)
    float press = 1;   // vowels: glottal opening multiplier (< 1 pressed, > 1 lax)
    bool flap = false;  // a d said as a tap (English t/d between vowels)
    bool longL = false;  // the long l of "trouble" (a syllable without a vowel): LINE_L_SYL_REL_AC, LINE_L_SYL_LLIP
    unsigned char dctx = 0;  // a d's context for the line's d knobs (english.cc, D agent9 round J; 0: none)
    bool tMed = false;  // a t between a vowel and an unstressed vowel of its word (english.cc; TD-MED agent27: LINE_TM_*)
    unsigned char eyctx = 0;  // eɪ's context bits for the line's eɪ knobs (english.cc, EY agent10 round K): 8 before an l, 1 closed
                              // syllable (a consonant follows in the word), 2 that consonant a nasal, 4 word-initial
    unsigned char nctx = 0;  // the line's final-n knobs (english.cc, N agent13 round L): 1 an unstressed vowel right before
                             // its word's final n, 2 that final n; 4 (BDG-Z agent20 round R) an n or m right before
                             // its word's final d ("band", "fund", "claimed"); 8 (FN-PLACE agent27 round Y) a word-final
                             // n after a vowel
    unsigned char erctx = 0;  // a word-initial ER0 before a vowel said ə + ɹ (english.cc EN_ER_INIT / EN_ER_INIT_AH,
                              // ER-INITIAL agent13 round L): 1 its ə, 2 its ɹ; a word-medial one (EN_ER_MED, ER-UNSTR
                              // agent25 round W): 3 its first part, 4 its ɹ
    bool ermStop = false;  // a p t k right before a word-medial ER0 + vowel (english.cc EN_ER_MED, ER-UNSTR agent25 round W)
    unsigned char ihctx = 0;  // a standalone ɪ's context for the line's ɪ knobs (english.cc, IH-STRESSED agent14 round M):
                              // 1 stressed, 2 an l next in its word, 4 an n / m next, 8 after l ɹ w, 16 after m n,
                              // 32 a one-vowel word, 128 a voiced obstruent next (IH-EY agent25); on the l / n / m after
                              // a stressed ɪ: 64
    unsigned char owctx = 0;  // oʊ's context for the line's oʊ knobs (english.cc, OW-2 agent26 round X): 1 its o, 2 its
                              // ʊ; 4 an l next in its word, 8 a vowel next in its word, 16 word-final, 32 unstressed;
                              // on the vowel right after an oʊ of its word: 64
    bool bzFinal = false;  // a b d g right before its word's final z ("tubes", "sides", "dogs"; english.cc, BDG-Z agent20
                           // round R: the line's LINE_BZ_* knobs; not the medial ɪgz of "example")
    unsigned char gctx = 0;  // the line's initial-g knobs (english.cc, G-INITIAL agent14 round M): 1 a word-initial g
                             // before a vowel (LINE_GI_*), 2 a g inside a word before a vowel (LINE_GM_X), 3 before l ɹ (LINE_G_LIQ_MEDIAL)
    unsigned char axctx = 0;  // an unstressed ə before a nasal of its word, not word-initial (english.cc, AX-NASAL agent14
                              // round M): 1 always; 2 it is the word's first vowel after one consonant ("Commands"),
                              // 4 after t or d ("Sutton", "Garden"), 8 after a vowel ("Lions", "Ian")
    unsigned char hnctx = 0;  // the hiatus before a nasal (english.cc, UNSTR-N agent20 round R): 1 an unstressed vowel
                              // after a vowel, before a nasal of its word ("being", "Ian"), 2 that nasal, 4 the vowel before
    bool aeNgMed = false;  // an æ before a ŋ that does not end its word ("bank", "anger", not "gang"; english.cc): LINE_EN_NG_PRE_AE_I_MIX
    float pitchDip = 0;  // (PROS2 agent29) semitones: the pitch line dips this far under the vowel's pitch at its onset (EN_ACC_DIP_ST)
    bool redFn = false;  // (REDUCE agent34) a vowel of an unaccented word in connected speech (english.cc; RED_FN)
    float pitchAt = -1;  // (PROS2 agent29) a vowel's pitch anchor as a share of it (english.cc EN_ACC_PITCH_AT; < 0: 0.5)
    // (pajupilli, singing: CHANGES.md 2026-11-25) a sung vowel with setPitch and setPitchEnd: its pitch is reached at
    // this share of it and left at that one (< 0: a falling word's, 0.25 and 0.9), so a note holds its pitch from
    // just after its beginning to just before its end and the move to the next note is in the consonant.
    float sungAt = -1, sungEndAt = -1;
    // The sounds French, German and Italian add (the IPA reader, pushCodepoint), made from a phoneme of the table
    // and a different articulation on the line; the defaults leave every sound as it was.
    // place: the constriction's place on the line (share of the tract's length from the glottis; < 0: the
    // phoneme's own): ɲ ʎ at the hard palate, ç at the palate, x at the velum, ʁ at the uvula.
    float place = -1;
    // shapeAs: the tongue body, jaw and lips of this phoneme's line shape (1 + its Ph; 0: the phoneme's own), mixed
    // shapeMix of the way from the own shape (1: wholly): ɲ ʎ under i's palatal tongue, ɥ in y's rounded shape, ʏ
    // from y's toward ø's (a lax, lower, more central tongue with the lips still rounded).
    unsigned char shapeAs = 0;
    float shapeMix = 1;
    float acScale = 1;  // the constriction's opening x this (ʁ̞: a lowered fricative, its slit wider)
    // nasal: a nasal vowel (French ɑ̃ ɛ̃ ɔ̃ œ̃): the velum lowered through the whole vowel, its port this share of
    // a nasal consonant's (0: oral).
    float nasal = 0;
    // (pajupilli, singing: CHANGES.md 2026-12-09, the nasal vowel sung late) nasalHold: the port's share of `nasal`
    // held through the vowel until its last nasalLateMs, over which it opens to the whole (1, 0: the speaker's, the
    // velum down from the vowel's beginning; nasalLateMs 0 with nasalHold < 1: held at the share throughout).
    float nasalHold = 1, nasalLateMs = 0;
    // affricate: a plosive released into a fricative at its own place (1 + the fricative's Ph; 0: a plain stop):
    // t͡s d͡z p͡f. The frication is affricateLen of the fricative's own length.
    unsigned char affricate = 0;
    float affricateLen = 0.55f;
    // trill: an r whose tongue tip taps the alveolar ridge in the airflow: each tap closes the line's constriction
    // this deep (1: shut), at the trill's rate (0: the r's opening is only its voicing's amplitude modulation).
    float trill = 0;
    // tap: a trill of one contact (ɾ): the tongue tip lets go at the end of the sound itself (ms), whatever follows.
    bool tap = false;
    // (pajupilli, singing: CHANGES.md 2026-12-07) a vowel marked non-syllabic (ɪ̯ ʊ̯ ɐ̯): the glide of the syllable
    // before, not a nucleus of its own (read by ipaSounds' users; the sound itself is as before).
    bool nonSyllabic = false;
    // (pajupilli, singing: CHANGES.md 2026-12-08, the registers) a vowel's held part, as shares of its length: its
    // targets (and with them a sung vowel's pitch) stand from heldFrom to heldTo. < 0: the vowel's middle half (0.25
    // and 0.75), as built: the move from one vowel to the next then takes a quarter of each, a glide of 100 to 300 ms
    // between two sung vowels with no consonant between them. A flip between the registers has none.
    float heldFrom = -1, heldTo = -1;
    // Per-token vocal onset style (0 = inherit Synth::setOnsetStyle / LINE_ONSET_STYLE; 1 Balanced, 2 Breathy, 3 Glottal, 4 Fry).
    unsigned char onset = 0;
  };
  void shapeNext(const Shape& s) { nextShape_ = s; }
  // (pajupilli, singing: CHANGES.md 2026-12-07, the sounds of IPA) One sound as push would emit it: the phoneme, its
  // articulation (place, tongue shape, affricate, nasal vowel, trill, length), long or not, the stress mark before it.
  struct Sound { Ph ph; Shape shape; bool isLong; uint8_t stress; bool wordStart; };
  // The sounds an IPA text becomes (pushText's reading in this synth's settings: setIpaStrict, setSpellingRules),
  // the tokens joined as push joins them (the tie bar's affricate, a long consonant, the marks on the sound before),
  // the pauses left out; nothing is sounded and the synth is as before. A singer pushes them with its own timing.
  std::vector<Sound> ipaSounds(std::string_view ipa);
  bool female() const { return female_; }

  // Level of fricative noise (not plosive bursts) relative to the
  // per-phoneme levels, which are calibrated to Piper's Finnish voice.
  // The English reader uses 4.5 (+13 dB), measured on an English voice-over.
  void setFricationGain(float g) { fricationGain_ = g; }
  // Dark (velarised) l, as in English: the tongue back holds its own
  // position, so l follows the neighbouring vowels much less.
  void setDarkL(bool on) { darkL_ = on; }
  // English: voiceless plosives before a vowel or approximant are
  // aspirated (the glottis closes slowly after the release), except after s.
  void setAspiration(bool on) { aspirate_ = on, english_ = false; }  // (every reader calls it: the English one then calls setEnglish)
  void setEnglish(bool on) { english_ = on; }  // the sounds tuned for English only (LINE_EN_*); aspiration is on in other languages too
  // h between voiced sounds: extra breath noise (x the h gain).
  void setVoicedHNoise(float g, float ag = 0.125f) { voicedHNoise_ = g; voicedHAg_ = ag; }
  // h takes the next vowel's formants early (the vowel whispered).
  void setHTakesVowel(bool on) { hTakesVowel_ = on; }
  // English: a consonant's formants are ranges, not targets. Each formant
  // runs on the line from the previous vowel's to the next vowel's value
  // and is only kept inside the consonant's range (see kFormantRanges), so
  // the formants do not swing to a consonant target and back.
  void setFormantRanges(bool on) { formantRanges_ = on; }
  // Strength of the open-glottis breath noise, x default: in aspiration and
  // the other sounds, and in h.
  void setAspirationGain(float g, float h) { aspirationGain_ = g; hAspirationGain_ = h; }

  // Make the most recently pushed phoneme long (IPA "ː").
  void lengthen();

  // Queue UTF-8 text; may be split anywhere, even inside a character.
  //   Finnish letters: a e i o u y ä ö å p t k b d g m n l r s š h j v f
  //                    (also c q w x z), "ng" = long ŋ, "nk" = ŋk.
  //   IPA: æ ø œ ɑ ɛ ɔ ɪ ʊ ə ɐ ɜ ɚ ʌ ɒ ɨ ɯ ŋ ɡ ʃ ʒ ʧ ʤ ʋ ɾ ʀ, ː or ':' for
  //   length. "tʃ" and "dʒ" are merged into the affricates ʧ and ʤ. The
  //   English vowels ɪ ɛ ʊ ɔ ʌ ɑ ɒ ɜ have their own targets.
  //   Stress: ˈ (primary) and ˌ (secondary) raise the pitch of the syllable
  //   that follows and lengthen its vowels a little; ˌ also inserts an
  //   extra 60 ms pause before it.
  //   Once any stress mark has been seen, unmarked syllables are no longer
  //   raised.
  //   ' ' and newline: 15 ms pause. ',' ';': 195 ms (and a breath when the
  //   air runs low). '.' '!' '?': 150 ms and a breath (180-600 ms).
  //   '-': word boundary without a pause.
  void pushText(std::string_view text);

  // A place where the speaker may breathe in: before a sentence always
  // (sentence = true), at a comma only when the lungs are running low. The
  // inhalation (longer the more air was used) is added as a pause with a soft
  // breathing-in noise. The first sentence gets one automatically.
  // snatched: between words, with no good place for it (a quick, sharper breath).
  // planned: the reader's breath plan asked for it (no air threshold).
  void breathPoint(bool sentence, bool paragraph = false, bool snatched = false, bool planned = false);
  float plannedAir() const { return planVolume_; }  // lung volume planned so far (cm^3)
  // For the reader's breath planner: the lungs' capacity, the volume below
  // which the pressure sags and the one where it collapses (cm^3), the air
  // a phoneme takes (cm^3/s of its planned duration) and the learned ratio
  // of the larynx's real drain to that table.
  float lungVolume() const { return lungVolume_; }  // the air in the lungs now, as rendered (cm^3)
  float lungMax() const;
  float lungFloor() const;
  float lungEmpty() const;
  static float airRate(Ph ph);
  float airScale() const;  // x airRate: the line tract's folds pass more air than the table (kLineAirScale)
  float drainScale() const;  // the planner's air scale (SYNTH_DRAIN_SCALE until learned)
  // The next vowel starts with a glottal onset (folds pressed, then released).
  void glottalOnset() { glottalOnsetNext_ = true; }
  // The next vowel ends in creaky voice (a low statement ending).
  void creakyEnd() { creakNext_ = true; }

  // End of input: lets the last phonemes be rendered.
  void finish();

  // PUHUJA_SEED (main.cc): the randomness of a render, the folds' jitter and micro-variation and the formant path's
  // noise (rng_, shared) and the line's frication noise, starts from seed instead of the built-in states, so two
  // draws of the same text differ by a seed, not by a nudge to an unrelated knob (review dsp.md 3, evaluation.md).
  void seedNoise(uint64_t seed);
  // The nose's own draw (LINE_NTREE's uneven cells) on this seed, so that two voices, two speakers, have noses of
  // their own; default 2 (the owner's pick, 2026-12-10), 0: the fixed nose before it. Before the voice sounds (from
  // pajupilli's copy).
  void seedNose(uint64_t seed) { line_.setNoseSeed(seed); }
  // ... and starts over at each input line, from the seed and the line (key: a hash of its text), when the line's
  // sounds begin: a word's random numbers no longer depend on the words before it in its shard. Its waveform still
  // does (the folds' state carries over): the same 20 words after two other prefixes, per-word SNR 7-10 dB with or
  // without it; a seed change, 1.3 dB. words1000: sd ~10 words (m+f) over seeds as over shard counts (2026-11-11).
  void markInputLine(uint64_t key);

  // Render up to n mono float32 samples. Returns how many were written;
  // fewer than n means more input (or finish()) is needed.
  // chest (pajupilli, singing: CHANGES.md 2026-12-12): where setChestApart is on, the chest's own sound for the same
  // samples (the trachea's walls radiating through the tissue: a radiator of its own, under the mouth); else zeros.
  size_t pull(float* out, size_t n, float* chest = nullptr);
  // (pajupilli, singing: CHANGES.md 2026-12-12) The folds' driving pressure at the last tick: the lung pressure as it
  // reaches them (dyn/cm^2; 980.7 a cmH2O; 0 in a pause). For measuring (the singer's PJ_SINGER_PSUB_DUMP).
  float lastSubglottal() const { return lastPs_; }
  // The chest apart (the line tract only): its walls' radiation x gain (0: off, as before), through the tissue's
  // low-pass at lpHz, given by pull's chest and not in the voice's own output.
  // Under hpHz cut (two poles): the walls also move with the lungs' slow pressure, a rumble the mouth does not have.
  void setChestApart(float gain, float lpHz = 500, float hpHz = 80) {
    chestGain_ = gain;
    line_.setChestApart(gain > 0, lpHz);
    chestHp_.highPass(hpHz, fs_);
  }

  float sampleRate() const { return fs_; }

  // Phoneme timing of the rendered audio: start and end in seconds from the
  // first output sample, and the IPA symbol ("_" for a pause, "ː" appended
  // when long). Complete after finish() and pulling all audio.
  struct Label {
    double start, end;
    std::string symbol;
    bool wordStart = false;  // the first phoneme of a word
    bool wordJoin = false;   // ... shared with the previous word: a long consonant across the boundary
    int word = -1;           // the input word it belongs to (setWord), -1 unknown
  };
  std::vector<Label> labels() const;

  // The articulation of the rendered audio (the line tract only), for animation and analysis: every frameMs
  // a snapshot of what the tract does. t: seconds from the first output sample (as labels()); f0 (Hz);
  // glottis: the glottal opening (cm^2; ~0 voicing, 0.1-0.3 breathy / voiceless, 0.6 the open h and puffs);
  // velum: the velopharyngeal port (cm^2; ~0 shut, nasals open); place: the consonant constriction's place
  // (share of the tract length from the glottis; < 0 none) and constriction: its area (cm^2; 0 closed, >= 1
  // none); length: the oral tract (cm); areas: the oral area function (cm^2), glottis to lips, sections of
  // length/areas.size() -- the tongue's shape is in it and the lips' opening is its last sections.
  // Call recordArticulation before synthesising; complete after finish() and pulling all audio.
  struct ArticulationFrame {
    double t;
    float f0, glottis, velum, place, constriction, length;
    std::vector<float> areas;
  };
  void recordArticulation(float frameMs) { artFrameMs_ = frameMs; }
  std::vector<ArticulationFrame> articulation() const;

  // The per-token switches (puhuja.cc: the vowel rows' choice, the one-word phrase, connected speech, the reduction
  // weights, the female switch, the cavity scales) as this voice's own. They live on the thread while the voice
  // works: its outermost push(), finish() and pull() put them there and take them back, so several voices, on one
  // thread or several, do not take each other's (from pajupilli's copy, 2026-12-09).
  struct Switches {
    int vowWordSel = 0;
    bool word1 = false, csNow = false, female = false, englishRows = false;
    int sharedAo = 0;
    float redTongue = 1, redLip = 1, redJaw = 1, csScale = 1, fScale = 1;
  };
  struct SwitchesHeld;

 private:
  Switches switches_;
  int switchDepth_ = 0;
  struct Token {
    Ph ph;
    bool isLong;
    bool wordStart;
    uint8_t stress;  // stress mark before this phoneme: 0 none, 1 ˌ, 2 ˈ
    bool doubled = false;  // long because the same vowel was written twice
    float pitch = kNoPitch;  // semitones from the base pitch (vowels; set by setPitch)
    Shape shape;             // per-phoneme adjustment (shapeNext)
    float pitchEnd = kNoPitch;  // a vowel's second pitch, reached at 3/4 of it (setPitchEnd)
    bool wordJoin = false;  // a word boundary falls inside this long consonant ("this century")
    int word = -1;          // the input word (setWord)
    int phraseLeft = 0;     // (CSW agent32) the reader phrase's words left from this word on (setPhraseLeft; 0: unknown)
  };

  void pushCodepoint(uint32_t cp);
  void pushShaped(Ph ph, const Shape& s);  // push ph with s as its shape (the IPA reader's new sounds)
  void planHissDip(float dip, double from, double end);
  float weakFricGain(Ph ph) const;
  float hissFillMax() const;
  void emitAffricateAt(const Token& tok, const Ph* next);  // a plosive released into its Shape::affricate fricative
  void emit(const Token& tok, const Ph* next);
  void emitPlosive(const Token& tok, const Ph* next);
  void coarticulate(Params& p, Ph ph, const Ph* next) const;
  float nextVowelF(Ph next, int k) const;
  void emitAffricate(const Token& tok, const Ph* next);
  void addKeyframe(const Params& p, double t, bool vowel = false);
  // (pajupilli, singing: CHANGES.md 2026-12-09) a pitch-only keyframe at t, the other parameters on the line between
  // its neighbours: a sung note's pitch reached and left where Shape::sungAt and sungEndAt say.
  void insertKnot(double t);
  void addHeld(const Params& p, double t0, double dur, double a, double b, bool vowel = false);
  void addEvent(const Event& e, int srcLine = __builtin_LINE());
  void addEventAt(const Event& e);
  void addPressPulse(double peak, double lowBound, float amount, float riseMs = -1, float fallMs = -1);
  double syllOnsetT_ = -1;  // the start of the current syllable's onset consonants (samples; -1: none)
  bool startSegment();
  float splineAt(int param, double t) const;
  void resolveF1(float target, double tTarget);
  void addLabel(const Token& tok);
  // Reference prosody (prosody.h): a reference reading's rhythm and melody imposed on
  // the tokens through the guide, for comparison. The hook is prosodyOverride.
  void prosodyOverride(Token* tok);
  ProsodyGuide* prosodyGuide_ = nullptr;
  float prosodyWordScale_ = 1.0f;  // the current word's rhythm factor (the words layer)
  int prosodyWord_ = -1;           // the word whose span is open (registered for the warp when the next one starts)
  double prosodyWordT0_ = 0;       // ... and its first token's timeline (samples)
  float prosodyLevelDb_ = 0;       // the level layer, smoothed (PROSODY_LEVEL_MS)
  float prosodyF0St_ = 0;          // the pitch layer, smoothed (PROSODY_F0_MS) and held through the reference's unvoiced frames
  double prosodyF0HeldT_ = -1;     // ... since this render time (samples); -1: no value
  double prosodyPauseT0_ = -1;     // the open run of pause tokens: its start on the timeline (samples), -1 none
  int prosodyLastWord_ = 0;        // the last word started (1-based), for the gap after it
  void prosodyCloseWord();
  float noise();
  float tick();

  void setFixedResonances();

  float fs_;
  bool female_ = false;  // the voice preset (the female's stop puffs are scaled by LINE_PUFF_FEMALE)
  float baseF0_;
  Voice voice_;
  float practiceScale_ = 1.0f;  // deliberate practice slow-down (setPractice)

  // Keyframes: k_[0] is the one before the current segment, k_[1]..k_[2]
  // span the current segment, k_[3] is the one after.
  std::deque<Keyframe> k_;
  double pendingKnotT_ = -1;  // a sung vowel's pitch left here: its knot goes in with the next keyframe (insertKnot)
  float pendingKnotF0_ = 1;
  // Pitch line: the last vowel centre's time (samples, -1: none) and pitch.
  double pitchAnchorT_ = -1;
  float pitchAnchor_ = 1;
  std::deque<Event> events_;  // sorted by time
  // The events tick() has applied, kept for the planner's look-backs (addEvent's clamp, addPressPulse): what the
  // planner sees must not depend on how far rendering has got (chunk invariance). Trimmed by plan time only
  // (trimPastEvents); the two latest press events are always kept.
  std::deque<Event> pastEvents_;
  int pastPress_ = 0;  // press events in pastEvents_
  void trimPastEvents();
  double frozenBefore() const;  // (the planner may still redraw keyframes from this time on)
  bool keysCover(double t) const;  // (pull: the keyframes splineAt reads are queued)
  double timeline_ = 0;       // where the next phoneme starts (samples)
  // A pause's event that waits (after a final voiceless fricative or plosive): when it is due and when the pause
  // began; < 0: none waiting. See emit().
  double pauseCutT_ = -1, pauseCutT0_ = -1;

  // Current segment as cubic polynomials in s in [0,1):
  // p(s) = c0 + c1 s + c2 s^2 + c3 s^3, per parameter.
  float c_[4][kNumParams] = {};
  bool inSegment_ = false;
  double segStart_ = 0, segLen_ = 1, t_ = 0;
  bool finished_ = false;
  double outputStart_ = -1;  // timeline position of the first output sample
  std::vector<std::pair<double, std::string>> labelStarts_;  // (samples, symbol)
  std::vector<char> labelWordStarts_;  // parallel to labelStarts_: 0, 1 word start, 2 shared consonant
  std::vector<int> labelWords_;        // parallel: the input word number
  int curWord_ = -1;

  // Input state.
  uint32_t utf8Cp_ = 0;
  int utf8Need_ = 0;
  bool atWordStart_ = true;
  bool hasPending_ = false;
  std::vector<Sound>* capture_ = nullptr;  // (ipaSounds: emit records the tokens here instead of sounding them)
  Token pending_{};
  uint8_t stressMark_ = 0;  // stress mark waiting for the next phoneme
  bool ipaStrict_ = false;  // setIpaStrict
  bool ipaIberian_ = false;  // setIpaIberian
  float frontRoundedI_ = 0;  // setFrontRoundedI
  IpaReadings ipaReadings_;  // setIpaReadings
  bool tieNext_ = false;  // a tie bar (U+0361) was read: the next fricative is the release of the plosive before it
  float nextPitch_ = kNoPitch;  // setPitch() value waiting for the next phoneme
  float nextPitchEnd_ = kNoPitch;  // setPitchEnd() value
  Shape nextShape_;   // shapeNext() value waiting for the next phoneme
  Shape nextShape2_;  // the shape of the sound after the one being emitted
  bool nextWordStart_ = false;  // the sound after the one being emitted starts a word

  // Prosody / context state.
  int syllable_ = 0;
  bool prevWasVowel_ = false;
  bool zBeforePause_ = false;  // the last sound before these pause tokens was a z (LINE_Z_RE_SCALE)
  float sPauseFric_ = -1.0f;  // a final s's hiss gain through the pause's tokens (LINE_FINAL_S_FRIC; < 0: none)
  float zPauseFric_ = 1.0f;  // a final z's hiss gain, kept through the pause's tokens (LINE_FINAL_Z_FRIC, LINE_Z_FRIC)
  bool prevWasPlosive_ = false;
  bool vlInitPrev_ = false;  // the last plosive was a word-initial k / g before l ɹ (LINE_VL_*, VELAR-L agent15 round N)
  Ph lastPlosivePh_ = Ph::Stop;  // the last plosive emitted (LINE_RB_*: an ɹ after b d g, R-L agent19 round Q)
  bool enDwPrev_ = false;  // the last plosive was an English word-initial d before w (LINE_EN_DW_W_*)
  bool twInitPrev_ = false;  // ... a word-initial t / k before w (LINE_TW_W_*)
  bool tdkgMedialPrev_ = false;  // the last plosive was a t d k g inside a word, not after an s (LINE_R_STOP_MED_LIPA)
  bool trInitPrev_ = false;  // the last plosive was a word-initial t / d before ɹ (LINE_TR_*, CL-INIT agent20 round R)
  bool plInitPrev_ = false;  // the last plosive was a word-initial p before l ɹ (LINE_PL_*, PL-INITIAL agent17 round O)
  bool jIni_ = false;  // the last token was an initial j (Y-INIT agent25: LINE_JI_*)
  bool nIni_ = false;  // the last token was a word-initial n (N-INIT agent26: LINE_NI_*)
  bool jAfterStop_ = false;  // the last token was a j released from a plosive (LINE_U_AFTER_STOP_J)
  bool prevWasNasal_ = false;
  bool prevWasPause_ = false;  // the last emitted phoneme was a pause
  int wordsSincePause_ = 0;  // (TRANS3 agent30) words begun since the last pause token: >= 2 is connected speech
  int phraseLeft_ = 0, curPhraseLeft_ = 0;  // (CSW agent32) setPhraseLeft's value; the current word's (emit)
  bool csSpeech_ = false;  // (STOP agent31) the sound being emitted is in connected speech (word 2+ of a phrase)
  bool nasPressed_ = false;  // NASAL agent32: the last sound was a nasal eased by NAS_PRESS_CS
  float nasSinNow_ = 0.0f;
  float nasKNow_ = -1.0f;  // NASAL2 agent33: the coupling point last set (< 0: base)
  float nasRadNow_ = 1.0f, nasHfNow_ = -1.0f, nasGeomNow_ = 0.0f;  // NASAL agent32: the nasal radiation scale / HF bandwidth last set
  bool lastFi_ = false, afterFi_ = false;  // the last emitted phoneme was a word-initial f before a vowel (LINE_FI_OFF_MS, F-INIT agent26); afterFi_: this phoneme follows one
  bool lastShV_ = false;  // the last emitted phoneme was a ʃ before a full vowel (LINE_SH_V_OFF_MS)
  bool vAfterFric_ = false;  // this v follows a fricative (LINE_V_FRIC_AFTER_FRIC)
  double oyEndT_ = -1;  // the end of the last ɔɪ's ɪ (samples; LINE_PAUSE_RUN_OY)
  float lastVowelF_[3] = {0, 0, 0};  // previous vowel's own targets (for sharpening)
  // Lungs: air left for speaking (cm^3), as planned while phonemes are
  // queued (for breathing decisions) and as simulated while rendering.
  float planVolume_, lungVolume_;
  // Breath planning learns the larynx's real thirst: the air used since the
  // last breath as planned (per-class table) and as simulated, and the
  // scale on the table from their ratio (the 2x2x6 block folds drew 3 x the
  // two-mass model's flow and drained the lung mid-phrase, 2026-10-31).
  float planUsed_ = 0, actualUsed_ = 0, drainScale_ = -1;  // < 0: SYNTH_DRAIN_SCALE on first use
  bool hasSpoken_ = false;     // the first sentence's breath has been taken
  bool spokeSinceBreath_ = false;
  float nextInhaleMs_ = 0;     // inhalation for the next emitted pause
  bool nextInhaleSnatched_ = false, inhaleSnatched_ = false;
  float inhaleLeft_ = 0, inhaleLen_ = 0, inhaleRate_ = 0;  // samples, cm^3/sample
  int inhaleCount_ = 0;  // (PROS agent28) inhalations started; the first one is the utterance's opening breath
  FricationFilter inhaleFilter_;  // airy breath-in noise (bypasses the tract)
  FricationFilter inhaleSnatchFilter_;  // the quick breath's brighter noise
  float speechEnv_ = 1, speechTarget_ = 1;  // fade-out at pauses
  float speechAttackNow_ = 0;  // rise rate in use (per sample)
  float aspBurst_ = 1, kAspBurstDecay_ = 1;  // p t k puff: x aspirationGain_, back to 1
  float kSpeechDecay_ = 0, kSpeechAttack_ = 0;
  bool prevVoiced_ = false;
  int prevVoicedObstruent_ = 0;  // the previous phone was a voiced fricative (1) or plosive (2) (LINE_GD_VOICED_CTX)
  bool inAffricate_ = false;  // emitting the frication part of ʧ / ʤ
  bool lastLInit_ = false;  // the last phoneme was an l after a pause (LINE_L_INIT_OFF_MS)
  bool lastZhOwn_ = false;  // the last ʒ was a standalone one, not a ʤ's frication (LINE_ZH_OFF_MS)
  int jhPos_ = -1;  // the ʤ being emitted: 0 after a pause, 1 medial, 2 before a pause (-1: none; LINE_JH_INIT_* ...)
  bool jhNextH_ = false;  // the j in work is followed by an h (LINE_JH_H_AG)
  double hissFadeEnd_ = -1;
  float lineAcTo_ = -1;  // the constriction area the last event asked for
  double lineXHoldUntil_ = -1;  // the place stays until this sample (LINE_X_REL_HOLD_MS)
  bool lineXShutGo_ = false;
  float lineXEaseFrom_ = 0, lineXEaseTo_ = -1.0f; double lineXEaseT_ = 0;  // the place on its way from one closure to the next (LINE_X_ARTIC_SHUT_EASE_MS)
  bool lineXShutEv_ = false;  // the last place event may move its closure while shut  // a shut closure is on its way to another articulator (LINE_X_ARTIC_SHUT_MS)  // a final affricate's hiss fades until here (samples; LINE_FRIC_PAUSE_FADE_MS)
  bool wordStressed_ = false;  // the word being spoken has had a stressed syllable (LINE_EN_Z_LINK_*)
  bool jhOut_ = false;  // ... before a consonant (LINE_EN_JH_OUT_*)
  bool jhLink_ = false;  // an English ʤ that ends a word before a vowel, in sentences (LINE_EN_JH_LINK_RADIATE)
  float jhRelFric_ = -1;  // the ʤ release's hiss gain (LINE_JH_RAMP_MS, LINE_JH_DECAY)
  int afterJh_ = -1;  // the sound after a ʤ: its jhPos_ (-1: not after a ʤ; LINE_JH_OFF_MS, LINE_JH_ADDUCT_*, LINE_JH_ONSET_DIP)
  float lastJhFric_ = -1;  // the last ʤ release's hiss gain (LINE_JH_TAIL_MS)
  bool chInit_ = false;  // the ʧ being emitted is word-initial (LINE_CHI_*)
  bool afterChi_ = false;  // the sound after a word-initial ʧ (LINE_CHI_OFF_MS, _ADDUCT_*, _TAIL_MS)
  float lastChiFric_ = -1;  // that ʧ release's hiss gain (LINE_CHI_TAIL_MS)
  float chRelFric_ = -1;  // its release's hiss gain (LINE_CHI_BURST / _RAMP_MS / _DECAY)
  bool jhPressed_ = false;  // LINE_JH_PRESS eased the breath through a ʤ: restore it on the next sound
  double gapT0_ = -1;  // GAP agent29: where the current onset envelope started (samples; < 0: none)
  double shFallT_ = -1;  // SH agent30: where the current s / ʃ -> vowel offset window started (samples; < 0: none)
  float shFallCls_ = 0;
  bool lastShFricAffr_ = false;  // SH agent30: the last token was inside an affricate (tʃ: not an s / ʃ offset)
  int shOffTok_ = 0;  // SH agent30: this token is a vowel after an s (1) / ʃ (2)
  float gapCls_ = 0;
  double gapAt_ = 0;
  float gapOutMul_ = 1, gapPsMul_ = 1;  // GAP agent29: this sample's output and lung-pressure factors
  float lineFricMulS_ = 1.0f;  // LINE_FRIC_GLIDE_MS: the frication gain on its way to lineFricMul_
  bool closurePressEased_ = false;  // LINE_CLOSURE_PRESS eased the breath for the current closure
  double phonemeStart_ = 0;   // where the previous phoneme started (samples)
  // Once the input uses stress marks, they decide the raised syllables
  // instead of the Finnish first-syllable rule.
  bool explicitStress_ = false;
  uint8_t curStress_ = 0;  // stress waiting for the next syllable's vowel
  uint8_t sylStress_ = 0;  // stress of the current syllable
  Params last_;  // last keyframe target

  // Aerodynamics.
  Gesture ac_, ag_, an_;  // constriction, glottis, nasal port areas (cm^2)
  Gesture press_;         // relative lung pressure (phrase endings)
  float pressTo_ = 1.0f;  // ... the target it last started towards
  double pulseEnd_ = -1;  // the end of the last planned diaphragm push (LINE_PULSE)
  Gesture expand_;        // cavity compliance multiplier (1 = rigid walls)
  float po_ = 0;          // mouth pressure relative to the lungs (0..1)
  float flowGain_;        // pressure change per sample per unit flow
  float prevOralFlow_ = 0;
  float popScale_ = 1, popTarget_ = 1;
  double pauseStartT_ = -1;  // time of the last pause not yet followed by a pitched vowel
  Ph lastPh_ = Ph::Stop;  // the previous phoneme (micro-intonation)
  Ph prevPh2_ = Ph::Stop;  // the one before it (POST-L-STOP agent22: the vowel before a coda ɹ)
  bool vmPrevZvMed_ = false;  // the previous phoneme was a z / v between two vowels inside a word (MED-Z agent24)
  int prevIhCtx_ = -1;  // the previous phoneme was a standalone ɪ: its Shape::ihctx, else -1 (IH-EY agent25)
  bool fricCsRe_ = false;  // (FRIC agent32) a FRIC_CS_*_RE is in force
  bool fricCsPress_ = false;  // (FRIC agent32) a FRIC_CS_*_PRESS is in force: the next sound restores the pressure
  bool vmPrevDhMed_ = false;  // the previous phoneme was a ð between two vowels inside a word (VFRIC-MED agent22)
  bool glottalOnsetNext_ = false;
  bool creakNext_ = false;
  bool hasPendingRelease_ = false, hasPendingCreak_ = false;
  Event pendingCreak_{0};
  Event pendingRelease_{0};
  float kPopSmooth_ = 0.01f;  // one-pole speed of popScale_ (set from fs: ~2 ms)
  float tension_ = 0;     // slow trace of glottal abduction (raises pitch)
  float kTension_;
  float vibAmp_ = 0;      // current vocal fold vibration amplitude (0..1)
  Biquad physTilt_;       // treble tilt of the physical source
  Biquad physUpperCut_;   // cut around F3 (physical source)
  Biquad physMidLift_;    // lift between F1 and F2 (physical source)
  float physTiltGain_ = 0;
  float kVibGrowth_, kVibDecay_;

  // Constriction noise: two filter slots, crossfaded when the shape changes.
  FricationFilter nf_;
  // Constriction noise: one filter whose shape and gains glide from the
  // previous sound's to the next one's (see tick).
  struct NoiseState {
    FricShape shape{1000, 8000, 3000, 1000, 0};
    float gain = 0, tract = 0, tractGain = 1, post = 1;
  };
  NoiseState nFrom_, nTo_, nNow_;
  float nGlide_ = 1, nGlideStep_ = 0;  // progress 0..1 and its step per sample
  float nLevel_ = 0, nPeak_ = 0;       // recent turbulence strength and its peak
  float kNoiseLevelFollow_ = 0, kNoisePeakDecay_ = 1;
  float trillPhase_ = 0;
  float trillAmp_ = 0;    // current trill depth (follows the airflow)
  float lineTrill_ = 0;   // Event::lineTrill: how far each tap of the trill closes the line's constriction
  float lineTrillAmp_ = 0;  // ... how far that has come (smoothed)
  float tipH_ = 0, tipV_ = 0;  // the tongue tip's distance from the ridge (m) and its speed (m/s) in a trill
  bool lineTrillSet_ = false;  // the last token set it (the next one opens it again)
  bool lineLateralSet_ = false, lineSublingualSet_ = false;
  float kTrillDecay_ = 0, kTrillAttack_ = 0;

  // Voicing source state.
  Carrier carrier_ = Carrier::String;  // the default voice source (Jyrki 2026-11-01: "make line and string the defaults")
  float carrierGain_ = 1.0f;           // the source's output level matched to string's (setCarrier)
  std::unique_ptr<Larynx> larynx_;     // the voice source (larynx.h)
  const PulseShape* pulse_ = nullptr;  // the voice's drawn pulse (set with the voice)
  FormantMotion motion_ = FormantMotion::Damped;
  Tract tract_ = Tract::Line;
  VocalTractLine line_;        // the line tract (Tract::Line)
  float artFrameMs_ = 0;       // recordArticulation: the frame (ms; 0: off)
  double artNext_ = 0;         // the next frame's time (samples, t_)
  std::vector<ArticulationFrame> art_;  // t in samples (t_) until articulation() converts it
  float lineX_ = 0.86f, lineXTarget_ = 0.86f;  // the constriction's place, smoothed
  bool lineXSnapOk_ = true;  // the last place event allows the snap (LINE_X_SNAP_CLOSURES)
  bool lineXArtic_ = false;  // the place moves to the other articulator (LINE_X_ARTIC_MS)
  Event pendingAspEnd_{0};  // a stop's puff: its hiss ends once the folds have closed
  bool hasPendingAspEnd_ = false;
  float lineAspMul_ = 1.0f;  // the glottal noise gain factor (a stop's puff)
  float lineFricFade_ = 1.0f;
  float hissDip_ = 1.0f, hissDipTo_ = 1.0f, hissDipStep_ = 0.0f;  // Event::hissDip
  float lineFricMul_ = 1.0f;  // the slit noise gain factor (LINE_V_FRIC during a v)
  float thPauseCarry_ = -1.0f;  // the θ's hiss gain carried through the pause after it (LINE_TH_PAUSE_CARRY; < 0: none)
  bool thPauseLpr_ = false;  // the pause after a θ is low-passed (LINE_TH_PAUSE_LPR)
  float thCarry_ = -1.0f;  // the θ's hiss gain carried into the next token / pause (LINE_TH_FRIC_CARRY; < 0: none)
  bool afterThWord_ = false, thWordNow_ = false;  // the token after an English θ that begins a word; that θ itself
  bool lineHSpec_ = false;  // an h set its own breath colour / gain / press (LINE_H_GFC, LINE_H_BREATH, LINE_H_LPR, LINE_H_PRESS): the next sound resets them
  bool noiseForce_ = false;  // the plan's lineNoiseForce
  bool lineHAsp_ = false;  // a voiceless h set lineAspMul: the next sound resets it
  float lineLevel_ = 1.0f, lineLevelTarget_ = 1.0f;  // the prosodic level (shape.level) as a lung-pressure factor on the line
  float lineLevelPowIn_ = std::numeric_limits<float>::quiet_NaN(), lineLevelPow_ = 1;  // pow(lineLevel_, kLineLevelExp), cached
  float lineTipOpen_ = 1.0f, kLineTipOpenK_ = -1.0f;  // how far the tongue tip is from the teeth ridge, 0..1 (TractShape::dLen)
  float lineAcPrev_ = 0.0f;  // the constriction area a sample ago (LINE_X_ARTIC_OPEN_AREA)
  float lineRaise_ = 0.0f, lineRaiseTgt_ = 0.0f;  // the larynx raised (cm, eased) and its target
  float lineSoft_ = 1.0f, lineExtra_ = 0.0f, lineExpand_ = 0.0f, lineSink_ = 0.0f;
  double lineVbarFrom_ = -1;  // when the current voiced closure began (LINE_VBAR_MS; < 0: none)
  double lineCloseFrom_ = -1;  // when the current closure (any) began (LINE_VSTOP_VBAR_MS; < 0: open)
  float lineHw_ = 1.0f, lineHwTarget_ = 1.0f, lineLip_ = 0.0f, lineLipTarget_ = 0.0f;  // its half-width and lip cap (0: none)
  float lineXFollow_ = 0;
  int lineCount_ = 0;
  float lineOut_ = 0;
  // The line's articulation: a shape per vowel (and per w, j) at the middle
  // of its sound, interpolated in time (log areas), instead of a blend looked
  // up from the formant path (the blend of shapes is not the shape of the
  // blend: an aʊ offglide came out as an ɪ, 2026-11-02).
  struct LineKey { double t; TractShape s; };
  Event pendingRelax_{0};  // a pause's mouth opening, after the breath has stopped
  bool hasPendingRelax_ = false;
  double relaxAt_ = -1;  // when the current pause's mouth relaxes (samples; -1: none due)
  bool pauseAfterM_ = false;  // an m came before the current pause (LINE_REOPEN_MS)
  double pauseEventT_ = -1;  // the current pause's first event (samples)
  double nasalVowelEndT_ = -1;  // (LINE_NASAL_VOWEL_END_MS) in a pause, a nasal vowel's velum and mouth stay until this time
  double endHoldT_ = -1;  // (LINE_EN_END_HOLD_MS) the mouth keeps a final vowel's shape until this time
  Event pendingKick_{0};  // the glottis closing back after a voiced stop's release kick
  bool hasPendingKick_ = false;
  // Per-instance fs_-dependent filter coefficients (computed from fs_ in Synth::Synth / lazily on first use).
  float kLineTrillK_ = 0;
  float kLineXShutK_ = 0;
  float kLineXArticK_ = 0;
  float kLineRaiseK1_ = 0;
  float kCrOnDecay_ = 0;
  float kLineHwK_ = -1;
  float kLineFricGlideK_ = -1;
  float kProsodyF0A_ = -1;
  double kProsodyHoldS_ = -1;
  float kProsodyLevelA_ = -1;
  float kShelfOpenA_ = -1;
  float kLiqShelfA_ = -1;
  float kLineHfOpenA_ = -1;
  float kOutHpOpenA_ = -1;
  std::deque<LineKey> lineKeys_;
  TractShape lastKeyShape_;  // the last shape pushed (a pause holds it until the voice stops)
  bool haveLastKeyShape_ = false;
  // Tract shape planner (FormantMotion::Planned with the line): each sound
  // demands a shape over a time window, only in the channels that matter to
  // it; a phrase at a time (at every pause) the path of all channels is
  // solved at once by iterative optimization (planShapes), and the line
  // reads the planned path. Channels: kShapeChannels in puhuja.cc.
  static constexpr int kShapeCh = 15;
  struct ShapeDemand { double tA, tB; float x[kShapeCh], w[kShapeCh]; };
  std::vector<ShapeDemand> shapeDemands_;
  std::vector<float> shapePlan_;  // kShapeCh values per frame, from t = 0
  double shapePlanEnd_ = 0;       // the planned horizon (samples)
  std::vector<std::pair<double, double>> transCons_;  // (TRANS_SM_CONS_MASK) consonant intervals (samples)
  std::vector<double> transRel_;  // (TRANS_SM_REL_MS) plosive release times (samples), in order
  void addShapeDemand(double tA, double tB, const TractShape& s, Ph ph, float wScale, float placeFloor = 0.0f);
  void openEarly(double t0, const TractShape& s, Ph ph, const Ph* next);  // (LINE_OPEN_EARLY_MS)
  void planShapes(double tEnd);
  bool shapePlanAt(double t, TractShape* s) const;
  // Sentence planner state: dense log2 F1, F2, F3 and the pitch multiplier
  // per plan frame from planStartT_; keyframes from planFromT_ on are not yet
  // planned. curPh_ tags the keyframes with their phoneme.
  Ph curPh_ = Ph::Stop;
  double planFromT_ = 0, planStartT_ = -1;
  float planHop_ = 240;
  std::vector<float> plan_[4];
  bool planAt(double t, float out[4]) const;
  float formPos_[3] = {0, 0, 0}, formVel_[3] = {0, 0, 0};
  bool formInit_ = false;
  float leak_ = 0.03f;
  float phase_ = 0;
  bool spellingRules_ = true;
  float fricationGain_ = 1;
  bool darkL_ = false;
  bool aspirate_ = false;
  bool english_ = false;
  float voicedHNoise_ = 1, voicedHAg_ = 0.125f;  // h between voiced sounds: noise, glottis
  bool hTakesVowel_ = false;
  bool formantRanges_ = false;
  const Token* rangeTok_ = nullptr;  // the consonant being emitted, if its formants are ranges
  struct RangePending {
    double t;
    Ph ph;
    float centre[3];  // its tuned (coarticulated) F1-F3
    bool f1Line;      // its F1 is drawn by resolveF1 (m n ŋ, an initial ɹ)
  };
  std::vector<RangePending> rangePending_;  // consonant keyframes waiting for the next vowel
  float rangePrevF_[3] = {0, 0, 0};  // previous vowel's formants (as keyframed) ...
  double rangePrevT_ = -1;          // ... and the end of its held part (< 0: none)
  void resolveRanges(const float* nextF, double tNext);
  double hKeyframeT_ = -1;  // time of the h keyframe the next vowel redraws
  float aspirationGain_ = 1, hAspirationGain_ = 1;
  float aspGainTarget_ = 1, aspGainNow_ = 1;  // smoothed toward the target
  float kAspGainFollow_ = 0;
  double kLookAheadSamples_ = 0;  // how far ahead the targets are read
  float pitchFlowMin_ = -1;  // (setPitchFlowMin)
  float sungNasalLeadMs_ = 0;  // (setSungNasalLead)
  float sungVowelRefMs_ = 0;  // (setSungVowelEdges)
  float firstBreathMs_ = -1;  // (setFirstBreath)
  float firstBreathHoldMs_ = 0;  // (setFirstBreath)
  float pitchControl_ = -1, pitchLearnVib_ = -1;  // (setPitchControl; < 0: the speaker's)
  float tensionLoHz_ = 0;  // (setTensionMap)
  std::vector<float> tensionMap_;
  float larynxLow_ = 0, larynxRaiseX_ = 1;  // (setLarynx)
  float foldMass_ = 1, foldKneeHz_ = 0, foldPower_ = 2, foldKnee2Hz_ = 0, foldPower2_ = 2;  // (setFoldMass)
  float adduction_ = 1;  // (setAdduction)
  float shield_ = -1, shieldHz_ = 0;  // (setTractShield)
  float bulge_ = -1, bulgeHz_ = 600, bulgeZeta_ = 0.2f;  // (setFoldBulge)
  bool plainClosure_ = false;  // (setPlainClosure)
  float planPitchEps_ = -1;  // (setPitchSmoothing)
  float pitchDriftX_ = 1;  // (setPitchDrift)
  float diploX_ = 0;       // (setDiplo)
  std::vector<Expr> expr_;  // (setExpression)
  size_t exprI_ = 0;
  double exprPhase_ = 0;
  float exprShield_ = -1;  // (Expr::shield; < 0: setTractShield's)
  float exprPrior_ = 0;  // (Expr::prior, cents)
  float exprThin_ = 0, exprSqueeze_ = 0;  // (Expr::thin, Expr::squeeze)
  float planPitchVmax_ = -1;  // (setPitchSpeed)
  float exprTilt_ = 0, tiltHz_ = 1200;  // (Expr::tilt, setTiltHz)
  float foldShear_ = 1;  // (setFoldShear)
  float glottalViscous_ = 1;  // (setGlottalViscosity)
  float cycleJitterX_ = 1, cycleShimmerX_ = 1;  // (setCycleVariation)
  float exprOpen_ = 0, exprAdduct_ = 1, exprNeutral_ = 0, exprFront_ = 0, exprTall_ = 0;
  float creakTarget_ = 0, creakNow_ = 0, kCreakFollow_ = 0;  // creaky irregularity
  float liqShelfNow_ = 0, liqShelfTarget_ = 0;  // LIQ agent31: extra source shelf share in an ɹ / l (LIQ_R_SHELF ...)
  bool liqShelfSet_ = false;
  // Round AC CREAK agent31: the phrase-end envelope (ramps to endTarget_ by endStep_ per sample), the post-pause
  // onset envelope (1 at the resume, decaying while voicing), their shaped values, the phrase start (samples).
  bool endOpened_ = false;   // the last phrase ended with an opening glottis (LINE_END_OPEN)
  float endOpenPressMs_ = 0;  // ... and its breath ran out over this long
  bool sungPhrase_ = false;  // the last vowel was a sung note: its phrase keeps its tone to the end (no creak, breath or easing)
  float endTarget_ = 0, endNow_ = 0, endStep_ = 0, onNow_ = 0, endE_ = 0, onO_ = 0;
  double phraseStart_ = 0; int phraseWord_ = 0; bool lastPhraseLong_ = false;
  float shelfOpen_ = 1;  // round AA VQ2: the source shelf's openness gate (LARYNX_SRC_SHELF_OPEN)
  float hfOpen_ = 1;  // the eased openness for LINE_HF_BW_CONS
  float hpOpen_ = 0; unsigned hpTick_ = 0;  // OUT_HP_HZ_CONS: the eased openness, a coefficient update counter
  float aspOnsetMs_ = 1e6f;  // ms since the glottis was last open past breathy (LINE_ASP_ONSET_MS)
  bool aspirating_ = false;  // the last plosive's release is closing the glottis
  Event pendingNoise_{0};  // a voiced fricative's noise, after the glottis closed
  bool hasPendingNoise_ = false;
  bool prevUnreleased_ = false;
  bool bdgZ_ = false;  // the last plosive was a b d g after a vowel before a z (BDG-Z agent20 round R: its z's knobs)
  // F1 through l r d: their keyframes waiting for the next vowel, and the
  // last vowel's F1 and time.
  std::vector<std::pair<double, float>> f1Pending_;  // time, least share of the next vowel's F1
  float f1MinShare_ = 0;
  bool f1Transparent_ = false;
  float f1Prev_ = -1;
  double f1PrevT_ = -1;  // the last plosive ran its closure into this one
  float jitter_ = 1;
  float drift_ = 0;   // slow pitch drift
  float pitch1_ = 0, pitch2_ = 0;  // smoothed pitch multiplier (two stages)
  float kPitchLag_ = 0;
  float duty_ = 0.5f;  // carrier duty for the current cycle
  Rng rng_{0x123456789abcdef1ull};
  uint64_t seed_ = 0;  // PUHUJA_SEED (seedNoise; 0: none)
  std::deque<std::pair<double, uint64_t>> reseeds_;  // (plan time, line key): markInputLine's reseeds, applied in tick()

  Biquad outHp_;  // output high-pass (kOutputHighPassHz, -6 dB/octave)
  Biquad lowCut_;  // and a 2nd-order cut at kLowCutHz
  float nasLp_ = 0, kNasLp_ = 0;  // the nasal murmur's low cut
  float roomLp1_ = 0, roomLp2_ = 0, kRoomLp_ = 0;  // room-tone floor
  static constexpr int kHeadModes = 6;  // the head's resonances (HEAD_RES)
  double headA1_[kHeadModes] = {}, headA2_[kHeadModes] = {}, headB_[kHeadModes] = {}, headY1_[kHeadModes] = {}, headY2_[kHeadModes] = {};
  double headX1_ = 0, headX2_ = 0;
  bool headResSet_ = false, headTicked_ = false;
  double headG_ = 0, headGlide_ = 0;  // the gain now, its glide per sample
  float headRes_ = -1, headResDb_ = -1000;  // setHeadResonance(): the amount (< 0: the knob HEAD_RES) and level (< -900: HEAD_RES_DB)
  float chestGain_ = 0, lastChest_ = 0;  // (setChestApart; the chest's sample of the last tick)
  Biquad chestHp_;  // (setChestApart: the chest's rumble cut)
  Biquad shelf_;  // treble shelf on the voice
  Biquad trebleShelf_;  // per-voice output treble (Voice::treble)
  Biquad polesHigh_[3];  // higher-pole correction (physical source)
  Biquad headShelf_;    // head diffraction (physical source)
  Biquad lineEqShelf_, lineEqPeak_;  // the line tract's output EQ (LINE_EQ_*)
  Biquad chestLp_;      // the voice heard straight from the chest (kChestDirect)
  Biquad midCut_;  // low-mid cut on the voice
  Biquad presence_;  // presence lift on the voice
  Biquad breathLp_;  // keeps breath noise out of the highs
  Biquad hbHp1_, hbHp2_;  // the high breath noise's high-pass
  float aspLp_ = 0, kAspLp_ = 1;  // aspiration source tilt (one pole)
  float aspHpState_ = 0, kAspHp_ = 0;  // and its low cut (one pole)
  Biquad airHp1_, airHp2_, airLp_;  // high breath noise: ~4-8 kHz
  BandPass body_[3];  // body (subglottal) resonances of voiced sound
  float shelfGain_ = 0;
  AntiResonator nz_;
  Resonator np_, r1_, r2_, r3_, r4_, r5_;
  Resonator tube_[17];     // the tract's resonances above F5 (see puhuja.cc)
  Resonator cavPole_[10];  // nose / sinus cavities: resonances...
  AntiResonator cavZero_[10];  // ...and their anti-resonances
  float prevTract_ = 0, lipGain_ = 1;  // lip radiation differentiator
  // (setSingTract; last, so the members before keep their place)
  SingTract sing_;
  bool singOn_ = false;
  float singVelum_ = 0;  // (the port in the velum opening's own unit)
  float foldDrive_ = -1;  // (setFoldDrive)
  float exprCover_ = 0;  // (Expr::cover)
  float exprFry_ = 0;    // (Expr::fry)
  float exprRing_ = 0, exprNasal_ = 0, exprGrit_ = 0;  // (Expr::ring, nasal, grit)
  float lastPs_ = 0;  // (lastSubglottal)
  ShapeProbe* shapeProbe_ = nullptr;  // (setShapeProbe)
  // Vocal-pedagogy extensions (items 1-4: organic vibrato, voiced-gated head ring, appoggio, onset style, smooth blend).
  float vibRateWander_ = -1.0f, vibDepthWander_ = -1.0f, vibPsCouple_ = -100.0f, vibTiltCoupleDb_ = -100.0f;
  float vibRateLfo_ = 0.0f, vibDepthLfo_ = 0.0f;
  int headVoiceGate_ = -1;     // < 0: HEAD_RES_VOICE_GATE knob; 0: off; 1: on
  float headVoiceEnv_ = 0.0f;  // smoothed voiced-openness gate for headRes_
  float breathSupport_ = -1.0f;  // < 0: BREATH_SUPPORT knob; 0..1: appoggio support
  OnsetStyle onsetStyle_ = OnsetStyle::Default;
  float womanBlend_ = 0.0f;    // continuous male (0) .. female (1) blend for setVoiceBlend()
  float lineTractScale() const;  // axial tract length scale (1 / tractDiv) for VocalTractLine
  // Storytelling / folk-prosody state (STORY_MODE / setStoryMode).
  int storyMode_ = -1;          // < 0: STORY_MODE knob; 0: off; 1: on
  float storyEffort_ = 1.0f;    // ~120 ms smoothed speaking effort (lc.ps / kLungPressure)
  float storyDrift_ = 0.0f;     // ~0.35 Hz slow organic voice-warmth drift
  Rng storyRng_{0x53746f7279ull};
};

}  // namespace puhuja
