#include "StateStore.h"

#include <cstring>

#include "files/files.h"
#include "src/snapshot.h"

namespace vsx8plugin {

StateStore::StateStore(vsx8::Instrument& inst, juce::File dir) : inst_(inst), dir_(std::move(dir)) { takeBaseline(); }

void StateStore::takeBaseline() {
  vsx8::Snapshot s;
  inst_.snapshot(s);
  lastGen_ = savedGen_ = s.modelGen;
  lastChange_ = firstUnsaved_ = 0.0;
}

juce::File StateStore::defaultDirectory() {
  const juce::String overrideDir = juce::SystemStats::getEnvironmentVariable("VSX8_STATE_DIR", {});
  if (overrideDir.isNotEmpty()) return juce::File(overrideDir);
#if JUCE_MAC
  return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
      .getChildFile("Application Support").getChildFile("VSX-8");
#elif JUCE_WINDOWS
  return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("VSX-8");
#else
  return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".config").getChildFile("VSX-8");
#endif
}

juce::File StateStore::legacyDirectory() {
#if JUCE_MAC
  return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
      .getChildFile("Application Support").getChildFile("VJP8");
#elif JUCE_WINDOWS
  return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("VJP8");
#else
  return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".config").getChildFile("VJP8");
#endif
}

void StateStore::load() {
  juce::File file = dir_.getChildFile("state.bin");
  // D-124: with no state of its own in the default folder, the standalone takes over the state of
  // VJP8 (the name before the rename). It reads that file and leaves it where it is; the next save
  // writes state.bin here.
  bool legacy = false;
  if (!file.existsAsFile() && dir_ == defaultDirectory()) {
    const juce::File old = legacyDirectory().getChildFile("state.bin");
    if (old.existsAsFile()) {
      file = old;
      legacy = true;
    }
  }
  vsx8::StateBlob blob;
  blob.size = 0;
  if (!file.existsAsFile()) {
    inst_.loadState(blob);  // first run
    takeBaseline();
    return;
  }
  juce::MemoryBlock data;
  const bool read = file.loadFileAsData(data) && data.getSize() > 0 && data.getSize() <= vsx8::kStateBlobMax;
  if (read) {
    blob.size = static_cast<uint32_t>(data.getSize());
    std::memcpy(blob.data, data.getData(), data.getSize());
  } else {
    std::memcpy(blob.data, "UNREADABLE", 10);  // fails the magic check: first-run state and rE
    blob.size = 10;
  }
  if (!inst_.loadState(blob) && !legacy) {
    const juce::File bad = dir_.getChildFile("state.bad");
    bad.deleteFile();
    file.moveFileTo(bad);
  }
  takeBaseline();
}

void StateStore::tick(double nowMs) {
  vsx8::Snapshot s;
  inst_.snapshot(s);
  if (s.modelGen != lastGen_) {
    lastGen_ = s.modelGen;
    lastChange_ = nowMs;
    if (firstUnsaved_ == 0.0) firstUnsaved_ = nowMs;
  }
  if (lastGen_ == savedGen_ || firstUnsaved_ == 0.0) return;
  if (nowMs - lastChange_ >= 1000.0 || nowMs - firstUnsaved_ >= 5000.0) save();
}

bool StateStore::save() {
  vsx8::Snapshot s;
  inst_.snapshot(s);
  vsx8::StateBlob blob;
  inst_.saveState(blob);
  firstUnsaved_ = 0.0;
  auto fail = [this](const juce::String& why) {
    status_ = "Could not save state: " + why;
    return false;
  };
  if (!dir_.isDirectory()) {
    const juce::Result r = dir_.createDirectory();
    if (r.failed()) return fail(r.getErrorMessage().isNotEmpty() ? r.getErrorMessage() : dir_.getFullPathName());
  }
  const juce::File tmp = dir_.getChildFile("state.bin.tmp");
  if (!tmp.replaceWithData(blob.data, blob.size)) return fail("cannot write " + tmp.getFullPathName());
  if (!tmp.replaceFileIn(dir_.getChildFile("state.bin"))) {
    tmp.deleteFile();
    return fail("cannot replace " + dir_.getChildFile("state.bin").getFullPathName());
  }
  // bank.vsx8bank: the canonical bank, a copy for the user, never read back (F-15)
  const std::string bankText = vsx8::writeBankFile(s.model.bank);
  if (!dir_.getChildFile("bank.vsx8bank").replaceWithText(juce::String::fromUTF8(bankText.data(), static_cast<int>(bankText.size())),
                                                          false, false, "\n"))
    return fail("cannot write " + dir_.getChildFile("bank.vsx8bank").getFullPathName());
  status_ = {};
  savedGen_ = s.modelGen;
  return true;
}

}  // namespace vsx8plugin
