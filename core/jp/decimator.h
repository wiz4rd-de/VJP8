// Half-band decimators from the oversampled voice path to the host rate (R-E1).
#pragma once

#include <cstring>

#include "jp/halfband_coeffs.h"

namespace vjp8 {

// One half-band stage: two input samples in, one output sample out.
template <int Len, int Taps>
class HalfbandStage {
 public:
  void reset() {
    std::memset(buf_, 0, sizeof buf_);
    pos_ = 0;
  }
  // Pushes two inputs (a then b) and returns the output at the time of b.
  double process(double a, double b, const double* h) {
    push(a);
    push(b);
    // buf_[pos_ + Len - 1] is the newest sample; centre = newest - (Len - 1)/2.
    const double* x = buf_ + pos_;  // x[0] oldest ... x[Len-1] newest
    constexpr int c = (Len - 1) / 2;
    double acc = 0.5 * x[c];
    for (int i = 0; i < Taps; ++i) acc += h[i] * (x[c - 1 - 2 * i] + x[c + 1 + 2 * i]);
    return acc;
  }

 private:
  void push(double v) {
    buf_[pos_] = v;
    buf_[pos_ + Len] = v;
    pos_ = pos_ + 1 == Len ? 0 : pos_ + 1;
  }
  double buf_[2 * Len] = {};
  int pos_ = 0;
};

// 2x: one 143-tap stage. 4x: a 27-tap stage to 2x, then the 143-tap stage.
class Decimator {
 public:
  void reset() {
    s2_.reset();
    s4_.reset();
  }
  // in: os samples (2 or 4) of one host sample.
  double process(const double* in, int os) {
    if (os == 4) {
      const double a = s4_.process(in[0], in[1], hb::kHalfband4x);
      const double b = s4_.process(in[2], in[3], hb::kHalfband4x);
      return s2_.process(a, b, hb::kHalfband2x);
    }
    return s2_.process(in[0], in[1], hb::kHalfband2x);
  }
  // Group delay in host samples, rounded up (latencySamples()).
  static int latency(int os) {
    // 2x: (143 - 1)/2 = 71 samples at 2 fs = 35.5; 4x adds (27 - 1)/2 = 13 samples at 4 fs = 3.25.
    return os == 4 ? 39 : 36;
  }

 private:
  HalfbandStage<hb::kHalfband2xLen, hb::kHalfband2xTaps> s2_;
  HalfbandStage<hb::kHalfband4xLen, hb::kHalfband4xTaps> s4_;
};

}  // namespace vjp8
