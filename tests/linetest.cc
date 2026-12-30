// The transmission line against tube theory: a uniform tube, closed at the glottis and open at the lips, resonates at
// (2n - 1) c / 4 (L + d), d = 0.82 r the lips' end correction. A small flow pulse goes in at the glottis and the response is read at
// the lips; the first three peaks must stand within kTolerance of theory for two lengths. (make linetest)
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "../line.h"  // (not -I.: the project's string.h would hide the system's)
#include "../rng.h"

int main() {
  using puhuja::TransmissionLine;
  constexpr double kPi = 3.14159265358979323846, kSpeed = TransmissionLine::kC;  // cm/s: the same air as the line's
  constexpr double kTolerance = 0.04;  // losses and the walls move the resonances from the ideal tube's
  constexpr float kFs = 48000.0f, kArea = 3.0f;
  int bad = 0;
  for (const float length : {17.5f, 14.5f}) {
    TransmissionLine line;
    line.init(length, kFs);
    line.setAreas(std::vector<float>(line.sections(), kArea), false);
    const int rate = static_cast<int>(kFs) * TransmissionLine::kSubsteps;
    std::vector<double> y(rate / 5);  // 0.2 s
    for (size_t i = 0; i < y.size(); ++i) {
      line.substep(i < 8 ? 1.0f : 0.0f);  // 42 us: flat to well above 3 kHz, far below any jet noise
      y[i] = line.radiated();
    }
    auto level = [&](double hz) {
      std::complex<double> s = 0, w = std::polar(1.0, -2 * kPi * hz / rate), z = 1;
      for (double v : y) s += v * z, z *= w;
      return std::abs(s);
    };
    const double effective = length + 0.82 * std::sqrt(kArea / kPi);
    for (int n = 1; n <= 3; ++n) {
      const double want = (2 * n - 1) * kSpeed / (4 * effective);
      double best = 0, at = 0;
      for (double hz = want - 220; hz <= want + 220; hz += 2)
        if (const double l = level(hz); l > best) best = l, at = hz;
      const double off = at / want - 1;
      const bool ok = std::fabs(off) <= kTolerance;
      std::printf("linetest: tube %.1f cm, resonance %d: %.0f Hz, theory %.0f Hz (%+.1f %%) %s\n", length, n, at, want, 100 * off, ok ? "ok" : "FAILED");
      bad += !ok;
    }
  }
  // Passive: with no more flow in, what is left in the tube only dies away. Stable: a narrow constriction slid from the glottis to
  // the lips of a short tract under a random, far too strong flow gives finite pressures that die away once the tube is open.
  for (const bool narrow : {false, true}) {
    TransmissionLine line;
    line.init(narrow ? 11.0f : 17.5f, kFs);
    const int n = line.sections(), window = static_cast<int>(kFs) * TransmissionLine::kSubsteps / 50;  // 20 ms
    std::vector<float> area(n, kArea);
    line.setAreas(area, false);
    puhuja::Rng rng(1);
    double peak = 0, energy[5] = {};
    bool finite = true;
    for (int i = 0; i < 25 * window; ++i) {
      const bool driven = i < 20 * window;
      if (narrow && driven && i % TransmissionLine::kSubsteps == 0) {
        const int at = static_cast<int>(static_cast<int64_t>(i) * n / (20 * window));
        for (int k = 0; k < n; ++k) area[k] = std::abs(k - at) <= 1 ? 0.001f : kArea;
        line.setAreas(area);
      }
      if (i == 20 * window) line.setAreas(std::vector<float>(n, kArea));  // open again: a shut tube rightly keeps its pressure
      const float p = line.substep(driven ? 1000.0f * (2.0f * static_cast<float>(rng.uniform()) - 1.0f) : 0.0f);
      finite = finite && std::isfinite(p) && std::isfinite(line.radiated());
      peak = std::max(peak, static_cast<double>(std::fabs(p)));
      if (!driven) energy[i / window - 20] += static_cast<double>(p) * p;
    }
    bool dies = true;
    for (int k = 1; k < 5; ++k) dies = dies && energy[k] < energy[k - 1];
    const bool ok = finite && dies;
    std::printf("linetest: %s, glottal pressure at most %.3g dyn/cm^2, over 80 ms of silence %.0f dB: %s\n",
                narrow ? "moving constriction" : "uniform tube", peak, 10 * std::log10((energy[4] + 1e-30) / (energy[0] + 1e-30)), ok ? "ok" : "FAILED");
    bad += !ok;
  }
  return bad != 0;
}
