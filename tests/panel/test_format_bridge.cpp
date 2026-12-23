// R-P4 display values, the UI bridge (R-S3) and the real file-load path (AC-D4.1 Er).
#include <catch_amalgamated.hpp>

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "files/files.h"
#include "jp/laws.h"
#include "panel/format.h"
#include "src/bridge.h"
#include "src/snapshot.h"
#include "support/rig.h"

using namespace vsx8;
using namespace tst;

TEST_CASE("AC-P4.1 core: value and engine texts for bytes 0, 128 and 255", "[format][P4]") {
  CHECK(engineText(patchCtl(B_VCF_FREQ), 255) == "18400 Hz");
  CHECK(valueText(patchCtl(B_VCO2_RANGE), 85) == "0");
  CHECK(engineText(patchCtl(B_VCO2_RANGE), 85) == "8'");
  CHECK(engineText(patchCtl(B_VCO2_RANGE), 0) == "16'");
  CHECK(engineText(patchCtl(B_VCO2_RANGE), 170) == "4'");
  CHECK(engineText(patchCtl(B_VCO2_RANGE), 255) == "2'");
  CHECK(valueText(patchCtl(B_VCO2_RANGE), 255) == "+24");
  CHECK(engineText(patchCtl(B_VCA_LEVEL), 0) == "-40.2 dB");
  CHECK(engineText(patchCtl(B_VCA_LEVEL), 30) == "-18.7 dB");
  CHECK(engineText(patchCtl(B_VCA_LEVEL), 128) == "-6.1 dB");
  CHECK(engineText(patchCtl(B_VCA_LEVEL), 255) == "0.0 dB");
  CHECK(valueText(Ctl::Balance, 0) == "L 100 %");
  CHECK(valueText(Ctl::Balance, 128) == "CENTER");
  CHECK(valueText(Ctl::Balance, 191) == "U 50 %");
  CHECK(valueText(patchCtl(B_VCF_FREQ), 128) == "5.0");
  CHECK(valueText(patchCtl(B_VCF_FREQ), 255) == "10.0");
  CHECK(valueText(patchCtl(B_VCO2_FINE), 153) == "+9.8");
  CHECK(valueText(patchCtl(B_VCO2_FINE), 128) == "0.0");
  CHECK(valueText(Ctl::Tune, 0) == "-50.0");
  CHECK(engineText(patchCtl(B_VCF_FREQ), 102) == "442 Hz");
  CHECK(engineText(patchCtl(B_ENV1_A), 128) == "355 ms");
  CHECK(engineText(patchCtl(B_ENV2_D), 128) == "566 ms");
  CHECK(engineText(patchCtl(B_LFO_RATE), 0) == "0.0337 Hz");
  CHECK(engineText(patchCtl(B_LFO_RATE), 255) == "30.0 Hz");
  CHECK(engineText(patchCtl(B_HPF), 0) == "8.00 Hz");
  CHECK(engineText(patchCtl(B_HPF), 255) == "4000 Hz");
  CHECK(engineText(patchCtl(B_HPF), 64) == "617 Hz");
  CHECK(engineText(patchCtl(B_HPF), 30) == "63.4 Hz");
  CHECK(engineText(patchCtl(B_LFO_DELAY), 255) == "4.00 s");
  CHECK(engineText(patchCtl(B_LFO_DELAY), 128) == "132 ms");
  CHECK(engineText(patchCtl(B_LFO_DELAY), 0) == "1 ms");
  CHECK(engineText(patchCtl(B_VCO_LFO), 27) == "\xC2\xB1" "2.1 cents");
  CHECK(engineText(patchCtl(B_VCO_LFO), 51) == "\xC2\xB1" "20.6 cents");
  CHECK(engineText(patchCtl(B_VCO_ENV), 0) == "+0.00 oct");
  CHECK(engineText(patchCtl(B_VCO_ENV), 128) == "+1.39 oct");
  CHECK(engineText(patchCtl(B_XMOD), 128) == "3.02 oct");
  CHECK(engineText(patchCtl(B_XMOD), 255) == "6.95 oct");
  CHECK(engineText(patchCtl(B_ENV1_A), 0) == "1 ms");
  CHECK(engineText(patchCtl(B_ENV1_A), 255) == "6.00 s");
  CHECK(engineText(patchCtl(B_ENV1_D), 255) == "12.00 s");
  CHECK(engineText(patchCtl(B_ENV1_S), 128) == "50 %");
  CHECK(engineText(patchCtl(B_VCF_RES), 255) == "3.80");
  CHECK(engineText(patchCtl(B_VCF_RES), 128) == "1.65");
  CHECK(engineText(patchCtl(B_VCF_RES), 30) == "0.05");
  CHECK(engineText(patchCtl(B_VCF_ENV), 128) == "2.60 oct");
  CHECK(engineText(patchCtl(B_VCF_LFO), 128) == "\xC2\xB1" "1.30 oct");
  CHECK(engineText(patchCtl(B_VCF_KF), 128) == "61 %");
  CHECK(engineText(patchCtl(B_VCF_KF), 191) == "100 %");
  CHECK(engineText(patchCtl(B_VCF_KF), 255) == "140 %");
  CHECK(engineText(patchCtl(B_PWM), 255) == "99 %");
  CHECK(engineText(patchCtl(B_PWM), 128) == "71 %");
  CHECK(engineText(patchCtl(B_PWM), 30) == "51 %");
  CHECK(engineText(patchCtl(B_MIX), 128) == "VCO-1 68 % \xC2\xB7 VCO-2 69 %");
  CHECK(engineText(Ctl::Porta, 0) == "off");
  CHECK(engineText(Ctl::ModRise, 0) == "22 ms");
  CHECK(engineText(Ctl::ModRise, 128) == "521 ms");
  CHECK(engineText(Ctl::ModRise, 255) == "3.32 s");
  CHECK(engineText(Ctl::Volume, 0) == "-inf dB");
  CHECK(engineText(Ctl::ArpRate, 128) == "4.50 steps/s");
  CHECK(engineText(Ctl::BendVco, 34) == "\xC2\xB1" "200.0 cents");
  // every byte formats without an empty string
  for (int c = 0; c < static_cast<int>(Ctl::Count); ++c)
    for (int b : {0, 1, 127, 128, 254, 255}) {
      CHECK(!valueText(static_cast<Ctl>(c), b).empty());
      CHECK(!engineText(static_cast<Ctl>(c), b).empty());
    }
}

