// R-E9 VCA and R-E10 envelopes.
#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>

#include "jp/laws.h"
#include "support/dsp.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

namespace {
// VCA gain per oversampled sample: voice output / VCF output (both captured), normalised so that
// LEVEL 255 with ENV-2 at 1 is gain 1.
struct GainProbe {
  std::vector<double> y, out;
  void attach(Rig& r) {
    y.clear();
    out.clear();
    r.capture(0, TAP_VCF_OUT24, y);
    r.capture(0, TAP_VOICE_OUT, out);
  }
  double meanGain(size_t from, size_t to) const {
    double num = 0.0, den = 0.0;
    for (size_t i = from; i < to && i < y.size(); ++i) {
      num += out[i] * y[i];
      den += y[i] * y[i];
    }
    return num / den / 0.662;
  }
};
}  // namespace

TEST_CASE("AC-E9.1 VCA level, tremolo and velocity", "[engine][E9]") {
  // LEVEL 0, 30, 128, 255.
  const int levels[4] = {0, 30, 128, 255};
  const double gains[4] = {0.009773, 0.1158, 0.4981, 1.0};
  for (int i = 0; i < 4; ++i) {
    Rig r(96000.0);
    r.setW(W_VCO1_WAVE, 3);
    r.setB(B_VCA_LEVEL, levels[i]);
    r.play(0, 60);
    r.seconds(1.0);
    GainProbe g;
    g.attach(r);
    r.seconds(0.5);
    if (gains[i] == 0.0) CHECK(std::fabs(g.meanGain(0, g.y.size())) <= 0.01);
    else CHECK(g.meanGain(0, g.y.size()) == Catch::Approx(gains[i]).epsilon(0.01));
  }
  // VCA LFO MOD 0..3 with a square LFO, delay 0: 1 - d on the negative half (1, 0.766, 0.468, 0) and
  // 1 - d (c - 1)/(c + 1) on the positive half (1, 0.959, 0.906, 0.824); d and c = kTremOffset of constants.h.
  const double c = k::kTremOffset;
  double neg[4], posHalf[4];
  for (int i = 0; i < 4; ++i) {
    neg[i] = 1.0 - k::kTremDepth[i];
    posHalf[i] = 1.0 - k::kTremDepth[i] * (c - 1.0) / (c + 1.0);
  }
  for (int pos = 0; pos < 4; ++pos) {
    Rig r(96000.0);
    r.setW(W_VCO1_WAVE, 3);
    r.setW(W_LFO_WAVE, 2);
    r.setB(B_LFO_RATE, 15);  // 0.05 Hz: 10 s per half
    r.setW(W_VCA_LFO, pos);
    r.play(0, 60);
    r.seconds(1.0);
    GainProbe g;
    g.attach(r);
    r.seconds(0.5);
    const double gPos = g.meanGain(0, g.y.size());
    r.seconds(9.5);  // into the negative half
    g.attach(r);
    r.seconds(0.5);
    const double gNeg = g.meanGain(0, g.y.size());
    INFO("position " << pos << " positive " << gPos << " negative " << gNeg);
    CHECK(gPos == Catch::Approx(posHalf[pos]).epsilon(0.01));
    if (neg[pos] == 0.0) CHECK(std::fabs(gNeg) <= 0.01);
    else CHECK(gNeg == Catch::Approx(neg[pos]).epsilon(0.01));
  }
  // Velocity -> VCA on: (v/127)^0.5.
  for (int vel : {1, 64, 127}) {
    Rig r(96000.0);
    r.core->model.settings.velocityToVca = true;
    r.setW(W_VCO1_WAVE, 3);
    r.play(0, 60, Engine::velocityGain(vel, true));
    r.seconds(1.0);
    GainProbe g;
    g.attach(r);
    r.seconds(0.5);
    CHECK(g.meanGain(0, g.y.size()) == Catch::Approx(std::pow(vel / 127.0, k::kVelocityExponent)).epsilon(0.01));
  }
  CHECK(Engine::velocityGain(64, false) == 1.0);
}

