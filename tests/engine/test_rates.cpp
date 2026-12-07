// R-E1 rates, latency and control-voltage smoothing.
#include <catch_amalgamated.hpp>

#include <cmath>

#include "jp/laws.h"
#include "support/dsp.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

TEST_CASE("AC-E1.1 decimator latency equals latencySamples()", "[engine][E1]") {
  for (double fs : {44100.0, 48000.0, 96000.0}) {
    for (int os : {2, 4}) {
      Rig r(fs, os);
      r.render(1000);
      std::vector<double> imp(4000 * os, 0.0);
      const size_t at = 100;  // host samples after the injection starts
      imp[at * os] = 1.0;
      r.inject(0, TAP_VOICE_OUT, imp);
      std::vector<double> L, R;
      r.render(2000, &L, &R);
      size_t peak = 0;
      for (size_t i = 0; i < L.size(); ++i)
        if (std::fabs(L[i]) > std::fabs(L[peak])) peak = i;
      INFO("fs " << fs << " os " << os << " peak " << peak << " latency " << r.inst->latencySamples());
      CHECK(std::fabs(static_cast<double>(peak) - static_cast<double>(at + r.inst->latencySamples())) <= 1.0);
      CHECK(L == R);
    }
  }
}

namespace {
// Steps byte `field` from a to b at a control boundary, checks the smoothed value at every
// control step over 5 tau (at least 8 steps) against the one-pole step with time constant tau, and returns the
// measured time to 63.2 % of the interval.
double stepTau(Rig& r, int field, int from, int to, double tau) {
  r.setB(field, from);
  r.seconds(3.0);
  r.toBoundary();
  r.setB(field, to);
  const double target = from + (to - from) * (1.0 - std::exp(-1.0));
  const double dt = k::kControlStep / r.fs;
  double prev = r.eng->halves[kUpper].smooth[field];
  double measured = -1.0, worst = 0.0;
  const int steps = std::max(8, static_cast<int>(5.0 * tau / dt));  // B0's tau is shorter than a control step
  for (int step = 0; step < steps; ++step) {
    r.render(k::kControlStep);
    const double cur = r.eng->halves[kUpper].smooth[field];
    // the value after the n-th control step since the change
    const double ideal = to + (from - to) * std::exp(-(step + 1) * dt / tau);
    worst = std::max(worst, std::fabs(cur - ideal));
    if (measured < 0.0 && ((to > from && cur >= target) || (to < from && cur <= target)))
      measured = (step + (target - prev) / (cur - prev)) * dt;
    prev = cur;
  }
  INFO("worst deviation from the one-pole step " << worst << " (bytes)");
  CHECK(worst < 0.01);
  return measured;
}
}  // namespace

TEST_CASE("AC-E1.2 control-voltage smoothing and unsmoothed fields", "[engine][E1]") {
  Rig r(96000.0);
  CHECK(stepTau(r, B_VCF_FREQ, 0, 255, 0.010) == Catch::Approx(0.010).epsilon(0.05));
  // B0: tau = 0.25 ms is shorter than the 0.333 ms control step at 96 kHz, so only the value after each
  // control step is checked (inside stepTau, within 0.01 byte: 187.78, 237.28, 250.33, ...); the
  // interpolated 63 % time would read 0.29 ms.
  stepTau(r, B_LFO_RATE, 0, 255, 0.00025);
  // A switch field and B6 take their new value at the next control boundary.
  r.toBoundary();
  r.render(5);
  r.setW(W_VCO1_WAVE, 3);
  r.setB(B_VCO2_RANGE, 170);
  r.render(k::kControlStep - 5);  // up to the boundary: the next sample starts a control step
  CHECK(r.eng->halves[kUpper].ctl.w[W_VCO1_WAVE] == 1);
  CHECK(r.eng->halves[kUpper].smooth[B_VCO2_RANGE] == 85.0);
  r.render(1);  // the boundary's control step runs before this sample
  CHECK(r.eng->halves[kUpper].ctl.w[W_VCO1_WAVE] == 3);
  CHECK(r.eng->halves[kUpper].smooth[B_VCO2_RANGE] == 170.0);
  // The envelope times A, D, R take their voltage byte at the next control boundary; S keeps 10 ms.
  r.toBoundary();
  r.render(5);
  r.setB(B_ENV1_A, 128);
  r.setB(B_ENV2_R, 255);
  r.render(k::kControlStep - 5);
  CHECK(r.eng->halves[kUpper].smooth[B_ENV1_A] == 0.0);
  r.render(1);
  CHECK(r.eng->halves[kUpper].smooth[B_ENV1_A] == law::volt(B_ENV1_A, 128.0));
  CHECK(r.eng->halves[kUpper].smooth[B_ENV2_R] == 255.0);
  CHECK(stepTau(r, B_ENV1_S, 0, 255, 0.010) == Catch::Approx(0.010).epsilon(0.05));
}
