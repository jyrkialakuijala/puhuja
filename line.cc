#include "line.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif

#include "filters.h"
#include "params.h"
#include "tract.h"

namespace puhuja {

namespace {
constexpr float kPiL = 3.14159265f;
constexpr float kM2PiL = -2.0f * kPiL;
// Wall per unit area (Ishizaka, Flanagan & Matsudaira 1975): mass (g/cm^2),
// resistance (dyn s/cm^3), stiffness (dyn/cm^3).
const float kLungR = param("LINE_LUNG_R", 7.5780698f) /* cost 852 composite 23.90/26.04 92b-cheap9 */, kLungRInv = 1.0f / kLungR;  // the respiratory system's DC resistance (dyn s/cm^5)
const float kWallMass = param("LINE_WALL_M", 0.98594326f) /* cost 852 composite 23.90/26.04 92b-cheap9 */, kWallMassInv = 1.0f / kWallMass;
const float kNoiseSt = param("LINE_NOISE_ST", 0.070784144f);         // Strouhal number of the noise corners (0: the fixed LINE_NOISE_HP; 0.1 on 2026-11-04: the s spectrum near the reference readings', word test neutral)
const float kNoiseLpRatio = param("LINE_NOISE_LPR", 9.6152113f);  // (2.5 -> 10 on 2026-11-04: in a 1.3-octave band the noise's peak hopped 0.30 octave per 10 ms frame, the readers' 0.06-0.08: the "zipping, zonking, pinging" Jyrki heard; at 10: 0.11; word test neutral)
const float kNoiseStSmoothGMs = param("LINE_NOISE_ST_SMOOTH_G_MS", 15.001933f);  // 2026-11-05: the glottal jet's corner smoothed over this alone (ms; < 0: LINE_NOISE_ST_SMOOTH_MS). Its corner zips 200 <-> 12000 Hz once per pitch period in every voiced sound.
const float kNoiseStSmoothFMs = param("LINE_NOISE_ST_SMOOTH_F_MS", -1.0f);  // ... the constriction's jet's
const float kNoiseFcMax = param("LINE_NOISE_FC_MAX", 8000.0f);  // the corners' ceiling (Hz; a closing constriction sat at the clamp: 8-12 ms pings at 12 kHz in d, t, m)
const float kNoiseUMax = param("LINE_NOISE_U_MAX", 1.0557262f);  // > 0: the jet speed behind the corners and the constriction's Reynolds number capped at this x the Bernoulli speed sqrt(2 Ps / rho) (the line's flow lags a closing area: 1.3-1.4 x the limit into a p)
const float kNoiseAreaExp = param("LINE_NOISE_AREA_EXP", 1.40219287f);  // 2026-11-05: the constriction noise drive x (LINE_NOISE_AREA_REF / area)^this. The Re^2 law (U^2 d^2 ~ u^2 / a) grows as a groove opens on the glottis-limited flow (u ~ a): the s of "save" rose 12 dB over its last 13 ms as its groove opened and its corner fell 8.8 -> 2.1 kHz, then the fade cut it (the reference readings: a 20 dB fade over the last 30 ms). Stevens: the source goes as U^3 / A^2.5. 0: as before.
const float kNoiseAreaRef = param("LINE_NOISE_AREA_REF", 0.05f);  // cm^2 (an s groove): no change there
const float kNoiseAreaTarget = param("LINE_NOISE_AREA_TARGET", 0.0010198654f);  // > 0: the reference is instead the constriction's own area (the smaller end of its glide, at least this many cm^2), and the factor never exceeds 1: every steady fricative keeps its level, only the glides out of and into a groove or a closure are damped (the absolute law cut z v ð by 15 dB and lifted f ʃ by 8: -45 in the word test)
const float kNoiseStSnap = param("LINE_NOISE_ST_SNAP", 0.0f);  // 2026-11-05: > 0: a smoothed corner follows its target at once while its jet is silent, so a hiss starts at its own corner and the smoothing shapes only the sweeps inside it (smoothed from the vowel floor, an s began 20 ms of dull f: -70 in the word test in round 6; the t release into ə swept 11 -> 4 kHz over 30 ms in the female voice)
const float kExpandOnMs = param("LINE_EXPAND_ON_MS", 3.0015464f);  // the voiced closure sink's share eases in over this (ms; 0: a step)
const float kNoiseStSmoothMs = param("LINE_NOISE_ST_SMOOTH_MS", 0.0f);  // ... the corners smoothed over this long (ms; 0: none)   // ... the low-pass corner at this times the high-pass one
const float kGlottisLength = param("LINE_GLOTTIS_L", 1.2359176f);  // the glottis's length (cm): its width = area / this
// The glottal jet's own low-pass ratio and floor (2026-11-04): at a p puff's
// 0.6 cm^2 glottis fc ~0.6 kHz put the low-pass at 1.6 kHz, so the aspiration
// had no 2-5 kHz hiss (its 1.5-3 kHz band 12-14 dB under 0.5-1.5 kHz; the
// readers' is level or brighter). <= 0: LINE_NOISE_LPR; the floor in Hz.
const float kGlottalLpRatio = param("LINE_GLOTTAL_LPR", -1.0f);
const float kGlottalLpMin = param("LINE_GLOTTAL_LPMIN", 0.0f);
const float kSlitWidth = param("LINE_SLIT_W", 1.0560448f);         // a fricative slit's width (cm): its height = area / this
const float kWallRadiate = param("LINE_WALL_RADIATE", 3.0f);  // the walls' volume velocity radiated with the lips' (0: not; 2026-11-04: 10 with LINE_VOICED_SOFT 2, d words right 24 -> 28 of 108, the vowels 2-4 dB less bright above 1 kHz)
const float kWallDamp = param("LINE_WALL_B", 1.019e+04f) /* cost 0.0308115287161875 wobble */;
const float kWallStiff = param("LINE_WALL_K", 3.0e5f);
const float kClosureMin = param("LINE_CLOSURE_MIN", 0.002085935f);  // the smallest constriction area the hump reaches (cm^2)
// Viscous loss along the wall: R = S/A^2 sqrt(omega rho mu / 2) per cm,
// taken at this frequency (mu = 1.86e-4 poise).
const float kViscousHz = param("LINE_VISC_HZ", 1000.0f);
constexpr float kMu = 1.86e-4f;
// Applied-physics / CFD / FEM upgrades (on by default; set PHYS_UPGRADE=0 for legacy physics,
// or toggle individual flags).
const bool kPhysUpgrade = paramFlag("PHYS_UPGRADE", true);
const bool kOriQuad = paramFlag("LINE_ORI_QUAD", kPhysUpgrade);            // exact implicit quadratic Borda-Carnot solve
const bool kOriAsym = paramFlag("LINE_ORI_ASYM", kPhysUpgrade);            // asymmetric expansion (1.0) vs contraction loss
const float kOriContractK = paramPhys("LINE_ORI_CONTRACT_K", 0.25f, 0.0f, 1.0f);  // minor-loss coeff for contractions
const bool kAle = paramFlag("LINE_ALE", false);  // ALE moving-boundary kinematic pumping -dx dA/dt; off 2026-12-18 (owner): computed only in
// the 16-substep glide after each setAreas, a pulse train at the area-update rate, heard as a buzz in the pauses
const float kAlePump = paramPhys("LINE_ALE_PUMP", 0.25f, 0.0f, 1.5f);      // ALE kinematic pumping gain (bandlimited at 80 Hz)
const bool kNoiseDipole = paramFlag("LINE_NOISE_DIPOLE", kPhysUpgrade);    // zero-monopole dipole noise + Curle U^3/d scaling
const bool kTustinRad = paramFlag("LINE_TUSTIN_RAD", kPhysUpgrade);        // passive centered midpoint Tustin lip radiation
const bool kSqrtLoss = paramFlag("LINE_SQRT_LOSS", kPhysUpgrade);          // 2-pole passive sqrt(s) viscothermal wall loss
const bool kThermalLoss = paramFlag("LINE_THERMAL_LOSS", kPhysUpgrade);    // Kirchhoff thermal boundary-layer shunt + Poiseuille DC floor
const bool kExitLoss = paramFlag("LINE_EXIT_LOSS", kPhysUpgrade);          // implicit Borda-Carnot exit jet head loss at lips/nostrils
const bool kSubRes = paramFlag("LINE_SUB_RES", kPhysUpgrade);              // 18 cm flaring trachea+bronchi subglottal resonances
const bool kWallSpatial = paramFlag("LINE_WALL_SPATIAL", kPhysUpgrade);    // spatially varying hard-palate vs soft wall compliance & radiation
const float kWallRadNorm = paramPhys("LINE_WALL_RAD_NORM", 1.32f, 0.5f, 2.5f);  // external wall-radiation voice-bar normalization
const bool kTeeth = paramFlag("LINE_TEETH", kPhysUpgrade);                 // jaw-dependent dental arch pinch + Karal diffraction inertance
const float kTeethHw = paramPhys("LINE_TEETH_HW", 0.42f, 0.25f, 0.70f);    // dental arch cos^2 half-width (cm, scaled by tractScale_)
const float kTeethKaral = paramPhys("LINE_TEETH_KARAL", 1.0f, 0.0f, 2.0f); // Karal dental diffraction inertance gain
const bool kVestibule = paramFlag("LINE_VESTIBULE", kPhysUpgrade);         // labial/buccal vestibule Helmholtz side branch in oral_.sinus_[1]
const float kVestibuleQ = paramPhys("LINE_VESTIBULE_Q", 2.2f, 1.0f, 8.0f); // labial vestibule resonance Q
const bool kVentricle = paramFlag("LINE_VENTRICLE", kPhysUpgrade);         // laryngeal ventricle of Morgagni + false (ventricular) vocal folds
const bool kSphenoid = paramFlag("LINE_SPHENOID", kPhysUpgrade);           // bilateral asymmetric sphenoid + frontal paranasal sinuses
const bool kNasalValve = paramFlag("LINE_NASAL_VALVE", kPhysUpgrade);      // smooth nasal area profile with internal nasal valve (limen nasi)
const bool kNasalWallRigid = paramFlag("LINE_NASAL_WALL_RIGID", kPhysUpgrade);  // rigid bony nasal wall compliance (0.35x soft tissue)
const bool kLateralPocket = paramFlag("LINE_LATERAL_POCKET", kPhysUpgrade);     // supralingual dead-end pocket for /l, ʎ, ɬ/ (oral_.sinus_[2])
const bool kSublingual = paramFlag("LINE_SUBLINGUAL", kPhysUpgrade);            // sublingual side-branch cavity for /ɹ, ɝ/ (oral_.sinus_[3])
const bool kTeethObstacle = paramFlag("LINE_TEETH_OBSTACLE", kPhysUpgrade);     // Shadle incisor edge jet-impingement obstacle dipole
const bool kNasalNoise = paramFlag("LINE_NASAL_NOISE", kPhysUpgrade);           // Re-gated velopharyngeal & internal nasal valve turbulence

inline float sstep(float e0, float e1, float x) {
  const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

// C^1 Karal (1953) / Ingard acoustic diffraction correction H(alpha) for an abrupt circular area step.
inline float karalH(float alpha) {
  const float a = std::clamp(alpha, 0.0f, 1.0f);
  const float d = 1.0f - a;
  return d * d * (1.0f + 0.59f * a);
}

// Exact analytical cell average of cos^2((pi/2)(x - xT)/wT) over [xLo, xHi] (in double precision
// to eliminate sub-grid sampling beat when the dental arch glides across cell boundaries).
inline float cellAvgCos2(double xLo, double xHi, double xT, double wT) {
  const double a = std::max(xLo, xT - wT);
  const double b = std::min(xHi, xT + wT);
  if (b <= a) return 0.0f;
  constexpr double kPiD = 3.14159265358979323846;
  const double invW = 1.0 / wT;
  const double ua = (a - xT) * invW;
  const double ub = (b - xT) * invW;
  const double val = 0.5 * ((b - a) + (wT / kPiD) * (std::sin(kPiD * ub) - std::sin(kPiD * ua))) / (xHi - xLo);
  return std::clamp(static_cast<float>(val), 0.0f, 1.0f);
}
}  // namespace

// The losses that grow with frequency: the viscous loss above its reference
// frequency, the heat conduction into the walls, the soft and uneven walls.
// Without them the line's upper resonances rang with 12-25 Hz bandwidths
// (u: F3-F5 at 12-16 Hz, i: F2 at 23 Hz; a vocal tract has 60-200 Hz there):
// tones that ring ~20 ms after every pulse and glide with the shape, the
// whistling between phonemes (2026-11-03). A resistance on the high-passed
// flow, du/dt = -2 pi B u_hp: B Hz of bandwidth well above the corner, half of
// it at the corner, little at F1. Passive (Re{s/(s+wc)} >= 0), so stable.
const VoiceKnob kHfBandwidth("LINE_HF_BW", 107.54065f) /* cost 5.3123456789012345 schwa-run2-dB */;  // Hz added well above the corner
const VoiceKnob kHfCorner("LINE_HF_FC", 3000.0f) /* cost 1814 run1-phon_err */;    // Hz

void TransmissionLine::hfLoss(int nb) {
  // 2-pole passive Foster rational sqrt(s) viscothermal boundary-layer loss (LINE_SQRT_LOSS).
  // Exact implicit backward-Euler convex update: unconditionally passive and stable for any gSqrt_.
  if (kSqrtLoss) {
    constexpr float kW1 = 0.78f, kW2 = 1.85f, kWSum = kW1 + kW2;
    // Whole blocks without a branch (a store under an if kept this loop scalar, 17 % of a render): where there is no loss
    // (interface 0 and from n on gSqrt is 0) the old values are written back.
    const float a1 = sqrtA1_, a2 = sqrtA2_;
    for (int k = 0; k < nb; ++k) {
      const float g = gSqrt_[k], u = u_[k], s1 = uSqrt1_[k], s2 = uSqrt2_[k];
      const float uNew = (u + g * (kW1 * s1 + kW2 * s2)) / (1.0f + g * kWSum);
      const bool loss = g > 0.0f;
      u_[k] = loss ? uNew : u;
      uSqrt1_[k] = loss ? s1 + a1 * (uNew - s1) : s1;
      uSqrt2_[k] = loss ? s2 + a2 * (uNew - s2) : s2;
    }
  }
  // (setHfF2: a loss whose bandwidth grows as f^2, the flow diffusing along the line: u_k += D (u_{k-1} - 2 u_k + u_{k+1});
  // a mode of wavenumber 2 pi f / c decays at D (2 pi f dx / c)^2 per substep; no effect on a steady flow)
  if (hfF2Bw_ > 0) {
    const float w = 2.0f * kPiL * 8000.0f * dx_ / kC, d = std::min(0.4f, 2.0f * kPiL * hfF2Bw_ * dt_ / (w * w));
    // Stop strictly before n_ so diffusion never corrupts u_[n_] (lips/glottis) or leaks into padded ghost cells. (All
    // three flows are those before the step: from a copy, whole vectors at a time.)
    alignas(64) float old[kMaxSections + kBlock];
    for (int k = 0; k <= n_; ++k) old[k] = u_[k];
    for (int k = 1; k < n_; ++k) u_[k] = old[k] + d * (old[k - 1] - 2.0f * old[k] + old[k + 1]);
  }
  if (hfK_ <= 0) return;
  for (int k = 1; k <= nb; ++k) {
    const float hp = u_[k] - uLp_[k];
    u_[k] -= hfK_ * hp;
    uLp_[k] += hfA_ * (u_[k] - uLp_[k]);
  }
}

void TransmissionLine::thermalLoss() {
  // Kirchhoff thermal boundary-layer shunt admittance G_t ~ (gamma - 1)/sqrt(Pr) * sqrt(omega) on p_.
  // Exact implicit backward-Euler convex update matching the 2-pole viscous sqrt(s) branch: unconditionally passive.
  if (!kThermalLoss) return;
  constexpr float kW1 = 0.78f, kW2 = 1.85f, kWSum = kW1 + kW2;
  const int nb = blocks_ * kBlock;  // (whole blocks without a branch, as in hfLoss: gTh is 0 from n on)
  const float a1 = sqrtA1_, a2 = sqrtA2_;
  for (int k = 0; k < nb; ++k) {
    const float gt = gTh_[k], p = p_[k], s1 = pTh1_[k], s2 = pTh2_[k];
    const float pNew = (p + gt * (kW1 * s1 + kW2 * s2)) / (1.0f + gt * kWSum);
    const bool loss = gt > 0.0f;
    p_[k] = loss ? pNew : p;
    pTh1_[k] = loss ? s1 + a1 * (pNew - s1) : s1;
    pTh2_[k] = loss ? s2 + a2 * (pNew - s2) : s2;
  }
}

void TransmissionLine::setHfLoss(float bandwidthHz, float cornerHz) {
  hfK_ = 2.0f * kPiL * bandwidthHz * dt_;
  hfA_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * static_cast<double>(cornerHz) * dt_));
}

void TransmissionLine::init(float length, float fs, int sections) {
  fs_ = fs;
  dt_ = 1.0f / (kSubsteps * fs);
  invDt_ = 1.0f / dt_;
  lungShare_ = dt_ / 0.003f;
  wallDirty_ = true;
  n_ = std::min(kMaxSections, std::max(2, static_cast<int>(std::floor(length * kCourant / (kC * dt_)))));
  // A fixed count (Jyrki: 64, four AVX-512 blocks) as long as it keeps the
  // Courant number under 0.98: at 48 kHz x 4 and 17.5 cm, 64 sections of
  // 2.7 mm give 0.67; the formants moved under 1 % against 86 sections.
  if (sections > 0) n_ = std::max(2, std::min({sections, kMaxSections, static_cast<int>(length * 0.98f / (kC * dt_))}));
  dx_ = dxGeo_ = length / n_;
  dxLeft_ = 0;
  invDx_ = 1.0f / dx_;
  blocks_ = (n_ + kBlock - 1) / kBlock;
  for (int k = 0; k < kMaxSections; ++k) {
    a_[k] = aTarget_[k] = k < n_ ? 3.0f : 0.0f;
    aStep_[k] = 1;
    lossMul_[k] = 1.0f;
    wallV_[k] = wallX_[k] = pumpU_[k] = 0;
    gTh_[k] = pTh1_[k] = pTh2_[k] = 0;
    sWallRad_[k] = wallBase_[k] = wallPal_[k] = radBase_[k] = radPal_[k] = 0;
  }
  for (int k = 0; k < kMaxSections + kBlock; ++k) {
    u_[k] = p_[k] = uLp_[k] = 0;
    oriFwd_[k] = oriRev_[k] = gSqrt_[k] = uSqrt1_[k] = uSqrt2_[k] = 0;
    lTeeth_[k] = lTeethTarget_[k] = lTeethStep_[k] = 0;
  }
  for (int i = 0; i < kMaxSinus; ++i) { sinus_[i] = Sinus{}; movePos_[i] = -1.0f; }
  nSinus_ = 0;
  teethLo_ = 1;
  teethHi_ = 0;
  hasTeeth_ = false;
  oralWallProfile_ = false;
  wallSurfScale_ = 1.0f;
  hfK_ = 2.0f * kPiL * kHfBandwidth(paramVoiceFemale()) * dt_;
  hfA_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * static_cast<double>(kHfCorner(paramVoiceFemale())) * dt_));
  sqrtA1_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * 600.0 * dt_));
  sqrtA2_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * 4000.0 * dt_));
  pumpA_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * 80.0 * dt_));
  lungDc_ = uL_ = uN_ = prevUN_ = radiated_ = subRef_ = 0;
  hasPump_ = false;
  glideLeft_ = 0;
  exactRoots();
  coefficients();
}

void TransmissionLine::setOralWallProfile(bool on) {
  oralWallProfile_ = on;
  for (int k = 0; k < kMaxSections; ++k) {
    if (on && k < n_) {
      // Exact partition of unity across five anatomical wall regions:
      // epilarynx (cartilage-stiff), pharynx, soft palate/velum, bony hard palate, cheeks/lips.
      const float u = (static_cast<float>(k) + 0.5f) / static_cast<float>(n_);
      const float s1 = sstep(0.10f, 0.16f, u);
      const float s2 = sstep(0.46f, 0.54f, u);
      const float s3 = sstep(0.60f, 0.68f, u);
      const float s4 = sstep(0.85f, 0.91f, u);
      const float wEpi = 1.0f - s1;
      const float wPhar = s1 * (1.0f - s2);
      const float wVel = s2 * (1.0f - s3);
      const float wPal = s3 * (1.0f - s4);
      const float wAnt = s4;
      wallBase_[k] = 0.70f * wEpi + 1.05f * wPhar + 1.15f * wVel + 1.00f * wPal + 1.20f * wAnt;
      wallPal_[k] = wPal;
      radBase_[k] = kWallRadNorm * (0.60f * wEpi + 0.78f * wPhar + 0.70f * wVel + 1.05f * wPal + 1.20f * wAnt);
      radPal_[k] = kWallRadNorm * (1.05f * wPal);
    } else {
      wallBase_[k] = k < n_ ? 1.0f : 0.0f;
      wallPal_[k] = 0.0f;
      radBase_[k] = k < n_ ? 1.0f : 0.0f;
      radPal_[k] = 0.0f;
    }
  }
  coefficients();
}

void TransmissionLine::setTeethInertance(int k0, float l0, float l1, bool glide) {
  if (n_ < 4) return;
  l0 = std::max(0.0f, l0);
  l1 = std::max(0.0f, l1);
  k0 = std::clamp(k0, 1, n_ - 3);
  const bool wantAny = (l0 > 0.0f) || (l1 > 0.0f);
  if (!wantAny && !hasTeeth_) return;
  const int lo = hasTeeth_ ? std::min(teethLo_, k0) : k0;
  const int hi = hasTeeth_ ? std::max(teethHi_, k0 + 1) : (k0 + 1);
  for (int k = lo; k <= hi; ++k) lTeethTarget_[k] = 0.0f;
  lTeethTarget_[k0] = l0;
  lTeethTarget_[k0 + 1] = l1;
  if (glide) {
    constexpr float kInvGlide = 1.0f / static_cast<float>(kGlide);
    for (int k = lo; k <= hi; ++k) lTeethStep_[k] = (lTeethTarget_[k] - lTeeth_[k]) * kInvGlide;
    teethLo_ = lo;
    teethHi_ = hi;
    hasTeeth_ = true;
  } else {
    int newLo = n_, newHi = 0;
    for (int k = lo; k <= hi; ++k) {
      lTeeth_[k] = lTeethTarget_[k];
      lTeethStep_[k] = 0.0f;
      if (lTeeth_[k] > 0.0f) {
        newLo = std::min(newLo, k);
        newHi = std::max(newHi, k);
      }
    }
    teethLo_ = newLo <= newHi ? newLo : 1;
    teethHi_ = newLo <= newHi ? newHi : 0;
    hasTeeth_ = newLo <= newHi;
  }
}

