#include "MapFiles.h"

#include <algorithm>

#include "files/files.h"

namespace vsx8plugin {

namespace {
const char* const kExtension = ".vsx8midi";
}

bool MapFiles::fail(const juce::File& f) {
  error = f.getFullPathName().toStdString();
  return false;
}

bool MapFiles::read(std::vector<vsx8::StoredMap>& out) {
  if (!dir_.exists()) return true;  // nothing saved yet
  if (!dir_.isDirectory() || !dir_.hasReadAccess()) return fail(dir_);
  juce::StringArray names;
  for (const juce::File& f : dir_.findChildFiles(juce::File::findFiles, false))
    if (f.hasFileExtension(kExtension) && f.getSize() <= static_cast<juce::int64>(vsx8::kMaxFileBytes))
      names.add(f.getFileName());
  names.sort(false);
  for (const juce::String& n : names) {
    juce::MemoryBlock data;
    if (dir_.getChildFile(n).loadFileAsData(data))
      out.push_back({n.toStdString(), std::string(static_cast<const char*>(data.getData()), data.getSize())});
  }
  return true;
}

bool MapFiles::write(const std::string& id, const std::string& fileName, const std::string& text) {
  if (!dir_.isDirectory() && dir_.createDirectory().failed()) return fail(dir_);
  // The first free name, or the entry's own. File systems may ignore case, so the names in use are
  // compared without it.
  juce::StringArray used;
  for (const juce::File& f : dir_.findChildFiles(juce::File::findFilesAndDirectories, false)) used.add(f.getFileName());
  const juce::String own(id), base(fileName);
  juce::String name = base + kExtension;
  for (int n = 2; used.contains(name, true) && !name.equalsIgnoreCase(own); ++n)
    name = base + "-" + juce::String(n) + kExtension;
  const bool inPlace = name.equalsIgnoreCase(own);
  const juce::File target = dir_.getChildFile(inPlace ? own : name);

  // a name of its own, because another instance may write at the same time
  const juce::File tmp = dir_.getChildFile("save-" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64()) + ".tmp");
  if (!tmp.replaceWithData(text.data(), text.size()) || tmp.getSize() != static_cast<juce::int64>(text.size()) ||
      !tmp.replaceFileIn(target)) {
    tmp.deleteFile();
    return fail(target);
  }
  if (!own.isEmpty() && !inPlace) {
    const juce::File old = dir_.getChildFile(own);
    if (!old.deleteFile()) {
      target.deleteFile();  // the preset must not be there twice
      return fail(old);
    }
  }
  return true;
}

bool MapFiles::remove(const std::string& id) {
  const juce::File f = dir_.getChildFile(juce::String(id));
  return f.deleteFile() || fail(f);
}

}  // namespace vsx8plugin
