// Plugin-side criteria with the real AudioProcessor and editor: AC-PL2, AC-PL3, AC-S1.1, AC-S2.1,
// AC-S3.1, AC-S3.4 (plugin, standalone, the handover), AC-E1.4 (plugin), AC-F1.1 / AC-F15.1
// (standalone), AC-K2.2 (plugin), AC-P4.1 (host strings), R-S3 gestures, §4.5 Zoom, §5.7 fallback,
// the standalone window, the editor bridge's text (non-ASCII renames) and exports.
#include <catch_amalgamated.hpp>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <thread>

#include "Editor.h"
#include "Params.h"
#include "Processor.h"
#include "StateStore.h"
#include "files/files.h"
#include "files/json.h"
#include "files/state.h"
#include "panel/format.h"
#include "panel/panel.h"
#include "src/snapshot.h"

using namespace vsx8;
using namespace vsx8plugin;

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
// Runs the message loop only (timers of the processor and the editor) until pred holds.
template <class P>
bool dispatchUntil(P pred, int ms) {
  const auto t0 = juce::Time::getMillisecondCounterHiRes();
  while (juce::Time::getMillisecondCounterHiRes() - t0 < ms) {
    if (pred()) return true;
    juce::MessageManager::getInstance()->runDispatchLoopUntil(2);
  }
  return pred();
}
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
void post(Processor& p, Command c) { p.instrument().post(c); }
Command button(int b) {
  Command c;
  c.type = CmdType::Button;
  c.source = Source::Panel;
  c.a = b;
  return c;
}
Command field(int f, int v) {
  Command c;
  c.type = CmdType::PatchField;
  c.source = Source::Panel;
  c.a = 2;
  c.b = f;
  c.c = v;
  return c;
}
Command perfCmd(PerfId id, int v) {
  Command c;
  c.type = CmdType::Perf;
  c.a = static_cast<int>(id);
  c.c = v;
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
// The peak of n blocks of processBlock output, the first block carrying midi; paced: a short pause
// between blocks, as an audio device makes.
float peakOf(Processor& p, int blocks, juce::MidiBuffer* midi = nullptr, bool paced = true) {
  juce::AudioBuffer<float> buf(2, 256);
  juce::MidiBuffer empty;
  float peak = 0.0f;
  for (int i = 0; i < blocks; ++i) {
    buf.clear();
    p.processBlock(buf, midi && i == 0 ? *midi : empty);
    peak = std::max(peak, buf.getMagnitude(0, 256));
    if (paced) std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  return peak;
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
void setEnv(const char* name, const char* value) {
#ifdef _WIN32
  _putenv_s(name, value ? value : "");
#else
  if (value) setenv(name, value, 1);
  else unsetenv(name);
#endif
}
// Processors created while this lives are the standalone app's, with their state files in a fresh
// temporary folder (VSX8_STATE_DIR).
struct StandaloneEnv {
  juce::File dir;
  StandaloneEnv() : dir(juce::File::createTempFile("vsx8-state")) {
    dir.createDirectory();
    setEnv("VSX8_STATE_DIR", dir.getFullPathName().toRawUTF8());
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
  }
  ~StandaloneEnv() {
    juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
    setEnv("VSX8_STATE_DIR", nullptr);
    dir.deleteRecursively();
  }
  juce::File file(const char* name) const { return dir.getChildFile(name); }
};
// Editors created while this lives show the fallback label instead of the web view (§5.7).
struct NoWebView {
  NoWebView() { setEnv("VSX8_NO_WEBVIEW", "1"); }
  ~NoWebView() { setEnv("VSX8_NO_WEBVIEW", nullptr); }
};
std::unique_ptr<Editor> openEditor(Processor& p) {
  std::unique_ptr<Editor> e(dynamic_cast<Editor*>(p.createEditor()));
  REQUIRE(e);
  return e;
}
Model readState(const juce::File& file) {
  juce::MemoryBlock data;
  REQUIRE(file.loadFileAsData(data));
  StateBlob blob;
  REQUIRE(data.getSize() <= kStateBlobMax);
  blob.size = static_cast<uint32_t>(data.getSize());
  std::memcpy(blob.data, data.getData(), data.getSize());
  Model m;
  REQUIRE(deserializeState(blob, Model{}, Model{}, m) == StateLoad::Ok);
  return m;
}
}  // namespace

TEST_CASE("AC-PL2 parameters and programs", "[plugin][PL2]") {
  Prepared x;
  Processor& p = x.p;
  const auto& all = p.getParameters();
  REQUIRE(all.size() == 98);
  // §4.8 and §4.1, written out: IDs, display names and value names
  const char* byteIds[24] = {"lfo_rate", "lfo_delay", "vco_lfo", "vco_env", "pwm", "xmod", "vco2_range", "vco2_fine",
                             "mix", "hpf", "vcf_freq", "vcf_res", "vcf_env", "vcf_lfo", "vcf_kf", "vca_level",
                             "env1_a", "env1_d", "env1_s", "env1_r", "env2_a", "env2_d", "env2_s", "env2_r"};
  const char* byteNames[24] = {"LFO rate", "LFO delay time", "VCO LFO mod", "VCO ENV mod", "Pulse width mod",
                               "Cross mod", "VCO-2 range", "VCO-2 fine tune", "Source mix", "HPF cutoff",
                               "VCF cutoff", "VCF resonance", "VCF ENV mod", "VCF LFO mod", "VCF key follow",
                               "VCA level", "ENV-1 attack", "ENV-1 decay", "ENV-1 sustain", "ENV-1 release",
                               "ENV-2 attack", "ENV-2 decay", "ENV-2 sustain", "ENV-2 release"};
  const char* swIds[14] = {"lfo_wave", "mod_dest", "pwm_mode", "vco1_range", "vco1_wave", "sync", "vco2_mode",
                           "vco2_wave", "vcf_slope", "vcf_env_sel", "vca_lfo", "env1_kf", "env1_pol", "env2_kf"};
  const char* swNames[14] = {"LFO waveform", "Frequency mod destination", "PWM mode", "VCO-1 range", "VCO-1 waveform",
                             "Sync", "VCO-2 mode", "VCO-2 waveform", "VCF slope", "VCF envelope select",
                             "VCA LFO mod", "ENV-1 key follow", "ENV-1 polarity", "ENV-2 key follow"};
  const char* swChoices[14] = {"SINE,SAW,SQUARE,RANDOM", "VCO-1,BOTH,VCO-2", "LFO,MANUAL,ENV-1", "16',8',4',2'",
                               "TRIANGLE,SAW,PULSE,SQUARE", "OFF,ON", "NORMAL,LOW FREQ", "SINE,SAW,PULSE,NOISE",
                               "-12 dB,-24 dB", "ENV-1,ENV-2", "0,1,2,3", "OFF,ON", "NORMAL,INVERTED", "OFF,ON"};
  int i = 0;
  for (const char* prefix : {"u_", "l_"}) {
    const juce::String label = juce::String(prefix) == "u_" ? "Upper " : "Lower ";
    for (int b = 0; b < 24; ++b, ++i) {
      auto* ip = dynamic_cast<juce::AudioParameterInt*>(all[i]);
      REQUIRE(ip);
      CHECK(ip->getParameterID() == juce::String(prefix) + byteIds[b]);
      CHECK(ip->getRange().getStart() == 0);
      CHECK(ip->getRange().getEnd() == 255);
      CHECK(ip->getName(100) == label + byteNames[b]);
    }
    for (int s = 0; s < 14; ++s, ++i) {
      auto* cp = dynamic_cast<juce::AudioParameterChoice*>(all[i]);
      REQUIRE(cp);
      CHECK(cp->getParameterID() == juce::String(prefix) + swIds[s]);
      CHECK(cp->getName(100) == label + swNames[s]);
      CHECK(cp->choices.joinIntoString(",") == swChoices[s]);
    }
  }
  struct Perf {
    const char *id, *name, *choices;  // choices nullptr: AudioParameterInt 0-255
  };
  const Perf perf[22] = {{"f_key_mode", "Key mode", "DUAL,SPLIT,WHOLE"},
                         {"f_assign", "Assign mode", "SOLO,UNISON,POLY 1,POLY 2"},
                         {"f_hold_lower", "Hold Lower", "OFF,ON"},
                         {"f_hold_upper", "Hold Upper", "OFF,ON"},
                         {"f_arp_mode", "Arpeggio mode", "OFF,UP,DOWN,U&D,RANDOM"},
                         {"f_arp_range", "Arpeggio range", "1,2,3,4"},
                         {"f_arp_rate", "Arpeggio rate", nullptr},
                         {"f_arp_clock", "Arpeggio clock", "INT,EXT"},
                         {"f_porta_time", "Portamento time", nullptr},
                         {"f_porta_mode", "Portamento mode", "UPPER ONLY,OFF,ON"},
                         {"f_bend_vco", "Bend VCO sensitivity", nullptr},
                         {"f_bend_vcf", "Bend VCF sensitivity", nullptr},
                         {"f_bend_vco1_sw", "Bend VCO-1 switch", "OFF,ON"},
                         {"f_bend_vco2_sw", "Bend VCO-2 switch", "OFF,ON"},
                         {"f_bend_vcf_sw", "Bend VCF switch", "OFF,ON"},
                         {"f_mod_vco", "LFO mod VCO sensitivity", nullptr},
                         {"f_mod_vcf", "LFO mod VCF sensitivity", nullptr},
                         {"f_mod_vco_sw", "LFO mod VCO switch", "OFF,ON"},
                         {"f_mod_vcf_sw", "LFO mod VCF switch", "OFF,ON"},
                         {"f_mod_rise", "LFO mod rise time", nullptr},
                         {"f_balance", "Balance", nullptr},
                         {"f_tune", "Master tune", nullptr}};
  for (int k = 0; k < 22; ++k, ++i) {
    auto* rp = dynamic_cast<juce::RangedAudioParameter*>(all[i]);
    REQUIRE(rp);
    INFO(perf[k].id);
    CHECK(rp->getParameterID() == perf[k].id);
    CHECK(rp->getName(100) == perf[k].name);
    CHECK(dynamic_cast<juce::AudioParameterBool*>(rp) == nullptr);
    if (perf[k].choices) {
      auto* cp = dynamic_cast<juce::AudioParameterChoice*>(rp);
      REQUIRE(cp);
      CHECK(cp->choices.joinIntoString(",") == perf[k].choices);
    } else {
      auto* ip = dynamic_cast<juce::AudioParameterInt*>(rp);
      REQUIRE(ip);
      CHECK(ip->getRange().getStart() == 0);
      CHECK(ip->getRange().getEnd() == 255);
    }
  }
  // 64 programs named after the slots; a rename updates the program name
  CHECK(p.getNumPrograms() == 64);
  const Snapshot s = snap(p);
  for (int k = 0; k < 64; ++k) CHECK(p.getProgramName(k) == juce::String(s.model.bank.slots[k].name.c));
  post(p, perfCmd(PerfId::MemProtect, 0));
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
    // the nine performance Int parameters: balance and master tune as R-P4, the other seven on the
    // 0.0-10.0 scale
    const std::pair<int, Ctl> perfInts[] = {{6, Ctl::ArpRate}, {8, Ctl::Porta},   {10, Ctl::BendVco}, {11, Ctl::BendVcf},
                                            {15, Ctl::ModVco}, {16, Ctl::ModVcf}, {19, Ctl::ModRise}};
    for (const auto& [k, ctl] : perfInts) {
      auto* ip = dynamic_cast<juce::AudioParameterInt*>(all[76 + k]);
      REQUIRE(ip);
      CHECK(hostText(ip, byte) == juce::String(valueText(ctl, byte)));
    }
    CHECK(hostText(dynamic_cast<juce::AudioParameterInt*>(all[76 + 20]), byte) == juce::String(valueText(Ctl::Balance, byte)));
    CHECK(hostText(dynamic_cast<juce::AudioParameterInt*>(all[76 + 21]), byte) == juce::String(valueText(Ctl::Tune, byte)));
  }
  auto* arpRate = dynamic_cast<juce::AudioParameterInt*>(all[76 + 6]);
  CHECK(hostText(arpRate, 0) == "0.0");
  CHECK(hostText(arpRate, 128) == "5.0");
  CHECK(hostText(arpRate, 255) == "10.0");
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
      // paced by a busy-wait, as an audio thread stays awake: a sleep lets the core idle down and
      // makes the next block's render look slower than it is
      const double t = nowMs();
      while (nowMs() - t < 0.5) {
      }
    }
  });
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  juce::MemoryBlock state;
  a.p.getStateInformation(state);  // during playback
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  run = false;
  audio.join();
  // every render() under 50 % of its block's real-time duration; reported only on CI's macOS
  // runner, whose virtual CPU inflates even thread time 3-14x (#142, D-122)
  const double worstLoad = a.p.worstRenderLoad();
  const char* reportOnly = std::getenv("VSX8_RENDER_LOAD_REPORT_ONLY");
  if (reportOnly != nullptr && std::string(reportOnly) == "1")
    WARN("AC-PL3 worst render load " << worstLoad << " (report only on this runner)");
  else
    CHECK(worstLoad < 0.5);
  Prepared b;
  b.p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
  play(b.p, 4);
  juce::MemoryBlock again;
  b.p.getStateInformation(again);
  // compared outside CHECK, here and below: with -s, Catch2 prints a MemoryBlock's raw bytes, and its
  // line wrapping can throw std::length_error on a byte 0xFF
  const bool sameState = again == state;
  CHECK(sameState);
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
  struct Result {
    Patch patch;
    int events = 0;     // parameter-changed notifications the plugin sent to the host
    int hostOwn = 0;    // host path: the host's own setValueNotifyingHost calls
    int posted = 0;     // host path: host writes that reached the core
    int changes = 0;
  };
  auto run = [&](int path) {
    auto x = std::make_unique<Prepared>();
    Processor& p = x->p;
    play(p, 4);
    p.pumpEvents();
    Result r;
    int notified = 0;
    struct L : juce::AudioProcessorListener {
      int* n;
      void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override { ++*n; }
      void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    } listener;
    listener.n = &notified;
    static_cast<juce::AudioProcessor&>(p).addListener(&listener);
    const Patch before = snap(p).model.half[kUpper].patch;
    for (const Write& w : writes) {
      const uint8_t old = w.field < 24 ? before.b[w.field] : before.w[w.field - 24];
      if (old != w.value) ++r.changes;
      if (path == 0) {
        post(p, field(w.field, w.value));
      } else if (path == 1) {
        juce::MidiBuffer m;
        m.addEvent(juce::MidiMessage::controllerEvent(1, ccOf[w.field], w.cc), 0);
        play(p, 1, &m);
      } else {
        auto* param = p.params()[static_cast<size_t>(w.field)];
        param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(w.value)));
      }
    }
    if (path == 2) {
      r.hostOwn = notified;
      notified = 0;
    }
    play(p, 8);
    p.pumpEvents();
    static_cast<juce::AudioProcessor&>(p).removeListener(&listener);
    r.patch = snap(p).model.half[kUpper].patch;
    r.events = notified;
    r.posted = p.hostWritesPosted();
    return r;
  };
  const Result panel = run(0), cc = run(1), host = run(2);
  CHECK(panel.patch == cc.patch);
  CHECK(panel.patch == host.patch);
  for (const Write& w : writes) CHECK((w.field < 24 ? panel.patch.b[w.field] : panel.patch.w[w.field - 24]) == w.value);
  CHECK(panel.changes > 0);
  CHECK(panel.events == panel.changes);  // one parameter-changed event per actual change
  CHECK(cc.events == cc.changes);
  // the host path: each actual change reaches the core once, unchanged writes not at all, and the
  // plugin sends nothing back on top of the host's own writes
  CHECK(host.hostOwn == static_cast<int>(writes.size()));
  CHECK(host.posted == host.changes);
  CHECK(host.events == 0);
}

