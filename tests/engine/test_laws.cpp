// Slider laws (SPEC R-E16): the pot stage and the control stage (AC-E16.1, AC-E16.2).
#include <catch_amalgamated.hpp>
#include <algorithm>
#include <cmath>

#include "jp/laws.h"

using namespace vsx8;

TEST_CASE("AC-E16.1 pot-stage curves", "[engine][E16]") {
  const double bytes[] = {0, 64, 128, 191, 255};
  const double delay[] = {0.0, 0.413203, 0.635841, 0.803377, 1.0};
  const double lfoMod[] = {0.047654, 0.198664, 0.338723, 0.541779, 1.0};
  const double envMod[] = {0.053030, 0.290701, 0.528372, 0.762329, 1.0};
  const double envTime[] = {0.0, 0.464977, 0.674889, 0.820725, 1.0};
  for (int i = 0; i < 5; ++i) {
    const double x = bytes[i] / 255.0;
    INFO("byte " << bytes[i]);
    CHECK(law::potPullUp(x, k::kPotDelayPullUpOhm) == Catch::Approx(delay[i]).margin(1e-6));
    CHECK(law::potLoaded(x, k::kPotLfoModBaseOhm, k::kPotLfoModLoadOhm) == Catch::Approx(lfoMod[i]).margin(1e-6));
    CHECK(law::potBase(x, k::kPotEnvModBaseOhm) == Catch::Approx(envMod[i]).margin(1e-6));
    CHECK(law::potPullUp(x, k::kPotEnvTimePullUpOhm) == Catch::Approx(envTime[i]).margin(1e-6));
  }
  // Exact end points: full scale stays bit-identical when the laws are wired in.
  CHECK(law::potPullUp(1.0, k::kPotDelayPullUpOhm) == 1.0);
  CHECK(law::potLoaded(1.0, k::kPotLfoModBaseOhm, k::kPotLfoModLoadOhm) == 1.0);
  CHECK(law::potBase(1.0, k::kPotEnvModBaseOhm) == 1.0);
  CHECK(law::potPullUp(1.0, k::kPotEnvTimePullUpOhm) == 1.0);
  CHECK(law::potPullUp(0.0, k::kPotDelayPullUpOhm) == 0.0);
  CHECK(law::potPullUp(0.0, k::kPotEnvTimePullUpOhm) == 0.0);
}

TEST_CASE("AC-E16.2 control stage", "[engine][E16]") {
  const double u[] = {0.0, 0.05, 0.1, 0.12, 0.2, 0.3, 0.5, 1.0};
  const double g[] = {0.0, 0.0000003, 0.002915, 0.015817, 0.096786, 0.206915, 0.431818, 1.0};
  for (int i = 0; i < 8; ++i) {
    INFO("u " << u[i]);
    CHECK(law::ota(u[i]) == Catch::Approx(g[i]).margin(1e-6).epsilon(0.0));
  }
  CHECK(law::ota(0.0) == 0.0);
  CHECK(law::ota(-0.01) == 0.0);
  CHECK(law::ota(1.0) == 1.0);
  // Full scale: the current at v = 1 is 1 - kOtaVebFull.
  CHECK(law::otaX(1.0) == Catch::Approx(1.0 - k::kOtaVebFull).margin(1e-12).epsilon(0.0));
  // The Newton steps have converged: x + n ln(1 + x/s) gives back the drive v.
  const double n = k::kOtaSlope, s = law::otaS();
  double worst = 0.0;
  for (int i = 100; i <= 1100; ++i) {
    const double v = i / 1000.0, x = law::otaX(v);
    worst = std::max(worst, std::fabs(x + n * std::log1p(x / s) - v));
  }
  CHECK(worst < 1e-12);
  // Strictly increasing over the travel.
  bool increasing = true;
  double prev = 0.0;
  for (int i = 1; i <= 1000; ++i) {
    const double gi = law::ota(i / 1000.0);
    if (!(gi > prev)) increasing = false;
    prev = gi;
  }
  CHECK(increasing);
  // Never negative: near 0 the solve leaves rounding noise, which the clamp removes.
  for (const double small : {0.0, 1e-20, 1e-18, 1e-12, 1e-6}) {
    INFO("u " << small);
    CHECK(law::ota(small) >= 0.0);
  }
  bool nonNegative = true;
  for (int i = 0; i <= 100000; ++i)
    if (!(law::ota(i / 100000.0) >= 0.0)) nonNegative = false;
  CHECK(nonNegative);
  // Through the band where the unclamped solve goes negative (down to about -5.5e-35 below 4.3e-19).
  bool nonNegativeTiny = true;
  for (double t = 1e-21; t < 1e-17; t *= 1.01)
    if (!(law::ota(t) >= 0.0)) nonNegativeTiny = false;
  CHECK(nonNegativeTiny);
}

TEST_CASE("AC-E6.2 source mix shaper", "[engine][E6]") {
  const double b[] = {0.0, 64.0, 127.5, 191.0, 255.0};
  const double v1[] = {4.4522, 3.8603, 3.2361, 1.7703, 0.0179}, v2[] = {0.0, 1.6736, 3.2924, 3.9628, 4.5376};
  for (int i = 0; i < 5; ++i) {
    INFO("byte " << b[i]);
    CHECK(law::mixLevel1V(b[i]) == Catch::Approx(v1[i]).margin(0.001));
    CHECK(law::mixLevel2V(b[i]) == Catch::Approx(v2[i]).margin(0.001));
  }
  // Both gains are exactly 1 at their own end; VCO-2's is exactly 0 at byte 0, VCO-1's is negligible at 255.
  CHECK(law::mixVco1(0.0) == 1.0);
  CHECK(law::mixVco2(255.0) == 1.0);
  CHECK(law::mixVco2(0.0) == 0.0);
  CHECK(law::mixVco1(255.0) < 1e-9);
  // Equal at the centre (SN change information, item 9).
  CHECK(std::fabs(law::mixVco1(127.5) - law::mixVco2(127.5)) < 0.002);
  // Monotonic, and the power sum stays within 1.1 dB of one VCO at full.
  bool monotonic = true;
  double least = 1.0, most = 0.0;
  for (int i = 0; i <= 2550; ++i) {
    const double x = i / 10.0, g1 = law::mixVco1(x), g2 = law::mixVco2(x), p = 10.0 * std::log10(g1 * g1 + g2 * g2);
    if (i > 0 && (g1 > law::mixVco1(x - 0.1) || g2 < law::mixVco2(x - 0.1))) monotonic = false;
    least = std::min(least, p);
    most = std::max(most, p);
  }
  CHECK(monotonic);
  CHECK(least > -1.1);
  CHECK(most <= 0.0);
}
