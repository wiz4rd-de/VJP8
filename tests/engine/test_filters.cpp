// R-E7 HPF and R-E8 VCF.
#include <catch_amalgamated.hpp>

#include <cmath>
#include <complex>

#include "jp/laws.h"
#include "support/dsp.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

namespace {
// 2^17 points at the 96 kHz host rate: the same duration (1.37 s) at the oversampled rate.
constexpr size_t kSeg = (1u << 17) * 2;
constexpr size_t kSegments = 16;
size_t welchLength() { return kSeg * (kSegments + 1) / 2; }

// Injects noise at `in`, captures `out`, returns the Welch transfer function.
Transfer measure(Rig& r, int in, int out, double noiseRms = 1e-3, std::vector<double>* out2 = nullptr,
                 int out2Point = -1) {
  const size_t n = welchLength() + 4096;
  const auto noise = whiteNoise(n, noiseRms);
  std::vector<double> got;
  got.reserve(n);
  r.toBoundary();
  r.inject(0, in, noise);
  r.capture(0, out, got);
  if (out2) {
    out2->reserve(n);
    r.capture(0, out2Point, *out2);
  }
  r.render(n / r.eng->oversample());
  std::vector<double> x(noise.begin() + 4096, noise.begin() + static_cast<long>(got.size()));
  std::vector<double> y(got.begin() + 4096, got.end());
  if (out2) out2->erase(out2->begin(), out2->begin() + 4096);
  return welch(x, y, r.osRate(), kSeg);
}

double vcfFc(int b10) { return k::kVcfBaseHz * std::pow(2.0, 8.966 * b10 / 255.0); }

std::complex<double> hAnalytic(double f, double fc, double kk, bool slope24) {
  const std::complex<double> s(0.0, f / fc);
  const std::complex<double> a = std::complex<double>(0.0, f) / std::complex<double>(3.4, f);
  const double gin = 0.4533 * (1.0 + k::kResCompensation * kk);
  const std::complex<double> one(1.0, 0.0);
  const std::complex<double> den = std::pow(one + s, 4) + kk * a;
  return slope24 ? gin / den : gin * std::pow(one + s, 2) / den;
}
}  // namespace

TEST_CASE("AC-E7.1 HPF response", "[engine][E7]") {
  const int bytes[3] = {0, 64, 255};
  const double fcs[3] = {8.0, 616.9, 4000.0};
  for (int i = 0; i < 3; ++i) {
    Rig r(96000.0);
    r.setB(B_HPF, bytes[i]);
    r.seconds(1.0);
    const Transfer t = measure(r, TAP_HPF_IN, TAP_VCF_IN, 0.1);
    double worst = 0.0, worstF = 0.0;
    for (double f = 20.0; f <= 20000.0; f *= 1.01) {
      const double want = 20.0 * std::log10(f / std::sqrt(f * f + fcs[i] * fcs[i]));
      const double err = std::fabs(t.dbAt(f) - want);
      if (err > worst) {
        worst = err;
        worstF = f;
      }
    }
    INFO("B9 " << bytes[i] << " worst " << worst << " dB at " << worstF);
    CHECK(worst <= 0.5);
  }
}

TEST_CASE("AC-E8.1 VCF small-signal response", "[engine][E8]") {
  const int set[4][2] = {{102, 0}, {102, 128}, {102, 255}, {153, 255}};
  for (auto& bs : set) {
    Rig r(96000.0);
    r.setB(B_VCF_FREQ, bs[0]);
    r.setB(B_VCF_RES, bs[1]);
    r.seconds(1.0);
    std::vector<double> y12;
    const Transfer t24 = measure(r, TAP_VCF_IN, TAP_VCF_OUT24, 1e-3, &y12, TAP_VCF_OUT12);
    // The -12 dB output from the same run.
    const size_t n = welchLength() + 4096;
    const auto noise = whiteNoise(n, 1e-3);
    std::vector<double> x(noise.begin() + 4096, noise.begin() + 4096 + static_cast<long>(y12.size()));
    const Transfer t12 = welch(x, y12, r.osRate(), kSeg);
    const double fc = bs[0] == 102 ? 442.0 : 1532.0;  // the criterion's values (442 Hz at byte 102 is SN)
    const double kk = law::resK(bs[1]);
    for (int slope = 0; slope < 2; ++slope) {
      const Transfer& t = slope ? t24 : t12;
      double maxDb = -1e9;
      for (double f = 40.0; f <= 20000.0; f *= 1.001)
        maxDb = std::max(maxDb, 20.0 * std::log10(std::abs(hAnalytic(f, fc, kk, slope))));
      double worst = 0.0, worstF = 0.0;
      for (size_t b = static_cast<size_t>(std::ceil(40.0 / t.binHz)); b * t.binHz <= 20000.0; ++b) {
        const double f = b * t.binHz;
        const double want = 20.0 * std::log10(std::abs(hAnalytic(f, fc, kk, slope)));
        if (want < maxDb - 60.0) break;
        const double tol = f <= 4.0 * fc ? 0.75 : 1.5;
        const double err = std::fabs(20.0 * std::log10(std::abs(t.h[b])) - want) / tol;
        if (err > worst) {
          worst = err;
          worstF = f;
        }
      }
      INFO("B10 " << bs[0] << " B11 " << bs[1] << (slope ? " -24" : " -12") << " worst " << worst
                  << " of tolerance at " << worstF << " Hz");
      CHECK(worst <= 1.0);
    }
  }
}