TEST_CASE("AC-S2.1 external changes leave the panel state alone", "[plugin][S2]") {
  Prepared x;
  Processor& p = x.p;
  play(p, 4);
  // SPLIT, panel LOWER, the Lower half Manual, split learn
  post(p, button(BTN_KEY_SPLIT));
  post(p, button(BTN_PANEL_LOWER));
  post(p, button(BTN_MANUAL));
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
    CHECK(before.model.perf.keyMode == KM_SPLIT);
    CHECK(before.model.perf.panelMode == PM_LOWER);
    auto* hostParam = p.params()[38 + B_VCF_FREQ];  // l_vcf_freq
    hostParam->setValueNotifyingHost(hostParam->convertTo0to1(before.model.half[kLower].patch.b[B_VCF_FREQ] == 33 ? 34.0f : 33.0f));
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
    return after;
  };
  check("split learn, Lower Manual", [] {}, [](const Snapshot& s) {
    CHECK(s.splitLearn);
    CHECK(s.model.half[kLower].manual);
  });
  // the Lower half Manual with WRITE armed; the program change leaves WRITE armed
  const Snapshot afterWrite = check(
      "Lower Manual, WRITE armed", [&] { post(p, button(BTN_MANUAL)); post(p, button(BTN_WRITE)); },
      [](const Snapshot& s) {
        CHECK(s.writeArmed);
        CHECK(s.model.half[kLower].manual);
      });
  CHECK(afterWrite.writeArmed);
  check("pending digit", [&] { post(p, button(BTN_PATCH3)); }, [](const Snapshot& s) { CHECK(s.pendingDigit == 3); });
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
  const double t0 = nowMs();
  while (nowMs() - t0 < 2100.0) {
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
  REQUIRE(first.count(76));
  CHECK(first.at(76) == 1);  // f_key_mode
  CHECK(changed > 0);
  CHECK(static_cast<int>(first.size()) == changed + 1);  // nothing that did not change
}

