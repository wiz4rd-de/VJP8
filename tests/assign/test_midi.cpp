// R-M1 MIDI receive, R-M2 stream robustness, R-M3 the controller map, R-M4 learn.
#include <catch_amalgamated.hpp>

#include <cmath>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "files/files.h"
#include "panel/controls.h"
#include "src/snapshot.h"
#include "support/rig.h"

using namespace vsx8;
using namespace tst;

TEST_CASE("AC-M1.1 channel, omni and the note range", "[midi][M1]") {
  for (int omni = 0; omni < 2; ++omni) {
    Rig r(48000.0);
    r.cmdPerf(PerfId::MidiChannel, 3);
    r.cmdPerf(PerfId::Omni, omni);
    r.midi({0x90, 60, 100});  // channel 1
    r.midi({0x92, 64, 100});  // channel 3
    r.render(64);
    if (omni) {
      CHECK(r.gated().size() == 2);
    } else {
      CHECK(r.gated().size() == 1);
      CHECK(r.eng->voices[0].kn == 64 - 36);
    }
  }
  Rig r(48000.0);
  r.midi({0x90, 23, 100});
  r.render(64);
  CHECK(r.gated().empty());
  r.midi({0x90, 24, 100});
  r.render(64);
  CHECK(r.gated().size() == 1);
  CHECK(r.eng->voices[0].kn == -12);
  r.midi({0x80, 23, 0});  // ignored
  r.render(64);
  CHECK(r.gated().size() == 1);
}

TEST_CASE("AC-M1.2 control changes and program changes", "[midi][M1]") {
  struct Row {
    int cc, field;
  };
  const int S = kNumBytes;
  const Row rows[] = {{3, B_LFO_RATE},       {9, B_LFO_DELAY},        {12, S + W_LFO_WAVE},    {13, B_VCO_LFO},
                      {14, B_VCO_ENV},       {15, S + W_MOD_DEST},    {16, B_PWM},             {17, S + W_PWM_MODE},
                      {18, B_XMOD},          {19, S + W_VCO1_RANGE},  {20, S + W_VCO1_WAVE},   {21, S + W_SYNC},
                      {22, S + W_VCO2_MODE}, {23, B_VCO2_RANGE},      {24, B_VCO2_FINE},       {25, S + W_VCO2_WAVE},
                      {26, B_MIX},           {27, B_HPF},             {74, B_VCF_FREQ},        {71, B_VCF_RES},
                      {28, S + W_VCF_SLOPE}, {29, B_VCF_ENV},         {30, S + W_VCF_ENV_SEL}, {31, B_VCF_LFO},
                      {70, B_VCF_KF},        {78, B_VCA_LEVEL},       {79, S + W_VCA_LFO},     {102, B_ENV1_A},
                      {103, B_ENV1_D},       {104, B_ENV1_S},         {105, B_ENV1_R},         {106, S + W_ENV1_KF},
                      {107, S + W_ENV1_POL}, {73, B_ENV2_A},          {75, B_ENV2_D},          {76, B_ENV2_S},
                      {72, B_ENV2_R},        {77, S + W_ENV2_KF}};
  auto field = [](const Patch& p, int f) { return f < kNumBytes ? p.b[f] : p.w[f - kNumBytes]; };
  for (int panel = 1; panel >= 0; --panel) {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    r.cmdPerf(PerfId::PanelMode, panel);
    const int half = panel ? kUpper : kLower, other = panel ? kLower : kUpper;
    for (const Row& row : rows) {
      const Patch otherBefore = r.patch(other);
      r.midi({0xB0, static_cast<uint8_t>(row.cc), 100});
      int want;
      if (row.field < kNumBytes) {
        want = (510 * 100 + 127) / 254;
      } else {
        const int n = kSwitchPositions[row.field - kNumBytes];
        want = std::min(n - 1, 100 * n / 128);
      }
      INFO("CC" << row.cc << " panel " << panel);
      CHECK(field(r.patch(half), row.field) == want);
      CHECK(r.patch(other) == otherBefore);
      CHECK(r.core->model.half[half].edited);
      CHECK(!r.core->model.half[other].edited);
    }
  }
  Rig r(48000.0);
  r.midi({0xB0, 74, 64});
  CHECK(r.patch(kUpper).b[B_VCF_FREQ] == 129);
  r.midi({0xB0, 12, 100});
  CHECK(r.patch(kUpper).w[W_LFO_WAVE] == 3);
  const int c19[4] = {0, 32, 64, 127};
  for (int i = 0; i < 4; ++i) {
    r.midi({0xB0, 19, static_cast<uint8_t>(c19[i])});
    CHECK(r.patch(kUpper).w[W_VCO1_RANGE] == i);
  }
  r.midi({0xB0, 65, 127});
  CHECK(r.core->model.perf.portaMode == PORTA_ON);
  r.midi({0xB0, 65, 0});
  CHECK(r.core->model.perf.portaMode == PORTA_OFF);
  r.midi({0xB0, 5, 127});
  CHECK(r.core->model.perf.portaTime == 255);
  r.midi({0xB0, 7, 64});
  CHECK(r.core->model.perf.volume == 129);
  r.midi({0xB0, 8, 0});
  CHECK(r.core->model.perf.balance == 0);
  r.midi({0xB0, 1, 127});
  CHECK(r.eng->padHeld);
  r.midi({0xB0, 1, 0});
  CHECK(!r.eng->padHeld);
  r.midi({0xB0, 64, 127});
  CHECK(r.core->assigner.pedalDown());
  r.midi({0xB0, 64, 0});
  CHECK(!r.core->assigner.pedalDown());
  r.midi({0xE0, 0x7F, 0x7F});
  CHECK(r.eng->lever == 1.0);
  // An unlisted CC changes nothing.
  const Model before = r.core->model;
  r.midi({0xB0, 85, 99});
  CHECK(r.core->model.half[kUpper].patch == before.half[kUpper].patch);
  CHECK(r.core->model.half[kLower].patch == before.half[kLower].patch);
  CHECK(std::memcmp(&r.core->model.perf, &before.perf, sizeof(Perf)) == 0);
  // Program change: slot for the panel half; 64-71 presets; 72-127 ignored.
  r.core->model.bank.slots[9].patch.b[B_VCF_FREQ] = 12;
  r.midi({0xC0, 9});
  CHECK(r.core->model.half[kUpper].slot == 9);
  CHECK(r.patch(kUpper).b[B_VCF_FREQ] == 12);
  r.core->model.bank.presets[3] = Preset{KM_SPLIT, 5, 2};
  r.midi({0xC0, 67});
  CHECK(r.core->model.perf.keyMode == KM_SPLIT);
  CHECK(r.core->model.half[kLower].slot == 4);
  CHECK(r.core->model.half[kUpper].slot == 1);
  r.midi({0xC0, 100});
  CHECK(r.core->model.half[kUpper].slot == 1);
  CHECK(r.core->model.half[kLower].slot == 4);
}

