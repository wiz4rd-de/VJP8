// The state blob (SPEC §4.7, docs/STATE.md).
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/model.h"
#include "vsx8/instrument.h"

namespace vsx8 {

uint32_t crc32(const uint8_t* data, size_t n);

// Version 3 appends the controller map. Version 2 has no map; version 1 has the layout of version 2 and
// is read with the B6 migration of §4.6.
constexpr uint16_t kStateVersion = 3;

void serializeState(const Model& m, StateBlob& out);

enum class StateLoad {
  Ok,     // version 1 to 3: everything loaded (1 with the B6 migration; 1 and 2 with the map `VSX-8 classic`)
  Newer,  // a newer version: bank, buffers and performance settings loaded, the rest kept, no message
  Empty,  // zero length: first-run state, no message
  Reset,  // bad magic, CRC, truncation or a version below 1: first-run state and rE
};

// Reads `blob` into `out`. `current` supplies the fields a newer version keeps; `firstRun` the
// state for Empty and Reset.
StateLoad deserializeState(const StateBlob& blob, const Model& current, const Model& firstRun, Model& out);

}  // namespace vsx8
