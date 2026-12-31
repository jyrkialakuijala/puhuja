// The larynx: the voice source as a module, in the spirit of VocalTractLab's
// glottis models. The synthesizer (puhuja.cc) owns the lungs, the mouth
// pressure, the tract and the noise sources; the larynx gets the speaker's
// commands (pitch aimed at, subglottal pressure, abduction, the posterior
// chink, voice-quality settings) and the tract's acoustic pressure above the
// glottis, and gives back the glottal flow, the radiated voice source and
// what the rest of the model needs to know about the folds: how open they
// are, how strongly they vibrate, when they close.
//
// Models:
//   FoldLarynx      a fold model (FoldCore: the Ishizaka-Flanagan two-mass
//                   folds of folds.h, or the 4 x 8 grid of grid.h) with the
//                   speaker's pitch control and the voice's micro-variation
//   PulseLarynx     a drawn (piecewise-linear) flow pulse riding on the
//                   two-mass folds: the folds decide when and how loud, the
//                   drawing decides the spectrum
//   WaveLarynx      the simple waveforms (triangle, square, glottal pulse)
//                   driven by the aerodynamic vibration estimate
// New models (an anatomy-based vocal cord with tens of degrees of freedom,
// contact and friction between the cords) plug in the same way: derive from
// Larynx, fill LarynxOutput from LarynxControl, add a Carrier value and a
// line to makeLarynx.
#pragma once

#include <limits>
#include <cstdint>
#include <memory>
#include <vector>

#include "filters.h"
#include "block.h"
#include "string.h"
#include "folds.h"
#include "grid.h"