TEST_CASE("AC-M3.1 control ids, keys and the factory map VSX-8 classic", "[midi][M3]") {
  // Saved in users' states and map files. Append only: never change, reorder or reuse a row.
  struct Id {
    int id;
    const char* key;
  };
  const Id ids[] = {
      {1, "lfo_rate"}, {2, "lfo_delay"}, {3, "vco_lfo"}, {4, "vco_env"}, {5, "pwm"}, {6, "xmod"}, {7, "vco2_range"},
      {8, "vco2_fine"}, {9, "mix"}, {10, "hpf"}, {11, "vcf_freq"}, {12, "vcf_res"}, {13, "vcf_env"}, {14, "vcf_lfo"},
      {15, "vcf_kf"}, {16, "vca_level"}, {17, "env1_a"}, {18, "env1_d"}, {19, "env1_s"}, {20, "env1_r"},
      {21, "env2_a"}, {22, "env2_d"}, {23, "env2_s"}, {24, "env2_r"}, {25, "lfo_wave"}, {26, "mod_dest"},
      {27, "pwm_mode"}, {28, "vco1_range"}, {29, "vco1_wave"}, {30, "sync"}, {31, "vco2_mode"}, {32, "vco2_wave"},
      {33, "vcf_slope"}, {34, "vcf_env_sel"}, {35, "vca_lfo"}, {36, "env1_kf"}, {37, "env1_pol"}, {38, "env2_kf"},
      {39, "volume"}, {40, "balance"}, {41, "arp_rate"}, {42, "arp_clock"}, {43, "tune"}, {44, "bend_vco1_sw"},
      {45, "bend_vco2_sw"}, {46, "bend_vcf_sw"}, {47, "mod_vco_sw"}, {48, "mod_vcf_sw"}, {49, "bend_vco"},
      {50, "bend_vcf"}, {51, "mod_vco"}, {52, "mod_vcf"}, {53, "mod_rise"}, {54, "pad"}, {55, "porta_time"},
      {56, "porta_mode"}, {57, "lever"}, {58, "btn_arp_range1"}, {59, "btn_arp_range2"}, {60, "btn_arp_range3"},
      {61, "btn_arp_range4"}, {62, "btn_arp_up"}, {63, "btn_arp_down"}, {64, "btn_arp_ud"}, {65, "btn_arp_random"},
      {66, "btn_assign_solo"}, {67, "btn_assign_unison"}, {68, "btn_assign_poly1"}, {69, "btn_assign_poly2"},
      {70, "btn_hold_lower"}, {71, "btn_hold_upper"}, {72, "btn_key_dual"}, {73, "btn_key_split"},
      {74, "btn_key_whole"}, {75, "btn_panel_lower"}, {76, "btn_panel_upper"}, {77, "btn_patch1"}, {78, "btn_patch2"},
      {79, "btn_patch3"}, {80, "btn_patch4"}, {81, "btn_patch5"}, {82, "btn_patch6"}, {83, "btn_patch7"},
      {84, "btn_patch8"}, {85, "btn_manual"}, {86, "btn_preset_a"}, {87, "btn_preset_b"}, {88, "btn_preset_c"},
      {89, "btn_preset_d"}, {90, "btn_preset_e"}, {91, "btn_preset_f"}, {92, "btn_preset_g"}, {93, "btn_preset_h"},
      {94, "btn_write"}, {95, "btn_tune"}};
  CHECK(sizeof ids / sizeof ids[0] == 95);
  CHECK(CTL_COUNT == 96);
  std::set<int> numbers;
  std::set<std::string> keys;
  for (const Id& i : ids) {
    CHECK(std::string(controlKey(i.id)) == i.key);
    numbers.insert(i.id);
    keys.insert(i.key);
  }
  CHECK(numbers.size() == 95);
  CHECK(keys.size() == 95);
  for (const Id& i : ids) CHECK(controlId(i.key) == i.id);
  CHECK(controlId("") == CTL_NONE);
  CHECK(controlId("bank") == CTL_NONE);
  CHECK(std::string(controlKey(0)).empty());
  CHECK(std::string(controlKey(96)).empty());
  for (int i = 0; i < kNumSwitches; ++i) CHECK(std::string(controlKey(CTL_FIELD1 + kNumBytes + i)) == kSwitchKeys[i]);
  // The button ids follow the order of the Button enum.
  const Id buttons[] = {{BTN_ARP_RANGE1, "btn_arp_range1"}, {BTN_ARP_RANGE2, "btn_arp_range2"},
                        {BTN_ARP_RANGE3, "btn_arp_range3"}, {BTN_ARP_RANGE4, "btn_arp_range4"},
                        {BTN_ARP_UP, "btn_arp_up"}, {BTN_ARP_DOWN, "btn_arp_down"}, {BTN_ARP_UD, "btn_arp_ud"},
                        {BTN_ARP_RANDOM, "btn_arp_random"}, {BTN_ASSIGN_SOLO, "btn_assign_solo"},
                        {BTN_ASSIGN_UNISON, "btn_assign_unison"}, {BTN_ASSIGN_POLY1, "btn_assign_poly1"},
                        {BTN_ASSIGN_POLY2, "btn_assign_poly2"}, {BTN_HOLD_LOWER, "btn_hold_lower"},
                        {BTN_HOLD_UPPER, "btn_hold_upper"}, {BTN_KEY_DUAL, "btn_key_dual"},
                        {BTN_KEY_SPLIT, "btn_key_split"}, {BTN_KEY_WHOLE, "btn_key_whole"},
                        {BTN_PANEL_LOWER, "btn_panel_lower"}, {BTN_PANEL_UPPER, "btn_panel_upper"},
                        {BTN_PATCH1, "btn_patch1"}, {BTN_PATCH2, "btn_patch2"}, {BTN_PATCH3, "btn_patch3"},
                        {BTN_PATCH4, "btn_patch4"}, {BTN_PATCH5, "btn_patch5"}, {BTN_PATCH6, "btn_patch6"},
                        {BTN_PATCH7, "btn_patch7"}, {BTN_PATCH8, "btn_patch8"}, {BTN_MANUAL, "btn_manual"},
                        {BTN_PRESET_A, "btn_preset_a"}, {BTN_PRESET_B, "btn_preset_b"}, {BTN_PRESET_C, "btn_preset_c"},
                        {BTN_PRESET_D, "btn_preset_d"}, {BTN_PRESET_E, "btn_preset_e"}, {BTN_PRESET_F, "btn_preset_f"},
                        {BTN_PRESET_G, "btn_preset_g"}, {BTN_PRESET_H, "btn_preset_h"}, {BTN_WRITE, "btn_write"},
                        {BTN_TUNE, "btn_tune"}};
  CHECK(sizeof buttons / sizeof buttons[0] == 38);
  for (const Id& b : buttons) CHECK(std::string(controlKey(CTL_BUTTON1 + b.id)) == b.key);

  // The factory map is R-M1's table: CC and control id, everything else unassigned.
  const int table[][2] = {{1, 54},  {3, 1},   {5, 55},  {7, 39},  {8, 40},  {9, 2},    {12, 25},  {13, 3},   {14, 4},
                          {15, 26}, {16, 5},  {17, 27}, {18, 6},  {19, 28}, {20, 29},  {21, 30},  {22, 31},  {23, 7},
                          {24, 8},  {25, 32}, {26, 9},  {27, 10}, {28, 33}, {29, 13},  {30, 34},  {31, 14},  {65, 56},
                          {70, 15}, {71, 12}, {72, 24}, {73, 21}, {74, 11}, {75, 22},  {76, 23},  {77, 38},  {78, 16},
                          {79, 35}, {102, 17}, {103, 18}, {104, 19}, {105, 20}, {106, 36}, {107, 37}};
  CHECK(sizeof table / sizeof table[0] == 43);
  int want[128] = {};
  for (const auto& row : table) want[row[0]] = row[1];
  const MidiMap map = classicMidiMap();
  CHECK(std::string(map.name) == "VSX-8 classic");
  for (int cc = 0; cc < 128; ++cc) {
    INFO("CC" << cc);
    CHECK(map.control[cc] == want[cc]);
    CHECK(map.mode[cc] == (cc == 65 ? MM_ONOFF : MM_VALUE));
    const bool reserved = cc == 0 || cc == 32 || cc == 64 || cc >= 120;
    CHECK(isReservedCc(cc) == reserved);
    if (reserved) CHECK(map.control[cc] == CTL_NONE);
  }
  MidiMap clean = map;
  sanitizeMidiMap(clean);
  CHECK(std::memcmp(&clean, &map, sizeof map) == 0);
  const Rig r(48000.0);
  CHECK(std::memcmp(&r.core->model.midiMap, &map, sizeof map) == 0);  // the first-run map
}

