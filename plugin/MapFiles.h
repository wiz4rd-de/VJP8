// The controller-map presets of the desktop builds (SPEC R-M5, R-D2): one .vsx8midi file each in the
// folder midi/ beside state.bin, shared by the standalone app and every plugin instance. Message
// thread only. The folder is read again for every request, so an instance sees what another one saved.
#pragma once

#include <juce_core/juce_core.h>

#include "src/maplibrary.h"

namespace vsx8plugin {

class MapFiles : public vsx8::MapStore {
 public:
  explicit MapFiles(juce::File dir) : dir_(std::move(dir)) {}
  // The entry ids are file names. An unreadable or too large file is left out.
  bool read(std::vector<vsx8::StoredMap>& out) override;
  // Writes a temporary file and renames it. A file of another preset or anything else in the folder is
  // never overwritten: the new file then gets a number behind its name.
  bool write(const std::string& id, const std::string& fileName, const std::string& text) override;
  bool remove(const std::string& id) override;

 private:
  bool fail(const juce::File& f);

  juce::File dir_;
};

}  // namespace vsx8plugin