TEST_CASE("AC-E9.2 tremolo with a sine LFO", "[engine][E9]") {
  // The depths and the offset below come from the engine's own constants: pin them to R-E9.
  CHECK(k::kTremDepth[0] == 0.0);
  CHECK(k::kTremDepth[1] == 0.234);
  CHECK(k::kTremDepth[2] == 0.532);
  CHECK(k::kTremDepth[3] == 1.0);
  CHECK(k::kTremOffset == 1.427);
  const double c = k::kTremOffset;
  for (int pos = 0; pos < 4; ++pos) {
    Rig r(48000.0);
    r.setW(W_LFO_WAVE, 0);
    r.setW(W_VCA_LFO, pos);
    r.play(0, 60);
    r.seconds(1.0);
    const double d = k::kTremDepth[pos];
    const long steps = static_cast<long>(std::floor(8.0 / law::lfoRateHz(128.0) * r.fs / k::kControlStep));
    double gMin = 1e9, gSum = 0.0, worst = 0.0;
    for (long n = 0; n < steps; ++n) {
      r.render(k::kControlStep);
      const double lfo = r.eng->halves[kUpper].lfo;
      // With the test patch LEVEL, the voice deviation and the velocity gain are all 1.
      const double g = r.eng->voices[0].vcaCur / k::kVcaConstant;
      const double expect = 1.0 - d * (c - lfo) / (1.0 + c);  // full wave with an offset (R-E9)
      worst = std::max(worst, std::fabs(g - expect));
      gMin = std::min(gMin, g);
      gSum += g;
    }
    const double gMean = gSum / static_cast<double>(steps);
    INFO("position " << pos << " steps " << steps << " min " << gMin << " mean " << gMean << " worst " << worst);
    CHECK(worst <= 1e-9);
    CHECK(gMin == Catch::Approx(1.0 - d).epsilon(0.01).margin(pos == 3 ? 0.01 : 0.0));
    CHECK(gMean == Catch::Approx(1.0 - d * c / (1.0 + c)).epsilon(0.01));  // 1, 0.862, 0.687, 0.412
  }
}

TEST_CASE("AC-E9.3 VCA envelope threshold", "[engine][E9]") {
  const double levels[5] = {0.03, 0.06, 0.10, 0.50, 1.0};
  const double gains[5] = {0.0, 0.0, 0.04255, 0.46809, 1.0};
  for (int i = 0; i < 5; ++i) {
    Rig r(96000.0);
    r.setW(W_VCO1_WAVE, 3);
    r.eng->voices[0].env[1].force = true;
    r.eng->voices[0].env[1].forced = levels[i];
    r.play(0, 60);
    r.seconds(1.0);
    GainProbe g;
    g.attach(r);
    r.seconds(0.5);
    const double gain = g.meanGain(0, g.y.size());
    INFO("ENV-2 " << levels[i] << " gain " << gain);
    if (gains[i] == 0.0) CHECK(std::fabs(gain) <= 0.01);
    else CHECK(gain == Catch::Approx(gains[i]).epsilon(0.01));
  }
}

