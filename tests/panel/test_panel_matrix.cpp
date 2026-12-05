// AC-P3.1: display, decimal points and LEDs against a golden matrix derived by hand from §5.2 and §5.3
// (tests/golden/panel_matrix.txt).
#include <catch_amalgamated.hpp>

#include <fstream>
#include <functional>
#include <map>
#include <sstream>

#include "files/state.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

namespace {
const char* kLedNames[LED_COUNT] = {
    "LFO_LOWER",  "LFO_UPPER",  "ARP_RANGE1", "ARP_RANGE2",    "ARP_RANGE3",   "ARP_RANGE4", "ARP_UP",
    "ARP_DOWN",   "ARP_UD",     "ARP_RANDOM", "ASSIGN_SOLO",   "ASSIGN_UNISON", "ASSIGN_POLY1", "ASSIGN_POLY2",
    "HOLD_LOWER", "HOLD_UPPER", "KEY_DUAL",   "KEY_SPLIT",     "KEY_WHOLE",    "PANEL_LOWER", "PANEL_UPPER",
    "TUNE",       "PATCH1",     "PATCH2",     "PATCH3",        "PATCH4",       "PATCH5",     "PATCH6",
    "PATCH7",     "PATCH8",     "MANUAL",     "PRESET_A",      "PRESET_B",     "PRESET_C",   "PRESET_D",
    "PRESET_E",   "PRESET_F",   "PRESET_G",   "PRESET_H",      "MEMORY_PROTECT", "WRITE",    "DATA_CHECK"};

struct Fresh : Rig {
  Fresh() : Rig(48000.0) {
    core->model = core->firstRun();
    core->updateInputs();
    reprepare();
  }
};
void perf(Rig& r, PerfId id, int v) { r.cmdPerf(id, v); }
void cmdType(Rig& r, CmdType t) {
  Command c;
  c.type = t;
  r.cmd(c);
}

std::map<std::string, std::function<void(Rig&)>> scenarios() {
  std::map<std::string, std::function<void(Rig&)>> s;
  s["first_run"] = [](Rig&) {};
  s["split"] = [](Rig& r) { r.btn(BTN_KEY_SPLIT); };
  s["dual"] = [](Rig& r) { r.btn(BTN_KEY_DUAL); };
  s["split_upper_edited"] = [](Rig& r) {
    r.btn(BTN_KEY_SPLIT);
    r.panelField(B_VCF_FREQ, 1);
  };
  s["split_both_edited"] = [](Rig& r) {
    r.btn(BTN_KEY_SPLIT);
    r.panelField(B_VCF_FREQ, 1);
    r.btn(BTN_PANEL_LOWER);
    r.panelField(B_VCF_FREQ, 1);
  };
  s["split_lower_manual"] = [](Rig& r) {
    r.btn(BTN_KEY_SPLIT);
    r.btn(BTN_PANEL_LOWER);
    r.panelField(B_VCF_FREQ, 1);
    r.btn(BTN_MANUAL);
  };
  s["upper_manual_edited"] = [](Rig& r) {
    r.btn(BTN_MANUAL);
    r.panelField(B_VCF_FREQ, 1);
  };
  s["whole_lower_edited"] = [](Rig& r) {
    r.btn(BTN_KEY_SPLIT);
    r.btn(BTN_PANEL_LOWER);
    r.panelField(B_VCF_FREQ, 1);
    r.btn(BTN_KEY_WHOLE);
  };
  s["pending_upper"] = [](Rig& r) { r.btn(BTN_PATCH3); };
  s["pending_upper_edited"] = [](Rig& r) {
    r.panelField(B_VCF_FREQ, 1);
    r.btn(BTN_PATCH3);
  };
  s["pending_lower"] = [](Rig& r) {
    r.btn(BTN_KEY_SPLIT);
    r.btn(BTN_PANEL_LOWER);
    r.btn(BTN_PATCH4);
  };
  s["pending_timeout"] = [](Rig& r) { r.btn(BTN_PATCH3); };
  s["slot_selected"] = [](Rig& r) {
    r.btn(BTN_PATCH2);
    r.btn(BTN_PATCH7);
  };
  s["split_learn"] = [](Rig& r) { r.btn(BTN_KEY_SPLIT, true); };
  s["split_learn_in_split"] = [](Rig& r) {
    r.btn(BTN_KEY_SPLIT);
    r.btn(BTN_KEY_SPLIT, true);
  };
  s["split_learn_edited"] = [](Rig& r) {
    r.panelField(B_VCF_FREQ, 1);
    r.btn(BTN_KEY_SPLIT, true);
  };
  s["message_over_split_learn"] = [](Rig& r) {
    r.btn(BTN_KEY_SPLIT, true);
    cmdType(r, CmdType::FileError);
  };
  s["message_hides_points"] = s["split_both_edited"];
  s["message_hides_points"] = [](Rig& r) {
    r.btn(BTN_KEY_SPLIT);
    r.panelField(B_VCF_FREQ, 1);
    r.btn(BTN_PANEL_LOWER);
    r.panelField(B_VCF_FREQ, 1);
    cmdType(r, CmdType::FileError);
  };
  s["message_expired"] = s["message_hides_points"];
  s["message_protected"] = [](Rig& r) {
    r.btn(BTN_WRITE);
    r.btn(BTN_PATCH1);
    r.btn(BTN_PATCH2);
  };
  s["message_ok"] = [](Rig& r) {
    perf(r, PerfId::MemProtect, 0);
    r.btn(BTN_WRITE);
    r.btn(BTN_PRESET_C);
    perf(r, PerfId::MemProtect, 1);
  };
  s["message_over_pending"] = [](Rig& r) {
    r.btn(BTN_PATCH3);
    cmdType(r, CmdType::FileError);
  };
  s["message_reset"] = [](Rig& r) {
    StateBlob b;
    b.size = 12;
    std::memcpy(b.data, "XXXXXXXXXXXX", 12);
    r.inst->loadState(b);
    r.render(1);
  };
  s["write_armed"] = [](Rig& r) { r.btn(BTN_WRITE); };
  s["write_armed_pending"] = [](Rig& r) {
    r.btn(BTN_WRITE);
    r.btn(BTN_PATCH5);
  };
  s["tune"] = [](Rig& r) { r.btn(BTN_TUNE); };
  s["preset_d"] = [](Rig& r) { r.btn(BTN_PRESET_D); };
  s["preset_d_then_manual"] = [](Rig& r) {
    r.btn(BTN_PRESET_D);
    r.btn(BTN_MANUAL);
  };
  s["preset_d_then_edit"] = [](Rig& r) {
    r.btn(BTN_PRESET_D);
    r.panelField(B_VCF_FREQ, 1);
  };
  s["preset_d_then_key_mode"] = [](Rig& r) {
    r.btn(BTN_PRESET_D);
    r.btn(BTN_KEY_WHOLE);
  };
  s["arp_hold"] = [](Rig& r) {
    r.btn(BTN_ARP_UP);
    r.btn(BTN_HOLD_LOWER);
    r.btn(BTN_ARP_RANGE2);
  };
  s["arp_off_unison_hold_upper"] = [](Rig& r) {
    r.btn(BTN_ARP_UP);
    r.btn(BTN_ARP_UP);
    r.btn(BTN_ASSIGN_UNISON);
    r.btn(BTN_HOLD_UPPER);
  };
  s["protect_off"] = [](Rig& r) { perf(r, PerfId::MemProtect, 0); };
  s["data_check"] = [](Rig& r) { cmdType(r, CmdType::ExportDone); };
  s["lfo"] = [](Rig&) {};
  return s;
}
}  // namespace

