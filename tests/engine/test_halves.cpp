// R-E11 LFO, R-E12 bender and pad, R-E13 output, R-E14 variation, R-E15 subnormals,
// R-E1 oversampling change, R-E9 velocity through note-ons.
#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>

#include "jp/laws.h"
#include "jp/mathfn.h"
#include "support/dsp.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

namespace {
double lfoHz(int byte) { return law::lfoRateHz(byte); }

// The next RANDOM value of an LFO generator (R-E11), with the engine's arithmetic.
double lfoRandomWant(fm::XorShift32& g) {
  double acc = 0.0;
  acc += g.uniform();
  acc += g.uniform();
  acc += g.uniform();
  acc += g.uniform();
  return std::min(1.0, std::max(-1.0, k::kLfoRandomScale * acc));
}

// Frequency of a half's LFO from its phase over the next `periods` periods.
double measureLfo(Rig& r, int half, double periods, double f) {
  const double dt = k::kControlStep / r.fs;
  double cycles = 0.0, prev = r.eng->halves[half].lfoPhase;
  // Round up, and keep going until at least `periods` full periods of the actual (deviated) rate have passed.
  const long minSteps = static_cast<long>(std::ceil(periods / f / dt));
  long steps = 0;
  while (steps < minSteps || cycles < periods) {
    r.render(k::kControlStep);
    double ph = r.eng->halves[half].lfoPhase;
    double d = ph - prev;
    if (d < 0) d += 1.0;
    cycles += d;
    prev = ph;
    ++steps;
  }
  return cycles / (steps * dt);
}

double meanFreq(Rig& r, int voice, int vco, double sec) {
  Vco& v = r.eng->voices[voice].vco[vco];
  const double c0 = v.cycles;
  const uint64_t s0 = r.eng->sampleCounter();
  r.seconds(sec);
  return (v.cycles - c0) / (static_cast<double>(r.eng->sampleCounter() - s0) / r.fs);
}
}  // namespace

