// The core: owns all synth and panel state and runs on the engine thread (SPEC §9.4).
#pragma once

#include "jp/engine.h"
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

  // Points the engine's two halves at the edit buffers they play (WHOLE: both Upper).
  void updateInputs();
  // A change of oversampling or voice variation acts like prepare() (R-E1, R-E14).
  void resetEngine();

  Model model;
  Engine engine;
  EngineInputs inputs;

 private:
  void setPatchField(int half, int field, int value);
  void setPerf(PerfId id, int value);
  void setSetting(SettingId id, int value);
  void controlBoundary(CommandQueue& q);

  double hostRate_ = 48000.0;
  bool haveHead_ = false;
  Command head_;
};

}  // namespace vjp8