namespace {
// AC-S3.4 without audio: a slot selected, a slider moved, WRITE completed; display, slider and LEDs
// within 100 ms, and `ok` clears after 2 s.
void checkWithoutAudio(Processor& p) {
  post(p, perfCmd(PerfId::MemProtect, 0));
  auto t0 = nowMs();
  post(p, button(BTN_PATCH1));
  post(p, button(BTN_PATCH5));
  CHECK(waitFor(p, [&] { return display(snap(p)) == "__15"; }, 100));
  CHECK(nowMs() - t0 < 160);
  post(p, field(B_VCF_RES, 77));
  CHECK(waitFor(p, [&] { return snap(p).model.half[kUpper].patch.b[B_VCF_RES] == 77; }, 100));
  post(p, button(BTN_WRITE));
  CHECK(waitFor(p, [&] { return snap(p).view.led[LED_WRITE]; }, 100));
  post(p, button(BTN_PATCH1));
  t0 = nowMs();
  post(p, button(BTN_PATCH5));
  CHECK(waitFor(p, [&] { return display(snap(p)) == "__ok"; }, 100));
  CHECK(!snap(p).view.led[LED_WRITE]);
  // `ok` stays for 2 s, then the slot number returns (the margin allows for a busy machine delaying
  // the engine thread, which then catches up)
  CHECK(!waitFor(p, [&] { return display(snap(p)) != "__ok"; }, static_cast<int>(1700.0 - (nowMs() - t0))));
  CHECK(waitFor(p, [&] { return display(snap(p)) == "__15"; }, static_cast<int>(2500.0 - (nowMs() - t0))));
  CHECK(nowMs() - t0 >= 1700.0);
}
}  // namespace

