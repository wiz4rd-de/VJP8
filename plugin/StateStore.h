// The standalone app's state files (SPEC R-D2, F-1, F-15): state.bin, state.bad and bank.vjp8bank in
// the per-user application-data folder (or VJP8_STATE_DIR, which tests use to override it).
#pragma once

#include <juce_core/juce_core.h>

#include "vjp8/instrument.h"

namespace vjp8plugin {

class StateStore {
 public:
  StateStore(vjp8::Instrument& inst, juce::File dir);
  // ~/Library/Application Support/VJP8 (macOS), %APPDATA%\VJP8 (Windows), ~/.config/VJP8 (Linux).
  static juce::File defaultDirectory();

  // F-1: loads state.bin. An unreadable or invalid file is renamed to state.bad (replacing an older
  // one) and the instrument starts from first-run state with rE; no file: first-run state.
  void load();
  // Called about every 100 ms on the message thread: saves 1 s after the last change and at least
  // every 5 s during continuous changes (F-15).
  void tick(double nowMs);
  // Writes state.bin (through a temporary file renamed over it) and bank.vjp8bank; on failure sets
  // the status line and keeps the previous state.bin.
  bool save();
  // "" or "Could not save state: <reason>" (§5.6).
  juce::String status() const { return status_; }
  juce::File directory() const { return dir_; }

 private:
  // The current model generation counts as saved: called on creation and after load(), so every
  // later change is saved (F-15), even one made before the first tick.
  void takeBaseline();

  vjp8::Instrument& inst_;
  juce::File dir_;
  juce::String status_;
  uint32_t lastGen_ = 0, savedGen_ = 0;
  double lastChange_ = 0.0, firstUnsaved_ = 0.0;
};

}  // namespace vjp8plugin