namespace {
// The tooltip number of an engine value: `text` must be `prefix`, a number and `suffix`, and the
// number must equal `want` within half of the display step (the formatting's rounding).
bool shows(const std::string& text, const std::string& prefix, double want, double step, const std::string& suffix) {
  if (text.size() < prefix.size() + suffix.size() || text.compare(0, prefix.size(), prefix) != 0 ||
      text.compare(text.size() - suffix.size(), suffix.size(), suffix) != 0)
    return false;
  const std::string mid = text.substr(prefix.size(), text.size() - prefix.size() - suffix.size());
  char* end = nullptr;
  const double x = std::strtod(mid.c_str(), &end);
  if (mid.empty() || *end) return false;
  return std::fabs(x - want) <= step / 2.0 + 1e-9 * (1.0 + std::fabs(want));
}
// Hz with three significant digits.
bool showsHz(const std::string& t, double hz) {
  return shows(t, "", hz, std::pow(10.0, std::floor(std::log10(hz)) - 2.0), " Hz");
}
// Times under 1 s in ms without decimals, others in s with two decimals.
bool showsTime(const std::string& t, double sec) {
  return sec < 1.0 ? shows(t, "", sec * 1000.0, 1.0, " ms") : shows(t, "", sec, 0.01, " s");
}
bool showsDb(const std::string& t, double gain) {
  return gain <= 0.0 ? t == "-inf dB" : shows(t, "", 20.0 * std::log10(gain), 0.1, " dB");
}
bool showsPct(const std::string& t, double fraction) { return shows(t, "", fraction * 100.0, 1.0, " %"); }
const char* const kPm = "\xC2\xB1";  // ±
}  // namespace

