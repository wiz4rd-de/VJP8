// Own math functions for the signal path, computune and the control-rate laws
// (SPEC §9.4 Determinism). Only IEEE-exact operations are used (+, -, *, /,
// floor, frexp, fabs, copysign and building 2^n from its bits), evaluated in a fixed order with -ffp-contract=off,
// so every platform and the WASM build produce bit-identical results.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

namespace vjp8::fm {

constexpr double kLn2 = 0.69314718055994530942;
constexpr double kLog2e = 1.44269504088896340736;
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647693;

// 2^n for an integer n in [-1022, 1023], built from its bits (exact, inline; std::ldexp is a
// library call on some platforms).
inline double pow2i(int n) {
  const uint64_t bits = static_cast<uint64_t>(n + 1023) << 52;
  double d;
  std::memcpy(&d, &bits, sizeof d);
  return d;
}

// 2^x. Relative error below 1e-14 for |x| < 1000.
inline double exp2(double x) {
  if (x > 1000.0) x = 1000.0;
  if (x < -1000.0) x = -1000.0;
  const double n = std::floor(x + 0.5);
  const double y = (x - n) * kLn2;  // |y| <= 0.3466
  // Taylor series of e^y to degree 11, Horner form.
  double p = 1.0 / 39916800.0;
  p = p * y + 1.0 / 3628800.0;
  p = p * y + 1.0 / 362880.0;
  p = p * y + 1.0 / 40320.0;
  p = p * y + 1.0 / 5040.0;
  p = p * y + 1.0 / 720.0;
  p = p * y + 1.0 / 120.0;
  p = p * y + 1.0 / 24.0;
  p = p * y + 1.0 / 6.0;
  p = p * y + 0.5;
  p = p * y + 1.0;
  p = p * y + 1.0;
  const int k = static_cast<int>(n);
  if (k > 1023) return p * pow2i(1023) * pow2i(k - 1023);
  if (k < -1022) return p * pow2i(-1022) * pow2i(k + 1022);
  return p * pow2i(k);
}

inline double exp(double x) { return exp2(x * kLog2e); }

// log2(x) for x > 0. Absolute error below 1e-15.
inline double log2(double x) {
  if (!(x > 0.0)) return -1100.0;
  int e = 0;
  double m = std::frexp(x, &e);  // m in [0.5, 1)
  if (m < 0.70710678118654752440) {
    m *= 2.0;
    e -= 1;
  }
  // m in [0.7071, 1.4142): log(m) = 2 atanh(z), z = (m - 1)/(m + 1), |z| <= 0.1716
  const double z = (m - 1.0) / (m + 1.0);
  const double z2 = z * z;
  double p = 1.0 / 25.0;
  p = p * z2 + 1.0 / 23.0;
  p = p * z2 + 1.0 / 21.0;
  p = p * z2 + 1.0 / 19.0;
  p = p * z2 + 1.0 / 17.0;
  p = p * z2 + 1.0 / 15.0;
  p = p * z2 + 1.0 / 13.0;
  p = p * z2 + 1.0 / 11.0;
  p = p * z2 + 1.0 / 9.0;
  p = p * z2 + 1.0 / 7.0;
  p = p * z2 + 1.0 / 5.0;
  p = p * z2 + 1.0 / 3.0;
  p = p * z2 + 1.0;
  const double lnm = 2.0 * z * p;
  return static_cast<double>(e) + lnm * kLog2e;
}

inline double log(double x) { return log2(x) * kLn2; }

// b^x for b > 0.
inline double pow(double b, double x) { return exp2(x * log2(b)); }

// sin(2 pi p) for a phase p in cycles.
inline double sin2pi(double p) {
  double r = p - std::floor(p);  // [0, 1)
  // map to [-0.5, 0.5)
  if (r >= 0.5) r -= 1.0;
  // use symmetry sin(pi - x) = sin(x): fold to [-0.25, 0.25]
  if (r > 0.25) r = 0.5 - r;
  else if (r < -0.25) r = -0.5 - r;
  const double x = r * kTwoPi;  // |x| <= pi/2
  const double x2 = x * x;
  // Taylor series of sin to degree 21, Horner form in x^2.
  double s = 1.0 / 51090942171709440000.0;
  s = s * x2 - 1.0 / 121645100408832000.0;
  s = s * x2 + 1.0 / 355687428096000.0;
  s = s * x2 - 1.0 / 1307674368000.0;
  s = s * x2 + 1.0 / 6227020800.0;
  s = s * x2 - 1.0 / 39916800.0;
  s = s * x2 + 1.0 / 362880.0;
  s = s * x2 - 1.0 / 5040.0;
  s = s * x2 + 1.0 / 120.0;
  s = s * x2 - 1.0 / 6.0;
  s = s * x2 + 1.0;
  return s * x;
}

// cos(2 pi p) for a phase p in cycles.
inline double cos2pi(double p) { return sin2pi(p + 0.25); }

inline double sin(double x) { return sin2pi(x / kTwoPi); }
inline double cos(double x) { return cos2pi(x / kTwoPi); }

// tan(x) for |x| < pi/2.
inline double tan(double x) {
  const double p = x / kTwoPi;
  return sin2pi(p) / cos2pi(p);
}

// tanh as a rational function (SPEC §9.1, §14 Filter solver): the [9/8] Pade approximant
// (Lambert's continued fraction) x P(x^2) / Q(x^2), limited to 1 where it first reaches 1
// (|x| = 6.2970...), so it stays odd, continuous and monotonic. Absolute error below 6.8e-6
// (the limit allowed is 1e-4); only +, -, *, / (and fabs, copysign for the sign) in a fixed order,
// so native and WASM agree bit for bit. tanhRatio returns P(x^2) / Q(x^2) for |x| below the limit.
constexpr double kTanhLimit = 6.3;  // above the crossing at 6.29702, where x P / Q > 1 already
inline double tanhRatio(double x2) {
  const double p = (((x2 + 990.0) * x2 + 135135.0) * x2 + 4729725.0) * x2 + 34459425.0;
  const double q = (((45.0 * x2 + 13860.0) * x2 + 945945.0) * x2 + 16216200.0) * x2 + 34459425.0;
  return p / q;
}

inline double tanh(double x) {
  // fabs and copysign only clear or copy the sign bit, so no compiler rewrites them (D-095).
  const double a = std::fabs(x);
  double t = 1.0;
  if (a < kTanhLimit) {
    t = a * tanhRatio(a * a);
    if (t > 1.0) t = 1.0;
  }
  return std::copysign(t, x);
}

// tanh(x)/x of the same approximation, the linearisation factor used by the filter solver; 1 at x = 0.
inline double tanhOverX(double x) {
  const double a = x < 0.0 ? -x : x;
  if (a < kTanhLimit) {
    const double r = tanhRatio(a * a);
    if (a * r <= 1.0) return r;
  }
  return 1.0 / a;
}

// round(x) = floor(x + 0.5) everywhere in the spec (§7).
inline double roundHalfUp(double x) { return std::floor(x + 0.5); }

// xorshift32 generator (R-E14).
struct XorShift32 {
  uint32_t x = 1;
  void seed(uint32_t s) { x = s; }
  uint32_t next() {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
  }
  // u in [-1, 1)
  double uniform() { return static_cast<double>(next() >> 8) / 8388608.0 - 1.0; }
  // p in [0, 1) (start phases)
  double unit() { return static_cast<double>(next() >> 8) / 16777216.0; }
};

}  // namespace vjp8::fm
