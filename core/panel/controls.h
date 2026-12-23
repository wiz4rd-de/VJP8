// The assignable panel controls and the controller map (SPEC R-M1, R-M3).
#pragma once

#include <cstdint>

#include "panel/panel.h"
#include "vsx8/types.h"

namespace vsx8 {

// Control ids. They are saved in every state (docs/STATE.md), and their keys in map files: never
// renumber, reorder, rename or reuse one. A new control takes the next free number.
enum ControlId : int {
  CTL_NONE = 0,
  CTL_FIELD1 = 1,  // 1..38: the patch fields, field index + 1 (§4.1 order: B0..B23, W0..W13)
  CTL_VOLUME = 39, CTL_BALANCE = 40, CTL_ARP_RATE = 41, CTL_ARP_CLOCK = 42, CTL_TUNE = 43,
  CTL_BEND_VCO1_SW = 44, CTL_BEND_VCO2_SW = 45, CTL_BEND_VCF_SW = 46, CTL_MOD_VCO_SW = 47, CTL_MOD_VCF_SW = 48,
  CTL_BEND_VCO = 49, CTL_BEND_VCF = 50, CTL_MOD_VCO = 51, CTL_MOD_VCF = 52, CTL_MOD_RISE = 53,
  CTL_PAD = 54, CTL_PORTA_TIME = 55, CTL_PORTA_MODE = 56, CTL_LEVER = 57,
  CTL_BUTTON1 = 58,  // 58..95: the panel buttons BTN_ARP_RANGE1..BTN_TUNE, in the order of Button
  CTL_COUNT = 96     // one more than the last id
};
static_assert(CTL_FIELD1 + kNumFields == CTL_VOLUME, "ids 1..38 are the patch fields");
static_assert(BTN_ARP_RANGE1 == 0 && CTL_BUTTON1 + BTN_TUNE == CTL_COUNT - 1, "ids 58..95 are the panel buttons");

// The stable key of a control id 1..95; "" for any other number.
const char* controlKey(int control);

// How a CC acts on its control (R-M3).
enum MidiMode : uint8_t { MM_VALUE = 0, MM_STEP = 1, MM_ONOFF = 2 };

constexpr int kNumCcs = 128;
constexpr int kMapNameMax = 24;

// Indexed by CC number. Invariants: no reserved CC is assigned, no control has two CCs, every mode is
// one its control has, and an unassigned CC has mode 0.
struct MidiMap {
  char name[kMapNameMax + 1] = {};  // NUL-padded ASCII
  uint8_t control[kNumCcs] = {};    // ControlId
  uint8_t mode[kNumCcs] = {};       // MidiMode
};

// CC 0 and 32 (bank select), 64 (hold pedal) and 120..127 (channel mode) are never in a map.
bool isReservedCc(int cc);
// Value: every control. Step: switches and rotaries. On/Off: PORTAMENTO MODE.
bool controlHasMode(int control, int mode);
// Restores the invariants: each offending CC becomes unassigned; of two CCs for one control the lower
// one stays.
void sanitizeMidiMap(MidiMap& m);

// The factory map `VSX-8 classic` (R-M1).
MidiMap classicMidiMap();

}  // namespace vsx8
