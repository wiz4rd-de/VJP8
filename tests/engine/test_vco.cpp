// R-E4 pitch, R-E5 waveforms and band-limiting, R-E6 mixer.
#include <catch_amalgamated.hpp>

#include <cmath>

#include "jp/mathfn.h"
#include "support/dsp.h"
#include "support/rig.h"

using namespace vsx8;
using namespace tst;

TEST_CASE("AC-E4.1 VCO-1 pitch for each range", "[engine][E4]") {
  Rig r(96000.0);
  for (int range = 0; range < 4; ++range) {
    r.setW(W_VCO1_RANGE, range);
    for (int note : {36, 60, 96}) {
      r.play(0, note);
      r.seconds(0.1);
      std::vector<double> mix;
      r.capture(0, TAP_MIXER, mix);
      r.seconds(1.0);
      r.stopCapture(0, TAP_MIXER);
      const double f = crossingFrequency(mix, 0, mix.size(), r.osRate(), false);  // saw resets
      const double want = 440.0 * std::pow(2.0, (note - 69) / 12.0 + (range - 1));
      INFO("range " << range << " note " << note << " f " << f);
      CHECK(std::fabs(cents(f, want)) <= 0.5);
    }
  }
}

namespace {
double expected(int vco, int wave, double p, double duty) {
  if (vco == 0) {
    switch (wave) {
      case 0: return 4.0 * std::fabs(p - 0.5) - 1.0;
      case 1: return 2.0 * p - 1.0;
      case 2: return p < duty ? 1.0 : -1.0;
      default: return p < 0.5 ? 1.0 : -1.0;
    }
  }
  switch (wave) {
    case 0: return std::cos(2.0 * tst::kPi * p);
    case 1: return 2.0 * p - 1.0;
    default: return p < duty ? 1.0 : -1.0;
  }
}
}  // namespace

TEST_CASE("AC-E5.1 waveform shapes at 100 Hz", "[engine][E5]") {
  for (int vco = 0; vco < 2; ++vco) {
    for (int wave = 0; wave < 4; ++wave) {
      Rig r(96000.0);
      r.setB(B_MIX, vco == 0 ? 0 : 255);
      r.setW(vco == 0 ? W_VCO1_WAVE : W_VCO2_WAVE, wave);
      r.setB(B_PWM, 0);  // pulse: duty 50 % (square at slider 0)
      for (auto& v : r.eng->voices[0].vco) {
        v.forceFreq = true;
        v.forcedFreq = 100.0;
      }
      r.seconds(1.0);
      const double os = r.osRate();
      const size_t period = static_cast<size_t>(os / 100.0 + 0.5);
      if (vco == 1 && wave == 3) {
        // Noise: the mixer carries the half's noise signal, the same in every voice of the half.
        std::vector<double> a, b;
        r.capture(0, TAP_MIXER, a);
        r.capture(3, TAP_MIXER, b);
        r.seconds(0.1);
        // The same noise; VCO-1's gain law::mixVco1 is about 2e-11 at a smoothed m near 255 (its control
        // stage is far below the knee, R-E6), so only VCO-2's gain law::mixVco2 passes the shared noise.
        REQUIRE(a.size() == b.size());
        double diff = 0.0;
        for (size_t i = 0; i < a.size(); ++i) diff = std::max(diff, std::fabs(a[i] - b[i]));
        CHECK(diff < 1e-9);
        CHECK(rms(a, 0, a.size()) == Catch::Approx(0.167).epsilon(0.1));
        continue;
      }
      r.toBoundary();
      std::vector<double> mix;
      r.eng->voices[0].vco[vco].phase = 0.0;  // the period starts with the next oversampled sample
      r.capture(0, TAP_MIXER, mix);
      r.render(static_cast<size_t>(r.fs / 100.0) + 4);
      // One oversampled sample of band-limiting delay: mix[1 + i] is phase (i + 1)/period.
      const double guard = 0.01;  // 2 % of the period around each discontinuity: +-1 %
      double worst = 0.0;
      for (size_t i = 0; i < period; ++i) {
        const double p = static_cast<double>(i + 1) / period;
        const double ph = p >= 1.0 ? p - 1.0 : p;
        bool nearDisc = ph < guard || ph > 1.0 - guard;
        if ((wave >= 2 || (vco == 0 && wave == 0)) && std::fabs(ph - 0.5) < guard) nearDisc = true;
        if (nearDisc) continue;
        worst = std::max(worst, std::fabs(mix[1 + i] - expected(vco, wave, ph, 0.5)));
      }
      INFO("vco " << vco + 1 << " wave " << wave << " worst " << worst);
      CHECK(worst <= 0.02);  // 2 % of full scale (1.0)
      if (wave == 1) CHECK(mix[1 + period / 4] < mix[1 + period / 2]);  // the saw rises
      if ((vco == 0 && wave == 0) || (vco == 1 && wave == 0)) {
        // at +1 at the reset: the sample at the start of the period
        CHECK(mix[1] == Catch::Approx(1.0).margin(0.02));
      }
    }
  }
}

