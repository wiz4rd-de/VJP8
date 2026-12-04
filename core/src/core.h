// The core: owns all synth and panel state and runs on the engine thread (SPEC §9.4).
#pragma once

#include "assign/assign.h"
#include "jp/engine.h"
#include "src/midi.h"
#include "src/model.h"
#include "src/queue.h"
#include "vjp8/instrument.h"

namespace vjp8 {

constexpr size_t kCommandQueueSize = 4096;
using CommandQueue = MpmcQueue<Command, kCommandQueueSize>;

class Core {
 public:
  Core();
  void prepare(double hostRate, int maxBlock);
  void render(float* L, float* R, int n, CommandQueue& q);
  void applyCommand(const Command& c);

  // MIDI from the wrapper (midi()), timestamped at the absolute sample position.
  void midiIn(int port, const uint8_t* bytes, int len, uint64_t at);

  // Points the engine's two halves at the edit buffers they play (WHOLE: both Upper).
  void updateInputs();
  // A change of oversampling or voice variation acts like prepare() (R-E1, R-E14).
  void resetEngine();

  // Model operations shared by every source.
  void setPatchField(int half, int field, int value, Source src);
  void setPerf(PerfId id, int value, Source src);
  void setSetting(SettingId id, int value);
  void selectSlot(int half, int slot);
  void recallPreset(int index);
  int panelHalf() const { return model.perf.panelMode == PM_UPPER ? kUpper : kLower; }

  Model model;
  Engine engine;
  EngineInputs inputs;
  Assigner assigner;
  bool splitLearn = false;  // F-9 (panel state; set by the panel in a later slice)
  bool leverDrag = false;   // the mouse drags the lever: pitch bend is ignored (R-U1)

 private:
  void controlBoundary(CommandQueue& q);
  void handleMidi(int port, uint8_t status, uint8_t d1, uint8_t d2);
  void controlChange(int cc, int v);
  void programChange(int pc);
  void noteFromSource(uint16_t src, int note, int velocity);
  void setPadSource(int bit, bool held);
  void setKeyMode(int v);

  static constexpr int kMidiPorts = 17;  // 16 web inputs + the host/standalone stream
  static constexpr size_t kMidiQueue = 8192;
  MidiParser parsers_[kMidiPorts];
  MidiMsg midiQ_[kMidiQueue];
  size_t midiHead_ = 0, midiTail_ = 0;

  double hostRate_ = 48000.0;
  bool haveHead_ = false;
  Command head_;
  uint8_t padMask_ = 0;
};

}  // namespace vjp8