TEST_CASE("AC-E9.4 the tremolo offset is not delayed", "[engine][E9]") {
  // Square LFO, LFO DELAY 255 (Td = 4 s), a key through the assigner (it triggers the delay). With the
  // test patch LEVEL, the voice deviation and the velocity gain are all 1.
  const double c = k::kTremOffset;
  for (int pos = 0; pos < 4; ++pos) {
    Rig r(48000.0);
    r.setW(W_LFO_WAVE, 2);
    r.setB(B_LFO_DELAY, 255);
    r.setW(W_VCA_LFO, pos);
    r.seconds(1.0);
    const double td = law::lfoDelaySec(r.eng->halves[kUpper].smooth[B_LFO_DELAY]);
    REQUIRE(td == Catch::Approx(4.0).epsilon(0.001));
    r.key(60);
    r.render(1);
    const std::vector<int> on = r.gated();
    REQUIRE(on.size() == 1);
    const Voice& v = r.eng->voices[on[0]];
    const double d = k::kTremDepth[pos];
    const double early = 1.0 - d * c / (1.0 + c);       // g_delay = 0: 1, 0.862, 0.687, 0.412
    const double posHalf = 1.0 - d * (c - 1.0) / (1.0 + c);  // lfo = +1: 1, 0.959, 0.906, 0.824
    const double negHalf = 1.0 - d;                          // lfo = -1: 1, 0.766, 0.468, 0
    const double dt = k::kControlStep / r.fs;
    // The control step of the gate-on itself (the key and the delay trigger come before it) counts too.
    const double g0 = v.vcaCur / k::kVcaConstant;
    double eMin = g0, eMax = g0, pMin = 1e9, pMax = -1e9, nMin = 1e9, nMax = -1e9;
    double gdMax = r.eng->halves[kUpper].gDelay;
    for (long n = 1; n * dt < td + 1.5; ++n) {
      r.render(k::kControlStep);
      const double t = n * dt;
      const HalfDsp& h = r.eng->halves[kUpper];
      const double g = v.vcaCur / k::kVcaConstant;
      if (t <= 0.3) {  // g_delay below 0.001 (AC-E11.2: until 0.371 s)
        gdMax = std::max(gdMax, h.gDelay);
        eMin = std::min(eMin, g);
        eMax = std::max(eMax, g);
      } else if (t >= td + 0.05) {  // g_delay = 1
        REQUIRE(h.gDelay == 1.0);
        REQUIRE(std::fabs(h.lfo) == 1.0);
        double& lo = h.lfo > 0.0 ? pMin : nMin;
        double& hi = h.lfo > 0.0 ? pMax : nMax;
        lo = std::min(lo, g);
        hi = std::max(hi, g);
      }
    }
    INFO("position " << pos << " g_delay max " << gdMax << " early " << eMin << ".." << eMax << " positive " << pMin
                     << ".." << pMax << " negative " << nMin << ".." << nMax);
    CHECK(gdMax < 0.001);
    // From gate-on: the offset alone (the delayed LFO part is below 0.001 / 2.427).
    CHECK(eMin == Catch::Approx(early).epsilon(0.0).margin(0.001));
    CHECK(eMax == Catch::Approx(early).epsilon(0.0).margin(0.001));
    // After the delay: the full-wave tremolo of AC-E9.1 (the start values 1e9, -1e9 fail if a half is missing).
    CHECK(pMin == Catch::Approx(posHalf).epsilon(0.0).margin(1e-9));
    CHECK(pMax == Catch::Approx(posHalf).epsilon(0.0).margin(1e-9));
    CHECK(nMin == Catch::Approx(negHalf).epsilon(0.0).margin(1e-9));
    CHECK(nMax == Catch::Approx(negHalf).epsilon(0.0).margin(1e-9));
  }
}

namespace {
// Host samples from the current sample until pred(env) holds, stepping one host sample at a time.
template <class P>
long samplesUntil(Rig& r, const Env& e, P pred, long limit) {
  for (long n = 0; n < limit; ++n) {
    r.render(1);
    if (pred(e.e)) return n + 1;
  }
  return -1;
}

void checkTime(long samples, double fs, double want) {
  const double got = samples / fs;
  const double tol = std::max(0.03 * want, 2.0 / fs);
  INFO("got " << got << " s, want " << want << " s");
  CHECK(std::fabs(got - want) <= tol);
}
}  // namespace

TEST_CASE("AC-E10.1 attack, decay and release times", "[engine][E10]") {
  const int bytes[3] = {0, 128, 255};
  const double attack[3] = {0.001, 0.3547, 6.0};
  const double decay[3] = {0.001, 0.5662, 12.0};
  const double fs = 48000.0;
  for (int envIdx = 0; envIdx < 2; ++envIdx) {
    for (int i = 0; i < 3; ++i) {
      Rig r(fs);
      const int base = envIdx == 0 ? B_ENV1_A : B_ENV2_A;
      r.setB(base + 2, 128);  // sustain 128
      r.setB(base, bytes[i]);
      r.setB(base + 1, bytes[i]);
      r.setB(base + 3, bytes[i]);
      r.seconds(1.0);
      const Env& e = r.eng->voices[0].env[envIdx];
      const double S = 128.0 / 255.0;
      r.toBoundary();
      r.eng->noteOn(0, 24, 1.0);
      const long ta = samplesUntil(r, e, [](double x) { return x >= 1.0; }, static_cast<long>(20 * fs));
      checkTime(ta, fs, attack[i]);
      const double dEnd = S + 0.0067 * (1.0 - S);
      const long td = samplesUntil(r, e, [&](double x) { return x <= dEnd; }, static_cast<long>(40 * fs));
      checkTime(td, fs, decay[i]);
      // let the decay reach sustain, then release from Lv
      r.seconds(decay[i] * 2.0 + 0.01);
      r.toBoundary();
      const double lv = e.e;
      r.eng->gateOff(0);
      const long tr =
          samplesUntil(r, e, [&](double x) { return x <= 0.0067 * lv; }, static_cast<long>(40 * fs));
      checkTime(tr, fs, decay[i]);
    }
  }
}

