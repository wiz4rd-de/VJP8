// R-E3 key CV, computune, portamento; R-E4 pitch modulation; R-E5 PWM and sync.
#include <catch_amalgamated.hpp>

#include <cmath>

#include "jp/mathfn.h"
#include "support/dsp.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

namespace {
// Mean frequency of a VCO over the next `sec` seconds (the fundamental, from its phase advance).
double meanFreq(Rig& r, int voice, int vco, double sec) {
  Vco& v = r.eng->voices[voice].vco[vco];
  const double c0 = v.cycles;
  const uint64_t s0 = r.eng->sampleCounter();
  r.seconds(sec);
  const double t = static_cast<double>(r.eng->sampleCounter() - s0) / r.fs;
  return (v.cycles - c0) / t;
}

double refPitch(int kn) { return 440.0 * std::pow(2.0, (kn - 33) / 12.0); }

// Reference model of R-E3/R-E4 in double precision with the standard library.
struct RefVco {
  double S, O, tauH, W = 1.0 / 12.0, T = 8.0;
  int bits = 14;
  double vdac(int kn) const {
    const double q = 10.0 / std::pow(2.0, bits);
    return std::min(std::max(q * std::floor((T - W * (84 - kn)) / q + 0.5), 0.0), 10.0 - q);
  }
  double freq(double v) const {
    const double fi = 440.0 * std::exp2(S * (v - 3.75) + O / 1200.0);
    return fi / (1.0 + tauH * fi);
  }
  double c(double v, int kn) const { return 1200.0 * std::log2(freq(v) / refPitch(kn)); }
  void pass() {
    const double va = vdac(24), vb = vdac(84);
    const double ca = c(va, 24), cb = c(vb, 84);
    W = (vb - va) / (60.0 + (cb - ca) / 100.0);
    T = vb - W * cb / 100.0;
  }
};
}  // namespace

TEST_CASE("AC-E3.1 key-CV DAC and equal temperament after prepare()", "[engine][E3]") {
  for (int bits : {14, 12}) {
    Rig r(48000.0);
    r.core->model.settings.kcvBits = bits;
    r.reprepare();
    const double q = 10.0 / (1 << bits);
    double worstCents = 0.0;
    for (const Voice& v : r.eng->voices)
      for (const Vco& o : v.vco)
        for (int kn = 0; kn <= 96; ++kn) {
          const double vd = r.eng->vdacFor(o, kn);
          REQUIRE(vd == q * std::floor((1.0 + kn / 12.0) / q + 0.5));
          worstCents = std::max(worstCents, std::fabs(1200.0 * (vd - (1.0 + kn / 12.0))));
        }
    INFO("bits " << bits << " worst " << worstCents);
    CHECK(worstCents <= (bits == 14 ? 0.37 : 1.47));
    // The sounding pitch agrees: one note per octave on voice 1.
    for (int kn = 0; kn <= 96; kn += 12) {
      r.toBoundary();
      r.eng->noteOn(0, kn, 1.0);
      r.seconds(0.05);
      const double f = meanFreq(r, 0, 0, 1.0);
      CHECK(std::fabs(cents(f, refPitch(kn))) <= (bits == 14 ? 0.37 : 1.47));
    }
  }
}

TEST_CASE("AC-E3.2 one computune pass corrects scale and offset", "[engine][E3]") {
  Rig r(48000.0);
  Vco& o = r.eng->voices[0].vco[0];
  o.S = 0.9916667;
  o.O = 12.5;
  o.tauH = 0.0;
  o.P = 0.0;
  r.eng->resetTuneLines();
  CHECK(r.eng->deviationCents(o, 3.0, 24) == Catch::Approx(20.0).margin(0.01));
  CHECK(r.eng->deviationCents(o, 8.0, 84) == Catch::Approx(-30.0).margin(0.01));
  r.eng->computunePass();
  CHECK(o.W == Catch::Approx(0.0840336).margin(1e-6));
  CHECK(o.T == Catch::Approx(8.025210).margin(1e-5));
  CHECK(std::fabs(r.eng->deviationCents(o, r.eng->vdacFor(o, 24), 24)) <= 0.45);
  CHECK(std::fabs(r.eng->deviationCents(o, r.eng->vdacFor(o, 84), 84)) <= 0.45);
  // and the sounding pitch
  for (int kn : {24, 84}) {
    r.toBoundary();
    r.eng->noteOn(0, kn, 1.0);
    r.seconds(0.05);
    CHECK(std::fabs(cents(meanFreq(r, 0, 0, 1.0), refPitch(kn))) <= 0.45);
  }
}

