// The two-lane layer of core/jp/simd2.h (0.1.2): every function equals its scalar fm:: original bit
// for bit in each lane, for the native back end and for the plain-double fallback. Runs natively and
// under WASM (SIMD128), so every platform CI builds checks its own back end.
#include <catch_amalgamated.hpp>

#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "jp/simd2.h"

using namespace vjp8;

namespace {

uint64_t bitsOf(double d) {
  uint64_t u;
  std::memcpy(&u, &d, sizeof u);
  return u;
}

// Edge values (signed zeros, subnormals, the tanh limit and its neighbours, halves and ties, 2^52,
// huge and the largest doubles), then a fixed pseudo-random sweep: [-20, 20], [-1000, 1000],
// phases in [0, 0.25] and magnitudes from 2^-1000 to 2^1000.
std::vector<double> inputs() {
  std::vector<double> x = {0.0, -0.0, 4.9406564584124654e-324, -4.9406564584124654e-324, DBL_MIN, -DBL_MIN,
                           2.2250738585072009e-308, 1e-300, 0.225, 0.25, -0.25, 0.5, -0.5, 0.75, 1.0, -1.0,
                           1.5, 2.5, -2.5, 0.49999999999999994, -0.49999999999999994, 6.2970, 6.29702,
                           fm::kTanhLimit, -fm::kTanhLimit, std::nextafter(fm::kTanhLimit, 0.0),
                           std::nextafter(fm::kTanhLimit, 10.0), 999.5, 1000.0, 1000.5, -1000.0, -1000.5, 1e6,
                           1e15, 4503599627370495.5, 4503599627370496.0, -4503599627370495.5, 1e300, -1e300,
                           DBL_MAX, -DBL_MAX};
  fm::XorShift32 g;
  g.seed(12345);
  for (int i = 0; i < 100000; ++i) {
    const double u = g.unit(), v = g.unit();
    x.push_back((u - 0.5) * 40.0);
    x.push_back((u - 0.5) * 2000.0 * v);
    x.push_back(u * 0.25);
    x.push_back(std::ldexp(u - 0.5, static_cast<int>(v * 2000.0) - 1000));
  }
  return x;
}

// Lane 0 takes xs[i] and lane 1 xs[n - 1 - i], so the lanes differ and a swapped lane shows.
template <class V, class FV, class FS>
long mismatches(const std::vector<double>& xs, FV fv, FS fs) {
  long bad = 0;
  const size_t n = xs.size();
  for (size_t i = 0; i < n; ++i) {
    double o[2];
    fv(V::set(xs[i], xs[n - 1 - i])).store(o);
    if (bitsOf(o[0]) != bitsOf(fs(xs[i])) || bitsOf(o[1]) != bitsOf(fs(xs[n - 1 - i]))) ++bad;
  }
  return bad;
}

template <class V, class FV, class FS>
long mismatches2(const std::vector<double>& xs, FV fv, FS fs) {
  long bad = 0;
  const size_t n = xs.size();
  for (size_t i = 0; i < n; ++i) {
    const double a0 = xs[i], a1 = xs[n - 1 - i], b0 = xs[(i * 7 + 3) % n], b1 = xs[(i * 13 + 5) % n];
    double o[2];
    fv(V::set(a0, a1), V::set(b0, b1)).store(o);
    if (bitsOf(o[0]) != bitsOf(fs(a0, b0)) || bitsOf(o[1]) != bitsOf(fs(a1, b1))) ++bad;
  }
  return bad;
}

}  // namespace

TEST_CASE("simd2: the back end is the platform's", "[simd]") {
  const std::string b = simd::kBackend;
#if defined(VJP8_WASM)
  CHECK(b == "wasm-simd128");
#elif defined(__x86_64__) || defined(_M_X64)
  CHECK(b == "sse2");
#elif defined(__aarch64__) || defined(_M_ARM64)
  CHECK(b == "neon");
#endif
}

