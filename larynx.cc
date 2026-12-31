#include "larynx.h"
#include "params.h"
#include "line.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <cmath>

namespace puhuja {

namespace {

// --- two-mass folds and their driving -----------------------------------
// Fold rest position from the glottal opening: above the voicing position
// the folds move apart; below it they press together, firmly enough at
// ag = 0 (a pause, a glottal stop) to stop the vibration.
constexpr float kFoldRestPerAg = 0.8f;    // rest slit area (cm^2) per unit ag ...
constexpr float kFoldRestOffset = -0.02f; // ... plus this: ag 0.05 -> 0.02 cm^2
constexpr float kFoldRestPressed = -0.15f; // ag 0: pressed shut (vibration stops below ~-0.12)
// Abducted for a voiceless sound (ag = kAgOpen) the folds are this far
// apart. On the linear mapping (0.22 cm^2) all three fold models kept
// vibrating at full abduction, grid and string louder than in the vowel:
// every h was a voiced vowel with noise on top, +4 dB over its vowel in
// "hands" where readers are 3-13 dB under or voiceless (INPUT.md
// 2026-10-31). Real folds stop phonating well before 0.3 cm^2. From
// kAgBreathy (a voiced h) the rest grows smoothly to this.
const float kFoldRestOpen = param("kFoldRestOpen", 5.441361f);  // (1.5 with STRING_REST 0.047 left the folds vibrating in f, a pitch swoop 126 -> 82 Hz through the f of "different", Jyrki: "a swirp", 2026-11-02)
// f0 of the fold model at tension 1: the tension mapping q = target / this.
// 155 is the two-mass model's; the string folds (the default source,
// STRING_F0 105.7) sound at about 128 Hz at q = 1 under the tract's load and
// the speech pressure, so with 155 every vowel came out 0.82 of its command
// (male 117.8 -> 97.6 Hz, female 168.6 -> 136.3; review voice.md B4,
// 2026-11-11). The controller below then engaged only in strong vowels
// (physVib > kPitchLearnVib) and pushed those up to 1.24x, so the melody
// was partly the folds' (with a reference prosody profile: 20 % of cycles corrected, per-vowel
// error sd 0.81 st, realised-vs-commanded slope 0.88). With 126 the vowels
// sit at 1.00 / 0.98 of the command (sd 0.27 st, slope 0.98) and the
// controller stays at 1. To keep today's average pitch with that, lower
// kMaleF0 / kFemaleF0 by 0.83 / 0.81 (ref/opt/lab/BUG-PITCH/keep.params).
const float kFoldNaturalF0 = param("PITCH_NATURAL_F0", 131.73791f);
const float kPitchControl = param("PITCH_CONTROL", 0.290041877f);     // per cycle: share of pitch error corrected
const float kPitchLearnVib = param("kPitchLearnVib", 101.89493f);     // flow fluctuation (cm^3/s) needed to learn (100 before 2026-11-02)
const float kPitchCorrMin = param("kPitchCorrMin", 0.5f), kPitchCorrMax = param("kPitchCorrMax", 2.0f);  // (0.7-1.4 pinned the string folds half an octave low, 2026-11-02)  // the tension correction's range
// Tract load on the folds: each formant mode turns the flow into pressure
// above the glottis (physically the coupling is 30-100x stronger; see
// DESIGN_folds_physics.md).
constexpr float kTractCoupling[3] = {27.0f, 13.5f, 7.2f};
constexpr float kPhysicalGain = 0.5460f;  // flow change per sample to source level
constexpr float kAirPulse = 0.25f;  // share of the high breath pulsed by the flow
// A half-open glottis lets the folds sag in pitch; the speaker's tension
// makes up for it (see TwoMassLarynx::step).
constexpr float kBreathyPitchComp = 0.2f;
constexpr float kBreathyCompMaxAg = 0.18f;
constexpr float kPressedPitchComp = 0.0f;  // tension eased when pressed shut (off: the upturn was the pause's)
// Micro-variation of tension, rest gap and pressure, low-passed to ~kMicroHz
// (real voices: jitter ~1 %, shimmer ~0.6 dB); kMicro2Gain is its overall
// scale (the voice's microGain is relative to 3).
constexpr float kMicro2Gain = 3.0f;
constexpr float kTensionJitter = 0.4f, kRestJitter = 0.12f, kPressureShimmer = 1.6f;
// Per-cycle gaussian deviations (off: they cost HNR). Knobs since round Z (VQ agent28, 2026-11-15): puhuja's
// frame-to-frame f0 jitter 0.19 % (m) / 0.27 % (f) against 0.30-0.57 % in the reference readings.
// 2026-12-28 (Jyrki's ear): 0.00636 -> 0.002 and shimmer 0.028 -> 0.008 for a steadier, more instrument-like male voice: the random level
// of each cycle made most of its roughness above 2 kHz (harmonics to noise -6..-8 -> 0 dB). The female has her own values below.
const float kCycleJitter = param("LARYNX_CYCLE_JITTER", 0.002f), kCycleShimmer = param("LARYNX_CYCLE_SHIMMER", 0.008f);
// The string folds' vibration as the line tract receives it (dB): the flow's movement above LARYNX_SRC_GAIN_HZ only, so the
// steady flow that makes the hiss and the bursts stays. The stiffer cover with more friction (STRING_KAPPA 0.6, 2026-12-29) swings
// 4 dB more, which left the consonants 4 dB weaker beside their vowels.
const float kSrcGain = std::pow(10.0f, param("LARYNX_SRC_GAIN_DB", -4.4f) / 20.0f), kSrcGainHz = param("LARYNX_SRC_GAIN_HZ", 20.0f);
const float kSrcGainInv = 1.0f / kSrcGain;
// The slow micro-variation x this (1: as before).
const float kMicroX = param("LARYNX_MICRO_X", 1.0f);
// Round Z (VQ agent28): a first-order high shelf on the folds' flow as the line tract receives it (dB above
// LARYNX_SRC_SHELF_HZ; 0: none). A sharper effective closure (the mucosal wave's abrupt cut-off): puhuja's voiced
// 4-8 kHz is 12-18 dB under the reference readings, tilt -12.3 dB/oct vs -9.4; only the voice, not the jets' noise.
const float kSrcShelfDb = param("LARYNX_SRC_SHELF_DB", 7.4614304f), kSrcShelfHz = param("LARYNX_SRC_SHELF_HZ", 1875.0f);
// ... a second shelf after it (a negative one above the first makes a broad mid lift), and the female voice's own
// values (_F_; < -900 dB or <= 0 Hz: the male's). Cycle jitter for the female voice: LARYNX_CYCLE_JITTER_F (< 0: the male's).
const float kSrcShelf2Db = param("LARYNX_SRC_SHELF2_DB", 6.0f), kSrcShelf2Hz = param("LARYNX_SRC_SHELF2_HZ", 4000.0f);
const float kSrcShelfFDb = param("LARYNX_SRC_SHELF_F_DB", 7.46f), kSrcShelfFHz = param("LARYNX_SRC_SHELF_F_HZ", 1875.0f);
const float kSrcShelf2FDb = param("LARYNX_SRC_SHELF2_F_DB", 0.0f), kSrcShelf2FHz = param("LARYNX_SRC_SHELF2_F_HZ", 0.0f);
const float kCycleJitterF = param("LARYNX_CYCLE_JITTER_F", 0.0f), kCycleShimmerF = param("LARYNX_CYCLE_SHIMMER_F", 0.0f);
// Round AA (VQ2 agent29): a peaking filter (RBJ, LARYNX_SRC_DIP_DB at LARYNX_SRC_DIP_HZ, Q LARYNX_SRC_DIP_Q) after the
// shelves, x shelfScale like them: the 1875 Hz shelf lifts 3-4 kHz 6-8 dB over the reference
// readings (they dip there). 0 dB: none. _F_DB: the female's (< -900: the male's).
const float kSrcDipDb = param("LARYNX_SRC_DIP_DB", 0.0f), kSrcDipHz = param("LARYNX_SRC_DIP_HZ", 3600.0f);
const float kSrcDipQ = param("LARYNX_SRC_DIP_Q", 1.0f), kSrcDipFDb = param("LARYNX_SRC_DIP_F_DB", -999.0f);
constexpr float kMicroHz = 8;
constexpr int kFoldOversample = TransmissionLine::kSubsteps;  // the folds and the tract step together
constexpr float kFoldAntiAliasHz = 18000;

// The grid's share of the micro-variation (Jyrki: less micro-fluctuation
// there; its irregularity comes from its mass inhomogeneity instead).
constexpr float kGridMicroScale = 0.33f;
// The block folds get none for now (Jyrki, 2026-10-31: "remove all
// micro-variations for now"); their static mass pattern (BLOCK_INHOM, BLOCK_ASYM) stays.
constexpr float kBlockMicroScale = 0.0f;

// --- the drawn pulse ------------------------------------------------------
constexpr float kShapedGain = 10.0f;  // the vowels at the physical source's level (the pulse rides on the folds' envelope)
constexpr float kShapedAcFull = 7.63f;    // the folds' envelope (foldAc) of a full vowel
constexpr float kShapedEnvToPeak = 7.2f;  // envelope to cycle peak
constexpr float kShapedFastFloor = 0.15f;  // the fast envelope under this share of the cycle peak: the folds went quiet
constexpr float kShapedPeriodShare = 0.95f;
constexpr bool kShapedLocked = false;  // restart the pulse at each fold closure (beat-free, but worse in round trips)

// --- the simple waveforms -------------------------------------------------
constexpr float kOpenQuotient = 0.6f;   // glottal pulse: open share of the period
constexpr float kSquareGain = 0.37f;
constexpr float kTriangleGain = 2.48f;
constexpr float kTriangleOpenQuotient = 0.8f;

}  // namespace

std::vector<Larynx::Param> Larynx::controls() const {
  return {{"f0", "Hz", 40, 1000, 100}, {"ps", "dyn/cm^2", 0, 3 * kLungPressure, kLungPressure},
          {"ag", "cm^2", 0, 1, kAgVoice}};
}

// ---------------------------------------------------------------------------
// FoldLarynx

void FoldLarynx::init(float fs, float baseF0, Rng* rng) {
  (void)baseF0;
  fs_ = fs;
  rng_ = rng;
  kVibTrack_ = static_cast<float>(-std::expm1(-1.0 / msToSamples(10, fs_)));
  foldAcHp2_.highPass(250.0f, fs_);
  // (0: not used; the other fold models keep their level)
  if (std::strcmp(name_, "2x16 string") == 0) kSrcGainLp_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * kSrcGainHz / (kFoldOversample * fs_)));
  kPitchRelax_ = static_cast<float>(-std::expm1(-1.0 / msToSamples(200, fs_)));
  kBreathyCompFollow_ = static_cast<float>(-std::expm1(-1.0 / msToSamples(8.0f, fs_)));
  kMicroSmooth_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * kMicroHz / fs_));
  // A 6th-order Butterworth (three identical Q 0.707 sections drooped
  // 3.7 dB at 12-16 kHz).
  const float aaQ[3] = {0.5176f, 0.7071f, 1.9319f};
  for (int k = 0; k < 3; ++k) foldAa_[k].lowPass(kFoldAntiAliasHz, kFoldOversample * fs_, aaQ[k]);
  // Let the folds settle, pressed together, before the first sample (from
  // the neutral position they would spring open with a click).
  // Without lung pressure, as at the first sample (silence has ps = 0):
  // settled under kLungPressure, the grid's pressed folds sprang back when
  // the pressure vanished at the first step, a 500 Hz thump before the
  // speech (Jyrki: "a blimb before it starts", 2026-10-30).
  settle();
}