namespace puhuja {

// Glottal openings (cm^2) that the whole model agrees on.
constexpr float kAgVoice = 0.05f;    // glottis adducted, vibrating
constexpr float kAgBreathy = 0.125f;  // half open: breathy voice (voiced h)
constexpr float kAgOpen = 0.3f;      // abducted: voiceless sounds
// Subglottal pressure of normal speech.
constexpr float kLungPressure = 7840.0f;    // dyn/cm^2 (8 cmH2O)
// Shared frequency constants of the source shaping and the lip radiation.
constexpr float kTrebleShelfHz = 5000;  // (2500: the female voice was shrill at 2-4.5 kHz without air above)
constexpr float kLipRadiationHz = 1500;

// Voice source: Physical is the two-mass vocal fold model coupled to the
// tract (folds.h); Shaped a drawn pulse on those folds; the others are fixed
// waveforms shaped by the airflow model's vibration amplitude.
enum class Carrier { Physical, Triangle, Square, Glottal, Shaped, Grid, Block, String };

// A piecewise-linear glottal flow pulse for Carrier::Shaped: n segments, each
// a share of the period at the voice's base pitch, each ending at the given
// flow height (the last at 0, the closed phase). The excitation is the flow's
// slope. With pitch the shares scale as (f0 / base f0)^pitchExp: 0 keeps the
// shape, 1 keeps the segment's length in milliseconds (the fast opening of
// real folds is such a fixed-time event); the last, closed segment takes what
// is left (at least kMinClosed), so the open quotient grows with pitch, as it
// does in voices (H1-H2 rises 6-14 dB per octave of pitch in the references).
struct PulseShape {
  static constexpr int kMaxN = 10;
  static constexpr float kMinClosed = 0.05f;
  int n;
  float share[kMaxN];
  float height[kMaxN];
  float pitchExp[kMaxN];
  float trebleDb;  // a treble shelf on the pulse (it has little above 4 kHz of its own)
};

// The speaker's commands and the surroundings of the larynx, per sample.
struct LarynxControl {
  double t = 0;        // time (samples), for sub-sample closure timing
  float f0 = 100;      // the pitch aimed at (Hz): melody, micro-intonation and the slow
                       // tension that abduction adds; the model's pitch control follows it
  float f0Track = 0;   // note-center pitch for the pitch-correction ear (> 0: decouples vibrato from pitchCorr_)
  float f0Wave = 100;  // the pitch of a drawn waveform (Hz): f0 with the fast aerodynamic effects
  float phase = 0;     // the commanded pitch phase (0..1) and its step, for the drawn waveforms
  float phaseStep = 0;
  float duty = 0.5f;   // the drawn waveforms' open share of the period
  float ps = 0;        // subglottal pressure minus the mouth pressure (dyn/cm^2), the
                       // lungs' and the phrase's share included; 0 in a pause
  float ag = 0;        // glottal abduction (cm^2): 0 pressed shut, kAgVoice voicing, kAgOpen open
  float irregular = 1;  // 1 + the creak irregularity of the micro-variation
  float gap = 0;       // posterior chink kept open while voicing (cm^2)
  float microGain = 3, cycleJitter = 1, cycleShimmer = 1;  // the voice's variation scales
  float formant[3] = {500, 1500, 2500};  // the tract's F1-F3 (Hz) and bandwidths: its load on the folds
  float bw[3] = {80, 100, 120};
  float vibDrive = 0;  // the aerodynamic vibration estimate (0..1) for the drawn waveforms
  bool female = false;  // (round Z VQ: per-voice source shelves)
  float womanBlend = -1.0f;  // continuous male..female blend [0, 1] (< 0: use female ? 1 : 0)
  float shelfScale = 1;  // round AA VQ2: the source shelves' dB x this (LARYNX_SRC_SHELF_OPEN: vowels only)
  float slack = 0;  // the folds let go: tension x (1 - slack), under the pitch the plan asks for (creak)
  float creakJ = 0, creakS = 0;  // round AC CREAK agent31: extra per-cycle tension / pressure deviation (creak; 0: none)
  float diplo = 0;  // round AC CREAK agent31: alternate cycles' pressure +-diplo (and tension +-CREAK_DIPLO_Q x diplo): creak's period doubling
  // (pajupilli, singing: CHANGES.md 2026-11-25) the pitch controller's share per cycle and the flow fluctuation it
  // learns from, for this voice; < 0: the speaker's (PITCH_CONTROL, kPitchLearnVib). Synth::setPitchControl.
  float pitchControl = -1, pitchLearnVib = -1;
  // (pajupilli, singing: CHANGES.md 2026-12-07, the colour by the level) a shelf on the folds' flow as the line tract
  // receives it: tiltDb above tiltHz, unity below (0: none). A loud note's sharper closure, a soft one's rounder.
  float tiltDb = 0, tiltHz = 1200;
  // (from pajupilli's copy, singing, 2026-12-14) the folds' layers' coupling (STRING_SHEAR) x this for this voice:
  // the singers' own, stiffer than speech's. 1: as built. Synth::setFoldShear.
  float shearX = 1;
  float viscousX = 1;  // (from pajupilli's copy, singing, 2026-12-19) x the slit's viscous drag, Folds::Input::viscous
  float pitchFlowMin = -1;  // the mean flow from which the pitch controller times cycles (< 0: 5; singing softly: Synth::setPitchFlowMin)
  // (pajupilli, singing: CHANGES.md 2026-11-25) what the singer knows of the tension this pitch takes: x the
  // tension, beside the controller's correction (which then only trims). 1: nothing known. Synth::setTensionMap.
  float tensionPrior = 1;
  // (pajupilli, singing: CHANGES.md 2026-11-26) the folds' mass x this, for a higher voice; the larynx follows a
  // change smoothly (98 % of it in 3 ms). 1: as built. Synth::setFoldMass.
  float foldMass = 1;
  // (pajupilli, singing: CHANGES.md 2026-11-26) the folds brought together: their rest gap and the chink while
  // voicing x this (< 1: firmer closure, a flow that shuts sharply, stronger overtones). 1: as built.
  float restX = 1;
  // (pajupilli, singing: CHANGES.md 2026-11-26, the tract shield) the folds shielded from the tract's sound
  // pressure: this share of it, low-passed at shieldHz, is taken off the pressure on the folds' layers, so they
  // feel the drop across them more than the tract's resonance. < 0: as built. Synth::setTractShield.
  float shield = -1, shieldHz = 0;
  // (pajupilli, singing: CHANGES.md 2026-11-29, the collision's thickening) a singer's own share, resonance and
  // damping of it. bulge < 0: the knobs' (STRING_BULGE, off). Synth::setFoldBulge.
  float bulge = -1, bulgeHz = 600, bulgeZeta = 0.2f;
  // (pajupilli, singing: CHANGES.md 2026-11-29, the plain closure) the closure without four of its helpers.
  // Synth::setPlainClosure.
  bool plainClosure = false;
  // (pajupilli, singing: CHANGES.md 2026-12-08, the folds' drive) the share of the air's pressure on the folds'
  // surfaces that drives them. < 0: the knob's (STRING_KAPPA). Synth::setFoldDrive.
  float drive = -1;
  // (pajupilli, singing: CHANGES.md 2026-12-08, the registers) thin: the mechanism, 0 the thick fold (chest, M1: as
  // built), 1 the thin fold (falsetto and head, M2: less of the fold swings, a stiffer and briefer contact, the
  // lips a little off the midline; LARYNX_M2_*). squeeze: the vocalis muscle's work, the fold thick and its medial surface
  // bulged: 0 as built, > 0 the layers coupled more loosely and the contact softer and deeper (a longer closed
  // phase, a more skewed flow: LARYNX_SQ_*), < 0 the other way and the lips a little apart. Synth::Expr::thin,
  // Expr::squeeze.
  float thin = 0, squeeze = 0;
};

// What the larynx gives back for this sample.
struct LarynxOutput {
  float flow = 0;     // glottal volume velocity (cm^3/s), what the lungs lose
  float source = 0;   // the radiated voice source, before the voicing level and the tract
  float puff = 0;     // breath-noise modulation by the glottal cycle (0..~1.5)
  float airPuff = 0;  // the same for the high breath noise
  bool closed = false;  // the folds closed within this sample ...
  float closeAt = 0;    // ... at this fraction of it
};

class VocalTractLine;

class Larynx {
 public:
  virtual ~Larynx() = default;
  // Sample rate, the voice's base pitch and the shared noise generator (the
  // models draw their micro-variation from it in a fixed order).
  virtual void init(float fs, float baseF0, Rng* rng) = 0;
  virtual void setBaseF0(float f0) { (void)f0; }
  virtual void setPulse(const PulseShape& p) { (void)p; }
  // The voice, for the knobs with a value per voice (VoiceKnob) that act before the first LarynxControl arrives.
  virtual void setFemale(bool female) { (void)female; }
  virtual void step(const LarynxControl& c, LarynxOutput& out) = 0;
  // The fold model runs: the aerodynamics, the breath noise and the stops
  // follow the folds instead of the per-phoneme voicing levels.
  virtual bool physical() const { return false; }
  // State the tract and the noise sources read (the last step's).
  virtual float flow() const { return 0; }      // the folds' own flow (cm^3/s)
  virtual float flowMean() const { return 0; }  // ~10 ms mean of the flow heard
  virtual float vib() const { return 0; }       // the flow's fluctuation (cm^3/s)
  virtual float pitchCorrection() const { return 1; }  // (singing) the pitch controller's tension correction now
  virtual float area() const { return 0; }      // glottal area (cm^2), 0 when closed
  virtual float loudness() const { return 0; }  // the folds' radiated sound, ~10 ms envelope
  virtual float cyclePeak() const { return 0; } // its peak in the last cycle
  virtual float pulsePhase() const { return 0; }  // a drawn pulse's phase (trace)
  virtual const char* name() const = 0;
  // A transmission-line tract (line.h): the folds then feed it every substep
  // and take its pressure as the load above them.
  virtual void attachLine(VocalTractLine* line) { (void)line; }
  // The control parameters the model uses, with their ranges (for tools).
  struct Param {
    const char* name;
    const char* unit;
    float min, max, neutral;
  };
  virtual std::vector<Param> controls() const;
};

// A fold model the driver below can run: the two-mass folds (folds.h), the
// 4 x 8 grid (grid.h), the 2 x 2 x 6 block (block.h), or the next one. Each step advances by dt seconds and
// returns the glottal flow heard (cm^3/s).
class FoldCore {
 public:
  virtual ~FoldCore() = default;
  virtual void reset() = 0;
  virtual float step(float dt, const VocalFolds::Input& in) = 0;
  virtual float flow() const = 0;
  virtual float area() const = 0;
  virtual float airArea() const { return area(); }  // with the posterior chink, where the folds carry it (StringFolds)
  virtual bool closedNow() const = 0;
  virtual float closeFraction() const = 0;
  // The model places the posterior chink itself (gets it in Input::gap
  // instead of added to the rest area).
  virtual bool ownChink() const { return false; }
};

template <class F>
class CoreOf : public FoldCore {
 public:
  void reset() override { f_.reset(); }
  float step(float dt, const VocalFolds::Input& in) override { return f_.step(dt, in); }
  float flow() const override { return f_.flow(); }
  float area() const override { return f_.area(); }
  float airArea() const override { return airAreaOf(f_, 0); }
  template <class G> static auto airAreaOf(const G& f, int) -> decltype(f.airArea()) { return f.airArea(); }
  template <class G> static float airAreaOf(const G& f, long) { return f.area(); }
  bool closedNow() const override { return f_.closedNow(); }
  float closeFraction() const override { return f_.closeFraction(); }
  bool ownChink() const override { return F::kOwnChink; }

