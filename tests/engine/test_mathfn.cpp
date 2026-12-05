// Own math functions (SPEC §9.4 Determinism, §14 Own math functions).
#include <catch_amalgamated.hpp>

#include <cmath>

#include "jp/mathfn.h"

using namespace vjp8;

TEST_CASE("mathfn: exp2 and log2 match the reference to 1e-14 relative", "[math]") {
  double worst = 0.0;
  for (double x = -40.0; x <= 40.0; x += 0.001237) {
    const double ref = std::exp2(x);
    worst = std::max(worst, std::fabs(fm::exp2(x) - ref) / ref);
  }
  CHECK(worst < 1e-14);
  worst = 0.0;
  for (double x = 1e-6; x < 1e6; x *= 1.0137) {
    worst = std::max(worst, std::fabs(fm::log2(x) - std::log2(x)));
  }
  CHECK(worst < 1e-13);
}

TEST_CASE("mathfn: sin2pi and cos2pi match the reference", "[math]") {
  double ws = 0.0, wc = 0.0;
  for (double p = -3.0; p <= 3.0; p += 0.000731) {
    ws = std::max(ws, std::fabs(fm::sin2pi(p) - std::sin(2.0 * fm::kPi * p)));
    wc = std::max(wc, std::fabs(fm::cos2pi(p) - std::cos(2.0 * fm::kPi * p)));
  }
  CHECK(ws < 1e-14);
  CHECK(wc < 1e-14);
}

// SPEC §9.1: the tanh stages may use a rational approximation with at most 1e-4 absolute error,
// the same function natively and in WASM (this test runs in both). The sweep covers -20 ... 20 in
// steps of 1e-5 (the error changes by far less than 1e-6 between two points), then larger values.
TEST_CASE("mathfn: rational tanh stays within 1e-4 of tanh (SPEC 9.1)", "[math]") {
  double wt = 0.0, wq = 0.0, prev = -2.0;
  bool monotonic = true, odd = true;
  for (long i = -2000000; i <= 2000000; ++i) {
    const double x = static_cast<double>(i) * 1e-5;  // -20 ... 20
    const double t = fm::tanh(x);
    wt = std::max(wt, std::fabs(t - std::tanh(x)));
    if (x != 0.0) wq = std::max(wq, std::fabs(fm::tanhOverX(x) - std::tanh(x) / x));
    if (t < prev) monotonic = false;
    if (fm::tanh(-x) != -t) odd = false;
    prev = t;
  }
  for (double x = 20.0; x < 1e6; x *= 1.37) {
    wt = std::max(wt, std::fabs(fm::tanh(x) - 1.0));
    wq = std::max(wq, std::fabs(fm::tanhOverX(x) - 1.0 / x));
  }
  INFO("max |error| tanh " << wt << ", tanh(x)/x " << wq);
  CHECK(wt <= 1e-4);
  CHECK(wq <= 1e-4);
  CHECK(wt < 7e-6);  // the measured bound documented in mathfn.h
  CHECK(monotonic);
  CHECK(odd);
  CHECK(fm::tanh(0.0) == 0.0);
  CHECK(fm::tanhOverX(0.0) == 1.0);
  CHECK(fm::tanh(fm::kTanhLimit) == 1.0);
  CHECK(fm::tanh(1e300) == 1.0);
}

TEST_CASE("mathfn: xorshift32 follows R-E14", "[math]") {
  fm::XorShift32 g;
  g.seed(1u);
  // x ^= x << 13; x ^= x >> 17; x ^= x << 5 from 1
  uint32_t x = 1u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  CHECK(g.next() == x);
  g.seed(0x564A5038u);
  for (int i = 0; i < 1000; ++i) {
    const double u = g.uniform();
    CHECK(u >= -1.0);
    CHECK(u < 1.0);
  }
}
