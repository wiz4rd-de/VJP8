// R-M1 MIDI receive, R-M2 stream robustness, R-M3 the controller map.
#include <catch_amalgamated.hpp>

#include <cmath>
#include <cstring>
#include <set>
#include <string>

#include "files/files.h"
#include "panel/controls.h"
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
