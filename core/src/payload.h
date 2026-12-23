// Bulk payloads for commands (patch, bank and controller-map loads): a fixed pool, filled by the
// producer thread and released by the engine thread, so commands stay small and
// nothing allocates on the engine thread (SPEC §9.4, §14 Messages).
#pragma once

#include <atomic>

#include "panel/controls.h"
#include "vsx8/types.h"

namespace vsx8 {

struct Payload {
  std::atomic<int> state{0};  // 0 free, 1 being filled, 2 ready
  Slot slot;
  Bank bank;
  MidiMap map;
};

constexpr int kPayloads = 4;

struct PayloadPool {
  Payload items[kPayloads];
  // Claims a free payload for filling; -1 when all are in use.
  int claim() {
    for (int i = 0; i < kPayloads; ++i) {
      int expected = 0;
      if (items[i].state.compare_exchange_strong(expected, 1)) return i;
    }
    return -1;
  }
  void ready(int i) { items[i].state.store(2, std::memory_order_release); }
  void release(int i) { items[i].state.store(0, std::memory_order_release); }
};

}  // namespace vsx8
