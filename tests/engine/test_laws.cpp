// Slider laws (SPEC R-E16): the pot stage and the control stage (AC-E16.1, AC-E16.2).
#include <catch_amalgamated.hpp>

#include "jp/laws.h"

using namespace vjp8;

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
  const double u[] = {0.0, 0.12, 0.121, 0.3, 0.5, 1.0};
  const double g[] = {0.0, 0.0, 0.001136, 0.204545, 0.431818, 1.0};
  for (int i = 0; i < 6; ++i) {
    INFO("u " << u[i]);
    CHECK(law::ota(u[i]) == Catch::Approx(g[i]).margin(1e-6));
  }
  CHECK(law::ota(0.12) == 0.0);
  CHECK(law::ota(0.0) == 0.0);
  CHECK(law::ota(1.0) == 1.0);
}