TEST_CASE("AC-S3.4 plugin: no processBlock; state calls; one render thread", "[plugin][S3]") {
  Prepared x;
  Processor& p = x.p;
  // the host never calls processBlock: the engine thread renders at real-time pace
  checkWithoutAudio(p);
  // setStateInformation followed at once by getStateInformation returns the state that was set
  Prepared other;
  post(other.p, button(BTN_PRESET_E));
  play(other.p, 4);
  juce::MemoryBlock set;
  other.p.getStateInformation(set);
  p.setStateInformation(set.getData(), static_cast<int>(set.getSize()));
  juce::MemoryBlock got;
  p.getStateInformation(got);
  const bool sameState = got == set;
  CHECK(sameState);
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

TEST_CASE("AC-S3.4 handover: blocks after a pause all render, with their MIDI offsets; the engine thread stops", "[plugin][S3]") {
  // §9.4 "When audio callbacks resume they take over" and F-1 "MIDI and notes work": after more than
  // 50 ms without processBlock the engine thread renders; blocks then arriving (back to back as in
  // an offline bounce, or paced as from a device) wait for its current short render() call and are
  // all rendered, and the engine thread renders no more. 96 kHz: about 8 engine calls per wake.
  int caught = 0;
  for (int trial = 0; trial < 30; ++trial) {
    const bool paced = trial % 2 == 1;
    INFO("trial " << trial << (paced ? " paced" : " back to back"));
    Processor p;
    p.prepareToPlay(96000.0, 256);
    juce::AudioBuffer<float> buf(2, 256);
    juce::MidiBuffer none;
    for (int i = 0; i < 4; ++i) p.processBlock(buf, none);
    const uint64_t samples0 = snap(p).samples;  // published at the end of a 256-sample block
    const long long fallback0 = p.fallbackSamples();
    std::this_thread::sleep_for(std::chrono::microseconds(60000 + (trial * 371) % 15000));
    {  // arrive while the engine thread is inside render()
      const double t0 = nowMs();
      while (p.rendersInProgress() == 0 && nowMs() - t0 < 200.0) std::this_thread::yield();
      if (p.rendersInProgress() > 0) ++caught;
    }
    const int before = p.renderCalls();
    juce::MidiBuffer on;
    on.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 100);
    buf.clear();
    const long long fallbackAtArrival = p.fallbackSamples();
    p.processBlock(buf, on);
    // while the first block waited, the engine thread finished the call under way and at most one
    // it had already decided on: it does not go on with the rest of its debt
    CHECK(p.fallbackSamples() - fallbackAtArrival <= 128);
    CHECK(p.renderCalls() == before + 1);                       // rendered, not skipped
    CHECK(buf.getMagnitude(0, 0, 100) < 1e-6f);                 // silent before the note's offset
    CHECK(buf.getMagnitude(0, 100, 156) > 0.0f);                // sounding from it
    const long long fallbackAtResume = p.fallbackSamples();
    CHECK(fallbackAtResume > fallback0);  // the engine thread rendered during the pause
    float peak = 0.0f;
    // A pause between paced blocks that a busy machine stretched past 50 ms after a block's end is a
    // new stop of audio, in which the engine thread renders at real-time pace again (measured as in
    // the long-block test below); on time, it renders nothing more.
    double allowed = 64.0, covered = p.audioCoveredUntilMs();
    for (int i = 0; i < 40; ++i) {
      if (paced && i > 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
      buf.clear();
      p.processBlock(buf, none);
      peak = std::max(peak, buf.getMagnitude(0, 256));
      const double gapMs = p.audioCoveredUntilMs() - 1000.0 * 256 / 96000.0 - covered;
      covered = p.audioCoveredUntilMs();
      if (gapMs > 50.0) allowed += (gapMs - 50.0) * 96.0 + 64.0;
    }
    CHECK(p.renderCalls() == before + 41);
    CHECK(peak > 0.001f);
    CHECK(p.maxConcurrentRenders() == 1);
    // the engine thread stopped when audio arrived (at most one call already under way when the
    // first block came) and rendered in calls of at most 64 samples; the engine's time advanced
    // by exactly what both threads rendered
    CHECK(static_cast<double>(p.fallbackSamples() - fallbackAtResume) <= allowed);
    CHECK(p.maxFallbackChunk() <= 64);
    CHECK(snap(p).samples - samples0 == static_cast<uint64_t>(p.fallbackSamples() - fallback0) + 41u * 256u);
  }
  CHECK(caught >= 10);
}

TEST_CASE("AC-S3.4 audio running with host blocks longer than 50 ms: the engine thread stays out", "[plugin][S3]") {
  // §9.4 "while audio runs, that is the audio thread"; R-E1: results do not depend on block size.
  // The processor counts "no audio for 50 ms" from the end of the time a block covers: a host
  // calling on time never lets the engine thread in. This test paces its blocks with sleeps, which a
  // busy machine (CI's virtual machines) can overshoot by more than 50 ms; such a gap is a real
  // stop of audio, in which the engine thread is meant to render at real-time pace from 50 ms after
  // the covered time. So each gap is measured where the processor measures it (the start of each
  // processBlock, from audioCoveredUntilMs) and the engine thread may render no more than the time
  // past those 50 ms: nothing at all when the host was on time.
  for (int n : {4096, 8192}) {
    INFO("block " << n);
    const double rate = 48000.0;
    const double periodMs = 1000.0 * n / rate;
    Processor p;
    p.prepareToPlay(rate, n);
    juce::AudioBuffer<float> buf(2, n);
    juce::MidiBuffer none;
    const auto period = std::chrono::microseconds(static_cast<long long>(1e6 * n / rate));
    p.processBlock(buf, none);
    const uint64_t samples0 = snap(p).samples;
    const long long fallback0 = p.fallbackSamples();
    double covered = p.audioCoveredUntilMs();
    auto next = std::chrono::steady_clock::now();
    const int blocks = n == 4096 ? 14 : 8;
    double allowed = 64.0;  // a call under way when the first block came
    double worstGapMs = 0.0, worstOversleepMs = 0.0, worstBlockMs = 0.0;
    for (int i = 0; i < blocks; ++i) {
      next += period;
      std::this_thread::sleep_until(next);  // real-time pace
      worstOversleepMs = std::max(worstOversleepMs,
                                  std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - next).count());
      const double t = nowMs();
      p.processBlock(buf, none);
      worstBlockMs = std::max(worstBlockMs, nowMs() - t);
      const double start = p.audioCoveredUntilMs() - periodMs;  // when this block began
      const double gapMs = start - covered;                     // past the previous block's end
      covered = p.audioCoveredUntilMs();
      worstGapMs = std::max(worstGapMs, gapMs);
      if (gapMs > 50.0) allowed += (gapMs - 50.0) * rate / 1000.0 + 64.0;  // a stop: real-time pace
    }
    const long long fallback = p.fallbackSamples() - fallback0;
    INFO("longest gap after a block's end " << worstGapMs << " ms; longest oversleep " << worstOversleepMs
                                             << " ms; longest processBlock " << worstBlockMs << " ms");
    INFO("the engine thread rendered " << fallback << " samples, at most " << allowed << " allowed");
    if (worstGapMs > 50.0)
      WARN("block " << n << ": a gap of " << worstGapMs << " ms after a block's end (oversleep up to "
                    << worstOversleepMs << " ms): the engine thread rendered " << fallback << " samples");
    CHECK(static_cast<double>(fallback) <= allowed);
    // the engine's time advanced by exactly what both threads rendered
    CHECK(snap(p).samples - samples0 ==
          static_cast<uint64_t>(blocks) * static_cast<uint64_t>(n) + static_cast<uint64_t>(fallback));
  }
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

TEST_CASE("AC-F1.1 standalone: saved state, first render, computune, a corrupt state.bin", "[plugin][F1]") {
  StandaloneEnv env;
  {
    // a saved state: Upper slot 5, SPLIT; the processor's destruction on quit saves it
    Processor p;
    REQUIRE(p.isStandalone());
    post(p, perfCmd(PerfId::KeyMode, KM_SPLIT));
    Command s;
    s.type = CmdType::SelectSlot;
    s.a = kUpper;
    s.b = 4;
    post(p, s);
    REQUIRE(waitFor(p, [&] { const Snapshot t = snap(p); return t.model.half[kUpper].slot == 4 && t.model.perf.keyMode == KM_SPLIT; }, 500));
  }
  REQUIRE(env.file("state.bin").existsAsFile());
  {
    Processor p;
    // the constructor loaded state.bin, before any render
    juce::MemoryBlock st;
    p.getStateInformation(st);
    StateBlob blob;
    blob.size = static_cast<uint32_t>(st.getSize());
    std::memcpy(blob.data, st.getData(), st.getSize());
    Model m;
    REQUIRE(deserializeState(blob, Model{}, Model{}, m) == StateLoad::Ok);
    CHECK(m.half[kUpper].slot == 4);
    CHECK(m.perf.keyMode == KM_SPLIT);
    // computune has run (prepare() runs its two passes, F-1)
    CHECK(snap(p).tunePasses >= 2);
    // a MIDI note in the first host block sounds
    p.prepareToPlay(48000.0, 256);
    juce::MidiBuffer on;
    on.addEvent(juce::MidiMessage::noteOn(1, 72, (juce::uint8)100), 0);
    CHECK(peakOf(p, 20, &on) > 0.001f);
    CHECK(snap(p).tunePasses >= 4);  // and again in prepareToPlay's prepare()
    // the saved state is shown
    CHECK(waitFor(p, [&] { const Snapshot t = snap(p); return t.model.half[kUpper].slot == 4 && t.model.perf.keyMode == KM_SPLIT; }, 200));
    CHECK(snap(p).model.keyboardPlay == 1);  // computer keyboard play: on in the standalone (§4.5)
    // the standalone ignores the host-side state JUCE's wrapper would restore (R-D2)
    Command s;
    s.type = CmdType::SelectSlot;
    s.a = kUpper;
    s.b = 9;
    post(p, s);
    play(p, 4);
    p.setStateInformation(st.getData(), static_cast<int>(st.getSize()));
    play(p, 4);
    CHECK(snap(p).model.half[kUpper].slot == 9);
  }
  {
    // corrupt: rE, state.bad exists
    env.file("state.bin").replaceWithText("not a state");
    Processor p;
    CHECK(waitFor(p, [&] { return display(snap(p)) == "__rE"; }, 300));
    CHECK(env.file("state.bad").existsAsFile());
    CHECK(!env.file("state.bin").existsAsFile());
    CHECK(snap(p).model.half[kUpper].slot != 9);  // first-run state
  }
}

TEST_CASE("AC-F15.1 standalone: saved 1 s after a change, every 5 s, on quit; a failed write", "[plugin][F15]") {
  StandaloneEnv env;
  const juce::File stateFile = env.file("state.bin");
  auto contents = [&] {
    juce::MemoryBlock d;
    stateFile.loadFileAsData(d);
    return d;
  };
  {
    Processor p;
    p.prepareToPlay(48000.0, 256);
    dispatchUntil([] { return false; }, 100);  // the save timer runs
    // a slider edit and a WRITE to 34: saved 1 s after the last change
    post(p, perfCmd(PerfId::MemProtect, 0));
    post(p, field(B_VCF_RES, 88));
    for (int b : {BTN_WRITE, BTN_PATCH3, BTN_PATCH4}) post(p, button(b));
    const double t0 = nowMs();
    REQUIRE(dispatchUntil([&] { return stateFile.existsAsFile(); }, 3000));
    const double savedAfter = nowMs() - t0;
    CHECK(savedAfter >= 900.0);
    CHECK(savedAfter < 1600.0);
    Model m = readState(stateFile);
    CHECK(m.half[kUpper].patch.b[B_VCF_RES] == 88);    // the slider edit
    CHECK(m.bank.slots[19].patch.b[B_VCF_RES] == 88);  // the WRITE to 34
    CHECK(m.half[kUpper].slot == 19);
    CHECK(env.file("bank.vsx8bank").loadFileAsString().toStdString() == writeBankFile(m.bank));
    // continuous changes (every 100 ms): saved at least every 5 s
    juce::MemoryBlock last = contents();
    const double first = nowMs();
    double savedAt = -1.0;
    for (int k = 0; savedAt < 0.0 && nowMs() - first < 7000.0; ++k) {
      post(p, field(B_VCF_RES, 20 + k % 60));
      const double tk = nowMs();
      while (savedAt < 0.0 && nowMs() - tk < 100.0) {
        juce::MessageManager::getInstance()->runDispatchLoopUntil(2);
        if (contents() != last) savedAt = nowMs() - first;
      }
    }
    CHECK(savedAt >= 4500.0);
    CHECK(savedAt <= 6000.0);
    // a slider edit and a WRITE to 35, then quit within 1 s: the final save on destruction
    const double edited = nowMs();
    post(p, field(B_VCF_RES, 99));
    for (int b : {BTN_WRITE, BTN_PATCH3, BTN_PATCH5}) post(p, button(b));
    dispatchUntil([&] { return snap(p).model.half[kUpper].slot == 20; }, 300);
    CHECK(nowMs() - edited < 1000.0);  // before the 1 s timer save
  }
  const Model m = readState(stateFile);
  CHECK(m.half[kUpper].patch.b[B_VCF_RES] == 99);    // the slider edit
  CHECK(m.bank.slots[20].patch.b[B_VCF_RES] == 99);  // the WRITE to 35
  CHECK(m.half[kUpper].slot == 20);
  CHECK(m.bank.slots[19].patch.b[B_VCF_RES] == 88);
  CHECK(env.file("bank.vsx8bank").loadFileAsString().toStdString() == writeBankFile(m.bank));
  // a failed write leaves the previous state.bin intact and shows the status line
  const juce::MemoryBlock before = contents();
  // the temporary file cannot be written: a directory of that name, not empty (JUCE's Linux file
  // move removes an empty directory in the way and copies the file there instead)
  REQUIRE(env.file("state.bin.tmp").getChildFile("keep").create());
  {
    Processor p;
    dispatchUntil([] { return false; }, 100);
    post(p, field(B_VCF_RES, 11));
    CHECK(dispatchUntil([&] { return p.store()->status().startsWith("Could not save state: "); }, 2000));
    const bool intact = contents() == before;
    CHECK(intact);
  }
  const bool intactAfterQuit = contents() == before;
  CHECK(intactAfterQuit);  // the final save failed as well
}

TEST_CASE("AC-F15.1 standalone: a change straight after start is saved", "[plugin][F15]") {
  // no dispatch before the change: it may reach the engine before the save timer's first tick,
  // which must not take it as the saved state (D-121)
  StandaloneEnv env;
  const juce::File stateFile = env.file("state.bin");
  Processor p;
  post(p, field(B_VCF_RES, 77));
  const double t0 = nowMs();
  REQUIRE(dispatchUntil([&] { return stateFile.existsAsFile(); }, 3000));  // before the save on quit
  CHECK(nowMs() - t0 < 1600.0);
  CHECK(readState(stateFile).half[kUpper].patch.b[B_VCF_RES] == 77);
}

TEST_CASE("AC-S3.4 standalone: the audio device closed", "[plugin][S3]") {
  StandaloneEnv env;
  Processor p;  // no device: neither prepareToPlay nor processBlock is called
  checkWithoutAudio(p);
  CHECK(p.renderCalls() == 0);
  CHECK(p.maxConcurrentRenders() == 1);
}

TEST_CASE("AC-K2.2 plugin: computer keyboard play is off at first open; M turns it on", "[plugin][K2]") {
  NoWebView noWeb;
  Prepared x;
  Processor& p = x.p;
  CHECK(snap(p).model.keyboardPlay == 0);
  {
    auto e = openEditor(p);
    CHECK(snap(p).model.keyboardPlay == 0);
    // M: the UI sends the setting (ui/src/keyboard.ts)
    e->handleForTest("{\"id\":1,\"msg\":{\"t\":\"setting\",\"id\":\"keyboardPlay\",\"v\":1}}");
    CHECK(waitFor(p, [&] { return snap(p).model.keyboardPlay == 1; }, 300));
  }
  StandaloneEnv env;
  Processor standalone;
  CHECK(snap(standalone).model.keyboardPlay == 1);
}

TEST_CASE("R-S3 (AC-S3.1) a drag's end gesture reaches the host after its last value", "[plugin][S3]") {
  NoWebView noWeb;
  Prepared x;
  Processor& p = x.p;
  auto e = openEditor(p);
  struct L : juce::AudioProcessorListener {
    Processor* p = nullptr;
    std::vector<std::string> log;
    int valueAtEnd = -1;
    void audioProcessorParameterChanged(juce::AudioProcessor*, int i, float) override { log.push_back("value " + std::to_string(i)); }
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int i) override { log.push_back("begin " + std::to_string(i)); }
    void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int i) override {
      log.push_back("end " + std::to_string(i));
      valueAtEnd = valueOf(*p->params()[static_cast<size_t>(i)]);
    }
  } l;
  l.p = &p;
  static_cast<juce::AudioProcessor&>(p).addListener(&l);
  // u_vcf_freq (panel mode UPPER): begin, two values, end, sent at once as a fast drag does
  e->handleForTest("{\"id\":1,\"msg\":{\"t\":\"gesture\",\"f\":10,\"on\":true}}");
  e->handleForTest("{\"id\":2,\"msg\":{\"t\":\"field\",\"f\":10,\"v\":40}}");
  e->handleForTest("{\"id\":3,\"msg\":{\"t\":\"field\",\"f\":10,\"v\":41}}");
  e->handleForTest("{\"id\":4,\"msg\":{\"t\":\"gesture\",\"f\":10,\"on\":false}}");
  CHECK(dispatchUntil([&] { return !l.log.empty() && l.log.back() == "end 10"; }, 500));
  static_cast<juce::AudioProcessor&>(p).removeListener(&l);
  std::string all;
  for (const auto& s : l.log) all += s + "; ";
  INFO(all);
  REQUIRE(l.log.size() >= 3);
  CHECK(l.log.front() == "begin 10");
  CHECK(l.log[l.log.size() - 2] == "value 10");
  CHECK(l.valueAtEnd == 41);
}