TEST_CASE("AC-E3.3 two passes with a high-frequency error", "[engine][E3]") {
  Rig r(96000.0);
  Vco& o = r.eng->voices[0].vco[0];
  o.S = 1.001;
  o.O = -10.0;
  o.tauH = 0.3e-6;
  o.P = 0.0;
  r.eng->resetTuneLines();
  r.eng->computunePass();
  r.eng->computunePass();
  RefVco ref{1.001, -10.0, 0.3e-6};
  ref.pass();
  ref.pass();
  for (int kn = 0; kn <= 96; kn += 12) {
    r.toBoundary();
    r.eng->noteOn(0, kn, 1.0);
    r.seconds(0.05);
    const double f = meanFreq(r, 0, 0, 1.0);
    const double want = ref.freq(ref.vdac(kn));
    INFO("Kn " << kn << " f " << f << " want " << want);
    CHECK(std::fabs(cents(f, want)) <= 0.05);
    if (kn == 24 || kn == 84) CHECK(std::fabs(cents(f, refPitch(kn))) <= 0.45);
  }
}

TEST_CASE("AC-E3.4 TUNE runs one pass and redraws the post-tune offsets (engine)", "[engine][E3]") {
  Rig r(48000.0, 2, 100);
  // The tune generator has made 32 draws at prepare() (two passes); TUNE takes the next 16.
  fm::XorShift32 g;
  g.seed(0x54554E45u);
  for (int i = 0; i < 32; ++i) g.uniform();
  // Expected lines after one more pass from the current ones.
  double wantW[8][2], wantT[8][2];
  for (int v = 0; v < 8; ++v)
    for (int o = 0; o < 2; ++o) {
      const Vco& c = r.eng->voices[v].vco[o];
      RefVco ref{c.S, c.O, c.tauH, c.W, c.T};
      ref.pass();
      wantW[v][o] = ref.W;
      wantT[v][o] = ref.T;
    }
  r.play(0, 60);
  r.seconds(0.2);
  const double levelBefore = r.eng->voices[0].env[1].e;
  Command c;
  c.type = CmdType::Tune;
  r.inst->post(c);
  r.render(40);  // crosses one control boundary
  for (int v = 0; v < 8; ++v)
    for (int o = 0; o < 2; ++o) {
      const Vco& vc = r.eng->voices[v].vco[o];
      CHECK(vc.P == 2.0 * g.uniform());
      CHECK(vc.W == Catch::Approx(wantW[v][o]).epsilon(1e-12));
      CHECK(vc.T == Catch::Approx(wantT[v][o]).epsilon(1e-12));
    }
  // A sounding note is not retriggered.
  CHECK(r.eng->voices[0].gate);
  CHECK(r.eng->voices[0].env[1].stage == Env::Decay);
  CHECK(r.eng->voices[0].env[1].e == Catch::Approx(levelBefore).margin(1e-9));
}

TEST_CASE("AC-E3.5 portamento", "[engine][E3]") {
  // Time for the lagged key voltage to cover 63.2 % of the step to Kn `kn` (set at a boundary).
  auto glideTau = [](Rig& r, int voice, int vco, int kn) {
    Vco& o = r.eng->voices[voice].vco[vco];
    const double from = o.vlag, to = r.eng->vdacFor(o, kn);
    const double target = from + (to - from) * (1.0 - std::exp(-1.0));
    const double dt = k::kControlStep / r.fs;
    r.toBoundary();
    r.eng->setPitch(voice, kn);
    double prev = from;
    for (int step = 0; step < 100000; ++step) {
      r.render(k::kControlStep);  // one control step: the lag advances once
      if ((to - from) * (o.vlag - target) >= 0.0) return (step + (target - prev) / (o.vlag - prev)) * dt;
      prev = o.vlag;
    }
    return -1.0;
  };
  // ON: both VCOs glide with tau 55.5 ms; the first note after prepare() does not glide.
  {
    Rig r(48000.0);
    r.setPerf(PerfId::PortaTime, 128);
    r.setPerf(PerfId::PortaMode, PORTA_ON);
    r.play(0, 48);
    r.render(k::kControlStep);
    CHECK(r.eng->voices[0].vco[0].vlag == r.eng->voices[0].vco[0].vdac);
    CHECK(r.eng->voices[0].vco[1].vlag == r.eng->voices[0].vco[1].vdac);
    r.seconds(1.0);
    for (int vco = 0; vco < 2; ++vco) {
      const double tau = glideTau(r, 0, vco, vco == 0 ? 24 : 12);
      INFO("vco " << vco + 1 << " tau " << tau);
      CHECK(tau == Catch::Approx(0.0555).epsilon(0.03));
      r.seconds(2.0);
    }
  }
  // UPPER ONLY: voices 1-4 glide, voices 5-8 jump.
  {
    Rig r(48000.0);
    r.setPerf(PerfId::PortaTime, 128);
    r.setPerf(PerfId::PortaMode, PORTA_UPPER_ONLY);
    r.play(0, 48);
    r.play(4, 48);
    r.seconds(1.0);
    r.toBoundary();
    r.eng->setPitch(4, 24);
    r.render(k::kControlStep);
    CHECK(r.eng->voices[4].vco[0].vlag == r.eng->voices[4].vco[0].vdac);
    CHECK(glideTau(r, 0, 0, 24) == Catch::Approx(0.0555).epsilon(0.03));
  }
  // Time 0 jumps.
  {
    Rig r(48000.0);
    r.setPerf(PerfId::PortaTime, 0);
    r.setPerf(PerfId::PortaMode, PORTA_ON);
    r.play(0, 48);
    r.seconds(0.5);
    r.toBoundary();
    r.eng->setPitch(0, 24);
    r.render(k::kControlStep);
    CHECK(r.eng->voices[0].vco[0].vlag == r.eng->voices[0].vco[0].vdac);
  }
}

