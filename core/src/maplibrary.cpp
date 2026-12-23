#include "src/maplibrary.h"

#include <algorithm>

#include "files/files.h"
#include "files/json.h"
#include "src/bridge.h"

namespace vsx8 {

namespace {

struct MapPreset {
  MidiMap map;
  std::string id;
  bool factory = false;
};

std::string folded(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

const MapPreset* find(const std::vector<MapPreset>& all, const std::string& name) {
  for (const MapPreset& p : all)
    if (folded(p.map.name) == folded(name)) return &p;
  return nullptr;
}

// The factory presets, then the saved ones by name. A damaged entry, and one whose name a factory
// preset or an earlier entry already has, is left out. False when the store cannot be read.
bool readAll(MapStore& store, std::vector<MapPreset>& all) {
  for (int i = 0; i < kNumFactoryMaps; ++i) all.push_back(MapPreset{factoryMidiMap(i), "", true});
  std::vector<StoredMap> stored;
  if (!store.read(stored)) return false;
  for (const StoredMap& s : stored) {
    MapPreset p;
    p.id = s.id;
    if (readMidiMapFile(s.text, p.map) && !find(all, p.map.name)) all.push_back(p);
  }
  std::sort(all.begin() + kNumFactoryMaps, all.end(),
            [](const MapPreset& a, const MapPreset& b) { return folded(a.map.name) < folded(b.map.name); });
  return true;
}

std::string field(const char* key, const std::string& value) {
  return "\"" + std::string(key) + "\":" + jsonQuote(value);
}
std::string fail(const char* error) { return "{" + field("error", error) + "}"; }
std::string fail(const char* error, const char* key, const std::string& value) {
  return "{" + field("error", error) + "," + field(key, value) + "}";
}

}  // namespace

std::string handleMapRequest(MapStore& store, const MidiMap& active, const std::string& json) {
  JVal v;
  if (!parseJson(json, v) || v.type != JVal::Obj) return fail("malformed");
  auto has = [&](const char* k) {
    const JVal* x = v.get(k);
    return x && x->type == JVal::Str;
  };
  auto str = [&](const char* k) { return has(k) ? v.get(k)->s : std::string(); };
  const JVal* rep = v.get("replace");
  const bool replace = rep && rep->type == JVal::Bool && rep->b;
  const std::string op = str("op");

  std::vector<MapPreset> all;
  const bool readable = readAll(store, all);
  const std::string readError = store.error;
  auto storage = [](const std::string& where) { return fail("storage", "detail", where); };

  if (op == "list") {
    std::string o = "{\"presets\":[";
    for (size_t i = 0; i < all.size(); ++i)
      o += std::string(i ? "," : "") + "{\"factory\":" + (all[i].factory ? "true," : "false,") +
           midiMapJson(all[i].map).substr(1);
    o += "]";
    if (!readable) o += "," + field("error", "storage") + "," + field("detail", readError);
    return o + "}";
  }

  auto exported = [](const MidiMap& m) {
    return "{" + field("file", midiMapExportName(m) + ".vsx8midi") + "," + field("text", writeMidiMapFile(m)) + "}";
  };
  if (op == "export" && !has("name")) return exported(active);

  // The preset that a message names; a saved one can only be missed for certain when all were read.
  const MapPreset* const named = find(all, str("name"));
  if (op == "get" || op == "export" || op == "rename" || op == "delete") {
    if (!named) return readable ? fail("missing") : storage(readError);
    if (op == "get") return "{" + field("name", named->map.name) + "," + field("text", writeMidiMapFile(named->map)) + "}";
    if (op == "export") return exported(named->map);
    if (named->factory) return fail("factory", "name", named->map.name);
    if (op == "delete") {
      if (!store.remove(named->id)) return storage(store.error);
      return "{" + field("name", named->map.name) + "}";
    }
    MidiMap m = named->map;
    if (!setMidiMapName(m, str("to"))) return fail("name");
    const MapPreset* const other = find(all, m.name);
    if (other && other != named) return fail(other->factory ? "factory" : "exists", "name", other->map.name);
    if (!store.write(named->id, midiMapExportName(m), writeMidiMapFile(m))) return storage(store.error);
    return "{" + field("name", m.name) + "," + field("from", named->map.name) + "}";
  }

  if (op == "save" || op == "import") {
    MidiMap m = active;
    if (op == "import" && !readMidiMapFile(str("text"), m)) return fail("malformed");
    if ((op == "save" || has("name")) && !setMidiMapName(m, str("name"))) return fail("name");
    const MapPreset* const other = find(all, m.name);
    if (other && other->factory) return fail("factory", "name", other->map.name);
    if (!readable) return storage(readError);
    if (other && !replace) return fail("exists", "name", other->map.name);
    if (!store.write(other ? other->id : "", midiMapExportName(m), writeMidiMapFile(m))) return storage(store.error);
    return "{" + field("name", m.name) + "}";
  }
  return fail("malformed");
}

}  // namespace vsx8
