// Panel flows (F-2 .. F-14), EDITED (R-P2), display messages, the default bank.
#include <catch_amalgamated.hpp>

#include <cmath>
#include <cstring>

#include "files/files.h"
#include "support/dsp.h"
#include "support/rig.h"

using namespace vjp8;
using namespace tst;

namespace {
// A rig in the first-run state (default bank, both halves on slot 1), not the test patch.
struct Fresh : Rig {
  Fresh() : Rig(48000.0) {
    core->model = core->firstRun();
    core->updateInputs();
    reprepare();
  }
};
void hostField(Rig& r, int half, int field, int value) {
  Command c;
  c.type = CmdType::PatchField;
  c.source = Source::Host;
  c.a = half;
  c.b = field;
  c.c = value;
  r.cmd(c);
}
void selectSlot(Rig& r, int slot) {  // through two PATCH NUMBER presses
  r.btn(BTN_PATCH1 + slot / 8);
  r.btn(BTN_PATCH1 + slot % 8);
}
void after(Rig& r, double sec) { r.seconds(sec); }
}  // namespace

TEST_CASE("AC-P2.1 EDITED", "[panel][P2]") {
  Fresh r;
  r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
  auto& up = r.core->model.half[kUpper];
  auto& lo = r.core->model.half[kLower];
  // An unchanged-value host write first: still CLEAN.
  hostField(r, kUpper, B_VCF_FREQ, up.patch.b[B_VCF_FREQ]);
  CHECK(!up.edited);
  // Each source sets EDITED for that half only.
  hostField(r, kUpper, B_VCF_FREQ, 17);
  CHECK(up.edited);
  CHECK(!lo.edited);
  r.btn(BTN_MANUAL);
  CHECK(!up.edited);
  r.midi({0xB0, 74, 3});
  CHECK(up.edited);
  CHECK(!lo.edited);
  r.btn(BTN_MANUAL);
  r.panelField(B_VCF_RES, 99);
  CHECK(up.edited);
  CHECK(!lo.edited);
  r.btn(BTN_MANUAL);  // MANUAL clears it
  CHECK(!up.edited);
  // A performance control does not set it.
  Command c;
  c.type = CmdType::Perf;
  c.source = Source::Panel;
  c.a = static_cast<int>(PerfId::PortaTime);
  c.c = 77;
  r.cmd(c);
  r.btn(BTN_HOLD_UPPER);
  CHECK(!up.edited);
  CHECK(!lo.edited);
}

TEST_CASE("AC-P3.2 display messages and panel input", "[panel][P3]") {
  Fresh r;
  r.cmdPerf(PerfId::MemProtect, 1);
  r.btn(BTN_WRITE);
  r.btn(BTN_PRESET_B);  // protected: Pr
  CHECK(r.display() == "__Pr");
  after(r, 1.0);
  CHECK(r.display() == "__Pr");  // hovering sends nothing: the message stays
  // A second message replaces it and restarts 2 s.
  r.cmd([] {
    Command c;
    c.type = CmdType::FileError;
    return c;
  }());
  CHECK(r.display() == "__Er");
  after(r, 1.5);
  CHECK(r.display() == "__Er");
  after(r, 0.6);
  CHECK(r.display() == "__11");
  // A panel input dismisses the message, then acts.
  r.cmd([] {
    Command c;
    c.type = CmdType::FileError;
    return c;
  }());
  CHECK(r.display() == "__Er");
  r.panelField(B_VCF_FREQ, 12);
  CHECK(r.display() == "__1.1.");
  CHECK(r.core->model.half[kUpper].patch.b[B_VCF_FREQ] == 12);
}

TEST_CASE("AC-P6.1 INIT patch in an empty slot", "[panel][P6]") {
  const Slot& s = defaultBank().slots[20];
  const Patch init = initPatch();
  CHECK(s.patch == init);
  CHECK(std::string(s.name.c) == "INIT");
  const uint8_t bytes[24] = {128, 0, 0, 0, 0, 0, 85, 128, 0, 0, 255, 0, 0, 0, 0, 255, 0, 0, 255, 0, 0, 0, 255, 0};
  const uint8_t sw[14] = {0, 1, 1, 1, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0};
  CHECK(std::memcmp(s.patch.b, bytes, 24) == 0);
  CHECK(std::memcmp(s.patch.w, sw, 14) == 0);
}

