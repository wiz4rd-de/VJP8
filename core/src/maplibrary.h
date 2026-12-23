// The library of controller-map presets (SPEC R-M5), shared by the desktop and the web build: the
// rules (unique names, factory presets, strict files) live here, the wrapper supplies the storage.
// Runs on the UI thread and never touches the instrument.
#pragma once

#include <string>
#include <vector>

#include "panel/controls.h"

namespace vsx8 {

// One stored preset: an id the store chooses (desktop: the file's name) and the file's text.
struct StoredMap {
  std::string id, text;
};

// Where the presets are kept. A call that fails returns false, changes nothing and puts the place that
// could not be read or written into `error`.
class MapStore {
 public:
  virtual ~MapStore() = default;
  // Every stored entry in a fixed order, damaged ones included or left out as the store likes.
  virtual bool read(std::vector<StoredMap>& out) = 0;
  // Stores `text`, in place of the entry `id` when that is not empty. `fileName` is a safe file name for
  // it (without the extension), which another entry may already use.
  virtual bool write(const std::string& id, const std::string& fileName, const std::string& text) = 0;
  virtual bool remove(const std::string& id) = 0;
  std::string error;
};

// Handles one preset message and returns the reply; `active` is the active map. Messages
// {"t":"midiPresets","op":...}, their fields and the reply on success:
//   list                             {"presets":[{"factory":true,"name":"VSX-8 classic","map":{...}},...]}
//                                    factory presets first, then the saved ones by name; "map" as in
//                                    midiMapJson. When the store cannot be read, "error" and "detail" too.
//   get     name                     {"name","text"}: the preset as a file, for "midiMapLoad"
//   save    name, replace?           {"name"}: the active map's assignments, saved under the name
//   import  text, name?, replace?    {"name"}: a file's map, under the file's name or the given one
//   rename  name, to                 {"name","from"}: the new name and the one before
//   delete  name                     {"name"}
//   export  name?                    {"file","text"}: a preset, or without a name the active map
// Names are matched without regard to case and normalised (§4.4, 24 characters) when they are new. On
// failure nothing changes, and the reply is {"error":...} with
//   "name"       the new name is empty
//   "exists"     another preset has the name ("name": as it is spelled there) and `replace` is not true
//   "factory"    a factory preset has the name ("name"); it cannot be replaced, renamed or deleted
//   "missing"    no preset has the name
//   "malformed"  `text` is not a controller-map file, or the message is unknown
//   "storage"    the presets could not be read or written ("detail": where)
std::string handleMapRequest(MapStore& store, const MidiMap& active, const std::string& json);

}  // namespace vsx8
