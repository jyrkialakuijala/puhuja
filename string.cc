// The lane loops below want the full vectorizer and no fused multiply-adds, so
// that the AVX-512, AVX2 and baseline clones of step() compute the same bits
// (see block.cc).
#pragma GCC optimize("O3", "fp-contract=off")

#include "string.h"
#include "params.h"

#include "filters.h"
#include "fastmath.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace puhuja {
namespace {

constexpr int L = StringFolds::kLayers, N = StringFolds::kLanes;
constexpr int kFirst = StringFolds::kFirst, kLast = StringFolds::kLast, kMoving = kLast - kFirst + 1;
// Research knobs: STRING_<NAME>=value in the environment or in the parameter
// file (PUHUJA_PARAMS) overrides a default while the model is fitted;
// tools/apply_params.py writes a search's result back here.
constexpr float kLength = 1.4f;     // fold length (cm), the moving part
constexpr float kThickness = 0.3f;  // the medial surface's vertical extent (cm)
constexpr float kSeg = kLength / kMoving, kLayer = kThickness / L;
// Mass of the fold (g): Ishizaka-Flanagan's 0.15 g, split over the two
// layers with the superior edge lighter (their 0.125 / 0.025 is too extreme
// for a string: the light layer would race ahead), tapered along the cord.
constexpr float kMass = 0.15f;
const float kTopMass = param("STRING_TOPMASS", 0.49225764f) /* cost 1814 run1-phon_err */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 0.358205, then 15 % back toward the earlier 0.7614 (Jyrki: the more trained voice) */;  // the superior layer's share
const float kTaper = param("STRING_TAPER", 0.54040647f) /* cost 1814 run1-phon_err */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 0.185574, then 15 % back toward the earlier 0.1888 (Jyrki: the more trained voice) */;        // half-sine taper, 1 - kTaper at the anchors
// Natural frequency (Hz) of the fold's lowest mode at tension 1: the wall
// spring and the string's first mode together. The driver's pitch controller
// takes up the rest, as for the other fold models.
const float kNaturalF0 = param("STRING_F0", 109.845095f) /* cost 1058 sens1-combo-phase1-err */;
// The wall spring's share of each lane's restoring stiffness at the lowest
// mode; the string tension carries the rest (1 - share), uniform along the
// cord as a string's tension is. (First sweep, 2026-10-31: at 0.3 with shear
// 0.3 and kappa 1 the fold sat open and drifted at 5 Hz; 0.7 with shear 1
// and kappa 2 phonates at 20 % closure, jitter 1.2 %.)
const float kWallShare = param("STRING_WALLSHARE", 0.1724514f) /* cost 852 composite 23.90/26.04 92b-cheap9 */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 0.163924, then 15 % back toward the earlier 0.1804 (Jyrki: the more trained voice) */;
// Stiffness of the superior layer relative to the inferior (softer: the
// layers' phase lag, which feeds the oscillation from the flow).
const float kTopStiff = param("STRING_TOPSTIFF", 1.05943399f) /* cost 852 composite 23.90/26.04 92b-cheap9 */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 1.091, then 15 % back toward the earlier 0.6737 (Jyrki: the more trained voice) */;
// Shear coupling between the two layers relative to the wall spring
// ("connected mildly"; below ~1 the layers do not drive each other enough
// to oscillate against the static pressure).
const VoiceKnob kShearRel("STRING_SHEAR", 5.2f) /* cost 852 composite 23.90/26.04 92b-cheap9 */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 3.4412, then 15 % back toward the earlier 2.275 (Jyrki: the more trained voice) */ /* 2026-12-17 5.2 by ear (owner, from a 2..8 listening set) */;  // the male voice; the female 3.5 (tuned_defaults.h)
// Damping ratios while open per layer; extra while touching the wall.
constexpr float kZeta[L] = {0.1f, 0.4f};
const float kZetaClosed = param("STRING_ZCLOSED", 0.07893083f) /* cost 5.3123456789012345 schwa-run2-dB */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 0.207612, then 15 % back toward the earlier 0.1868 (Jyrki: the more trained voice) */;
// The collision's thickening (a prototype, off at 0; the author 2026-11-29: "when the voice cords hit together,
// perhaps they could move the energy to thickening and then this thickening could release energy for getting out
// of the closed situation"). The tissue does not compress: pressed on the midline it gives way upward and
// downward. Each lane of each layer has a second coordinate q (cm of the squeeze taken up) with the lane's own
// mass, a spring to its natural frequency STRING_BULGE_HZ and the damping ratio STRING_BULGE_ZETA. The contact
// spring feels the squeeze less STRING_BULGE q, and pushes q with STRING_BULGE times its force: the energy of
// the impact goes into q and comes back through the same spring while the fold is leaving the midline.
const float kBulge = param("STRING_BULGE", 1.0f);  // 0 until 2026-11-29 (owner: "for man and woman: new2")
const VoiceKnob kBulgeHz("STRING_BULGE_HZ", 1200.0f);  // the male voice; the female 2400 (tuned_defaults.h): above the sung or spoken pitch; per voice
const float kBulgeZeta = param("STRING_BULGE_ZETA", 0.2f);
const float kCollision = param("STRING_COLLISION", 2.9585448f);  // collision stiffness / the lane's total stiffness (a knob since 2026-11-07: the closing phase)
// The share of the air pressure on the surface that drives it.
// The oral pressure's slow part on the folds' superior surface (2026-11-11,
// review voice.md B1): the layers took the absolute tract pressure P1 as an
// opening push and nothing pressed on the upper surface, so a pressurised
// mouth blew the folds open: in the harness voicing stopped at P1 ~ 0.4 Ps
// (held open at 0.043 cm^2) while the expansion sink holds a b at 0.6 Ps, so
// b/d/g closures and z/v went silent ~20 ms in. STRING_P1SUP is the share of
// P1, low-passed at STRING_P1SUP_HZ, taken off every layer's pressure (1: a
// fold immersed in the mouth's pressure feels only the drop across it; 0: as
// before). The corner stays low (<= ~15 Hz): at 50 Hz it cancels part of the
// f0 coupling and the vowels rose 1 dB. Tried (2026-11-11, notes in
// ref/opt/lab/BUG-VOICING): a fast fall (200 Hz) tracks each cycle's P1 minimum
// and the male b/d/g bars died again (-25..-31 dB); taking off only the part
// above 0.1 Ps loses the sink's suction (a negative P1 that helps the folds
// close) and the bars died too. With 1, the voiceless fricatives' hiss is
// ~0.8 dB weaker (their P1 no longer helps hold the glottis open) and the
// vowels after t s ~0.5 dB less aspirated.
const float kP1Sup = param("STRING_P1SUP", 0.0f), kP1SupHz = param("STRING_P1SUP_HZ", 10.0f);
const float kKappa = param("STRING_KAPPA", 0.6f) /* 0.4002035 until 2026-12-29: with STRING_ROUND 0.00006 and STRING_KV_SHEAR 0.05 a cleaner and brighter voice, by ear; before that */ /* cost 852 composite 23.90/26.04 92b-cheap9 */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 2.24987, then 15 % back toward the earlier 3 (Jyrki: the more trained voice) */;
// The cords' own sound: surface area times lateral velocity, both folds.
const float kSurface = param("STRING_SURFACE", 0.08939978f) /* cost 5.3123456789012345 schwa-run2-dB */;
// The abduction rest area scaled for this model's own amplitude.
const float kRestScale = param("STRING_REST", 0.019631441f) /* cost 852 composite 23.90/26.04 92b-cheap9 */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 0.0539805, then 15 % back toward the earlier 0.04671 (Jyrki: the more trained voice) */;
// Rest width along the cord relative to the mean: front (anterior) against back.
const float kRestFront = param("STRING_RESTFRONT", 1.7056087f) /* cost 1814 run1-phon_err */ /* 2026-11-04 LF fit (tools/lf_fit.py, ref/lf/fit2) 1.58689, then 15 % back toward the earlier 1.51 (Jyrki: the more trained voice) */, kRestBack = 2.0f - kRestFront;
constexpr float kRho = 0.00113f;      // air density (g/cm^3)
// 2026-11-07: 0.005 -> 0.035 (x7, Jyrki's number) with kRound 0.0005 -> 0.000125: the flow lags the area, the pulse
// skews and its cut-off sharpens; the voiced spectrum's 9 dB deficit against the reference readings at 1-3 kHz closes to 0 and the
// brightness is harmonic (HNR up in every band), where the fold-knob fits had made noise (ref/opt/zopt3/
// ZIMTOHRLI_PROGRESS.md sections 11-13). Jyrki: "p12-i7r.25.wav was the best of these". 4-5 dB louder.
const float kInertance = param("STRING_INERTANCE", 0.007411131f) /* cost 874 composite 24.40/27.30 94e-inert040 */;  // as folds.cc (a knob since 2026-11-06: it smooths the flow's cut-off, the return phase)
// Discharge coefficient of the glottal orifice (vena contracta): the flow
// through a slit of area a is that of an ideal orifice of kDischarge x a.
// Without it the folds passed ~2x a real glottis's flow and the pressure
// above them swung by a third of the lung pressure (review 2026-11-01).
const float kDischarge = param("STRING_CD", 0.867924544f);  // (0.868 by ear 2026-12-20, 0.764-0.92 tried; Jyrki 2026-11-04: 0.92, a smooth converging glottis; 1.0 from the search)  // (0.65-0.85 with the folds as tuned: the closure is lost, 31 % -> 20 % -> 1 %, 2026-11-01)
const float kRhoOver2Cd2 = 0.5f * kRho / (kDischarge * kDischarge);  // rho / (2 Cd^2): the Bernoulli head per (u / a)^2
// Rounding of the heard area (cm^2): the flow fades over this much area as a
// lane closes instead of cutting off (Jyrki 2026-11-01: "closing should be a
// slow process ... or closing happens over a longer distance, i.e. the
// frequencies are smeared"; with the line tract the step-like cut-off left
// soft phrase ends as pure tones).
const float kRound = param("STRING_ROUND", 0.00006f) /* 0.00012336226 until 2026-12-29, see STRING_KAPPA */ /* cost 852 composite 23.90/26.04 92b-cheap9 */;  // (0.0005 until 2026-11-07, see kInertance)
const float kRoundInv = kRound > 0 ? 1.0f / kRound : 0.0f;

// Shift softplus to zero at closure. Fade its offset away with a cubic
// smoothstep so the area and slope match the physical slit at 30 radii.
inline float heardArea(float a, bool plain) {
  constexpr float kLn2 = 0.69314718f;
  const float limit = 30.0f * kRound;
  const float z = std::min(std::max(a, 0.0f), limit) * kRoundInv;
  const float sp = std::max(kRound * (z + fastLog1pUnit(fastExp(-z)) - kLn2), 0.0f);
  const float t = std::clamp((z - 10.0f) * 0.05f, 0.0f, 1.0f);
  const float rounded = sp + (a - sp) * t * t * (3.0f - 2.0f * t);
  return a <= 0 ? 0.0f : (plain || a >= limit ? a : rounded);
}

// ... and in time: a lane's heard channel may close no faster than this time
// constant (ms; 0: at once). It opens at once.
const float kCloseMs = param("STRING_CLOSEMS", 0.0f);
// The membranous part whose closure counts as the glottal closure: the moving
// lanes but the last, which carries the posterior chink.
constexpr int kMembranousEnd = kLast;
// Continuity regularization as in block.cc: positions and velocities relax
// toward the mean of the two neighbours along the cord with these time
// constants (ms; 0 = off), the forces mix (1 - s) of their own and s of the
// neighbours' mean; a touching lane's velocity relaxes toward its layer's
// mean velocity with kClosedSmoothMs.
const float kSmoothMs = param("STRING_SMOOTHMS", 43.661322f) /* cost 1814 run1-phon_err */, kVSmoothMs = param("STRING_VSMOOTHMS", 47.542745f) /* cost 1814 run1-phon_err */;
const float kForceSmooth = param("STRING_FSMOOTH", 0.0010746802f) /* cost 1814 run1-phon_err */, kClosedSmoothMs = param("STRING_CSMOOTHMS", 1.4362795f) /* cost 1814 run1-phon_err */;
// The other layer's weight in the neighbour mean (the two along the cord weigh 1 each).
const float kMixLayer = param("STRING_MIXLAYER", 0.007041111f) /* cost 1814 run1-phon_err */;
// Applied-physics FSI upgrades (on by default via PHYS_UPGRADE=1; set PHYS_UPGRADE=0 or STRING_PHYS_FSI=0 for legacy).
const bool kPhysUpgrade = paramFlag("PHYS_UPGRADE", true);
const bool kPhysFsi = paramFlag("STRING_PHYS_FSI", kPhysUpgrade);
const float kPoiseuille = paramPhys("STRING_POISEUILLE", 1.0f, 0.0f, 2.0f);       // laminar Poiseuille viscous drag scale
const float kPelorsonSep = paramPhys("STRING_PELORSON_SEP", 1.15f, 1.01f, 2.0f);  // Pelorson A_sep / A_min separation ratio
const float kHertzRef = paramPhys("STRING_HERTZ_REF", 0.001f, 0.0002f, 0.02f);    // C^1 contact toe scale (cm)
const float kKvShear = paramPhys("STRING_KV_SHEAR", 0.05f, 0.0f, 0.5f);           // Kelvin-Voigt longitudinal shear damping (0.02 until 2026-12-29, see STRING_KAPPA)
constexpr float kMuAir = 1.86e-4f;                                                // air dynamic viscosity (poise)

// The share of the way a value moves toward its target in one step of h
// seconds with a time constant in milliseconds (the 0.001 is ms -> s).
inline float relaxShare(float h, float tauMs) {
  constexpr float kMsToS = 0.001f;
  return std::min(h / (tauMs * kMsToS), 1.0f);
}
template <class A>
void zeroAnchors(A& x) {
  for (int j = 0; j < L; ++j) x[j][0] = x[j][N - 1] = 0;
}
// The weighted mean over the neighbours of each lane; zero at the anchors.
// A row of the 16 lanes as one vector (GCC vector extensions: one AVX-512 register, two AVX2 ones). The lane
// shifts are done in registers: a scalar loop reading x[l - 1] and x[l + 1] from a row just stored as a vector waited
// for the store (store forwarding), and its 14 lanes kept it scalar (2026-11-25: 8.6 % of a render).
typedef float V16 __attribute__((vector_size(64)));
typedef int I16 __attribute__((vector_size(64)));
static_assert(N == 16, "the lane vectors hold 16 lanes");
inline V16 loadRow(const float* r) { V16 v; __builtin_memcpy(&v, r, sizeof v); return v; }
inline void storeRow(float* r, V16 v) { __builtin_memcpy(r, &v, sizeof v); }
// Lane l gets lane l - 1 (lane 0 gets 0), lane l + 1 (lane 15 gets 0).
inline V16 fromLeft(V16 x) { return __builtin_shuffle(x, V16{}, I16{16, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14}); }
inline V16 fromRight(V16 x) { return __builtin_shuffle(x, V16{}, I16{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}); }
// 1 in the lanes 1..14, 0 at the two anchors.
inline V16 innerLanes() { return V16{0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0}; }
// 1 in the membranous lanes kFirst..kMembranousEnd - 1 (their closure is the glottal closure).
inline V16 membranousLanes() {
  V16 m{};
  for (int l = kFirst; l < kMembranousEnd; ++l) m[l] = 1;
  return m;
}
// The sum of the 16 lanes, as a tree (the running sum over the lanes was a chain of 14-32 dependent adds).
inline float sumLanes(V16 x) {
  x += __builtin_shuffle(x, I16{8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7});
  x += __builtin_shuffle(x, I16{4, 5, 6, 7, 0, 1, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15});
  x += __builtin_shuffle(x, I16{2, 3, 0, 1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15});
  x += __builtin_shuffle(x, I16{1, 0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15});
  return x[0];
}
// The open area of the membranous lanes of a row of lane areas.
inline float membranousArea(V16 a, I16 membranous) { return sumLanes(membranous && a > 0 ? a : V16{}); }
inline V16 sqrtV16(V16 x) {
  alignas(64) float a[N];
  storeRow(a, x);
  for (int l = 0; l < N; ++l) a[l] = std::sqrt(a[l] > 0.0f ? a[l] : 0.0f);
  return loadRow(a);
}
inline V16 clamp01(V16 x) {
  x = x < 0.0f ? V16{} : x;
  return x > 1.0f ? V16{} + 1.0f : x;
}
template <class A>
void neighbourMean(const A& x, float (&mean)[L][N]) {
  const float norm = 1.0f / (2.0f + kMixLayer);
  const V16 x0 = loadRow(x[0]), x1 = loadRow(x[1]);
  const I16 inner = innerLanes() > 0;
  for (int j = 0; j < L; ++j) {
    const V16 xj = j == 0 ? x0 : x1, xo = j == 0 ? x1 : x0;
    const V16 m = norm * (fromLeft(xj) + fromRight(xj) + kMixLayer * xo);
    storeRow(mean[j], inner ? m : V16{});
  }
}

__attribute__((noinline)) void traceLine(unsigned mask, float flow, float area) {
  static FILE* trace = [] {
    const char* f = std::getenv("STRING_TRACE");
    return f ? std::fopen(f, "w") : nullptr;
  }();
  static std::atomic<int> traceCount{0};
  if (trace && ((traceCount.fetch_add(1, std::memory_order_relaxed) + 1) & 3) == 0)
    std::fprintf(trace, "%u\t%.1f\t%.5f\n", mask, flow, area);
}

}  // namespace