// Every slider and knob at bytes 0, 128 and 255: the tooltip's engine value is the value the engine
// computes from the byte through its own control law (core/jp/laws.h, used by the engine's render),
// shown within the rounding of its format (R-P4).
TEST_CASE("AC-P4.1 core: every tooltip engine value equals the engine's", "[format][P4]") {
  int checked = 0;
  for (int c = 0; c < static_cast<int>(Ctl::Count); ++c) {
    for (int b : {0, 128, 255}) {
      const Ctl ctl = static_cast<Ctl>(c);
      const std::string t = engineText(ctl, b);
      const double x = law::volt(c, b);
      bool ok = false;
      switch (ctl) {
        case Ctl::Volume: ok = showsDb(t, law::volumeGain(x)); break;
        case Ctl::Balance: {
          const double gL = law::balanceLowerGain(x), gU = law::balanceUpperGain(x);
          ok = gU < 1.0   ? shows(t, "L ", (1.0 - gU) * 100.0, 1.0, " %")
               : gL < 1.0 ? shows(t, "U ", (1.0 - gL) * 100.0, 1.0, " %")
                          : t == "CENTER";
          break;
        }
        case Ctl::ArpRate: ok = shows(t, "", law::arpRateHz(x), 0.01, " steps/s"); break;
        case Ctl::Tune: ok = shows(t, "", law::fineCents(x), 0.1, " cents"); break;
        case Ctl::BendVco: ok = shows(t, kPm, law::bendVcoCents(x), 0.1, " cents"); break;
        case Ctl::BendVcf: ok = shows(t, kPm, law::bendVcfOct(x), 0.01, " oct"); break;
        case Ctl::ModVco: ok = shows(t, kPm, 1200.0 * law::padVcoOct(x), 0.1, " cents"); break;
        case Ctl::ModVcf: ok = shows(t, kPm, law::padVcfOct(x), 0.01, " oct"); break;
        case Ctl::ModRise: ok = showsTime(t, law::padRiseSec(x)); break;
        case Ctl::Porta: ok = law::portaBypassed(x) ? t == "off" : showsTime(t, law::portaTauSec(x)); break;
        default: break;
      }
      switch (c) {
        case B_LFO_RATE: ok = showsHz(t, law::lfoRateHz(x)); break;
        case B_LFO_DELAY: ok = showsTime(t, law::lfoDelaySec(x)); break;
        case B_VCO_LFO: ok = shows(t, kPm, 1200.0 * law::vcoLfoModOct(x), 0.1, " cents"); break;
        case B_VCO_ENV: ok = shows(t, "+", law::vcoEnvModOct(x), 0.01, " oct"); break;
        case B_PWM: ok = showsPct(t, law::pwmDuty(x)); break;
        case B_XMOD: ok = shows(t, "", 2.0 * law::xmodOct(x), 0.01, " oct"); break;
        case B_VCO2_RANGE: {
          const double s = law::vco2RangeSemis(x);
          ok = s == -12.0 ? t == "16'" : s == 0.0 ? t == "8'" : s == 12.0 ? t == "4'" : s == 24.0 ? t == "2'"
                                                                                       : shows(t, "", s, 1.0, "");
          break;
        }
        case B_VCO2_FINE: ok = shows(t, "", law::fineCents(x), 0.1, " cents"); break;
        case B_MIX: {
          const size_t dot = t.find(" \xC2\xB7 ");
          ok = dot != std::string::npos && shows(t.substr(0, dot), "VCO-1 ", law::mixVco1(x) * 100.0, 1.0, " %") &&
               shows(t.substr(dot + 4), "VCO-2 ", law::mixVco2(x) * 100.0, 1.0, " %");
          break;
        }
        case B_HPF: ok = showsHz(t, law::hpfHz(x)); break;
        case B_VCF_FREQ: ok = showsHz(t, law::vcfFreqHz(x)); break;
        case B_VCF_RES: ok = shows(t, "", law::resK(x), 0.01, ""); break;
        case B_VCF_ENV: ok = shows(t, "", law::vcfEnvOct(x), 0.01, " oct"); break;
        case B_VCF_LFO: ok = shows(t, kPm, law::vcfLfoOct(x), 0.01, " oct"); break;
        case B_VCF_KF: ok = showsPct(t, law::vcfKeyFollow(x)); break;
        case B_VCA_LEVEL: ok = showsDb(t, law::vcaLevelGain(x)); break;
        case B_ENV1_A:
        case B_ENV2_A: ok = showsTime(t, law::envAttackSec(x)); break;
        case B_ENV1_D:
        case B_ENV1_R:
        case B_ENV2_D:
        case B_ENV2_R: ok = showsTime(t, law::envDecaySec(x)); break;
        case B_ENV1_S:
        case B_ENV2_S: ok = showsPct(t, law::envSustain(x)); break;
        default: break;
      }
      INFO("control " << c << " byte " << b << ": " << t);
      CHECK(ok);
      ++checked;
    }
  }
  CHECK(checked == 34 * 3);
}

TEST_CASE("AC-U1.1 core: typed entry", "[format][U1]") {
  CHECK(parseTyped(patchCtl(B_VCF_FREQ), "12") == 255);   // out of range clamps
  CHECK(parseTyped(patchCtl(B_VCF_FREQ), "abc") == -1);   // not a number: revert
  CHECK(parseTyped(patchCtl(B_VCF_FREQ), "5.1") == 130);  // the nearest byte
  CHECK(parseTyped(patchCtl(B_VCO2_RANGE), "7") == 133);  // +7 semitones: the zone centre (R-E3)
  CHECK(parseTyped(patchCtl(B_VCO2_FINE), "10") == 153);  // +9.8 cents
  CHECK(parseTyped(Ctl::Balance, "CENTER") == 128);
  CHECK(parseTyped(Ctl::Balance, "L 100 %") == 0);
  CHECK(parseTyped(Ctl::Balance, "U 50") == 192);
}

