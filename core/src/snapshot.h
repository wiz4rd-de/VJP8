// What the engine thread publishes at the end of render() for the UI and the state calls.
#pragma once

#include <cstdint>

#include "panel/panel.h"
#include "src/model.h"

namespace vsx8 {

struct Snapshot {
  Model model;
  PanelView view;
  double lever = 0.0;
  bool padHeld = false;
  bool pedalDown = false;
  bool splitLearn = false;
  bool writeArmed = false;
  int pendingDigit = 0;
  MidiLearn learn;
  uint32_t modelGen = 0;
  uint32_t namesGen = 0;
  uint64_t samples = 0;         // the engine's sample counter at publication
  uint64_t loadSeq = 0;         // the last loadState() the engine has applied
  int latency = 0;
  uint32_t tunePasses = 0;      // computune passes run since construction (F-1)
};

}  // namespace vsx8