TEST_CASE("AC-F3.1 MANUAL", "[panel][F3]") {
  Fresh r;
  selectSlot(r, 2);
  r.panelField(B_VCF_FREQ, 33);
  const Patch before = r.core->model.half[kUpper].patch;
  r.btn(BTN_MANUAL);
  CHECK(r.display() == "__--");
  CHECK(!r.core->model.half[kUpper].edited);
  CHECK(r.core->model.half[kUpper].slot == 2);
  CHECK(r.core->model.half[kUpper].patch == before);
  CHECK(r.led(LED_MANUAL));
}

TEST_CASE("AC-F4.1 two-digit slot selection", "[panel][F4]") {
  Fresh r;
  selectSlot(r, 2);
  r.panelField(B_VCF_FREQ, 33);
  r.btn(BTN_PATCH2);
  CHECK(r.display() == "__2.-.");  // EDITED points stay lit (§5.3)
  CHECK(r.led(LED_PATCH2));
  r.btn(BTN_PATCH7);
  CHECK(r.core->model.half[kUpper].slot == 14);  // slot 15
  CHECK(std::string(r.core->model.half[kUpper].name.c) == std::string(defaultBank().slots[14].name.c));
  CHECK(!r.core->model.half[kUpper].edited);
  CHECK(r.display() == "__27");
  CHECK(!r.led(LED_PATCH2));
  // 2, then 6 s: the digit is dropped.
  r.btn(BTN_PATCH2);
  after(r, 6.0);
  CHECK(r.display() == "__27");
  CHECK(!r.led(LED_PATCH2));
  // 2, then a slider: the digit is dropped and the slider applies.
  r.btn(BTN_PATCH2);
  r.panelField(B_VCF_FREQ, 44);
  CHECK(r.display() == "__2.7.");
  CHECK(r.core->model.half[kUpper].patch.b[B_VCF_FREQ] == 44);
  r.btn(BTN_PATCH3);  // a new first digit, not a second
  CHECK(r.display() == "__3.-.");
}

TEST_CASE("AC-F4.2 a sounding voice takes the new patch", "[panel][F4]") {
  Fresh r;
  selectSlot(r, 2);  // STRINGS: cutoff 150
  r.key(60);
  r.seconds(1.0);
  const auto stageBefore = r.eng->voices[0].env[1].stage;
  selectSlot(r, 14);  // INIT: cutoff 255
  // the smoothed cutoff byte follows a one-pole step with tau 10 ms
  const double from = 150.0, to = 255.0, dt = k::kControlStep / r.fs;
  double worst = 0.0;
  for (int step = 0; step < 100; ++step) {
    r.render(k::kControlStep);
    const double ideal = to + (from - to) * std::exp(-(step + 1) * dt / 0.010);
    worst = std::max(worst, std::fabs(r.eng->halves[kUpper].smooth[B_VCF_FREQ] - ideal));
  }
  CHECK(worst < 0.01);
  CHECK(r.eng->voices[0].gate);
  CHECK(r.eng->voices[0].env[1].stage == stageBefore);  // no retrigger
}

TEST_CASE("AC-F5.1 recalling a patch preset", "[panel][F5]") {
  Fresh r;
  REQUIRE(r.core->model.bank.presets[3].keyMode == KM_SPLIT);
  r.btn(BTN_PRESET_D);
  CHECK(r.core->model.perf.keyMode == KM_SPLIT);
  CHECK(r.core->model.half[kLower].slot == 4);
  CHECK(r.core->model.half[kUpper].slot == 1);
  CHECK(!r.core->model.half[kLower].edited);
  CHECK(!r.core->model.half[kUpper].edited);
  CHECK(r.core->model.perf.panelMode == PM_UPPER);
  CHECK(r.led(LED_PRESET_D));
  CHECK(r.display() == "1512");
  selectSlot(r, 7);
  CHECK(!r.led(LED_PRESET_D));
}