void StringFolds::reset() {
  for (int j = 0; j < L; ++j)
    for (int l = 0; l < N; ++l) x_[j][l] = v_[j][l] = q_[j][l] = qv_[j][l] = 0;
  for (int l = 0; l < N; ++l) u_[l] = uOut_[l] = prevBl_[l] = prevBlOut_[l] = 0;
  uSum_ = uOutSum_ = area_ = 0;
  for (int l = 0; l < kLanes; ++l) aHeard_[l] = 0;
  p1Lp_ = 0;
  openMask_ = 0;
  wasOpen_ = closedNow_ = false;
}

__attribute__((target_clones("avx512f", "avx2", "default")))
float StringFolds::step(float h, const VocalFolds::Input& in) {
  constexpr float kMovingInv = 1.0 / kMoving;
  const float q = std::max(in.q, 0.2f);
  // Rest slit width per lane (both folds together), plus the posterior chink
  // on the last moving lane.
  if (!restValid_ || in.rest != restIn_ || in.gap != gapIn_) {
    restIn_ = in.rest, gapIn_ = in.gap, restValid_ = true;
    const float restMean = kRestScale * in.rest / kLength;  // area -> width
    for (int l = 0; l < N; ++l)
      restW_[l] = restMean * (kRestFront + (kRestBack - kRestFront) * (l - kFirst + 0.5f) * kMovingInv);
    restW_[kLast] += in.gap / kSeg;
  }
  // Masses and stiffnesses. Stiffness ~ tension^2 (frequencies ~ tension).
  // Per layer: the lowest mode at w0 = 2 pi f0 q from the wall spring (share
  // kWallShare of m w0^2 per lane) and the string tension (the rest: a string
  // of N - 1 intervals with fixed ends has its first mode at
  // w^2 = 4 kS / m sin^2(pi / (2 (N - 1))), on the mean mass).
  const float w0 = 2 * kPi * kNaturalF0 * q;
  const float s1 = std::sin(kPi / (2.0f * (N - 1)));
  // The masses depend only on the layer and the lane (the taper): computed
  // once. (Rebuilt every substep they cost 32 sinf calls per substep, 8 % of
  // a render, 2026-11-05.) Only the stiffnesses and the damping follow q.
  struct Masses { alignas(64) float mass[L][N]; alignas(64) float invMass[L][N]; };
  static const Masses masses = [] {
    Masses t;
    for (int j = 0; j < L; ++j) {
      const float layerMass = kMass * (j == 0 ? 1.0f - kTopMass : kTopMass);
      const float meanMass = layerMass * kMovingInv;
      for (int l = 0; l < N; ++l) {
        const float taper = std::max(1.0f - kTaper + kTaper * std::sin(kPi * (l - kFirst + 0.5f) * kMovingInv), 1e-3f);
        t.mass[j][l] = meanMass * taper;
        t.invMass[j][l] = 1.0f / t.mass[j][l];
      }
    }
    return t;
  }();
  // (pajupilli, singing: CHANGES.md 2026-11-26) lighter folds for a higher voice: every mass x in.mass (the
  // stiffnesses below follow, so the pitch stays the tension's to set). 1: the table itself, bit for bit.
  const float massX = in.mass > 0 ? in.mass : 1.0f;
  Tables& tab = tab_;
  if (!tab.valid || q != tab.q || massX != tab.massX || in.shear != tab.shear || h != tab.h || in.female != tab.female) {
    tab.valid = true, tab.q = q, tab.massX = massX, tab.shear = in.shear, tab.h = h, tab.female = in.female;
    tab.B = kInertance * kMoving / h;
    for (int j = 0; j < L; ++j) {
      for (int l = 0; l < N; ++l) {
        tab.mass[j][l] = massX != 1.0f ? masses.mass[j][l] * massX : masses.mass[j][l];
        tab.invMass[j][l] = massX != 1.0f ? masses.invMass[j][l] / massX : masses.invMass[j][l];
      }
      const float layerMass = massX * kMass * (j == 0 ? 1.0f - kTopMass : kTopMass);
      const float stiff = j == 0 ? 1.0f : kTopStiff;
      const float sqrt_stiff = j == 0 ? 1.0f : std::sqrt(kTopStiff);
      const float meanMass = layerMass * kMovingInv;
      const float kS = (1.0f - kWallShare) * meanMass * w0 * w0 * stiff / (4.0f * s1 * s1);
      tab.kString[j] = kS;
      tab.kShear[j] = kShearRel(in.female) * kWallShare * meanMass * w0 * w0 * stiff;
      if (in.shear != 1.0f) tab.kShear[j] *= in.shear;  // (Input::shear: the layers moving as one edge)
      for (int l = 0; l < N; ++l) {
        tab.kWall[j][l] = kWallShare * tab.mass[j][l] * w0 * w0 * stiff;
        tab.damp[j][l] = 2 * tab.mass[j][l] * w0 * sqrt_stiff;  // x zeta: critical for the lane's total stiffness
        tab.kTotal[j][l] = tab.kWall[j][l] + 4.0f * kS * s1 * s1;  // the lane's share of the lowest mode's stiffness
      }
      // Kelvin-Voigt shear damping along the cord (STRING_KV_SHEAR), under the explicit step's limit for the lightest lane.
      float minMassJ = tab.mass[j][kFirst];
      for (int l = kFirst + 1; l <= kLast; ++l) minMassJ = std::min(minMassJ, tab.mass[j][l]);
      tab.cKv[j] = std::min(kKvShear * kS / w0, 0.12f * minMassJ / h);
    }
    // Symmetric inter-layer shear stiffness (Newton's 3rd law: F_{0->1} = -F_{1->0}) under STRING_PHYS_FSI.
    tab.shearSym = kPhysFsi ? std::sqrt(tab.kShear[0] * tab.kShear[1]) : 0.0f;
  }
  const auto& invMass = tab.invMass;
  const auto& kWall = tab.kWall;
  const auto& damp = tab.damp;
  closedNow_ = false;
  // The slit at each layer and lane: the rest width plus this fold's
  // displacement and its mirror image's.
  alignas(64) float g[L][N];
  for (int j = 0; j < L; ++j)
    for (int l = 0; l < N; ++l) g[j][l] = restW_[l] + 2.0f * x_[j][l];
  // (Input::restLow, restTop: the layers' own rest widths, the registers; 0: the slit as before, bit for bit)
  const bool ownRest = in.restLow != 0.0f || in.restTop != 0.0f;
  if (ownRest)
    for (int l = kFirst; l <= kLast; ++l) g[0][l] += in.restLow, g[1][l] += in.restTop;
  // Areas before the step: each lane channel's narrowest layer.
  alignas(64) float aMin[N];
  const I16 moving = innerLanes() > 0, membranous = membranousLanes() > 0;
  {
    const V16 g0 = loadRow(g[0]), g1 = loadRow(g[1]);
    storeRow(aMin, moving ? kSeg * (g1 < g0 ? g1 : g0) : V16{});
  }
  const float aOld = membranousArea(loadRow(aMin), membranous);
  area_ = aOld;
  airArea_ = membranousArea(loadRow(aMin), moving);
  const float drive = in.ps - in.p1;
  // (Input::plain: the closure without its helpers)
  const bool plain = in.plain;
  const float zetaClosed = plain ? 0.0f : kZetaClosed;
  // (Input::bulge: a singer's own thickening; the knobs' otherwise)
  const float bulge = in.bulge >= 0 ? in.bulge : kBulge, bulgeHz = in.bulge >= 0 ? in.bulgeHz : kBulgeHz(in.female), bulgeZeta = in.bulge >= 0 ? in.bulgeZeta : kBulgeZeta;
  const float supHz = in.shield >= 0 ? in.shieldHz : kP1SupHz;  // (Input::shield: a singer's own share and corner)
  if (h != p1LpH_ || supHz != p1LpHz_) p1LpH_ = h, p1LpHz_ = supHz, p1LpA_ = static_cast<float>(-std::expm1(-2.0 * 3.14159265358979323846 * supHz * h));
  p1Lp_ += p1LpA_ * (in.p1 - p1Lp_);
  const float pRef = (in.shield >= 0 ? in.shield : kP1Sup) * p1Lp_;  // (0 by default: the layers' pressures as before, bit for bit)
  float kappa = in.drive >= 0 ? in.drive : kKappa;  // (Input::drive: a singer's own; the knob's otherwise)
  if (in.depth != 1.0f) kappa *= in.depth;  // (Input::depth: less of the medial surface for the air to act on)
  // Flow per lane channel: implicit step of Lg du/dt = drive - rho/2 u^2 / a^2
  // (u >= 0), each channel with kMoving times the glottal inertance (in
  // parallel they add up to it). The heard flow goes through the rounded area.
  const float B = tab.B;
  // All lanes at once, branch-free (2026-11-13: the lane-by-lane loop with its sqrt, divisions and branches was
  // ~10 % of a render): no libm calls, the sums in a second loop (no -ffast-math, so a sum in the loop would keep it
  // scalar). The two directions of the implicit step share one form: for C >= 0, 2 C / (B + sqrt(B^2 + 4 A C));
  // for C < 0, -2 C / (B + sqrt(B^2 - 4 A C)); both are 2 |C| / (B + sqrt(B^2 + 4 A |C|)).
  // (log1p(e^z) = z + log1p(e^-z): for z <= 0 the shifted softplus is under zero and clamps to 0, so it is only
  // used for 0 < z < 30, with fastmath.h's call-free exp and log1p.)
  // STRING_REVFLOW (1; 0: before 2026-12-13): the solution keeps the sign of C, so air pushed into a sealed tract can
  // flow back (the comments of 2026-11-03 said so, but |C| threw the sign away: the flow was never negative).
  static const bool kRevFlow = param("STRING_REVFLOW", 1.0f) != 0;
  const float B2 = B * B;
  const float closeMix = kCloseMs > 0 ? relaxShare(h, kCloseMs) : 0.0f;
  // Implicit Schur tract-impedance reaction per open lane (LINE_SCHUR_GLOTTIS):
  // cancels identically at steady state (u^{n+1} == u^n) and damps 1-substep acoustic overshoot.
  float zLane = 0.0f;
  if (in.tractZ > 0.0f) {
    int nOpen = 0;
    for (int l = kFirst; l <= kLast; ++l) nOpen += aMin[l] > 0.0f ? 1 : 0;
    zLane = in.tractZ * static_cast<float>(std::max(nOpen, 1));
  }
  alignas(64) float rPoisLane[N] = {};
  if (!kPhysFsi && zLane == 0.0f) {
    for (int l = 0; l < N; ++l) {  // all 16 lanes (whole vectors); the two anchors keep their zeros
      const bool moving = l >= kFirst && l <= kLast;
      const float a = aMin[l];
      const bool open = a > 0;
      const float aa = open ? a : 1.0f;
      const float A = kRhoOver2Cd2 / (aa * aa + 1e-12f);
      // (either direction: with the flow clamped at zero, air pushed into a
      // sealed mouth by the closure's own transient could never return, the
      // cavity sat at 1.3x the lung pressure and the folds were held 0.5 cm^2
      // open through every b, d, g, 2026-11-03)
      const float Cs = B * u_[l] + drive, C = std::fabs(Cs);
      const float uMag = 2 * C / (B + std::sqrt(B2 + 4 * A * C));
      const float uNew = kRevFlow && Cs < 0 ? -uMag : uMag;  // (STRING_REVFLOW 0: |C|, the flow never reversed, before 2026-12-13)
      u_[l] = open ? uNew : 0.0f;
      float af = heardArea(a, plain);
      // The heard channel closes no faster than kCloseMs (it opens at once):
      // the area lags, so the flow still answers the pressure instantly (a lag
      // on the flow itself ran away against the sealed tract of a b, 2026-11-01).
      if (kCloseMs > 0) {
        const float h0 = aHeard_[l];
        af = af < h0 ? h0 + (af - h0) * closeMix : af;
        aHeard_[l] = moving ? af : h0;
      }
      const float A2 = kRhoOver2Cd2 / (af * af + 1e-12f);
      const float C2s = B * uOut_[l] + drive, C2 = std::fabs(C2s);
      const float uoMag = 2 * C2 / (B + std::sqrt(B2 + 4 * A2 * C2));
      const float uo = kRevFlow && C2s < 0 ? -uoMag : uoMag;
      uOut_[l] = moving && af > 0.0f ? uo : 0.0f;
    }
  } else {
    // Physics FSI / Schur glottal flow: area-dependent lane inertance (~1/a around mean 0.002 cm^2),
    // laminar Poiseuille viscous drag over narrow slit throat kLayer (with mucosal floor 0.001 cm^2),
    // and implicit Schur tract wave impedance (on both LHS and RHS so DC is unbiased).
    constexpr float kPoisCoeff = 12.0f * kMuAir * kLayer * kSeg * kSeg;
    const float poisScale = kPhysFsi ? kPoiseuille * kPoisCoeff * in.viscous : 0.0f;  // (Input::viscous: from pajupilli's copy, the singers')
    for (int l = 0; l < N; ++l) {
      const bool moving = l >= kFirst && l <= kLast;
      const float a = aMin[l];
      const bool open = a > 0;
      const float aa = open ? a : 1.0f;
      const float A = kRhoOver2Cd2 / (aa * aa + 1e-12f);
      // C^inf smooth area-dependent glottal inertance in [0.65 B, 1.50 B] (no hard clamp kinks
      // that would inject 4-8 kHz buzz when differentiated by conservative d(L_g u)/dt below).
      const float Bl = kPhysFsi ? B * (0.65f + 0.85f * 0.0020f / (std::max(aa, 0.0f) + 0.0020f)) : B;
      const float aPois = aa + 0.001f;
      const float rPois = open && poisScale > 0.0f ? poisScale / (aPois * aPois * aPois) : 0.0f;
      rPoisLane[l] = rPois;
      const float bLhs = Bl + rPois + zLane;
      // Conservative glottal momentum d(L_g u)/dt = (L_g^{n+1} u^{n+1} - L_g^n u^n) / h
      // uses previous-step Bl on the RHS so time-varying L_g(a) neither injects nor destroys momentum.
      const float bPrev = prevBl_[l] > 0.0f ? prevBl_[l] : Bl;
      const float bRhs = bPrev + zLane;
      const float Cs = bRhs * u_[l] + drive, C = std::fabs(Cs);
      const float uMag = 2.0f * C / (bLhs + std::sqrt(bLhs * bLhs + 4.0f * A * C));
      const float uNew = kRevFlow && Cs < 0 ? -uMag : uMag;
      u_[l] = open ? uNew : 0.0f;
      prevBl_[l] = open ? Bl : 0.0f;

      float af = heardArea(a, plain);
      if (kCloseMs > 0) {
        const float h0 = aHeard_[l];
        af = af < h0 ? h0 + (af - h0) * closeMix : af;
        aHeard_[l] = moving ? af : h0;
      }
      const float A2 = kRhoOver2Cd2 / (af * af + 1e-12f);
      const float Bl2 = kPhysFsi ? B * (0.65f + 0.85f * 0.0020f / (std::max(af, 0.0f) + 0.0020f)) : B;
      const float aPois2 = af + 0.001f;
      const float rPois2 = af > 0.0f && poisScale > 0.0f ? poisScale / (aPois2 * aPois2 * aPois2) : 0.0f;
      const float bLhs2 = Bl2 + rPois2 + zLane;
      const float bPrev2 = prevBlOut_[l] > 0.0f ? prevBlOut_[l] : Bl2;
      const float bRhs2 = bPrev2 + zLane;
      const float C2s = bRhs2 * uOut_[l] + drive, C2 = std::fabs(C2s);
      const float uoMag = 2.0f * C2 / (bLhs2 + std::sqrt(bLhs2 * bLhs2 + 4.0f * A2 * C2));
      const float uo = kRevFlow && C2s < 0 ? -uoMag : uoMag;
      uOut_[l] = moving && af > 0.0f ? uo : 0.0f;
      prevBlOut_[l] = (moving && af > 0.0f) ? Bl2 : 0.0f;
    }
  }
  openMask_ = 0;
  for (int l = kFirst; l <= kLast; ++l) openMask_ |= (aMin[l] > 0 ? 1u : 0u) << l;
  uSum_ = sumLanes(moving ? loadRow(u_) : V16{});
  uOutSum_ = sumLanes(moving ? loadRow(uOut_) : V16{});
  {
    // Debug: PUHUJA_STRING_TRACE=file writes the glottal area (cm^2, the lanes' minima summed) every 4th substep.
    static FILE* strace = std::getenv("PUHUJA_STRING_TRACE") ? std::fopen(std::getenv("PUHUJA_STRING_TRACE"), "w") : nullptr;
    static std::atomic<long> scount{0};
    if (strace && (scount.fetch_add(1, std::memory_order_relaxed) & 3) == 0) {
      float aTot = 0;
      for (int l = kFirst; l <= kLast; ++l) aTot += std::max(aMin[l], 0.0f);
      std::fprintf(strace, "%.5f\t%d\t%.5f\n", aTot, __builtin_popcount(openMask_), uOutSum_);  // (heard flow since 2026-11-07)
    }
  }
  // Air pressure on each layer's surface: in an open lane the Bernoulli
  // pressure at its own width down to the narrowest layer, the tract pressure
  // above it (separated flow); in a shut lane the full subglottal pressure
  // below the first closed layer, the tract pressure from there up.
  // (Whole rows, branch-free: the lane-by-lane branches were 7 % of a render, 2026-11-25.)
  alignas(64) float fAir[L][N];
  {
    const V16 g0 = loadRow(g[0]), g1 = loadRow(g[1]), a = loadRow(aMin), u = loadRow(u_);
    const V16 ps = V16{} + in.ps, p1 = V16{} + in.p1;
    const I16 moving = innerLanes() > 0, shut = a <= 0, oneNarrower = g1 < g0;
    // Smooth Pelorson flow-separation transition across A_sep / A_min in [1.0, kPelorsonSep] (STRING_PHYS_FSI).
    V16 sepFwd{}, sepRev{};
    if (kPhysFsi) {
      const float invSepSpan = 1.0f / (kPelorsonSep - 1.0f);
      const V16 g0Safe = g0 < 1e-5f ? V16{} + 1e-5f : g0;
      const V16 g1Safe = g1 < 1e-5f ? V16{} + 1e-5f : g1;
      const V16 tFwd = clamp01((g1 / g0Safe - 1.0f) * invSepSpan);
      sepFwd = tFwd * tFwd * (3.0f - 2.0f * tFwd);
      const V16 tRev = clamp01((g0 / g1Safe - 1.0f) * invSepSpan);
      sepRev = tRev * tRev * (3.0f - 2.0f * tRev);
    }
    for (int j = 0; j < L; ++j) {
      const V16 gj = j == 0 ? g0 : g1;
      // A shut lane: the subglottal pressure below the first closed layer, the tract's from there up.
      const V16 pShut = j == 0 ? (g0 <= 0 ? p1 : ps) : p1;
      const V16 w = kSeg * gj;
      const V16 vel = u / (w < 1e-6f ? V16{} + 1e-6f : w);
      const I16 rev = kRevFlow ? (u < 0.0f) : I16{};
      // Include half the intra-glottal Poiseuille viscous pressure drop (Ishizaka-Flanagan Eq. 9/22)
      // so viscous flow throttling doesn't artificially pressurize the slit and blow the folds open.
      const V16 uAbs = u < 0.0f ? -u : u;
      const V16 pVisc = kPhysFsi ? 0.5f * loadRow(rPoisLane) * uAbs : V16{};
      const V16 pBelow = (rev ? p1 : ps) - 0.5f * kRho * vel * vel - pVisc;  // (reversed: upstream is the tract)
      const V16 pFwd = j == 0 ? pBelow : (kPhysFsi ? pBelow + sepFwd * (p1 - pBelow) : (oneNarrower ? pBelow : p1));
      const V16 pRev = j == 1 ? pBelow : (kPhysFsi ? pBelow + sepRev * (ps - pBelow) : (oneNarrower ? ps : pBelow));
      const V16 pOpen = rev ? pRev : pFwd;
      const V16 p = shut ? pShut : pOpen;
      storeRow(fAir[j], (moving ? p - pRef : V16{}) * kSeg * kLayer * kappa);
    }
  }
  // Forces, lane by lane: the wall spring, the string tension to the two
  // neighbours (the anchors are zero lanes, so the row shifted by one lane is
  // always right), the shear to the other layer, the collision spring with
  // the wall and its extra damping while touching.
  alignas(64) float force[L][N];
  {
    const V16 x0 = loadRow(x_[0]), x1 = loadRow(x_[1]);
    for (int j = 0; j < L; ++j) {
      const V16 x = j == 0 ? x0 : x1, xo = j == 0 ? x1 : x0, gap = loadRow(g[j]), kW = loadRow(kWall[j]);
      const float kS = tab.kString[j], kSh = kPhysFsi ? tab.shearSym : tab.kShear[j];
      const I16 touching = gap < 0;
      const V16 kTotal = loadRow(tab.kTotal[j]);
      const float kColl = in.collision != 1.0f ? kCollision * in.collision : kCollision;  // (Input::collision: the contact softer or stiffer)
      V16 coll, zeta;
      if (kPhysFsi) {
        // Smooth C^1 contact toe + Hunt-Crossley continuous closed damping:
        // F_coll = kColl * kTotal * d^2 / sqrt(d^2 + d_ref^2),
        // zeta_coll = zetaClosed * d / sqrt(d^2 + d_ref^2) (zero force, slope, and damping jump at touchdown).
        const float hertzRef2 = kHertzRef * kHertzRef;
        if (bulge > 0) {
          const V16 q = loadRow(q_[j]), qv = loadRow(qv_[j]), im = loadRow(invMass[j]);
          // Gate contact on actual midline overlap (touching: gap < 0) so underdamped q < 0 cannot push across open air.
          const V16 squeeze = touching ? (-0.5f * gap - bulge * q) : V16{};
          const V16 posSq = squeeze > 0.0f ? squeeze : V16{};
          const V16 invHyp = (V16{} + 1.0f) / sqrtV16(posSq * posSq + hertzRef2);
          coll = kColl * kTotal * (posSq * posSq) * invHyp;
          zeta = V16{} + kZeta[j] + (zetaClosed * posSq) * invHyp;
          const float w = 6.2831853f * bulgeHz;
          const V16 qvNew = qv + h * (bulge * coll * im - w * w * q - 2.0f * bulgeZeta * w * qv);
          storeRow(qv_[j], qvNew);
          storeRow(q_[j], q + h * qvNew);
        } else {
          const V16 delta = -0.5f * (0.0f < gap ? V16{} : gap);
          const V16 invHyp = (V16{} + 1.0f) / sqrtV16(delta * delta + hertzRef2);
          coll = kColl * kTotal * (delta * delta) * invHyp;
          zeta = V16{} + kZeta[j] + (zetaClosed * delta) * invHyp;
        }
      } else {
        coll = -kColl * kTotal * (0.0f < gap ? V16{} : gap) * 0.5f;  // (std::min(gap, 0.0f))
        if (bulge > 0) {
          const V16 q = loadRow(q_[j]), qv = loadRow(qv_[j]), im = loadRow(invMass[j]);
          const V16 squeeze = touching ? (-0.5f * gap - bulge * q) : V16{};
          coll = kColl * kTotal * (squeeze > 0 ? squeeze : V16{});
          const float w = 6.2831853f * bulgeHz;
          const V16 qvNew = qv + h * (bulge * coll * im - w * w * q - 2.0f * bulgeZeta * w * qv);
          storeRow(qv_[j], qvNew);
          storeRow(q_[j], q + h * qvNew);
        }
        zeta = touching ? V16{} + (kZeta[j] + zetaClosed * 1.0f) : V16{} + (kZeta[j] + zetaClosed * 0.0f);
      }
      const V16 vj = loadRow(v_[j]);
      V16 f = loadRow(fAir[j]) + coll - kW * x - zeta * loadRow(damp[j]) * vj +
              kS * (fromLeft(x) - 2 * x + fromRight(x)) + kSh * (xo - x);
      if (kPhysFsi && kKvShear > 0.0f) {
        // Passive Kelvin-Voigt longitudinal viscoelastic shear damping along the cord,
        // replacing the ad-hoc post-step smoothers with a strictly dissipative force.
        f += tab.cKv[j] * (fromLeft(vj) - 2.0f * vj + fromRight(vj));
      }
      storeRow(force[j], f);
    }
  }
  zeroAnchors(force);
  // Continuity of the forces (replaced by Hertzian contact + Kelvin-Voigt shear when STRING_PHYS_FSI is active).
  if (kForceSmooth > 0 && !plain && !kPhysFsi) {
    alignas(64) float mean[L][N];
    neighbourMean(force, mean);
    const float keep = 1.0f - kForceSmooth;
    for (int j = 0; j < L; ++j)
      for (int l = 0; l < N; ++l) force[j][l] = keep * force[j][l] + kForceSmooth * mean[j][l];
  }
  for (int j = 0; j < L; ++j)
    for (int l = 0; l < N; ++l) v_[j][l] += h * force[j][l] * invMass[j][l];
  zeroAnchors(v_);
  // Continuity of the velocities.
  if (kVSmoothMs > 0 && !kPhysFsi) {
    const float mix = relaxShare(h, kVSmoothMs);
    alignas(64) float mean[L][N];
    neighbourMean(v_, mean);
    for (int j = 0; j < L; ++j)
      for (int l = 0; l < N; ++l) v_[j][l] += mix * (mean[j][l] - v_[j][l]);
    zeroAnchors(v_);
  }
  // Closed lanes share their layer's velocity.
  if (kClosedSmoothMs > 0 && !plain && !kPhysFsi) {
    const float mix = relaxShare(h, kClosedSmoothMs);
    for (int j = 0; j < L; ++j) {
      const float m = sumLanes(moving ? loadRow(v_[j]) : V16{}) * kMovingInv;
      for (int l = 0; l < N; ++l) {
        const float touching = g[j][l] < 0 ? 1.0f : 0.0f;
        v_[j][l] += touching * mix * (m - v_[j][l]);
      }
    }
    zeroAnchors(v_);
  }
  {
    const V16 v0 = loadRow(v_[0]), v1 = loadRow(v_[1]);
    storeRow(x_[0], loadRow(x_[0]) + h * v0);
    storeRow(x_[1], loadRow(x_[1]) + h * v1);
    surface_ = sumLanes(2.0f * kSeg * kLayer * v0 + 2.0f * kSeg * kLayer * v1);  // both folds
  }
  // Continuity of the positions.
  if (kSmoothMs > 0 && !kPhysFsi) {
    const float mix = relaxShare(h, kSmoothMs);
    alignas(64) float mean[L][N];
    neighbourMean(x_, mean);
    for (int j = 0; j < L; ++j)
      for (int l = 0; l < N; ++l) x_[j][l] += mix * (mean[j][l] - x_[j][l]);
    zeroAnchors(x_);
  }
  // The membranous area after the step.
  float aNew;
  alignas(64) float aPost[N];
  {
    const V16 r = loadRow(restW_);
    V16 w0 = r + 2.0f * loadRow(x_[0]), w1 = r + 2.0f * loadRow(x_[1]);
    if (ownRest) w0 += moving ? V16{} + in.restLow : V16{}, w1 += moving ? V16{} + in.restTop : V16{};
    const V16 aV = kSeg * (w1 < w0 ? w1 : w0);
    storeRow(aPost, aV);
    aNew = membranousArea(aV, membranous);
  }
  // Debug: STRING_TRACE=file writes, once per output sample (every 4th step),
  // the open-lane mask, the flow and the membranous area.
  traceLine(openMask_, uSum_, aNew);
  const bool open = aNew > 0;
  if (wasOpen_ && !open) {
    closedNow_ = true;
    float f = 0.0f;
    for (int l = kFirst; l < kMembranousEnd; ++l)
      if (aMin[l] > 0 && aPost[l] <= 0) f = std::max(f, aMin[l] / (aMin[l] - aPost[l]));
    closeFrac_ = f > 0 ? std::clamp(f, 0.0f, 1.0f) : 1.0f;
  }
  wasOpen_ = open;
  return uOutSum_ + kSurface * surface_;
}

float stringFoldShear(bool female) { return kShearRel(female); }

}  // namespace puhuja