TEST_CASE("AC-S3.2 core: the view is complete on connect, then only the changes", "[bridge][S3]") {
  Rig r(48000.0);
  r.render(256);
  Snapshot s;
  r.inst->snapshot(s);
  ViewEncoder enc;
  const std::string full = enc.encode(s, true);
  for (const char* key : {"\"upper\":", "\"lower\":", "\"perf\":", "\"perfText\":", "\"settings\":", "\"display\":",
                          "\"leds\":", "\"names\":", "\"presets\":", "\"lastPreset\":", "\"lever\":", "\"pad\":",
                          "\"pedal\":", "\"splitLearn\":", "\"writeArmed\":", "\"pending\":",
                          "\"midiMap\":", "\"midiLearn\":"})
    CHECK(full.find(key) != std::string::npos);
  CHECK(full.find("\"full\":true") != std::string::npos);
  r.inst->snapshot(s);
  CHECK(enc.encode(s, false).empty());  // nothing changed
  UiRequest q = handleUiMessage(*r.inst, "{\"t\":\"field\",\"f\":10,\"v\":12}");
  CHECK(q.kind == UiRequest::None);
  r.render(256);
  r.inst->snapshot(s);
  const std::string diff = enc.encode(s, false);
  CHECK(diff.find("\"upper\":") != std::string::npos);
  CHECK(diff.find("\"names\":") == std::string::npos);
  CHECK(r.core->model.half[kUpper].patch.b[B_VCF_FREQ] == 12);
}

TEST_CASE("AC-M4.1 core: the controller-map messages and view keys", "[bridge][M4][S3]") {
  Rig r(48000.0);
  MidiMap& m = r.core->model.midiMap;
  m = MidiMap{};
  std::strcpy(m.name, "A \"B\"");
  m.control[85] = CTL_BUTTON1 + BTN_WRITE;
  m.control[20] = CTL_PORTA_MODE;
  m.mode[20] = MM_ONOFF;
  m.control[74] = CTL_FIELD1 + B_VCF_FREQ;
  ViewEncoder enc;
  auto s = std::make_unique<Snapshot>();
  auto view = [&](bool complete) {
    r.render(256);
    r.inst->snapshot(*s);
    return enc.encode(*s, complete);
  };
  auto has = [](const std::string& v, const std::string& part) { return v.find(part) != std::string::npos; };
  std::string v = view(true);
  CHECK(has(v, "\"midiMap\":{\"name\":\"A \\\"B\\\"\",\"map\":{\"vcf_freq\":{\"cc\":74,\"mode\":\"value\"},"
               "\"porta_mode\":{\"cc\":20,\"mode\":\"onoff\"},\"btn_write\":{\"cc\":85,\"mode\":\"value\"}}}"));
  CHECK(has(v, "\"midiLearn\":{\"armed\":\"\",\"result\":null}"));
  // learn, twice the same: the counter makes the second result a change
  for (int n = 1; n <= 2; ++n) {
    CHECK(handleUiMessage(*r.inst, "{\"t\":\"midiLearn\",\"control\":\"lfo_wave\"}").kind == UiRequest::None);
    v = view(false);
    CHECK(has(v, "\"midiLearn\":{\"armed\":\"lfo_wave\",\"result\":"));
    CHECK(!has(v, "midiMap"));
    r.midi({0xB0, 74, 127});
    v = view(false);
    CHECK(has(v, "\"midiLearn\":{\"armed\":\"\",\"result\":{\"n\":" + std::to_string(n) +
                     ",\"control\":\"lfo_wave\",\"cc\":74,\"mode\":\"step\",\"lost\":\"" +
                     (n == 1 ? "vcf_freq" : "") + "\"}}"));
    CHECK(has(v, "\"lfo_wave\":{\"cc\":74,\"mode\":\"step\"}") == (n == 1));  // the map changes only once
  }
  // cancel: only `armed` changes
  handleUiMessage(*r.inst, "{\"t\":\"midiLearn\",\"control\":\"tune\"}");
  CHECK(has(view(false), "\"armed\":\"tune\""));
  CHECK(handleUiMessage(*r.inst, "{\"t\":\"midiLearn\",\"control\":\"\"}").kind == UiRequest::None);
  CHECK(has(view(false), "\"midiLearn\":{\"armed\":\"\",\"result\":{\"n\":2,"));
  // mode and clear
  CHECK(handleUiMessage(*r.inst, "{\"t\":\"midiMode\",\"control\":\"lfo_wave\",\"mode\":\"value\"}").kind ==
        UiRequest::None);
  CHECK(has(view(false), "\"lfo_wave\":{\"cc\":74,\"mode\":\"value\"}"));
  CHECK(handleUiMessage(*r.inst, "{\"t\":\"midiClear\",\"control\":\"lfo_wave\"}").kind == UiRequest::None);
  v = view(false);
  CHECK(has(v, "\"midiMap\":"));
  CHECK(!has(v, "lfo_wave"));
  // none of them is panel input
  r.btn(BTN_WRITE);
  for (const char* msg : {"{\"t\":\"midiLearn\",\"control\":\"mix\"}", "{\"t\":\"midiClear\",\"control\":\"btn_write\"}",
                          "{\"t\":\"midiMode\",\"control\":\"porta_mode\",\"mode\":\"step\"}"})
    handleUiMessage(*r.inst, msg);
  r.render(64);
  CHECK(r.core->learn.armed == CTL_FIELD1 + B_MIX);
  CHECK(r.core->panel.writeArmed);
  const MidiMap before = m;
  for (const char* bad :
       {"{\"t\":\"midiLearn\"}", "{\"t\":\"midiLearn\",\"control\":\"bank\"}", "{\"t\":\"midiLearn\",\"control\":11}",
        "{\"t\":\"midiClear\",\"control\":\"\"}", "{\"t\":\"midiClear\",\"control\":\"nothing\"}",
        "{\"t\":\"midiMode\",\"control\":\"porta_mode\"}", "{\"t\":\"midiMode\",\"control\":\"porta_mode\",\"mode\":\"x\"}",
        "{\"t\":\"midiMode\",\"control\":\"vcf_freq\",\"mode\":\"step\"}"})
    CHECK(handleUiMessage(*r.inst, bad).kind == UiRequest::Malformed);
  r.render(64);
  CHECK(std::memcmp(&m, &before, sizeof m) == 0);
  CHECK(r.core->learn.armed == CTL_FIELD1 + B_MIX);  // a malformed message does not cancel
}

