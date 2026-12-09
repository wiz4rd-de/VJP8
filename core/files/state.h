// The state blob (SPEC §4.7, docs/STATE.md).
#pragma once

#include <cstddef>
#include <cstdint>

#include "src/model.h"
#include "vjp8/instrument.h"

namespace vjp8 {

uint32_t crc32(const uint8_t* data, size_t n);

constexpr uint16_t kStateVersion = 2;  // version 1 has the same layout and is read with the B6 migration of §4.6

void serializeState(const Model& m, StateBlob& out);

enum class StateLoad {
  Ok,     // version 1 or 2: everything loaded (version 1 with the B6 migration)
  Newer,  // a newer version: bank, buffers and performance settings loaded, the rest kept, no message
  Empty,  // zero length: first-run state, no message
  Reset,  // bad magic, CRC, truncation or a version below 1: first-run state and rE
};

// Reads `blob` into `out`. `current` supplies the fields a newer version keeps; `firstRun` the
// state for Empty and Reset.
StateLoad deserializeState(const StateBlob& blob, const Model& current, const Model& firstRun, Model& out);

}  // namespace vjp8