TEST_CASE("AC-F6.1 WRITE a patch and a patch preset", "[panel][F6]") {
  for (int protect = 0; protect < 2; ++protect) {
    Fresh r;
    r.cmdPerf(PerfId::MemProtect, protect);
    selectSlot(r, 1);  // BRASS
    r.panelField(B_VCF_FREQ, 201);
    const Slot before = r.core->model.bank.slots[28];
    r.btn(BTN_WRITE);
    r.btn(BTN_PATCH4);
    r.btn(BTN_PATCH5);
    if (!protect) {
      CHECK(r.core->model.bank.slots[28].patch.b[B_VCF_FREQ] == 201);
      CHECK(std::string(r.core->model.bank.slots[28].name.c) == "BRASS");
      CHECK(r.display() == "__ok");
      CHECK(r.core->model.half[kUpper].slot == 28);
      CHECK(!r.core->model.half[kUpper].edited);
    } else {
      CHECK(r.display() == "__Pr");
      CHECK(r.core->model.bank.slots[28].patch == before.patch);
      CHECK(r.core->model.half[kUpper].slot == 1);
    }
    CHECK(!r.core->panel.writeArmed);
    after(r, 2.1);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    const Preset pb = r.core->model.bank.presets[1];
    r.btn(BTN_WRITE);
    r.btn(BTN_PRESET_B);
    if (!protect) {
      const Preset& p = r.core->model.bank.presets[1];
      CHECK(p.keyMode == KM_SPLIT);
      CHECK(p.lower == r.core->model.half[kLower].slot + 1);
      CHECK(p.upper == 29);
      CHECK(r.display().substr(r.display().size() - 2) == "ok");
      CHECK(r.led(LED_PRESET_B));
    } else {
      CHECK(r.display() == "__Pr");
      CHECK(std::memcmp(&r.core->model.bank.presets[1], &pb, sizeof pb) == 0);
    }
  }
}

TEST_CASE("AC-F6.2 WRITE armed", "[panel][F6]") {
  Fresh r;
  r.cmdPerf(PerfId::MemProtect, 0);
  r.btn(BTN_WRITE);
  // all PATCH NUMBER, PATCH PRESET and WRITE LEDs blink while armed: on for 400 ms, then off
  r.render(static_cast<size_t>(0.2 * r.fs));
  for (int i = 0; i < 8; ++i) {
    CHECK(r.led(LED_PATCH1 + i));
    CHECK(r.led(LED_PRESET_A + i));
  }
  CHECK(r.led(LED_WRITE));
  r.render(static_cast<size_t>(0.4 * r.fs));
  for (int i = 0; i < 8; ++i) {
    CHECK(!r.led(LED_PATCH1 + i));
    CHECK(!r.led(LED_PRESET_A + i));
  }
  CHECK(!r.led(LED_WRITE));
  // a note sounds, still armed
  r.key(60);
  r.render(64);
  CHECK(r.gated().size() == 1);
  CHECK(r.core->panel.writeArmed);
  // a first digit, then 6 s: the digit is dropped, still armed
  r.btn(BTN_PATCH3);
  CHECK(r.core->panel.pendingDigit == 3);
  after(r, 6.0);
  CHECK(r.core->panel.pendingDigit == 0);
  CHECK(r.core->panel.writeArmed);
  // a slider move cancels and applies
  r.panelField(B_VCF_FREQ, 50);
  CHECK(!r.core->panel.writeArmed);
  CHECK(r.core->model.half[kUpper].patch.b[B_VCF_FREQ] == 50);
  // WRITE again cancels
  r.btn(BTN_WRITE);
  CHECK(r.core->panel.writeArmed);
  r.btn(BTN_WRITE);
  CHECK(!r.core->panel.writeArmed);
}