TEST_CASE("§4.5 Zoom: the editor opens at Fit, at its last size, or at the saved percentage", "[plugin][zoom]") {
  NoWebView noWeb;
  Prepared x;
  Processor& p = x.p;
  int fit = 910;
  {
    auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const auto area = d ? d->userBounds.toNearestInt() : juce::Rectangle<int>(0, 0, 1820, 650);
    for (int pct = 100; pct >= 50; pct -= 10)
      if (1820 * pct / 100 <= area.getWidth() && 650 * pct / 100 <= area.getHeight() - 40) {
        fit = 1820 * pct / 100;
        break;
      }
  }
  {
    auto e = openEditor(p);
    CHECK(e->getWidth() == fit);
    CHECK(e->getHeight() == fit * 650 / 1820);
  }
  CHECK(p.lastEditorWidth == fit);
  p.lastEditorWidth = 1456;  // the window was resized to 80 %: it reopens there
  {
    auto e = openEditor(p);
    CHECK(e->getWidth() == 1456);
    CHECK(e->getHeight() == 520);
  }
  Command c;
  c.type = CmdType::Setting;
  c.a = static_cast<int>(SettingId::Zoom);
  c.c = 70;
  post(p, c);
  REQUIRE(waitFor(p, [&] { return snap(p).model.zoom == 70; }, 300));
  p.lastEditorWidth = 0;  // a new instance with zoom 70 % in its state
  {
    auto e = openEditor(p);
    CHECK(e->getWidth() == 1274);
    CHECK(e->getHeight() == 455);
  }
}