 private:
  F f_;
};

// A fold model with the speaker's pitch control and the voice's
// micro-variation: the driver of any FoldCore.
class FoldLarynx : public Larynx {
 public:
  // microScale: the voice's micro-variation (tension, rest, pressure) scaled
  // for this core (the grid has structural irregularity of its own).
  FoldLarynx(std::unique_ptr<FoldCore> core, const char* name, float microScale = 1)
      : core_(std::move(core)), name_(name), microScale_(microScale) {}
  void init(float fs, float baseF0, Rng* rng) override;
  void setFemale(bool female) override;  // settles the folds again for that voice (STRING_BULGE_HZ is per voice)
  void step(const LarynxControl& c, LarynxOutput& out) override;
  bool physical() const override { return true; }
  float flow() const override { return core_->flow(); }
  float flowMean() const override { return flowMean_; }
  float vib() const override { return physVib_; }
  float pitchCorrection() const override { return pitchCorr_; }
  float area() const override { return core_->area(); }
  float loudness() const override { return foldAc_; }
  float cyclePeak() const override { return foldCycleAmp_; }
  const char* name() const override { return name_; }
  std::vector<Param> controls() const override;
  // For the drawn pulse riding on these folds.
  void attachLine(VocalTractLine* line) override { line_ = line; }
  float fast() const { return foldFast_; }
  int sinceClose() const { return sinceClose_; }
  float prevFlow() const { return prevFlow_; }

