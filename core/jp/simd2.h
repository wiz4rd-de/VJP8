// Two doubles per instruction for the signal path (0.1.2 performance pass).
//
// D2 holds two lanes. Every operation below is, per lane, exactly one IEEE-754 double operation of
// the scalar code: + - * / (correctly rounded), < <= > >= (the C++ comparison), select (the value of
// m ? a : b, by bits), neg (unary minus: the sign bit flipped), abs
// (std::fabs: the sign bit cleared), copysign (std::copysign: the sign bit copied), floor (std::floor) and pow2i
// (fm::pow2i). There is no FMA, no reciprocal or square-root estimate, no min/max instruction and no
// reassociation; with -ffp-contract=off (vjp8_flags) the compiler cannot fuse a vector multiply and
// add either. So a function written below with these operations, in the same order as its scalar
// original in mathfn.h, returns per lane the same bits as the original (tests/engine/test_simd2.cpp).
//
// Back ends: SSE2 (x86-64 with every compiler: its baseline), NEON (AArch64), WASM SIMD128
// (-msimd128), else plain doubles. D2s, the plain-double type, always exists: it is the fallback and
// the reference the tests compare D2 against.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

#include "jp/mathfn.h"

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#include <emmintrin.h>
#define VJP8_SIMD2_SSE2 1
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#define VJP8_SIMD2_NEON 1
#elif defined(__wasm_simd128__)
#include <wasm_simd128.h>
#define VJP8_SIMD2_WASM 1
#endif

