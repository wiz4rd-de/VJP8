// R-E1 rates, latency and control-voltage smoothing.
#include <catch_amalgamated.hpp>

#include <cmath>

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
// Time for a one-pole step from a to b to cover 63.2 %, from the per-control-step values.
double stepTau(Rig& r, int field, int from, int to) {
  r.setB(field, from);
  r.seconds(2.0);
  r.toBoundary();
  r.setB(field, to);
  const double target = from + (to - from) * (1.0 - std::exp(-1.0));
  const double dt = k::kControlStep / r.fs;
  double prev = r.eng->halves[kUpper].smooth[field];
  for (int step = 0; step < 100000; ++step) {
    r.render(k::kControlStep);
    const double cur = r.eng->halves[kUpper].smooth[field];
    if ((to > from && cur >= target) || (to < from && cur <= target)) {
      // the value after the first boundary corresponds to one step of smoothing
      const double frac = (target - prev) / (cur - prev);
      return (step + frac) * dt;
    }
    prev = cur;
  }
  return -1.0;
}
}  // namespace

TEST_CASE("AC-E1.2 control-voltage smoothing and unsmoothed fields", "[engine][E1]") {
  Rig r(96000.0);
  CHECK(stepTau(r, B_VCF_FREQ, 0, 255) == Catch::Approx(0.010).epsilon(0.05));
  CHECK(stepTau(r, B_LFO_RATE, 0, 255) == Catch::Approx(0.150).epsilon(0.05));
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
}
