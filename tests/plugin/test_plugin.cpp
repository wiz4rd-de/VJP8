// Plugin-side criteria with the real AudioProcessor: AC-PL2, AC-PL3, AC-S1.1, AC-S2.1, AC-S3.1,
// AC-S3.4 (plugin and standalone files), AC-E1.4 (plugin), AC-F1.1 / AC-F15.1 (standalone), AC-P4.1
// (host strings).
#include <catch_amalgamated.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <cstring>
#include <random>
#include <thread>

#include "Params.h"
#include "Processor.h"
#include "StateStore.h"
#include "files/files.h"
#include "files/state.h"
#include "panel/format.h"
#include "panel/panel.h"
#include "src/snapshot.h"

using namespace vjp8;
using namespace vjp8plugin;

namespace {
Snapshot snap(Processor& p) {
  Snapshot s;
  p.instrument().snapshot(s);
  return s;
}
// Waits on the message thread (pumping core events) until pred holds or the time runs out.
template <class P>
bool waitFor(Processor& p, P pred, int ms) {
  const auto t0 = juce::Time::getMillisecondCounterHiRes();
  while (juce::Time::getMillisecondCounterHiRes() - t0 < ms) {
    p.pumpEvents();
    if (pred()) return true;
    juce::MessageManager::getInstance()->runDispatchLoopUntil(2);
  }
  p.pumpEvents();
  return pred();
}
void post(Processor& p, Command c) { p.instrument().post(c); }
Command button(int b) {
  Command c;
  c.type = CmdType::Button;
  c.source = Source::Panel;
  c.a = b;
  return c;
}
// Runs the host's processBlock for n blocks of 256 at 48 kHz.
void play(Processor& p, int blocks, juce::MidiBuffer* midi = nullptr) {
  juce::AudioBuffer<float> buf(2, 256);
  juce::MidiBuffer empty;
  for (int i = 0; i < blocks; ++i) {
    buf.clear();
    p.processBlock(buf, midi && i == 0 ? *midi : empty);
  }
  // the message thread's share: core changes are reported to the host parameters
  if (juce::MessageManager::getInstance()->isThisTheMessageThread()) p.pumpEvents();
}
std::string display(const Snapshot& s) {
  std::string d;
  for (int i = 0; i < 4; ++i) {
    d.push_back(s.view.digit[i] ? s.view.digit[i] : '_');
    if (s.view.dp[i]) d.push_back('.');
  }
  return d;
}
// The host's value string of a parameter at a core value.
juce::String hostText(juce::RangedAudioParameter* p, int value) {
  return static_cast<juce::AudioProcessorParameter*>(p)->getText(p->convertTo0to1(static_cast<float>(value)), 100);
}
struct Prepared {
  Processor p;
  Prepared() { p.prepareToPlay(48000.0, 256); }
};
}  // namespace