void FoldLarynx::settle() {
  stalledSamples_ = 0;
  onsetWedge_ = 0;
  core_->reset();
  VocalFolds::Input in{0, 0, 0.7f, kFoldRestPressed};
  in.female = female_;
  const int nSteps = static_cast<int>(0.05f * kFoldOversample * fs_);
  const float dt = 1.0f / (kFoldOversample * fs_);
  for (int i = 0; i < nSteps; ++i) core_->step(dt, in);
  prevFlow_ = core_->flow();
}

void FoldLarynx::setFemale(bool female) {
  if (female == female_) return;
  female_ = female;
  settle();
}

std::vector<Larynx::Param> FoldLarynx::controls() const {
  auto p = Larynx::controls();
  p.push_back({"gap", "cm^2", 0, 0.1f, 0});
  p.push_back({"irregular", "", 1, 3, 1});
  p.push_back({"microGain", "", 0, 10, 3});
  return p;
}

void FoldLarynx::step(const LarynxControl& c, LarynxOutput& out) {
  // Pitch is set by fold tension; a slow controller steers the measured
  // f0 toward the target (as a speaker does), leaving fast effects of
  // pressure and coupling in place.
  const float target = c.f0;
  const float ag = c.ag;
  VocalFolds::Input in;
  in.ps = c.ps;
  in.p1 = p1_;
  in.q = target / kFoldNaturalF0 * pitchCorr_ * c.tensionPrior;
  // (pajupilli, singing) the folds' mass towards what is asked: a critically damped follower, 98 % of a change in
  // 3 ms (w = 5.83 / 3 ms), so the mass never jumps under the tension that was fitted to it.
  if (c.foldMass != foldMass_ || foldMassV_ != 0) {
    const float w = 1944.0f, h = 1.0f / fs_;
    foldMassV_ += h * (w * w * (c.foldMass - foldMass_) - 2 * w * foldMassV_);
    foldMass_ += h * foldMassV_;
    if (std::fabs(c.foldMass - foldMass_) < 1e-5f && std::fabs(foldMassV_) < 1e-3f) foldMass_ = c.foldMass, foldMassV_ = 0;
  }
  in.mass = foldMass_;
  in.shield = c.shield, in.shieldHz = c.shieldHz;
  in.bulge = c.bulge, in.bulgeHz = c.bulgeHz, in.bulgeZeta = c.bulgeZeta, in.female = c.female;
  in.plain = c.plainClosure;
  in.drive = c.drive;
  if (c.thin != 0.0f || c.squeeze != 0.0f) {  // (pajupilli, singing: LarynxControl::thin, squeeze; else the folds as built)
    // The thin fold: its mass x LARYNX_M2_MASS (the body no longer swings, the edge and ligament do), its lips
    // LARYNX_M2_APART cm off the midline, both layers alike (measured: with the lower lip alone drawn back, or the
    // upper, the folds do not start; parallel they swing without meeting, or meet briefly), the medial surface's
    // depth x LARYNX_M2_DEPTH, the layers' coupling x LARYNX_M2_SHEAR, the contact's stiffness x LARYNX_M2_COLL; all
    // in proportion to thin (the mass, the coupling and the contact in the logarithm).
    // The squeeze (the vocalis' work, the thick fold): the coupling x LARYNX_SQ_SHEAR and the contact's stiffness x
    // LARYNX_SQ_COLL per unit (in the logarithm; under zero the other way, and the lips LARYNX_SQ_APART cm apart per
    // unit). (Measured on a baritone's D3 at one unit: the coupling alone, the closed quotient 0.34 -> 0.40 and the
    // flow's steepest fall 1.7 times as steep; the contact softened as well, 0.45, but softened to 0.17 the voice's
    // 2-4 kHz fell 10 dB against the rest: the contact is softened only a little.) On the thin fold it works half as much, and closes the lips' distance by LARYNX_M2_CLOSE of it per unit
    // (a head voice that closes; under zero a falsetto that lets more air through).
    static const float m2Mass = param("LARYNX_M2_MASS", 0.7f), m2Apart = param("LARYNX_M2_APART", 0.007f), m2Close = param("LARYNX_M2_CLOSE", 0.8f);
    static const float m2Depth = param("LARYNX_M2_DEPTH", 0.7f), m2Shear = param("LARYNX_M2_SHEAR", 1.0f), m2Coll = param("LARYNX_M2_COLL", 2.0f);
    // (LARYNX_SQ_SHEAR 0.35 -> 0.45, from pajupilli's copy, 2026-12-18: the squeeze is singing's alone, speech
    // unchanged; a forte baritone D4 fell out of its colliding oscillation for 350 ms with 0.35 since STRING_SHEAR 2)
    static const float sqShear = param("LARYNX_SQ_SHEAR", 0.45f), sqColl = param("LARYNX_SQ_COLL", 0.5f), sqApart = param("LARYNX_SQ_APART", 0.001f);
    const float th = std::clamp(c.thin, 0.0f, 1.0f), sq = std::clamp(c.squeeze, -1.5f, 1.2f), sqW = sq * (1.0f - 0.5f * th);
    in.mass *= std::pow(m2Mass, th);
    in.shear = std::pow(m2Shear, th) * std::pow(sqShear, sqW);
    in.collision = std::pow(m2Coll, th) * std::pow(sqColl, sqW);
    in.depth = 1.0f + (m2Depth - 1.0f) * th;
    in.restLow = in.restTop = m2Apart * th * std::clamp(1.0f - m2Close * sq, 0.1f, 1.6f) + (sq < 0 ? -sqApart * sq * (1.0f - th) : 0.0f);
  }
  in.viscous = c.viscousX;  // (LarynxControl::viscousX: from pajupilli's copy, the singers')
  // (from pajupilli's copy, singing, 2026-12-17: at a forte squeeze LARYNX_SQ_SHEAR pulled the coupling under the
  // string folds' stall, and a baritone's A3..F4 fell silent at f. What a register and a squeeze leave of the voice's
  // own coupling is floored at LARYNX_SHEAR_MIN; speech asks neither, so it is unchanged. 0.496 of the voice's own
  // since 2026-12-24, as 0.62 of speech's was with the singers' x 1.25: it follows shearX, not STRING_SHEAR.)
  if (c.thin != 0.0f || c.squeeze != 0.0f) {
    static const float kShearMin = param("LARYNX_SHEAR_MIN", 0.496f);
    if (kShearMin > 0.0f && in.shear < kShearMin) in.shear = kShearMin;
  }
  if (c.shearX != 1.0f) in.shear *= c.shearX;  // (LarynxControl::shearX: a singer's own coupling)
  // A half-open glottis (breathy h between vowels) lets the folds sag in
  // pitch (-2.4 st in "few who"), faster than the pitch control learns:
  // the tension makes up for it, following the opening over ~8 ms (at
  // once it dropped a semitone at the vowel; over 40 ms it lagged).
  // Only in the breathy range (an h between vowels): opening further, for
  // a voiceless sound, the folds stop anyway, and the added tension raised
  // the pitch at the end of a vowel before it ("God." -> t).
  // Pressing together (a pause's closing, creak) raises the folds' pitch:
  // the phrase ended with a small upturn; the tension eases off for it.
  const float pressed = ag < kAgVoice ? -kPressedPitchComp / kBreathyPitchComp * (kAgVoice - ag) / kAgVoice : 0.0f;
  // (Tapered out between 0.15 and 0.21 cm^2: cut off at 0.18 the tension
  // dropped up to 6 % within 8 ms at vowel -> s/f offsets.)
  const float breathy = (std::clamp((ag - kAgVoice) / (kAgOpen - kAgVoice), 0.0f, 1.0f) + pressed) *
                        (1.0f - smoothstep(kBreathyCompMaxAg - 0.03f, kBreathyCompMaxAg + 0.03f, ag));
  breathyComp_ += (breathy - breathyComp_) * kBreathyCompFollow_;
  in.q *= 1.0f + kBreathyPitchComp * breathyComp_;
  // Micro-variation that the pitch controller does not follow (it learns
  // only slowly): tension, rest gap and lung pressure fluctuate a little,
  // low-passed to ~30 Hz. Real voices: jitter ~1 %, shimmer ~0.6 dB. It
  // also keeps the highest harmonics from being perfectly periodic, which
  // buzzes when the highs are brought up.
  // Two one-pole stages (one let the variation's slope through as noise
  // in the highs: -6 dB/oct only); x1.4 keeps its RMS.
  float micro[3];
  for (int k = 0; k < 3; ++k) {
    microLp_[k] += (noise() - microLp_[k]) * kMicroSmooth_;
    microLp2_[k] += (microLp_[k] - microLp2_[k]) * kMicroSmooth_;
    micro[k] = kMicro2Gain * c.microGain * microScale_ / 3.0f * microLp2_[k];
    if (kMicroX != 1.0f) micro[k] *= kMicroX;
  }
  const float irregular = c.irregular;
  in.q *= 1.0f + kTensionJitter * irregular * micro[0];
  in.ps *= 1.0f + kPressureShimmer * micro[2];
  const float fw = c.womanBlend >= 0.0f ? std::clamp(c.womanBlend, 0.0f, 1.0f) : (c.female ? 1.0f : 0.0f);
  static const bool kFemPhys = paramFlag("VOICE_FEMALE_PHYS", false);
  const float jitF = kCycleJitterF > 0.0f ? kCycleJitterF : (kFemPhys ? 0.0045f : kCycleJitterF >= 0.0f ? kCycleJitterF : kCycleJitter);
  const float shimF = kCycleShimmerF > 0.0f ? kCycleShimmerF : (kFemPhys ? 0.020f : kCycleShimmerF >= 0.0f ? kCycleShimmerF : kCycleShimmer);
  const float jitEff = kCycleJitter + fw * (jitF - kCycleJitter);
  const float shimEff = kCycleShimmer + fw * (shimF - kCycleShimmer);
  in.q *= 1.0f + jitEff * c.cycleJitter * cycleJ_;
  in.ps *= 1.0f + shimEff * c.cycleShimmer * cycleS_;
  // Round AC (CREAK agent31): period doubling at a creaky phrase end, alternate cycles stronger / weaker and longer /
  // shorter (0: off, as before).
  if (c.slack > 0) in.q *= 1.0f - c.slack;
  if (c.creakJ > 0) in.q *= 1.0f + c.creakJ * cycleJ_;
  if (c.creakS > 0) in.ps *= 1.0f + c.creakS * cycleS_;
  if (c.diplo > 0) {
    static const float kDiploQ = param("CREAK_DIPLO_Q", 0.5f);
    in.ps *= 1.0f + c.diplo * diploSign_;
    in.q *= 1.0f + kDiploQ * c.diplo * diploSign_;
  }
  // Fold rest position from the glottal opening (see kFoldRestPerAg).
  const float restVoice = kFoldRestPerAg * kAgVoice + kFoldRestOffset;
  in.rest = ag >= kAgVoice ? kFoldRestPerAg * ag + kFoldRestOffset
                           : kFoldRestPressed + (restVoice - kFoldRestPressed) * ag / kAgVoice;
  if (ag > kAgBreathy) {
    const float restBreathy = kFoldRestPerAg * kAgBreathy + kFoldRestOffset;
    in.rest = restBreathy + (kFoldRestOpen - restBreathy) * smoothstep(kAgBreathy, kAgOpen, ag);
    // Wider than a fricative's: a stop's puff, the tract open and the full
    // lung pressure across the folds, which at kFoldRestOpen kept flapping
    // (a breathy voice under 200 Hz for an aspirated t, 2026-11-04).
    if (ag > kAgOpen) in.rest = kFoldRestOpen * ag / kAgOpen;
  }
  // Its micro-variation: added after the rest position is set (before
  // it, the assignment overwrote it, and the jitter never acted).
  in.rest += kRestJitter * irregular * micro[1];
  // A nearly closed, parallel slit can stay stationary after a pause despite
  // voicing pressure. Allow 9 ms for normal cyclic closure. If still stalled,
  // widen the lower edge by 5 micrometers over 1 ms, then relax over 10 ms
  // as vibration resumes. Only the string model uses the separate edge gaps.
  const bool stalled = ag >= 0.044f && ag < 0.060f && core_->area() < 0.0001f && c.ps > 1000.0f;
  if (!stalled) stalledSamples_ = 0;
  else if (stalledSamples_ <= fs_ * 0.009f) ++stalledSamples_;
  if (stalledSamples_ > fs_ * 0.009f)
    onsetWedge_ = std::min(1.0f, onsetWedge_ + 1000.0f / fs_);
  else if (onsetWedge_ > 0)
    onsetWedge_ = std::max(0.0f, onsetWedge_ - 100.0f / fs_);
  in.restLow += 0.0005f * onsetWedge_;
  // A posterior gap (female voices): softer closure, stronger fundamental.
  // The two-mass folds take it in their rest area; a model with segments
  // along the cord places it at the posterior end itself.
  if (core_->ownChink()) in.gap = c.gap * smoothstep(0.0f, kAgVoice, ag);
  else in.rest += c.gap * smoothstep(0.0f, kAgVoice, ag);
  // Round AA (VQ2 agent29): the voicing rest gap x LARYNX_REST_X (male) / LARYNX_REST_X_F (female; < 0: the male's),
  // fading to x1 as the glottis opens past breathy (a per-voice STRING_REST: the open quotient, H1-H2). 1: as before.
  {
    static const float restX = param("LARYNX_REST_X", 0.97714456f), restXF = param("LARYNX_REST_X_F", -1.0f);
    const float xF = restXF >= 0 ? restXF : restX;
    const float x = restX + fw * (xF - restX);
    if (x != 1.0f) {
      const float k = 1.0f + (x - 1.0f) * (1.0f - smoothstep(kAgBreathy, kAgOpen, ag));
      in.rest *= k;
      in.gap *= k;
    }
  }
  if (c.restX != 1.0f) {  // (pajupilli, singing: Synth::setAdduction) the voicing rest gap and the chink x restX
    const float k = 1.0f + (c.restX - 1.0f) * (1.0f - smoothstep(kAgBreathy, kAgOpen, ag));
    in.rest *= k;
    in.gap *= k;
  }
  // The folds run kFoldOversample times faster than the output, and their
  // flow is low-passed before it is taken once per sample: the flow drops
  // to zero within a sample at each closure, and sampled directly that
  // corner aliases (inharmonic hiss 13-20 dB under the harmonics above
  // 8 kHz).
  float u = 0;
  bool closed = false;
  double closeAt = 0;  // closure time within this sample (0..1)
  // With a line tract the lungs' pressure (with its shimmer) drives the
  // trachea, and the folds see the trachea's pressure below and the line's
  // above, whole: the coupling is the physics (the halved flow and feedback
  // of the first version were patches for an uncalibrated fold flow, review
  // 2026-11-01).
  static const bool kSchurGlottis = paramFlag("LINE_SCHUR_GLOTTIS", paramFlag("PHYS_UPGRADE", true));
  if (line_) line_->setLungPressure(in.ps);
  for (int k = 0; k < kFoldOversample; ++k) {
    if (line_) {
      in.p1 = p1_;
      in.ps = line_->subglottalPressure();
      if (kSrcGainLp_ > 0) {  // the folds feel the pressures of their unscaled flow (LARYNX_SRC_GAIN_DB)
        p1LpG_ += kSrcGainLp_ * (in.p1 - p1LpG_);
        psLpG_ += kSrcGainLp_ * (in.ps - psLpG_);
        in.p1 = p1LpG_ + kSrcGainInv * (in.p1 - p1LpG_);
        in.ps = psLpG_ + kSrcGainInv * (in.ps - psLpG_);
      }
      // The folds feel the pressures of their own flow, not of the flow the source's shelves made of it: each shelf undone,
      // exactly, in the pressure above and below them (LARYNX_SRC_SHELF_BACK 0: as before 2026-12-31). Felt amplified
      // (x 4.7 above 4 kHz) the loop gave energy to the larynx tube's own resonance: a tube of 0.35 cm^2 rang up at
      // 3.4 kHz from one cycle to the next until it blew up (the grid and block folds).
      static const bool kShelfBack = paramFlag("LARYNX_SRC_SHELF_BACK", true);
      if (kShelfBack) {
        const auto undo = [](float y, float k, float a, float& lp) {
          const float x = (y + k * lp) / (1.0f + k);
          lp += a * (x - lp);
          return x;
        };
        in.p1 = undo(undo(in.p1, shK2_, shA2_, p1Sh2_), shK1_, shA1_, p1Sh1_);
        in.ps = undo(undo(in.ps, shK2_, shA2_, psSh2_), shK1_, shA1_, psSh1_);
      }
      in.tractZ = kSchurGlottis ? line_->glottalImpedance() : 0.0f;
      line_->setGlottalArea(core_->area());
    }
    const float raw = core_->step(1.0f / (kFoldOversample * fs_), in);
    if (line_) line_->setGlottalJet(raw, core_->airArea());
    // (pajupilli, singing: LarynxControl::tiltDb) y + (G - 1) (y - lp(y)); the low-pass keeps running at 0 dB.
    const auto tilt = [&](float y) {
      if (kSrcGainLp_ > 0) {
        srcLpG_ += kSrcGainLp_ * (y - srcLpG_);
        y = srcLpG_ + kSrcGain * (y - srcLpG_);
      }
      if (std::isfinite(c.tiltHz) && !(c.tiltHz == mTA_.in))
        mTA_.in = c.tiltHz, mTA_.out = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * c.tiltHz / (kFoldOversample * fs_)));
      srcLpT_ += mTA_.out * (y - srcLpT_);
      if (c.tiltDb == 0.0f) return y;
      if (std::isfinite(c.tiltDb) && !(c.tiltDb == mTG_.in)) mTG_.in = c.tiltDb, mTG_.out = std::pow(10.0f, c.tiltDb / 20.0f) - 1.0f;
      return y + mTG_.out * (y - srcLpT_);
    };
    if (line_) {
      const float db1F = kSrcShelfFDb > -900 ? (kFemPhys && kSrcShelfFDb == 0.0f ? 3.0f : kSrcShelfFDb) : kSrcShelfDb;
      const float db2F = kSrcShelf2FDb > -900 ? kSrcShelf2FDb : kSrcShelf2Db;
      const float dbDF = kSrcDipFDb > -900 ? kSrcDipFDb : kSrcDipDb;
      const float db1Full = kSrcShelfDb + fw * (db1F - kSrcShelfDb);
      const float db2Full = kSrcShelf2Db + fw * (db2F - kSrcShelf2Db);
      const float dbDFull = kSrcDipDb + fw * (dbDF - kSrcDipDb);
      if (db1Full != 0.0f || db2Full != 0.0f || dbDFull != 0.0f) {
        // (the low-passes keep running where shelfScale is 0: no stale state when the shelf fades back in)
        const float db1 = db1Full * c.shelfScale, db2 = db2Full * c.shelfScale;
        // y = x + (G - 1) (x - lp(x)): unity below the corner, G above it.
        const float hz1F = kSrcShelfFHz > 0 ? kSrcShelfFHz : (kFemPhys ? 2600.0f : kSrcShelfHz);
        const float hz2F = kSrcShelf2FHz > 0 ? kSrcShelf2FHz : kSrcShelf2Hz;
        const float hz1 = kSrcShelfHz + fw * (hz1F - kSrcShelfHz);
        const float hz2 = kSrcShelf2Hz + fw * (hz2F - kSrcShelf2Hz);
        const auto memo = [](Memo& m, float x, auto f) {
          if (std::isfinite(x) && !(x == m.in)) { m.in = x; m.out = f(x); }
          return m.out;
        };
        const auto p10 = [](float x) { return std::pow(10.0f, x); };
        const auto oneMinusExp = [](float x) { return static_cast<float>(-std::expm1(static_cast<double>(x))); };
        const float g1 = memo(mG1_, db1 / 20.0f, p10) - 1.0f, g2 = memo(mG2_, db2 / 20.0f, p10) - 1.0f;
        const float a1 = memo(mA1_, -2.0f * 3.14159265f * hz1 / (kFoldOversample * fs_), oneMinusExp);
        const float a2 = memo(mA2_, -2.0f * 3.14159265f * hz2 / (kFoldOversample * fs_), oneMinusExp);
        srcLp_ += a1 * (raw - srcLp_);
        const float y1 = raw + g1 * (raw - srcLp_);
        srcLp2_ += a2 * (y1 - srcLp2_);
        float y2 = y1 + g2 * (y1 - srcLp2_);
        if (dbDFull != 0.0f) {
          const float A = memo(mDipA_, dbDFull * c.shelfScale / 40.0f, p10);
          const float w0 = 2.0f * 3.14159265f * kSrcDipHz / (kFoldOversample * fs_);
          if (!(w0 == dipW0In_)) { dipW0In_ = w0; dipCs_ = std::cos(w0); dipSn_ = std::sin(w0); }
          const float cs = dipCs_, al = dipSn_ / (2.0f * kSrcDipQ);
          const float ia0 = 1.0f / (1.0f + al / A);
          const float b0 = (1.0f + al * A) * ia0, b1 = -2.0f * cs * ia0, b2 = (1.0f - al * A) * ia0;
          const float a1d = -2.0f * cs * ia0, a2d = (1.0f - al / A) * ia0;
          const float o = b0 * y2 + dipZ1_;
          dipZ1_ = b1 * y2 - a1d * o + dipZ2_;
          dipZ2_ = b2 * y2 - a2d * o;
          y2 = o;
        }
        shK1_ = g1 * (1.0f - a1), shK2_ = g2 * (1.0f - a2), shA1_ = a1, shA2_ = a2;
        p1_ = line_->substep(tilt(y2));
      } else {
        shK1_ = shK2_ = 0.0f;
        p1_ = line_->substep(tilt(raw));
      }
    }
    u = foldAa_[2].process(foldAa_[1].process(foldAa_[0].process(raw)));
    if (core_->closedNow()) {
      closed = true;
      closeAt = (k + core_->closeFraction()) / kFoldOversample;
    }
  }
  out.flow = u;
  const float pitchLearnVib = c.pitchLearnVib >= 0 ? c.pitchLearnVib : kPitchLearnVib;  // (singing: Synth::setPitchControl)
  const float pitchControl = c.pitchControl >= 0 ? c.pitchControl : kPitchControl;
  if (physVib_ < pitchLearnVib) pitchCorrTarget_ += (1.0f - pitchCorrTarget_) * kPitchRelax_;
  // The cycle for the pitch controller is timed from the flow waveform: its
  // upward crossing of the mean after a dip under half of it, once per
  // period. The fold models' closure events came 2-4 times per cycle with
  // the string folds (the lanes shut at different moments), the controller
  // read the voice as too high and held it half an octave under its
  // command (93 Hz for 126; the whole sentence a drone, 2026-11-02).
  bool cycleMark = false;
  const float uPrev = prevU_;
  prevU_ = u;
  // (the dip that arms a mark: under half the mean, or, where the flow barely swings (a soft note's near-sinusoidal flow,
  // which may never halve), under the mean by 0.4 of its own swing (physVib_): with the half alone a soft held note got
  // no marks at all and the controller held whatever correction the scoop into it had left, ~+100 c sharp for good; from
  // pajupilli's copy, 2026-12-22. Only for a voice that asked for soft notes' timing, setPitchFlowMin: speech as before)
  // The creak at a phrase's end needs the same: a soft voice with a chink never halves its flow, so its cycles went
  // unmarked and their deviations were never drawn (the female's creak stayed regular whatever its strength).
  const bool creaking = c.slack > 0 || c.creakJ > 0 || c.creakS > 0;
  const float markMin = c.pitchFlowMin >= 0 ? c.pitchFlowMin : creaking ? 1.0f : 5.0f;
  if (u < (c.pitchFlowMin >= 0 || creaking ? std::max(0.5f * flowMean_, flowMean_ - 0.4f * physVib_) : 0.5f * flowMean_)) belowHalf_ = true;
  else if (belowHalf_ && u > flowMean_ && flowMean_ > markMin) {
    belowHalf_ = false;
    cycleMark = true;
  }
  if (cycleMark) {
    // Period from closure to closure, timed to a small fraction of a
    // sample (the zero crossing of the opening between the folds'
    // substeps; whole samples were only good to ~3 cents at 92 Hz).
    // LARYNX_CYCLE_INTERP (1; 0: before 2026-12-13): the mark is the flow's crossing of its mean, between the last
    // sample and this one, interpolated. The closure's own fraction only counted when the folds shut in the very
    // sample of the crossing, which they never did (the crossing is on the opening): every period was whole samples
    // + 0.5, a few cents of noise in the controller (more at the female's pitch).
    static const bool kCycleInterp = param("LARYNX_CYCLE_INTERP", 1.0f) != 0;
    const double closeTime = kCycleInterp ? c.t - 1.0 + std::clamp((flowMean_ - uPrev) / (u - uPrev + 1e-12f), 0.0f, 1.0f)
                                          : c.t + (closed ? closeAt : 0.5);
    const double period = closeTime - lastCloseTime_;
    // The next cycle's deviations (a rough gaussian from two draws).
    cycleJ_ = std::clamp(0.87f * (noise() + noise()), -2.5f, 2.5f);
    cycleS_ = std::clamp(0.87f * (noise() + noise()), -2.5f, 2.5f);
    diploSign_ = -diploSign_;
    lastCloseTime_ = closeTime;
    const float measured = static_cast<float>(fs_ / std::max(period, 1.0));
    {
      static FILE* ptrace = std::getenv("PUHUJA_PITCH_TRACE") ? std::fopen(std::getenv("PUHUJA_PITCH_TRACE"), "w") : nullptr;
      if (ptrace) std::fprintf(ptrace, "%.4f\t%.1f\t%.1f\t%.3f\t%.1f\n", c.t / fs_, target, measured, pitchCorrTarget_, physVib_);
    }
    // Learn only from steady, strong vibration: during onsets and offsets
    // the closures are irregular and would detune the folds.
    // (the correction's range was 0.7-1.4: with the string folds swinging
    // wider the voice sat at 93 Hz against a commanded 126 and the
    // controller could not reach it, the sentence a flat drone, 2026-11-02)
    // Decouple vibrato from the pitch-correction loop: when f0Track > 0, steer toward
    // the note center rather than chasing the 5-7 Hz vibrato modulation with cycle lag.
    const float pitchRef = c.f0Track > 0.0f ? c.f0Track : target;
    if (c.slack <= 0 && physVib_ > pitchLearnVib && measured > 0.5f * pitchRef && measured < 2.0f * pitchRef)
      pitchCorrTarget_ = std::clamp(
          pitchCorrTarget_ * static_cast<float>(std::pow(static_cast<double>(pitchRef) / measured, pitchControl)),
          kPitchCorrMin, kPitchCorrMax);
  }
  // The correction glides over about a cycle instead of jumping at each
  // closure.
  pitchCorr_ += (pitchCorrTarget_ - pitchCorr_) * std::min(1.0f, target / fs_);
  // Tract feedback: each formant mode turns the flow into pressure.
  // (With a line tract attached, p1_ is the line's own pressure from the
  // last substep and stays: overwritten here, the folds saw a different
  // pressure on the first substep of every sample, a 48 kHz glitch that
  // put 30 dB of hiss on the voice, 2026-11-01.)
  if (!line_) {
    const float nyq = 0.45f * fs_;
    p1_ = 0;
    for (int k = 0; k < 3; ++k) {
      tractMode_[k].set(std::clamp(c.formant[k], 100.0f, nyq), std::max(c.bw[k], 20.0f), fs_);
      p1_ += kTractCoupling[k] * tractMode_[k].process(u);
    }
  }
  // Radiated sound ~ rate of change of the flow (lip radiation).
  out.source = (u - prevFlow_) * kPhysicalGain;
  // The folds' loudness: their radiated sound's envelope (~10 ms). The
  // flow's slow changes as the glottis opens or closes do not count, so
  // under an aspiration or an f it is ~0, unlike physVib_.
  // Measured above 250 Hz: soft phonation (the folds barely touching,
  // as a stop closes or voicing starts) is nearly sinusoidal and has almost
  // nothing there, and the drawn pulse, which keeps its harmonics at any
  // level, must go as quiet as the folds' sound does. The flow's slow
  // wander (the glottis opening, the micro-variation) goes with it.
  const float dflow = u - prevFlow_;
  const float dflowHp = foldAcHp2_.process(dflow);
  foldAc_ += (std::fabs(dflowHp) - foldAc_) * kVibTrack_;
  // A fast envelope too: within a steady cycle it swings between
  // the closure spike and the open phase, so it is not a level, but when
  // it falls under kShapedFastFloor of the last cycle's peak the folds have
  // gone quiet mid-cycle (a stop closing, voicing dying) and the drawn
  // pulse follows within a quarter cycle instead of a whole one.
  // Its time constant is a quarter of the current period (a fixed 2 ms
  // let it sag through a low voice's long open phase, and the floor then
  // modulated the pulse within the cycle: crest 11 dB again).
  foldFast_ += (std::fabs(dflowHp) - foldFast_) * std::min(4.0f * c.phaseStep, 1.0f);
  // Per cycle: the loudest sample of the folds' sound in the current cycle
  // of the drawn pulse; the drawn pulse plays the previous cycle's.
  foldCycleMax_ = std::max(foldCycleMax_, std::fabs(dflowHp));
  if (closed && kShapedLocked) {
    foldCycleAmp_ = foldCycleMax_;
    foldCycleMax_ = 0;
  }
  sinceClose_ = closed ? 0 : sinceClose_ + 1;
  prevFlow_ = u;
  // Vibration strength: the flow's fluctuation around its mean, which
  // gates the breath noise (none while the folds are apart and still).
  flowMean_ += (u - flowMean_) * kVibTrack_;
  physVib_ += (std::fabs(u - flowMean_) - physVib_) * kVibTrack_;
  out.puff = std::min(physVib_ / 150.0f, 1.5f) * std::min(u / 400.0f, 1.5f);
  // High breath: mostly steady while the folds vibrate; only kAirPulse of
  // it follows the flow. Switched fully on and off by each glottal cycle
  // it is heard as a buzzing hiss. No stronger in h than in vowels.
  out.airPuff = std::min(physVib_ / 150.0f, 1.0f) *
                (1.0f - kAirPulse + kAirPulse * std::min(u / 400.0f, 1.0f));
  out.closed = closed;
  out.closeAt = static_cast<float>(closeAt);
}