TEST_CASE("AC-E11.1 LFO rates, shapes and the random sequence", "[engine][E11]") {
  for (int byte : {0, 128, 255}) {
    Rig r(44100.0);
    r.setB(B_LFO_RATE, byte);
    r.seconds(3.0);  // well past the 0.25 ms smoothing
    const double want = byte == 0 ? 0.03365 : (byte == 128 ? 1.0183 : 30.0);
    const double f = measureLfo(r, kUpper, 10.0, want);
    INFO("byte " << byte << " f " << f);
    CHECK(f == Catch::Approx(want).epsilon(0.02));
  }
  // Shapes over one period at 1.018 Hz, sampled at every control step.
  for (int wave = 0; wave < 3; ++wave) {
    Rig r(48000.0);
    r.setB(B_LFO_RATE, 128);
    r.setW(W_LFO_WAVE, wave);
    r.seconds(0.5);
    double worst = 0.0;
    for (int s = 0; s < 1600; ++s) {
      r.render(k::kControlStep);
      const HalfDsp& h = r.eng->halves[kUpper];
      // the value of a step is taken before the phase advance: recompute the phase it used
      const double f = lfoHz(128) * h.ldev;
      double ph = h.lfoPhase - f * k::kControlStep / r.fs;
      if (ph < 0) ph += 1.0;
      double want;
      if (wave == 0) want = std::sin(2.0 * tst::kPi * ph);
      else if (wave == 1) want = 1.0 - 2.0 * ph;
      else want = ph < 0.5 ? 1.0 : -1.0;
      if (wave >= 1 && (ph < 0.002 || std::fabs(ph - 0.5) < 0.002 || ph > 0.998)) continue;
      worst = std::max(worst, std::fabs(h.lfo - want));
    }
    INFO("wave " << wave << " worst " << worst);
    CHECK(worst <= 0.01);  // 1 % of full scale (1.0)
  }
  // RANDOM: one value per cycle; the first 8, starting with the value at prepare(), follow the R-E11
  // formula from the generator's first 32 draws, four per value.
  {
    Rig r(48000.0);
    r.setB(B_LFO_RATE, 200);  // 6.9 Hz
    r.setW(W_LFO_WAVE, 3);
    r.reprepare();
    fm::XorShift32 g;
    g.seed(k::kSeedLfoUpper);
    std::vector<double> seen;
    double last = 1e9;
    int changesWithinCycle = 0;
    double prevPhase = 0.0;
    while (seen.size() < 8) {
      r.render(k::kControlStep);
      const HalfDsp& h = r.eng->halves[kUpper];
      if (h.lfo != last) {
        seen.push_back(h.lfo);
        last = h.lfo;
      }
      (void)prevPhase;
    }
    for (int i = 0; i < 8; ++i) CHECK(seen[i] == lfoRandomWant(g));
    // the value changes only at a wrap: within one cycle it is constant. Two successive values can
    // both clip to the same bound (values 25 and 26 of this seed are both +1), so a wrap need not
    // change the value: no change away from a wrap, and after each wrap the next formula value.
    Rig r2(48000.0);
    r2.setB(B_LFO_RATE, 200);
    r2.setW(W_LFO_WAVE, 3);
    r2.reprepare();
    fm::XorShift32 g2;
    g2.seed(k::kSeedLfoUpper);
    double want = lfoRandomWant(g2);
    int wraps = 0, offWrapChanges = 0, wrongValues = 0;
    double ph = 0.0, v = r2.eng->halves[kUpper].lfoRandom;
    CHECK(v == want);
    for (int s = 0; s < 20000; ++s) {
      r2.render(k::kControlStep);
      const HalfDsp& h = r2.eng->halves[kUpper];
      if (h.lfoPhase < ph) {
        ++wraps;
        want = lfoRandomWant(g2);
      } else if (h.lfoRandom != v) {
        ++offWrapChanges;
      }
      if (h.lfoRandom != want) ++wrongValues;
      ph = h.lfoPhase;
      v = h.lfoRandom;
    }
    CHECK(wraps >= 90);
    CHECK(offWrapChanges == 0);
    CHECK(wrongValues == 0);
    (void)changesWithinCycle;
  }
}

TEST_CASE("AC-E11.2 LFO delay", "[engine][E11]") {
  Rig r(48000.0);
  r.setB(B_LFO_DELAY, 255);
  r.seconds(1.5);
  const double dt = k::kControlStep / r.fs;
  struct Ramp {
    double lastTiny = -1.0, firstOne = -1.0, atKnee = -1.0, worst = 0.0;
  };
  // Steps one control step at a time from the trigger, t counted from it, for at most 6 s. Soft knee
  // (R-E16): below 0.001 until 0.371 s (0.093 Td), 0.0158 at 0.48 s (0.12 Td), within 0.006 of the
  // line (t/Td - 0.12)/0.88 from 0.8 s (0.2 Td), 1 from Td = 4 s.
  auto ramp = [&]() {
    Ramp m;
    for (long n = 1; n * dt < 6.0; ++n) {
      r.render(k::kControlStep);
      const double t = n * dt, g = r.eng->halves[kUpper].gDelay;
      if (g < 0.001) m.lastTiny = t;
      if (n == 720) m.atKnee = g;  // t = 0.48 s
      if (g == 1.0) {
        m.firstOne = t;
        break;
      }
      if (t >= 0.8) m.worst = std::max(m.worst, std::abs(g - (t / 4.0 - 0.12) / 0.88));
    }
    return m;
  };
  CHECK(r.eng->halves[kUpper].gDelay == 1.0);  // before the first trigger
  r.key(60);
  r.render(1);
  Ramp m = ramp();
  CHECK(m.lastTiny == Catch::Approx(0.371).margin(0.02));
  CHECK(m.atKnee == Catch::Approx(0.0158).margin(0.001));
  CHECK(m.firstOne == Catch::Approx(4.0).margin(0.02));
  CHECK(m.worst <= 0.007);
  // A second note while the first is held does not restart it.
  r.key(64);
  r.render(k::kControlStep * 2);
  CHECK(r.eng->halves[kUpper].gDelay == 1.0);
  // All released, then a new note restarts it.
  r.keyOff(60);
  r.keyOff(64);
  r.seconds(0.5);
  r.key(67);
  r.render(1);
  CHECK(r.eng->halves[kUpper].gDelay == 0.0);
  m = ramp();
  CHECK(m.firstOne == Catch::Approx(4.0).margin(0.02));
  // Delay 0: a 0.68 ms ramp, so 1 from the 3rd control step after the trigger; checked from the 5th (2.7 ms).
  Rig r0(48000.0);
  r0.key(60);
  for (int s = 1; s <= 2000; ++s) {
    r0.render(k::kControlStep);
    if (s >= 5) REQUIRE(r0.eng->halves[kUpper].gDelay == 1.0);
  }
}