TEST_CASE("AC-PL2 parameters and programs", "[plugin][PL2]") {
  Prepared x;
  Processor& p = x.p;
  const auto& all = p.getParameters();
  REQUIRE(all.size() == 98);
  const char* sw[14] = {"lfo_wave", "mod_dest", "pwm_mode", "vco1_range", "vco1_wave", "sync", "vco2_mode",
                        "vco2_wave", "vcf_slope", "vcf_env_sel", "vca_lfo", "env1_kf", "env1_pol", "env2_kf"};
  int i = 0;
  for (const char* prefix : {"u_", "l_"}) {
    const juce::String label = juce::String(prefix) == "u_" ? "Upper " : "Lower ";
    for (int b = 0; b < 24; ++b, ++i) {
      auto* ip = dynamic_cast<juce::AudioParameterInt*>(all[i]);
      REQUIRE(ip);
      CHECK(ip->getParameterID() == juce::String(prefix) + kByteIds[b]);
      CHECK(ip->getRange().getStart() == 0);
      CHECK(ip->getRange().getEnd() == 255);
      CHECK(ip->getName(100).startsWith(label));
    }
    for (int s = 0; s < 14; ++s, ++i) {
      auto* cp = dynamic_cast<juce::AudioParameterChoice*>(all[i]);
      REQUIRE(cp);
      CHECK(cp->getParameterID() == juce::String(prefix) + sw[s]);
      CHECK(cp->choices.size() == switchValueCount(s));
      for (int k = 0; k < cp->choices.size(); ++k) CHECK(cp->choices[k] == switchValueName(s, k));
    }
  }
  const char* perfNames[22] = {"Key mode", "Assign mode", "Hold Lower", "Hold Upper", "Arpeggio mode", "Arpeggio range",
                               "Arpeggio rate", "Arpeggio clock", "Portamento time", "Portamento mode",
                               "Bend VCO sensitivity", "Bend VCF sensitivity", "Bend VCO-1 switch", "Bend VCO-2 switch",
                               "Bend VCF switch", "LFO mod VCO sensitivity", "LFO mod VCF sensitivity",
                               "LFO mod VCO switch", "LFO mod VCF switch", "LFO mod rise time", "Balance", "Master tune"};
  const std::set<std::string> ints = {"f_arp_rate", "f_porta_time", "f_bend_vco", "f_bend_vcf", "f_mod_vco",
                                      "f_mod_vcf", "f_mod_rise", "f_balance", "f_tune"};
  for (int k = 0; k < 22; ++k, ++i) {
    auto* rp = dynamic_cast<juce::RangedAudioParameter*>(all[i]);
    REQUIRE(rp);
    CHECK(rp->getParameterID() == kPerfIds[k]);
    CHECK(rp->getName(100) == perfNames[k]);
    const bool isInt = ints.count(kPerfIds[k]) != 0;
    CHECK((dynamic_cast<juce::AudioParameterInt*>(rp) != nullptr) == isInt);
    CHECK((dynamic_cast<juce::AudioParameterChoice*>(rp) != nullptr) == !isInt);
    CHECK(dynamic_cast<juce::AudioParameterBool*>(rp) == nullptr);
  }
  // names and value strings of examples
  CHECK(all[0]->getName(100) == "Upper LFO rate");
  CHECK(all[38 + 24 + 8]->getName(100) == "Lower VCF slope");
  CHECK(all[16]->getName(100) == "Upper ENV-1 attack");
  auto* arpRange = dynamic_cast<juce::AudioParameterChoice*>(all[76 + 5]);
  CHECK(arpRange->choices.joinIntoString(",") == "1,2,3,4");
  auto* arpMode = dynamic_cast<juce::AudioParameterChoice*>(all[76 + 4]);
  CHECK(arpMode->choices.joinIntoString(",") == "OFF,UP,DOWN,U&D,RANDOM");
  auto* range = dynamic_cast<juce::AudioParameterChoice*>(all[24 + 3]);
  CHECK(range->choices.joinIntoString(",") == "16',8',4',2'");
  // 64 programs named after the slots; a rename updates the program name
  CHECK(p.getNumPrograms() == 64);
  const Snapshot s = snap(p);
  for (int k = 0; k < 64; ++k) CHECK(p.getProgramName(k) == juce::String(s.model.bank.slots[k].name.c));
  Command mp;
  mp.type = CmdType::Perf;
  mp.a = static_cast<int>(PerfId::MemProtect);
  mp.c = 0;
  post(p, mp);
  Command rn;
  rn.type = CmdType::Rename;
  rn.a = 9;
  std::strcpy(rn.text, "RENAMED");
  post(p, rn);
  CHECK(waitFor(p, [&] { return p.getProgramName(9) == "RENAMED"; }, 1000));
}

TEST_CASE("AC-P4.1 host strings equal the panel's values", "[plugin][P4]") {
  Prepared x;
  const auto& all = x.p.getParameters();
  for (int byte : {0, 128, 255}) {
    for (int half = 0; half < 2; ++half)
      for (int b = 0; b < 24; ++b) {
        auto* ip = dynamic_cast<juce::AudioParameterInt*>(all[half * 38 + b]);
        CHECK(hostText(ip, byte) == juce::String(valueText(patchCtl(b), byte)));
      }
    // performance Int parameters: balance and master tune as R-P4, the others on the 0.0-10.0 scale
    const std::pair<int, Ctl> perf[] = {{76 + 20, Ctl::Balance}, {76 + 21, Ctl::Tune}, {76 + 6, patchCtl(B_VCF_FREQ)}};
    for (auto [idx, ctl] : perf) {
      auto* ip = dynamic_cast<juce::AudioParameterInt*>(all[idx]);
      CHECK(hostText(ip, byte) == juce::String(valueText(ctl, byte)));
    }
  }
  auto* balance = dynamic_cast<juce::AudioParameterInt*>(all[76 + 20]);
  CHECK(hostText(balance, 0) == "L 100 %");
  CHECK(hostText(balance, 128) == "CENTER");
  CHECK(hostText(balance, 191) == "U 50 %");
  auto* range = dynamic_cast<juce::AudioParameterInt*>(all[6]);
  CHECK(hostText(range, 85) == "0");
}