void TransmissionLine::glideStep() {  // one substep of the glide, then the coefficients
  --glideLeft_;
  const bool snapEnd = glideLeft_ == 0;
  const float dxOld = dx_;
  if (dxLeft_ > 0) { dx_ = --dxLeft_ > 0 ? dx_ + dxStep_ : dxGeo_; invDx_ = 1.0f / dx_; }  // (LINE_LEN_GLIDE)
  if (kAle) {
    const float invDt = 1.0f / dt_;
    for (int k = 0; k < n_; ++k) {
      const float aOld = a_[k];
      const float aNew = snapEnd ? aTarget_[k] : aOld * aStep_[k];
      a_[k] = aNew;
      if (!snapEnd) {
        invA_[k] *= invStep_[k];
        sqrtA_[k] *= sqrtStep_[k];
      }
      // ALE moving-boundary volume displacement rate d(A_k dx)/dt (cm^3/s),
      // low-passed at 80 Hz physiological articulator bandwidth so 12 kHz setAreas() seams
      // and instantaneous closure snaps never inject Dirac pressure spikes.
      const float rawPump = std::clamp((aNew * dx_ - aOld * dxOld) * invDt, -25.0f, 25.0f);
      pumpU_[k] += pumpA_ * (rawPump - pumpU_[k]);
    }
    if (snapEnd) exactRoots();
    hasPump_ = true;
  } else if (snapEnd) {
    // Snap to exact targets on the final glide substep so a_, invA_, and sqrtA_ never drift out of sync.
    for (int k = 0; k < n_; ++k) a_[k] = aTarget_[k];
    exactRoots();
  } else {
    for (int k = 0; k < n_; ++k) { a_[k] *= aStep_[k]; invA_[k] *= invStep_[k]; sqrtA_[k] *= sqrtStep_[k]; }
  }
  if (hasTeeth_) {
    if (snapEnd) {
      int newLo = n_, newHi = 0;
      for (int k = teethLo_; k <= teethHi_; ++k) {
        lTeeth_[k] = lTeethTarget_[k];
        lTeethStep_[k] = 0.0f;
        if (lTeeth_[k] > 0.0f) {
          newLo = std::min(newLo, k);
          newHi = std::max(newHi, k);
        }
      }
      teethLo_ = newLo <= newHi ? newLo : 1;
      teethHi_ = newLo <= newHi ? newHi : 0;
      hasTeeth_ = newLo <= newHi;
    } else {
      for (int k = teethLo_; k <= teethHi_; ++k) {
        lTeeth_[k] = std::max(0.0f, lTeeth_[k] + lTeethStep_[k]);
      }
    }
  }
  coefficients();
}

void TransmissionLine::setLength(float length, bool glide) {
  // Never below what keeps c dt / dx under 0.98 for this many sections.
  // (glide: LINE_LEN_GLIDE, the section length reaches the new value over the kGlide substeps to the next call, with the
  // areas; dx() gives the new value at once, for the caller's geometry)
  dxGeo_ = std::max(length / n_, kC * dt_ / 0.98f);
  if (glide) {
    dxStep_ = (dxGeo_ - dx_) * (1.0f / kGlide);
    dxLeft_ = kGlide;
  } else {
    dx_ = dxGeo_;
    invDx_ = 1.0f / dx_;
    dxLeft_ = 0;
  }
}

void TransmissionLine::setAreas(const std::vector<float>& a, bool glide) {
  static_assert(kGlide == 16, "the glide step is the 16th root: four square roots");
  if (a.empty()) return;
  for (int k = 0; k < n_; ++k) {
    aTarget_[k] = std::min(std::max(k < static_cast<int>(a.size()) ? a[k] : a.back(), kClosureMin), 1e3f);
    if (glide) {
      aStep_[k] = std::sqrt(std::sqrt(std::sqrt(std::sqrt(aTarget_[k] / a_[k]))));  // the 16th root: pow(r, 1 / kGlide) was 3 % of a render
      sqrtStep_[k] = std::sqrt(aStep_[k]);
      invStep_[k] = 1.0f / aStep_[k];
    } else {
      a_[k] = aTarget_[k];
      aStep_[k] = 1;
    }
  }
  glideLeft_ = glide ? kGlide : 0;
  exactRoots();
  if (!glide) coefficients();
}

void TransmissionLine::coefficients() {
  static const float viscK = std::sqrt(kPiL * kViscousHz * kRho * kMu);  // sqrt(omega rho mu / 2)
  const float comp = kRho * kC * kC;
  const float dtOverRhoDx = dt_ * invDx_ * (1.0f / kRho);
  const float halfDtOverDx = 0.5f * dt_ * invDx_;
  const float dtComp = dt_ * comp * invDx_;
  // (This runs every substep while the areas glide, and the oral line always glides: a new shape every 4th sample.
  // So only the n sections are computed, in loops without branches or carried values that vectorize; the unused
  // interfaces and sections up to the last whole block keep the neutral values. 2026-11-25: 7 % of a render.)
  const int n = n_, nb = blocks_ * kBlock;
  cU_[0] = 0; gU_[0] = 1; oriInv_[0] = 0; oriFwd_[0] = 0; oriRev_[0] = 0; gSqrt_[0] = 0;
  for (int k = n; k <= nb; ++k) { cU_[k] = 0; gU_[k] = 1; oriInv_[k] = 0; oriFwd_[k] = 0; oriRev_[k] = 0; gSqrt_[k] = 0; }
  // Interfaces 1..n-1 (0 is the glottis, n the lips: set each substep).
  // The viscous resistance r = s / ah^2 viscK viscLoss lm (dyn s / cm^6 per cm) with the perimeter s = 2 sqrt(pi ah),
  // so dt ah r / rho = gK lm sqrt(ah) / ah.
  // LINE_IFACE_HMEAN (1; 0: the narrower side's area, before 2026-12-13): the interface's inertance is the two half
  // sections' in series, rho dx / 2 (1/A[k-1] + 1/A[k]), so its area is their harmonic mean. The narrower area made
  // every narrowing about one section (0.27 cm) too long: F1 6 % low at 0.3 cm^2, 10-17 % at 0.02-0.05 (64 sections
  // against 1024 and 2048, where both rules agree; ref/review/line, 2026-12-13).
  static const bool kIfaceHmean = param("LINE_IFACE_HMEAN", 1.0f) != 0;
  const float sqrtPi = std::sqrt(kPiL), gK = dt_ * (1.0f / kRho) * 2.0f * sqrtPi * viscK * viscLoss_;
  for (int k = 1; k < n; ++k) {
    const bool behind = a_[k - 1] < a_[k];  // the narrower side
    const float ah = behind ? a_[k - 1] : a_[k];
    const float invAh = behind ? invA_[k - 1] : invA_[k], invAw = behind ? invA_[k] : invA_[k - 1];
    const float sqrtAh = behind ? sqrtA_[k - 1] : sqrtA_[k];
    const float lm = lossMul_[k] > 0 ? lossMul_[k] : 1.0f;
    const float aEff = kIfaceHmean ? 2.0f / (invA_[k - 1] + invA_[k]) : ah;
    cU_[k] = aEff * dtOverRhoDx;
    const float g1k = gK * lm * sqrtAh * invAh;
    // When sqrt(s) + thermal boundary-layer models are active, use the exact Hagen-Poiseuille
    // laminar DC viscous floor (8 pi nu / A_eff) instead of 0.35x the 1 kHz Stokes drag.
    const float gDc = kSqrtLoss
                          ? (kThermalLoss ? (dt_ * 8.0f * kPiL * (kMu / kRho) * viscLoss_ * lm / aEff) : 0.35f * g1k)
                          : g1k;
    gU_[k] = 1.0f / (1.0f + gDc);
    gSqrt_[k] = kSqrtLoss ? g1k : 0.0f;
    // The Borda-Carnot loss of an area change: rho u|u| / (2 A^2) times
    // (1 - A_small / A_large)^2 at this interface, applied implicitly in
    // substep as 1 / (1 + oriInv |u|). Zero in a uniform tube; over a
    // contraction it sums to one dynamic head. (Applied as a full head at
    // every interface it added ~30 Hz to every formant's bandwidth, growing
    // with the section count, review 2026-11-01.)
    const float contraction = 1.0f - ah * invAw;
    const float baseOri = halfDtOverDx * aEff * invAh * invAh * contraction * contraction;
    oriInv_[k] = baseOri;
    if (kOriAsym) {
      // Forward flow (u > 0) expands when a_[k-1] < a_[k] (behind == true) and contracts otherwise.
      oriFwd_[k] = behind ? baseOri : kOriContractK * baseOri;
      oriRev_[k] = behind ? kOriContractK * baseOri : baseOri;
    } else {
      oriFwd_[k] = oriRev_[k] = baseOri;
    }
  }
  // LINE_JET_SEP (0: off, 1: full; 2026-11-23): the jet out of a narrowing stays separated while the tract widens, so
  // an expansion loses (1/Amin - 1/Aend)^2 of rho u^2 / 2 whatever the number of sections it is drawn over: at each
  // widening interface the difference of (1/Amin - 1/a)^2 across it (it telescopes; the first one after the minimum is
  // the term above). Step by step the sh's exit (0.07 -> 1.7 cm^2 over ten sections of ratio ~0.75) lost a small part
  // of one head where the s's (two sections) lost all of it: too much flow through the sh, and so little differential
  // resistance that the back cavity rang through it (the hiss a comb, notches every 1.05 kHz from 4.8 to 11.4 kHz).
  static const float kJetSep = param("LINE_JET_SEP", 0.0f);
  if (kJetSep > 0) {
    float jetMin = a_[0];
    for (int k = 1; k < n; ++k) {
      if (a_[k] < a_[k - 1]) jetMin = a_[k];
      else if (a_[k] > a_[k - 1] && jetMin > 0) {
        const float aEff = kIfaceHmean ? 2.0f / (invA_[k - 1] + invA_[k]) : std::min(a_[k], a_[k - 1]);
        const float i0 = 1.0f / jetMin, d1 = i0 - 1.0f / a_[k], d0 = std::max(0.0f, i0 - 1.0f / a_[k - 1]);
        const float sep = halfDtOverDx * aEff * (d1 * d1 - d0 * d0);
        oriInv_[k] += kJetSep * (sep - oriInv_[k]);
        oriFwd_[k] += kJetSep * (sep - oriFwd_[k]);
        if (!kOriAsym) oriRev_[k] = oriInv_[k];
      }
    }
  }
  if (hasTeeth_) {
    // Fractional-split Karal dental diffraction inertance M_teeth / rho = lTeeth_[k] (cm^-1).
    // Scales cU_, gU_, gSqrt_, and Borda-Carnot ori* consistently by invLam = M_0 / (M_0 + M_teeth),
    // preserving exact steady-state viscous/orifice resistance and strictly lowering the Courant number.
    for (int k = teethLo_; k <= teethHi_; ++k) {
      const float lt = lTeeth_[k];
      if (lt <= 0.0f) continue;
      const float aEff = kIfaceHmean ? 2.0f / (invA_[k - 1] + invA_[k]) : std::min(a_[k - 1], a_[k]);
      const float invLam = 1.0f / (1.0f + lt * aEff * invDx_);
      cU_[k] *= invLam;
      const float gu = gU_[k];
      gU_[k] = gu / (gu + invLam * (1.0f - gu));
      gSqrt_[k] *= invLam;
      oriInv_[k] *= invLam;
      oriFwd_[k] *= invLam;
      oriRev_[k] *= invLam;
    }
  }
  // (gamma - 1) / sqrt(Pr) for warm humid exhaled air (~0.398 / sqrt(0.747) = 0.4605).
  constexpr float kThermalRatio = 0.4605f;
  if (wallDirty_) {
    wallDirty_ = false;
    const float wDen = 1.0f / (1.0f + dt_ * kWallDamp * wallLoss_ * kWallMassInv);
    for (int k = 0; k < n; ++k) {
      const float lm = lossMul_[k] > 0.0f ? lossMul_[k] : 1.0f;
      wA_[k] = lm == 1.0f ? wDen : 1.0f / (1.0f + dt_ * kWallDamp * wallLoss_ * lm * kWallMassInv);
      wB_[k] = dt_ * kWallMassInv * wA_[k];
    }
    for (int k = n; k < nb; ++k) wA_[k] = wB_[k] = 0;
  }
  if (oralWallProfile_) {
    for (int k = 0; k < n; ++k) {
      const float lm = lossMul_[k] > 0.0f ? lossMul_[k] : 1.0f;
      cP_[k] = dtComp * invA_[k];
      const float perim = 2.0f * sqrtPi * sqrtA_[k];
      // Hard-palate roof is fixed-width rigid bone (~3.6 cm, capped at 55% of perimeter on narrow constrictions);
      // viscothermal losses gU_/gSqrt_/gTh_ stay at full perimeter since boundary layers act on bone too.
      const float pBone = std::min(0.55f * perim, 3.6f);
      sWall_[k] = (wallBase_[k] * perim - wallPal_[k] * pBone) * dx_;
      sWallRad_[k] = (radBase_[k] * perim - radPal_[k] * pBone) * dx_;
      gTh_[k] = kThermalLoss ? (kThermalRatio * gK * lm * sqrtA_[k] * invA_[k]) : 0.0f;
    }
  } else {
    for (int k = 0; k < n; ++k) {
      const float lm = lossMul_[k] > 0.0f ? lossMul_[k] : 1.0f;
      cP_[k] = dtComp * invA_[k];
      const float sw = 2.0f * sqrtPi * sqrtA_[k] * dx_ * wallSurfScale_;
      sWall_[k] = sw;
      sWallRad_[k] = sw;
      gTh_[k] = kThermalLoss ? (kThermalRatio * gK * lm * sqrtA_[k] * invA_[k]) : 0.0f;
    }
  }
  for (int k = n; k < nb; ++k) cP_[k] = sWall_[k] = sWallRad_[k] = gTh_[k] = 0;
  // Lips: Flanagan's piston in a baffle, R_r = 128 rho c / (9 pi^2 A) and
  // L_r = 8 rho / (3 pi^2 a) in parallel. (Keep pure L_r so parallel R_r || L_r
  // radiation resistance Re{Z_rad} is not inflated by a series half-cell inertance.)
  const float aLip = a_[n_ - 1];
  const float radius = std::sqrt(aLip / kPiL);
  const float rr = 128.0f / (9.0f * kPiL * kPiL) * kRho * kC / aLip;
  const float lr = 8.0f / (3.0f * kPiL) * kRho / (kPiL * radius);
  rrInv_ = 1.0f / rr;
  lrInvDt_ = dt_ / lr;
  // Bilabial stops constrict at x = 0.97 (section n - 2), leaving section n - 1 on the
  // outer hump flank (~0.015-0.025 cm^2). Test min(a_[n-1], a_[n-2]) so bilabials seal
  // cleanly to lipOpen_ = 0 while labiodentals (/f, v/) and /w/ stay fully open (1).
  const float aSeal = n_ >= 2 ? std::min(aLip, a_[n_ - 2]) : aLip;
  const float t = std::clamp((aSeal - 0.005f) / 0.025f, 0.0f, 1.0f);
  lipOpen_ = t * t * (3.0f - 2.0f * t);
  // Preserve the calibrated partial-seal decay per second at any step size.
  // The reference retention is for a 192 kHz internal sample rate.
  lipDecay_ = 1.0f - 0.02f * (1.0f - lipOpen_);
  if (lipOpen_ > 0 && lipOpen_ < 1 && fs_ * kSubsteps != 192000.0f)
    lipDecay_ = std::pow(lipDecay_, 192000.0f * dt_);
}

float TransmissionLine::substepSubglottal(float lungPressure, float uGlottis) {
  const int n = n_, nb = blocks_ * kBlock;
  // The lungs: a matched source. The flow into section 0 is what a wave of
  // the pressure difference carries: (ps - p_0) A / (rho c), so a wave
  // arriving from the glottis is absorbed and the DC pressure is held.
  // The matched source alone would drop the DC pressure by rho c u / A (4800
  // dyn/cm^2 at 300 cm^3/s): the respiratory system holds the subglottal
  // pressure, so the lungs supply the slowly tracked mean flow on top.
  if (glideLeft_ > 0) {
    glideStep();
  } else if (hasPump_) {
    // Smoothly decay residual ALE pumping to zero after a glide ends (no step discontinuity).
    const float keep = 1.0f - pumpA_;
    float maxP = 0.0f;
    for (int k = 0; k < n; ++k) {
      pumpU_[k] *= keep;
      maxP = std::max(maxP, std::fabs(pumpU_[k]));
    }
    if (maxP < 1e-4f) {
      for (int k = 0; k < n; ++k) pumpU_[k] = 0.0f;
      hasPump_ = false;
    }
  }
  // The DC is supplied as a pressure source through the respiratory
  // resistance (kLungR, ~3 dyn s/cm^5: bronchi and lungs), the AC sees the
  // matched impedance. (Tracking the mean flow instead kept pumping air into
  // a sealed mouth: behind a b the cavity reached 1.3x the lung pressure,
  // the folds were blown 0.5 cm^2 open and fell silent, 2026-11-03.)
  // Store perturbation gauge pressure p_tilde = p - subRef_ (subRef_ quantized to exact multiples
  // of 256 dyn/cm^2) so acoustic gradients p_[k] - p_[k-1] don't suffer float32 cancellation against
  // the ~8000 dyn/cm^2 static lung pressure; wallX_ shifts by dRef / kWallStiff identically.
  const float newRef = std::floor(lungPressure * (1.0f / 256.0f) + 0.5f) * 256.0f;
  if (newRef != subRef_) {
    const float dRef = newRef - subRef_;
    const float dWallX = dRef * (1.0f / kWallStiff);
    for (int k = 0; k < n; ++k) {
      p_[k] -= dRef;
      pTh1_[k] -= dRef;
      pTh2_[k] -= dRef;
      wallX_[k] -= dWallX;
    }
    subRef_ = newRef;
  }
  const float dp = (lungPressure - subRef_) - p_[0];
  lungDc_ += (dp - lungDc_) * lungShare_;  // the slow (DC) part of the pressure difference
  u_[0] = lungDc_ * kLungRInv + (dp - lungDc_) * a_[0] * (1.0f / (kRho * kC));
  if (kOriQuad) {
    for (int k = 1; k <= nb; ++k) {
      const float r = gU_[k] * (u_[k] - cU_[k] * (p_[k] - p_[k - 1]));
      const float beta = (r >= 0.0f ? oriFwd_[k] : oriRev_[k]) * gU_[k];
      u_[k] = (2.0f * r) / (1.0f + std::sqrt(1.0f + 4.0f * beta * std::fabs(r)));
    }
  } else if (kOriAsym) {
    for (int k = 1; k <= nb; ++k) {
      const float rhs = u_[k] - cU_[k] * (p_[k] - p_[k - 1]);
      const float ori = rhs >= 0.0f ? oriFwd_[k] : oriRev_[k];
      u_[k] = gU_[k] / (1.0f + ori * std::fabs(u_[k])) * rhs;
    }
  } else {
    for (int k = 1; k <= nb; ++k) u_[k] = gU_[k] / (1.0f + oriInv_[k] * std::fabs(u_[k])) * (u_[k] - cU_[k] * (p_[k] - p_[k - 1]));
  }
  hfLoss(nb);
  u_[n] = uGlottis;  // the glottal end: the folds' flow leaves here
  for (int k = 0; k < nb; ++k) {
    const float v = wA_[k] * wallV_[k] + wB_[k] * (p_[k] - kWallStiff * wallX_[k]);
    wallX_[k] += dt_ * v;
    wallV_[k] = v;
  }
  if (hasPump_) {
    for (int k = 0; k < nb; ++k) p_[k] -= cP_[k] * (u_[k + 1] - u_[k] + sWall_[k] * wallV_[k] + kAlePump * pumpU_[k]);
  } else {
    for (int k = 0; k < nb; ++k) p_[k] -= cP_[k] * (u_[k + 1] - u_[k] + sWall_[k] * wallV_[k]);
  }
  thermalLoss();
  return subRef_ + p_[n - 1];
}

float TransmissionLine::substep(float u0) {
  const int n = n_, nb = blocks_ * kBlock;
  // Debug: PUHUJA_LINE_TRACE=file writes u0, p0, lip flow per substep (the oral line only: n > 50).
  static FILE* trace = [] { const char* f = std::getenv("PUHUJA_LINE_TRACE"); return f ? std::fopen(f, "w") : nullptr; }();
  if (trace && n > 50) std::fprintf(trace, "%g\t%g\t%g\t%g\t%g\n", u0, p_[0], uN_, traceExtra_, traceExtra2_);
  if (glideLeft_ > 0) {
    glideStep();
  } else if (hasPump_) {
    // Smoothly decay residual ALE pumping to zero after a glide ends (no step discontinuity).
    const float keep = 1.0f - pumpA_;
    float maxP = 0.0f;
    for (int k = 0; k < n; ++k) {
      pumpU_[k] *= keep;
      maxP = std::max(maxP, std::fabs(pumpU_[k]));
    }
    if (maxP < 1e-4f) {
      for (int k = 0; k < n; ++k) pumpU_[k] = 0.0f;
      hasPump_ = false;
    }
  }
  // Momentum over all interfaces 1..nb (cU is 0 past n-1, so those stay 0);
  // u_[0] and u_[n] are set outside the loop.
  u_[0] = u0;
  if (kOriQuad) {
    for (int k = 1; k <= nb; ++k) {
      const float r = gU_[k] * (u_[k] - cU_[k] * (p_[k] - p_[k - 1]));
      const float beta = (r >= 0.0f ? oriFwd_[k] : oriRev_[k]) * gU_[k];
      u_[k] = (2.0f * r) / (1.0f + std::sqrt(1.0f + 4.0f * beta * std::fabs(r)));
    }
  } else if (kOriAsym) {
    for (int k = 1; k <= nb; ++k) {
      const float rhs = u_[k] - cU_[k] * (p_[k] - p_[k - 1]);
      const float ori = rhs >= 0.0f ? oriFwd_[k] : oriRev_[k];
      u_[k] = gU_[k] / (1.0f + ori * std::fabs(u_[k])) * rhs;
    }
  } else {
    for (int k = 1; k <= nb; ++k) u_[k] = gU_[k] / (1.0f + oriInv_[k] * std::fabs(u_[k])) * (u_[k] - cU_[k] * (p_[k] - p_[k - 1]));
  }
  hfLoss(nb);
  if (kTustinRad) {
    // Walls first (using p_ at time n), then interior continuity, then simultaneous passive Tustin
    // (bilinear) coupling of the Flanagan parallel R_r || L_r lip radiation load with section n - 1.
    for (int k = 0; k < nb; ++k) {
      const float v = wA_[k] * wallV_[k] + wB_[k] * (p_[k] - kWallStiff * wallX_[k]);
      wallX_[k] += dt_ * v;
      wallV_[k] = v;
    }
    if (hasPump_) {
      for (int k = 0; k < n - 1; ++k) p_[k] -= cP_[k] * (u_[k + 1] - u_[k] + sWall_[k] * wallV_[k] + kAlePump * pumpU_[k]);
    } else {
      for (int k = 0; k < n - 1; ++k) p_[k] -= cP_[k] * (u_[k + 1] - u_[k] + sWall_[k] * wallV_[k]);
    }
    const int kLip = n - 1;
    const float pOldLip = p_[kLip];
    // Centered midpoint Tustin coupling: u_mid = 0.5*(u_N^n + u_N^{n+1}) drives continuity
    // at time n + 1/2, matching Flanagan's R_r || L_r impedance to machine precision in Re{Y}.
    // Scale the radiation admittances by lipOpen_ rather than multiplying uL_ by lipOpen_ every
    // substep (which drained uL_ exponentially in ~26 us whenever 0 < lipOpen_ < 1).
    const float pumpLip = hasPump_ ? kAlePump * pumpU_[kLip] : 0.0f;
    const float divOther = -u_[kLip] + sWall_[kLip] * wallV_[kLip] + pumpLip;
    if (lipOpen_ <= 0.0f) {
      // LINE_LIP_SEAL_MS > 0: the radiation inertance's stored flow runs down with this time constant after the lips
      // meet. Cut to zero in one substep, its time derivative was a click at every m (3-9 kHz, 15-22 dB over the pulses).
      static const float kLipSealMs = param("LINE_LIP_SEAL_MS", 0.25f);
      if (kLipSealMs > 0 && uL_ != 0.0f) {
        uL_ *= std::exp(-dt_ / (0.001f * kLipSealMs));
        if (std::fabs(uL_) < 1e-6f) uL_ = 0.0f;
      } else {
        uL_ = 0.0f;
      }
      uN_ = uL_;
      p_[kLip] = pOldLip - cP_[kLip] * (uL_ + divOther);
    } else {
      const float rrOpen = lipOpen_ * rrInv_;
      const float lrOpen = lipOpen_ * lrInvDt_;
      const float halfR = 0.5f * rrOpen;
      const float qLr = 0.25f * lrOpen;
      const float yEq = halfR + qLr;
      const float uHist = uL_ + (halfR + qLr) * pOldLip;
      if (kExitLoss) {
        // Implicit Borda-Carnot exit jet head loss dp_exit = (rho / (2 A_lip^2)) |u_mid| u_mid.
        const float aLip = a_[kLip];
        const float kExit = 0.5f * kRho / (aLip * aLip);
        const float denomLin = 1.0f + cP_[kLip] * yEq;
        const float rhsU = uHist + yEq * (pOldLip - cP_[kLip] * divOther);
        const float rU = rhsU / denomLin;
        const float bU = (2.0f * yEq * kExit) / denomLin;
        const float uMid = (2.0f * rU) / (1.0f + std::sqrt(1.0f + 4.0f * bU * std::fabs(rU)));
        const float pNew = pOldLip - cP_[kLip] * (uMid + divOther);
        const float dpExit = kExit * std::fabs(uMid) * uMid;
        const float pRadMid = 0.5f * (pOldLip + pNew) - dpExit;
        uL_ = uL_ + lrOpen * pRadMid;
        if (lipOpen_ < 1.0f) uL_ *= lipDecay_;
        uN_ = uL_ + rrOpen * (pNew - dpExit);
        p_[kLip] = pNew;
      } else {
        const float pStar = pOldLip - cP_[kLip] * (uHist + divOther);
        const float pNew = pStar / (1.0f + cP_[kLip] * yEq);
        uL_ = uL_ + 0.5f * lrOpen * (pOldLip + pNew);
        if (lipOpen_ < 1.0f) uL_ *= lipDecay_;
        uN_ = uL_ + rrOpen * pNew;
        p_[kLip] = pNew;
      }
    }
    thermalLoss();
    radiated_ = (uN_ - prevUN_) * invDt_;
    prevUN_ = uN_;
    u_[n] = uN_;
    return p_[0];
  }
  // Lips: Flanagan's piston, R and L in parallel, driven by p_{n-1}.
  // Closed lips are a rigid end: the load's flow fades with the opening and
  // the inertance's stored flow drains.
  uL_ = lipOpen_ * (uL_ + lrInvDt_ * p_[n - 1]);
  uN_ = lipOpen_ * (p_[n - 1] * rrInv_ + uL_);
  radiated_ = (uN_ - prevUN_) * invDt_;
  prevUN_ = uN_;
  u_[n] = uN_;
  // Walls, then continuity, over whole blocks (zero coefficients past n).
  for (int k = 0; k < nb; ++k) {
    const float v = wA_[k] * wallV_[k] + wB_[k] * (p_[k] - kWallStiff * wallX_[k]);
    wallX_[k] += dt_ * v;
    wallV_[k] = v;
  }
  if (hasPump_) {
    for (int k = 0; k < nb; ++k) p_[k] -= cP_[k] * (u_[k + 1] - u_[k] + sWall_[k] * wallV_[k] + kAlePump * pumpU_[k]);
  } else {
    for (int k = 0; k < nb; ++k) p_[k] -= cP_[k] * (u_[k + 1] - u_[k] + sWall_[k] * wallV_[k]);
  }
  thermalLoss();
  return p_[0];
}