 private:
  float fs_ = 48000;
  Rng* rng_ = nullptr;
  float noise() { return nextNoise(*rng_); }
  std::unique_ptr<FoldCore> core_;
  const char* name_;
  float microScale_ = 1;
  Biquad foldAa_[3];  // anti-alias low-pass of the oversampled glottal flow
  float microLp_[3] = {0, 0, 0}, microLp2_[3] = {0, 0, 0}, kMicroSmooth_ = 0.004f;
  float breathyComp_ = 0, kBreathyCompFollow_ = 0;  // fold tension for a held-open glottis
  float cycleJ_ = 0, cycleS_ = 0;  // this cycle's random tension and pressure deviation
  float diploSign_ = 1;  // round AC CREAK: the alternating cycle sign (LarynxControl::diplo)
  float pitchCorr_ = 1, pitchCorrTarget_ = 1;  // pitch controller: tension correction
  float foldMass_ = 1, foldMassV_ = 0;  // (LarynxControl::foldMass, followed)
  double lastCloseTime_ = 0;  // last fold closure (samples, sub-sample)
  float prevU_ = 0;  // the last sample's flow (the cycle mark's crossing, interpolated)
  bool belowHalf_ = false;  // the flow has been under half its mean since the last cycle mark
  float kPitchRelax_ = 0, kVibTrack_ = 0;
  BandPass tractMode_[3];  // formant modes of the tract input impedance
  float p1_ = 0;           // acoustic pressure above the folds (feedback)
  float srcLpG_ = 0, p1LpG_ = 0, psLpG_ = 0, kSrcGainLp_ = 0;  // LARYNX_SRC_GAIN_DB: the low-passed parts of the flow and of the pressures on the folds
  float srcLpT_ = 0;  // (LarynxControl::tiltDb: the flow's low-passed part)
  float srcLp_ = 0, srcLp2_ = 0;  // LARYNX_SRC_SHELF*_*: the flow's low-passed parts
  float shK1_ = 0, shK2_ = 0, shA1_ = 1, shA2_ = 1, p1Sh1_ = 0, p1Sh2_ = 0, psSh1_ = 0, psSh2_ = 0;  // LARYNX_SRC_SHELF_BACK: the shelves' step gains and the undoing's low-passes
  float dipZ1_ = 0, dipZ2_ = 0;  // LARYNX_SRC_DIP_*: the peaking filter's state (round AA VQ2)
  // The source filters' gains and coefficients, recomputed only when their argument changes (the same expressions,
  // so bit-identical; per oversampled step they cost two pow and four exp).
  struct Memo { float in = std::numeric_limits<float>::quiet_NaN(), out = 0; };
  Memo mG1_, mG2_, mA1_, mA2_, mDipA_, mTG_, mTA_;
  float dipW0In_ = std::numeric_limits<float>::quiet_NaN(), dipCs_ = 0, dipSn_ = 0;
  VocalTractLine* line_ = nullptr;  // the line tract, if attached (p1 comes from it)
  float prevFlow_ = 0;     // glottal flow one sample ago
  bool female_ = false;    // the voice the folds were settled for (setFemale)
  void settle();
  int stalledSamples_ = 0;
  float onsetWedge_ = 0;  // fraction of the lower edge opening used to restart voicing
  float flowMean_ = 0, physVib_ = 0;  // flow mean and fluctuation (~10 ms)
  float foldAc_ = 0;       // the folds' radiated-sound envelope
  Biquad foldAcHp2_;       // the folds' sound above 250 Hz, for its envelope
  float foldFast_ = 0;     // the same, quarter-period envelope
  float foldCycleMax_ = 0, foldCycleAmp_ = 0;  // the folds' peak this cycle / last cycle
  int sinceClose_ = 0;     // samples since the folds last closed
};

// A drawn flow pulse riding on the two-mass folds.
class PulseLarynx : public Larynx {
 public:
  void init(float fs, float baseF0, Rng* rng) override;
  void setBaseF0(float f0) override { baseF0_ = f0; }
  void setPulse(const PulseShape& p) override;
  void step(const LarynxControl& c, LarynxOutput& out) override;
  bool physical() const override { return true; }
  float flow() const override { return folds_.flow(); }
  float flowMean() const override { return folds_.flowMean(); }
  float vib() const override { return folds_.vib(); }
  float area() const override { return folds_.area(); }
  float loudness() const override { return folds_.loudness(); }
  float cyclePeak() const override { return folds_.cyclePeak(); }
  float pulsePhase() const override { return sPhase_; }
  const char* name() const override { return "drawn pulse on two-mass folds"; }
  std::vector<Param> controls() const override;
  // The folds inside run the line tract, as they do for Carrier::Physical:
  // without this the line was never stepped and shaped was silent there.
  void attachLine(VocalTractLine* line) override { folds_.attachLine(line); }

