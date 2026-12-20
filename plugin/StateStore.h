// The standalone app's state files (SPEC R-D2, F-1, F-15): state.bin, state.bad and bank.vsx8bank in
// the per-user application-data folder (or VSX8_STATE_DIR, which tests use to override it).
#pragma once

#include <juce_core/juce_core.h>

#include "vsx8/instrument.h"

namespace vsx8plugin {

class StateStore {
 public:
  StateStore(vsx8::Instrument& inst, juce::File dir);
  // ~/Library/Application Support/VSX-8 (macOS), %APPDATA%\VSX-8 (Windows), ~/.config/VSX-8 (Linux).
  static juce::File defaultDirectory();
  // Where VJP8, the name before the rename (D-124), kept its state: read by load() when the default
  // folder has no state.bin yet.
  static juce::File legacyDirectory();

  // F-1: loads state.bin. An unreadable or invalid file is renamed to state.bad (replacing an older
  // one) and the instrument starts from first-run state with rE; no file: first-run state.
  void load();
  // Called about every 100 ms on the message thread: saves 1 s after the last change and at least
  // every 5 s during continuous changes (F-15).
  void tick(double nowMs);
  // Writes state.bin (through a temporary file renamed over it) and bank.vsx8bank; on failure sets
  // the status line and keeps the previous state.bin.
  bool save();
  // "" or "Could not save state: <reason>" (§5.6).
  juce::String status() const { return status_; }
  juce::File directory() const { return dir_; }

 private:
  // The current model generation counts as saved: called on creation and after load(), so every
  // later change is saved (F-15), even one made before the first tick.
  void takeBaseline();

  vsx8::Instrument& inst_;
  juce::File dir_;
  juce::String status_;
  uint32_t lastGen_ = 0, savedGen_ = 0;
  double lastChange_ = 0.0, firstUnsaved_ = 0.0;
};

}  // namespace vsx8plugin