namespace vjp8::simd {

// ---------------------------------------------------------------- plain doubles (fallback, reference)
struct D2s {
  double l[2];
  static D2s set(double a, double b) { return {{a, b}}; }  // lane 0 = a, lane 1 = b
  static D2s splat(double a) { return {{a, a}}; }
  void store(double* out) const {
    out[0] = l[0];
    out[1] = l[1];
  }
};
struct M2s {
  bool l[2];
};
inline D2s operator+(D2s a, D2s b) { return {{a.l[0] + b.l[0], a.l[1] + b.l[1]}}; }
inline D2s operator-(D2s a, D2s b) { return {{a.l[0] - b.l[0], a.l[1] - b.l[1]}}; }
inline D2s operator*(D2s a, D2s b) { return {{a.l[0] * b.l[0], a.l[1] * b.l[1]}}; }
inline D2s operator/(D2s a, D2s b) { return {{a.l[0] / b.l[0], a.l[1] / b.l[1]}}; }
inline D2s neg(D2s a) { return {{-a.l[0], -a.l[1]}}; }
inline D2s abs(D2s a) { return {{std::fabs(a.l[0]), std::fabs(a.l[1])}}; }
inline D2s copysign(D2s m, D2s s) { return {{std::copysign(m.l[0], s.l[0]), std::copysign(m.l[1], s.l[1])}}; }
inline M2s lt(D2s a, D2s b) { return {{a.l[0] < b.l[0], a.l[1] < b.l[1]}}; }
inline M2s le(D2s a, D2s b) { return {{a.l[0] <= b.l[0], a.l[1] <= b.l[1]}}; }
inline M2s gt(D2s a, D2s b) { return {{a.l[0] > b.l[0], a.l[1] > b.l[1]}}; }
inline M2s ge(D2s a, D2s b) { return {{a.l[0] >= b.l[0], a.l[1] >= b.l[1]}}; }
inline M2s operator&(M2s a, M2s b) { return {{a.l[0] && b.l[0], a.l[1] && b.l[1]}}; }
inline D2s select(M2s m, D2s a, D2s b) { return {{m.l[0] ? a.l[0] : b.l[0], m.l[1] ? a.l[1] : b.l[1]}}; }
inline D2s floor(D2s a) { return {{std::floor(a.l[0]), std::floor(a.l[1])}}; }
// 2^n for lanes holding an integer n in [-1022, 1023]: fm::pow2i of each lane.
inline D2s pow2i(D2s n) {
  return {{fm::pow2i(static_cast<int>(n.l[0])), fm::pow2i(static_cast<int>(n.l[1]))}};
}

// ---------------------------------------------------------------- the native type
#if defined(VJP8_SIMD2_SSE2)
constexpr const char* kBackend = "sse2";
struct D2 {
  __m128d r;
  static D2 set(double a, double b) { return {_mm_set_pd(b, a)}; }  // _mm_set_pd takes the high lane first
  static D2 splat(double a) { return {_mm_set1_pd(a)}; }
  void store(double* out) const { _mm_storeu_pd(out, r); }
};
struct M2 {
  __m128d r;  // all ones where true
};
inline D2 operator+(D2 a, D2 b) { return {_mm_add_pd(a.r, b.r)}; }
inline D2 operator-(D2 a, D2 b) { return {_mm_sub_pd(a.r, b.r)}; }
inline D2 operator*(D2 a, D2 b) { return {_mm_mul_pd(a.r, b.r)}; }
inline D2 operator/(D2 a, D2 b) { return {_mm_div_pd(a.r, b.r)}; }
inline D2 neg(D2 a) { return {_mm_xor_pd(a.r, _mm_set1_pd(-0.0))}; }
inline D2 abs(D2 a) { return {_mm_andnot_pd(_mm_set1_pd(-0.0), a.r)}; }
inline D2 copysign(D2 m, D2 s) {  // m's magnitude bits, s's sign bit
  const __m128d signBit = _mm_set1_pd(-0.0);
  return {_mm_or_pd(_mm_andnot_pd(signBit, m.r), _mm_and_pd(signBit, s.r))};
}
inline M2 lt(D2 a, D2 b) { return {_mm_cmplt_pd(a.r, b.r)}; }
inline M2 le(D2 a, D2 b) { return {_mm_cmple_pd(a.r, b.r)}; }
inline M2 gt(D2 a, D2 b) { return {_mm_cmpgt_pd(a.r, b.r)}; }
inline M2 ge(D2 a, D2 b) { return {_mm_cmpge_pd(a.r, b.r)}; }
inline M2 operator&(M2 a, M2 b) { return {_mm_and_pd(a.r, b.r)}; }
inline D2 select(M2 m, D2 a, D2 b) { return {_mm_or_pd(_mm_and_pd(m.r, a.r), _mm_andnot_pd(m.r, b.r))}; }
// std::floor without SSE4.1: for |x| < 2^52, (|x| + 2^52) - 2^52 is |x| rounded to an integer (exact,
// round to nearest); with x's sign restored that is x rounded, and one less where it lies above x.
// From 2^52 on (and for infinities) x is its own floor. -0.0 stays -0.0, as in std::floor.
inline D2 floor(D2 x) {
  const __m128d signBit = _mm_set1_pd(-0.0);
  const __m128d two52 = _mm_set1_pd(4503599627370496.0);
  const __m128d ax = _mm_andnot_pd(signBit, x.r);
  __m128d r = _mm_sub_pd(_mm_add_pd(ax, two52), two52);
  r = _mm_or_pd(r, _mm_and_pd(signBit, x.r));
  const __m128d above = _mm_cmpgt_pd(r, x.r);
  r = _mm_sub_pd(r, _mm_and_pd(above, _mm_set1_pd(1.0)));
  const __m128d big = _mm_cmpge_pd(ax, two52);
  return {_mm_or_pd(_mm_and_pd(big, x.r), _mm_andnot_pd(big, r))};
}
// n + (2^52 + 1023) is exact for an integer n in [-1022, 1023], and its low mantissa bits are then
// n + 1023: shifted into the exponent field they are the bits of 2^n, as fm::pow2i builds them.
inline D2 pow2i(D2 n) {
  const __m128i b = _mm_castpd_si128(_mm_add_pd(n.r, _mm_set1_pd(4503599627371519.0)));
  return {_mm_castsi128_pd(_mm_slli_epi64(b, 52))};
}
#elif defined(VJP8_SIMD2_NEON)
constexpr const char* kBackend = "neon";
struct D2 {
  float64x2_t r;
  static D2 set(double a, double b) {
    const double t[2] = {a, b};
    return {vld1q_f64(t)};
  }
  static D2 splat(double a) { return {vdupq_n_f64(a)}; }
  void store(double* out) const { vst1q_f64(out, r); }
};
struct M2 {
  uint64x2_t r;
};
inline D2 operator+(D2 a, D2 b) { return {vaddq_f64(a.r, b.r)}; }
inline D2 operator-(D2 a, D2 b) { return {vsubq_f64(a.r, b.r)}; }
inline D2 operator*(D2 a, D2 b) { return {vmulq_f64(a.r, b.r)}; }
inline D2 operator/(D2 a, D2 b) { return {vdivq_f64(a.r, b.r)}; }
inline D2 neg(D2 a) { return {vnegq_f64(a.r)}; }
inline D2 abs(D2 a) { return {vabsq_f64(a.r)}; }  // FABS: the sign bit cleared
inline D2 copysign(D2 m, D2 s) {  // s's sign bit, m's other bits
  return {vbslq_f64(vdupq_n_u64(0x8000000000000000ull), s.r, m.r)};
}
inline M2 lt(D2 a, D2 b) { return {vcltq_f64(a.r, b.r)}; }
inline M2 le(D2 a, D2 b) { return {vcleq_f64(a.r, b.r)}; }
inline M2 gt(D2 a, D2 b) { return {vcgtq_f64(a.r, b.r)}; }
inline M2 ge(D2 a, D2 b) { return {vcgeq_f64(a.r, b.r)}; }
inline M2 operator&(M2 a, M2 b) { return {vandq_u64(a.r, b.r)}; }
inline D2 select(M2 m, D2 a, D2 b) { return {vbslq_f64(m.r, a.r, b.r)}; }
inline D2 floor(D2 x) { return {vrndmq_f64(x.r)}; }  // FRINTM: round toward minus infinity, exact
inline D2 pow2i(D2 n) {  // as for SSE2 above
  const uint64x2_t b = vreinterpretq_u64_f64(vaddq_f64(n.r, vdupq_n_f64(4503599627371519.0)));
  return {vreinterpretq_f64_u64(vshlq_n_u64(b, 52))};
}
#elif defined(VJP8_SIMD2_WASM)
constexpr const char* kBackend = "wasm-simd128";
struct D2 {
  v128_t r;
  static D2 set(double a, double b) { return {wasm_f64x2_make(a, b)}; }
  static D2 splat(double a) { return {wasm_f64x2_splat(a)}; }
  void store(double* out) const { wasm_v128_store(out, r); }
};
struct M2 {
  v128_t r;
};
inline D2 operator+(D2 a, D2 b) { return {wasm_f64x2_add(a.r, b.r)}; }
inline D2 operator-(D2 a, D2 b) { return {wasm_f64x2_sub(a.r, b.r)}; }
inline D2 operator*(D2 a, D2 b) { return {wasm_f64x2_mul(a.r, b.r)}; }
inline D2 operator/(D2 a, D2 b) { return {wasm_f64x2_div(a.r, b.r)}; }
inline D2 neg(D2 a) { return {wasm_f64x2_neg(a.r)}; }
inline D2 abs(D2 a) { return {wasm_f64x2_abs(a.r)}; }  // the sign bit cleared
inline D2 copysign(D2 m, D2 s) {  // s's sign bit, m's other bits
  return {wasm_v128_bitselect(s.r, m.r, wasm_f64x2_splat(-0.0))};
}
inline M2 lt(D2 a, D2 b) { return {wasm_f64x2_lt(a.r, b.r)}; }
inline M2 le(D2 a, D2 b) { return {wasm_f64x2_le(a.r, b.r)}; }
inline M2 gt(D2 a, D2 b) { return {wasm_f64x2_gt(a.r, b.r)}; }
inline M2 ge(D2 a, D2 b) { return {wasm_f64x2_ge(a.r, b.r)}; }
inline M2 operator&(M2 a, M2 b) { return {wasm_v128_and(a.r, b.r)}; }
inline D2 select(M2 m, D2 a, D2 b) { return {wasm_v128_bitselect(a.r, b.r, m.r)}; }
inline D2 floor(D2 x) { return {wasm_f64x2_floor(x.r)}; }
inline D2 pow2i(D2 n) {  // as for SSE2 above
  return {wasm_i64x2_shl(wasm_f64x2_add(n.r, wasm_f64x2_splat(4503599627371519.0)), 52)};
}
#else
constexpr const char* kBackend = "scalar";
using D2 = D2s;
using M2 = M2s;
#endif

// ---------------------------------------------------------------- mathfn.h, two lanes at a time
// Each function is its fm:: namesake with the same operations in the same order; a branch becomes a
// select of the same two values. V is D2 or D2s. Steps 06 to 08 add tanhOverX, exp2 and tan here.

template <class V>
V tanhRatio(V x2) {
  const V p = (((x2 + V::splat(990.0)) * x2 + V::splat(135135.0)) * x2 + V::splat(4729725.0)) * x2 + V::splat(34459425.0);
  const V q =
      (((V::splat(45.0) * x2 + V::splat(13860.0)) * x2 + V::splat(945945.0)) * x2 + V::splat(16216200.0)) * x2 +
      V::splat(34459425.0);
  return p / q;
}

template <class V>
V tanh(V x) {
  const V one = V::splat(1.0);
  const V a = abs(x);
  V t = a * tanhRatio(a * a);
  t = select(gt(t, one), one, t);
  t = select(lt(a, V::splat(fm::kTanhLimit)), t, one);
  return copysign(t, x);
}

template <class V>
V tanhOverX(V x) {
  const V a = select(lt(x, V::splat(0.0)), neg(x), x);  // x < 0 ? -x : x
  const V r = tanhRatio(a * a);
  const auto useR = lt(a, V::splat(fm::kTanhLimit)) & le(a * r, V::splat(1.0));
  return select(useR, r, V::splat(1.0) / a);
}

template <class V>
V exp2(V x) {
  const V hi = V::splat(1000.0), lo = V::splat(-1000.0);
  x = select(gt(x, hi), hi, x);  // if (x > 1000.0) x = 1000.0;
  x = select(lt(x, lo), lo, x);  // if (x < -1000.0) x = -1000.0;
  const V n = floor(x + V::splat(0.5));
  const V y = (x - n) * V::splat(fm::kLn2);
  V p = V::splat(1.0 / 39916800.0);
  p = p * y + V::splat(1.0 / 3628800.0);
  p = p * y + V::splat(1.0 / 362880.0);
  p = p * y + V::splat(1.0 / 40320.0);
  p = p * y + V::splat(1.0 / 5040.0);
  p = p * y + V::splat(1.0 / 720.0);
  p = p * y + V::splat(1.0 / 120.0);
  p = p * y + V::splat(1.0 / 24.0);
  p = p * y + V::splat(1.0 / 6.0);
  p = p * y + V::splat(0.5);
  p = p * y + V::splat(1.0);
  p = p * y + V::splat(1.0);
  return p * pow2i(n);  // |n| <= 1000: fm::exp2's branches for k > 1023 and k < -1022 never apply
}

template <class V>
V sin2pi(V p) {
  V r = p - floor(p);                                       // [0, 1)
  r = select(ge(r, V::splat(0.5)), r - V::splat(1.0), r);   // if (r >= 0.5) r -= 1.0;
  const auto up = gt(r, V::splat(0.25));                    // if (r > 0.25) r = 0.5 - r;
  const auto down = lt(r, V::splat(-0.25));                 // else if (r < -0.25) r = -0.5 - r;
  r = select(up, V::splat(0.5) - r, select(down, V::splat(-0.5) - r, r));
  const V x = r * V::splat(fm::kTwoPi);
  const V x2 = x * x;
  V s = V::splat(1.0 / 51090942171709440000.0);
  s = s * x2 - V::splat(1.0 / 121645100408832000.0);
  s = s * x2 + V::splat(1.0 / 355687428096000.0);
  s = s * x2 - V::splat(1.0 / 1307674368000.0);
  s = s * x2 + V::splat(1.0 / 6227020800.0);
  s = s * x2 - V::splat(1.0 / 39916800.0);
  s = s * x2 + V::splat(1.0 / 362880.0);
  s = s * x2 - V::splat(1.0 / 5040.0);
  s = s * x2 + V::splat(1.0 / 120.0);
  s = s * x2 - V::splat(1.0 / 6.0);
  s = s * x2 + V::splat(1.0);
  return s * x;
}

template <class V>
V cos2pi(V p) {
  return sin2pi(p + V::splat(0.25));
}

template <class V>
V tan(V x) {
  const V p = x / V::splat(fm::kTwoPi);
  return sin2pi(p) / cos2pi(p);
}

}  // namespace vjp8::simd