TEST_CASE("AC-E8.2 resonance peak frequency and cutoff modulation ratios", "[engine][E8]") {
  // Peak frequencies of the -24 dB response at RES 255.
  const int b10s[2] = {102, 191};
  const double peaks[2] = {437.0, 3819.0};
  for (int i = 0; i < 2; ++i) {
    Rig r(96000.0);
    r.setB(B_VCF_FREQ, b10s[i]);
    r.setB(B_VCF_RES, 255);
    r.seconds(1.0);
    const Transfer t = measure(r, TAP_VCF_IN, TAP_VCF_OUT24);
    double best = 0.0, bestF = 0.0;
    for (size_t b = static_cast<size_t>(40.0 / t.binHz); b < t.h.size(); ++b) {
      const double m = std::abs(t.h[b]);
      if (m > best) {
        best = m;
        bestF = b * t.binHz;
      }
    }
    INFO("peak " << bestF);
    CHECK(bestF == Catch::Approx(peaks[i]).epsilon(0.01));
  }

  auto fcOf = [](Rig& r) { return r.eng->voices[0].fc; };
  auto settle = [](Rig& r) { r.seconds(0.2); };
  // ENV MOD 255, envelope forced 0 then 1: ENV-1 normal and ENV-2 from B10 = 102, ENV-1 inverted from 191.
  for (int mode = 0; mode < 3; ++mode) {
    Rig r(96000.0);
    r.setB(B_VCF_FREQ, mode == 2 ? 191 : 102);
    r.setB(B_VCF_ENV, 255);
    r.setW(W_VCF_ENV_SEL, mode == 1 ? 1 : 0);
    r.setW(W_ENV1_POL, mode == 2 ? 1 : 0);
    Env& e = r.eng->voices[0].env[mode == 1 ? 1 : 0];
    e.force = true;
    e.forced = 0.0;
    r.seconds(1.0);
    const double f0 = fcOf(r);
    e.forced = 1.0;
    settle(r);
    const double f1 = fcOf(r);
    const double want = mode == 2 ? 1.0 / 64.0 : 64.0;
    INFO("mode " << mode << " ratio " << f1 / f0);
    CHECK(f1 / f0 == Catch::Approx(want).epsilon(0.001));
  }
  // Key follow 191 (slider 7.5, 1:1 by calibration) at notes 60 and 84: exactly two octaves.
  {
    Rig r(96000.0);
    r.setB(B_VCF_FREQ, 102);
    r.setB(B_VCF_KF, 191);
    r.seconds(1.0);
    r.play(0, 60);
    settle(r);
    const double f60 = fcOf(r);
    r.play(0, 84);
    settle(r);
    CHECK(fcOf(r) / f60 == Catch::Approx(4.0).epsilon(0.001));
  }
  // VCF LFO MOD 255 with a square LFO, delay 0: 8 each side.
  {
    Rig r(96000.0);
    r.setB(B_VCF_FREQ, 102);
    r.setB(B_VCF_LFO, 255);
    r.setW(W_LFO_WAVE, 2);
    r.setB(B_LFO_RATE, 15);  // 0.05 Hz: 10 s per half cycle
    r.seconds(1.0);
    const double up = fcOf(r);  // first half: +1
    r.seconds(11.0);
    const double down = fcOf(r);
    const double base = vcfFc(102);
    CHECK(up / base == Catch::Approx(8.0).epsilon(0.001));
    CHECK(base / down == Catch::Approx(8.0).epsilon(0.001));
  }
  // Bend VCF 255, switch on, lever +-1.
  {
    Rig r(96000.0);
    r.setB(B_VCF_FREQ, 102);
    r.setPerf(PerfId::BendVcf, 255);
    r.setPerf(PerfId::BendVcfSw, 1);
    const double base = vcfFc(102);
    r.eng->setLever(1.0);
    settle(r);
    CHECK(fcOf(r) / base == Catch::Approx(8.0).epsilon(0.001));
    r.eng->setLever(-1.0);
    settle(r);
    CHECK(base / fcOf(r) == Catch::Approx(8.0).epsilon(0.001));
  }
  // LFO mod VCF 255, switch on, pad held, rise 0.
  {
    Rig r(96000.0);
    r.setB(B_VCF_FREQ, 102);
    r.setW(W_LFO_WAVE, 2);
    r.setB(B_LFO_RATE, 15);
    r.setPerf(PerfId::ModVcf, 255);
    r.setPerf(PerfId::ModVcfSw, 1);
    r.setPerf(PerfId::ModRise, 0);
    r.eng->setPadHeld(true);
    r.seconds(1.0);
    const double base = vcfFc(102);
    CHECK(fcOf(r) / base == Catch::Approx(8.0).epsilon(0.001));
    r.seconds(11.0);
    CHECK(base / fcOf(r) == Catch::Approx(8.0).epsilon(0.001));
  }
}