TEST_CASE("AC-D4.1 the load path shows Er for malformed files", "[bridge][D4]") {
  Rig r(48000.0);
  const std::string good = writePatchFile(Slot{initPatch(), makeName("OK")});
  const std::string bad[] = {"", std::string(good) + std::string((1u << 20), ' '),
                             std::string(good).replace(good.find("\"vsx8\": 2"), 9, "\"vsx8\": 3")};
  for (const std::string& t : bad) {
    r.seconds(2.1);
    CHECK(loadFileText(*r.inst, "x.vsx8", t, 1) == "malformed");
    r.render(64);
    CHECK(r.display() == "__Er");
  }
  r.seconds(2.1);
  CHECK(loadFileText(*r.inst, "sound.wav", good, 2) == "malformed");  // not a VSX-8 file
  r.render(64);
  CHECK(r.display() == "__Er");
  r.seconds(2.1);
  CHECK(loadFileText(*r.inst, "ok.vsx8", good, 3) == "loaded");
  r.render(64);
  CHECK(std::string(r.core->model.half[kUpper].name.c) == "OK");
  CHECK(r.core->model.half[kUpper].manual);
  r.seconds(2.1);
  CHECK(loadFileText(*r.inst, "old.VJP8", good, 4) == "loaded");  // the extension from before the rename (D-124)
}

// The core's part of AC-K2.2: the build's keyboard-play default reaches the first-run state and the
// UI's view, which the UI follows (ui/src/App.svelte). The plugin build sets it off (slice 6); the
// web build sets it on (web/worklet.cpp vsx8_init).
TEST_CASE("AC-K2.2 core: keyboard play starts from the build's default", "[bridge][K2]") {
  for (const bool on : {false, true}) {
    Instrument inst(48000.0, 256);
    inst.setKeyboardPlayDefault(on);
    StateBlob empty;
    empty.size = 0;
    inst.loadState(empty);  // first run: nothing saved
    std::vector<float> L(256), R(256);
    inst.render(L.data(), R.data(), 256);
    Snapshot s;
    inst.snapshot(s);
    CHECK(s.model.keyboardPlay == (on ? 1 : 0));
    ViewEncoder enc;
    CHECK(enc.encode(s, true).find(on ? "\"keyboardPlay\":1" : "\"keyboardPlay\":0") != std::string::npos);
  }
}