// --- The whole airway ---------------------------------------------------

namespace {
const float kVelumScale = param("LINE_VELUM", 6.5493828f) /* cost 1814 run1-phon_err */;  // the port area per unit of the velum opening
// The nasal line, velum to nostrils (cm). With the velum at 55 % of a 17.5 cm
// tract (9.6 cm from the glottis) the nasal path is 20.6 cm, 3.1 cm longer
// than the oral one (Jyrki 2026-11-02: "the nasal tract may be longer,
// perhaps 3 cm, than the mouth tract"); anatomical values 12-12.5 cm would
// make it 4-4.6 cm longer.
const float kNasalLength = param("LINE_NASAL_CM", 10.5f);
// The jaw closes the teeth for the sibilants whose place is past these shares of the tract's length (nothing below the first, all above
// the second).
const float kSibTeethX0 = param("LINE_SIB_TEETH_X0", 0.80f), kSibTeethX1 = param("LINE_SIB_TEETH_X1", 0.845f);
// The hiss at the glottis follows the air's own flow over the whole opening, the posterior chink included (setGlottalJet). 0: the
// flow after the source's gain and shelves over the membranous opening alone, which hissed most while the folds were shut: the
// gain leaves 0.4 x the mean flow there and the area is at its floor.
const bool kAspJet = param("LINE_ASP_JET", 1.0f) > 0;
const float kReynoldsCrit = param("LINE_RE_CRIT", 1400.0f);  // 1800 until 2026-11-06: the voiced z's jet (Re 800-1600) never hissed, "is" heard as "in"; 1400 with LINE_AG_Z 0.16, LINE_Z_AC 1 (zA): word test 801 -> 853, Jyrki "sounded good"
const float kFricA0 = param("LINE_FRIC_A0", 0.10797145f);  // the frication source at full strength below this constriction area (cm^2; the widest slit, ð, is 0.084) ...
const float kFricA1 = param("LINE_FRIC_A1", 0.2240549f) /* cost 1814 run1-phon_err */;  // ... and silent above this (the approximants: 0.25-0.35; at 0.3 the r after a vowel, 0.25 cm^2, still hissed +17 dB)
constexpr float kMuAir = 1.86e-4f;
// Re = 2 rho |u| / (mu L) (slit) or 2 rho |u| / (mu sqrt(pi A)) (round duct): the constant factors once.
const float kReSlitFactor = 2.0f * TransmissionLine::kRho / (kMuAir * kGlottisLength);
constexpr float kReRoundFactor = 2.0f * TransmissionLine::kRho / kMuAir;

}  // namespace

// The frication noise: rng.h's generator, uniform in [-1, 1) (owner 2026-12-11: "make noise generator in tract [-1, 1]").
// Until then a home-made generator whose output lay in [-2, 0) (mean -1.12, sd 0.56): a DC offset in the source wherever
// the jet's high-pass (noiseHpA_) is off. Same spread (sd 0.58), a different draw of every hiss.
float VocalTractLine::noise() { return nextNoise(rng_); }

void TransmissionLine::addSinus(int k, float volume, float neckArea, float neckLength, float q) {
  if (nSinus_ >= kMaxSinus) return;
  setSinus(nSinus_, k, volume, neckArea, neckLength, q);
}

void TransmissionLine::setSinus(int slot, int k, float volume, float neckArea, float neckLength, float q) {
  if (slot < 0 || slot >= kMaxSinus) return;
  volume = std::max(volume, 1e-4f);
  neckArea = std::max(neckArea, 1e-4f);
  neckLength = std::max(neckLength, 1e-4f);
  q = std::max(q, 1e-3f);
  if (slot >= nSinus_) nSinus_ = slot + 1;
  Sinus& s = sinus_[slot];
  s.k = k;
  s.m = kRho * neckLength / neckArea;             // inertance of the neck
  s.cInv = kRho * kC * kC / volume;               // 1 / compliance of the volume
  const float w0 = std::sqrt(s.cInv / s.m);       // resonance (rad/s)
  s.r = s.m * w0 / q;                              // resistance for the quality factor q
  s.dtOverM = dt_ / s.m;                           // the per-substep factors (dt_ is set: init first)
  s.invDen = 1.0f / (1.0f + dt_ * s.r / s.m);
  s.u = s.p = 0;
}

void TransmissionLine::disableSinus(int slot) {
  if (slot < 0 || slot >= kMaxSinus) return;
  Sinus& s = sinus_[slot];
  s.k = -1;
  s.u = s.p = 0;
}

void TransmissionLine::retuneSinus(int i, float volume, float neckArea, float neckLength, float q) {  // (NASAL2 agent33)
  if (i < 0 || i >= nSinus_) return;
  volume = std::max(volume, 1e-4f);
  neckArea = std::max(neckArea, 1e-4f);
  neckLength = std::max(neckLength, 1e-4f);
  q = std::max(q, 1e-3f);
  Sinus& s = sinus_[i];
  s.m = kRho * neckLength / neckArea;
  s.cInv = kRho * kC * kC / volume;
  const float w0 = std::sqrt(s.cInv / s.m);
  s.r = s.m * w0 / q;
  s.dtOverM = dt_ / s.m;
  s.invDen = 1.0f / (1.0f + dt_ * s.r / s.m);
}

void TransmissionLine::retuneSinusChoked(int slot, int k, float volume, float hz, float q, float openness) {
  if (slot < 0 || slot >= kMaxSinus) return;
  volume = std::max(volume, 1e-4f);
  hz = std::clamp(hz, 100.0f, 20000.0f);
  q = std::max(q, 0.5f);
  const float phi = std::clamp(openness, 0.0f, 1.0f);
  const float w0 = 2.0f * kPiL * hz;
  const float newCInv = kRho * kC * kC / volume;
  const float m0 = newCInv / (w0 * w0);
  // Poiseuille viscous choking as openness -> 0: keeps r/m ~ 1/phiEff so a closing neck
  // dissipates energy overdamped instead of dropping to a low-frequency F1 ring.
  const float phiEff = std::max(phi, 0.02f);
  const float newM = m0 / phiEff;
  const float rOverM = w0 / (q * phiEff);
  if (slot >= nSinus_) nSinus_ = slot + 1;
  Sinus& s = sinus_[slot];
  if (s.k < 0) {
    s.u = s.p = 0.0f;
  } else {
    // Energy-norm state rescaling preserves passivity across rapid open/close retuning.
    if (s.cInv > 0.0f) s.p *= std::sqrt(newCInv / s.cInv);
    if (newM > s.m && s.m > 0.0f) s.u *= std::sqrt(s.m / newM);
  }
  s.k = k;
  s.m = newM;
  s.cInv = newCInv;
  s.r = newM * rOverM;
  s.dtOverM = phi > 0.0f ? (dt_ / m0) * phi : 0.0f;
  s.invDen = 1.0f / (1.0f + dt_ * rOverM);
}

// The sinuses in two halves around the line's own substep, so that the neck
// flows, like the line's interface flows, come from the pressures before the
// substep, and every pressure (the section's, the volume's) moves with the new
// flows: the staggered leapfrog, which conserves energy. In one step after the
// line, the neck read pressures the line had already advanced, and the
// maxillary branch (464 Hz) grew without any source whenever the velum was
// open behind a shut mouth: a hum up to 18 dB over a final n once the breath
// had stopped, before the next phrase (2026-11-03).
//
// LINE_SINUS_MOVE_MS (0: off, at once): the branch that stands at a fixed distance from the glottis (the piriform fossae,
// moveSinus) slides to its new section over this as the tract's length changes, shared by the two sections it stands
// between: it reads their pressures and draws its flow with the same weights, so the slide adds no energy. It went from
// section 7 to 6 within one substep in the female "the heirs", a click.
void TransmissionLine::sinusFlows() {
  static const float kMoveMs = param("LINE_SINUS_MOVE_MS", 2.0f);
  for (int i = 0; i < nSinus_; ++i) {
    Sinus& s = sinus_[i];
    if (s.k < 0 || s.k >= n_) {
      if (moves_[i]) movePos_[i] = -1.0f;
      continue;
    }
    float cP = cP_[s.k], p = p_[s.k];
    if (moves_[i]) {
      const float to = static_cast<float>(s.k);
      if (!(kMoveMs > 0) || movePos_[i] < 0 || std::fabs(to - movePos_[i]) < 1e-3f) movePos_[i] = to;
      else {
        movePos_[i] += (to - movePos_[i]) * std::min(1.0f, dt_ / (0.001f * kMoveMs));
        const int k0 = std::min(static_cast<int>(movePos_[i]), n_ - 2);
        const float w1 = movePos_[i] - static_cast<float>(k0), w0 = 1.0f - w1;
        cP = w0 * w0 * cP_[k0] + w1 * w1 * cP_[k0 + 1];
        p = w0 * p_[k0] + w1 * p_[k0 + 1];
      }
    }
    // Cap neck admittance within the coupled section+volume leapfrog CFL budget so
    // high-frequency branches (e.g. 4.8 kHz female piriform) never blow up when A_k narrows.
    const float cTot = cP + dt_ * s.cInv;
    const float gEff = cTot > 0.0f ? std::min(s.dtOverM, 0.9f / cTot) : s.dtOverM;
    s.u = (s.u + gEff * (p - s.p)) * s.invDen;  // the loss implicit
  }
}

void TransmissionLine::sinusPressures() {
  for (int i = 0; i < nSinus_; ++i) {
    Sinus& s = sinus_[i];
    if (s.k < 0 || s.k >= n_) continue;
    s.p += dt_ * s.cInv * s.u;
    if (!(std::fabs(s.p) < 1e7f && std::fabs(s.u) < 1e6f)) s.u = s.p = 0;  // never let a branch blow up into the output
    if (moves_[i] && movePos_[i] >= 0 && movePos_[i] != static_cast<float>(s.k)) {  // (on its way: LINE_SINUS_MOVE_MS)
      const int k0 = std::min(static_cast<int>(movePos_[i]), n_ - 2);
      const float w1 = movePos_[i] - static_cast<float>(k0);
      p_[k0] -= (1.0f - w1) * cP_[k0] * s.u;
      p_[k0 + 1] -= w1 * cP_[k0 + 1] * s.u;
    } else {
      p_[s.k] -= cP_[s.k] * s.u;  // the volume drawn from the section
    }
  }
}

const float kNoiseAsPressure = param("LINE_NOISE_P", 2.76497325f);  // as a flow drive the hiss grew only 0.45 dB per dB of gain (s stuck 18 dB under the vowels); as a section pressure x2 it sits at -9, the reference readings -5..-7 (2026-11-02)  // > 0: inject the turbulence as a section pressure (scaled by this) instead of an interface flow
const float kExpandHold = param("LINE_EXPAND_HOLD", 0.6003093f);  // a voiced closure's cavity pressure is held near this share of the lungs'
const float kExpandLp = param("LINE_EXPAND_LP", 56.506286f);  // > 0: the voiced closure's expansion follows the cavity pressure low-passed at this (Hz), not as an acoustic shunt; 0: the instantaneous pressure (b's voice bar silent)
const float kHumpReleaseMs = param("LINE_HUMP_RELEASE_MS", 40.0f);  // the constriction's area releases with this time constant beyond kHumpFastTo
// The hump's sampled minimum held at the commanded area (0: off, the cos^2 sampled at the section centres as before; 1: the
// hump's profile divided by its largest sampled value, so the section nearest the centre always reaches acEff; between, a
// partial power). A narrow hump (hw 0.5 cm, 0.28 cm sections) gliding along the tube reached its area only when its
// centre sat on a section: in between, 0.028 -> 0.050 cm^2 at the f -> ɹ of "different" (place 0.95 -> 0.68 while the
// f's 0.03 cm^2 was still shut), the flow under 9 kPa beating 81 -> 124 cm^3/s once per section crossed (~1 kHz,
// falling): a 300-1500 Hz pulse +27 dB in 1 ms, the "ping-knock at the ff" (Jyrki 2026-11-11, PUHUJA_ENERGY_TRACE).
const float kHumpNorm = param("LINE_HUMP_NORM", 0.9703131f);
const float kHumpFastTo = param("LINE_HUMP_FAST_TO", 2.0f);  // (2.0: off; 0.4 held F2 low through the vowel and affricated the t puff)        // ... after opening fast (6 ms) to this area (cm^2): the acoustic release
const float kNoiseDx = param("LINE_NOISE_DX", 0.20742375f);  // the turbulence source this far (cm) past the hump's downstream edge
const float kNasalCavityArea = param("LINE_NASAL_CAVITY_A", 5.0f);  // the main nasal cavity, both sides (cm^2)
const float kNasalPortArea = param("LINE_NASAL_PORT_A", 1.44897634f);      // the nasopharynx behind it (cm^2)
const float kNostrilArea = param("LINE_NOSTRIL_A", 1.1f) /* cost 1814 run1-phon_err */;  // both nostrils together (cm^2; 1.2 put the n level with the vowel, the readers 9-14 dB under)

void VocalTractLine::setFemale(bool female) {
  // LINE_HF_BW_F: the female voice's oral HF loss (< 0: LINE_HF_BW; round Z VQ agent28)
  static const float kHfBwF = param("LINE_HF_BW_F", 202.48254f);
  if (kHfBwF >= 0) oral_.setHfLoss(female ? kHfBwF : kHfBandwidth(female), kHfCorner(female));
  if (kHfBwF >= 0) sub_.setHfLoss(female ? kHfBwF : kHfBandwidth(female), kHfCorner(female));  // (the trachea's from the same knob)
  oralHfBw_ = kHfBwF >= 0 && female ? kHfBwF : kHfBandwidth(female);
  hfCorner_ = kHfCorner(female);
  // LINE_HF_F2_BW (Hz at 8 kHz, 0: off; _F the female's, < 0: the male's): the oral line's loss ~ f^2 (radiation, the
  // boundary layers, and above 4-5 kHz the cross modes that scatter what a 1-D line keeps as sharp whole-tract modes).
  // 2026-11-23: the sh's hiss showed those modes as a comb, teeth every c / 2L = 1.05 kHz from 6 to 10 kHz, 4-11 dB.
  static const float kF2 = param("LINE_HF_F2_BW", 0.0f), kF2F = param("LINE_HF_F2_BW_F", -1.0f);
  oral_.setHfF2(female && kF2F >= 0 ? kF2F : kF2);
  // Round AB (VQ3 agent30): the piriform fossae as a Helmholtz side branch on the oral line LINE_PIRIFORM_AT cm above
  // the glottis, tuned to LINE_PIRIFORM_HZ (0: none; _F: the female's, < 0: the male's): its zero makes the trough that
  // real voices have between F3 / F4 and the 5 kHz region (Dang & Honda 1997). deployed156's male LTAS sat 6-9 dB over
  // the reference readings at 3-4 kHz. LINE_PIRIFORM_V: the volume (cm^3, both sides), _A the neck area, _Q the loss.
  // (pajupilli's copy, CHANGES.md 2026-12-13: a trained singer's throat moves them to its larynx tube's top,
  // setSingTract; at 1.5 cm, inside the singer's narrow tube, they took the singers' 2-3.5 kHz down 8-11 dB, their ring)
  static const float pfAt = param("LINE_PIRIFORM_AT", 2.4f);  // (1.5 until 2026-12-29: inside the narrow larynx tube (LINE_LARYNX_LEN), where they took 8-12 dB too much out at 4 kHz)
  // ... and the oral walls' damping per voice (LINE_WALL_B x LINE_ORAL_WALL_X; _F the female's, < 0: the male's):
  // round AA's LINE_WALL_B x1.3 brought both voices' timbre closer, but for every line and both voices at once.
  static const float wallX = param("LINE_ORAL_WALL_X", 0.9622642f), wallXF = param("LINE_ORAL_WALL_X_F", -1.0f);
  oral_.setWallLoss(female && wallXF >= 0 ? wallXF : wallX);
  tractScale_ = female ? (1.0f / 1.19f) : 1.0f;
  static const float pfAtF = param("LINE_PIRIFORM_AT_F", 2.02f);  // hers (< 0: his height, in a tract 1.19 times shorter)
  movePiriform(female && pfAtF >= 0 ? pfAtF : pfAt, female);
  if (kSubRes) setSubglottalGeom(female);
}

void VocalTractLine::setSubglottalGeom(bool female) {
  if (sub_.sections() <= 0) return;
  if (!kSubRes) {
    sub_.setAreas(std::vector<float>(sub_.sections(), 2.5f), false);
    return;
  }
  // Anatomical subglottal airway (Weibel / Ishizaka et al. 1976): ~11 cm uniform trachea
  // (male 2.5 cm^2, female 1.9 cm^2) plus ~7 cm damped exponentially flaring bronchi
  // (5.0 cm^2 male / 4.0 cm^2 female at section 0, with 3x parenchymal/branching loss below the carina).
  // Uses the existing 32 sections (zero extra CPU) and yields physiological ~+5 dB subglottal formants
  // without over-reflecting and scooping 1.5-4 kHz presence on open vowels.
  const float lenSub = female ? 15.6f : 18.0f;
  const float bronLen = female ? 6.0f : 7.0f;
  const float aTrach = female ? 1.9f : 2.5f;
  const float aLung = female ? 4.0f : 5.0f;
  sub_.setLength(lenSub, false);
  const int ns = sub_.sections();
  std::vector<float> aSub(ns, aTrach);
  int bronK = 0;
  for (int k = 0; k < ns; ++k) {
    const float x = (k + 0.5f) * sub_.dx();  // 0 = lungs, lenSub = glottis
    if (x < bronLen) {
      const float frac = 1.0f - x / bronLen;  // 1 at lung end, 0 at carina
      aSub[k] = aTrach * std::pow(aLung / aTrach, frac);
      bronK = k + 1;
    }
  }
  sub_.setSectionLoss(0, bronK, 3.0f);
  sub_.setAreas(aSub, false);
}

// The piriform recesses. LINE_PIRIFORM_SPLIT (0: both as one branch): the left and the right one apart, each half the volume and the neck,
// tuned this share below and above LINE_PIRIFORM_HZ: a real throat's are unequal and make two dips. _V_F, _A_F: her volume and neck
// (< 0: his).
void VocalTractLine::movePiriform(float at, bool female) {  // (line.h; setFemale's piriform, at `at` cm)
  static const float pfHz = param("LINE_PIRIFORM_HZ", 4300.0f), pfHzF = param("LINE_PIRIFORM_HZ_F", 4800.0f);
  static const float pfVM = param("LINE_PIRIFORM_V", 2.0f), pfAM = param("LINE_PIRIFORM_A", 1.0f);
  static const float pfVF = param("LINE_PIRIFORM_V_F", 1.2f), pfAF = param("LINE_PIRIFORM_A_F", 0.7f);
  static const float split = std::clamp(param("LINE_PIRIFORM_SPLIT", 0.06f), 0.0f, 0.3f);
  static const VoiceKnob pfQ("LINE_PIRIFORM_Q", 4.0f);  // male 12 (tuned_defaults.h)
  const float hz = female && pfHzF >= 0 ? pfHzF : pfHz;
  const float pfV = female && pfVF >= 0 ? pfVF : pfVM, pfA = female && pfAF >= 0 ? pfAF : pfAM;
  piriformOn_ = hz > 0;
  piriformAtCm_ = piriformOn_ ? at : -1.0f;
  const int k = std::max(1, std::min(oral_.sections() - 2, static_cast<int>(at / oral_.dx())));
  const auto set = [&](int slot, float share, float f) {
    const float w0 = 2.0f * 3.14159265f * f, v = share * pfV, neck = share * pfA;
    oral_.setSinus(slot, k, v, neck, TransmissionLine::kC * TransmissionLine::kC * neck / (v * w0 * w0), pfQ(female));  // w0^2 = c^2 A / (V L)
  };
  oral_.disableSinus(kPiriformSlot);
  oral_.disableSinus(kPiriform2Slot);
  if (piriformOn_) {
    set(kPiriformSlot, split > 0 ? 0.5f : 1.0f, hz * (1.0f - split));
    if (split > 0) set(kPiriform2Slot, 0.5f, hz * (1.0f + split));
  }
  piriformTwo_ = piriformOn_ && split > 0;
  oralSinus_ = piriformOn_ || vestibuleOn_ || lateralOn_ || sublingualOn_ || valleculaOn_;
}

void VocalTractLine::setPiriform(float hz, float volume, float neck, float q, float at) {  // (line.h)
  piriformOn_ = hz > 0 && volume > 0 && neck > 0 && q > 0;
  piriformTwo_ = false;
  oral_.disableSinus(kPiriform2Slot);
  piriformAtCm_ = piriformOn_ ? at : -1.0f;
  if (piriformOn_) {
    const float w0 = 2.0f * 3.14159265f * hz;
    const float len = TransmissionLine::kC * TransmissionLine::kC * neck / (volume * w0 * w0);  // w0^2 = c^2 A / (V L)
    oral_.setSinus(kPiriformSlot, std::max(1, std::min(oral_.sections() - 2, static_cast<int>(at / oral_.dx()))), volume, neck, len, q);
  } else {
    oral_.disableSinus(kPiriformSlot);
  }
  oralSinus_ = piriformOn_ || vestibuleOn_ || lateralOn_ || sublingualOn_ || valleculaOn_;
}

