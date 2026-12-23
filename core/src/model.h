// The instrument's saved state (SPEC §4.7) and the patch defaults (R-P6).
#pragma once

#include "panel/controls.h"
#include "vsx8/types.h"

namespace vsx8 {

struct HalfBuffer {
  Patch patch;
  Name name;
  uint8_t slot = 0;  // current slot, 0..63
  bool edited = false;
  bool manual = false;
};

struct Model {
  Bank bank;
  HalfBuffer half[2];  // [kUpper], [kLower]
  int8_t lastPreset = -1;  // last recalled or written patch preset, -1 none
  Perf perf;
  Settings settings;
  uint8_t keyboardPlay = 1;  // §4.5 Computer keyboard play
  uint8_t zoom = 0;          // §4.5 Zoom: 0 = Fit, else the percentage 50..200
  MidiMap midiMap;           // the active controller map (R-M3)
};

Patch initPatch();       // R-P6
Name makeName(const char* ascii);  // for already normalised ASCII names
// First-run state (R-D6) with the given bank.
Model firstRunModel(const Bank& bank, bool keyboardPlayDefault);
// A bank with INIT in every slot and every preset WHOLE 1/1 (used before the default bank exists).
Bank initBank();

}  // namespace vsx8