TEST_CASE("AC-E11.3 one LFO per half", "[engine][E11]") {
  Rig r(48000.0);
  r.setB(B_LFO_RATE, 140);
  r.seconds(0.2);
  for (int s = 0; s < 5000; ++s) {
    r.render(k::kControlStep);
    REQUIRE(r.eng->halves[kUpper].lfo == r.eng->halves[kLower].lfo);
  }
  Rig s(48000.0);
  s.cmdPerf(PerfId::KeyMode, KM_SPLIT);
  s.patch(kLower).b[B_LFO_RATE] = 64;
  s.patch(kUpper).b[B_LFO_RATE] = 191;
  s.patch(kLower).b[B_LFO_DELAY] = 255;
  s.patch(kUpper).b[B_LFO_DELAY] = 255;
  s.seconds(2.0);
  CHECK(measureLfo(s, kLower, 10.0, 0.1851) == Catch::Approx(0.1851).epsilon(0.02));
  CHECK(measureLfo(s, kUpper, 10.0, 5.454) == Catch::Approx(5.454).epsilon(0.02));
  s.key(40);  // below the split point: the Lower pool
  s.render(k::kControlStep * 2);
  CHECK(s.eng->halves[kLower].gDelay < 1e-9);  // 6e-13 one control step into a 4 s ramp (soft knee)
  CHECK(s.eng->halves[kUpper].gDelay == 1.0);
}