TEST_CASE("AC-E5.4 saw alias components below 20 kHz", "[engine][E5]") {
  for (int note : {60, 96}) {
    Rig r(96000.0);
    r.play(0, note);
    r.seconds(1.0);
    std::vector<double> mix;
    r.capture(0, TAP_MIXER, mix);
    r.render((1u << 17) / 2 + 64);
    const double os = r.osRate();
    const double f = r.eng->voices[0].vco[0].freq;
    const auto spec = amplitudeSpectrum(mix, 0, 1u << 17);
    const double bin = os / (1u << 17);
    double fund = 0.0;
    for (size_t i = 0; i < spec.size(); ++i)
      if (std::fabs(i * bin - f) < 6 * bin) fund = std::max(fund, spec[i]);
    double worst = 0.0, worstF = 0.0;
    for (size_t i = static_cast<size_t>(20.0 / bin); i * bin < 20000.0; ++i) {
      const double fr = i * bin;
      const double h = fr / f;
      if (std::fabs(h - std::round(h)) * f < 8 * bin && std::round(h) >= 1.0) continue;  // a harmonic
      if (spec[i] > worst) {
        worst = spec[i];
        worstF = fr;
      }
    }
    const double db = 20.0 * std::log10(worst / fund);
    INFO("note " << note << " worst alias " << db << " dB at " << worstF << " Hz");
    CHECK(db < -70.0);
  }
}

TEST_CASE("AC-E6.1 source mix gains", "[engine][E6]") {
  const int mixes[5] = {0, 64, 128, 191, 255};
  const double g1[5] = {1.0, 0.8461, 0.6826, 0.3055, 0.0}, g2[5] = {0.0, 0.2746, 0.6856, 0.8537, 1.0};
  for (int i = 0; i < 5; ++i) {
    Rig r(96000.0);
    r.setW(W_VCO1_WAVE, 3);
    r.setW(W_VCO2_WAVE, 0);
    r.setB(B_MIX, mixes[i]);
    auto& v = r.eng->voices[0].vco;
    v[0].forceFreq = v[1].forceFreq = true;
    v[0].forcedFreq = 200.0;
    v[1].forcedFreq = 300.0;
    r.seconds(1.0);
    std::vector<double> mix;
    r.capture(0, TAP_MIXER, mix);
    r.seconds(1.0);
    const double os = r.osRate();
    const double a1 = toneAmplitude(mix, 0, mix.size(), os, 200.0) / (4.0 / tst::kPi);
    const double a2 = toneAmplitude(mix, 0, mix.size(), os, 300.0);
    INFO("mix " << mixes[i] << " a1 " << a1 << " a2 " << a2);
    if (g1[i] == 0.0) CHECK(std::fabs(a1) <= 0.01);
    else CHECK(a1 == Catch::Approx(g1[i]).epsilon(0.01));
    if (g2[i] == 0.0) CHECK(std::fabs(a2) <= 0.01);
    else CHECK(a2 == Catch::Approx(g2[i]).epsilon(0.01));
  }
}
