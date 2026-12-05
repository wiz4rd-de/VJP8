// Display values (R-P4, R-P5, §4.8 value strings): one implementation for the panel's tooltips and
// typed entry and the host's value strings, so all three agree for the same byte.
#pragma once

#include <string>

#include "vjp8/instrument.h"

namespace vjp8 {

// A continuous control: a patch byte (B0..B23) or one of the performance controls below.
enum class Ctl : int {
  // 0..23: the patch bytes, in §4.1 order
  Volume = 24, Balance, ArpRate, Tune, BendVco, BendVcf, ModVco, ModVcf, ModRise, Porta, Count
};
inline Ctl patchCtl(int byteField) { return static_cast<Ctl>(byteField); }

// The value v as shown beside a control and as the host's value string (§4.8): byte/25.5 with one
// decimal, except VCO-2 RANGE (semitones), VCO-2 FINE and MASTER TUNE (cents) and BALANCE.
std::string valueText(Ctl c, int byte);
// The engine value of the tooltip (R-P4 table).
std::string engineText(Ctl c, int byte);
// Typed entry in the v scale (R-U1): the nearest byte, clamped; -1 when the text is not a number.
int parseTyped(Ctl c, const std::string& text);

// Host-parameter strings for the switch fields and the performance choices (§4.8).
const char* switchValueName(int switchField, int value);
int switchValueCount(int switchField);

}  // namespace vjp8