TEST_CASE("AC-E10.2 attack shape and retrigger from the current level", "[engine][E10]") {
  const double fs = 48000.0;
  Rig r(fs);
  r.setB(B_ENV2_A, 191);
  r.seconds(1.0);
  const Env& e = r.eng->voices[0].env[1];
  const double ta = law::envAttackSec(law::volt(B_ENV2_A, 191.0));
  const double tau = ta / std::log(3.0);
  r.toBoundary();
  r.eng->noteOn(0, 24, 1.0);
  double worst = 0.0;
  for (long n = 1;; ++n) {
    r.render(1);
    if (e.stage != Env::Attack) break;
    const double want = k::kEnvAttackTarget * (1.0 - std::exp(-n / fs / tau));
    worst = std::max(worst, std::fabs(e.e - want) / want);
  }
  CHECK(worst <= 0.01);
  // Gate-off at level 0.5 during an attack, then gate-on: the new attack starts from the current level.
  r.eng->gateOff(0);
  r.seconds(0.5);  // release to zero (INIT release byte 0)
  r.toBoundary();
  r.eng->noteOn(0, 24, 1.0);
  while (e.e < 0.5) r.render(1);
  r.eng->gateOff(0);  // at 0.5
  r.render(2);        // a little release (release byte 0: 1 ms)
  const double level = e.e;
  REQUIRE(level > 0.2);
  REQUIRE(level < 0.5);
  r.eng->noteOn(0, 24, 1.0);
  r.render(1);
  // the next sample continues from that level toward 1.5: e' = level + (1.5 - level) cA
  const double cA = 1.0 - std::exp(-1.0 / (tau * fs));
  CHECK(e.e == Catch::Approx(level + (k::kEnvAttackTarget - level) * cA).epsilon(1e-9));
}

TEST_CASE("AC-E10.3 envelope key follow", "[engine][E10]") {
  const double fs = 48000.0;
  for (int envIdx = 0; envIdx < 2; ++envIdx) {
    for (int kf = 0; kf < 2; ++kf) {
      const int notes[3] = {36, 66, 96};
      const double mul[3] = {1.0, kf ? 0.667 : 1.0, kf ? 0.5 : 1.0};
      for (int i = 0; i < 3; ++i) {
        Rig r(fs);
        const int base = envIdx == 0 ? B_ENV1_A : B_ENV2_A;
        r.setB(base + 1, 128);
        r.setB(base + 2, 0);
        r.setW(envIdx == 0 ? W_ENV1_KF : W_ENV2_KF, kf);
        r.seconds(1.0);
        r.play(0, notes[i]);
        const Env& e = r.eng->voices[0].env[envIdx];
        samplesUntil(r, e, [](double x) { return x >= 1.0; }, static_cast<long>(fs));
        const long td = samplesUntil(r, e, [](double x) { return x <= 0.0067; }, static_cast<long>(5 * fs));
        INFO("env " << envIdx + 1 << " kf " << kf << " note " << notes[i]);
        CHECK(td / fs == Catch::Approx(law::envDecaySec(law::volt(B_ENV1_D, 128.0)) * mul[i]).epsilon(0.03));
      }
    }
  }
}

TEST_CASE("AC-E10.4 ENV-1 polarity", "[engine][E10]") {
  Rig r(48000.0);
  r.setW(W_ENV1_POL, 1);
  r.setB(B_ENV1_S, 100);
  r.setB(B_ENV2_S, 100);
  r.seconds(1.0);
  r.play(0, 60);
  for (int i = 0; i < 2000; ++i) {
    r.render(7);
    const Voice& v = r.eng->voices[0];
    REQUIRE(v.e1s == -v.env[0].e);
    REQUIRE(v.env[1].e == v.env[0].e);  // ENV-2 unaffected: same settings, not inverted
  }
}