TEST_CASE("AC-M3.1 the modes a control has", "[midi][M3]") {
  // Step: the 14 switch fields, INT/EXT, the five bend and LFO-mod switches and PORTAMENTO MODE.
  const std::set<int> step = {25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 42, 44, 45, 46, 47, 48, 56};
  for (int c = 1; c < CTL_COUNT; ++c) {
    INFO("control " << c);
    CHECK(controlHasMode(c, MM_VALUE));
    CHECK(controlHasMode(c, MM_STEP) == (step.count(c) == 1));
    CHECK(controlHasMode(c, MM_ONOFF) == (c == 56));
    CHECK(!controlHasMode(c, 3));
  }
  const char* const modes[3] = {"value", "step", "onoff"};  // saved in map files: never change one
  for (int m = 0; m < 3; ++m) {
    CHECK(std::string(midiModeKey(m)) == modes[m]);
    CHECK(midiModeId(modes[m]) == m);
  }
  CHECK(midiModeId("") == -1);
  CHECK(!controlHasMode(CTL_NONE, MM_VALUE));
  CHECK(!controlHasMode(CTL_COUNT, MM_VALUE));
  // PORTAMENTO MODE in Value takes the three positions of its switch.
  Rig r(48000.0);
  r.core->model.midiMap.mode[65] = MM_VALUE;
  const int in[4] = {0, 43, 85, 127}, out[4] = {PORTA_UPPER_ONLY, PORTA_OFF, PORTA_OFF, PORTA_ON};
  for (int i = 0; i < 4; ++i) {
    r.midi({0xB0, 65, static_cast<uint8_t>(in[i])});
    CHECK(r.core->model.perf.portaMode == out[i]);
  }
}