TEMPLATE_TEST_CASE("simd2: the primitives are the scalar operations", "[simd]", simd::D2, simd::D2s) {
  using V = TestType;
  double o[2];
  V::set(1.0, 2.0).store(o);
  CHECK(o[0] == 1.0);
  CHECK(o[1] == 2.0);
  const std::vector<double> xs = inputs();
  CHECK(mismatches2<V>(xs, [](V a, V b) { return a + b; }, [](double a, double b) { return a + b; }) == 0);
  CHECK(mismatches2<V>(xs, [](V a, V b) { return a - b; }, [](double a, double b) { return a - b; }) == 0);
  CHECK(mismatches2<V>(xs, [](V a, V b) { return a * b; }, [](double a, double b) { return a * b; }) == 0);
  CHECK(mismatches2<V>(xs, [](V a, V b) { return a / b; }, [](double a, double b) { return a / b; }) == 0);
  CHECK(mismatches2<V>(xs, [](V a, V b) { return simd::select(simd::lt(a, b), a, b); },
                       [](double a, double b) { return a < b ? a : b; }) == 0);
  CHECK(mismatches2<V>(xs, [](V a, V b) { return simd::select(simd::le(a, b), b, a); },
                       [](double a, double b) { return a <= b ? b : a; }) == 0);
  CHECK(mismatches2<V>(xs, [](V a, V b) { return simd::select(simd::gt(a, b), a, b); },
                       [](double a, double b) { return a > b ? a : b; }) == 0);
  CHECK(mismatches2<V>(xs, [](V a, V b) { return simd::select(simd::ge(a, b), b, a); },
                       [](double a, double b) { return a >= b ? b : a; }) == 0);
  CHECK(mismatches2<V>(xs,
                       [](V a, V b) { return simd::select(simd::lt(a, b) & simd::gt(a, V::splat(0.0)), a, b); },
                       [](double a, double b) { return a < b && a > 0.0 ? a : b; }) == 0);
  CHECK(mismatches<V>(xs, [](V x) { return simd::neg(x); }, [](double x) { return -x; }) == 0);
  CHECK(mismatches<V>(xs, [](V x) { return simd::abs(x); }, [](double x) { return std::fabs(x); }) == 0);
  CHECK(mismatches2<V>(xs, [](V a, V b) { return simd::copysign(a, b); },
                       [](double a, double b) { return std::copysign(a, b); }) == 0);
  CHECK(mismatches<V>(xs, [](V x) { return simd::floor(x); }, [](double x) { return std::floor(x); }) == 0);
  std::vector<double> ints;
  for (int k = -1022; k <= 1023; ++k) ints.push_back(k);
  CHECK(mismatches<V>(ints, [](V x) { return simd::pow2i(x); },
                      [](double x) { return fm::pow2i(static_cast<int>(x)); }) == 0);
}

TEMPLATE_TEST_CASE("simd2: tanhRatio and tanh equal fm:: bit for bit", "[simd]", simd::D2, simd::D2s) {
  using V = TestType;
  std::vector<double> xs = inputs();
  for (long i = -200000; i <= 200000; ++i) xs.push_back(i * 1e-4);  // the filter's range, densely
  CHECK(mismatches<V>(xs, [](V x) { return simd::tanhRatio(x); }, [](double x) { return fm::tanhRatio(x); }) == 0);
  CHECK(mismatches<V>(xs, [](V x) { return simd::tanh(x); }, [](double x) { return fm::tanh(x); }) == 0);
}

TEMPLATE_TEST_CASE("simd2: tanhOverX equals fm::tanhOverX bit for bit", "[simd]", simd::D2, simd::D2s) {
  using V = TestType;
  std::vector<double> xs = inputs();
  for (long i = -200000; i <= 200000; ++i) xs.push_back(i * 1e-4);  // the filter's range, densely
  CHECK(mismatches<V>(xs, [](V x) { return simd::tanhOverX(x); }, [](double x) { return fm::tanhOverX(x); }) == 0);
}

TEMPLATE_TEST_CASE("simd2: exp2 equals fm::exp2 bit for bit", "[simd]", simd::D2, simd::D2s) {
  using V = TestType;
  std::vector<double> xs = inputs();
  for (long i = -200000; i <= 200000; ++i) xs.push_back(i * 5e-5);  // pitch and cutoff exponents, densely
  CHECK(mismatches<V>(xs, [](V x) { return simd::exp2(x); }, [](double x) { return fm::exp2(x); }) == 0);
}

TEMPLATE_TEST_CASE("simd2: sin2pi, cos2pi and tan equal fm:: bit for bit", "[simd]", simd::D2, simd::D2s) {
  using V = TestType;
  std::vector<double> xs = inputs();
  for (long i = 0; i <= 200000; ++i) xs.push_back(i * (0.45 * fm::kPi / 200000.0));  // the cutoff's pi fc / fsOs
  CHECK(mismatches<V>(xs, [](V x) { return simd::sin2pi(x); }, [](double x) { return fm::sin2pi(x); }) == 0);
  CHECK(mismatches<V>(xs, [](V x) { return simd::cos2pi(x); }, [](double x) { return fm::cos2pi(x); }) == 0);
  CHECK(mismatches<V>(xs, [](V x) { return simd::tan(x); }, [](double x) { return fm::tan(x); }) == 0);
}
