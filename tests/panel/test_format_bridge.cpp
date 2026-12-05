// R-P4 display values, the UI bridge (R-S3) and the real file-load path (AC-D4.1 Er).
#include <catch_amalgamated.hpp>

#include <cstring>
#include <memory>

#include "files/files.h"
#include "panel/format.h"
#include "src/bridge.h"
#include "src/snapshot.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

TEST_CASE("AC-P4.1 core: value and engine texts for bytes 0, 128 and 255", "[format][P4]") {
  CHECK(engineText(patchCtl(B_VCF_FREQ), 255) == "18400 Hz");
  CHECK(valueText(patchCtl(B_VCO2_RANGE), 85) == "0");
  CHECK(engineText(patchCtl(B_VCO2_RANGE), 85) == "8'");
  CHECK(engineText(patchCtl(B_VCO2_RANGE), 0) == "16'");
  CHECK(engineText(patchCtl(B_VCO2_RANGE), 170) == "4'");
  CHECK(engineText(patchCtl(B_VCO2_RANGE), 255) == "2'");
  CHECK(valueText(patchCtl(B_VCO2_RANGE), 255) == "+24");
  CHECK(engineText(patchCtl(B_VCA_LEVEL), 0) == "-inf dB");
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
  CHECK(engineText(patchCtl(B_LFO_RATE), 0) == "0.0500 Hz");
  CHECK(engineText(patchCtl(B_LFO_RATE), 255) == "40.0 Hz");
  CHECK(engineText(patchCtl(B_HPF), 0) == "8.00 Hz");
  CHECK(engineText(patchCtl(B_HPF), 255) == "4000 Hz");
  CHECK(engineText(patchCtl(B_LFO_DELAY), 255) == "4.00 s");
  CHECK(engineText(patchCtl(B_ENV1_A), 0) == "1 ms");
  CHECK(engineText(patchCtl(B_ENV1_A), 255) == "5.00 s");
  CHECK(engineText(patchCtl(B_ENV1_D), 255) == "10.00 s");
  CHECK(engineText(patchCtl(B_ENV1_S), 128) == "50 %");
  CHECK(engineText(patchCtl(B_VCF_RES), 255) == "3.80");
  CHECK(engineText(patchCtl(B_VCF_KF), 255) == "120 %");
  CHECK(engineText(patchCtl(B_PWM), 255) == "99 %");
  CHECK(engineText(patchCtl(B_MIX), 128) == "VCO-1 50 % \xC2\xB7 VCO-2 50 %");
  CHECK(engineText(Ctl::Porta, 0) == "off");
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

TEST_CASE("AC-U1.1 core: typed entry", "[format][U1]") {
  CHECK(parseTyped(patchCtl(B_VCF_FREQ), "12") == 255);   // out of range clamps
  CHECK(parseTyped(patchCtl(B_VCF_FREQ), "abc") == -1);   // not a number: revert
  CHECK(parseTyped(patchCtl(B_VCF_FREQ), "5.1") == 130);  // the nearest byte
  CHECK(parseTyped(patchCtl(B_VCO2_RANGE), "7") == 135);  // +7 semitones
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
                          "\"pedal\":", "\"splitLearn\":", "\"writeArmed\":", "\"pending\":"})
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

TEST_CASE("AC-D4.1 the load path shows Er for malformed files", "[bridge][D4]") {
  Rig r(48000.0);
  const std::string good = writePatchFile(Slot{initPatch(), makeName("OK")});
  const std::string bad[] = {"", std::string(good) + std::string((1u << 20), ' '),
                             std::string(good).replace(good.find("\"vjp8\": 1"), 9, "\"vjp8\": 2")};
  for (const std::string& t : bad) {
    r.seconds(2.1);
    CHECK(loadFileText(*r.inst, "x.vjp8", t, 1) == "malformed");
    r.render(64);
    CHECK(r.display() == "__Er");
  }
  r.seconds(2.1);
  CHECK(loadFileText(*r.inst, "sound.wav", good, 2) == "malformed");  // not a VJP8 file
  r.render(64);
  CHECK(r.display() == "__Er");
  r.seconds(2.1);
  CHECK(loadFileText(*r.inst, "ok.vjp8", good, 3) == "loaded");
  r.render(64);
  CHECK(std::string(r.core->model.half[kUpper].name.c) == "OK");
  CHECK(r.core->model.half[kUpper].manual);
}
