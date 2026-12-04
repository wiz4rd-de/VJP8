// Own math functions for the signal path, computune and the control-rate laws
// (SPEC §9.4 Determinism). Only IEEE-exact operations are used (+, -, *, /,
// sqrt, floor, ldexp, frexp), evaluated in a fixed order with -ffp-contract=off,
// so every platform and the WASM build produce bit-identical results.
#pragma once

#include <cmath>
#include <cstdint>

namespace vjp8::fm {

constexpr double kLn2 = 0.69314718055994530942;
constexpr double kLog2e = 1.44269504088896340736;
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647693;

// 2^x. Relative error below 1e-15 for |x| < 1000.
inline double exp2(double x) {
  if (x > 1000.0) x = 1000.0;
  if (x < -1000.0) x = -1000.0;
  const double n = std::floor(x + 0.5);
  const double y = (x - n) * kLn2;  // |y| <= 0.3466
  // Taylor series of e^y to degree 13, Horner form.
  double p = 1.0 / 6227020800.0;
  p = p * y + 1.0 / 479001600.0;
  p = p * y + 1.0 / 39916800.0;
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
  return std::ldexp(p, static_cast<int>(n));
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

// tanh(x). Absolute error below 1e-15.
inline double tanh(double x) {
  const double a = x < 0.0 ? -x : x;
  double t;
  if (a < 0.0625) {
    const double x2 = a * a;
    // Taylor series of tanh to degree 13, Horner form in x^2.
    double p = 21844.0 / 6081075.0;
    p = p * x2 - 1382.0 / 155925.0;
    p = p * x2 + 62.0 / 2835.0;
    p = p * x2 - 17.0 / 315.0;
    p = p * x2 + 2.0 / 15.0;
    p = p * x2 - 1.0 / 3.0;
    p = p * x2 + 1.0;
    t = a * p;
  } else if (a > 20.0) {
    t = 1.0;
  } else {
    const double e = exp2(2.0 * a * kLog2e);
    t = (e - 1.0) / (e + 1.0);
  }
  return x < 0.0 ? -t : t;
}

// tanh(x)/x, the linearisation factor used by the filter solver; 1 at x = 0.
inline double tanhOverX(double x) {
  const double a = x < 0.0 ? -x : x;
  if (a < 0.0625) {
    const double x2 = a * a;
    double p = 21844.0 / 6081075.0;
    p = p * x2 - 1382.0 / 155925.0;
    p = p * x2 + 62.0 / 2835.0;
    p = p * x2 - 17.0 / 315.0;
    p = p * x2 + 2.0 / 15.0;
    p = p * x2 - 1.0 / 3.0;
    p = p * x2 + 1.0;
    return p;
  }
  return tanh(a) / a;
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