void VocalTractLine::setOralHfMix(float consBw, float openness) {  // (round AB VQ3: LINE_HF_BW_CONS)
  oral_.setHfLoss(consBw + (oralHfBw_ - consBw) * openness, hfCorner_);
}

void VocalTractLine::init(float fs, float nasalScale) {
  fs_ = fs;
  dt_ = 1.0f / (TransmissionLine::kSubsteps * fs);
  for (auto& ch : artics_) ch = ArticChannel{};
  prevMultiAct_ = -1;
  lipCapLn_ = 2.9957323f;  // ln(20): open
  humpAc_ = 2.0f;
  oral_.init(17.5f, fs, kOralSections);
  oral_.setOralWallProfile(kWallSpatial);
  piriformTwo_ = valleculaOn_ = false;
  piriformOn_ = vestibuleOn_ = lateralOn_ = sublingualOn_ = oralSinus_ = false;
  falseFoldConstr_ = 0.0f;
  lateralTarget_ = lateralEnv_ = sublingualTarget_ = sublingualEnv_ = 0.0f;
  teethObsK_ = -1;
  teethObsOn_ = obsHp_ = nasNoiseEnv_ = 0.0f;
  rRound_ = 0.0f;
  teethInit_ = false;
  nasal_.init(nasalScale == 1.0f ? kNasalLength : nasalScale * kNasalLength, fs, kNasalSections);
  // LINE_NASAL_SPLIT 1: two passages from the choanae on (line.h, nasR_); LINE_NASAL_LEN_ASYM: the right one this much
  // longer (a share; negative: shorter).
  static const bool kNasalSplit = param("LINE_NASAL_SPLIT", 1.0f) > 0.5f;
  static const float kNasalLenAsym = param("LINE_NASAL_LEN_ASYM", 0.05f);
  nasSplit_ = kNasalSplit;
  uBr_ = 0;
  if (nasSplit_) {
    nasKb_ = 0;
    while (nasKb_ + 1 < nasal_.sections() && (nasKb_ + 1.5f) * nasal_.dx() < 2.0f * nasalScale) ++nasKb_;
    const int nR = nasal_.sections() - (nasKb_ + 1);
    nasR_.init((nasal_.sections() - (nasKb_ + 1)) * nasal_.dx() * (1.0f + kNasalLenAsym), fs, nR);
  }
  static const float kNasalLoss = param("LINE_NASAL_LOSS", 1.0210369f);
  nasal_.setWallLoss(kNasalLoss);  // the nasal walls (mucosa, the sinuses) lose more than the mouth
  if (nasSplit_) nasR_.setWallLoss(kNasalLoss);
  if (kNasalWallRigid) {
    // Bony/cartilaginous nasal septum and lateral walls yield far less than soft cheeks/pharynx.
    nasal_.setWallSurfaceScale(0.35f);
    if (nasSplit_) nasR_.setWallSurfaceScale(0.35f);
  }
  // The turbinates split the nose into narrow slits: everything above the
  // murmur's low resonance is damped. With the mouth's losses the n kept its
  // overtones (1-5 kHz only 10-20 dB under the 250 Hz peak; the readers'
  // 25-40), heard as l ("Never." -> "later", "Now." -> "hello", 2026-11-04).
  // Damped like the readers' (1000 Hz above 600) the murmur fell 6 dB and
  // the word test heard b d instead (10 -> 1 of 52 initial n m words); with wider
  // nostrils and port to win the level back, 8 of 52. Lightly (300 Hz above
  // 1000), with the slower nasal release, 40 of 70 m words were heard
  // starting with m (24 without it; word test, 2026-11-04).
  static const float kNasalHfBw = param("LINE_NASAL_HF_BW", 100.0f), kNasalHfFc = param("LINE_NASAL_HF_FC", 1000.0f);
  nasal_.setHfLoss(kNasalHfBw, kNasalHfFc);
  if (nasSplit_) nasR_.setHfLoss(kNasalHfBw, kNasalHfFc);
  nasHfFc_ = kNasalHfFc;
  static const float kNasalVisc = param("LINE_NASAL_VISC", 4.3944552f);
  nasal_.setViscLoss(kNasalVisc);  // (30: the m of "his mortal", starting from the voiceless z, fell to -26 dB)  // the turbinates: far more surface per volume than a tube
  // LINE_NASAL_SPLIT_VISC: the split passages' viscosity x this (two half tubes have more wall per area than one: their
  // loss grows by itself).
  static const float kNasalSplitVisc = param("LINE_NASAL_SPLIT_VISC", 1.0f);
  if (nasSplit_) { nasal_.setViscLoss(kNasalVisc * kNasalSplitVisc); nasR_.setViscLoss(kNasalVisc * kNasalSplitVisc); }
  nasalScale_ = nasalScale;
  // The nasal passage: the port and nasopharynx, the cavity, the nostrils.
  nasalAreas(kNasalPortArea, kNasalCavityArea, kNostrilArea, -1.0f, 8.0f, false);
  // The paranasal sinuses as Helmholtz side branches (Dang & Honda 1994: the
  // maxillary pair gives the murmur its zero near 500 Hz, the frontal and
  // sphenoid ones near 1-1.5 kHz; without them the line's n carried 1-2 kHz
  // only 17 dB under its low band, the readers' 27-45, and "known" was "whole").
  nasalSinuses(1.0f, 1.0f, 1.0f, true);
  ntreeInit();
  velumK_ = static_cast<int>(0.55f * oral_.sections());
#if defined(__SSE__)
  _mm_setcsr(_mm_getcsr() | 0x8040);  // flush denormals to zero: silence decays into them and the loops crawl
#endif
  // The trachea (+ flaring bronchi when LINE_SUB_RES is active): 32 sections from lungs to glottis.
  sub_.init(kSubRes ? 18.0f : 12.0f, fs, 32);
  sub_.setSubglottal(true);
  setSubglottalGeom(false);
  pSub_ = 0;
  // 4th-order Butterworth at 18 kHz at the substep rate before the 4:1
  // decimation (one pole at 16 kHz let 24-96 kHz fold back nearly flat).
  // Keep the transition below output Nyquist at lower sample rates.
  const float aaHz = std::min(18000.0f, 0.375f * fs);
  aa1_.set(aaHz, TransmissionLine::kSubsteps * fs, 0.5412f);
  aa2_.set(aaHz, TransmissionLine::kSubsteps * fs, 1.3066f);
  aa1_.reset();
  aa2_.reset();
  // The walls' sound passes through the cheeks and the neck, which pass only
  // the low frequencies. Unfiltered, b's voice bar under a strong expansion
  // had its 2-8 kHz only 6 dB under the whole band (the readers': 35-45 dB under)
  // (2026-11-04; 0: off).
  // Limit the wall path alone. Rapid constriction motion otherwise radiates
  // the 12 kHz geometry update rate through the tissue (v into g in "of God").
  static const float kWallRadLp = param("LINE_WALL_RAD_LP", 6000.0f);
  wallLpHz_ = kWallRadLp;
  if (wallLpHz_ > 0) wallLp_.set(wallLpHz_, TransmissionLine::kSubsteps * fs, 0.7071f);
  wallLp_.reset();
  uAcc_ = prevMean_ = 0;
  subCount_ = 0;
  // Clear transient filter, expansion, coupling, and noise-gate states so re-init() starts clean.
  expV_ = expU_ = expOn_ = expOff_ = expPs_ = expTail_ = 0;
  expWasOn_ = false;
  softNow_ = softTarget_ = closureSoft_;
  expPos_ = -1.0f;
  hissFillNow_ = hissFill_;
  fricReMulNow_ = fricReMul_;
  expandShare_ = expandPc_ = expandLast_ = 0;
  lpNoise_ = lpNoise2_ = lpNoiseG_ = lpNoiseG2_ = noiseHp1_ = noiseHp2_ = aspHpState_ = 0;
  for (float& s : aspHpMore_) s = 0;
  for (float& s : stG_) s = 0;
  for (float& s : stF_) s = 0;
  stLogFcG_ = stLogFcF_ = 0;
  reLp_ = reMean_ = softMin_ = softHoldRe_ = 0;
  softRe_[0] = softRe_[1] = softEnv_[0] = softEnv_[1] = 0;
  softHoldA_ = softA_ = -1.0f;
  reA_ = 0; reK_ = softK_ = -1;
  nasKf_ = nasKfT_ = -1.0f; nasKStep_ = nasKw_ = 0; nasK0_ = 0;
  lipCapLn_ = 2.0794415f;
  noiseK_ = lastNoiseK_ = moveFromK_ = -1; moveW_ = 0;
  auto alphaHz = [&](float hz) {
    return static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * static_cast<double>(hz) * dt_));
  };
  obsHpA_ = alphaHz(3500.0f);
  nasValveKL_ = std::clamp(static_cast<int>(10.2f * nasalScale_ * nasal_.invDx()), 1, nasal_.sections() - 2);
  nasValveKR_ = nasSplit_ ? std::clamp(static_cast<int>((10.2f * nasalScale_ - (nasKb_ + 1) * nasal_.dx()) * nasal_.invDx()), 1, nasR_.sections() - 2) : -1;
  auto alphaMs = [&](float ms) {
    return static_cast<float>(-std::expm1(-static_cast<double>(dt_) * 1000.0 / static_cast<double>(ms)));
  };
  {
    static const float hp = param("LINE_ASP_HP", 0.0f);
    aspHpA_ = aspHpBaseA_ = hp > 0 ? alphaHz(hp) : 0.0f;
    static const float nhp = param("LINE_NOISE_HP", 1500.0f);  // the turbulence noise's high-pass corner (Hz; 0: none; 1500 on 2026-11-04, Jyrki: the s's 0.5-2 kHz bands 4-8 dB toward the readers')
    noiseHpA_ = nhp > 0 ? alphaHz(nhp) : 0.0f;
  }
  static const float kNoiseLp = param("LINE_NOISE_LP", 5000.0f);
  aaNoise_ = alphaHz(kNoiseLp);  // the readers' s peaks at 8-12 kHz (goog "house"); at 5.5 kHz the line's s had its energy at 4-6 kHz
  aaNoiseDef_ = aaNoise_;
  out_ = uNasal_ = an_ = 0;
  anT_ = -1, anStep_ = 0, subSinceShape_ = 0;
  winMinOld_ = 1e30f; winSumOld_ = 0; winI_ = 0; winN_ = 0; winFilled_ = 0;
  {
    static const float kNoiseReMs = param("LINE_NOISE_RE_MS", 10.0f);
    static const float kReEnvMs = param("LINE_NOISE_RE_ENV_MS", 3.998969f);
    static const float kVReEnvMs = param("LINE_V_RE_ENV_MS", 4.0f);
    static const float kSoft = param("LINE_NOISE_SOFT", 1.0f);
    reK0_ = kNoiseReMs > 0 ? alphaMs(kNoiseReMs) : 0.0f;
    const float envMs = kReEnvMs > 0 ? kReEnvMs : kVReEnvMs;
    reEnvK_ = envMs > 0 ? alphaMs(envMs) : 0.0f;
    if (kSoft > 0) {
      static const float kSoftReMs = param("LINE_NOISE_SOFT_RE_MS", 2.0f), kSoftAttMs = param("LINE_NOISE_SOFT_ATT_MS", 1.0f),
                         kSoftRelAttMs = param("LINE_NOISE_SOFT_REL_ATT_MS", 3.0f), kSoftDecMs = param("LINE_NOISE_SOFT_DEC_MS", 10.0f),
                         kSoftTroughMs = param("LINE_NOISE_SOFT_TROUGH_MS", 8.0f), kSoftWinMs = param("LINE_NOISE_SOFT_WIN_MS", 0.0f);
      softReK_ = alphaMs(kSoftReMs);
      softAttK_ = alphaMs(kSoftAttMs);
      softRelAttK_ = alphaMs(kSoftRelAttMs);
      softDecK_ = alphaMs(kSoftDecMs);
      softTroughUp_ = alphaMs(kSoftTroughMs);
      winBlk_ = std::max(1, static_cast<int>(std::lround(0.001f / dt_)));
      winNb_ = kSoftWinMs > 0 ? std::clamp(static_cast<int>(std::lround(kSoftWinMs)), 1, 31) : 1;
    }
  }
}

void VocalTractLine::setNoiseLp(float hz, bool asDefault) {
  if (hz <= 0) { aaNoise_ = aaNoiseDef_; return; }
  aaNoise_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * static_cast<double>(hz) * dt_));
  if (asDefault) aaNoiseDef_ = aaNoise_;
}

void VocalTractLine::setShape(const TractShape& shape, float x, float ac, float an) {
  setShapeAreas(shape.sections(oral_.sections()), shape.length, x, ac, an);
}