namespace {
constexpr uint8_t kCc = 50;  // not in VSX-8 classic
// A map with one assignment.
void only(Rig& r, int control, int mode = MM_VALUE, int cc = kCc) {
  r.core->model.midiMap = MidiMap{};
  r.core->model.midiMap.control[cc] = static_cast<uint8_t>(control);
  r.core->model.midiMap.mode[cc] = static_cast<uint8_t>(mode);
}
void sendCc(Rig& r, int cc, int v) { r.midi({0xB0, static_cast<uint8_t>(cc), static_cast<uint8_t>(v)}); }
int hostEvents(Rig& r) {
  int n = 0;
  Event e;
  while (r.inst->pollEvent(e)) n += e.type == EvType::HostParam;
  return n;
}
struct PerfRow {
  int control;
  uint8_t Perf::*field;
  int positions;  // 0: a slider or knob
};
const PerfRow kPerfRows[] = {{CTL_VOLUME, &Perf::volume, 0},         {CTL_BALANCE, &Perf::balance, 0},
                             {CTL_ARP_RATE, &Perf::arpRate, 0},      {CTL_ARP_CLOCK, &Perf::arpClock, 2},
                             {CTL_TUNE, &Perf::tune, 0},             {CTL_BEND_VCO1_SW, &Perf::bendVco1Sw, 2},
                             {CTL_BEND_VCO2_SW, &Perf::bendVco2Sw, 2}, {CTL_BEND_VCF_SW, &Perf::bendVcfSw, 2},
                             {CTL_MOD_VCO_SW, &Perf::modVcoSw, 2},   {CTL_MOD_VCF_SW, &Perf::modVcfSw, 2},
                             {CTL_BEND_VCO, &Perf::bendVco, 0},      {CTL_BEND_VCF, &Perf::bendVcf, 0},
                             {CTL_MOD_VCO, &Perf::modVco, 0},        {CTL_MOD_VCF, &Perf::modVcf, 0},
                             {CTL_MOD_RISE, &Perf::modRise, 0},      {CTL_PORTA_TIME, &Perf::portaTime, 0},
                             {CTL_PORTA_MODE, &Perf::portaMode, 3}};
bool samePanel(const Rig& a, const Rig& b) {
  const Model &x = a.core->model, &y = b.core->model;
  const PanelState &p = a.core->panel, &q = b.core->panel;
  for (int h = 0; h < 2; ++h)
    if (x.half[h].patch != y.half[h].patch || x.half[h].name != y.half[h].name || x.half[h].slot != y.half[h].slot ||
        x.half[h].edited != y.half[h].edited || x.half[h].manual != y.half[h].manual)
      return false;
  return std::memcmp(&x.perf, &y.perf, sizeof(Perf)) == 0 && x.lastPreset == y.lastPreset && p.msg == q.msg &&
         p.writeArmed == q.writeArmed && p.splitLearn == q.splitLearn && p.pendingDigit == q.pendingDigit &&
         p.tuneLed == q.tuneLed && a.eng->computunePasses() == b.eng->computunePasses();
}
}  // namespace