 private:
  void pulseAtPitch(float f0);  // the segment ends and slopes for this cycle
  FoldLarynx folds_{std::make_unique<CoreOf<VocalFolds>>(), "two-mass"};
  float fs_ = 48000, baseF0_ = 100, lipGain_ = 1, kTriLeak_ = 0;
  const PulseShape* pulse_ = nullptr;
  Biquad shapedTreble_;  // the pulse's own treble shelf
  float tri_ = 0, prevTri_ = 0;  // the integrated flow and its previous value
  float sPhase_ = 0, sDt_ = 0;   // the pulse's phase (1 = closed, waiting) and step
  float pulseAt_[PulseShape::kMaxN + 1] = {0}, pulseSlope_[PulseShape::kMaxN] = {0}, pulseMean_ = 0;
};

// The simple waveforms, driven by the aerodynamic vibration estimate.
class WaveLarynx : public Larynx {
 public:
  explicit WaveLarynx(Carrier kind) : kind_(kind) {}
  void init(float fs, float baseF0, Rng* rng) override;
  void step(const LarynxControl& c, LarynxOutput& out) override;
  const char* name() const override;
  std::vector<Param> controls() const override;
  // With a line tract attached, step() also drives the tract at its substep
  // rate with the waveform as a glottal flow (cm^3/s): the line's output is
  // the only sound in that mode, and without the drive these carriers were
  // silent there.
  void attachLine(VocalTractLine* line) override { line_ = line; }

 private:
  Carrier kind_;
  VocalTractLine* line_ = nullptr;
  float fs_ = 48000;
  float tri_ = 0, kTriLeak_ = 0;  // triangle: integrated slope (glottal flow)
};

std::unique_ptr<Larynx> makeLarynx(Carrier c);

}  // namespace puhuja