TEST_CASE("§5.7 desktop without a web view: the fallback label; the engine keeps working", "[plugin][fallback]") {
  Prepared x;
  Processor& p = x.p;
#if JUCE_MAC
  {
    auto e = openEditor(p);
    CHECK(e->usesWebView());  // macOS always has WKWebView
  }
#endif
  NoWebView noWeb;
  auto e = openEditor(p);
  CHECK(!e->usesWebView());
  juce::String text;
  for (auto* c : e->getChildren())
    if (auto* label = dynamic_cast<juce::Label*>(c)) text = label->getText();
  CHECK(text == "VSX-8 needs Microsoft Edge WebView2 / WebKitGTK to show its panel.");
  juce::MidiBuffer on;
  on.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
  CHECK(peakOf(p, 20, &on) > 0.001f);
}

TEST_CASE("§14 standalone window: JUCE's Options menu is not shown (KICKOFF: no extra controls)", "[plugin][standalone]") {
  StandaloneEnv env;
  NoWebView noWeb;
  juce::StandaloneFilterWindow window("VSX-8", juce::Colours::black, nullptr, false);
  REQUIRE(dynamic_cast<Processor*>(window.getAudioProcessor()));
  int buttons = 0;
  for (auto* c : window.getChildren())
    if (auto* b = dynamic_cast<juce::TextButton*>(c))
      if (b->getButtonText() == "Options") {
        ++buttons;
        CHECK(!b->isVisible());
      }
  CHECK(buttons == 1);
  window.pluginHolder->stopPlaying();
}

TEST_CASE("§5.5 / AC-F13.1 a rename with non-ASCII text through the editor bridge", "[plugin][F13]") {
  NoWebView noWeb;
  Prepared x;
  Processor& p = x.p;
  auto e = openEditor(p);
  e->handleForTest("{\"id\":1,\"msg\":{\"t\":\"perf\",\"id\":\"memProtect\",\"v\":0,\"panel\":false}}");
  REQUIRE(waitFor(p, [&] { return snap(p).model.perf.memProtect == 0; }, 300));
  auto nameOf = [&](int slot) { return std::string(snap(p).model.bank.slots[slot].name.c); };
  // JUCE's Linux web view passes the page's message on through `juce::var (const char*)`: its bytes
  // become Latin-1 characters. The page therefore sends JSON with \u escapes only
  // (ui/src/desktop/host.svelte.ts asciiJson), which arrives unchanged.
  auto throughLinuxTransport = [](const std::string& utf8) {
    juce::String s;
    for (const char c : utf8) s += juce::String::charToString(static_cast<juce::juce_wchar>(static_cast<unsigned char>(c)));
    return s;
  };
  const std::string escaped = "{\"id\":2,\"msg\":{\"t\":\"rename\",\"slot\":3,\"name\":\"ABCDEFGHIJ\\u00e9XYZ\",\"req\":7}}";
  REQUIRE(throughLinuxTransport(escaped) == juce::String(escaped));
  e->handleForTest(throughLinuxTransport(escaped));
  waitFor(p, [&] { return nameOf(3) == "ABCDEFGHIJ?X"; }, 300);
  CHECK(nameOf(3) == "ABCDEFGHIJ?X");
  // é alone, and an astral character as a surrogate pair: one "?" each (NFC, then ASCII, §4.4)
  e->handleForTest("{\"id\":3,\"msg\":{\"t\":\"rename\",\"slot\":4,\"name\":\"\\u00e9\",\"req\":8}}");
  waitFor(p, [&] { return nameOf(4) == "?"; }, 300);
  CHECK(nameOf(4) == "?");
  e->handleForTest("{\"id\":4,\"msg\":{\"t\":\"rename\",\"slot\":5,\"name\":\"e\\u0301\\ud83d\\ude00ab\",\"req\":9}}");
  waitFor(p, [&] { return nameOf(5) == "??ab"; }, 300);
  CHECK(nameOf(5) == "??ab");
  // A message that arrives as Unicode text (macOS, Windows) is read as UTF-8 too.
  e->handleForTest(juce::String::fromUTF8("{\"id\":5,\"msg\":{\"t\":\"rename\",\"slot\":6,\"name\":\"ABCDEFGHIJ\xC3\xA9XYZ\",\"req\":10}}"));
  waitFor(p, [&] { return nameOf(6) == "ABCDEFGHIJ?X"; }, 300);
  CHECK(nameOf(6) == "ABCDEFGHIJ?X");
  // The name reaches the page's view and the host's program name as sent by the core.
  CHECK(p.getProgramName(3) == "ABCDEFGHIJ?X");
}