// ---------------------------------------------------------------------------
// PulseLarynx

void PulseLarynx::init(float fs, float baseF0, Rng* rng) {
  fs_ = fs;
  baseF0_ = baseF0;
  folds_.init(fs, baseF0, rng);
  kTriLeak_ = 2.0f * kPi * 5.0f / fs_;  // ~5 Hz: removes drift, keeps the shape
  lipGain_ = fs_ / (2.0f * kPi * kLipRadiationHz);
}

void PulseLarynx::setPulse(const PulseShape& p) {
  pulse_ = &p;
  // On the source only: bursts, frication and aspiration are made in the
  // mouth and must not depend on how the cords work (Jyrki).
  shapedTreble_.highShelf(kTrebleShelfHz, p.trebleDb, fs_);
  pulseAtPitch(baseF0_);
}

std::vector<Larynx::Param> PulseLarynx::controls() const {
  auto p = folds_.controls();
  p.push_back({"f0Wave", "Hz", 40, 1000, 100});
  return p;
}

void PulseLarynx::pulseAtPitch(float f0) {
  const PulseShape& p = *pulse_;
  const float ratio = std::max(f0, 1.0f) / baseF0_;
  float share[PulseShape::kMaxN];
  float open = 0;
  for (int i = 0; i + 1 < p.n; ++i) {
    share[i] = p.share[i] * std::pow(ratio, p.pitchExp[i]);
    open += share[i];
  }
  // The closed phase takes the rest; if the open segments would overflow the
  // period, they shrink together to leave the minimum closed phase.
  const float maxOpen = 1.0f - PulseShape::kMinClosed;
  if (open > maxOpen) {
    for (int i = 0; i + 1 < p.n; ++i) share[i] *= maxOpen / open;
    open = maxOpen;
  }
  share[p.n - 1] = 1.0f - open;
  pulseAt_[0] = 0;
  float mean = 0, prev = 0;
  for (int i = 0; i < p.n; ++i) {
    pulseAt_[i + 1] = pulseAt_[i] + share[i];
    pulseSlope_[i] = (p.height[i] - prev) / std::max(share[i], 1e-4f);
    mean += 0.5f * (prev + p.height[i]) * share[i];
    prev = p.height[i];
  }
  pulseAt_[p.n] = 1.0f;
  pulseMean_ = mean;
}