void VocalTractLine::setShapeAreas(std::vector<float> a, float length, float x, float ac, float an) {
  // The length is the speaker's, 15.5-19.5 cm: a vowel's shape may not stretch
  // the tract (the ɪ search took it to 23 cm to lower every formant,
  // 2026-11-02). (Re-initialising the line here wiped its state every
  // update, 2026-11-01.)
  // Allow shapes up to 20.0 cm (male /u/ is 19.86 cm) without silently clipping after sampling.
  const float shapeLength = std::clamp(length + closureExtra_, 12.5f, 20.0f);
  // LINE_LEN_GLIDE (1 since 2026-12-24; 0: off, as before): the section length glides over the 16 substeps to the next call instead of
  // stepping every 4th sample. Every coefficient of the line, and the walls' radiating surface, stepped with it: bursts
  // of a pure 12 kHz tone, 15-65 ms long, inside voiceless stops and f while the length moves (ref/ping/tools/tonal.py
  // on the Kennedy text: female 21 lone tones per minute at 12 kHz, 0.7 with the glide; male 3.0 -> 1.3; after LINE_VELUM_GLIDE only
  // faint ones were left, 9 dB over their surroundings: female 22 in 3 minutes, male 10-13, none with the glide).
  static const bool kLenGlide = param("LINE_LEN_GLIDE", 1.0f) > 0;
  oral_.setLength(shapeLength, kLenGlide);
  if (piriformOn_ && piriformAtCm_ > 0.0f) {
    oral_.moveSinus(kPiriformSlot, std::max(1, std::min(oral_.sections() - 2, static_cast<int>(piriformAtCm_ / oral_.dx()))));
    if (piriformTwo_) oral_.moveSinus(kPiriform2Slot, std::max(1, std::min(oral_.sections() - 2, static_cast<int>(piriformAtCm_ / oral_.dx()))));
  }
  noiseK_ = -1;
  // The constriction: a cosine^2 hump in log area down to ac, 1 cm wide each
  // way, at x. Its depth fades in as ac falls from 1.0 to 0.7 cm^2 (switched
  // on at 1.0 it stepped the area 3:1 at every consonant onset, review
  // 2026-11-01); the noise goes in just downstream of its centre.
  // The tongue (or lips) leave a constriction slowly: the hump's depth
  // follows the opening at once when closing, but releases with a time
  // constant of kHumpReleaseMs, so the formants glide from the stop's locus
  // into the vowel over tens of milliseconds. Tied to the opening alone the
  // hump vanished within the release and b, d, g, p all started the vowel
  // at its own F2: no place cue, "abolish" heard as "adolish" (2026-11-03).
  // (the depth alone did nothing: the hump's area target is the opening
  // itself, so once the opening passed 1 cm^2 the hump was gone whatever its
  // depth. The constriction's own area, humpAc_, closes at once, opens fast
  // to kHumpFastTo, the acoustic release, and from there slowly.)
  const float step = 4.0f / (fs_ * 0.001f);  // this is called every 4th sample: ms per call
  // LINE_LIP_CAP_GLIDE_MS (0: at once; 2026-11-23; 10 since 2026-11-25): the rounding comes and goes over this long (in log area). At once,
  // the lips of a sh went 1.5 -> 5.7 cm^2 in one step where it met an n, under the hiss: a 4 ms full-band click.
  // Keep gliding even when depth == 0 (vowels) so lipCapLn_ does not stay frozen until the next consonant.
  static const float kLipGlideMs = param("LINE_LIP_CAP_GLIDE_MS", 10.0f);
  float lipCap = lipCap_;
  if (kLipGlideMs > 0) {
    // Open ceiling 20 cm^2 (above every vowel's aLip, including 16 cm^2 /a/) prevents a
    // discontinuous jump when lipCapLn_ crosses back to open.
    const float target = std::log(lipCap_ > 0 ? lipCap_ : 20.0f);
    lipCapLn_ += (target - lipCapLn_) * std::min(1.0f, step / kLipGlideMs);
    lipCap = lipCapLn_ < 2.98f ? std::exp(lipCapLn_) : -1.0f;  // (ln 20 = 2.996: open)
  }
  auto applyLipCap = [&](float roundWeight) {
    if (lipCap <= 0.0f || roundWeight <= 0.0f) return;
    // Scale lip rounding extent proportionally with speaker tract length and taper smoothly
    // over its inner 0.5 cm so there is no brick-wall Borda-Carnot step inside the front cavity.
    const float capLen = std::clamp(1.5f * (shapeLength / 17.5f), 1.0f, 1.8f);
    const float xStart = shapeLength - capLen - 0.25f;
    const float lnC = std::log(lipCap);
    for (int k = 0; k < oral_.sections(); ++k) {
      const float xk = (k + 0.5f) * oral_.dx();
      if (xk <= xStart) continue;
      const float t = std::clamp((xk - xStart) * 2.0f, 0.0f, 1.0f);  // smoothstep over 0.5 cm
      const float w = t * t * (3.0f - 2.0f * t) * roundWeight;
      const float lnA = std::log(a[k]);
      if (lnC < lnA) a[k] = std::exp(lnA + (lnC - lnA) * w);
    }
  };
  static const float kPostChHw = param("LINE_POST_CH_HW", 0.0f), kPostChFlat = param("LINE_POST_CH_FLAT", 0.55f);
  static const float kPostHwRef = param("LINE_POST_HW", 4.059699f);
  auto applyHump = [&](float cx, float acH, float depth, float hwIn, float normIn, float* outXc, float* outHw) {
    const float acEff = std::max(acH, kClosureMin);
    const float xc = cx * shapeLength;
    const float postW = kPostChHw > 0 && kPostHwRef > 1.0f ? std::clamp((hwIn - 1.0f) / (kPostHwRef - 1.0f), 0.0f, 1.0f) : 0.0f;
    const float hwEff = postW > 0 ? 1.0f + postW * (kPostChHw - 1.0f) : hwIn, flatEff = postW * kPostChFlat;
    float gNorm = 1.0f;  // LINE_HUMP_NORM: 1 / (the largest sampled cos)^k
    const float humpNorm = normIn >= 0 ? normIn : kHumpNorm;
    if (humpNorm > 0) {
      float dmin = std::fabs((std::floor(xc / oral_.dx()) + 0.5f) * oral_.dx() - xc) / hwEff;
      if (flatEff > 0) dmin = std::max(0.0f, dmin - flatEff) / (1.0f - flatEff);
      const float gmax = std::cos(0.5f * kPiL * std::min(dmin, 1.0f));
      if (gmax > 1e-3f) gNorm = std::pow(gmax, -humpNorm);
    }
    const float lnC = std::log(acEff);
    for (int k = 0; k < oral_.sections(); ++k) {
      float d = ((k + 0.5f) * oral_.dx() - xc) / hwEff;
      if (std::fabs(d) >= 1.0f) continue;
      if (flatEff > 0) d = std::max(0.0f, std::fabs(d) - flatEff) / (1.0f - flatEff);
      const float g = humpNorm > 0 ? std::min(1.0f, std::cos(0.5f * kPiL * d) * gNorm) : std::cos(0.5f * kPiL * d);
      const float lnA = std::log(a[k]);
      if (lnC < lnA) a[k] = std::exp(lnA + (lnC - lnA) * g * g * depth);
    }
    *outXc = xc;
    *outHw = hwEff;
  };
  static const bool kMultiConstr = paramFlag("LINE_MULTI_CONSTR", false);
  // Pre-constriction oral & lip areas for lip-rounding tracking (teeth & labial vestibule).
  const int nSec = oral_.sections();
  // Laryngeal Ventricle of Morgagni (expansion ~0.48 cm * tractScale_ above glottis) +
  // False / Ventricular Vocal Folds (constriction ~0.95 cm * tractScale_ above glottis).
  // Uses exact analytical cell-averaging and leaves section 0 nearly unperturbed so glottal FSI stays stable.
  if (kVentricle && static_cast<int>(a.size()) >= nSec && nSec >= 8) {
    const double sL = static_cast<double>(tractScale_);
    const double dxD = static_cast<double>(oral_.dx());
    const double xVent = 0.48 * sL, wVent = 0.28 * sL;
    const double xFalse = 0.95 * sL, wFalse = 0.30 * sL;
    const float ffMul = 0.72f * (1.0f - 0.38f * falseFoldConstr_);
    const float lnVent = std::log(1.40f);
    const float lnFalse = std::log(ffMul);
    const int kMaxLar = std::min(nSec - 2, static_cast<int>(std::ceil((xFalse + wFalse) / dxD)) + 1);
    for (int k = 0; k < kMaxLar; ++k) {
      const float wv = cellAvgCos2(k * dxD, (k + 1) * dxD, xVent, wVent);
      const float wf = cellAvgCos2(k * dxD, (k + 1) * dxD, xFalse, wFalse);
      if (wv > 0.0f || wf > 0.0f) {
        const float aOrig = a[k];
        float aNew = std::exp(std::log(std::max(aOrig, kClosureMin)) + lnVent * wv + lnFalse * wf);
        if (wv > 0.0f && wf == 0.0f) aNew = std::min(aNew, std::max(aOrig, 2.6f));
        if (wf > 0.0f) aNew = std::max(aNew, std::min(aOrig, 0.18f));
        a[k] = aNew;
      }
    }
  }
  float aOrEff = 3.0f, aLipEff = 3.0f;
  if (static_cast<int>(a.size()) >= nSec && nSec >= 4) {
    const int kLo = static_cast<int>(0.76f * nSec), kHi = static_cast<int>(0.87f * nSec);
    float sumOr = 0.0f;
    for (int k = kLo; k < kHi; ++k) sumOr += a[k];
    aOrEff = sumOr / static_cast<float>(std::max(1, kHi - kLo));
    aLipEff = 0.5f * (a[nSec - 2] + a[nSec - 1]);
    if (lipCap > 0.0f) aLipEff = std::min(aLipEff, lipCap);
    const float rTarget = sstep(0.65f, 0.25f, aLipEff / std::max(aOrEff, 0.5f)) * (1.0f - sstep(2.2f, 4.5f, aLipEff));
    if (!teethInit_) {
      rRound_ = rTarget;
      teethInit_ = true;
    } else {
      rRound_ += (rTarget - rRound_) * std::min(1.0f, step / 18.0f);
    }
  }
  auto applyTeeth = [&](float wAnt, float wSib) {
    if (!kTeeth || static_cast<int>(a.size()) < nSec || nSec < 4) {
      teethObsK_ = -1;
      teethObsOn_ = 0.0f;
      return;
    }
    const float dTeethOn = 1.0f - std::clamp(wAnt, 0.0f, 1.0f);
    const float aFront = std::sqrt(std::max(aOrEff * aLipEff, 0.01f));
    const float aTeethV = std::clamp(0.60f * aFront + 0.50f, 1.15f, 5.50f);
    const float aTeethRaw = aTeethV * (1.0f - 0.40f * wSib) + 0.40f * wSib * 0.95f;
    const float rCap = 2.2f + 0.8f * wSib;
    const float aTeethEff = std::max(aTeethRaw, aFront / rCap);
    // Rigid dental arch sits 1.10..1.55 cm (x tractScale_) behind lips, never touching lip cells n-2, n-1.
    const double xT = static_cast<double>(shapeLength) - static_cast<double>((1.10f + 0.45f * rRound_) * tractScale_);
    const double wT = static_cast<double>(kTeethHw * tractScale_);
    const double dxD = static_cast<double>(oral_.dx());
    const float lnAt = std::log(std::max(aTeethEff, kClosureMin));
    for (int k = 0; k < nSec - 2; ++k) {
      const float wk = cellAvgCos2(k * dxD, (k + 1) * dxD, xT, wT) * dTeethOn;
      if (wk > 0.0f) {
        const float lnA = std::log(std::max(a[k], kClosureMin));
        if (lnAt < lnA) a[k] = std::exp(lnA + (lnAt - lnA) * wk);
      }
    }
    // Fractional-split Karal diffraction series inertance across (k0, k0 + 1), glided over kGlide substeps.
    const float kF = std::clamp(static_cast<float>(xT / dxD), 1.0f, static_cast<float>(nSec - 3));
    const int k0 = static_cast<int>(std::floor(kF));
    const float frac = kF - static_cast<float>(k0);
    const float aBack = std::max(aOrEff, aTeethEff);
    const float aFrnt = std::max(aLipEff, aTeethEff);
    const float alphaB = std::sqrt(std::clamp(aTeethEff / aBack, 0.0f, 1.0f));
    const float alphaF = std::sqrt(std::clamp(aTeethEff / aFrnt, 0.0f, 1.0f));
    const float rT = std::sqrt(aTeethEff / kPiL);
    const float deltaTot = (8.0f / (3.0f * kPiL)) * rT * (karalH(alphaB) + karalH(alphaF));
    const float lTot = kTeethKaral * dTeethOn * deltaTot / std::max(aTeethEff, 0.05f);
    oral_.setTeethInertance(k0, (1.0f - frac) * lTot, frac * lTot, true);
    teethObsK_ = std::min(nSec - 2, k0 + 1);
    teethObsOn_ = dTeethOn;
  };
  float wAntTeeth = 0.0f;
  if (kMultiConstr) {
    // 0.73 keeps fronted /k/ (LINE_K_X_FRONT = 0.72) in the dorsal channel.
    static const float kDorsalMax = paramPhys("LINE_MULTI_CONSTR_DORSAL_MAX", 0.73f, 0.50f, 0.80f);
    static const float kLabialMin = paramPhys("LINE_MULTI_CONSTR_LABIAL_MIN", 0.94f, 0.88f, 0.99f);
    const int act = x < 0 ? -1 : x >= kLabialMin ? 2 : x >= kDorsalMax ? 1 : 0;
    const bool switched = act >= 0 && act != prevMultiAct_;
    prevMultiAct_ = act;
    float minAc = 2.0f;
    float wSibTeeth = 0.0f;
    for (int c = 0; c < 3; ++c) {
      ArticChannel& ch = artics_[c];
      const float targetAc = c == act ? ac : 2.0f;
      if (c == act) {
        ch.x = x;
        ch.hw = humpHw_;
        ch.soft = closureSoft_;
        ch.norm = humpNorm_;
      }
      if (targetAc <= ch.ac) {
        // When switching into a new articulator zone, glide downward smoothly instead of slamming
        // to the previous consonant's scalar ac in a single 0.083 ms frame.
        if (c == act && switched && ch.ac - targetAc > 0.3f) {
          ch.ac += (targetAc - ch.ac) * std::min(1.0f, step / 2.5f);
        } else {
          ch.ac = targetAc;
        }
      } else if (ch.ac < kHumpFastTo) ch.ac += (std::min(targetAc, kHumpFastTo) - ch.ac) * std::min(1.0f, step / 6.0f);
      else ch.ac += (targetAc - ch.ac) * std::min(1.0f, step / kHumpReleaseMs);
      if (c != act && ch.ac >= 1.999f) ch.x = -1.0f;
      if (ch.x >= 0) {
        minAc = std::min(minAc, ch.ac);
        wAntTeeth = std::max(wAntTeeth, sstep(0.92f, 0.945f, ch.x) * (1.0f - sstep(0.15f, 0.50f, ch.ac)));
        wSibTeeth = std::max(wSibTeeth, sstep(kSibTeethX0, kSibTeethX1, ch.x) * (1.0f - sstep(0.915f, 0.94f, ch.x)) *
                                            (1.0f - sstep(0.08f, 0.25f, ch.ac)) * (1.0f - 0.7f * rRound_));
      }
    }
    humpAc_ = minAc;
    applyTeeth(wAntTeeth, wSibTeeth);
    oral_.setSectionLoss(0, 0, 1.0f);
    float bestAc = 1e9f, bestXc = 0.0f, bestHw = 1.0f, maxDepth = 0.0f;
    for (int c = 0; c < 3; ++c) {
      const ArticChannel& ch = artics_[c];
      if (ch.x < 0) continue;
      const float depth = 1.0f - std::clamp((ch.ac - 0.7f) / 0.3f, 0.0f, 1.0f);
      if (depth <= 0.0f) continue;
      float xc = 0.0f, hwEff = 1.0f;
      applyHump(ch.x, ch.ac, depth, ch.hw, ch.norm, &xc, &hwEff);
      const int k0 = std::max(1, static_cast<int>((xc - hwEff) / oral_.dx()));
      const int k1 = std::min(oral_.sections(), static_cast<int>((xc + hwEff) / oral_.dx()) + 1);
      oral_.addSectionLoss(k0, k1, depth > 0.5f ? ch.soft : 1.0f);
      maxDepth = std::max(maxDepth, depth);
      if (ch.ac < bestAc) {
        bestAc = ch.ac;
        bestXc = xc;
        bestHw = hwEff;
      }
    }
    // Apply lipCap via its own smooth log-area glide even as consonant depth fades into a vowel.
    if (lipCap > 0.0f) applyLipCap(lipCap_ > 0.0f ? std::max(maxDepth, 0.25f) : 1.0f);
    if (maxDepth > 0.0f) {
      noiseK_ = std::min(oral_.sections() - 2, static_cast<int>((bestXc + kNoiseDx + bestHw) / oral_.dx()));
      noiseKc_ = std::min(oral_.sections() - 1, static_cast<int>(bestXc / oral_.dx()));
    }
  } else {
    if (ac <= humpAc_) humpAc_ = ac;
    else if (humpAc_ < kHumpFastTo) humpAc_ += (std::min(ac, kHumpFastTo) - humpAc_) * std::min(1.0f, step / 6.0f);
    else humpAc_ += (ac - humpAc_) * std::min(1.0f, step / kHumpReleaseMs);
    const float acH = humpAc_;
    const float depth = 1.0f - std::clamp((acH - 0.7f) / 0.3f, 0.0f, 1.0f);
    wAntTeeth = x >= 0.0f ? sstep(0.92f, 0.945f, x) * (1.0f - sstep(0.15f, 0.50f, acH)) : 0.0f;
    const float wSibTeeth = x >= 0.0f ? sstep(kSibTeethX0, kSibTeethX1, x) * (1.0f - sstep(0.915f, 0.94f, x)) *
                                            (1.0f - sstep(0.08f, 0.25f, acH)) * (1.0f - 0.7f * rRound_)
                                      : 0.0f;
    applyTeeth(wAntTeeth, wSibTeeth);
    if (x >= 0 && depth > 0) {
      float xc = 0.0f, hwEff = 1.0f;
      applyHump(x, acH, depth, humpHw_, humpNorm_, &xc, &hwEff);
      // The turbulence source sits where the jet leaves the constriction and
      // meets the wide section again (~1.2 cm past the centre): a dipole at a
      // tiny-area interface moves almost no flow (cU ~ A), downstream it does.
      // The Reynolds number is the constriction's own (flow through its centre).
      // A soft closure: the hump's sections lose closureSoft_ times more.
      {
        const int k0 = std::max(1, static_cast<int>((xc - hwEff) / oral_.dx()));
        const int k1 = std::min(oral_.sections(), static_cast<int>((xc + hwEff) / oral_.dx()) + 1);
        // LINE_SOFT_GLIDE_MS (0: off): the softness glides over this when it changes on a constriction that is already
        // narrow (b d g straight after p t k or after a pause). Stepped there, the leak through the 0.002 cm^2 seal under
        // the lungs' pressure fell 4.9 -> 3.8 cm^3/s within 0.1 ms, a tick in the closure's silence ("cannot do",
        // "not because"). On a wide hump it steps as before.
        static const float kSoftGlideMs = param("LINE_SOFT_GLIDE_MS", 6.0f);
        if (closureSoft_ != softTarget_) {
          softTarget_ = closureSoft_;
          if (!(kSoftGlideMs > 0 && humpAc_ < 0.3f)) softNow_ = closureSoft_;
        }
        if (softNow_ != softTarget_) {
          softNow_ += (softTarget_ - softNow_) * std::min(1.0f, step / std::max(kSoftGlideMs, 0.01f));
          if (std::fabs(softNow_ - softTarget_) < 0.01f) softNow_ = softTarget_;
        }
        oral_.setSectionLoss(k0, k1, depth > 0.5f ? softNow_ : 1.0f);
      }
      noiseK_ = std::min(oral_.sections() - 2, static_cast<int>((xc + kNoiseDx + hwEff) / oral_.dx()));  // (-1: at the last interface, the lip load took the drive: "votes" lost its s)
      noiseKc_ = std::min(oral_.sections() - 1, static_cast<int>(xc / oral_.dx()));
    }
    if (lipCap > 0.0f) applyLipCap(lipCap_ > 0.0f && x >= 0 ? std::max(depth, 0.25f) : 1.0f);
    if (!(x >= 0 && depth > 0)) oral_.setSectionLoss(0, 0, 1.0f);
  }
  oral_.setAreas(a);
  if (kVestibule && static_cast<int>(a.size()) >= nSec && nSec >= 4) {
    // Labial/buccal vestibule coupled at fixed section n-3 (downstream of dental arch, behind bilabial seal).
    // Obliterated during anterior labiodental/bilabial closure (1 - wAntTeeth) and scaled by local airway area
    // so the side branch never shunts tight rounded vowels (/y/) or narrow labial fricatives (/f/).
    const int kVest = nSec - 3;
    const float vVest = tractScale_ * (0.45f + 0.55f * rRound_);
    const float fVest = std::min(6800.0f, (5800.0f - 1100.0f * rRound_) / tractScale_);
    const float aVest = a[kVest];
    const float phiOpen = (1.0f - std::clamp(wAntTeeth, 0.0f, 1.0f)) * sstep(0.03f, 0.25f, aVest) * std::min(1.0f, aVest / 1.5f);
    oral_.retuneSinusChoked(kVestibuleSlot, kVest, vVest, fVest, kVestibuleQ, phiOpen);
    vestibuleOn_ = true;
    oralSinus_ = true;
  }
  // The valleculae: the pockets between the tongue's root and the epiglottis, LINE_VALLEC_AT cm above the folds (x the voice's length).
  // LINE_VALLEC_V (cm^3, both; 0: none) at a pharynx of 3 cm^2 there; a tongue root further forward opens them, further back shuts them.
  static const float kValV = param("LINE_VALLEC_V", 1.0f), kValHz = param("LINE_VALLEC_HZ", 6200.0f), kValQ = param("LINE_VALLEC_Q", 5.0f), kValAt = param("LINE_VALLEC_AT", 4.2f);
  if (kValV > 0 && static_cast<int>(a.size()) >= nSec && nSec >= 8) {
    const float at = kValAt * tractScale_ / oral_.dx();
    const int kVal = std::clamp(static_cast<int>(at), 1, nSec - 4);
    const float aRoot = (a[kVal - 1] + a[kVal] + a[kVal + 1]) * (1.0f / 3.0f);
    const float lnT = std::clamp(0.7f * std::log(std::max(aRoot, 0.01f) * (1.0f / 3.0f)), -1.6f, 0.7f);
    valleculaLn_ = valleculaOn_ ? valleculaLn_ + (lnT - valleculaLn_) * std::min(1.0f, step / 15.0f) : lnT;
    const float v = kValV * tractScale_ * tractScale_ * tractScale_ * std::exp(valleculaLn_);
    oral_.retuneSinusChoked(kValleculaSlot, kVal, v, kValHz / tractScale_, kValQ, sstep(0.1f, 0.6f, aRoot));
    if (valleculaOn_) oral_.moveSinus(kValleculaSlot, kVal);
    valleculaOn_ = true;
    oralSinus_ = true;
  }
  // Smooth articulatory envelopes for supralingual lateral (/l/) and sublingual rhotic (/r, er/) side branches.
  const float sideK = std::min(1.0f, step / 14.0f);
  lateralEnv_ += (lateralTarget_ - lateralEnv_) * sideK;
  if (lateralTarget_ == 0.0f && lateralEnv_ < 1e-4f) lateralEnv_ = 0.0f;
  sublingualEnv_ += (sublingualTarget_ - sublingualEnv_) * sideK;
  if (sublingualTarget_ == 0.0f && sublingualEnv_ < 1e-4f) sublingualEnv_ = 0.0f;
  if (kLateralPocket && static_cast<int>(a.size()) >= nSec && nSec >= 8 && (lateralEnv_ > 0.0f || lateralOn_)) {
    // Supralingual dead-end pocket behind alveolar tip contact on /l, ʎ, ɬ/ (~2.75 kHz male / 3.27 kHz female zero).
    const int kLat = std::clamp(static_cast<int>(0.84f * nSec), 1, nSec - 4);
    const float vLat = 1.4f * tractScale_;
    const float fLat = std::min(5500.0f, 2750.0f / tractScale_);
    const float phiLat = lateralEnv_ * sstep(0.03f, 0.25f, a[kLat]);
    oral_.retuneSinusChoked(kLateralSlot, kLat, vLat, fLat, 3.2f, phiLat);
    lateralOn_ = true;
    oralSinus_ = true;
  }
  if (kSublingual && static_cast<int>(a.size()) >= nSec && nSec >= 8 && (sublingualEnv_ > 0.0f || sublingualOn_)) {
    // Sublingual dead-end pocket beneath curled/bunched tongue blade on /ɹ, ɝ/ (~3.05 kHz male / 3.63 kHz female zero,
    // lowering F3 cleanly while creating rhotic F3-F4 separation).
    const int kSub = std::clamp(static_cast<int>(0.88f * nSec), 1, nSec - 4);
    const float vSub = 0.95f * tractScale_;
    const float fSub = std::min(5800.0f, 3050.0f / tractScale_);
    const float phiSub = sublingualEnv_ * sstep(0.03f, 0.25f, a[kSub]);
    oral_.retuneSinusChoked(kSublingualSlot, kSub, vSub, fSub, 2.2f, phiSub);
    sublingualOn_ = true;
    oralSinus_ = true;
  }
  velumK_ = std::min(oral_.sections() - 2, static_cast<int>(0.55f * oral_.sections()));
  // The port's area: never shut by a switch, the orifice loss closes it. It glides to the new value over the substeps
  // until the next call (LINE_VELUM_GLIDE 1; 0: a step at each call, as before 2026-12-11). Stepped every 4th sample,
  // a closing port (whose loss grows as 1 / an^2) modulated the nasal flow at 12 kHz: in the female "and today" the
  // velum's last 3 ms put 6x the energy above 8 kHz into the d's first pulse, the closure's largest sample step (0.24),
  // and where the pulse fell against the closing moved it from 0.08 to 0.30 with any timing change.
  static const bool kVelumGlide = param("LINE_VELUM_GLIDE", 1.0f) != 0;
  const float anT = std::max(an * kVelumScale, 1e-3f);
  if (kVelumGlide && anT_ >= 0 && subSinceShape_ > 0) {
    anT_ = anT;
    anStep_ = (anT - an_) / static_cast<float>(subSinceShape_);
  } else {
    an_ = anT_ = anT;
    anStep_ = 0;
    velarG_ = dt_ * an_ * (1.0f / TransmissionLine::kRho) * nasal_.invDx();
    velarInv2A2_ = 1.0f / (2.0f * an_ * an_);
  }
  subSinceShape_ = 0;
  static std::atomic<int> calls{0};
  static const bool kShapeTrace = std::getenv("PUHUJA_LINE_TRACE") != nullptr;  // (read once: this runs every 4th sample)
  if (kShapeTrace && (calls.fetch_add(1, std::memory_order_relaxed) % 50) == 0) {
    float mn = 1e9f; int at = 0;
    for (int k = 0; k < oral_.sections(); ++k) if (a[k] < mn) { mn = a[k]; at = k; }
    std::fprintf(stderr, "shape: x %.3f ac %.3f an %.3f  L %.1f  min area %.3f at %d\n", x, ac, an, shapeLength, mn, at);
  }
}

void VocalTractLine::setNoise(float fricGain, float aspGain, float glottalArea) {
  fricGain_ = fricGain;
  aspGain_ = aspGain;
  glotArea_ = std::max(glottalArea, 0.005f);
}