TEST_CASE("AC-F8.1 key-mode and assign-mode changes", "[panel][F8]") {
  Fresh r;
  r.cmdPerf(PerfId::ArpRate, 255);
  r.btn(BTN_KEY_SPLIT);
  r.btn(BTN_PANEL_LOWER);
  r.btn(BTN_PATCH2);
  r.btn(BTN_PATCH1);  // Lower on slot 9 (21)
  REQUIRE(r.core->model.half[kLower].slot == 8);
  r.btn(BTN_HOLD_UPPER);
  r.btn(BTN_ARP_UP);  // arpeggio on the Lower pool; assign POLY 2
  // Notes held, a Hold-sustained note, and the arpeggio running, before each change.
  auto play = [&]() {
    // Upper: 76 held, then 72 sustained by HOLD UPPER after release. In this order, because POLY 2
    // takes the highest voice whose key is up, which includes a voice sustained by Hold (R-A2).
    r.key(76);
    r.render(64);
    r.key(72);
    r.render(64);
    r.keyOff(72);
    r.render(64);
    bool sustained = false;  // the voice of key 72 stays gated after its key-up (HOLD UPPER, SPLIT)
    for (int v : r.gated())
      if (r.eng->voices[v].kn == 72 - 36) sustained = true;
    if (r.core->model.perf.keyMode == KM_SPLIT) REQUIRE(sustained);
    r.key(48);  // Lower: note list (SPLIT) / note list of the whole pool (WHOLE)
    r.key(50);
    r.seconds(0.2);
    REQUIRE(r.core->assigner.arpListLength() >= 1);
    REQUIRE(!r.gated().empty());
  };
  auto checkCleared = [&](const char* what) {
    INFO(what);
    r.render(1);
    CHECK(r.gated().empty());                          // gates off, sustained notes released
    CHECK(r.core->assigner.arpListLength() == 0);      // note list cleared
    CHECK(r.core->model.perf.holdUpper == 1);          // hold kept
    CHECK(r.core->model.perf.arpMode == ARP_UP);       // arpeggio setting kept
    r.seconds(0.3);
    CHECK(r.gated().empty());                          // held keys silent
    for (int n : {76, 48, 50}) r.keyOff(n);            // their note-offs change nothing
    r.render(64);
    CHECK(r.gated().empty());
  };
  play();
  REQUIRE(r.core->model.perf.panelMode == PM_LOWER);
  r.btn(BTN_KEY_WHOLE);
  checkCleared("SPLIT -> WHOLE");
  CHECK(r.core->model.perf.panelMode == PM_UPPER);  // WHOLE forces panel mode UPPER
  CHECK(r.display().substr(0, 2) == "__");          // and blanks the LOWER pair
  play();
  r.btn(BTN_KEY_SPLIT);
  checkCleared("WHOLE -> SPLIT");
  CHECK(r.core->model.half[kLower].slot == 8);  // the Lower buffer is still slot 9
  play();
  r.btn(BTN_KEY_WHOLE);
  checkCleared("SPLIT -> WHOLE again");
  play();
  r.btn(BTN_ASSIGN_POLY1);
  checkCleared("assign mode");
  // UNISON: two keys held through a key-mode change, then a new key, then the two released.
  Fresh u;
  u.btn(BTN_ASSIGN_UNISON);
  u.key(60);
  u.key(64);
  u.seconds(0.1);
  u.btn(BTN_KEY_DUAL);
  u.render(1);
  CHECK(u.gated().empty());
  u.key(67);
  u.render(1);
  CHECK(u.gated().size() == 8);
  for (int v : u.gated()) CHECK(u.eng->voices[v].kn == 31);  // the new key alone, on all voices
  u.keyOff(60);
  u.keyOff(64);
  u.render(1);
  CHECK(u.gated().size() == 8);
  for (int v : u.gated()) CHECK(u.eng->voices[v].kn == 31);
}

TEST_CASE("AC-S1.1 core: a host write reports only itself; other changes at the boundary are reported", "[panel][S1]") {
  Fresh r;
  Event e;
  r.render(64);
  while (r.inst->pollEvent(e)) {
  }
  r.toBoundary();
  Command a;
  a.type = CmdType::Button;
  a.source = Source::Panel;
  a.a = BTN_ASSIGN_UNISON;
  r.inst->post(a);
  Command h;
  h.type = CmdType::Perf;
  h.source = Source::Host;
  h.a = static_cast<int>(PerfId::Balance);
  h.c = 10;
  r.inst->post(h);
  r.render(64);
  int assign = 0, balance = 0;
  while (r.inst->pollEvent(e)) {
    if (e.type != EvType::HostParam) continue;
    if (e.b == 2 * kNumFields + 1) ++assign;   // f_assign
    if (e.b == 2 * kNumFields + 20) ++balance; // f_balance
  }
  CHECK(assign == 1);
  CHECK(balance == 0);
}