TEST_CASE("AC-M3.2 every slider, knob, switch and rotary reacts to its CC", "[midi][M3]") {
  std::set<int> seen;
  for (int pm : {PM_UPPER, PM_LOWER}) {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    r.cmdPerf(PerfId::PanelMode, pm);
    r.render(64);
    r.core->panel.writeArmed = true;
    r.core->panel.splitLearn = true;
    r.core->panel.pendingDigit = 3;
    const int half = pm == PM_UPPER ? kUpper : kLower, other = pm == PM_UPPER ? kLower : kUpper;
    // `get` reads the control, `set` puts it at a start value; n positions, 0 for a slider or knob.
    auto check = [&](int control, int n, auto get, auto set) {
      INFO("control " << controlKey(control) << " panel mode " << pm);
      seen.insert(control);
      only(r, control);
      const Patch otherBefore = r.patch(other);
      if (n == 0) {
        const int in[4] = {0, 64, 100, 127}, out[4] = {0, 129, 201, 255};  // round(v x 255/127)
        set(7);
        r.render(64);
        hostEvents(r);
        for (int i = 0; i < 4; ++i) {
          sendCc(r, kCc, in[i]);
          CHECK(get() == out[i]);
          CHECK(hostEvents(r) == (control == CTL_VOLUME ? 0 : 1));  // R-S3; volume is no host parameter
          sendCc(r, kCc, in[i]);
          CHECK(hostEvents(r) == 0);
        }
      } else {
        set(0);
        r.render(64);
        hostEvents(r);
        for (int v = 0; v < 128; ++v) {  // Value: n equal zones of 128/n
          const int before = get();
          sendCc(r, kCc, v);
          if (hostEvents(r) != (get() == before ? 0 : 1)) FAIL_CHECK("value " << v << " is not reported once");
          if (get() != static_cast<int>(std::floor(v * n / 128.0))) FAIL_CHECK("value " << v << " gives " << get());
        }
        r.core->model.midiMap.mode[kCc] = MM_STEP;
        sendCc(r, kCc, 0);
        set(0);
        r.render(64);
        hostEvents(r);
        for (int i = 1; i <= n + 1; ++i) {  // once around and one further
          sendCc(r, kCc, i % 2 ? 64 : 127);
          CHECK(get() == i % n);
          CHECK(hostEvents(r) == 1);
          sendCc(r, kCc, 100);  // still pressed
          CHECK(get() == i % n);
          sendCc(r, kCc, 63);
          sendCc(r, kCc, 0);
          CHECK(get() == i % n);
          CHECK(hostEvents(r) == 0);
        }
      }
      CHECK(r.patch(other) == otherBefore);
      // an external change (R-S2): not panel input
      CHECK(r.core->panel.writeArmed);
      CHECK(r.core->panel.splitLearn);
      CHECK(r.core->panel.pendingDigit == 3);
      r.core->panel.writeStart = r.core->panel.splitStart = r.core->panel.pendingStart = r.eng->sampleCounter();
    };
    for (int f = 0; f < kNumFields; ++f) {
      Patch& p = r.patch(half);
      uint8_t& x = f < kNumBytes ? p.b[f] : p.w[f - kNumBytes];
      r.core->model.half[half].edited = false;
      check(CTL_FIELD1 + f, f < kNumBytes ? 0 : kSwitchPositions[f - kNumBytes], [&] { return static_cast<int>(x); },
            [&](int v) { x = static_cast<uint8_t>(v); });
      CHECK(r.core->model.half[half].edited);
    }
    r.core->model.half[half].edited = false;
    for (const PerfRow& row : kPerfRows) {
      uint8_t& x = r.core->model.perf.*row.field;
      check(row.control, row.positions, [&] { return static_cast<int>(x); },
            [&](int v) { x = static_cast<uint8_t>(v); });
    }
    CHECK(!r.core->model.half[kUpper].edited);
    CHECK(!r.core->model.half[kLower].edited);
    CHECK(r.core->model.perf.panelMode == pm);

    // A stored value out of range reads as position 0 (§4.1) and steps to 1.
    only(r, CTL_FIELD1 + kNumBytes + W_LFO_WAVE, MM_STEP);
    r.patch(half).w[W_LFO_WAVE] = 9;
    sendCc(r, kCc, 0);
    sendCc(r, kCc, 127);
    CHECK(r.patch(half).w[W_LFO_WAVE] == 1);

    // Pad: held at 64 and above.
    only(r, CTL_PAD);
    seen.insert(CTL_PAD);
    for (int v : {63, 64, 127, 0}) {
      sendCc(r, kCc, v);
      CHECK(r.eng->padHeld == (v >= 64));
    }
    // Bender: -1..+1 around 64; ignored while the mouse drags it.
    only(r, CTL_LEVER);
    seen.insert(CTL_LEVER);
    const int in[5] = {0, 1, 64, 127, 85};
    const double out[5] = {-1.0, -1.0, 0.0, 1.0, 21.0 / 63.0};
    for (int i = 0; i < 5; ++i) {
      sendCc(r, kCc, in[i]);
      CHECK(r.eng->lever == Catch::Approx(out[i]).margin(1e-12));
    }
    Command drag;
    drag.type = CmdType::Lever;
    drag.c = 500000;
    drag.flags = 1;
    r.cmd(drag);
    sendCc(r, kCc, 127);
    CHECK(r.eng->lever == 0.5);
    drag.c = 0;
    drag.flags = 0;
    r.cmd(drag);
    sendCc(r, kCc, 127);
    CHECK(r.eng->lever == 1.0);
  }
  CHECK(seen.size() == 95 - 38);  // the buttons follow
}

TEST_CASE("AC-M3.2 every button fires like a click, once per rising edge", "[midi][M3]") {
  for (int pm : {PM_UPPER, PM_LOWER}) {
    for (int b = BTN_ARP_RANGE1; b <= BTN_TUNE; ++b) {
      Rig cc(48000.0), click(48000.0);
      for (Rig* r : {&cc, &click}) {
        r->core->model.perf.keyMode = KM_SPLIT;
        r->core->model.perf.panelMode = static_cast<uint8_t>(pm);
        r->core->model.perf.assign = b == BTN_ASSIGN_SOLO ? AM_POLY2 : AM_SOLO;
        r->core->model.perf.arpRange = b == BTN_ARP_RANGE1 ? 2 : 1;
        only(*r, CTL_BUTTON1 + b);
        r->render(64);
        r->core->panel.msg = Msg::Er;  // any panel input dismisses it (§5.4)
        r->core->panel.splitLearn = true;
      }
      INFO(controlKey(CTL_BUTTON1 + b) << " panel mode " << pm);
      for (int press = 0; press < 3; ++press) {
        sendCc(cc, kCc, 63);  // no edge
        click.midi({0xB0, 51, 0});
        REQUIRE(samePanel(cc, click));
        CHECK(cc.core->panel.msg == Msg::Er);
        sendCc(cc, kCc, 64);
        click.btn(b);
        click.render(1);
        CHECK(samePanel(cc, click));
        CHECK(hostEvents(cc) == hostEvents(click));
        CHECK(cc.core->panel.msg == Msg::None);
        CHECK(!cc.core->panel.splitLearn);
        cc.core->panel.msg = click.core->panel.msg = Msg::Er;
        for (int v : {127, 64, 63, 0}) {  // held, then released
          sendCc(cc, kCc, v);
          click.midi({0xB0, 51, static_cast<uint8_t>(v)});
        }
        CHECK(samePanel(cc, click));
        CHECK(cc.core->panel.msg == Msg::Er);
      }
    }
  }
}