TEST_CASE("AC-E4.2 VCO-2 range and fine tune", "[engine][E4]") {
  const int ranges[5] = {0, 85, 88, 170, 255};
  const double semis[5] = {-12, 0, 0, 12, 24};
  for (int i = 0; i < 5; ++i) {
    Rig r(96000.0);
    r.setB(B_MIX, 255);
    r.setB(B_VCO2_RANGE, ranges[i]);
    r.play(0, 60);
    r.seconds(0.5);
    const double f = meanFreq(r, 0, 1, 1.0);
    CHECK(std::fabs(cents(f, refPitch(24)) - 100.0 * semis[i]) <= 0.5);
  }
  const int fines[4] = {0, 1, 128, 255};
  const double fc[4] = {-50, -50, 0, 50};
  for (int i = 0; i < 4; ++i) {
    Rig r(96000.0);
    r.setB(B_MIX, 255);
    r.setB(B_VCO2_FINE, fines[i]);
    r.play(0, 60);
    r.seconds(1.0);
    const double f = meanFreq(r, 0, 1, 1.0);
    CHECK(std::fabs(cents(f, refPitch(24)) - fc[i]) <= 0.5);
  }
}

TEST_CASE("AC-E4.3 pitch modulation, bend and master tune", "[engine][E4]") {
  const double base = refPitch(24);
  auto both = [&](Rig& r, double sec, double& c1, double& c2) {
    const double f1 = meanFreq(r, 0, 0, 0.0001);  // keeps counters aligned
    (void)f1;
    Vco& a = r.eng->voices[0].vco[0];
    Vco& b = r.eng->voices[0].vco[1];
    const double a0 = a.cycles, b0 = b.cycles;
    r.seconds(sec);
    c1 = cents((a.cycles - a0) / sec, base);
    c2 = cents((b.cycles - b0) / sec, base);
  };
  // ENV MOD 255 with ENV-1 forced to 1, both polarities, each destination.
  for (int pol = 0; pol < 2; ++pol) {
    for (int dest = 0; dest < 3; ++dest) {
      Rig r(96000.0);
      r.setB(B_VCO_ENV, 255);
      r.setW(W_ENV1_POL, pol);
      r.setW(W_MOD_DEST, dest);
      r.eng->voices[0].env[0].force = true;
      r.eng->voices[0].env[0].forced = 1.0;
      r.play(0, 60);
      r.seconds(1.0);
      double c1, c2;
      both(r, 1.0, c1, c2);
      const double want = pol ? -3600.0 : 3600.0;
      INFO("ENV pol " << pol << " dest " << dest << " c1 " << c1 << " c2 " << c2);
      CHECK(std::fabs(c1 - (dest <= 1 ? want : 0.0)) <= 3.0);
      CHECK(std::fabs(c2 - (dest >= 1 ? want : 0.0)) <= 3.0);
    }
  }
  // LFO MOD 255, square LFO, delay 0.
  for (int dest = 0; dest < 3; ++dest) {
    Rig r(96000.0);
    r.setB(B_VCO_LFO, 255);
    r.setW(W_LFO_WAVE, 2);
    r.setB(B_LFO_RATE, 0);
    r.setW(W_MOD_DEST, dest);
    r.play(0, 60);
    r.seconds(1.0);
    double up1, up2, dn1, dn2;
    both(r, 1.0, up1, up2);
    r.seconds(9.0);
    both(r, 1.0, dn1, dn2);
    INFO("LFO dest " << dest);
    CHECK(std::fabs(up1 - (dest <= 1 ? 1200.0 : 0.0)) <= 3.0);
    CHECK(std::fabs(up2 - (dest >= 1 ? 1200.0 : 0.0)) <= 3.0);
    CHECK(std::fabs(dn1 - (dest <= 1 ? -1200.0 : 0.0)) <= 3.0);
    CHECK(std::fabs(dn2 - (dest >= 1 ? -1200.0 : 0.0)) <= 3.0);
  }
  // Bend VCO sensitivity 34 and 255, lever +-1, each switch.
  for (int sens : {34, 255}) {
    for (int sw = 0; sw < 3; ++sw) {  // 0: VCO-1 only, 1: VCO-2 only, 2: both
      for (double lever : {1.0, -1.0}) {
        Rig r(96000.0);
        r.setPerf(PerfId::BendVco, sens);
        r.setPerf(PerfId::BendVco1Sw, sw != 1);
        r.setPerf(PerfId::BendVco2Sw, sw != 0);
        r.eng->setLever(lever);
        r.play(0, 60);
        r.seconds(0.5);
        double c1, c2;
        both(r, 1.0, c1, c2);
        const double want = (sens == 34 ? 200.0 : 1500.0) * lever;
        INFO("bend " << sens << " sw " << sw << " lever " << lever << " c1 " << c1 << " c2 " << c2);
        CHECK(std::fabs(c1 - (sw != 1 ? want : 0.0)) <= 2.0);
        CHECK(std::fabs(c2 - (sw != 0 ? want : 0.0)) <= 2.0);
      }
    }
  }
  // Master tune 0, 128, 255.
  const int tunes[3] = {0, 128, 255};
  const double tc[3] = {-50.0, 0.0, 50.0};
  for (int i = 0; i < 3; ++i) {
    Rig r(96000.0);
    r.setPerf(PerfId::Tune, tunes[i]);
    r.play(0, 60);
    r.seconds(0.5);
    double c1, c2;
    both(r, 1.0, c1, c2);
    CHECK(std::fabs(c1 - tc[i]) <= 0.5);
    CHECK(std::fabs(c2 - tc[i]) <= 0.5);
  }
}

