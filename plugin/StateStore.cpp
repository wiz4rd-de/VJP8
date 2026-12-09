#include "StateStore.h"

#include <cstring>

#include "files/files.h"
#include "src/snapshot.h"

namespace vjp8plugin {

StateStore::StateStore(vjp8::Instrument& inst, juce::File dir) : inst_(inst), dir_(std::move(dir)) { takeBaseline(); }

void StateStore::takeBaseline() {
  vjp8::Snapshot s;
  inst_.snapshot(s);
  lastGen_ = savedGen_ = s.modelGen;
  lastChange_ = firstUnsaved_ = 0.0;
}

juce::File StateStore::defaultDirectory() {
  const juce::String overrideDir = juce::SystemStats::getEnvironmentVariable("VJP8_STATE_DIR", {});
  if (overrideDir.isNotEmpty()) return juce::File(overrideDir);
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
  const juce::File file = dir_.getChildFile("state.bin");
  vjp8::StateBlob blob;
  blob.size = 0;
  if (!file.existsAsFile()) {
    inst_.loadState(blob);  // first run
    takeBaseline();
    return;
  }
  juce::MemoryBlock data;
  const bool read = file.loadFileAsData(data) && data.getSize() > 0 && data.getSize() <= vjp8::kStateBlobMax;
  if (read) {
    blob.size = static_cast<uint32_t>(data.getSize());
    std::memcpy(blob.data, data.getData(), data.getSize());
  } else {
    std::memcpy(blob.data, "UNREADABLE", 10);  // fails the magic check: first-run state and rE
    blob.size = 10;
  }
  if (!inst_.loadState(blob)) {
    const juce::File bad = dir_.getChildFile("state.bad");
    bad.deleteFile();
    file.moveFileTo(bad);
  }
  takeBaseline();
}

void StateStore::tick(double nowMs) {
  vjp8::Snapshot s;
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
  vjp8::Snapshot s;
  inst_.snapshot(s);
  vjp8::StateBlob blob;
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
  // bank.vjp8bank: the canonical bank, a copy for the user, never read back (F-15)
  const std::string bankText = vjp8::writeBankFile(s.model.bank);
  if (!dir_.getChildFile("bank.vjp8bank").replaceWithText(juce::String::fromUTF8(bankText.data(), static_cast<int>(bankText.size())),
                                                          false, false, "\n"))
    return fail("cannot write " + dir_.getChildFile("bank.vjp8bank").getFullPathName());
  status_ = {};
  savedGen_ = s.modelGen;
  return true;
}

}  // namespace vjp8plugin