TEST_CASE("AC-M3.2 WRITE and PANEL MODE through CCs", "[midi][M3]") {
  Rig r(48000.0);
  MidiMap& m = r.core->model.midiMap;
  m = MidiMap{};
  const int assigned[][2] = {{40, CTL_BUTTON1 + BTN_WRITE},       {41, CTL_BUTTON1 + BTN_PATCH4},
                             {42, CTL_BUTTON1 + BTN_PATCH5},      {43, CTL_BUTTON1 + BTN_TUNE},
                             {44, CTL_BUTTON1 + BTN_PANEL_LOWER}, {45, CTL_FIELD1 + B_VCF_FREQ},
                             {46, CTL_BUTTON1 + BTN_PRESET_B}};
  for (const auto& a : assigned) m.control[a[0]] = static_cast<uint8_t>(a[1]);
  auto press = [&](int cc) {
    sendCc(r, cc, 127);
    sendCc(r, cc, 0);
  };
  r.core->model.perf.memProtect = 0;
  press(40);
  CHECK(r.core->panel.writeArmed);
  press(40);  // WRITE again cancels
  CHECK(!r.core->panel.writeArmed);
  press(40);
  press(45);  // a slider's CC is no panel input
  CHECK(r.core->panel.writeArmed);
  REQUIRE(r.core->model.perf.keyMode == KM_WHOLE);
  press(44);  // disabled in WHOLE: no effect, no panel input
  CHECK(r.core->panel.writeArmed);
  CHECK(r.core->model.perf.panelMode == PM_UPPER);
  press(43);  // another button cancels
  CHECK(!r.core->panel.writeArmed);
  sendCc(r, 45, 64);
  press(40);
  press(41);
  CHECK(r.core->panel.pendingDigit == 4);
  press(42);
  CHECK(!r.core->panel.writeArmed);
  CHECK(r.core->model.bank.slots[28].patch.b[B_VCF_FREQ] == 129);
  CHECK(r.core->model.half[kUpper].slot == 28);
  CHECK(r.display() == "__ok");
  press(40);
  press(46);
  CHECK(r.core->model.lastPreset == 1);
  CHECK(r.core->model.bank.presets[1].keyMode == KM_WHOLE);
  CHECK(r.core->model.bank.presets[1].upper == 29);
}