void PulseLarynx::step(const LarynxControl& c, LarynxOutput& out) {
  // The folds run for everything but the pulse's shape: the airflow, the
  // mouth pressure, the lungs, the onset and offset of the vibration, its
  // weakening under a constriction and the breath noise all come from them,
  // so the stops and fricatives are the same under either source.
  const int sinceClose = folds_.sinceClose();
  folds_.step(c, out);
  const float dt = c.phaseStep;
  if (out.closed && kShapedLocked) {
    // The drawn pulse is locked to the folds, cycle for cycle: at each
    // closure it restarts, with the period the folds just made, and takes
    // the loudness of the cycle that just ended. If the folds do not close
    // again the pulse finishes its cycle and stays in its closed phase.
    const float period = std::clamp(static_cast<float>(sinceClose + 1), fs_ / 500.0f, fs_ / 40.0f);
    sPhase_ = 0;
    // Run a little fast (kShapedPeriodShare of the period just measured):
    // the folds' cycles vary by a few per cent, and a pulse still falling
    // when the next closure restarts it would end in a click.
    sDt_ = 1.0f / (kShapedPeriodShare * period);
    pulseAtPitch(fs_ / period);
  }
  // The shaped pulse: a piecewise-linear flow integrated from its slope,
  // each slope step smoothed with PolyBLEP (band-limited), like the
  // triangle wave. Segment ends, slopes and the mean come from pulseAtPitch.
  const int n = pulse_->n;
  if (!kShapedLocked) {
    // Free-running: the phase wraps at the commanded pitch.
    if (sPhase_ >= 1.0f) {
      sPhase_ -= 1.0f;
      pulseAtPitch(dt * fs_);
    }
    sDt_ = dt;
  }
  const bool running = sPhase_ < 1.0f;
  float slope = 0;
  if (running)
    for (int i = 0; i < n; ++i)
      if (sPhase_ >= pulseAt_[i] && sPhase_ < pulseAt_[i + 1]) slope = pulseSlope_[i];
  // Each slope step is smoothed over the sample before and after it (the
  // one at the restart has no "before": the folds decide when it comes).
  for (int i = 0; i < n; ++i) {
    const float jump = 0.5f * (pulseSlope_[i] - pulseSlope_[(i + n - 1) % n]);
    float t = sPhase_ - pulseAt_[i];
    if (!kShapedLocked) {
      if (t < 0) t += 1.0f;
      slope += jump * polyBlep(t, sDt_);
    } else if (t >= 0 && t < sDt_) {
      slope += jump * polyBlep(t, sDt_);
    } else if (t < 0 && t > -sDt_) {
      slope += jump * polyBlep(1.0f + t, sDt_);
    }
  }
  tri_ += slope * sDt_;
  tri_ -= (tri_ - pulseMean_) * kTriLeak_;
  sPhase_ = kShapedLocked ? std::min(sPhase_ + sDt_, 1.0f) : sPhase_ + sDt_;
  // The folds' loudness, cycle by cycle, with the fast guard (see
  // kShapedFastFloor).
  const float vib = kShapedLocked ? std::min(folds_.cyclePeak(), folds_.fast() / kShapedFastFloor) / kShapedAcFull
                                  : std::min(folds_.loudness() * kShapedEnvToPeak, folds_.fast() / kShapedFastFloor) / kShapedAcFull;
  // The flow plus its rate of change (the lip radiation the other drawn
  // carriers get at the output), applied here at the source so that the
  // output stage is the folds' and the mouth's sounds pass it unchanged.
  out.source = shapedTreble_.process(((tri_ - pulseMean_) + lipGain_ * (tri_ - prevTri_)) * kShapedGain) * vib;
  prevTri_ = tri_;
}