TEST_CASE("AC-F9.1 split learn", "[panel][F9]") {
  for (int km : {KM_WHOLE, KM_SPLIT, KM_DUAL}) {
    Fresh r;
    r.cmdPerf(PerfId::KeyMode, km);
    r.btn(BTN_KEY_SPLIT, true);
    CHECK(r.display().substr(r.display().size() - 2) == "SP");
    CHECK(r.led(LED_KEY_SPLIT));
    r.key(30);  // outside 37-96: sounds, learning continues
    r.render(1);
    CHECK(!r.gated().empty());
    CHECK(r.core->panel.splitLearn);
    r.keyOff(30);
    r.seconds(0.1);
    const size_t before = r.gated().size();
    r.key(72);
    r.render(1);
    CHECK(r.core->model.perf.splitPoint == 72);
    CHECK(!r.core->panel.splitLearn);
    CHECK(r.gated().size() == before);  // the note is silent
    CHECK(r.core->model.perf.keyMode == km);
    // Shift+click twice: ends without change
    r.btn(BTN_KEY_SPLIT, true);
    r.btn(BTN_KEY_SPLIT, true);
    CHECK(!r.core->panel.splitLearn);
    CHECK(r.core->model.perf.splitPoint == 72);
    CHECK(r.core->model.perf.keyMode == km);
    // Shift+click then a slider: ends learn, the slider applies
    r.btn(BTN_KEY_SPLIT, true);
    r.panelField(B_VCF_FREQ, 9);
    CHECK(!r.core->panel.splitLearn);
    CHECK(r.core->model.half[kUpper].patch.b[B_VCF_FREQ] == 9);
  }
}

TEST_CASE("AC-F11.1 arpeggio buttons", "[panel][F11]") {
  Fresh r;
  r.btn(BTN_ASSIGN_POLY1);
  r.btn(BTN_ARP_RANGE2);
  r.key(60);
  r.seconds(0.1);
  r.btn(BTN_ARP_UP);
  r.render(1);
  CHECK(r.core->model.perf.arpMode == ARP_UP);
  CHECK(r.core->model.perf.assign == AM_POLY2);
  CHECK(r.core->model.perf.arpRange == 2);
  CHECK(r.gated().empty());  // the held key is silent
  CHECK(r.core->assigner.arpListLength() == 0);
  r.btn(BTN_ASSIGN_POLY1);
  r.btn(BTN_ARP_DOWN);
  CHECK(r.core->model.perf.arpMode == ARP_DOWN);
  CHECK(r.core->model.perf.assign == AM_POLY1);
  r.btn(BTN_ARP_DOWN);
  CHECK(r.core->model.perf.arpMode == ARP_OFF);
  CHECK(r.core->model.perf.assign == AM_POLY1);
  CHECK(r.core->model.perf.arpRange == 2);
  r.reprepare();
  r.btn(BTN_ARP_DOWN);
  CHECK(r.core->model.perf.arpRange == 2);
  r.btn(BTN_ARP_DOWN);  // off again
  r.btn(BTN_ASSIGN_POLY1);
  Command c;
  c.type = CmdType::Perf;
  c.source = Source::Host;
  c.a = static_cast<int>(PerfId::ArpMode);
  c.c = ARP_UP;
  r.cmd(c);
  CHECK(r.core->model.perf.arpMode == ARP_UP);
  CHECK(r.core->model.perf.assign == AM_POLY1);
}

TEST_CASE("AC-F12.1 TUNE", "[panel][F12]") {
  Fresh r;
  for (auto& v : r.eng->voices)
    for (auto& o : v.vco) o.S = 1.003;  // move the lines off their fixed point
  const double w = r.eng->voices[0].vco[0].W;
  r.toBoundary();
  r.render(5);
  Command c;
  c.type = CmdType::Button;
  c.source = Source::Panel;
  c.a = BTN_TUNE;
  r.inst->post(c);
  r.render(20);  // before the next boundary: not yet
  CHECK(r.eng->voices[0].vco[0].W == w);
  r.render(8);  // the boundary
  CHECK(r.eng->voices[0].vco[0].W != w);
  CHECK(r.led(LED_TUNE));
  r.seconds(0.95);
  CHECK(r.led(LED_TUNE));
  r.seconds(0.1);
  CHECK(!r.led(LED_TUNE));
}