TEST_CASE("AC-E12.1 pad and bender", "[engine][E12]") {
  auto setup = [](Rig& r, int rise) {
    r.setPerf(PerfId::ModVco, 255);
    r.setPerf(PerfId::ModVcoSw, 1);
    r.setPerf(PerfId::ModRise, rise);
    r.setW(W_LFO_WAVE, 2);
    r.setB(B_LFO_RATE, 15);  // 10 s per half
  };
  auto press = [](Rig& r, int src, bool down) {
    Command c;
    if (src == 3) {
      r.midi({0xB0, 1, static_cast<uint8_t>(down ? 127 : 0)});
      return;
    }
    c.type = CmdType::PadSource;
    c.a = src;
    c.c = down;
    r.cmd(c);
  };
  const double base = 440.0 * std::pow(2.0, (60 - 69) / 12.0);
  // Each source, rise 0 (tau = 7.3 ms): +-1 octave from 0.1 s after the press, 0 on release.
  for (int src : {0, 2, 3}) {
    Rig r(48000.0);
    setup(r, 0);
    r.key(60);
    r.seconds(0.5);
    press(r, src, true);
    r.seconds(0.1);
    CHECK(r.eng->gPad > 0.9999);
    CHECK(std::fabs(cents(meanFreq(r, 0, 0, 1.0), base) - 1200.0) <= 3.0);
    r.seconds(9.0);  // into the negative half of the LFO
    CHECK(std::fabs(cents(meanFreq(r, 0, 0, 1.0), base) + 1200.0) <= 3.0);
    press(r, src, false);
    r.render(k::kControlStep * 2);
    CHECK(r.eng->gPad == 0.0);
    CHECK(std::fabs(cents(meanFreq(r, 0, 0, 0.5), base)) <= 3.0);
  }
  // Rise 128: g_pad follows 1 - e^(-t/tau), tau = 0.1736 s, and passes 63.2 % at 0.174 s.
  {
    Rig r(48000.0);
    setup(r, 128);
    press(r, 0, true);
    const double dt = k::kControlStep / r.fs;
    const long total = static_cast<long>(1.0 / dt);
    double worst = 0.0;
    double t632 = -1.0;
    for (long steps = 1; steps <= total; ++steps) {
      r.render(k::kControlStep);
      const double t = (steps - 1) * dt;
      worst = std::max(worst, std::fabs(r.eng->gPad - (1.0 - std::exp(-t / 0.17363))));
      if (t632 < 0.0 && r.eng->gPad >= 0.632) t632 = t;
    }
    CHECK(worst < 0.01);
    CHECK(t632 == Catch::Approx(0.1736).margin(0.02));
  }
  // Two sources: releasing the mouse leaves g_pad unchanged; CC1 = 0 sets it to 0.
  {
    Rig r(48000.0);
    setup(r, 0);
    press(r, 0, true);
    press(r, 3, true);
    r.seconds(0.1);
    press(r, 0, false);
    r.render(k::kControlStep * 2);
    CHECK(r.eng->gPad > 0.9999);
    press(r, 3, false);
    r.render(k::kControlStep * 2);
    CHECK(r.eng->gPad == 0.0);
  }
  // Switch off: no swing.
  {
    Rig r(48000.0);
    setup(r, 0);
    r.setPerf(PerfId::ModVcoSw, 0);
    r.key(60);
    press(r, 0, true);
    r.seconds(0.5);
    CHECK(std::fabs(cents(meanFreq(r, 0, 0, 1.0), base)) <= 0.5);
  }
  // Pitch bend 0, 8192, 16383 -> lever -1, 0, +1.
  {
    Rig r(48000.0);
    r.midi({0xE0, 0x00, 0x00});
    CHECK(r.eng->lever == -1.0);
    r.midi({0xE0, 0x00, 0x40});
    CHECK(r.eng->lever == 0.0);
    r.midi({0xE0, 0x7F, 0x7F});
    CHECK(r.eng->lever == 1.0);
  }
}

