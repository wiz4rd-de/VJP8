// R-M1 MIDI receive, R-M2 stream robustness.
#include <catch_amalgamated.hpp>

#include <cmath>
#include <cstring>

#include "support/rig.h"

using namespace vjp8;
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