TEST_CASE("AC-PL3 state during playback into a new instance; setCurrentProgram while EDITED", "[plugin][PL3]") {
  Prepared a;
  play(a.p, 20);
  post(a.p, button(BTN_PRESET_D));
  Command f;
  f.type = CmdType::PatchField;
  f.source = Source::Panel;
  f.a = 2;
  f.b = B_VCF_RES;
  f.c = 99;
  post(a.p, f);
  std::atomic<bool> run{true};
  std::thread audio([&] {
    juce::AudioBuffer<float> buf(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
    a.p.processBlock(buf, midi);
    juce::MidiBuffer none;
    while (run) {
      a.p.processBlock(buf, none);
      std::this_thread::sleep_for(std::chrono::microseconds(500));
    }
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  juce::MemoryBlock state;
  a.p.getStateInformation(state);  // during playback
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  run = false;
  audio.join();
  CHECK(a.p.worstRenderLoad() < 0.5);  // every render() under 50 % of its block's real-time duration
  Prepared b;
  b.p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
  play(b.p, 4);
  juce::MemoryBlock again;
  b.p.getStateInformation(again);
  CHECK(again == state);
  const Snapshot s = snap(b.p);
  CHECK(s.model.perf.keyMode == KM_SPLIT);
  CHECK(s.model.half[kUpper].patch.b[B_VCF_RES] == 99);
  CHECK(s.model.half[kUpper].edited);
  // setCurrentProgram with the panel half's current slot while EDITED keeps the buffer
  b.p.setCurrentProgram(s.model.half[kUpper].slot);
  play(b.p, 4);
  const Snapshot t = snap(b.p);
  CHECK(t.model.half[kUpper].edited);
  CHECK(t.model.half[kUpper].patch.b[B_VCF_RES] == 99);
  CHECK(b.p.getCurrentProgram() == t.model.half[kUpper].slot);
}

TEST_CASE("AC-S1.1 panel, CC and host give identical core state and one event per change", "[plugin][S1]") {
  // Values all three paths can express: CC bytes are round(v x 255/127), switches every position.
  std::mt19937 rng(1);
  struct Write {
    int field, value, cc;
  };
  std::vector<Write> writes;
  // the CC number of each patch field (R-M1)
  const int ccOf[38] = {3, 9, 13, 14, 16, 18, 23, 24, 26, 27, 74, 71, 29, 31, 70, 78, 102, 103, 104, 105, 73, 75, 76, 72,
                        12, 15, 17, 19, 20, 21, 22, 25, 28, 30, 79, 106, 107, 77};
  for (int f = 0; f < 38; ++f) {
    if (f < 24) {
      const int v = static_cast<int>(rng() % 128);
      writes.push_back({f, (510 * v + 127) / 254, v});
    } else {
      const int n = kSwitchPositions[f - 24];
      const int pos = static_cast<int>(rng() % static_cast<unsigned>(n));
      writes.push_back({f, pos, (pos * 128 + n - 1) / n});  // the smallest v with v*n/128 == pos
    }
  }
  auto run = [&](int path) {
    auto x = std::make_unique<Prepared>();
    Processor& p = x->p;
    play(p, 4);
    p.pumpEvents();
    int events = 0;
    struct L : juce::AudioProcessorListener {
      int* n;
      void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override { ++*n; }
      void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    } listener;
    listener.n = &events;
    static_cast<juce::AudioProcessor&>(p).addListener(&listener);
    int changes = 0;
    const Patch before = snap(p).model.half[kUpper].patch;
    for (const Write& w : writes) {
      const uint8_t old = w.field < 24 ? before.b[w.field] : before.w[w.field - 24];
      if (old != w.value) ++changes;
      if (path == 0) {
        Command c;
        c.type = CmdType::PatchField;
        c.source = Source::Panel;
        c.a = 2;
        c.b = w.field;
        c.c = w.value;
        post(p, c);
      } else if (path == 1) {
        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::controllerEvent(1, w.cc, w.value < 0 ? 0 : w.cc ? w.cc : 0), 0);
        m.clear();
        m.addEvent(juce::MidiMessage::controllerEvent(1, ccOf[w.field], w.cc), 0);
        play(p, 1, &m);
      } else {
        auto* param = p.params()[static_cast<size_t>(w.field)];
        param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(w.value)));
      }
    }
    play(p, 8);
    p.pumpEvents();
    static_cast<juce::AudioProcessor&>(p).removeListener(&listener);
    const Patch after = snap(p).model.half[kUpper].patch;
    return std::make_tuple(after, events, changes);
  };
  const auto [panel, evPanel, chPanel] = run(0);
  const auto [cc, evCc, chCc] = run(1);
  const auto [hostState, evHost, chHost] = run(2);
  CHECK(panel == cc);
  CHECK(panel == hostState);
  for (const Write& w : writes) CHECK((w.field < 24 ? panel.b[w.field] : panel.w[w.field - 24]) == w.value);
  CHECK(evPanel == chPanel);  // one parameter-changed event per actual change
  CHECK(evCc == chCc);
  // the host path: the listener sees the host's own 38 writes and nothing echoed back by the plugin
  CHECK(evHost == static_cast<int>(writes.size()));
  CHECK(chHost > 0);
}