TEST_CASE("AC-E13.1 balance, routing, volume and the mono bus", "[engine][E13]") {
  const double fLo = 440.0 * std::pow(2.0, (48 - 69) / 12.0), fUp = 440.0 * std::pow(2.0, (61 - 69) / 12.0);
  auto levels = [&](Rig& r, double& loL, double& loR, double& upL, double& upR) {
    std::vector<double> L, R;
    r.seconds(1.0, &L, &R);
    loL = toneAmplitude(L, 0, L.size(), r.fs, fLo);
    loR = toneAmplitude(R, 0, R.size(), r.fs, fLo);
    upL = toneAmplitude(L, 0, L.size(), r.fs, fUp);
    upR = toneAmplitude(R, 0, R.size(), r.fs, fUp);
  };
  const double ref = 0.0802;  // one voice, square fundamental, gain 1
  const int bal[3] = {0, 128, 255};
  const double gl[3] = {1, 1, 0}, gu[3] = {0, 1, 1};
  for (int routing = 0; routing < 2; ++routing) {
    for (int i = 0; i < 3; ++i) {
      Rig r(48000.0);
      r.setW(W_VCO1_WAVE, 3);
      r.core->model.settings.routing = routing ? Routing::Split : Routing::Mix;
      r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
      r.cmdPerf(PerfId::Balance, bal[i]);
      r.key(48);
      r.key(61);
      r.seconds(1.0);
      double loL, loR, upL, upR;
      levels(r, loL, loR, upL, upR);
      INFO("routing " << routing << " balance " << bal[i] << " lo " << loL << "/" << loR << " up " << upL << "/" << upR);
      auto near = [&](double got, double gain) {
        if (gain == 0.0) return got < 0.01 * ref;  // -40 dB: leakage of the other tone's fit
        return std::fabs(20.0 * std::log10(got / (gain * ref))) < 0.3;
      };
      CHECK(near(loL, gl[i]));
      CHECK(near(upR, gu[i]));
      CHECK(near(loR, routing ? 0.0 : gl[i]));
      CHECK(near(upL, routing ? 0.0 : gu[i]));
    }
  }
  // WHOLE with balance 0: all eight voices at gain 1.
  for (int v = 0; v < 8; ++v) {
    Rig r(48000.0);
    r.setW(W_VCO1_WAVE, 3);
    r.cmdPerf(PerfId::Balance, 0);
    r.toBoundary();
    r.eng->noteOn(v, 60 - 36, 1.0);
    r.seconds(1.0);
    std::vector<double> L, R;
    r.seconds(1.0, &L, &R);
    const double a = toneAmplitude(L, 0, L.size(), r.fs, 440.0 * std::pow(2.0, -9.0 / 12.0));
    INFO("voice " << v + 1 << " amplitude " << a);
    CHECK(std::fabs(20.0 * std::log10(a / ref)) < 0.3);
  }
  // Volume 128 -> (128/255)^2.
  {
    Rig r(48000.0);
    r.setW(W_VCO1_WAVE, 3);
    r.key(60);
    r.seconds(1.0);
    std::vector<double> a, b;
    r.seconds(1.0, &a);
    r.cmdPerf(PerfId::Volume, 128);
    r.seconds(0.1);
    r.seconds(1.0, &b);
    const double f = 440.0 * std::pow(2.0, -9.0 / 12.0);
    const double ratio = toneAmplitude(b, 0, b.size(), r.fs, f) / toneAmplitude(a, 0, a.size(), r.fs, f);
    CHECK(std::fabs(20.0 * std::log10(ratio / std::pow(128.0 / 255.0, 2.0))) <= 0.01);
  }
  // A mono bus gets (left + right)/2.
  {
    const float L[3] = {0.5f, -0.25f, 1.0f}, R[3] = {0.1f, 0.25f, -1.0f};
    float M[3];
    monoFromStereo(L, R, M, 3);
    CHECK(M[0] == 0.3f);
    CHECK(M[1] == 0.0f);
    CHECK(M[2] == 0.0f);
  }
}

TEST_CASE("AC-E13.2 eight in-phase voices", "[engine][E13]") {
  Rig r(48000.0);
  r.setW(W_VCO1_WAVE, 3);
  r.cmdPerf(PerfId::Assign, AM_UNISON);
  r.key(60);
  r.render(1);
  for (Voice& v : r.eng->voices)
    for (Vco& o : v.vco) {
      o.phase = 0.0;
      o.pend = 0.0;
      o.naive = 0.0;
    }
  r.seconds(1.0);
  std::vector<double> L;
  r.seconds(1.0, &L);
  const double a = toneAmplitude(L, 0, L.size(), r.fs, 440.0 * std::pow(2.0, -9.0 / 12.0));
  CHECK(a == Catch::Approx(8.0 * 0.0802).epsilon(0.01));
}