namespace {
// Ringing after a saw burst (AC-E8.3): returns the peak of |y - movingAverage(y, 1/fc)| over one
// period starting at time t (in units of 1/fc after the end of the burst).
struct Ring {
  std::vector<double> y;
  double fc, os;
  size_t burstEnd;
  double peakAt(double periodsAfter) const {
    const size_t per = static_cast<size_t>(os / fc + 0.5);
    const size_t start = burstEnd + static_cast<size_t>(periodsAfter * os / fc);
    double best = 0.0;
    for (size_t i = start; i < start + per && i + per / 2 < y.size(); ++i) {
      double avg = 0.0;
      for (size_t j = i - per / 2; j < i - per / 2 + per; ++j) avg += y[j];
      avg /= per;
      best = std::max(best, std::fabs(y[i] - avg));
    }
    return best;
  }
};

Ring ringing(int b10, bool slope24, double forcedK, double periods) {
  Rig r(96000.0);
  r.setB(B_VCF_FREQ, b10);
  r.setB(B_VCF_RES, 255);
  if (forcedK > 0.0) {
    r.eng->voices[0].resSwitch = true;
    r.eng->voices[0].resSwitchK = forcedK;
  }
  r.seconds(1.0);
  Ring g;
  g.fc = r.eng->voices[0].fc;
  g.os = r.osRate();
  const size_t burst = static_cast<size_t>(20.0 * g.os / g.fc);
  const size_t total = burst + static_cast<size_t>((periods + 2.0) * g.os / g.fc);
  std::vector<double> sig(total, 0.0);
  const double fs = g.fc / 2.0;  // saw at half the cutoff
  for (size_t i = 0; i < burst; ++i) {
    const double p = std::fmod(i * fs / g.os, 1.0);
    sig[i] = 2.0 * p - 1.0;
  }
  r.toBoundary();
  r.inject(0, TAP_VCF_IN, sig);
  g.y.reserve(total + 64);
  r.capture(0, slope24 ? TAP_VCF_OUT24 : TAP_VCF_OUT12, g.y);
  r.render(total / r.eng->oversample() + 1);
  g.burstEnd = burst;
  return g;
}
}  // namespace

