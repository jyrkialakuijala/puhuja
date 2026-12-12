// Physical voice source: a two-mass model of the vocal folds (Ishizaka &
// Flanagan 1972) with the airflow through the glottis, coupled to the vocal
// tract through the pressure the tract builds up above the folds.
//
// Each fold is a lower mass m1 and an upper mass m2 on springs (k1, k2),
// coupled by kc, moving sideways (x > 0 opens). The glottis is two slits,
// a_i = rest_i + 2 L x_i; the flow goes through the narrower one. The air
// in the tract has inertia (inertance), so the flow U lags the pressure:
//
//   L dU/dt = (Ps - P1) - rho/2 (U / a_min)^2       (a_min > 0, else U = 0)
//
// and pushes the lower masses apart (Bernoulli pressure in the glottis);
// when the folds touch, a stiff collision spring and extra damping act.
// Units: CGS (g, cm, s; pressures in dyn/cm^2, flow in cm^3/s).
#ifndef PUHUJA_FOLDS_H_
#define PUHUJA_FOLDS_H_

namespace puhuja {

class VocalFolds {
 public:
  static constexpr bool kOwnChink = false;
  struct Input {
    float ps;       // pressure below the glottis minus above it (static part)
    float p1;       // acoustic pressure just above the folds (tract feedback)
    float q;        // tension: scales all oscillation frequencies (1 = rest)
    float rest;     // rest area of each slit (cm^2); <= 0 pressed together
    float gap = 0;  // posterior chink (cm^2), for models that place it (the two-mass has it in rest)
    float mass = 1;  // (pajupilli, singing: CHANGES.md 2026-11-26) the folds' mass x this (the string folds; 1: as built)
    // (pajupilli, singing: CHANGES.md 2026-11-26, the tract shield) the share of p1, low-passed at shieldHz, taken off
    // every layer's pressure (the string folds; < 0: STRING_P1SUP and STRING_P1SUP_HZ, as built)
    float shield = -1, shieldHz = 0;
    // (pajupilli, singing: CHANGES.md 2026-11-29) the collision's thickening for this voice; bulge < 0: the knobs'.
    float bulge = -1, bulgeHz = 600, bulgeZeta = 0.2f;
    bool female = false;  // the voice, for the knobs with a value per voice (VoiceKnob: STRING_BULGE_HZ)
  };

  void reset();
  // Advance by dt seconds; returns the glottal flow U (cm^3/s).
  float step(float dt, const Input& in);
  float flow() const { return u_; }
  float area() const;  // current open area (cm^2), 0 when closed
  // True once per cycle, at the moment the folds close.
  bool closedNow() const { return closedNow_; }
  // When closedNow(): where in the last step the opening reached zero
  // (0..1 of dt, interpolated between the substeps), for sub-sample timing.
  float closeFraction() const { return closeFrac_; }

 private:
  float x1_ = 0, v1_ = 0, x2_ = 0, v2_ = 0;
  float u_ = 0;
  float uOut_ = 0;  // the flow heard: through the rounded area (see step)
  float p1Lp_ = 0, p1LpH_ = 0, p1LpA_ = 0;  // the low-passed tract pressure on the superior surface (FOLDS_P1SUP)
  float rest_ = 0.05f;
  bool wasOpen_ = false, closedNow_ = false;
  float closeFrac_ = 0;
};

}  // namespace puhuja

#endif  // PUHUJA_FOLDS_H_