float VocalTractLine::substep(float u0) {
  // The velum port: a short orifice (a slug of air of the port's area and one
  // section's length) with the Bernoulli loss rho u^2 / (2 an^2), implicit.
  // Without the loss the pressurised oral cavity rang through the closing
  // port at 329 Hz (the cowbell on every nasal before a voiceless sound,
  // Jyrki 2026-11-01). The loss grows as 1/an^2, so a closing port shuts
  // itself; no switch.
  ++subSinceShape_;
  if (anStep_ != 0) {  // (LINE_VELUM_GLIDE)
    an_ += anStep_;
    if ((anStep_ > 0) == (an_ >= anT_)) an_ = anT_, anStep_ = 0;
    velarG_ = dt_ * an_ * (1.0f / TransmissionLine::kRho) * nasal_.invDx();
    velarInv2A2_ = 1.0f / (2.0f * an_ * an_);
  }
  {
    const float rho = TransmissionLine::kRho;
    float dp;
    if (nasKf_ >= 0) {  // (NASAL2 agent33: setNasalCoupling)
      const float tgt = nasKfT_ >= 0 ? nasKfT_ * oral_.sections() : static_cast<float>(velumK_);
      nasKf_ = nasKf_ < tgt ? std::min(tgt, nasKf_ + nasKStep_) : std::max(tgt, nasKf_ - nasKStep_);
      nasKf_ = std::clamp(nasKf_, 1.0f, static_cast<float>(oral_.sections() - 2));
      nasK0_ = static_cast<int>(nasKf_);
      nasKw_ = nasKf_ - nasK0_;
      dp = (1.0f - nasKw_) * oral_.pressureAt(nasK0_) + nasKw_ * oral_.pressureAt(nasK0_ + 1) - nasal_.pressureAt(0);
    } else {
      dp = oral_.pressureAt(velumK_) - nasal_.pressureAt(0);
    }
    // Cap velar admittance g within the oral+nasal leapfrog CFL budget so a constriction
    // overlapping velumK_ cannot destabilize the coupled port, and solve Borda-Carnot implicitly.
    const float cPo = nasKf_ >= 0
                          ? (1.0f - nasKw_) * (1.0f - nasKw_) * oral_.cPAt(nasK0_) + nasKw_ * nasKw_ * oral_.cPAt(nasK0_ + 1)
                          : oral_.cPAt(velumK_);
    const float cPSum = cPo + nasal_.cPAt(0);
    const float g = cPSum > 0.0f ? std::min(velarG_, 0.9f / cPSum) : velarG_;
    const float rhs = uNasal_ + g * dp;
    // Borda-Carnot area-expansion factor (1 - A_min / A_max)^2: preserves full 1/an^2
    // self-damping when closing (an -> 1e-3), while removing ~75x excess nonlinear drag when wide open.
    float cVel2 = 1.0f;
    if (kOriAsym) {
      const float aPort = std::max(nasal_.areaAt(0), kClosureMin);
      const float cVel = 1.0f - std::min(an_, aPort) / std::max(an_, aPort);
      cVel2 = cVel * cVel;
    }
    const float beta = g * rho * velarInv2A2_ * cVel2;
    uNasal_ = (2.0f * rhs) / (1.0f + std::sqrt(1.0f + 4.0f * beta * std::fabs(rhs)));
  }
  // Turbulence: a dipole source (a pressure difference across an interface)
  // whose strength follows the dynamic head, (Re^2 - Re_c^2) / Re_c^2, with
  // the noise low-passed at ~5.5 kHz; at the glottis with the folds' own area,
  // at the constriction with the section's. The gains are in dyn/cm^2 of
  // pressure difference per unit of that ratio (independent of the substep).
  const float white = noise();
  lpNoise_ += aaNoise_ * (white - lpNoise_);
  lpNoise2_ += aaNoise_ * (lpNoise_ - lpNoise2_);
  // The noise is made locally by the jet and has no reservoir for slow
  // pressure changes: those are carried by the bulk flow, so the source falls
  // off below the jet's Strouhal frequency (~0.2 U / d: 2-3 kHz for an s or an
  // aspiration). Two one-pole high-passes (Jyrki 2026-11-04).
  float noise = lpNoise2_;
  if (noiseHpA_ > 0) {
    noiseHp1_ += noiseHpA_ * (noise - noiseHp1_);
    noise -= noiseHp1_;
    noiseHp2_ += noiseHpA_ * (noise - noiseHp2_);
    noise -= noiseHp2_;
  }
  const float reC2 = kReynoldsCrit * kReynoldsCrit, invReC2 = 1.0f / reC2;
  // With LINE_NOISE_ST > 0 each jet has its own corner, St U / d, from its
  // speed and its width (the glottis: area / its length; the slit: area / its
  // width), 12 dB/octave below it (the k^4 continuity rise of 3-D turbulence,
  // tools/noise_hp_fit.py), updated every 16 substeps (2026-11-04).
  const bool strouhal = kNoiseSt > 0;
  if (strouhal && (stCount_++ & 15) == 0) {
    // The band of each jet: high-pass at fc, low-pass at kNoiseLpRatio x fc
    // (the 3-D turbulence fit: 2.5-5.6). With only the high-pass under the
    // fixed 5 kHz low-pass, the s's fc ~12 kHz left it no hiss (2026-11-04).
    // The corner smoothed in log frequency over LINE_NOISE_ST_SMOOTH_MS: the
    // glottal jet's speed and width swing with every voicing cycle, and the
    // narrow band swept 200 -> 12000 Hz at the pitch rate, a zip in the voice
    // and a ping or a zonk where a slit opened (Jyrki 2026-11-04: "ringing,
    // zipping, zonking, pinging").
    const float uMax = kNoiseUMax > 0 ? kNoiseUMax * std::sqrt(2.0f * std::max(lungPressure_, 1.0f) / TransmissionLine::kRho) : 0.0f;
    auto alphaOf = [&](float flow, float area, float width, float* lp, float jetD, float jetMix, float slitScale, float lpr, float lpMin, float* logFc, float smoothMs, bool active, float fcMin, float fcMax) {
      float U = std::fabs(flow) / std::max(area, 1e-4f);
      if (uMax > 0) U = std::min(U, uMax);
      // The jet: a fixed thickness (jetMix 1), the slit's own height x slitScale (jetMix 0; the corner then
      // sweeps with the closing gesture, +8..13 of 188 ʃʒʧʤ clips in the word test on 2026-11-08), or a geometric blend.
      const float s = std::max(area / width, 1e-3f) * slitScale;
      const float d = jetD > 0 && jetMix > 0 ? (jetMix >= 1 ? jetD : std::exp(jetMix * std::log(jetD) + (1.0f - jetMix) * std::log(s))) : s;
      float fc = std::clamp(kNoiseSt * U / d, fcMin > 0 ? fcMin : 200.0f, fcMax > 0 ? fcMax : kNoiseFcMax);  // (a jet's own range: ʃ ʒ ʧ ʤ, LINE_POST_FC_MIN/MAX)
      if (smoothMs > 0) {
        const float smoothK = 1.0f - std::exp(-16.0f * dt_ / (0.001f * smoothMs));
        const float target = std::log(fc);
        if (*logFc <= 0 || (kNoiseStSnap > 0 && !active)) *logFc = target;
        *logFc += smoothK * (target - *logFc);
        fc = std::exp(*logFc);
      }
      *lp = 1.0f - std::exp(kM2PiL * std::min(std::max(lpr * fc, lpMin), 40000.0f) * dt_);
      return 1.0f - std::exp(kM2PiL * fc * dt_);
    };
    stAlphaG_ = alphaOf(kAspJet ? jetFlow_ : u0, kAspJet ? jetArea_ : glotArea_, kGlottisLength, &stLpG_, 0, 1, glotSlitScale_, puffLpr_ > 0 ? puffLpr_ : kGlottalLpRatio > 0 ? kGlottalLpRatio : kNoiseLpRatio, kGlottalLpMin, &stLogFcG_,
                        kNoiseStSmoothGMs >= 0 ? kNoiseStSmoothGMs : kNoiseStSmoothMs, aspActive_, 0, 0);
    if (noiseK_ >= 0) stAlphaF_ = alphaOf(oral_.flowAt(noiseKc_), oral_.areaAt(noiseKc_), kSlitWidth, &stLpF_, jetD_, jetMix_, slitScale_, fricLpr_ > 0 ? fricLpr_ : kNoiseLpRatio, 0, &stLogFcF_,
                                         jetSmoothMs_ >= 0 ? jetSmoothMs_ : kNoiseStSmoothFMs >= 0 ? kNoiseStSmoothFMs : kNoiseStSmoothMs, fricActive_, jetFcMin_, jetFcMax_);
  }
  // Each jet's band-limited noise from the shared low-passed white noise.
  // LINE_NOISE_ST_PRELP (2026-11-05): the jets' bands start from the noise
  // under LINE_NOISE_LP (5 kHz, Jyrki's choice of 2026-11-04) instead of the
  // white noise; with the Strouhal bands that low-pass was bypassed and every
  // hiss reached 12+ kHz (Jyrki 2026-11-05: "s, sh, t, z, f, -tion ...
  // excessively bright"). x LINE_NOISE_ST_PRELP_GAIN.
  static const bool stPreLp = param("LINE_NOISE_ST_PRELP", 1.0f) > 0;
  static const float stPreGain = param("LINE_NOISE_ST_PRELP_GAIN", 1.30561384f);
  const float stSrc = stPreLp ? stPreGain * lpNoise2_ : white;
  // ... for the glottal jet too (LINE_NOISE_ST_PRELP_G 1); 0: the glottis keeps
  // the white source (x LINE_NOISE_ST_PRELP_GAIN_G): a t's aspiration is
  // mostly 4-12 kHz (goog "to": 15-20 dB over 0.5-3 kHz); under 5 kHz the
  // tract-filtered low part dominated, a "gr-hu" (Jyrki 2026-11-05).
  static const bool stPreLpG = param("LINE_NOISE_ST_PRELP_G", 1.0f) > 0;
  static const float stGainG = param("LINE_NOISE_ST_PRELP_GAIN_G", 1.0f);
  float stSrcG = stPreLp && !stPreLpG ? stGainG * white : stSrc;
  // The glottis's jet and the constriction's are two flows 0.15 m apart, statistically independent: each has its own random
  // stream, so that their powers add. From one stream the two hisses interfered, a comb over the spectrum (LINE_NOISE_OWN_G 0).
  static const bool ownG = param("LINE_NOISE_OWN_G", 1.0f) > 0;
  if (ownG && aspGain_ > 0) {
    const float whiteG = rngG_.uniform();
    lpNoiseG_ += aaNoise_ * (whiteG - lpNoiseG_);
    lpNoiseG2_ += aaNoise_ * (lpNoiseG_ - lpNoiseG2_);
    stSrcG = !stPreLp ? whiteG : stPreLpG ? stPreGain * lpNoiseG2_ : stGainG * whiteG;
  }
  auto band = [&](float* s, float a, float lp, float src) {  // s: 2 low-pass then 2 high-pass states
    s[0] += lp * (src - s[0]);
    s[1] += lp * (s[0] - s[1]);
    float x = s[1];
    s[2] += a * (x - s[2]); x -= s[2];
    s[3] += a * (x - s[3]); x -= s[3];
    return x;
  };
  const float noiseG = strouhal ? band(stG_, stAlphaG_, stLpG_, stSrcG) : noise;
  const float noiseF = strouhal ? band(stF_, stAlphaF_, stLpF_, stSrc) : noise;
  if (aspGain_ > 0) {
    // LINE_GLOT_RE_SLIT (2026-11-05): the glottis is a slit, Re = 2 rho |u| /
    // (mu L) with L its length, independent of the gap; the round-duct form
    // (gap -> 0: Re -> infinity) made the aspiration grow as the folds closed
    // after a p t k (a crescendo into the vowel; goog's decays). x
    // LINE_GLOT_RE_SLIT as a scale (the threshold is then LINE_RE_CRIT / it).
    static const float reSlit = param("LINE_GLOT_RE_SLIT", 0.0f);
    const float uJet = kAspJet ? jetFlow_ : u0, aJet = kAspJet ? jetArea_ : glotArea_;
    const float re = reSlit > 0 ? reSlit * kReSlitFactor * std::fabs(uJet)
                                : kReRoundFactor * std::fabs(uJet) / std::sqrt(kPiL * aJet);
    // High-passed: the white source drove the open tract's low resonances,
    // so a t's aspiration peaked under 200 Hz (the readers' at 3-5 kHz, 20 dB
    // less below 350 Hz; 2026-11-04).
    // LINE_ASP_HP_POLES (2026-11-05): more one-pole stages. With one (6
    // dB/octave) the tract's F1 still lifted the aspiration's low part to the
    // level of its 2.5-12 kHz hiss after a t ("power to": 0 dB; the reference
    // readings: the hiss 15-22 dB over 0.3-2.5 kHz).
    static const int aspHpPolesBase = static_cast<int>(param("LINE_ASP_HP_POLES", 1.0f));
    const int aspHpPoles = aspHpPolesNow_ > 0 ? aspHpPolesNow_ : aspHpPolesBase;
    float n = noiseG;
    if (aspHpA_ > 0) {
      aspHpState_ += aspHpA_ * (n - aspHpState_);
      n -= aspHpState_;
      for (int k = 1; k < aspHpPoles && k < 4; ++k) {
        aspHpMore_[k] += aspHpA_ * (n - aspHpMore_[k]);
        n -= aspHpMore_[k];
      }
    }
    aspActive_ = re > kReynoldsCrit;
    if (aspActive_) oral_.addFlowDrive(1, aspGain_ * (re * re - reC2) * invReC2 * n);
  } else aspActive_ = false;
  fricActive_ = false;
  // LINE_HISS_FILL_GLIDE_MS, LINE_FRIC_REMUL_GLIDE_MS (0: off, at once): the hiss's boost (a v's: 100 -> 1) and the jet's
  // Reynolds multiplier (a v's 2.33 -> 1) glide to a new setting over this, the boost on a log scale. Both were set in one
  // substep at the phoneme boundary under a noise sample that is seldom zero: at the v|h of "of hope" the drive into the
  // tube went 318 -> 29, a click whose size depends on the noise's value there, so on the seed.
  static const float kHissGlideMs = param("LINE_HISS_FILL_GLIDE_MS", 2.0f), kReMulGlideMs = param("LINE_FRIC_REMUL_GLIDE_MS", 2.0f);
  static const float kHissGlideK = kHissGlideMs > 0 ? 1.0f - std::exp(-dt_ / (0.001f * kHissGlideMs)) : 1.0f;
  static const float kReMulGlideK = kReMulGlideMs > 0 ? 1.0f - std::exp(-dt_ / (0.001f * kReMulGlideMs)) : 1.0f;
  const bool fricOn = noiseK_ >= 0 && fricGain_ > 0;
  if (hissFillNow_ != hissFill_) {
    if (fricOn && kHissGlideMs > 0 && hissFill_ > 0 && hissFillNow_ > 0) hissFillNow_ *= std::exp(kHissGlideK * std::log(hissFill_ / hissFillNow_));
    if (!fricOn || !(kHissGlideMs > 0) || !(std::fabs(hissFillNow_ - hissFill_) > 0.003f * hissFill_)) hissFillNow_ = hissFill_;
  }
  if (fricReMulNow_ != fricReMul_) {
    fricReMulNow_ += (fricReMul_ - fricReMulNow_) * kReMulGlideK;
    if (!fricOn || !(kReMulGlideMs > 0) || !(std::fabs(fricReMulNow_ - fricReMul_) > 0.003f * fricReMul_)) fricReMulNow_ = fricReMul_;
  }
  if (fricOn) {
    const float u = oral_.flowAt(noiseKc_);
    const float a = oral_.areaAt(noiseKc_);
    // (x fricReMul_, LINE_Z_RE_SCALE: a z's jet as if this much faster or wider, so a slit wide enough to keep the folds
    // going still hisses; 1: off, a multiplication by exactly 1)
    float re = fricReMulNow_ * kReRoundFactor * std::fabs(u) / std::sqrt(kPiL * a);
    // (= rho U d / mu with d = 2 sqrt(a / pi); LINE_NOISE_U_MAX caps U at the Bernoulli speed)
    if (kNoiseUMax > 0) re = std::min(re, kReRoundFactor * kNoiseUMax * std::sqrt(2.0f * std::max(lungPressure_, 1.0f) / TransmissionLine::kRho) * std::sqrt(a / kPiL));
    const float reRaw = re;  // (LINE_NOISE_SOFT)
    // Only a fricative-sized slit makes a jet that hisses: the source fades out
    // as the constriction widens past kFricA0..kFricA1 (log scale). The Re^2
    // law alone barely depends on the area at a given flow (Stevens' measured
    // source goes as U^3 / A^2.5), and with the voiced flow through them the
    // approximants' 0.25-0.35 cm^2 constrictions hissed: r +33 dB, w +16,
    // l +13, n +7 dB of 3-8 kHz noise, the "smoosh" (2026-11-03).
    // log(a / (A0 f)) / log(A1 / A0) as (log a - log(A0 f)) x a constant: one log per substep.
    static const float invLogRatio = 1.0f / std::log(kFricA1 / kFricA0);
    if (fricLogA0_ == 0) fricLogA0_ = std::log(kFricA0 * fricFade_);
    const float wide = std::clamp((std::log(a) - fricLogA0_ - slitLogW_) * (slitSpan_ != 1.0f ? invLogRatio * slitSpan_ : invLogRatio), 0.0f, 1.0f);  // (slitLogW_: GAP agent29; slitSpan_: SH agent30)
    const float slit = 1.0f - wide * wide * (3.0f - 2.0f * wide);
    if (kNoiseAreaExp != 0 && (areaCount_++ & 15) == 0) {
      if (kNoiseAreaTarget > 0 && noiseAreaRef_ >= 0) {
        const float ref = std::max(noiseAreaRef_, kNoiseAreaTarget);
        areaGain_ = std::min(1.0f, std::pow(ref / std::max(a, 0.005f), kNoiseAreaExp));
      } else {
        areaGain_ = std::pow(kNoiseAreaRef / std::max(a, 0.005f), kNoiseAreaExp);
      }
    }
    // The jet follows the flow with a lag (LINE_NOISE_RE_MS, 0: none): its Reynolds number low-passed, so a flow surge
    // (the narrowing forming faster than the air column can follow, PUHUJA_ENERGY_TRACE 2026-11-11) does not switch the
    // hiss (~ Re^2) on 30 dB within a few ms.
    static const float kNoiseReMs = param("LINE_NOISE_RE_MS", 10.0f);
    if (kNoiseReMs > 0) {
      // ... except while the constriction opens (a release: p t k bursts must start at once; LINE_NOISE_RE_REL 1,
      // 0: the lag everywhere, which cost ~100 words1000 at 10 ms)
      const float kReK = reKNow_ > 0 ? reKNow_ : reK0_;  // (GAP agent29: setReMs)
      static const bool kReRel = param("LINE_NOISE_RE_REL", 1.0f) > 0;
      const bool opening = kReRel && noiseKc_ == reK_ && a > reA_ * 1.0005f;
      // The lag on Re itself (LINE_NOISE_RE_ENV_MS 0) follows its running minimum: down at once, up over 10 ms, and
      // in a voiced fricative the glottal pulses (4-10 ms) modulate the flow, so it settles on each cycle's trough and
      // the hiss (~ Re^2) is driven by that trough (aero review B1: the ð of "those" lagged Re 444 vs raw 1196 +- 731;
      // 3-10 kHz vs no lag: ʒ -19..-25 dB, ð -5..-20, z -2..-5). LINE_NOISE_RE_ENV_MS > 0: the lag acts on a mean of
      // Re over about a pitch period, and the instantaneous Re is scaled by lagged mean / mean (<= 1): the onset is still
      // smoothed, the voicing's modulation of the noise (real in voiced fricatives) kept. At 4 ms: ʒ +5..+19 dB, ZH lab
      // errors 78 -> 58, V 151 -> 134, Z 62 -> 59, DH 57 -> 58; pclick on the snap list unchanged (2026-11-11).
      static const float kReEnvMs = param("LINE_NOISE_RE_ENV_MS", 3.998969f);
      // (LINE_V_RE_ENV_MS, V agent round F: the envelope through a v alone while LINE_NOISE_RE_ENV_MS is 0; with the
      // global one the female Kennedy passage gained a 17-19 dB click at a z, a t and an s)
      static const float kVReEnvMs = param("LINE_V_RE_ENV_MS", 4.0f);
      if (kReEnvMs > 0 || (fricReSmooth_ > 0 && kVReEnvMs > 0)) {
        reMean_ += (re - reMean_) * reEnvK_;
        reLp_ = opening || (reMean_ < reLp_ && !fricReBoth_) ? reMean_ : reLp_ + (reMean_ - reLp_) * kReK;
        if (reMean_ > 1.0f) re *= std::min(1.0f, reLp_ / reMean_);
        else re = reLp_;  // (no flow to speak of: as without the envelope)
        if (fricReSmooth_ > 0) re += fricReSmooth_ * (std::min(reMean_, reLp_) - re);  // (a v: toward the lagged mean, LINE_V_RE_SMOOTH)
      } else {
        reLp_ = opening || (re < reLp_ && !fricReBoth_) ? re : reLp_ + (re - reLp_) * kReK;  // (and down at once: only the rise lags; both ways for a z, LINE_Z_RE_BOTH)
        re = reLp_;
        reMean_ = re;  // (the v's envelope, LINE_V_RE_ENV_MS, starts from here)
      }
      reA_ = a;
      reK_ = noiseKc_;
    }
    const float rcF = critMulF_ != 1.0f ? kReynoldsCrit * critMulF_ : kReynoldsCrit;  // (GAP agent29: setFricCritMul)
    const float rcF2 = critMulF_ != 1.0f ? rcF * rcF : reC2;
    fricActive_ = re > rcF && slit > 0;
    // LINE_NOISE_SOFT (0: off; 2026-11-22). The hiss as a hard gate was the root of the "tsirps" and "klumbgns" (Jyrki):
    // (Re^2 - Rc^2) on the instantaneous flow is zero under the threshold and steep just over it, so a groove forming
    // switched the hiss on by 30-40 dB within 10 ms (the reference readings: 5-12 dB), off by 38 dB in 5 ms, and in a voiced
    // fricative every glottal pulse crossed the threshold on its own: full-band ticks 45 dB deep (the ð of "which this").
    // With it: the jet's Re is averaged over about a pitch period (two poles of LINE_NOISE_SOFT_RE_MS), the law has a
    // knee instead of a threshold, r^4 / (1 + r^2) with r = Re / Rc (-> r^2 - 1 well over it, a U^4 tail under it), the
    // drive's envelope has two poles of LINE_NOISE_SOFT_ATT_MS up (LINE_NOISE_SOFT_REL_ATT_MS while the constriction
    // opens: a release) and LINE_NOISE_SOFT_DEC_MS down, and the pulses modulate it by (Re / mean)^LINE_NOISE_SOFT_MOD
    // within 1/3..3 only.
    static const float kSoft = param("LINE_NOISE_SOFT", 1.0f);
    float softDrive = 0.0f;
    if (kSoft > 0) {
      static const float kSoftMod = param("LINE_NOISE_SOFT_MOD", 0.5f);
      softRe_[0] += softReK_ * (reRaw - softRe_[0]);
      softRe_[1] += softReK_ * (softRe_[0] - softRe_[1]);
      // LINE_NOISE_SOFT_TROUGH (0..1): the share of the law's Re taken from the pulses' troughs (a running minimum: down at
      // once, up over 15 ms) rather than their mean. A voiceless jet is steady (trough = mean, nothing changes); in a
      // voiced fricative only the steady part of the jet keeps the turbulence up: on the mean alone the ð of "which this"
      // hissed as loud as the ʧ before it.
      static const float kSoftTrough = param("LINE_NOISE_SOFT_TROUGH", 0.7f);
      softMin_ = reRaw < softMin_ ? reRaw : softMin_ + softTroughUp_ * (reRaw - softMin_);
      float reEff = softRe_[1] + kSoftTrough * (std::min(softMin_, softRe_[1]) - softRe_[1]);
      // LINE_NOISE_SOFT_WIN_MS (> 0): the mean and the trough over a true window of this length (1 ms blocks) instead of
      // the poles: a steady jet counts in full once it has lasted the window, where the poles took 30-40 ms and left a
      // silent gap between a vowel and its sh (in the reference readings the hiss is at its level while the voice still fades).
      static const float kSoftWinMs = param("LINE_NOISE_SOFT_WIN_MS", 0.0f);
      if (kSoftWinMs > 0) {
        if (winN_ == 0) { winMin_[winI_] = reRaw; winSum_[winI_] = 0; }
        winMin_[winI_] = std::min(winMin_[winI_], reRaw); winSum_[winI_] += reRaw;
        ++winN_;
        const float mn = std::min(winMin_[winI_], winMinOld_);
        const float mean = (winSum_[winI_] + winSumOld_) / static_cast<float>(winFilled_ * winBlk_ + winN_);
        reEff = mean + kSoftTrough * (std::min(mn, mean) - mean);
        if (winN_ >= winBlk_) {
          winN_ = 0; winI_ = (winI_ + 1) & 31;
          winFilled_ = std::min(winFilled_ + 1, winNb_ - 1);
          float m2 = 1e30f, s2 = 0;
          for (int i = 1; i <= winFilled_; ++i) { m2 = std::min(m2, winMin_[(winI_ - i) & 31]); s2 += winSum_[(winI_ - i) & 31]; }
          winMinOld_ = m2; winSumOld_ = s2;
        }
      }
      const bool opens = noiseKc_ == softK_ && a > softA_ * 1.0005f;
      softA_ = a; softK_ = noiseKc_;
      // LINE_NOISE_SOFT_REL_RAW (0: off): while the constriction opens (a release) the law takes the jet's Re as it is,
      // not its mean: a p t k burst starts with its flow (the full-dictionary gate lost ~840 words to the soft law with the
      // mean: initial t 4.6 %, "Cap" -> tap, "Tucker" -> pucker, "Kate" -> hate).
      static const bool kSoftRelRaw = param("LINE_NOISE_SOFT_REL_RAW", 1.0f) > 0;
      if (kSoftRelRaw && opens) reEff = std::max(reEff, reRaw);
      const float r = reEff / rcF, r2 = r * r;
      static const float kSoftGain = param("LINE_NOISE_SOFT_GAIN", 1.0f);  // (the hiss's level under the new law, x)
      // LINE_NOISE_SOFT_KNEE (1: r^4 / (1 + r^2); n: the same in r^n, a sharper knee: less hiss under the threshold, where
      // an initial r or l got a noise onset: "Rad" -> grad, "Rap" -> crap, "Reads" -> breeds)
      static const float kSoftKnee = param("LINE_NOISE_SOFT_KNEE", 2.0f);
      float target = kSoftGain * slit * fricGain_ * areaGain_ * r2 * r2 / (1.0f + r2);
      if (kSoftKnee != 1.0f) { const float q = kSoftKnee == 2.0f ? r2 * r2 : std::pow(r2, kSoftKnee); target = kSoftGain * slit * fricGain_ * areaGain_ * r2 * q / (1.0f + q); }
      const float k = target > softEnv_[1] ? (opens ? softRelAttK_ : softAttK_) : softDecK_;
      softEnv_[0] += k * (target - softEnv_[0]);
      softEnv_[1] += k * (softEnv_[0] - softEnv_[1]);
      float mod = 1.0f;
      if (kSoftMod > 0 && softRe_[1] > 1.0f) { const float rr = std::clamp(reRaw / softRe_[1], 0.3333f, 3.0f); mod = kSoftMod == 0.5f ? std::sqrt(rr) : std::pow(rr, kSoftMod); }
      softDrive = softEnv_[1] * mod;
      // LINE_NOISE_SOFT_HOLD (1; 0: off): the envelope's tail is only as strong as the jet that is left. While the envelope
      // is fed the constriction's area and the jet's mean Re are noted; while it decays the drive is scaled by
      // (area / noted) (a pressure source put in as a flow: ~ the jet's area; without it the tail went into a tract sealing
      // for the n of "nation" at the full flow drive, +12 dB over the sh itself, 2.7 kHz, 20 ms: Jyrki, "tion ... very
      // strange") and by (Re / noted)^2 (no flow, no turbulence), each at most 1.
      static const bool kSoftHold = param("LINE_NOISE_SOFT_HOLD", 1.0f) > 0;
      static const bool kSoftHoldRaw = param("LINE_NOISE_SOFT_HOLD_RAW", 1.0f) > 0;
      if (kSoftHold) {
        if (target >= 0.7f * softEnv_[1]) { softHoldA_ = a; softHoldRe_ = softRe_[0]; }
        else if (softHoldA_ > 0) {
          const float fa = std::min(1.0f, a / softHoldA_), fr = softHoldRe_ > 1.0f ? std::min(1.0f, (kSoftHoldRaw ? reRaw : softRe_[0]) / softHoldRe_) : 1.0f;
          softDrive *= fa * fr * fr;
        }
      }
      fricActive_ = softDrive > 1e-5f;
    }
    if (riseMul_ > 0 && !fricActive_) riseEnv_ = 0.0f;
    // (SH agent30: setFallLimit) the drive's level tracked; while the limit is on it falls at most fallMul_ per substep
    bool fallOnly = false;
    float fallScale = 1.0f;
    if (fallTrack_) {
      const float target = fricActive_ ? slit * fricGain_ * areaGain_ * (re * re - rcF2) * invReC2 : 0.0f;
      if (fallMul_ > 0) {
        const float lim = fallEnv_ * fallMul_;
        fallEnv_ = target < lim && lim > fallStop_ ? lim : target;
        if (!fricActive_ && fallEnv_ > 0) fricActive_ = fallOnly = true;
        else if (target > 0) fallScale = fallEnv_ / target;
      } else fallEnv_ = target;
    }
    if (fricActive_) {
      float fricEnv = kSoft > 0 ? softDrive : fallOnly ? fallEnv_ : slit * fricGain_ * areaGain_ * (re * re - rcF2) * invReC2;
      if (fallScale != 1.0f && !(kSoft > 0)) fricEnv *= fallScale;
      if (riseMul_ > 0 && !(kSoft > 0)) {  // (GAP agent29: setRiseLimit)
        const float target = slit * fricGain_ * areaGain_ * (re * re - rcF2) * invReC2;
        riseEnv_ = riseEnv_ < 0 || target <= riseEnv_ ? (riseEnv_ < 0 ? target * riseFloor_ : target) : std::min(target, std::max(riseEnv_ * riseMul_, target * riseFloor_));
        if (target > 0) fricEnv *= riseEnv_ / target;
      }
      if (hissDip_ != 1.0f) fricEnv *= hissDip_;
      const float drive = fricEnv * noiseF;
      // When the source moves (a new constriction takes over, "forebears fought"), the old place keeps a share that
      // fades over LINE_NOISE_MOVE_MS (0: the source jumps), so the hiss's colour does not switch in one substep.
      static const float kNoiseMoveMs = param("LINE_NOISE_MOVE_MS", 0.0f);
      if (kNoiseMoveMs > 0) {
        if (lastNoiseK_ >= 0 && noiseK_ != lastNoiseK_) {
          moveFromK_ = lastNoiseK_;
          moveW_ = 1.0f;
        }
        lastNoiseK_ = noiseK_;
        moveW_ *= std::exp(-dt_ * 1000.0f / kNoiseMoveMs);
      }
      const float wOld = kNoiseMoveMs > 0 && moveFromK_ >= 0 ? moveW_ : 0.0f;
      if (kNoiseDipole) {
        // Curle compact dipole aeroacoustic scaling (passband RMS ~ rho U^3 d / c) normalized
        // for tract section spacing dx: addDipoleDrive's dipole moment scales as dx^2, so
        // multiplying by (dx_ref / dx)^2 keeps female shorter tracts matched (+3.3 dB) while
        // preserving male voiceless sibilants and clean low-velocity onset/offset fades.
        const float uCap = std::sqrt(2.0f * std::max(lungPressure_, 1.0f) / TransmissionLine::kRho) * (kNoiseUMax > 0 ? kNoiseUMax : 1.5f);
        const float aClamped = std::max(a, 0.005f);
        const float uJet = std::min(std::fabs(u) / aClamped, uCap);
        const float dxRatio = 0.2734375f / std::max(oral_.dx(), 0.05f);  // 17.5 cm / 64 sections
        const float dxNorm = std::clamp(dxRatio * dxRatio, 0.5f, 2.0f);
        const float curleScale = std::clamp((uJet / 2500.0f) * std::sqrt(0.05f / aClamped), 0.15f, 3.0f);
        const float dipGain = 2.0f * (kNoiseAsPressure > 0 ? kNoiseAsPressure : 1.0f) * curleScale * dxNorm;
        float wObs = 0.0f;
        if (kTeethObstacle && teethObsK_ >= 1 && teethObsOn_ > 0.01f && noiseKc_ >= 0 && noiseKc_ < teethObsK_) {
          // Shadle (1985/1990) incisor-edge obstacle dipole for alveolar/postalveolar jets impinging on teeth.
          const float dGap = static_cast<float>(teethObsK_ - noiseKc_) * oral_.dx();
          wObs = sstep(0.25f, 0.70f, dGap) * (1.0f - sstep(2.6f, 4.2f, dGap)) * teethObsOn_;
        }
        float mainDrive = drive * dipGain * (1.0f - 0.10f * wObs);
        if (hissFillNow_ > 1.0f) {
          const float env = fricEnv * dipGain;
          if (env > 0) mainDrive *= std::max(1.0f, hissFillNow_ / (1.0f + env * (hissFillNow_ - 1.0f) / hissFillMax_));
        }
        // The jet's noise is a force on the air, a pressure difference across the interface; addDipoleDrive moves a volume across
        // it, which is that force's time derivative: 6 dB per octave too bright. A leaky integrator with its corner at
        // LINE_NOISE_FORCE_HZ (0: off) undoes it, with gain 1 at LINE_NOISE_FORCE_REF_HZ. Not for English speech and singing,
        // whose fricatives and bursts are tuned without it (Synth::emit).
        static const float kForceHz = param("LINE_NOISE_FORCE_HZ", 500.0f), kForceRefHz = param("LINE_NOISE_FORCE_REF_HZ", 10000.0f);
        if (noiseForce_ && kForceHz > 0) {
          const float r = kForceRefHz / kForceHz;
          forceInt_ += (1.0f - std::exp(-2.0f * kPiL * kForceHz * dt_)) * (mainDrive * std::sqrt(1.0f + r * r) - forceInt_);
          mainDrive = forceInt_;
        }
        oral_.addDipoleDrive(noiseK_, mainDrive * (1.0f - wOld));
        if (wOld > 0.001f) oral_.addDipoleDrive(moveFromK_, mainDrive * wOld);
        if (wObs > 0.01f) {
          obsHp_ += obsHpA_ * (noiseF - obsHp_);
          const float edgeN = noiseF - obsHp_;
          oral_.addDipoleDrive(teethObsK_, fricEnv * edgeN * dipGain * (0.55f * wObs));
        }
      } else if (kNoiseAsPressure > 0) {
        oral_.addPressureDrive(noiseK_, drive * kNoiseAsPressure * (1.0f - wOld));
        if (wOld > 0.001f) oral_.addPressureDrive(moveFromK_, drive * kNoiseAsPressure * wOld);
      } else {
        oral_.addFlowDrive(noiseK_, drive * (1.0f - wOld));
        if (wOld > 0.001f) oral_.addFlowDrive(moveFromK_, drive * wOld);
      }
    }
    static FILE* ntrace = std::getenv("PUHUJA_NOISE_TRACE") ? std::fopen(std::getenv("PUHUJA_NOISE_TRACE"), "w") : nullptr;
    static std::atomic<long> ncount{0};
    if (ntrace) {
      const long idx = ncount.fetch_add(1, std::memory_order_relaxed);
      if ((idx % 192) == 0) {
        static std::mutex ntraceMu;
        std::lock_guard<std::mutex> lock(ntraceMu);
        std::fprintf(ntrace, "%ld\t%d\t%d\t%.4f\t%.4f\t%.1f\t%.0f\t%.3f\t%.1f", (idx + 1) / 192, noiseKc_, noiseK_, a, oral_.areaAt(noiseK_), u, re,
                     re > kReynoldsCrit ? (re * re - reC2) / reC2 : 0.0f, oral_.areaAt(oral_.sections() - 1));
        for (int k = oral_.sections() - 12; k < oral_.sections(); ++k) std::fprintf(ntrace, "\t%.3f", oral_.areaAt(k));
        const float fcF = stAlphaF_ > 0 && stAlphaF_ < 1 ? -std::log(1.0f - stAlphaF_) / (2.0f * kPiL * dt_) : 0.0f;
        const float fcG = stAlphaG_ > 0 && stAlphaG_ < 1 ? -std::log(1.0f - stAlphaG_) / (2.0f * kPiL * dt_) : 0.0f;
        std::fprintf(ntrace, "\t%.1f\t%.1f\t%.1f\t%.1f\t%.3f\t%.2f\t%.2f\t%.0f\t%.0f\t%.4f\t%.1f\n", oral_.lipFlow(), lungPressure_, expandFlow_,
                     oral_.pressureAt(std::max(velumK_ - 4, 1)), slit, fricGain_, aspGain_, fcF, fcG, glotArea_, u0);
      }
    }
  } else {
    // Keep noise-gate envelopes decaying across vowels and pauses so stale frication
    // state does not wake up and fire at the next consonant's onset.
    reLp_ = 0.0f;
    reMean_ = 0.0f;
    reA_ = 0.0f;
    reK_ = -1;
    softRe_[0] *= (1.0f - softReK_);
    softRe_[1] += softReK_ * (softRe_[0] - softRe_[1]);
    softMin_ = 0.0f;
    softA_ = -1.0f;
    softK_ = -1;
    winN_ = 0;
    winFilled_ = 0;
    winMinOld_ = 1e30f;
    winSumOld_ = 0.0f;
    softEnv_[0] *= (1.0f - softDecK_);
    softEnv_[1] += softDecK_ * (softEnv_[0] - softEnv_[1]);
    if (softEnv_[1] < 1e-7f) {
      softEnv_[0] = softEnv_[1] = 0.0f;
      softRe_[0] = softRe_[1] = 0.0f;
      softHoldA_ = -1.0f;
      softHoldRe_ = 0.0f;
    }
    riseEnv_ = -1.0f;
    fallEnv_ = 0.0f;
    obsHp_ *= (1.0f - obsHpA_);
    forceInt_ = 0.0f;
  }
  oral_.traceExtra_ = nasSplit_ ? nasal_.lipFlow() + nasR_.lipFlow() : nasal_.lipFlow();  // the nostril flow, for the trace
  const float expandLp = expandLpHz_ >= 0 ? expandLpHz_ : kExpandLp;  // (setExpandLp: a closure's own, BDG-Z agent20)
  if (expandLp > 0 && !(expandFlow_ > 0 && expandSlow_)) expandPc_ = oral_.pressureAt(std::max(velumK_ - 4, 1));  // (tracks while idle)
  if (oralSinus_) oral_.sinusFlows();  // (round AB VQ3: the piriform fossae, LINE_PIRIFORM_HZ)
  const float p1 = oral_.substep(u0);
  if (oralSinus_) oral_.sinusPressures();
  if (nasKf_ >= 0) {
    oral_.sink(nasK0_, (1.0f - nasKw_) * uNasal_);
    oral_.sink(nasK0_ + 1, nasKw_ * uNasal_);
    if (nasKfT_ < 0 && nasKf_ == static_cast<float>(velumK_)) nasKf_ = -1.0f;  // back home: the plain path again
  } else {
    oral_.sink(velumK_, uNasal_);
  }
  // LINE_EXPAND_PHYS (2026-11-23; on since the owner's "you can turn it on by default, start retune"; 0: the servo below): the enlargement behind a voiced closure as a yielding
  // element at the sink's section, a compliance C behind a resistance R and an inertance M:
  //   M dU/dt = p - R U - V / C,  dV/dt = U,  V >= 0,
  // driven by the section's own pressure. Root cause of the "klumbgn" (Jyrki: "as if the airflow was fully constricted
  // for some time and then released"): the servo is a pump (LINE_JH_EXPAND_FLOW 770 cm^3/s, b d g 200-560) steered by
  // the cavity pressure through a 52 Hz low-pass and a 3 ms ease, so it kept drawing 300-480 cm^3/s for 5 ms after the
  // sealed cavity was empty: "Judge." fell from +8400 to -21000 dyn/cm^2 (twice the lung pressure, negative), the folds
  // were sucked shut (ag 0.002) and the mouth stayed at -2600 for 40 ms until the release filled it: the thump. 25 of
  // 25 words with b d g ʤ went below -1000 dyn/cm^2 for 7-60 ms (Globe -8500, Web -9900, Ago -12800). The element
  // takes air only while the pressure exceeds what it already holds, so it cannot make a vacuum; M keeps it out of
  // the voice's AC (the servo's low-pass did that), the pressure rises as it fills and the voice bar decays with it.
  // Outside a closure it only gives its volume back, through R x LINE_EXPAND_RET.
  static const float kExpPhys = param("LINE_EXPAND_PHYS", 1.0f);
  bool physOn = false;
  if (kExpPhys > 0) {
    static const float kExpC0 = param("LINE_EXPAND_C", 3.0e-3f), kExpR0 = param("LINE_EXPAND_R", 15.0f), kExpM = param("LINE_EXPAND_M", 0.002f),
                       kExpRet = param("LINE_EXPAND_RET", 4.716981f), kExpAmin = param("LINE_EXPAND_AMIN", 0.5f), kExpFRef = param("LINE_EXPAND_FREF", 0.0f);
    const float kExpC = expandOwnC_ > 0 ? expandOwnC_ : kExpC0, kExpR = expandOwnR_ > 0 ? expandOwnR_ : kExpR0;  // (setExpandTissue)
    // (a closure only: through a z or ð the sink stays the servo's relief valve above LINE_EXPAND_HOLD of the lungs;
    // the element there drew 3-5 cm^3 out of the fricative, "Fees." "These." "Cruise.": the dictionary's final z)
    const bool on = expandFlow_ > 0 && expandClosure_;
    physOn = on;
    if (on) expandShare_ = 0.0f;
    if (on || expV_ > 0 || expU_ < 0) {  // (expU_ < 0 at V = 0: LINE_EXPAND_STOP_MS still fading)
      // at the old sink section, or behind the closure (a g closes at the servo's own section, where the area is ~0)
      int k = std::max(velumK_ - 4, 1);
      while (k > 1 && oral_.areaAt(k) < kExpAmin) --k;  // (to the nearest open section behind it)
      // LINE_EXPAND_MOVE_MS (0: off, at once): when the nearest open section changes, the element slides there over this, its
      // flow shared by the two sections it stands between. In the w of "whose" the area of its section crossed
      // LINE_EXPAND_AMIN while it gave air back: 8.5 cm^3/s went from one section to the next within one substep, a click.
      static const float kExpMoveMs = param("LINE_EXPAND_MOVE_MS", 2.0f);
      static const float kExpMoveK = kExpMoveMs > 0 ? 1.0f - std::exp(-dt_ / (0.001f * kExpMoveMs)) : 1.0f;
      const float kTo = static_cast<float>(k);
      if (!(kExpMoveMs > 0) || expPos_ < 0 || (on && !expWasOn_) || std::fabs(kTo - expPos_) < 1e-3f) expPos_ = kTo;
      else expPos_ += (kTo - expPos_) * kExpMoveK;
      const int k0 = std::min(static_cast<int>(expPos_), oral_.sections() - 2);
      const float w1 = expPos_ - static_cast<float>(k0), w0 = 1.0f - w1;  // (at rest w1 = 0: the one section, as before)
      const float cPk = w1 > 0 ? w0 * w0 * oral_.cPAt(k0) + w1 * w1 * oral_.cPAt(k0 + 1) : oral_.cPAt(k0);
      const float c = kExpC * (kExpFRef > 0 && on ? expandFlow_ / kExpFRef : 1.0f);
      if (on) expC_ = c;
      // the element comes in over LINE_EXPAND_PHYS_ON_MS (its conductance eased from zero): switched on at once into a
      // cavity already at 5000 dyn/cm^2 it took 360 cm^3/s in a step, a click at the seal ("Judge.": 0.25 re the vowel's 0.15)
      static const float kExpOnMs = param("LINE_EXPAND_PHYS_ON_MS", 8.0f);
      // LINE_EXPAND_PHYS_ON_TAIL_MS (0: off): an element still giving back the last closure's air (about -15 cm^3/s
      // mid-tract) had its conductance set to zero when the next closure switched it on, so that flow stopped within one
      // substep: a tick about 9 ms before the n|d boundary. The return flow now dies away over this beside the element,
      // which eases in from zero as before. An element at rest (under LINE_EXPAND_STOP_MIN, cm^3/s) changes nothing.
      static const float kExpTailMs = param("LINE_EXPAND_PHYS_ON_TAIL_MS", 2.0f), kExpStopMin = param("LINE_EXPAND_STOP_MIN", 1.0f);
      static const float kExpTailK = kExpTailMs > 0 ? std::exp(-dt_ / (0.001f * kExpTailMs)) : 0.0f;
      if (kExpTailMs > 0 && on && !expWasOn_ && expU_ < -kExpStopMin) {
        expTail_ = expU_;
        expU_ = 0.0f;
      }
      if (on) expOn_ += (1.0f - expOn_) * std::min(1.0f, dt_ / (0.001f * std::max(kExpOnMs, 0.01f))); else expOn_ = 0.0f;
      const float r = on ? kExpR / std::max(expOn_, 1e-3f) : kExpR * kExpRet;
      // implicit in U, in the volume and in the section's own pressure drop (cP U)
      // The return follows the section's slow pressure only (LINE_EXPAND_RET_LP_MS): on the instantaneous one the
      // emptying element was a one-way leak of 1 / (R RET) at mid-tract for ~200 ms after every b d g, and the vowels
      // after it lost 2.3-2.7 dB ("Bad. Hat.": both vowels; "Hat." alone was bit-identical). Dictionary gate with
      // that leak: 47362 vs 48285, a quarter of the loss in words without b d g j.
      static const float kExpRetLpMs = param("LINE_EXPAND_RET_LP_MS", 20.0f);
      const float pk = w1 > 0 ? w0 * oral_.pressureAt(k0) + w1 * oral_.pressureAt(k0 + 1) : oral_.pressureAt(k0);
      expPs_ += (pk - expPs_) * std::min(1.0f, dt_ / (0.001f * std::max(kExpRetLpMs, 0.01f)));
      const float pDrive = on || kExpRetLpMs <= 0 ? pk : expPs_;
      // LINE_EXPAND_RET_MS (0: off): the return flow follows over this. With the uptake's small inertance alone it took its
      // new value within 30 us of a closure's end (the resistance x LINE_EXPAND_RET, the slow pressure for the section's
      // own): 2-3 cm^3/s in one substep at the release of a d ("society", "good any"), a click on the burst.
      static const float kExpRetMs = param("LINE_EXPAND_RET_MS", 2.0f);
      const float mU = !on && kExpRetMs > 0 ? std::max(kExpM, 0.001f * kExpRetMs * r) : kExpM;
      float u = (expU_ + dt_ / mU * (pDrive - expV_ / expC_)) / (1.0f + dt_ / mU * (r + (on ? cPk : 0.0f) + dt_ / expC_));
      // LINE_EXPAND_PHYS_OFF_MS (0: off, the uptake stops at once; 15 since 2026-11-25): at the release the element was still taking the
      // glottal flow (ʤ: ~200 cm^3/s) and its resistance went x LINE_EXPAND_RET in one substep; the cavity pressure
      // went 4200 -> 8400 dyn/cm^2 within a millisecond behind the just opening slit: a click of 0.76 ("huge") ..
      // 1.3 ("an orange") x the vowel's peak. Its conductance now fades over this while it still takes air (it gives
      // air back as before). LINE_EXPAND_PHYS_OFF_FRIC 1: only a closure released into a fricative; 0 (since 2026-12-10):
      // every release. The "into a fricative" flag was set when a stop was planned, so it belonged to whichever stop the
      // planner had reached and many releases faded by accident ("break" in "to break the bonds" did, by the d of
      // "bonds"); set at the closure, b -> r rang (ping 19 -> 42 dB). Owner on base / new / new2: "I don't hear a clear
      // difference, consider taking new2".
      static const float kExpOffMs = param("LINE_EXPAND_PHYS_OFF_MS", 15.0f);
      static const bool kExpOffFricOnly = param("LINE_EXPAND_PHYS_OFF_FRIC", 0.0f) > 0;
      if (on) expOff_ = 1.0f;
      else if (kExpOffMs > 0 && expOff_ > 0) {
        expOff_ = !kExpOffFricOnly || expandOffAllowed_ || expandOffHandover_ ? expOff_ - dt_ / (0.001f * kExpOffMs) : 0.0f;
        if (expOff_ > 0) {
          // Rationalized form (numerator & denominator multiplied by expOff_) eliminates the 1 / expOff_ pole near 0.
          const float dtOverM = dt_ / kExpM;
          const float num = expOff_ * (expU_ + dtOverM * (pk - expV_ / expC_));
          const float den = expOff_ * (1.0f + dtOverM * (cPk + dt_ / expC_)) + dtOverM * kExpR;
          const float uf = num / den;
          if (uf > 0) u = uf; else expOff_ = 0.0f;
        }
      }
      if (!on && u > 0 && !(kExpOffMs > 0 && expOff_ > 0)) u = 0;
      expV_ += dt_ * u;
      // LINE_EXPAND_STOP_MS (0: off, at once): the element running empty. Behind a nasal's oral closure, with the velum
      // still open, each glottal closure pulls the cavity below zero, the element gives its few mm^3 back at 20 cm^3/s,
      // reaches V = 0, and its flow stopped within one substep: the clicks in "end", "hands", "remember". A return flow
      // over LINE_EXPAND_STOP_MIN now dies away over this; a gentler one stops at once as before.
      static const float kExpStopMs = param("LINE_EXPAND_STOP_MS", 0.4f);
      static const float kExpStopK = kExpStopMs > 0 ? std::exp(-dt_ / (0.001f * kExpStopMs)) : 0.0f;
      if (expV_ <= 0) {
        expV_ = 0;
        if (u < 0) u = kExpStopMs > 0 && expU_ < -kExpStopMin ? std::max(u, expU_ * kExpStopK) : 0.0f;
      }
      expU_ = u;
      const auto draw = [&](float q) {  // a flow out of the section, or out of the two it stands between
        oral_.sink(k0, w0 * q);
        if (w1 > 0) oral_.sink(k0 + 1, w1 * q);
      };
      draw(u);
      if (expTail_ != 0) {  // (LINE_EXPAND_PHYS_ON_TAIL_MS)
        expTail_ = expV_ > 0 && expTail_ < -1e-3f ? expTail_ * kExpTailK : 0.0f;
        expV_ = std::max(0.0f, expV_ + dt_ * expTail_);
        draw(expTail_);
      }
    } else {
      expPos_ = -1.0f;  // (at rest: the next element starts at its own section)
    }
    expWasOn_ = on;
  }
  if (!physOn && expandFlow_ > 0) {
    // The expanding cavity behind a voiced closure (cheeks, larynx lowering):
    // a leak that holds the cavity near kExpandHold of the lung pressure, so
    // less pressure gathers for b than for p (Jyrki 2026-11-03).
    float pc = oral_.pressureAt(std::max(velumK_ - 4, 1));
    if (expandLp > 0 && expandSlow_) {
      // LINE_EXPAND_LP (Hz): the share follows the cavity's slow pressure
      // only. Driven by the instantaneous pressure the sink was a resistive
      // shunt of ~0.1 cm^5/(dyn s) at mid-tract (in its linear range, b's
      // closure at share ~0.9): the folds lost their load, p0's AC was 55
      // dyn/cm^2 (d's 510), voicing died within 5 ms and the closure was
      // silent; d's bar kept only the 1.2 kHz closed-tube mode (2026-11-05).
      expandPc_ += static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * static_cast<double>(expandLp) * dt_)) * (pc - expandPc_);
      pc = expandPc_;
    }
    const float hold = kExpandHold * lungPressure_;
    float share = std::clamp((pc - hold) / std::max(0.2f * lungPressure_, 1.0f), 0.0f, 1.0f);
    // LINE_EXPAND_OPEN (cm^3/s, 2026-11-11, review voice.md B2; 0: off): a planned closure's enlargement as an
    // open-loop volume velocity (Westbury 1983: 10-20 cm^3 over a b closure, a slow muscular gesture), not a servo on
    // the cavity pressure: the servo against the sealed tract made the "voice bars" a 45-65 Hz loop (P1 swinging
    // -3000..+9900 dyn/cm^2), not voicing at f0. Only a near-empty cavity (under LINE_EXPAND_OPEN_FLOOR of the lungs,
    // slow pressure) eases it off, so it never sucks the mouth below zero.
    static const float kExpandOpen = param("LINE_EXPAND_OPEN", 0.0f), kExpandOpenFloor = param("LINE_EXPAND_OPEN_FLOOR", 0.1f);
    if (kExpandOpen > 0 && expandSlow_) share = std::clamp(pc / std::max(kExpandOpenFloor * lungPressure_, 1.0f), 0.0f, 1.0f) * (kExpandOpen / std::max(expandFlow_, 1.0f));
    // LINE_EXPAND_ON_MS (2026-11-05): the sink's share eases in and out over
    // this. As a voiced closure sealed, the cavity pressure reached the hold
    // within a few ms and the 200 cm^3/s sink switched on as a step at
    // mid-tract: a 2-8 kHz click 15 dB over the vowel's, the "blib" at the end
    // of "of" in "hand of God" (Jyrki). 0: as before.
    if (kExpandOnMs > 0) {
      expandShare_ += static_cast<float>(-std::expm1(-static_cast<double>(dt_) / (0.001 * kExpandOnMs))) * (share - expandShare_);
      share = expandShare_;
    }
    oral_.sink(std::max(velumK_ - 4, 1), expandFlow_ * share);
    expandLast_ = expandFlow_;
  }
  // LINE_EXPAND_OFF_MS (0: off): when the closure ends, the sink fades over this instead of stopping in one substep.
  // Jyrki 2026-11-11: "\"hardship\" has a snap between d and s": a 0.2 click at 705 ms, 16 ms into the ʃ, that stays with
  // every noise source off and moves away with LINE_EXPAND_FLOW 0.
  static const float kExpandOffMs = param("LINE_EXPAND_OFF_MS", 5.007732f);
  // LINE_EXPAND_OFF_FRIC 1: only for a closure released into a fricative ("hardship"; expandOffAllowed_, set by the
  // synth per closure); the fade on every voiced stop cost g 161 -> 211 errors of 604 in the lab (2026-11-11).
  static const bool kExpandOffFric = param("LINE_EXPAND_OFF_FRIC", 0.0f) > 0;
  if (!(expandFlow_ > 0) && kExpandOffMs > 0 && expandShare_ > 1e-4f && (!kExpandOffFric || expandOffAllowed_)) {
    expandShare_ *= std::exp(-dt_ / (0.001f * kExpandOffMs));
    oral_.sink(std::max(velumK_ - 4, 1), expandLast_ * expandShare_);
  } else if (!(expandFlow_ > 0)) {
    expandShare_ = 0.0f;  // (the eased share starts from zero at the next closure)
  }
  oral_.traceExtra2_ = lungPressure_;
  if (kNasalNoise && an_ > 0.02f) {
    // Re-gated velopharyngeal & internal nasal valve turbulence (silent for normal voiced /m, n, ng/ where Re < 1800;
    // activates cleanly on voiceless nasals, nasal fricatives, and high-flow nasal exhalation).
    constexpr float kNasReCrit = 1800.0f;
    constexpr float kNasReCrit2 = kNasReCrit * kNasReCrit;
    const float reVel = an_ < 0.55f ? kReRoundFactor * std::fabs(uNasal_) / std::sqrt(kPiL * an_) : 0.0f;
    const float reVL = nasValveKL_ >= 1 ? kReRoundFactor * std::fabs(nasal_.flowAt(nasValveKL_)) / std::sqrt(kPiL * std::max(nasal_.areaAt(nasValveKL_), 0.05f)) : 0.0f;
    const float reVR = nasSplit_ && nasValveKR_ >= 1 ? kReRoundFactor * std::fabs(nasR_.flowAt(nasValveKR_)) / std::sqrt(kPiL * std::max(nasR_.areaAt(nasValveKR_), 0.05f)) : 0.0f;
    const float reMax = std::max({reVel, reVL, reVR});
    const float targetNas = reMax > kNasReCrit ? std::min(12.0f, (reMax * reMax - kNasReCrit2) / kNasReCrit2) : 0.0f;
    nasNoiseEnv_ += (targetNas - nasNoiseEnv_) * reEnvK_;
    if (nasNoiseEnv_ > 1e-3f && reMax > 1.0f) {
      const float nasDrive = 1.2f * nasNoiseEnv_ * noise;
      const float invReMax = 1.0f / reMax;
      if (reVel > 0.7f * kNasReCrit) nasal_.addDipoleDrive(1, nasDrive * (reVel * invReMax));
      if (reVL > 0.7f * kNasReCrit && nasValveKL_ >= 1) nasal_.addDipoleDrive(nasValveKL_, nasDrive * (reVL * invReMax));
      if (reVR > 0.7f * kNasReCrit && nasValveKR_ >= 1) nasR_.addDipoleDrive(nasValveKR_, nasDrive * (reVR * invReMax));
    }
  } else if (nasNoiseEnv_ > 0.0f) {
    nasNoiseEnv_ *= (1.0f - reEnvK_);
    if (nasNoiseEnv_ < 1e-4f) nasNoiseEnv_ = 0.0f;
  }
  if (nasSplit_) {  // (LINE_NASAL_SPLIT) the junction's flow from the pressures before the substep, as the velum's
    if (kOriQuad) {
      const float cBrSum = nasal_.cPAt(nasKb_) + nasR_.cPAt(0);
      const float gBr = cBrSum > 0.0f ? std::min(brG_, 0.9f / cBrSum) : brG_;
      const float rhsBr = uBr_ + gBr * (nasal_.pressureAt(nasKb_) - nasR_.pressureAt(0));
      const float oriBr = kOriAsym ? (rhsBr >= 0.0f ? brOriFwd_ : brOriRev_) : brOri_;
      const float betaBr = oriBr * (brG_ > 0.0f ? gBr / brG_ : 1.0f);
      uBr_ = (2.0f * rhsBr) / (1.0f + std::sqrt(1.0f + 4.0f * betaBr * std::fabs(rhsBr)));
    } else {
      uBr_ = (uBr_ + brG_ * (nasal_.pressureAt(nasKb_) - nasR_.pressureAt(0))) / (1.0f + brOri_ * std::fabs(uBr_));
    }
    nasal_.sinusFlows();
    if (nTree_) ntreeFlows();
    nasal_.substep(uNasal_);
    nasal_.sink(nasKb_, uBr_);
    nasal_.sinusPressures();
    nasR_.sinusFlows();
    nasR_.substep(uBr_);
    nasR_.sinusPressures();
    if (nTree_) ntreePressures();
  } else {
    nasal_.sinusFlows();
    if (nTree_) ntreeFlows();
    nasal_.substep(uNasal_);
    nasal_.sinusPressures();
    if (nTree_) ntreePressures();
  }
  pSub_ = sub_.substepSubglottal(lungPressure_, u0);
  // The microphone: the radiated pressure is the derivative of the total
  // flow out of the mouth and the nostrils, low-passed at the substep rate
  // and averaged over the sample before the derivative is taken at 48 kHz.
  // ... plus the walls' motion: with the lips and the velum shut (a voiced
  // closure) nothing else radiates, and the voice bar of b d g was silent
  // (-50 dB re the word while the folds swung; the readers' -18..-24 dB,
  // 2026-11-04).
  float wall = kWallRadiate > 0 ? kWallRadiate * oral_.wallFlow() : 0.0f;
  // The yielding wall behind a voiced closure (LINE_EXPAND_PHYS) is the cheeks and the neck: what flows into it moves
  // them, and that is the voice bar's sound. LINE_EXPAND_RADIATE: its flow radiated like the walls' (0: silent).
  static const float kExpRadiate = param("LINE_EXPAND_RADIATE", 0.0f);
  if (expandRad_ != expandRadNow_) {
    expandRadNow_ += (expandRad_ - expandRadNow_) * std::min(1.0f, dt_ / 0.005f);
    if (std::fabs(expandRad_ - expandRadNow_) < 1e-4f) expandRadNow_ = expandRad_;
  }
  if (kExpRadiate != 0 || expandRadNow_ != 0) wall += (kExpRadiate + expandRadNow_) * expU_;
  // ... and the tissue around the other airways (Jyrki 2026-11-05: "some
  // sound leaks through facial tissue directly, through throat, through
  // cheeks, through chest, forehead"): the trachea's walls through the neck
  // and chest (LINE_TRACHEA_RADIATE, x its wall flow; their motion carries
  // the subglottal resonances) and the nasal walls through the cheeks and
  // nose (LINE_NASAL_WALL_RADIATE). 0: off. All of it through the tissue's
  // low-pass, LINE_WALL_RAD_LP (Hz; 0: none).
  {
    // The nasal walls at 40 (2026-11-06, "in his mortal hands": the murmur sat 4-6 dB under the next vowel, the readers' m n
    // at the vowel's level; the nasal line's loss, viscosity, port, cavity and nostril knobs moved it < 1 dB). Only
    // while the velum is open: the port never shuts fully (an_ >= 1e-3), and ungated the leak put a -22 dB copy of
    // every vowel through the nasal walls. Full from LINE_NASAL_RAD_AN of opening (the line's an_, cm^2).
    static const float tracheaRad = param("LINE_TRACHEA_RADIATE", 0.0f), nasalRad = param("LINE_NASAL_WALL_RADIATE", 0.0f);
    static const float nasalRadAn = param("LINE_NASAL_RAD_AN", 0.10156428f), invNasalRadAn = 1.0f / std::max(nasalRadAn, 1e-4f);
    if (tracheaRad != 0) wall += tracheaRad * sub_.wallFlow();
    if (nasalRad != 0) wall += nasalRad * nasRadScale_ * std::min(1.0f, an_ * invNasalRadAn) * (nasSplit_ ? nasal_.wallFlow() + nasR_.wallFlow() : nasal_.wallFlow());
  }
  if (wallLpHz_ > 0) wall = wallLp_.process(wall);
  uAcc_ += aa2_.processD(aa1_.processD(static_cast<double>(oral_.lipFlow()) +
                                       static_cast<double>(nasSplit_ ? nasal_.lipFlow() + nasR_.lipFlow() : nasal_.lipFlow()) +
                                       static_cast<double>(wall)));
  if (chestApart_) chestAcc_ += chestLp2_.processD(chestLp1_.processD(static_cast<double>(sub_.wallFlow())));
  if (++subCount_ == TransmissionLine::kSubsteps) {
    const double mean = uAcc_ / static_cast<double>(TransmissionLine::kSubsteps);
    out_ = static_cast<float>((mean - prevMean_) * static_cast<double>(fs_));
    prevMean_ = mean;
    if (chestApart_) {
      const double c = chestAcc_ / static_cast<double>(TransmissionLine::kSubsteps);
      chestOut_ = static_cast<float>((c - chestPrev_) * static_cast<double>(fs_));
      chestPrev_ = c;
      chestAcc_ = 0;
    }
    uAcc_ = 0;
    subCount_ = 0;
  }
  return p1;
}