TEST_CASE("AC-M4.1 learn assigns, moves and clears", "[midi][M4]") {
  auto arm = [](Rig& r, int control) {
    Command c;
    c.type = CmdType::LearnCc;
    c.a = control;
    r.cmd(c);
  };
  auto clear = [](Rig& r, int control) {
    Command c;
    c.type = CmdType::ClearCc;
    c.a = control;
    r.cmd(c);
  };
  auto setMode = [](Rig& r, int control, int mode) {
    Command c;
    c.type = CmdType::CcMode;
    c.a = control;
    c.b = mode;
    r.cmd(c);
  };
  auto valid = [](const Rig& r) {
    MidiMap m = r.core->model.midiMap;
    sanitizeMidiMap(m);
    return std::memcmp(&m, &r.core->model.midiMap, sizeof m) == 0;
  };
  const int cutoff = CTL_FIELD1 + B_VCF_FREQ, wave = CTL_FIELD1 + kNumBytes + W_LFO_WAVE;

  SECTION("every control learns a free CC") {
    Rig r(48000.0);
    r.core->model.midiMap = MidiMap{};
    std::vector<uint8_t> free;
    for (int cc = 0; cc < 128; ++cc)
      if (!isReservedCc(cc)) free.push_back(static_cast<uint8_t>(cc));
    REQUIRE(free.size() >= 95);
    for (int c = 1; c < CTL_COUNT; ++c) {
      INFO(controlKey(c));
      arm(r, c);
      CHECK(r.core->learn.armed == c);
      sendCc(r, free[static_cast<size_t>(c)], 127);
      CHECK(r.core->learn.armed == CTL_NONE);
      CHECK(ccOfControl(r.core->model.midiMap, c) == free[static_cast<size_t>(c)]);
      CHECK(r.core->model.midiMap.mode[free[static_cast<size_t>(c)]] == (controlPositions(c) ? MM_STEP : MM_VALUE));
      CHECK(r.core->learn.count == static_cast<uint32_t>(c));
    }
    CHECK(valid(r));
  }

  SECTION("the learned message has no other effect; its release does nothing; the next press fires") {
    Rig r(48000.0);
    r.render(64);
    hostEvents(r);
    const Model before = r.core->model;
    const uint32_t passes = r.eng->computunePasses();
    for (int control : {CTL_BUTTON1 + BTN_TUNE, wave}) {
      const int cc = control == wave ? 51 : 50;
      arm(r, control);
      sendCc(r, cc, 127);
      sendCc(r, cc, 0);
      CHECK(r.core->learn.armed == CTL_NONE);
    }
    // a CC in use: its control does not move either
    arm(r, cutoff + 1);
    sendCc(r, 74, 10);
    CHECK(r.core->model.midiMap.control[74] == cutoff + 1);
    CHECK(r.core->learn.lost == cutoff);
    CHECK(r.eng->computunePasses() == passes);
    for (int h = 0; h < 2; ++h) {
      CHECK(r.core->model.half[h].patch == before.half[h].patch);
      CHECK(!r.core->model.half[h].edited);
    }
    CHECK(std::memcmp(&r.core->model.perf, &before.perf, sizeof(Perf)) == 0);
    CHECK(hostEvents(r) == 0);
    sendCc(r, 50, 127);
    CHECK(r.eng->computunePasses() == passes + 1);
    sendCc(r, 51, 127);
    CHECK(r.patch(kUpper).w[W_LFO_WAVE] == (before.half[kUpper].patch.w[W_LFO_WAVE] + 1) % 4);
  }

  SECTION("a press learned and still held does not fire again") {
    Rig r(48000.0);
    const uint32_t passes = r.eng->computunePasses();
    arm(r, CTL_BUTTON1 + BTN_TUNE);
    sendCc(r, 50, 127);
    sendCc(r, 50, 100);
    CHECK(r.eng->computunePasses() == passes);
  }

  SECTION("moving: the old CC is freed, the other control loses its CC and is reported") {
    Rig r(48000.0);
    const MidiMap classic = classicMidiMap();
    arm(r, cutoff);
    sendCc(r, 26, 5);  // SOURCE MIX's CC
    MidiMap want = classic;
    want.control[74] = CTL_NONE;
    want.control[26] = static_cast<uint8_t>(cutoff);
    CHECK(std::memcmp(&r.core->model.midiMap, &want, sizeof want) == 0);
    const MidiLearn& l = r.core->learn;
    CHECK((l.control == cutoff && l.cc == 26 && l.mode == MM_VALUE && l.lost == CTL_FIELD1 + B_MIX && l.count == 1));
    // the same again: nothing lost, but a new result
    arm(r, cutoff);
    sendCc(r, 26, 5);
    CHECK((l.control == cutoff && l.cc == 26 && l.lost == CTL_NONE && l.count == 2));
    const Patch p = r.patch(kUpper);
    sendCc(r, 74, 100);  // freed
    CHECK(r.patch(kUpper) == p);
    sendCc(r, 26, 100);
    CHECK(r.patch(kUpper).b[B_VCF_FREQ] == 201);
    CHECK(r.patch(kUpper).b[B_MIX] == p.b[B_MIX]);
  }

  SECTION("a switch takes Step from 127, Value from any other value; the mode can be changed") {
    Rig r(48000.0);
    for (int control : {wave, static_cast<int>(CTL_PORTA_MODE)})
      for (int v : {0, 64, 126, 127}) {
        arm(r, control);
        sendCc(r, 50, v);
        CHECK(r.core->learn.mode == (v == 127 ? MM_STEP : MM_VALUE));
        CHECK(r.core->model.midiMap.mode[50] == r.core->learn.mode);
      }
    setMode(r, CTL_PORTA_MODE, MM_ONOFF);
    CHECK(r.core->model.midiMap.mode[50] == MM_ONOFF);
    setMode(r, CTL_PORTA_MODE, 3);  // no such mode
    CHECK(r.core->model.midiMap.mode[50] == MM_ONOFF);
    setMode(r, cutoff, MM_STEP);  // a slider has no Step
    CHECK(r.core->model.midiMap.mode[74] == MM_VALUE);
    setMode(r, wave, MM_STEP);  // lost its CC above
    CHECK(valid(r));
  }

  SECTION("clear") {
    Rig r(48000.0);
    clear(r, CTL_PORTA_MODE);
    MidiMap want = classicMidiMap();
    want.control[65] = CTL_NONE;
    want.mode[65] = MM_VALUE;
    CHECK(std::memcmp(&r.core->model.midiMap, &want, sizeof want) == 0);
    clear(r, CTL_PORTA_MODE);  // nothing assigned
    clear(r, CTL_NONE);
    clear(r, 200);
    CHECK(std::memcmp(&r.core->model.midiMap, &want, sizeof want) == 0);
  }

  SECTION("what does not end a learn: reserved CCs, a wrong channel, notes and other messages") {
    Rig r(48000.0);
    r.cmdPerf(PerfId::Omni, 0);
    r.cmdPerf(PerfId::MidiChannel, 3);
    arm(r, cutoff + 1);
    r.midi({0xB0, 50, 127});  // channel 1
    for (int cc : {0, 32, 64, 120, 121, 122, 123, 124, 125, 126, 127}) {
      r.midi({0xB2, static_cast<uint8_t>(cc), 127});
      CHECK(r.core->assigner.pedalDown() == (cc == 64));  // CC64 and CC120 act as usual
    }
    r.midi({0x92, 60, 100});
    CHECK(r.gated().size() == 1);
    r.midi({0xE2, 0x7F, 0x7F});
    CHECK(r.eng->lever == 1.0);
    r.midi({0xC2, 9});
    CHECK(r.core->model.half[kUpper].slot == 9);
    r.btn(BTN_MANUAL);
    CHECK(r.core->learn.armed == cutoff + 1);
    const MidiMap classic = classicMidiMap();
    CHECK(std::memcmp(&r.core->model.midiMap, &classic, sizeof classic) == 0);
    r.midi({0xB2, 50, 1});
    CHECK(r.core->learn.armed == CTL_NONE);
    CHECK(r.core->model.midiMap.control[50] == cutoff + 1);
  }

  SECTION("what ends a learn without an assignment") {
    for (int how = 0; how < 4; ++how) {
      INFO("case " << how);
      Rig r(48000.0);
      arm(r, wave);
      sendCc(r, 50, 1);
      arm(r, cutoff);
      if (how == 0) arm(r, CTL_NONE);
      if (how == 1) arm(r, CTL_TUNE);  // another control takes over
      if (how == 2) {
        Command c;
        c.type = CmdType::ReleaseUi;
        r.cmd(c);
      }
      if (how == 3) {
        auto b = std::make_unique<StateBlob>();
        r.inst->saveState(*b);
        CHECK(r.inst->loadState(*b));
        r.render(64);
      }
      CHECK(r.core->learn.armed == (how == 1 ? CTL_TUNE : CTL_NONE));
      CHECK(r.core->learn.control == (how < 2 ? wave : CTL_NONE));  // the last result goes with 2 and 3
      CHECK(r.core->learn.count == 1);
      sendCc(r, 51, 1);
      CHECK(r.core->model.midiMap.control[51] == (how == 1 ? CTL_TUNE : CTL_NONE));
      CHECK(r.core->model.midiMap.control[74] == cutoff);
    }
  }

  SECTION("a pad or bender that loses its CC, or learns one, is released") {
    for (int control : {static_cast<int>(CTL_PAD), static_cast<int>(CTL_LEVER)})
      for (int how = 0; how < 5; ++how) {
        INFO(controlKey(control) << " case " << how);
        Rig r(48000.0);
        only(r, control);
        sendCc(r, kCc, 127);
        CHECK(r.eng->padHeld == (control == CTL_PAD));
        CHECK(r.eng->lever == (control == CTL_LEVER ? 1.0 : 0.0));
        if (how == 0) clear(r, control);
        if (how == 1) {  // moved to another CC
          arm(r, control);
          sendCc(r, 51, 127);
        }
        if (how == 2) {  // the CC goes to another control
          arm(r, cutoff);
          sendCc(r, kCc, 100);
        }
        if (how == 3) {  // the release itself is learned
          arm(r, control);
          sendCc(r, kCc, 0);
        }
        if (how == 4) {  // a state without the assignment
          StateBlob empty;
          empty.size = 0;
          r.inst->loadState(empty);
        }
        r.render(64);
        CHECK(!r.eng->padHeld);
        CHECK(r.eng->lever == 0.0);
      }
    // Another source keeps its hold: the mouse on the pad, pitch bend on the bender.
    Rig r(48000.0);
    Command c;
    c.type = CmdType::PadSource;
    c.c = 1;
    r.cmd(c);
    sendCc(r, 1, 127);
    clear(r, CTL_PAD);
    CHECK(r.eng->padHeld);
    only(r, CTL_LEVER);
    sendCc(r, kCc, 0);
    r.midi({0xE0, 0x7F, 0x7F});
    clear(r, CTL_LEVER);
    r.render(64);
    CHECK(r.eng->lever == 1.0);
  }

  SECTION("a learned map is saved and marks no patch EDITED; the pending learn is not saved") {
    Rig r(48000.0);
    r.render(256);
    auto s = std::make_unique<Snapshot>();
    r.inst->snapshot(*s);
    uint32_t gen = s->modelGen;
    auto changed = [&] {  // the standalone and the web page save when modelGen changes
      r.render(256);
      r.inst->snapshot(*s);
      const bool c = s->modelGen != gen;
      gen = s->modelGen;
      return c;
    };
    CHECK(!changed());
    arm(r, wave);
    changed();
    sendCc(r, 50, 127);
    CHECK(changed());
    clear(r, CTL_PAD);
    CHECK(changed());
    setMode(r, CTL_PORTA_MODE, MM_STEP);
    CHECK(changed());
    CHECK(!s->model.half[kUpper].edited);
    CHECK(!s->model.half[kLower].edited);
    arm(r, cutoff);
    r.render(256);
    auto b = std::make_unique<StateBlob>();
    r.inst->saveState(*b);
    Rig other(48000.0);
    CHECK(other.inst->loadState(*b));
    other.render(64);
    CHECK(std::memcmp(&other.core->model.midiMap, &r.core->model.midiMap, sizeof(MidiMap)) == 0);
    CHECK(other.core->model.midiMap.control[50] == wave);
    CHECK(other.core->learn.armed == CTL_NONE);
  }
}