TEST_CASE("AC-S2.1 external changes leave the panel state alone", "[plugin][S2]") {
  Prepared x;
  Processor& p = x.p;
  play(p, 4);
  // SPLIT, panel LOWER, the Lower half Manual, WRITE armed, a pending digit, split learn
  post(p, button(BTN_KEY_SPLIT));
  post(p, button(BTN_PANEL_LOWER));
  post(p, button(BTN_MANUAL));
  post(p, button(BTN_KEY_SPLIT));
  Command shift = button(BTN_KEY_SPLIT);
  shift.flags = 1;
  post(p, shift);  // split learn
  play(p, 2);
  // WRITE armed and a pending digit end split learn (panel input), so check them separately
  auto check = [&](const char* state, auto setup, auto verify) {
    INFO(state);
    setup();
    play(p, 2);
    const Snapshot before = snap(p);
    auto* hostParam = p.params()[38 + B_VCF_FREQ];  // l_vcf_freq
    hostParam->setValueNotifyingHost(hostParam->convertTo0to1(33.0f));
    juce::MidiBuffer m;
    m.addEvent(juce::MidiMessage::controllerEvent(1, 71, 20), 0);  // CC71 resonance: panel half (Lower)
    play(p, 2, &m);
    const Snapshot mid = snap(p);
    CHECK(mid.model.half[kLower].slot == before.model.half[kLower].slot);
    CHECK(mid.model.half[kUpper].slot == before.model.half[kUpper].slot);
    CHECK(mid.model.half[kLower].manual == before.model.half[kLower].manual);
    CHECK(mid.model.perf.panelMode == before.model.perf.panelMode);
    CHECK(mid.model.half[kLower].edited);
    verify(mid);
    juce::MidiBuffer pc;
    pc.addEvent(juce::MidiMessage::programChange(1, 5), 0);
    play(p, 2, &pc);
    const Snapshot after = snap(p);
    CHECK(after.model.half[kLower].slot == 5);  // the program change loads slot 6
    verify(after);
  };
  check("split learn", [] {}, [](const Snapshot& s) { CHECK(s.splitLearn); });
  check("WRITE armed", [&] { post(p, button(BTN_WRITE)); }, [](const Snapshot& s) { CHECK(s.writeArmed); });
  check("pending digit", [&] { post(p, button(BTN_WRITE)); post(p, button(BTN_PATCH3)); },
        [](const Snapshot& s) { CHECK(s.pendingDigit == 3); });
  // f_key_mode set to WHOLE by the host: panel mode UPPER
  auto* km = p.params()[76];
  km->setValueNotifyingHost(km->convertTo0to1(2.0f));
  play(p, 2);
  CHECK(snap(p).model.perf.keyMode == KM_WHOLE);
  CHECK(snap(p).model.perf.panelMode == PM_UPPER);
}