TEST_CASE("§5.5 export: the reply names the file chosen; the dialog's start folder", "[plugin][F13]") {
  const juce::File dir = juce::File::createTempFile("vsx8-export");
  REQUIRE(dir.createDirectory());
  // a chosen name other than the suggested one, with non-ASCII characters
  const juce::File chosen = dir.getChildFile(juce::String::fromUTF8("qa-b\xC3\xA4nk.vsx8bank"));
  const juce::String r = Editor::writeExport(chosen, "{\"bank\":1}");
  const juce::var reply = juce::JSON::parse(r);
  CHECK(static_cast<bool>(reply["ok"]));
  CHECK(reply["name"].toString() == juce::String::fromUTF8("qa-b\xC3\xA4nk.vsx8bank"));
  CHECK(chosen.loadFileAsString() == "{\"bank\":1}");
  // Cancel; a file that cannot be written (its folder is missing): the path
  CHECK(Editor::writeExport(juce::File(), "x") == "{\"ok\":false}");
  const juce::File bad = dir.getChildFile("missing").getChildFile("x.vsx8");
  CHECK(juce::JSON::parse(Editor::writeExport(bad, "x"))["error"].toString() == bad.getFullPathName());
  // Documents when it exists, otherwise the home folder
  CHECK(Editor::exportFolder(dir, juce::File("/")) == dir);
  CHECK(Editor::exportFolder(dir.getChildFile("Documents"), dir) == dir);
  dir.deleteRecursively();
}

namespace {
// One preset message through the editor, as the page sends it; the reply.
juce::var presets(Editor& e, const char* op, std::initializer_list<std::pair<const char*, juce::String>> fields = {},
                  bool replace = false) {
  auto* msg = new juce::DynamicObject;
  juce::var m(msg);
  msg->setProperty("t", "midiPresets");
  msg->setProperty("op", op);
  if (replace) msg->setProperty("replace", true);
  for (const auto& f : fields) msg->setProperty(f.first, f.second);
  const juce::var reply = juce::JSON::parse(e.handleForTest("{\"id\":1,\"msg\":" + juce::JSON::toString(m, true) + "}"));
  return reply["reply"];
}
// The saved presets' names, in the order of the list.
juce::String savedNames(Editor& e) {
  juce::StringArray names;
  const juce::var list = presets(e, "list")["presets"];
  for (const juce::var& p : *list.getArray())
    if (!p["factory"]) names.add(p["name"].toString());
  return names.joinIntoString(",");
}
juce::String filesIn(const juce::File& dir) {
  juce::StringArray names;
  for (const juce::File& f : dir.findChildFiles(juce::File::findFilesAndDirectories, false)) names.add(f.getFileName());
  names.sort(false);
  return names.joinIntoString(",");
}
void sendUi(Editor& e, const std::string& msg) { e.handleForTest("{\"id\":2,\"msg\":" + msg + "}"); }
}  // namespace

TEST_CASE("AC-M5.2 plugin: presets are files shared by the standalone and every instance", "[plugin][M5]") {
  StandaloneEnv env;
  NoWebView noWeb;
  const juce::File midi = env.file("midi");
  {
    Processor p;
    auto e = openEditor(p);
    CHECK(savedNames(*e) == "");
    CHECK(!presets(*e, "list").hasProperty("error"));
    CHECK(!midi.exists());  // the folder is created by the first save
    sendUi(*e, "{\"t\":\"midiClear\",\"control\":\"vcf_freq\"}");
    REQUIRE(waitFor(p, [&] { return snap(p).model.midiMap.control[74] == CTL_NONE; }, 500));
    CHECK(presets(*e, "save", {{"name", "My Oxygen"}})["name"] == "My Oxygen");
    sendUi(*e, "{\"t\":\"midiMapName\",\"name\":\"My Oxygen\"}");
    CHECK(waitFor(p, [&] { return std::string(snap(p).model.midiMap.name) == "My Oxygen"; }, 500));
    CHECK(filesIn(midi) == "My Oxygen.vsx8midi");  // no temporary file left
    CHECK(midi.getChildFile("My Oxygen.vsx8midi").loadFileAsString().toStdString() ==
          writeMidiMapFile(snap(p).model.midiMap));
    CHECK(savedNames(*e) == "My Oxygen");
  }
  // after a restart, in a plugin instance
  juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
  Processor a, b;
  auto ea = openEditor(a), eb = openEditor(b);
  CHECK(savedNames(*ea) == "My Oxygen");
  CHECK(snap(a).model.midiMap.control[74] != CTL_NONE);  // the active map is each state's own
  const juce::var got = presets(*ea, "get", {{"name", "my oxygen"}});
  sendUi(*ea, "{\"t\":\"midiMapLoad\",\"text\":" + jsonQuote(got["text"].toString().toStdString()) + "}");
  CHECK(waitFor(a, [&] { return snap(a).model.midiMap.control[74] == CTL_NONE; }, 500));
  CHECK(std::string(snap(a).model.midiMap.name) == "My Oxygen");
  CHECK(snap(b).model.midiMap.control[74] != CTL_NONE);
  // a second open instance sees every change at its next request
  CHECK(presets(*eb, "rename", {{"name", "My Oxygen"}, {"to", "Stage"}})["name"] == "Stage");
  CHECK(filesIn(midi) == "Stage.vsx8midi");
  CHECK(savedNames(*ea) == "Stage");
  CHECK(presets(*ea, "get", {{"name", "My Oxygen"}})["error"] == "missing");
  CHECK(presets(*ea, "delete", {{"name", "Stage"}})["name"] == "Stage");
  CHECK(savedNames(*eb) == "");
  CHECK(filesIn(midi) == "");
}