TEST_CASE("AC-M1.3 all sound off, all notes off, channel change", "[midi][M1]") {
  for (int which = 0; which < 3; ++which) {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    r.cmdPerf(PerfId::Assign, AM_POLY2);
    r.cmdPerf(PerfId::ArpRate, 255);
    r.cmdPerf(PerfId::ArpMode, ARP_UP);
    r.cmdPerf(PerfId::HoldLower, 1);
    r.midi({0xB0, 64, 127});  // pedal down
    r.midi({0x90, 48, 100});  // Lower: into the note list
    r.midi({0x90, 52, 100});
    r.midi({0x80, 48, 0});    // sustained in the list by Hold
    r.midi({0x90, 72, 100});  // Upper: a held key
    r.seconds(0.2);
    REQUIRE(r.core->assigner.arpListLength() == 2);
    REQUIRE(r.eng->voices[3].gate);  // POLY 2: the Upper pool's highest voice
    if (which == 0) r.midi({0xB0, 120, 0});
    else if (which == 1) r.midi({0xB0, 123, 0});
    else r.cmdPerf(PerfId::MidiChannel, 5);
    r.render(1);
    INFO("case " << which);
    CHECK(r.gated().empty());
    if (which == 0) {
      for (const Voice& v : r.eng->voices) CHECK(std::fabs(v.env[1].e) < 1e-15);  // silence at once
    } else {
      CHECK(r.eng->voices[3].env[1].stage == Env::Release);
    }
    CHECK(r.core->assigner.arpListLength() == 0);
    CHECK(!r.core->assigner.pedalDown());
    CHECK(r.core->assigner.isStale(KeyRef{midiSource(16, 0), 72}));
    CHECK(r.core->assigner.isStale(KeyRef{midiSource(16, 0), 52}));
    CHECK(r.core->model.perf.holdLower == 1);
    CHECK(r.core->model.perf.arpMode == ARP_UP);
    r.seconds(0.3);
    CHECK(r.gated().empty());  // the stale keys never re-sound
  }
}

TEST_CASE("AC-M2.1 running status and system exclusive", "[midi][M2]") {
  Rig r(48000.0);
  r.midi({0x90, 60, 100, 64, 100, 67, 100});  // running status
  r.render(64);
  CHECK(r.gated().size() == 3);
  // A 5000-byte system-exclusive message in 1-byte chunks with an interleaved F8.
  Rig s(48000.0);
  s.core->model.settings.extClockDiv = 6;
  s.cmdPerf(PerfId::Assign, AM_POLY2);
  s.cmdPerf(PerfId::ArpClock, 1);
  s.cmdPerf(PerfId::ArpMode, ARP_UP);
  s.key(60);
  s.render(64);
  REQUIRE(s.core->assigner.arpStepsPlayed() == 0);
  s.toBoundary();
  const uint8_t f0 = 0xF0, f7 = 0xF7, f8 = 0xF8;
  s.inst->midi(&f0, 1, 0);
  for (int i = 0; i < 5000; ++i) {
    const uint8_t b = static_cast<uint8_t>((i * 37) % 128);
    if (i == 2500) s.inst->midi(&f8, 1, 0);
    s.inst->midi(&b, 1, 0);
  }
  s.inst->midi(&f7, 1, 0);
  s.render(64);
  CHECK(s.core->assigner.arpStepsPlayed() == 1);  // the F8 was acted on
  CHECK(s.core->assigner.arpListLength() == 1);   // nothing in the message became a note
  CHECK(s.gated().size() == 1);
  // after the message, notes parse normally
  s.midi({0x90, 72, 100});
  s.render(64);
  CHECK(s.core->assigner.arpListLength() == 2);
}