void VocalTractLine::setNasalGeom(float portA, float cavA, float nostA, float endX, float endA) {  // (NASAL agent32)
  if (portA < 0) portA = kNasalPortArea;
  if (cavA < 0) cavA = kNasalCavityArea;
  if (nostA < 0) nostA = kNostrilArea;
  nasalAreas(portA, cavA, nostA, endX, endA, true);
}

// The nasal area function: the port (nasopharynx) to 2 cm, the cavity to 9 cm, the nostrils (x nasalScale_). Split
// (LINE_NASAL_SPLIT): from the choanae on, the left passage (nasal_) takes (1 + LINE_NASAL_ASYM) / 2 of the cavity and
// (1 + LINE_NOSTRIL_ASYM) / 2 of the nostrils, the right one (nasR_) the rest.
void VocalTractLine::nasalAreas(float portA, float cavA, float nostA, float endX, float endA, bool glide) {
  static const float kAsym = param("LINE_NASAL_ASYM", 0.2f), kNostAsym = param("LINE_NOSTRIL_ASYM", 0.1f);
  const auto at = [&](float x, float side, float nostSide) {
    float a;
    if (kNasalValve) {
      // Smooth anatomical nasal profile: nasopharynx (0..2 cm) -> turbinate vault (2..8.5 cm) ->
      // internal nasal valve (limen nasi constriction ~0.82x nostA at 10.2 cm) -> anterior vestibule/nares.
      const float xs = x / std::max(nasalScale_, 0.5f);
      const float lnP = std::log(std::max(portA, kClosureMin));
      const float lnC = std::log(std::max(cavA * side, kClosureMin));
      const float lnN = std::log(std::max(nostA * nostSide, kClosureMin));
      float lnA = lnP + (lnC - lnP) * sstep(1.5f, 2.5f, xs);
      lnA += (lnN - lnA) * sstep(8.2f, 10.0f, xs);
      const float dv = (xs - 10.2f);
      if (std::fabs(dv) < 1.0f) {
        const float gv = std::cos(0.5f * kPiL * dv);
        lnA += std::log(0.82f) * gv * gv;
      }
      a = std::exp(lnA);
    } else {
      a = x < 2.0f * nasalScale_ ? portA : x < 9.0f * nasalScale_ ? cavA * side : nostA * nostSide;
    }
    if (endX >= 0 && x >= endX * nasalScale_) a = endA * side;
    return a;
  };
  std::vector<float> na(nasal_.sections());
  for (int k = 0; k < nasal_.sections(); ++k)
    na[k] = nasSplit_ && k > nasKb_ ? at((k + 0.5f) * nasal_.dx(), 0.5f * (1.0f + kAsym), 0.5f * (1.0f + kNostAsym))
                                    : at((k + 0.5f) * nasal_.dx(), 1.0f, 1.0f);
  nasal_.setAreas(na, glide);
  if (!nasSplit_) return;
  // The right passage: the left one's positions, stretched over its own length (LINE_NASAL_LEN_ASYM).
  const int nR = nasR_.sections();
  const float x0 = (nasKb_ + 1) * nasal_.dx(), span = (nasal_.sections() - (nasKb_ + 1)) * nasal_.dx();
  std::vector<float> nr(nR);
  for (int k = 0; k < nR; ++k) nr[k] = at(x0 + (k + 0.5f) * span / nR, 0.5f * (1.0f - kAsym), 0.5f * (1.0f - kNostAsym));
  nasR_.setAreas(nr, glide);
  // The junction from the port's last section into the right passage: harmonic-mean inertance
  // across the two half-sections with directional Borda-Carnot loss (matching interior interfaces).
  const float aL = std::max(na[nasKb_], kClosureMin);
  const float aR = std::max(nr[0], kClosureMin);
  const bool behind = aL < aR;
  const float ah = behind ? aL : aR;
  const float aw = behind ? aR : aL;
  const float aEff = kPhysUpgrade ? 2.0f / (1.0f / aL + 1.0f / aR) : ah;
  const float dxAvg = kPhysUpgrade ? 0.5f * (nasal_.dx() + nasR_.dx()) : nasal_.dx();
  const float contraction = 1.0f - ah / aw;
  brG_ = dt_ * aEff * (1.0f / TransmissionLine::kRho) / dxAvg;
  brOri_ = 0.5f * dt_ * aEff / (dxAvg * ah * ah) * contraction * contraction;
  brOriFwd_ = behind ? brOri_ : kOriContractK * brOri_;
  brOriRev_ = behind ? kOriContractK * brOri_ : brOri_;
}

