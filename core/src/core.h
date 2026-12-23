// The core: owns all synth and panel state and runs on the engine thread (SPEC §9.4).
#pragma once

#include "assign/assign.h"
#include "jp/engine.h"
#include "panel/panel.h"
#include "src/midi.h"
#include "src/model.h"
#include "src/payload.h"
#include "src/queue.h"
#include "vsx8/instrument.h"

namespace vsx8 {

constexpr size_t kCommandQueueSize = 4096;
constexpr size_t kEventQueueSize = 4096;
using CommandQueue = MpmcQueue<Command, kCommandQueueSize>;
using EventQueue = MpmcQueue<Event, kEventQueueSize>;

constexpr int kNumHostParams = 98;

// The host-parameter index of a performance setting among the 22 performance parameters (§4.8),
// -1 when it is not a host parameter.
int perfHostIndex(PerfId id);

// The bank VSX-8 ships (§15.3).
const Bank& defaultBank();

class Core {
 public:
  Core();
  void attach(EventQueue* events, PayloadPool* payloads) {
    events_ = events;
    payloads_ = payloads;
  }
  void prepare(double hostRate, int maxBlock);
  void render(float* L, float* R, int n, CommandQueue& q);
  void applyCommand(const Command& c);

  // MIDI from the wrapper (midi()), timestamped at the absolute sample position.
  void midiIn(int port, const uint8_t* bytes, int len, uint64_t at);

  // Points the engine's two halves at the edit buffers they play (WHOLE: both Upper).
  void updateInputs();
  // A change of oversampling or voice variation acts like prepare() (R-E1, R-E14).
  void resetEngine();
  // Replaces the whole model (a state load), as at the start of a render() call.
  void loadModel(const Model& m, bool resetMessage);
  // First-run state (R-D6) for this build.
  Model firstRun() const;
  void setKeyboardPlayDefault(bool on) { kbdPlayDefault_ = on; }

  // Model operations shared by every source.
  void setPatchField(int half, int field, int value, Source src);
  void setPerf(PerfId id, int value, Source src);
  void setSetting(SettingId id, int value);
  void selectSlot(int half, int slot);
  void recallPreset(int index);
  int panelHalf() const { return model.perf.panelMode == PM_UPPER ? kUpper : kLower; }

  // Front panel.
  void panelButton(int button, bool shift);
  void showMessage(Msg m);
  PanelView computeView() const;
  // Host parameter values in §4.8 order (bytes, choice indices).
  void hostParams(int out[kNumHostParams]) const;

  Model model;
  Engine engine;
  EngineInputs inputs;
  Assigner assigner;
  PanelState panel;
  MidiLearn learn;            // R-M4
  bool leverDrag = false;     // the mouse drags the lever: pitch bend is ignored (R-U1)
  uint32_t modelGen = 0;      // bumped whenever the saved state may have changed
  uint32_t namesGen = 0;      // bumped whenever a slot name changed (host program names)

 private:
  void controlBoundary(CommandQueue& q);
  void handleMidi(int port, uint8_t status, uint8_t d1, uint8_t d2);
  void controlChange(int cc, int v);
  // The position of a switch or rotary (controlPositions() > 0), as read by §4.1.
  int switchPosition(int control) const;
  void setSwitch(int control, int position);
  // Learns the CC for the armed control and ends the learn (R-M4).
  void learnCc(int cc, int v);
  // Drops the pending learn and the last result.
  void endLearn();
  // The control's CC is new or gone: what that CC holds is released, because its release may never come.
  void releaseCcHold(int control);
  void programChange(int pc);
  void noteFromSource(uint16_t src, int note, int velocity);
  void setPadSource(int bit, bool held);
  void setKeyMode(int v);
  // Panel input (glossary): dismisses a message, drops a pending digit, cancels WRITE and split
  // learn, except for the inputs F-4, F-6 and F-9 name.
  void beginPanelInput(int button);
  void writePatch(int slot);
  void writePreset(int index);
  void panelTick();
  void reportChanges(bool force);
  void notice(Notice n, int requestId);
  void pushEvent(const Event& e);
  void touch() { ++modelGen; }

  static constexpr int kMidiPorts = 17;  // 16 web inputs + the host/standalone stream
  static constexpr size_t kMidiQueue = 8192;
  MidiParser parsers_[kMidiPorts];
  MidiMsg midiQ_[kMidiQueue];
  size_t midiHead_ = 0, midiTail_ = 0;

  double hostRate_ = 48000.0;
  bool haveHead_ = false;
  Command head_;
  uint8_t padMask_ = 0;
  uint8_t ccPrev_[kNumCcs] = {};  // the last accepted value of each CC, for rising edges (R-M3)
  bool leverFromCc_ = false;      // the lever was last set by its assigned CC
  bool kbdPlayDefault_ = true;
  EventQueue* events_ = nullptr;
  PayloadPool* payloads_ = nullptr;
  int reported_[kNumHostParams] = {};
  uint32_t reportedNames_ = 0;
  uint64_t droppedEvents_ = 0;
};

}  // namespace vsx8