TEST_CASE("AC-E4.4 LOW FREQ VCO-2 as a cross-mod source", "[engine][E4]") {
  for (int note : {36, 96}) {
    Rig r(48000.0);
    r.setW(W_VCO2_MODE, 1);
    r.setW(W_VCO2_WAVE, 2);
    r.setB(B_PWM, 0);
    r.setB(B_VCO2_RANGE, 85);
    r.setW(W_SYNC, 0);
    r.setB(B_XMOD, 128);
    r.play(0, note);
    r.seconds(1.0);
    const double f2 = meanFreq(r, 0, 1, 4.0);
    CHECK(f2 == Catch::Approx(2.044).epsilon(0.005));
    // VCO-1's frequency in the middle of each half-cycle of VCO-2.
    double lo = 1e9, hi = 0.0;
    for (int i = 0; i < 400; ++i) {
      r.seconds(0.005);
      const double f = r.eng->voices[0].vco[0].freq;
      lo = std::min(lo, f);
      hi = std::max(hi, f);
    }
    INFO("note " << note << " octaves " << std::log2(hi / lo));
    CHECK(std::fabs(1200.0 * (std::log2(hi / lo) - 3.012)) <= 5.0);
  }
}

namespace {
// Duty (fraction of time above 0) of the mixer output over whole periods.
double dutyOf(const std::vector<double>& x) {
  // trim to whole periods between the first and last rising crossings
  size_t first = 0, last = 0;
  for (size_t i = 1; i < x.size(); ++i)
    if (x[i - 1] < 0.0 && x[i] >= 0.0) {
      if (!first) first = i;
      last = i;
    }
  double hi = 0.0;
  for (size_t i = first; i < last; ++i) hi += x[i] > 0.0 ? 1.0 : (x[i] == 0.0 ? 0.5 : 0.0);
  return hi / static_cast<double>(last - first);
}
}  // namespace