TEST_CASE("AC-E8.3 no self-oscillation; the test resonance switch oscillates", "[engine][E8]") {
  for (int b10 : {0, 102, 191}) {
    for (bool s24 : {true, false}) {
      const Ring g = ringing(b10, s24, 0.0, 110.0);
      const double early = g.peakAt(5.0), late = g.peakAt(105.0);
      const double db = 20.0 * std::log10(late / early);
      INFO("B10 " << b10 << (s24 ? " -24" : " -12") << " decay " << db << " dB");
      CHECK(db <= -60.0);
    }
  }
  for (int b10 : {0, 102, 191}) for (bool s24 : {true, false}) {
    Ring g = ringing(b10, s24, 4.5, 402.0);
    const double level = g.peakAt(400.0);
    INFO("B10 " << b10 << (s24 ? " -24" : " -12") << " level at 400/fc " << level);
    CHECK(20.0 * std::log10(level) > -40.0);
    // frequency of the oscillation over the last 50 periods
    const size_t start = g.burstEnd + static_cast<size_t>(350.0 * g.os / g.fc);
    const double f = crossingFrequency(g.y, start, g.y.size() - start, g.os, true,
                                       0.0);
    INFO("oscillation " << f << " Hz, fc " << g.fc);
    CHECK(f >= 0.85 * g.fc);
    CHECK(f <= 1.05 * g.fc);
  }
}

TEST_CASE("AC-E8.4 resonance compensation: gain at 100 Hz", "[engine][E8]") {
  Rig r(96000.0);
  r.setB(B_VCF_FREQ, 191);
  r.setB(B_VCF_RES, 255);
  r.seconds(1.0);
  std::vector<double> y12;
  const Transfer t24 = measure(r, TAP_VCF_IN, TAP_VCF_OUT24, 1e-3, &y12, TAP_VCF_OUT12);
  const size_t n = welchLength() + 4096;
  const auto noise = whiteNoise(n, 1e-3);
  std::vector<double> x(noise.begin() + 4096, noise.begin() + 4096 + static_cast<long>(y12.size()));
  const Transfer t12 = welch(x, y12, r.osRate(), kSeg);
  const double want = 0.4533 * (1.0 + k::kResCompensation * k::kResMax) / (1.0 + k::kResMax);
  CHECK(std::abs(t24.at(100.0)) == Catch::Approx(want).epsilon(0.03));
  CHECK(std::abs(t12.at(100.0)) == Catch::Approx(want).epsilon(0.03));
}

TEST_CASE("AC-E8.5 VCF modulation depths at mid-slider", "[engine][E8]") {
  auto fcOf = [](Rig& r) { return r.eng->voices[0].fc; };
  auto settle = [](Rig& r) { r.seconds(0.2); };
  const int bytes[2] = {30, 128};
  for (int i = 0; i < 2; ++i) {
    const int b = bytes[i];
    // ENV MOD, ENV-1 normal, envelope forced 0 then 1.
    {
      Rig r(96000.0);
      r.setB(B_VCF_FREQ, 102);
      r.setB(B_VCF_ENV, b);
      r.setW(W_VCF_ENV_SEL, 0);
      r.setW(W_ENV1_POL, 0);
      Env& e = r.eng->voices[0].env[0];
      e.force = true;
      e.forced = 0.0;
      r.seconds(1.0);
      const double f0 = fcOf(r);
      e.forced = 1.0;
      settle(r);
      const double f1 = fcOf(r);
      INFO("ENV MOD " << b << " ratio " << f1 / f0);
      CHECK(f1 / f0 == Catch::Approx(i == 0 ? 1.0595 : 6.0806).epsilon(0.001));
    }
    // VCF LFO MOD with a square LFO, delay 0.
    {
      Rig r(96000.0);
      r.setB(B_VCF_FREQ, 102);
      r.setB(B_VCF_LFO, b);
      r.setW(W_LFO_WAVE, 2);
      r.setB(B_LFO_RATE, 15);  // 0.05 Hz: 10 s per half cycle
      r.seconds(1.0);
      const double up = fcOf(r);  // first half: +1
      r.seconds(11.0);
      const double down = fcOf(r);
      const double base = vcfFc(102);
      const double want = i == 0 ? 1.0293 : 2.4659;
      INFO("VCF LFO MOD " << b);
      CHECK(up / base == Catch::Approx(want).epsilon(0.001));
      CHECK(base / down == Catch::Approx(want).epsilon(0.001));
    }
    // KEY FOLLOW at notes 60 and 84.
    {
      Rig r(96000.0);
      r.setB(B_VCF_FREQ, 102);
      r.setB(B_VCF_KF, b);
      r.seconds(1.0);
      r.play(0, 60);
      settle(r);
      const double f60 = fcOf(r);
      r.play(0, 84);
      settle(r);
      INFO("KEY FOLLOW " << b);
      CHECK(fcOf(r) / f60 == Catch::Approx(i == 0 ? 1.0273 : 2.3219).epsilon(0.001));
    }
  }
}