TEST_CASE("AC-E3.4 TUNE from the panel: one pass, the LED, no retrigger", "[panel][E3]") {
  Rig r(48000.0, 2, 100);
  r.setB(B_ENV2_S, 128);
  r.play(0, 60);
  r.seconds(1.0);
  const double level = r.eng->voices[0].env[1].e;
  r.btn(BTN_TUNE);
  r.render(64);
  CHECK(r.led(LED_TUNE));
  CHECK(r.eng->voices[0].env[1].stage == Env::Decay);
  CHECK(r.eng->voices[0].env[1].e <= level + 1e-9);
}

TEST_CASE("AC-F14.1 program changes", "[panel][F14]") {
  Fresh r;
  r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
  r.cmdPerf(PerfId::PanelMode, PM_LOWER);
  r.midi({0xC0, 9});
  CHECK(r.core->model.half[kLower].slot == 9);  // slot 10
  r.midi({0xC0, 67});
  CHECK(r.core->model.lastPreset == 3);
  CHECK(r.core->model.half[kLower].slot == 4);
  CHECK(r.core->model.half[kUpper].slot == 1);
  const Model before = r.core->model;
  r.midi({0xC0, 100});
  CHECK(r.core->model.half[kLower].slot == before.half[kLower].slot);
  CHECK(r.core->model.half[kUpper].slot == before.half[kUpper].slot);
  CHECK(r.core->model.perf.keyMode == before.perf.keyMode);
}

TEST_CASE("AC-D7.1 the default bank", "[panel][D7]") {
  const Bank& b = defaultBank();
  const char* names[8] = {"INIT", "BRASS", "STRINGS", "PAD", "BASS", "SYNC LEAD", "XMOD BELL", "SWEEP"};
  for (int i = 0; i < 8; ++i) CHECK(std::string(b.slots[i].name.c) == names[i]);
  for (int i = 8; i < 64; ++i) {
    CHECK(std::string(b.slots[i].name.c) == "INIT");
    CHECK(b.slots[i].patch == initPatch());
  }
  CHECK(b.slots[5].patch.w[W_SYNC] == 1);                                      // SYNC LEAD: sync on
  CHECK(b.slots[5].patch.b[B_VCO_ENV] > 0);                                    // ENV-1 to pitch
  CHECK(b.slots[5].patch.w[W_MOD_DEST] == 2);                                  // on VCO-2
  CHECK(b.slots[6].patch.b[B_XMOD] > 0);                                       // XMOD BELL: cross mod
  const Preset want[8] = {{KM_WHOLE, 1, 2}, {KM_WHOLE, 1, 3}, {KM_WHOLE, 1, 4}, {KM_SPLIT, 5, 2},
                          {KM_DUAL, 3, 4},  {KM_SPLIT, 5, 6}, {KM_DUAL, 2, 3},  {KM_WHOLE, 1, 1}};
  for (int i = 0; i < 8; ++i) CHECK(std::memcmp(&b.presets[i], &want[i], sizeof(Preset)) == 0);
  // Slots 1-8 play note 60 in WHOLE with a peak above -60 dBFS.
  for (int s = 0; s < 8; ++s) {
    Fresh r;
    selectSlot(r, s);
    r.key(60);
    std::vector<double> L, R;
    r.seconds(1.5, &L, &R);
    double peak = 0.0;
    for (size_t i = 0; i < L.size(); ++i) peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
    INFO("slot " << s + 1 << " peak " << 20.0 * std::log10(peak) << " dBFS");
    CHECK(20.0 * std::log10(peak) > -60.0);
  }
  // Presets A-H recalled.
  for (int p = 0; p < 8; ++p) {
    Fresh r;
    r.btn(BTN_PRESET_A + p);
    CHECK(r.core->model.perf.keyMode == want[p].keyMode);
    CHECK(r.core->model.half[kLower].slot + 1 == want[p].lower);
    CHECK(r.core->model.half[kUpper].slot + 1 == want[p].upper);
  }
}