TEST_CASE("AC-S3.1 a patch-preset recall notifies each changed parameter once", "[plugin][S3]") {
  Prepared x;
  Processor& p = x.p;
  play(p, 4);
  p.pumpEvents();
  std::map<int, int> counts;
  struct L : juce::AudioProcessorListener {
    std::map<int, int>* c;
    void audioProcessorParameterChanged(juce::AudioProcessor*, int i, float) override { ++(*c)[i]; }
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
  } l;
  l.c = &counts;
  static_cast<juce::AudioProcessor&>(p).addListener(&l);
  const Snapshot before = snap(p);
  post(p, button(BTN_PRESET_D));  // SPLIT, Lower 5, Upper 2
  play(p, 4);
  waitFor(p, [] { return false; }, 100);
  const auto first = counts;
  // within the next 2 s nothing more is notified or re-applied
  for (int i = 0; i < 40; ++i) {
    play(p, 8);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(40);
    p.pumpEvents();
  }
  static_cast<juce::AudioProcessor&>(p).removeListener(&l);
  CHECK(counts == first);
  const Snapshot after = snap(p);
  int cur[98], old[98];
  for (int half = 0; half < 2; ++half)
    for (int f = 0; f < 38; ++f) {
      const Patch& a = after.model.half[half].patch;
      const Patch& b = before.model.half[half].patch;
      cur[half * 38 + f] = f < 24 ? a.b[f] : a.sw(f - 24);
      old[half * 38 + f] = f < 24 ? b.b[f] : b.sw(f - 24);
    }
  int changed = 0;
  for (int i = 0; i < 76; ++i)
    if (cur[i] != old[i]) {
      ++changed;
      CHECK(first.count(i));
      if (first.count(i)) CHECK(first.at(i) == 1);
    }
  CHECK(first.count(76) == 1);  // f_key_mode
  CHECK(changed > 0);
  CHECK(static_cast<int>(first.size()) == changed + 1);  // nothing that did not change
}

