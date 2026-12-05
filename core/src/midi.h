// MIDI byte-stream parser (R-M2): running status, system-exclusive messages
// skipped whole across calls, realtime bytes acted on wherever they appear.
#pragma once

#include <cstdint>

namespace vjp8 {

struct MidiMsg {
  uint64_t at = 0;  // absolute sample position
  uint8_t port = 0;
  uint8_t status = 0;
  uint8_t d1 = 0;
  uint8_t d2 = 0;
};

class MidiParser {
 public:
  // Feeds one byte; calls emit(status, d1, d2) for each complete message.
  template <class Emit>
  void feed(uint8_t b, Emit&& emit) {
    if (b >= 0xF8) {  // realtime: acted on, also inside system exclusive
      emit(b, 0, 0);
      return;
    }
    if (b == 0xF0) {
      sysex_ = true;
      running_ = 0;
      skip_ = 0;
      return;
    }
    if (b == 0xF7) {
      sysex_ = false;
      return;
    }
    if (b & 0x80) {
      sysex_ = false;  // any other status byte ends a system-exclusive message
      if (b < 0xF0) {
        running_ = b;
        have_ = 0;
        const uint8_t hi = b & 0xF0;
        need_ = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
        skip_ = 0;
      } else {
        // system common (F1, F2, F3, F6, ...): consumed and ignored; clears running status
        running_ = 0;
        skip_ = b == 0xF2 ? 2 : ((b == 0xF1 || b == 0xF3) ? 1 : 0);
      }
      return;
    }
    if (sysex_) return;
    if (skip_ > 0) {
      --skip_;
      return;
    }
    if (running_ == 0) return;
    data_[have_++] = b;
    if (have_ == need_) {
      emit(running_, data_[0], need_ == 2 ? data_[1] : 0);
      have_ = 0;
    }
  }
  void reset() {
    running_ = 0;
    have_ = need_ = skip_ = 0;
    sysex_ = false;
  }

 private:
  uint8_t running_ = 0;
  uint8_t data_[2] = {0, 0};
  int have_ = 0;
  int need_ = 0;
  int skip_ = 0;
  bool sysex_ = false;
};

}  // namespace vjp8
