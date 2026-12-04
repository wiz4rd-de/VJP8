// R-E2 levels and R-E6 noise.
#include <catch_amalgamated.hpp>

#include <cmath>

#include "support/dsp.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

TEST_CASE("AC-E2.1 square levels at the mixer, voice and engine outputs", "[engine][E2]") {
  Rig r(96000.0);
  r.setW(W_VCO1_WAVE, 3);  // square
  r.seconds(1.0);
  r.play(0, 60);
  r.seconds(1.0);
  std::vector<double> mix, voice, L, R;
  r.capture(0, TAP_MIXER, mix);
  r.capture(0, TAP_VOICE_OUT, voice);
  r.seconds(1.0, &L, &R);
  const double os = r.osRate();
  const double f = crossingFrequency(mix, 0, mix.size(), os, true);
  REQUIRE(f == Catch::Approx(261.6256).epsilon(0.001));
  // Plateaus: mean of the middle half of each half-period.
  const double T = os / f;
  double hiSum = 0, loSum = 0;
  int hiN = 0, loN = 0;
  for (size_t i = 1; i < mix.size(); ++i) {
    if (!(mix[i - 1] < 0.0 && mix[i] >= 0.0)) continue;
    const double t0 = static_cast<double>(i - 1) + mix[i - 1] / (mix[i - 1] - mix[i]);
    if (t0 + T >= mix.size()) break;
    for (size_t j = static_cast<size_t>(t0 + T / 8); j < static_cast<size_t>(t0 + 3 * T / 8); ++j) {
      hiSum += mix[j];
      ++hiN;
    }
    for (size_t j = static_cast<size_t>(t0 + 5 * T / 8); j < static_cast<size_t>(t0 + 7 * T / 8); ++j) {
      loSum += mix[j];
      ++loN;
    }
  }
  CHECK(hiSum / hiN == Catch::Approx(1.0).epsilon(0.01));
  CHECK(loSum / loN == Catch::Approx(-1.0).epsilon(0.01));
  const double aVoice = toneAmplitude(voice, 0, voice.size(), os, f);
  CHECK(aVoice == Catch::Approx(0.382).epsilon(0.02));
  const double aOut = toneAmplitude(L, 0, L.size(), r.fs, f);
  CHECK(std::fabs(20.0 * std::log10(aOut / 0.0802)) <= 0.3);
  CHECK(L == R);
}

TEST_CASE("AC-E2.2 noise level, sharing within a half, independence between halves", "[engine][E2]") {
  Rig r(48000.0);
  r.setB(B_MIX, 255);
  r.setW(W_VCO2_WAVE, 3);  // noise
  r.seconds(1.0);
  std::vector<double> mix[8];
  for (int v = 0; v < 8; ++v) {
    mix[v].reserve(1000000);
    r.capture(v, TAP_MIXER, mix[v]);
  }
  r.seconds(10.0);
  const size_t n = mix[0].size();
  REQUIRE(n == 960000);
  CHECK(rms(mix[0], 0, n) == Catch::Approx(0.167).epsilon(0.05));
  double peak = 0.0;
  for (auto& m : mix)
    for (double x : m) peak = std::max(peak, std::fabs(x));
  CHECK(peak < 1.0);
  CHECK(peak <= 0.58);
  auto corr = [&](const std::vector<double>& a, const std::vector<double>& b) {
    double ab = 0, aa = 0, bb = 0;
    for (size_t i = 0; i < n; ++i) {
      ab += a[i] * b[i];
      aa += a[i] * a[i];
      bb += b[i] * b[i];
    }
    return ab / std::sqrt(aa * bb);
  };
  for (int v = 1; v < 4; ++v) CHECK(corr(mix[0], mix[v]) > 0.999);
  for (int v = 5; v < 8; ++v) CHECK(corr(mix[4], mix[v]) > 0.999);
  CHECK(std::fabs(corr(mix[0], mix[4])) < 0.05);
}