TEST_CASE("AC-E14.1 voice variation draws", "[engine][E14]") {
  for (int pct : {0, 100}) {
    Rig r(48000.0, 2, pct);
    const double g = pct / 100.0;
    fm::XorShift32 x;
    x.seed(k::kSeedVariation);
    auto rel = [](double a, double b) { return b == 0.0 ? a == 0.0 : std::fabs(a - b) <= 1e-6 * std::fabs(b); };
    for (const Voice& v : r.eng->voices) {
      for (const Vco& o : v.vco) {
        CHECK(rel(o.S, 1.0 + 0.001 * x.uniform() * g));
        CHECK(rel(o.O, 10.0 * x.uniform() * g));
        CHECK(rel(o.tauH, 0.3e-6 * x.uniform() * g));
      }
      CHECK(rel(v.ddev, 0.01 * x.uniform() * g));
      CHECK(rel(v.vco[0].lv, 1.0 + 0.03 * x.uniform() * g));
      CHECK(rel(v.vco[1].lv, 1.0 + 0.03 * x.uniform() * g));
      CHECK(rel(v.cdev, 20.0 * x.uniform() * g));
      CHECK(rel(v.kdev, 1.0 + 0.03 * x.uniform() * g));
      CHECK(rel(v.gdev, std::pow(10.0, 0.5 * x.uniform() * g / 20.0)));
      CHECK(rel(v.env[0].timeDev, 1.0 + 0.05 * x.uniform() * g));
      CHECK(rel(v.env[1].timeDev, 1.0 + 0.05 * x.uniform() * g));
    }
    CHECK(rel(r.eng->halves[kUpper].ldev, 1.0 + 0.015 * x.uniform() * g));
    CHECK(rel(r.eng->halves[kLower].ldev, 1.0 + 0.015 * x.uniform() * g));
    for (const Voice& v : r.eng->voices) {
      CHECK(v.vco[0].phase == static_cast<double>(x.next() >> 8) / 16777216.0);
      CHECK(v.vco[1].phase == static_cast<double>(x.next() >> 8) / 16777216.0);
    }
    // P after two passes: draws 17..32 of the tune generator.
    fm::XorShift32 t;
    t.seed(k::kSeedTune);
    for (int i = 0; i < 16; ++i) t.uniform();
    for (const Voice& v : r.eng->voices)
      for (const Vco& o : v.vco) CHECK(rel(o.P, 2.0 * t.uniform() * g));
    if (pct == 0) {
      for (const Voice& v : r.eng->voices) {
        CHECK(v.vco[0].S == 1.0);
        CHECK(v.cdev == 0.0);
        CHECK(v.vco[0].W == r.eng->voices[0].vco[0].W);
        CHECK(v.vco[1].T == r.eng->voices[0].vco[1].T);
      }
    }
  }
  // After a change of the setting, everything equals a fresh prepare() at the new setting.
  Rig a(48000.0, 2, 50);
  a.key(60);
  a.seconds(0.3);
  Command c;
  c.type = CmdType::Setting;
  c.a = static_cast<int>(SettingId::Variation);
  c.c = 80;
  a.cmd(c);
  Rig b(48000.0, 2, 80);
  CHECK(a.gated().empty());  // voices stop
  for (int v = 0; v < 8; ++v) {
    const Voice& x = a.eng->voices[v];
    const Voice& y = b.eng->voices[v];
    for (int o = 0; o < 2; ++o) {
      CHECK(x.vco[o].S == y.vco[o].S);
      CHECK(x.vco[o].O == y.vco[o].O);
      CHECK(x.vco[o].tauH == y.vco[o].tauH);
      CHECK(x.vco[o].P == y.vco[o].P);
      CHECK(x.vco[o].lv == y.vco[o].lv);
      CHECK(x.vco[o].W == y.vco[o].W);
      CHECK(x.vco[o].T == y.vco[o].T);
    }
    CHECK(x.ddev == y.ddev);
    CHECK(x.cdev == y.cdev);
    CHECK(x.kdev == y.kdev);
    CHECK(x.gdev == y.gdev);
    CHECK(x.env[0].timeDev == y.env[0].timeDev);
    CHECK(x.env[1].timeDev == y.env[1].timeDev);
  }
  CHECK(a.eng->halves[kUpper].ldev == b.eng->halves[kUpper].ldev);
  CHECK(a.eng->halves[kLower].ldev == b.eng->halves[kLower].ldev);
}