TEST_CASE("AC-E5.2 pulse width", "[engine][E5]") {
  for (int vco = 0; vco < 2; ++vco) {
    auto setup = [&](Rig& r) {
      r.setB(B_MIX, vco == 0 ? 0 : 255);
      r.setW(vco == 0 ? W_VCO1_WAVE : W_VCO2_WAVE, 2);
    };
    const int bytes[3] = {0, 128, 255};
    const double duty[3] = {0.5, 0.747, 0.9921};
    for (int i = 0; i < 3; ++i) {
      Rig r(96000.0);
      setup(r);
      r.setW(W_PWM_MODE, 1);
      r.setB(B_PWM, bytes[i]);
      r.play(0, 60);
      r.seconds(1.0);
      std::vector<double> mix;
      r.capture(0, TAP_MIXER, mix);
      r.seconds(1.0);
      const double d = dutyOf(mix);
      INFO("vco " << vco + 1 << " byte " << bytes[i] << " duty " << d);
      CHECK(d == Catch::Approx(duty[i]).margin(0.003));
      if (bytes[i] == 255) {
        const double low = (1.0 - d) / refPitch(24);
        CHECK(low == Catch::Approx(30e-6).margin(2e-6));
      }
    }
    // LFO mode, byte 255, square LFO: alternates 50 % and 99.21 %.
    {
      Rig r(96000.0);
      setup(r);
      r.setW(W_PWM_MODE, 0);
      r.setB(B_PWM, 255);
      r.setW(W_LFO_WAVE, 2);
      r.setB(B_LFO_RATE, 0);
      r.play(0, 60);
      r.seconds(1.0);
      std::vector<double> a, b;
      r.capture(0, TAP_MIXER, a);
      r.seconds(1.0);
      r.stopCapture(0, TAP_MIXER);
      r.seconds(9.0);
      r.capture(0, TAP_MIXER, b);
      r.seconds(1.0);
      CHECK(dutyOf(a) == Catch::Approx(0.9921).margin(0.003));
      CHECK(dutyOf(b) == Catch::Approx(0.5).margin(0.003));
    }
    // ENV-1 mode, byte 255, ENV-1 forced to 1, both polarities.
    for (int pol = 0; pol < 2; ++pol) {
      Rig r(96000.0);
      setup(r);
      r.setW(W_PWM_MODE, 2);
      r.setB(B_PWM, 255);
      r.setW(W_ENV1_POL, pol);
      r.eng->voices[0].env[0].force = true;
      r.eng->voices[0].env[0].forced = 1.0;
      r.play(0, 60);
      r.seconds(1.0);
      std::vector<double> mix;
      r.capture(0, TAP_MIXER, mix);
      r.seconds(1.0);
      CHECK(dutyOf(mix) == Catch::Approx(pol ? 0.0079 : 0.9921).margin(0.003));
    }
  }
}

TEST_CASE("AC-E5.3 hard sync spectrum", "[engine][E5]") {
  for (double f2 : {330.0, 150.0}) {
    Rig r(96000.0);
    r.setW(W_SYNC, 1);
    r.setW(W_VCO2_WAVE, 1);
    r.setB(B_MIX, 255);
    auto& v = r.eng->voices[0].vco;
    v[0].forceFreq = v[1].forceFreq = true;
    v[0].forcedFreq = 220.0;
    v[1].forcedFreq = f2;
    r.seconds(0.5);
    std::vector<double> mix;
    r.capture(0, TAP_MIXER, mix);
    r.render((1u << 17) / 2 + 64);
    const double os = r.osRate();
    const auto spec = amplitudeSpectrum(mix, 0, 1u << 17);
    const double bin = os / (1u << 17);
    double fund = 0.0;
    for (size_t i = 0; i < spec.size(); ++i)
      if (std::fabs(i * bin - 220.0) < 6 * bin) fund = std::max(fund, spec[i]);
    double worst = 0.0, worstF = 0.0;
    for (size_t i = static_cast<size_t>(20.0 / bin); i * bin < 20000.0; ++i) {
      const double h = i * bin / 220.0;
      if (std::fabs(h - std::round(h)) * 220.0 < 8 * bin && std::round(h) >= 1.0) continue;
      if (spec[i] > worst) {
        worst = spec[i];
        worstF = i * bin;
      }
    }
    INFO("VCO-2 " << f2 << " worst " << 20.0 * std::log10(worst / fund) << " dB at " << worstF);
    CHECK(20.0 * std::log10(worst / fund) < -70.0);
    const double f = refineFrequency(mix, 0, (1u << 17), os, 220.0);
    CHECK(std::fabs(cents(f, 220.0)) <= 0.1);
  }
}