// The paranasal sinuses (Dang & Honda 1994: the maxillary pair gives the murmur its zero near 500 Hz, the frontal and
// sphenoid ones near 1-1.5 kHz; without them the line's n carried 1-2 kHz only 17 dB under its low band, the readers' 27-45,
// and "known" was "whole"), as Helmholtz side branches; volumes x vx1 (the maxillary pair) / vx2 (the frontal), Q x qx.
// init: added (with their places), else retuned in the same order. Split: the larger maxillary sinus on the left
// passage, the smaller on the right one, each where the single line had them (5 cm).
void VocalTractLine::nasalSinuses(float vx1, float vx2, float qx, bool init) {
  const float v1 = param("LINE_SINUS1_V", 20.431513f), a1 = param("LINE_SINUS1_A", 0.098856103f), l1 = param("LINE_SINUS1_L", 0.6242561f);
  const float v2 = param("LINE_SINUS2_V", 0.0f), a2 = param("LINE_SINUS2_A", 0.09755848f), l2 = param("LINE_SINUS2_L", 0.48846771f);
  const float q = param("LINE_SINUS_Q", 5.618f) * qx;
  // The maxillary pair as two cavities, one LINE_SINUS1_SPLIT times the other's volume (0: one cavity for both).
  // Jyrki 2026-11-10: "make one sinus 12 % larger in volume than the other". Each half gets half the neck, so the
  // pair's mean resonance stays near the single cavity's and the two zeros part by sqrt(split).
  const float split = param("LINE_SINUS1_SPLIT", 1.1639216f);
  int iL = 0, iR = 0;
  const auto put = [&](TransmissionLine& t, int& i, float atCm, float v, float a, float l) {
    if (init) {
      // (the right passage's sections stand for the left one's positions, stretched: one section per nasal_.dx() of them)
      const int k = &t == &nasR_ ? static_cast<int>((atCm * nasalScale_ - (nasKb_ + 1) * nasal_.dx()) / nasal_.dx())
                                 : static_cast<int>(atCm * nasalScale_ / nasal_.dx());
      t.addSinus(std::max(0, std::min(t.sections() - 1, k)), v, a, l, q);
    } else {
      t.retuneSinus(i, v, a, l, q);
    }
    ++i;
  };
  if (init) { nasal_.clearSinuses(); nasR_.clearSinuses(); }
  if (v1 > 0 && split > 0) {
    put(nasal_, iL, 5.0f, vx1 * v1 * split / (1.0f + split), 0.5f * a1, l1);
    put(nasSplit_ ? nasR_ : nasal_, nasSplit_ ? iR : iL, 5.0f, vx1 * v1 / (1.0f + split), 0.5f * a1, l1);
  } else if (v1 > 0) {
    if (nasSplit_) {
      put(nasal_, iL, 5.0f, 0.5f * vx1 * v1, 0.5f * a1, l1);
      put(nasR_, iR, 5.0f, 0.5f * vx1 * v1, 0.5f * a1, l1);
    } else {
      put(nasal_, iL, 5.0f, vx1 * v1, a1, l1);
    }
  }
  if (v2 > 0) put(nasal_, iL, 7.0f, vx2 * v2, a2, l2);
  if (kSphenoid) {
    // Bilateral asymmetric sphenoid sinuses opening posteriorly into the sphenoethmoidal recess (~3.2 cm,
    // ~1.15-1.35 kHz antiresonance doublet, Dang & Honda 1994/1996) plus bilateral frontal sinuses (~7.5 cm,
    // ~1.75-2.0 kHz) when LINE_SINUS2_V is not explicitly overridden. Rigid bony volumes stay invariant
    // across connected-speech sinus scaling (vx2 was tuned for LINE_SINUS2_V = 0).
    constexpr float kSphV = 7.5f, kSphA = 0.055f, kSphL = 0.30f, kSphSplit = 1.35f;
    constexpr float kFrtV = 3.5f, kFrtA = 0.065f, kFrtL = 0.35f, kFrtSplit = 1.30f;
    if (nasSplit_) {
      put(nasal_, iL, 3.2f, kSphV * kSphSplit / (1.0f + kSphSplit), kSphA, kSphL);
      put(nasR_, iR, 3.2f, kSphV / (1.0f + kSphSplit), kSphA, kSphL);
      if (v2 <= 0) {
        put(nasal_, iL, 7.5f, kFrtV * kFrtSplit / (1.0f + kFrtSplit), kFrtA, kFrtL);
        put(nasR_, iR, 7.5f, kFrtV / (1.0f + kFrtSplit), kFrtA, kFrtL);
      }
    } else {
      put(nasal_, iL, 3.2f, kSphV, 2.0f * kSphA, kSphL);
      if (v2 <= 0) put(nasal_, iL, 7.5f, kFrtV, 2.0f * kFrtA, kFrtL);
    }
  }
}

// (LINE_NTREE, line.h) The trees' necks and volumes, as the sinuses' (TransmissionLine::addSinus): neck inertance
// m = rho l / a, volume stiffness rho c^2 / V; with the neck's area from the node's frequency (w^2 = c^2 a / (V l)),
// m = rho c^2 / (w^2 V): the neck's length drops out. The resistance from its Q. LINE_NTREE_JIT: each node's frequency
// moved by up to this many octaves (rng.h, a fixed seed per side: the same nose every run, the two sides unlike), the
// regular grid made uneven. Split (LINE_NASAL_SPLIT): a tree on each passage, at the same place; else one.
void VocalTractLine::setChestApart(bool on, float lpHz) {
  chestApart_ = on;
  const float fsSub = TransmissionLine::kSubsteps * fs_;
  chestLp1_.set(std::max(50.0f, lpHz), fsSub, 0.7071f);
  chestLp2_ = chestLp1_;
  chestAcc_ = chestPrev_ = chestOut_ = 0;
}

void VocalTractLine::ntreeInit() {
  // The owner's pick by ear (2026-12-06, "let's go for new2"): per side 4 levels, 8 small cells (the ethmoid labyrinth
  // and the frontal recess, draining into the middle meatus at 7 cm): the root 2 cm^3, x0.6 a level (the cells about
  // 0.4 cm^3, 11 cm^3 a side), 1400 Hz +- 0.75 octave (cells with 1-3 mm openings), +-0.15 octave uneven, Q 2 at the
  // root, doubling a level (the owner's "the Q would always double"; 16 in the cells).
  static const int kLevels = std::min(7, static_cast<int>(param("LINE_NTREE", 4.0f) + 0.5f));
  static const float kF = param("LINE_NTREE_F", 1400.0f), kOct = param("LINE_NTREE_OCT", 1.5f);
  static const float kQ = param("LINE_NTREE_Q", 2.0f), kQr = param("LINE_NTREE_QR", 2.0f);
  static const float kV = param("LINE_NTREE_V", 2.0f), kVr = param("LINE_NTREE_VR", 0.6f);
  static const float kAt = param("LINE_NTREE_AT", 7.0f), kJit = param("LINE_NTREE_JIT", 0.15f);
  static const float kQMax = param("LINE_NTREE_QMAX", kPhysUpgrade ? 8.0f : 1e6f);
  nTree_ = 0;
  const int n = kLevels > 0 ? (1 << kLevels) - 1 : 0;
  if (!n) return;
  nTree_ = nasSplit_ ? 2 : 1;
  const float rho = TransmissionLine::kRho, c = TransmissionLine::kC;
  Rng own(noseSeed_);  // (setNoseSeed: both sides drawn in turn from it)
  for (int side = 0; side < nTree_; ++side) {
    NTree& t = ntree_[side];
    t.n = n;
    t.line = side ? &nasR_ : &nasal_;
    t.u.assign(n, 0.0f); t.p.assign(n, 0.0f); t.dtOverM.resize(n); t.invDen.resize(n); t.cInv.resize(n);
    const float k = side ? (kAt * nasalScale_ - (nasKb_ + 1) * nasal_.dx()) * nasal_.invDx() : kAt * nasalScale_ * nasal_.invDx();
    t.k = std::max(0, std::min(t.line->sections() - 1, static_cast<int>(k)));
    Rng fixed(0x6e74726565ull + side);
    Rng& rng = noseSeed_ ? own : fixed;
    for (int i = 0; i < n; ++i) {
      int l = 0;
      while ((2 << l) <= i + 1) ++l;
      const int j = i + 1 - (1 << l);
      const float x = (j + 0.5f) / static_cast<float>(1 << l) - 0.5f;
      const float f = kF / nasalScale_ * std::exp2(kOct * x + kJit * rng.uniform());
      const float w = 2.0f * kPiL * f, v = kV * std::pow(kVr, static_cast<float>(l)), q = std::min(kQ * std::pow(kQr, static_cast<float>(l)), kQMax);
      t.cInv[i] = rho * c * c / v;
      t.dtOverM[i] = dt_ * w * w * v / (rho * c * c);  // dt / m
      t.invDen[i] = 1.0f / (1.0f + dt_ * w / q);  // r / m = w / q
    }
  }
}

// Before the lines' substeps: the neck flows from the old pressures (as TransmissionLine::sinusFlows).
void VocalTractLine::ntreeFlows() {
  for (int s = 0; s < nTree_; ++s) {
    NTree& t = ntree_[s];
    for (int i = 0; i < t.n; ++i) {
      const float pp = i == 0 ? t.line->pressureAt(t.k) : t.p[(i - 1) >> 1];
      const float cPar = i == 0 ? t.line->cPAt(t.k) : dt_ * t.cInv[(i - 1) >> 1];
      const float cTot = cPar + dt_ * t.cInv[i];
      const float gEff = cTot > 0.0f ? std::min(t.dtOverM[i], 0.9f / cTot) : t.dtOverM[i];
      t.u[i] = (t.u[i] + gEff * (pp - t.p[i])) * t.invDen[i];
    }
  }
}

// After them: each volume takes its neck's flow less its children's; the root's flow is drawn from the line's section.
void VocalTractLine::ntreePressures() {
  for (int s = 0; s < nTree_; ++s) {
    NTree& t = ntree_[s];
    bool bad = false;
    for (int i = 0; i < t.n; ++i) {
      const int c1 = 2 * i + 1;
      const float out = c1 < t.n ? t.u[c1] + t.u[c1 + 1] : 0.0f;
      t.p[i] += dt_ * t.cInv[i] * (t.u[i] - out);
      bad |= !(std::fabs(t.p[i]) < 1e7f && std::fabs(t.u[i]) < 1e6f);
    }
    if (bad) { std::fill(t.u.begin(), t.u.end(), 0.0f); std::fill(t.p.begin(), t.p.end(), 0.0f); }  // never let it blow up into the output
    t.line->sink(t.k, t.u[0]);
  }
}

void VocalTractLine::setSinusScale(float vx1, float vx2, float qx) {  // (NASAL2 agent33; the init's sinus layout)
  nasalSinuses(vx1, vx2, qx, false);
}

void VocalTractLine::setNasalCoupling(float frac, float ms) {  // (NASAL2 agent33)
  if (frac >= 0 && nasKf_ < 0) nasKf_ = static_cast<float>(velumK_);
  if (nasKf_ < 0) return;
  nasKfT_ = frac;
  const float tgt = frac >= 0 ? frac * oral_.sections() : static_cast<float>(velumK_);
  const float n = std::max(1.0f, 0.001f * ms / dt_);
  nasKStep_ = std::max(std::fabs(tgt - nasKf_) / n, 1e-4f);
}

void VocalTractLine::setAspHp(float hz, int poles) {
  aspHpA_ = hz > 0 ? static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * static_cast<double>(hz) * dt_)) : aspHpBaseA_;
  aspHpPolesNow_ = hz > 0 ? poles : 0;
}

}  // namespace puhuja