TEST_CASE("AC-S3.4 plugin: no processBlock; state calls; one render thread", "[plugin][S3]") {
  Prepared x;
  Processor& p = x.p;
  Command mp;
  mp.type = CmdType::Perf;
  mp.a = static_cast<int>(PerfId::MemProtect);
  mp.c = 0;
  post(p, mp);
  // the host never calls processBlock: the engine thread renders at real-time pace
  auto t0 = juce::Time::getMillisecondCounterHiRes();
  post(p, button(BTN_PATCH1));
  post(p, button(BTN_PATCH5));
  CHECK(waitFor(p, [&] { return display(snap(p)) == "__15"; }, 100));
  CHECK(juce::Time::getMillisecondCounterHiRes() - t0 < 160);
  Command f;
  f.type = CmdType::PatchField;
  f.source = Source::Panel;
  f.a = 2;
  f.b = B_VCF_RES;
  f.c = 77;
  post(p, f);
  CHECK(waitFor(p, [&] { return snap(p).model.half[kUpper].patch.b[B_VCF_RES] == 77; }, 100));
  post(p, button(BTN_WRITE));
  post(p, button(BTN_PATCH1));
  post(p, button(BTN_PATCH5));
  CHECK(waitFor(p, [&] { return display(snap(p)) == "__ok"; }, 100));
  CHECK(!snap(p).view.led[LED_WRITE]);
  CHECK(waitFor(p, [&] { return display(snap(p)) == "__15"; }, 2300));  // ok clears after 2 s
  // setStateInformation followed at once by getStateInformation returns the state that was set
  Prepared other;
  post(other.p, button(BTN_PRESET_E));
  play(other.p, 4);
  juce::MemoryBlock set;
  other.p.getStateInformation(set);
  p.setStateInformation(set.getData(), static_cast<int>(set.getSize()));
  juce::MemoryBlock got;
  p.getStateInformation(got);
  CHECK(got == set);
  // render() never ran on two threads at once, also with processBlock resuming
  std::thread audio([&] { play(p, 400); });
  for (int i = 0; i < 50; ++i) {
    juce::MemoryBlock m;
    p.getStateInformation(m);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  audio.join();
  CHECK(p.maxConcurrentRenders() == 1);
}

TEST_CASE("AC-E1.4 plugin: the latency reported to the host follows the oversampling", "[plugin][E1]") {
  Prepared x;
  Processor& p = x.p;
  CHECK(p.getLatencySamples() == 36);
  juce::MidiBuffer m;
  m.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
  play(p, 4, &m);
  Command c;
  c.type = CmdType::Setting;
  c.a = static_cast<int>(SettingId::Oversample);
  c.c = 4;
  post(p, c);
  play(p, 4);
  CHECK(waitFor(p, [&] { return p.getLatencySamples() == 39; }, 500));
}

TEST_CASE("AC-F1.1 standalone: saved state, a corrupt state.bin", "[plugin][F1]") {
  const juce::File dir = juce::File::createTempFile("vjp8-state");
  dir.createDirectory();
  {
    // a saved state: Upper slot 5, SPLIT
    Instrument inst(48000.0, 256);
    Command c;
    c.type = CmdType::Perf;
    c.a = static_cast<int>(PerfId::KeyMode);
    c.c = KM_SPLIT;
    inst.post(c);
    Command s;
    s.type = CmdType::SelectSlot;
    s.a = kUpper;
    s.b = 4;
    inst.post(s);
    float L[64], R[64];
    inst.render(L, R, 64);
    StateStore store(inst, dir);
    REQUIRE(store.save());
  }
  {
    Instrument inst(48000.0, 256);
    StateStore store(inst, dir);
    store.load();
    const uint8_t on[3] = {0x90, 72, 100};
    inst.midi(on, 3, 0);  // a MIDI note at the first render sounds
    std::vector<float> L(4800), R(4800);
    inst.render(L.data(), R.data(), 4800);
    float peak = 0.0f;
    for (float v : L) peak = std::max(peak, std::fabs(v));
    CHECK(peak > 0.001f);
    Snapshot s;
    inst.snapshot(s);
    CHECK(s.model.half[kUpper].slot == 4);
    CHECK(s.model.perf.keyMode == KM_SPLIT);
  }
  {
    // corrupt: rE, state.bad exists
    dir.getChildFile("state.bin").replaceWithText("not a state");
    Instrument inst(48000.0, 256);
    StateStore store(inst, dir);
    store.load();
    float L[64], R[64];
    inst.render(L, R, 64);
    Snapshot s;
    inst.snapshot(s);
    CHECK(display(s) == "__rE");
    CHECK(dir.getChildFile("state.bad").existsAsFile());
    CHECK(!dir.getChildFile("state.bin").existsAsFile());
  }
  dir.deleteRecursively();
}

TEST_CASE("AC-F15.1 standalone: saving on quit, bank.vjp8bank, a failed write", "[plugin][F15]") {
  const juce::File dir = juce::File::createTempFile("vjp8-state");
  dir.createDirectory();
  {
    Instrument inst(48000.0, 256);
    StateStore store(inst, dir);
    store.load();
    Command mp;
    mp.type = CmdType::Perf;
    mp.a = static_cast<int>(PerfId::MemProtect);
    mp.c = 0;
    inst.post(mp);
    Command f;
    f.type = CmdType::PatchField;
    f.source = Source::Panel;
    f.a = 2;
    f.b = B_VCF_RES;
    f.c = 88;
    inst.post(f);  // a slider edit
    for (int b : {BTN_WRITE, BTN_PATCH3, BTN_PATCH4}) {
      Command c;
      c.type = CmdType::Button;
      c.source = Source::Panel;
      c.a = b;
      inst.post(c);
    }
    float L[64], R[64];
    inst.render(L, R, 64);
    store.tick(0.0);
    store.tick(500.0);  // quit within 1 s: the final save
    REQUIRE(store.save());
  }
  juce::MemoryBlock data;
  REQUIRE(dir.getChildFile("state.bin").loadFileAsData(data));
  StateBlob blob;
  blob.size = static_cast<uint32_t>(data.getSize());
  std::memcpy(blob.data, data.getData(), data.getSize());
  Model m;
  REQUIRE(deserializeState(blob, Model{}, Model{}, m) == StateLoad::Ok);
  CHECK(m.half[kUpper].patch.b[B_VCF_RES] == 88);  // the slider edit
  CHECK(m.bank.slots[19].patch.b[B_VCF_RES] == 88);  // the WRITE to 34
  CHECK(m.half[kUpper].slot == 19);
  const juce::String bankText = dir.getChildFile("bank.vjp8bank").loadFileAsString();
  CHECK(bankText.toStdString() == writeBankFile(m.bank));
  // a failed write leaves the previous state.bin intact and shows the status line
  const juce::File stateFile = dir.getChildFile("state.bin");
  dir.getChildFile("state.bin.tmp").createDirectory();  // the temporary file cannot be written
  {
    Instrument inst(48000.0, 256);
    StateStore store(inst, dir);
    store.load();
    Command f;
    f.type = CmdType::PatchField;
    f.source = Source::Panel;
    f.a = 2;
    f.b = B_VCF_RES;
    f.c = 11;
    inst.post(f);
    float L[64], R[64];
    inst.render(L, R, 64);
    CHECK(!store.save());
    CHECK(store.status().startsWith("Could not save state: "));
  }
  juce::MemoryBlock again;
  REQUIRE(stateFile.loadFileAsData(again));
  CHECK(again == data);
  dir.deleteRecursively();
}