TEST_CASE("AC-P3.1 display and LEDs match the golden matrix", "[panel][P3]") {
  std::ifstream in(std::string(VJP8_SOURCE_DIR) + "/tests/golden/panel_matrix.txt");
  REQUIRE(in.good());
  const auto sc = scenarios();
  std::string line;
  int rows = 0;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::stringstream ss(line);
    std::string head, display, leds, bar;
    std::getline(ss, head, '|');
    std::getline(ss, display, '|');
    std::getline(ss, leds);
    auto trim = [](std::string x) {
      x.erase(0, x.find_first_not_of(' '));
      x.erase(x.find_last_not_of(' ') + 1);
      return x;
    };
    head = trim(head);
    display = trim(display);
    leds = trim(leds);
    const auto at = head.find('@');
    const std::string name = head.substr(0, at);
    const double t = std::stod(head.substr(at + 1));
    REQUIRE(sc.count(name));
    Fresh r;
    r.seconds(0.05);
    sc.at(name)(r);
    r.toBoundary();
    const uint64_t t0 = r.eng->sampleCounter();
    r.render(static_cast<size_t>(t * r.fs) - (r.eng->sampleCounter() - t0));
    const PanelView v = r.core->computeView();
    std::string got;
    for (int i = 0; i < 4; ++i) {
      got.push_back(v.digit[i] ? v.digit[i] : '_');
      if (v.dp[i]) got.push_back('.');
    }
    std::string gotLeds;
    for (int i = 0; i < LED_COUNT; ++i) {
      if (name != "lfo" && (i == LED_LFO_LOWER || i == LED_LFO_UPPER)) continue;
      if (v.led[i]) gotLeds += (gotLeds.empty() ? "" : " ") + std::string(kLedNames[i]);
    }
    INFO(head);
    CHECK(got == display);
    CHECK(gotLeds == leds);
    ++rows;
  }
  CHECK(rows >= 40);
}