// ---------------------------------------------------------------------------
// WaveLarynx

void WaveLarynx::init(float fs, float baseF0, Rng* rng) {
  (void)baseF0;
  (void)rng;
  fs_ = fs;
  kTriLeak_ = 2.0f * kPi * 5.0f / fs;  // ~5 Hz: removes drift, keeps the shape
}

const char* WaveLarynx::name() const {
  return kind_ == Carrier::Square ? "square wave" : kind_ == Carrier::Triangle ? "triangle pulse" : "glottal pulse";
}

std::vector<Larynx::Param> WaveLarynx::controls() const {
  return {{"f0Wave", "Hz", 40, 1000, 100}, {"duty", "", 0.1f, 0.9f, 0.5f}, {"vibDrive", "", 0, 1, 1}};
}

void WaveLarynx::step(const LarynxControl& c, LarynxOutput& out) {
  const float phase = c.phase, dt = c.phaseStep, duty = c.duty;
  float g = 0;
  if (kind_ == Carrier::Square) {
    // Band-limited pulse wave: high for the first duty of the period,
    // low for the rest, shifted to zero mean, with PolyBLEP-smoothed edges.
    float fall = phase + 1.0f - duty;
    if (fall >= 1.0f) fall -= 1.0f;
    float sq = (phase < duty ? 1.0f : -1.0f) - (2.0f * duty - 1.0f) +
               polyBlep(phase, dt) - polyBlep(fall, dt);
    g = sq * kSquareGain;
  } else if (kind_ == Carrier::Triangle) {
    // Triangle pulse of glottal flow: rises 0 -> 1 while the folds open
    // (duty of the open phase), falls back to 0 as they close, and stays 0
    // while closed. Built by integrating its slope; each slope step is
    // smoothed with PolyBLEP, which keeps the triangle band-limited.
    const float rise = duty * kTriangleOpenQuotient;
    const float fallLen = kTriangleOpenQuotient - rise;
    float slope = phase < rise ? 1.0f / rise : phase < kTriangleOpenQuotient ? -1.0f / fallLen : 0.0f;
    auto edge = [&](float at, float height) {
      float t = phase - at;
      if (t < 0) t += 1.0f;
      slope += 0.5f * height * polyBlep(t, dt);
    };
    edge(0, 1.0f / rise);
    edge(rise, -1.0f / rise - 1.0f / fallLen);
    edge(kTriangleOpenQuotient, 1.0f / fallLen);
    tri_ += slope * dt;
    tri_ -= (tri_ - 0.5f * kTriangleOpenQuotient) * kTriLeak_;
    g = (tri_ - 0.5f * kTriangleOpenQuotient) * kTriangleGain;  // zero mean
  } else if (phase < kOpenQuotient) {
    // Glottal pulse: derivative of the flow pulse U = x^2 - x^3 during the
    // open phase (x in [0,1)), zero while closed. The sharp drop at closure
    // is the main excitation, as in real voicing.
    float x = phase / kOpenQuotient;
    g = 2.0f * x - 3.0f * x * x;
  }
  out.source = g;
  out.flow = 0;  // the synthesizer estimates the flow from the glottal opening
  // Breath noise swelling and fading smoothly with each glottal cycle.
  out.puff = 0;
  if (phase < kTriangleOpenQuotient) {
    const float w = std::sin(kPi * phase / kTriangleOpenQuotient);
    out.puff = w * w;
  }
  out.airPuff = 0;
  out.closed = false;
  if (line_) {
    // Drive the line at its substep rate (four per sample, as the folds do)
    // with this waveform as a nonnegative glottal flow in cm^3/s. The peak
    // follows the vibration estimate; a wide-open glottis (voiceless sounds)
    // gets the shape's mean as a steady flow instead of pulses, as through
    // abducted folds. Without this drive the line was never stepped and
    // these carriers were silent with the line tract.
    static const float kWaveLineFlow = param("WAVE_LINE_FLOW", 420.0f);  // peak flow at full vibration
    constexpr int kSub = TransmissionLine::kSubsteps;
    const float vib = std::clamp(c.vibDrive, 0.0f, 1.0f);
    const float peak = kWaveLineFlow * vib;
    line_->setLungPressure(kLungPressure * vib);
    line_->setGlottalArea(std::max(c.ag, 0.005f));
    const float wide = smoothstep(kAgBreathy, kAgOpen, c.ag);
    const float steady = kind_ == Carrier::Square ? duty
                           : kind_ == Carrier::Triangle ? 0.5f * kTriangleOpenQuotient
                                                        : 0.25f;  // the shapes' cycle means
    float sum = 0;
    for (int k = 0; k < kSub; ++k) {
      float ph = phase + dt * static_cast<float>(k + 1) / kSub;
      if (ph >= 1.0f) ph -= 1.0f;
      float shape;
      if (kind_ == Carrier::Square) {
        shape = ph < duty ? 1.0f : 0.0f;
      } else if (kind_ == Carrier::Triangle) {
        const float rise = duty * kTriangleOpenQuotient;
        shape = ph < rise ? (rise > 0.0f ? ph / rise : 0.0f)
                : ph < kTriangleOpenQuotient
                    ? 1.0f - (ph - rise) / std::max(kTriangleOpenQuotient - rise, 1e-4f)
                    : 0.0f;
      } else if (ph < kOpenQuotient) {
        const float x = ph / kOpenQuotient;
        shape = (x * x - x * x * x) * 6.75f;  // the flow pulse, peak 1 (max of x^2-x^3 is 4/27)
      } else {
        shape = 0.0f;
      }
      const float flow = peak * (shape + wide * (steady - shape));
      sum += flow;
      line_->substep(flow);
    }
    out.flow = sum / kSub;
  }
}

std::unique_ptr<Larynx> makeLarynx(Carrier c) {
  switch (c) {
    case Carrier::Physical: return std::make_unique<FoldLarynx>(std::make_unique<CoreOf<VocalFolds>>(), "two-mass");
    case Carrier::Grid: return std::make_unique<FoldLarynx>(std::make_unique<CoreOf<GridFolds>>(), "4x8 grid", kGridMicroScale);
    case Carrier::Block: return std::make_unique<FoldLarynx>(std::make_unique<CoreOf<BlockFolds>>(), "2x2x6 block", kBlockMicroScale);
    case Carrier::String: return std::make_unique<FoldLarynx>(std::make_unique<CoreOf<StringFolds>>(), "2x16 string", kBlockMicroScale);
    case Carrier::Shaped: return std::make_unique<PulseLarynx>();
    default: return std::make_unique<WaveLarynx>(c);
  }
}

}  // namespace puhuja