TEST_CASE("AC-M5.2 plugin: a name never overwrites another preset's file or leaves the folder", "[plugin][M5]") {
  StandaloneEnv env;
  NoWebView noWeb;
  Processor p;
  auto e = openEditor(p);
  const juce::File midi = env.file("midi");
  auto save = [&](const char* name, bool replace = false) { return presets(*e, "save", {{"name", name}}, replace); };
  // names that differ only in characters a file name cannot have, or where the file system may ignore case
  for (const char* n : {"A/B", "A:B", "a_b", "A_B-2"}) CHECK(save(n)["name"] == n);
  CHECK(filesIn(midi) == "A_B-2-2.vsx8midi,A_B-2.vsx8midi,A_B.vsx8midi,a_b-3.vsx8midi");
  CHECK(savedNames(*e) == "A/B,A:B,a_b,A_B-2");
  for (const char* n : {"A/B", "A:B", "a_b", "A_B-2"}) CHECK(presets(*e, "get", {{"name", n}})["name"] == n);
  CHECK(save("a/b")["error"] == "exists");
  CHECK(save("a/b", true)["name"] == "a/b");  // replaced in its own file
  CHECK(midi.getNumberOfChildFiles(juce::File::findFiles) == 4);
  // another spelling of the own name keeps the file; another name takes a new one
  CHECK(presets(*e, "rename", {{"name", "a/b"}, {"to", "A/b"}})["name"] == "A/b");
  CHECK(presets(*e, "rename", {{"name", "a_b"}, {"to", "A?B"}})["name"] == "A?B");
  CHECK(savedNames(*e) == "A/b,A:B,A?B,A_B-2");
  CHECK(midi.getNumberOfChildFiles(juce::File::findFiles) == 4);
  for (const char* n : {"A/b", "A:B", "A?B", "A_B-2"}) CHECK(presets(*e, "delete", {{"name", n}})["name"] == n);
  CHECK(filesIn(midi) == "");
  // paths and reserved names stay in the folder
  const juce::String outside = filesIn(env.dir);
  for (const char* n : {"../up", "/tmp/x", "~", "..", "C:\\x", "con"}) CHECK(save(n)["name"] == n);
  CHECK(filesIn(midi) == "C__x.vsx8midi,MIDI map-2.vsx8midi,MIDI map.vsx8midi,___up.vsx8midi,_tmp_x.vsx8midi,con_.vsx8midi");
  CHECK(filesIn(env.dir) == outside);
  // damaged files and folders with a preset's file name are left as they are
  REQUIRE(midi.getChildFile("Bad.vsx8midi").replaceWithText("damaged"));
  REQUIRE(midi.getChildFile("Dir.vsx8midi").createDirectory());
  REQUIRE(midi.getChildFile("big.vsx8midi").replaceWithText(juce::String::repeatedString(" ", (1 << 20) + 1)));
  CHECK(!savedNames(*e).containsIgnoreCase("bad"));
  CHECK(!presets(*e, "list").hasProperty("error"));
  CHECK(save("Bad")["name"] == "Bad");
  CHECK(save("Dir")["name"] == "Dir");
  CHECK(midi.getChildFile("Bad.vsx8midi").loadFileAsString() == "damaged");
  CHECK(midi.getChildFile("Dir.vsx8midi").isDirectory());
  CHECK(midi.getChildFile("Bad-2.vsx8midi").existsAsFile());
  CHECK(midi.getChildFile("Dir-2.vsx8midi").existsAsFile());
}

TEST_CASE("AC-M5.2 plugin: import and export against the preset folder", "[plugin][M5]") {
  StandaloneEnv env;
  NoWebView noWeb;
  Processor p;
  auto e = openEditor(p);
  const juce::File midi = env.file("midi");
  auto fileOf = [](int cc) {
    MidiMap m = classicMidiMap();
    CHECK(setMidiMapName(m, "Stage/1"));
    m.control[74] = CTL_NONE;
    m.control[cc] = controlId("vcf_freq");
    return juce::String(writeMidiMapFile(m));
  };
  const juce::String first = fileOf(33), second = fileOf(34);
  REQUIRE(first != second);
  CHECK(presets(*e, "import", {{"text", first}})["name"] == "Stage/1");
  const juce::File stored = midi.getChildFile("Stage_1.vsx8midi");
  CHECK(stored.loadFileAsString() == first);
  CHECK(snap(p).model.midiMap.control[74] != CTL_NONE);  // an import does not load
  CHECK(presets(*e, "import", {{"text", second}})["error"] == "exists");
  CHECK(stored.loadFileAsString() == first);
  CHECK(presets(*e, "import", {{"text", second}, {"name", "Other"}})["name"] == "Other");
  CHECK(presets(*e, "import", {{"text", second}}, true)["name"] == "Stage/1");
  CHECK(stored.loadFileAsString() == second);
  CHECK(presets(*e, "import", {{"text", "damaged"}})["error"] == "malformed");
  CHECK(filesIn(midi) == "Other.vsx8midi,Stage_1.vsx8midi");
  const juce::var out = presets(*e, "export", {{"name", "stage/1"}});
  CHECK(out["file"] == "Stage_1.vsx8midi");
  CHECK(out["text"].toString() == second);
  CHECK(presets(*e, "export")["text"].toString().toStdString() == writeMidiMapFile(snap(p).model.midiMap));
}

TEST_CASE("AC-M5.2 plugin: a folder that cannot be used reports an error, and the active map keeps working", "[plugin][M5]") {
  StandaloneEnv env;
  NoWebView noWeb;
  Processor p;
  auto e = openEditor(p);
  const juce::File midi = env.file("midi");
  REQUIRE(midi.replaceWithText("a file where the folder should be"));
  const juce::var list = presets(*e, "list");
  CHECK(list["error"] == "storage");
  CHECK(list["detail"] == midi.getFullPathName());
  CHECK(list["presets"].size() == 1);  // the factory preset
  CHECK(presets(*e, "save", {{"name", "X"}})["error"] == "storage");
  CHECK(presets(*e, "save", {{"name", "X"}})["detail"] == midi.getFullPathName());
  CHECK(midi.loadFileAsString() == "a file where the folder should be");
  sendUi(*e, "{\"t\":\"midi\",\"bytes\":[176,74,127]}");
  CHECK(waitFor(p, [&] { return snap(p).model.half[kUpper].patch.b[B_VCF_FREQ] == 255; }, 500));
  // a folder that can be read but not written (root may write everywhere)
  REQUIRE(midi.deleteFile());
  CHECK(presets(*e, "save", {{"name", "X"}})["name"] == "X");
  const juce::File x = midi.getChildFile("X.vsx8midi");
  const juce::String before = x.loadFileAsString();
  REQUIRE(midi.setReadOnly(true));
  if (!midi.hasWriteAccess()) {
    CHECK(presets(*e, "save", {{"name", "Y"}})["error"] == "storage");
    CHECK(presets(*e, "save", {{"name", "X"}}, true)["error"] == "storage");
    CHECK(presets(*e, "rename", {{"name", "X"}, {"to", "Y"}})["error"] == "storage");
    CHECK(presets(*e, "delete", {{"name", "X"}})["error"] == "storage");
    CHECK(savedNames(*e) == "X");
    CHECK(x.loadFileAsString() == before);
  } else {
    WARN("the checks of a read-only folder did not run: this user can write to it all the same");
  }
  REQUIRE(midi.setReadOnly(false));
}

TEST_CASE("AC-M5.2 plugin: the file chosen for an import", "[plugin][M5]") {
  const juce::File dir = juce::File::createTempFile("vsx8-import");
  REQUIRE(dir.createDirectory());
  auto read = [](const juce::File& f) { return juce::JSON::parse(Editor::readMidiMap(f)); };
  const juce::File good = dir.getChildFile(juce::String::fromUTF8("Tast\xC3\xA4tur.vsx8midi"));
  const std::string text = writeMidiMapFile(classicMidiMap());
  REQUIRE(good.replaceWithText(juce::String(text)));
  CHECK(read(good)["file"].toString() == good.getFileName());
  CHECK(read(good)["text"].toString().toStdString() == text);
  const char broken[] = {'{', '\0', static_cast<char>(0xFF), static_cast<char>(0xFE)};
  const juce::File bad = dir.getChildFile("bad.vsx8midi");
  REQUIRE(bad.replaceWithData(broken, sizeof broken));
  CHECK(read(bad)["error"] == "malformed");
  REQUIRE(bad.replaceWithText(juce::String(text) + juce::String::repeatedString(" ", 1 << 20)));
  CHECK(read(bad)["error"] == "malformed");
  CHECK(read(dir.getChildFile("missing.vsx8midi"))["error"] == "unreadable");
  CHECK(Editor::readMidiMap(juce::File()) == "null");  // Cancel
  dir.deleteRecursively();
}