TEST_CASE("AC-E15.1 no subnormals in 60 s of decay", "[engine][E15]") {
  for (double fs : {44100.0, 48000.0, 96000.0}) {
    Rig r(fs);
    // A short release (1 ms) reaches the subnormal range within a second without the guard.
    r.setB(B_ENV1_R, 0);
    r.setB(B_ENV2_R, 0);
    r.setB(B_VCF_RES, 200);
    for (int n = 0; n < 8; ++n) r.key(48 + 5 * n);
    r.seconds(1.0);
    for (int n = 0; n < 8; ++n) r.keyOff(48 + 5 * n);
    const long steps = static_cast<long>(60.0 * fs / k::kControlStep);
    const char* hit = nullptr;
    for (long s = 0; s < steps && !hit; ++s) {
      r.render(k::kControlStep);
      hit = r.eng->findSubnormal();
    }
    INFO("fs " << fs << " subnormal in " << (hit ? hit : "nothing"));
    CHECK(hit == nullptr);
  }
}

TEST_CASE("AC-E1.4 oversampling change while a note sounds (core)", "[engine][E1]") {
  Rig r(48000.0);
  CHECK(r.inst->latencySamples() == 36);
  r.key(60);
  r.seconds(0.2);
  CHECK(!r.gated().empty());
  Command c;
  c.type = CmdType::Setting;
  c.a = static_cast<int>(SettingId::Oversample);
  c.c = 4;
  r.cmd(c);
  r.render(64);
  CHECK(r.gated().empty());  // voices stop
  for (const Voice& v : r.eng->voices) CHECK(v.env[1].e == 0.0);
  CHECK(r.eng->oversample() == 4);
  CHECK(r.inst->latencySamples() == 39);
}

TEST_CASE("AC-E9.1 velocity to VCA through note-ons", "[engine][E9]") {
  auto gainFor = [](bool on, int vel) {
    Rig r(48000.0);
    r.core->model.settings.velocityToVca = on;
    r.setW(W_VCO1_WAVE, 3);
    r.key(60, vel);
    r.seconds(1.0);
    std::vector<double> y, out;
    r.capture(0, TAP_VCF_OUT24, y);
    r.capture(0, TAP_VOICE_OUT, out);
    r.seconds(0.5);
    double num = 0, den = 0;
    for (size_t i = 0; i < y.size(); ++i) {
      num += out[i] * y[i];
      den += y[i] * y[i];
    }
    return num / den / k::kVcaConstant;
  };
  for (int vel : {1, 64, 127}) {
    CHECK(gainFor(true, vel) == Catch::Approx(std::pow(vel / 127.0, k::kVelocityExponent)).epsilon(0.01));
    CHECK(gainFor(false, vel) == Catch::Approx(1.0).epsilon(0.01));
  }
}

TEST_CASE("AC-E1.4 MIDI in the same block as an oversampling or variation change", "[engine][E1]") {
  for (int which = 0; which < 2; ++which) {
    Rig r(48000.0);
    r.seconds(5.0);
    r.toBoundary();
    Command c;
    c.type = CmdType::Setting;
    c.a = static_cast<int>(which ? SettingId::Variation : SettingId::Oversample);
    c.c = which ? 80 : 4;
    r.inst->post(c);
    const uint8_t on[3] = {0x90, 60, 100};
    r.inst->midi(on, 3, 200);
    r.render(512);
    CHECK(r.gated().size() == 1);  // the note plays in the same block, after the change
    const uint8_t on2[3] = {0x90, 64, 100};
    r.inst->midi(on2, 3, 10);
    r.render(512);
    CHECK(r.gated().size() == 2);
  }
}

TEST_CASE("AC-E15.1 the offset sign follows the absolute control step, also after a settings reset", "[engine][E15]") {
  Rig r(48000.0);
  r.render(k::kControlStep * 1001);  // the next boundary is control step 1001 (odd)
  Command c;
  c.type = CmdType::Setting;
  c.a = static_cast<int>(SettingId::Oversample);
  c.c = 4;
  r.inst->post(c);
  for (int s = 0; s < 6; ++s) {
    r.render(1);  // the boundary's control step
    const uint64_t step = (r.eng->sampleCounter() - 1) / k::kControlStep;
    CHECK(r.eng->denormalOffset() == ((step & 1) == 0 ? k::kDenormalOffset : -k::kDenormalOffset));
    r.render(k::kControlStep - 1);
  }
}
