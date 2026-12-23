// R-M5 map presets: the .vsx8midi file (§4.6, R-D3), loading a map, and the library's rules.
#include <catch_amalgamated.hpp>

#include <cstring>
#include <map>

#include "files/files.h"
#include "files/json.h"
#include "files/names.h"
#include "src/bridge.h"
#include "src/maplibrary.h"
#include "support/rig.h"

using namespace vsx8;
using namespace tst;

namespace {
bool sameMap(const MidiMap& a, const MidiMap& b) { return std::memcmp(&a, &b, sizeof a) == 0; }
MidiMap named(MidiMap m, const char* name) {
  REQUIRE(setMidiMapName(m, name));
  return m;
}
MidiMap oxygen() {
  MidiMap m = named(MidiMap{}, "My Oxygen");
  assignCc(m, 40, CTL_PORTA_MODE, MM_ONOFF);
  assignCc(m, 33, controlId("env1_a"), MM_VALUE);
  assignCc(m, 119, controlId("lfo_wave"), MM_STEP);
  return m;
}
const char* const kOxygenFile =
    "{\n"
    "  \"vsx8midi\": 1,\n"
    "  \"name\": \"My Oxygen\",\n"
    "  \"map\": [\n"
    "    { \"cc\": 33, \"control\": \"env1_a\", \"mode\": \"value\" },\n"
    "    { \"cc\": 40, \"control\": \"porta_mode\", \"mode\": \"onoff\" },\n"
    "    { \"cc\": 119, \"control\": \"lfo_wave\", \"mode\": \"step\" }\n"
    "  ]\n"
    "}\n";
// A file with one assignment as given.
std::string with(const std::string& entries, const std::string& head = "\"vsx8midi\": 1, \"name\": \"X\"") {
  return "{" + head + ", \"map\": [" + entries + "]}";
}
std::string entry(const std::string& cc, const std::string& control, const std::string& mode) {
  return "{\"cc\": " + cc + ", \"control\": \"" + control + "\", \"mode\": \"" + mode + "\"}";
}
std::string loadMessage(const std::string& text) { return "{\"t\":\"midiMapLoad\",\"text\":" + jsonQuote(text) + "}"; }

// The library over entries in memory; `broken` fails every access.
struct MemoryStore : MapStore {
  std::map<std::string, std::string> entries;
  std::string fileName;  // the name the last write asked for
  bool broken = false;
  int next = 0;
  bool ok() {
    error = "/some/where";
    return !broken;
  }
  bool read(std::vector<StoredMap>& out) override {
    for (const auto& e : entries) out.push_back({e.first, e.second});
    if (broken) out.clear();
    return ok();
  }
  bool write(const std::string& id, const std::string& name, const std::string& text) override {
    if (!ok()) return false;
    fileName = name;
    entries[id.empty() ? "n" + std::to_string(next++) : id] = text;
    return true;
  }
  bool remove(const std::string& id) override {
    if (!ok()) return false;
    entries.erase(id);
    return true;
  }
};
struct Library {
  MemoryStore store;
  MidiMap active = oxygen();
  std::string operator()(const std::string& op, const std::string& fields = "") {
    return handleMapRequest(store, active, "{\"t\":\"midiPresets\",\"op\":\"" + op + "\"" + (fields.empty() ? "" : "," + fields) + "}");
  }
  // The names in the list, a factory preset in brackets.
  std::string names() {
    JVal v;
    REQUIRE(parseJson((*this)("list"), v));
    std::string s;
    for (const JVal& p : v.get("presets")->arr) {
      const std::string& n = p.get("name")->s;
      s += (s.empty() ? "" : ",") + (p.get("factory")->b ? "[" + n + "]" : n);
    }
    return s;
  }
};
}  // namespace

TEST_CASE("AC-M5.1 a controller-map file is canonical and byte-identical after reading and writing", "[files][M5]") {
  CHECK(writeMidiMapFile(oxygen()) == kOxygenFile);
  const MidiMap empty = named(MidiMap{}, "Empty");
  CHECK(writeMidiMapFile(empty) == "{\n  \"vsx8midi\": 1,\n  \"name\": \"Empty\",\n  \"map\": []\n}\n");
  for (const MidiMap& m : {oxygen(), empty, classicMidiMap(), named(classicMidiMap(), "\"Quote\\ 'n/slash\"")}) {
    const std::string text = writeMidiMapFile(m);
    MidiMap back;
    REQUIRE(readMidiMapFile(text, back));
    CHECK(sameMap(back, m));
    CHECK(writeMidiMapFile(back) == text);
  }
  // another tool's file: any order of keys and entries, unknown keys, a name to normalise
  MidiMap m;
  REQUIRE(readMidiMapFile("{\"map\":[{\"mode\":\"step\",\"cc\":119,\"control\":\"lfo_wave\",\"x\":[1]},"
                          "{\"control\":\"porta_mode\",\"mode\":\"onoff\",\"cc\":40}," + entry("33", "env1_a", "value") +
                          "],\"by\":null,\"name\":\"My Oxygen   \",\"vsx8midi\":1}", m));
  CHECK(writeMidiMapFile(m) == kOxygenFile);
  REQUIRE(readMidiMapFile(with("", "\"vsx8midi\": 1, \"name\": \"\xC3\xA9 45678901234567890123 5678\""), m));
  CHECK(std::string(m.name) == "? 45678901234567890123 5");
  REQUIRE(readMidiMapFile(with("", "\"vsx8midi\": 1, \"name\": \"12345678901234567890123 x\""), m));
  CHECK(std::string(m.name) == "12345678901234567890123");  // the space at place 24 goes after the cut
}

TEST_CASE("AC-M5.1 every malformed controller-map file is refused and changes nothing", "[files][bridge][M5]") {
  Rig r(48000.0);
  r.core->model.midiMap = oxygen();
  handleUiMessage(*r.inst, "{\"t\":\"midiLearn\",\"control\":\"mix\"}");
  r.render(64);
  const std::string good = with(entry("33", "env1_a", "value"));
  const std::string a = entry("33", "env1_a", "value") + ",";
  const std::pair<const char*, std::string> bad[] = {
      {"0 bytes", ""},
      {"not JSON", "vsx8midi"},
      {"not an object", "[]"},
      {"1 MiB + 1", good + std::string((1u << 20) + 1 - good.size(), ' ')},
      {"no version", with("", "\"name\": \"X\"")},
      {"version 0", with("", "\"vsx8midi\": 0, \"name\": \"X\"")},
      {"version 2", with("", "\"vsx8midi\": 2, \"name\": \"X\"")},
      {"a patch file", writePatchFile(Slot{initPatch(), makeName("X")})},
      {"no name", with("", "\"vsx8midi\": 1")},
      {"a number as name", with("", "\"vsx8midi\": 1, \"name\": 7")},
      {"an empty name", with("", "\"vsx8midi\": 1, \"name\": \"\"")},
      {"a name of spaces", with("", "\"vsx8midi\": 1, \"name\": \"   \"")},
      {"no map", "{\"vsx8midi\": 1, \"name\": \"X\"}"},
      {"an object as map", "{\"vsx8midi\": 1, \"name\": \"X\", \"map\": {}}"},
      {"a number as entry", with("33")},
      {"no cc", with("{\"control\": \"env1_a\", \"mode\": \"value\"}")},
      {"no control", with("{\"cc\": 33, \"mode\": \"value\"}")},
      {"no mode", with("{\"cc\": 33, \"control\": \"env1_a\"}")},
      {"cc -1", with(entry("-1", "env1_a", "value"))},
      {"cc 128", with(entry("128", "env1_a", "value"))},
      {"a float cc", with(entry("33.0", "env1_a", "value"))},
      {"a text cc", with(entry("\"33\"", "env1_a", "value"))},
      {"cc 0", with(entry("0", "env1_a", "value"))},
      {"cc 32", with(entry("32", "env1_a", "value"))},
      {"cc 64", with(entry("64", "env1_a", "value"))},
      {"cc 120", with(entry("120", "env1_a", "value"))},
      {"cc 127", with(entry("127", "env1_a", "value"))},
      {"a repeated cc", with(a + entry("33", "env1_d", "value"))},
      {"a repeated control", with(a + entry("34", "env1_a", "value"))},
      {"an unknown control", with(entry("33", "bank", "value"))},
      {"an empty control", with(entry("33", "", "value"))},
      {"a control number", with("{\"cc\": 33, \"control\": 17, \"mode\": \"value\"}")},
      {"a control key with a tail", with(entry("33", "env1_a\\u0000x", "value"))},
      {"an unknown mode", with(entry("33", "env1_a", "Value"))},
      {"step on a slider", with(entry("33", "env1_a", "step"))},
      {"onoff on a switch", with(entry("33", "lfo_wave", "onoff"))},
      {"500,000 values", with(entry("33", "env1_a", "value"), "\"vsx8midi\": 1, \"name\": \"X\", \"x\": [" + [] {
         std::string zeros;
         for (int i = 0; i < 500000; ++i) zeros += "0,";
         return zeros;
       }() + "0]")},
      {"a broken last entry", with(a + entry("34", "env1_d", "step"))},
  };
  for (const auto& b : bad) {
    INFO(b.first);
    MidiMap m = classicMidiMap();
    CHECK(!readMidiMapFile(b.second, m));
    CHECK(sameMap(m, classicMidiMap()));
    const UiRequest q = handleUiMessage(*r.inst, loadMessage(b.second));
    CHECK(q.kind == UiRequest::LoadFile);
    CHECK(q.type == "malformed");
    r.render(64);
    CHECK(sameMap(r.core->model.midiMap, oxygen()));
    CHECK(r.core->learn.armed == controlId("mix"));
  }
  CHECK(r.display() != "__Er");
  MidiMap m;
  CHECK(readMidiMapFile(good, m));  // the frame of the cases above is sound
  CHECK(readMidiMapFile(good + std::string((1u << 20) - good.size(), ' '), m));
}

TEST_CASE("AC-M5.1 loading a map replaces the active one and lets go of what its CCs hold", "[bridge][M5]") {
  Rig r(48000.0);
  r.core->model.midiMap = named(MidiMap{}, "Old");
  assignCc(r.core->model.midiMap, 1, CTL_PAD, MM_VALUE);
  assignCc(r.core->model.midiMap, 2, CTL_LEVER, MM_VALUE);
  r.midi({0xB0, 1, 127});
  r.midi({0xB0, 2, 127});
  r.btn(BTN_WRITE);
  handleUiMessage(*r.inst, "{\"t\":\"midiLearn\",\"control\":\"mix\"}");
  r.render(64);
  REQUIRE(r.eng->padHeld);
  REQUIRE(r.eng->lever == 1.0);
  REQUIRE(r.core->learn.armed != CTL_NONE);
  const uint32_t gen = r.core->modelGen;
  const Patch patch = r.core->model.half[kUpper].patch;
  CHECK(handleUiMessage(*r.inst, loadMessage(kOxygenFile)).type == "loaded");
  r.render(64);
  CHECK(sameMap(r.core->model.midiMap, oxygen()));
  CHECK(!r.eng->padHeld);
  CHECK(r.eng->lever == 0.0);
  CHECK(r.core->learn.armed == CTL_NONE);
  CHECK(r.core->modelGen != gen);  // it is saved
  CHECK(!r.core->model.half[kUpper].edited);
  CHECK(r.core->model.half[kUpper].patch == patch);
  CHECK(r.core->panel.writeArmed);  // not panel input
  // the new map acts, the old one does not
  r.midi({0xB0, 1, 127});
  r.midi({0xB0, 33, 127});
  r.render(64);
  CHECK(!r.eng->padHeld);
  CHECK(r.core->model.half[kUpper].patch.b[B_ENV1_A] == 255);
  // a name alone: normalised; the assignments and a pending learn stay
  handleUiMessage(*r.inst, "{\"t\":\"midiLearn\",\"control\":\"mix\"}");
  handleUiMessage(*r.inst, "{\"t\":\"midiMapName\",\"name\":\"ABCDEFGHIJKLMNOPQRSTUVWXYZ\"}");
  r.render(64);
  CHECK(sameMap(r.core->model.midiMap, named(oxygen(), "ABCDEFGHIJKLMNOPQRSTUVWX")));
  CHECK(r.core->learn.armed == controlId("mix"));
  CHECK(handleUiMessage(*r.inst, "{\"t\":\"midiMapName\",\"name\":\"  \"}").kind == UiRequest::Malformed);
  // more loads than payloads before the engine runs: the rest are refused, then it works again
  int busy = 0;
  for (int i = 0; i < 10; ++i) busy += handleUiMessage(*r.inst, loadMessage(kOxygenFile)).type == "busy";
  CHECK(busy > 0);
  r.render(64);
  CHECK(handleUiMessage(*r.inst, loadMessage(kOxygenFile)).type == "loaded");
}

TEST_CASE("AC-M5.2 core: the rules of the preset library", "[bridge][M5]") {
  Library lib;
  CHECK(lib.names() == "[VSX-8 classic]");
  // the list carries the contents, in the form of the view
  CHECK(lib("list") == "{\"presets\":[{\"factory\":true," + midiMapJson(classicMidiMap()).substr(1) + "]}");
  // save: names are normalised and unique without regard to case; an existing one is replaced only when asked
  CHECK(lib("save", "\"name\":\"My Oxygen  \"") == "{\"name\":\"My Oxygen\"}");
  CHECK(lib.store.entries["n0"] == kOxygenFile);
  lib.active = classicMidiMap();
  CHECK(lib("save", "\"name\":\"MY OXYGEN\"") == "{\"error\":\"exists\",\"name\":\"My Oxygen\"}");
  CHECK(lib("save", "\"name\":\"MY OXYGEN\",\"replace\":false") == "{\"error\":\"exists\",\"name\":\"My Oxygen\"}");
  CHECK(lib.store.entries["n0"] == kOxygenFile);
  CHECK(lib("save", "\"name\":\"MY OXYGEN\",\"replace\":true") == "{\"name\":\"MY OXYGEN\"}");
  CHECK(lib.store.entries.size() == 1);
  CHECK(lib.store.entries["n0"] == writeMidiMapFile(named(classicMidiMap(), "MY OXYGEN")));
  CHECK(lib("save", "\"name\":\"   \"") == "{\"error\":\"name\"}");
  CHECK(lib("save") == "{\"error\":\"name\"}");
  // import: under the file's name or another; never over a preset unasked
  const std::string text = "\"text\":" + jsonQuote(kOxygenFile);
  CHECK(lib("import", text) == "{\"error\":\"exists\",\"name\":\"MY OXYGEN\"}");
  CHECK(lib("import", text + ",\"name\":\"a second\"") == "{\"name\":\"a second\"}");
  CHECK(lib("import", text + ",\"replace\":true") == "{\"name\":\"My Oxygen\"}");
  CHECK(lib.store.entries["n0"] == kOxygenFile);
  CHECK(lib("import", "\"text\":\"{}\"") == "{\"error\":\"malformed\"}");
  CHECK(lib.names() == "[VSX-8 classic],a second,My Oxygen");
  // factory presets cannot be replaced, renamed or deleted, under any spelling
  const std::string factory = "{\"error\":\"factory\",\"name\":\"VSX-8 classic\"}";
  CHECK(lib("save", "\"name\":\"vsx-8 CLASSIC\",\"replace\":true") == factory);
  CHECK(lib("import", "\"replace\":true,\"text\":" + jsonQuote(writeMidiMapFile(classicMidiMap()))) == factory);
  CHECK(lib("rename", "\"name\":\"VSX-8 classic\",\"to\":\"Mine\"") == factory);
  CHECK(lib("rename", "\"name\":\"a second\",\"to\":\"VSX-8 classic\"") == factory);
  CHECK(lib("delete", "\"name\":\"VSX-8 classic\"") == factory);
  // rename: free names, and another spelling of the own name
  CHECK(lib("rename", "\"name\":\"a second\",\"to\":\"my oxygen\"") == "{\"error\":\"exists\",\"name\":\"My Oxygen\"}");
  CHECK(lib("rename", "\"name\":\"A SECOND\",\"to\":\"A Second\"") == "{\"name\":\"A Second\",\"from\":\"a second\"}");
  CHECK(lib("rename", "\"name\":\"A Second\",\"to\":\"../../x\"") == "{\"name\":\"../../x\",\"from\":\"A Second\"}");
  CHECK(lib.store.fileName == "______x");  // the file name asked for is safe
  CHECK(lib("rename", "\"name\":\"../../x\",\"to\":\" \"") == "{\"error\":\"name\"}");
  CHECK(lib("rename", "\"name\":\"gone\",\"to\":\"x\"") == "{\"error\":\"missing\"}");
  // get and export
  CHECK(lib("get", "\"name\":\"my oxygen\"") == "{\"name\":\"My Oxygen\",\"text\":" + jsonQuote(kOxygenFile) + "}");
  CHECK(lib("export", "\"name\":\"My Oxygen\"") == "{\"file\":\"My Oxygen.vsx8midi\"," + text + "}");
  CHECK(lib("export") == "{\"file\":\"VSX-8 classic.vsx8midi\",\"text\":" + jsonQuote(writeMidiMapFile(classicMidiMap())) + "}");
  CHECK(lib("export", "\"name\":\"gone\"") == "{\"error\":\"missing\"}");
  // delete
  CHECK(lib("delete", "\"name\":\"../../x\"") == "{\"name\":\"../../x\"}");
  CHECK(lib("delete", "\"name\":\"../../x\"") == "{\"error\":\"missing\"}");
  CHECK(lib.names() == "[VSX-8 classic],My Oxygen");
  // damaged entries, and ones whose name is taken, are left out and left alone
  lib.store.entries["z1"] = "damaged";
  lib.store.entries["z2"] = writeMidiMapFile(named(MidiMap{}, "vsx-8 classic"));
  lib.store.entries["z3"] = writeMidiMapFile(named(MidiMap{}, "MY oxygen"));
  CHECK(lib.names() == "[VSX-8 classic],My Oxygen");
  CHECK(lib("save", "\"name\":\"B\"") == "{\"name\":\"B\"}");
  CHECK(lib.store.entries["z1"] == "damaged");
  // storage that fails: factory presets and the export of the active map still work
  lib.store.broken = true;
  const std::string storage = "{\"error\":\"storage\",\"detail\":\"/some/where\"}";
  CHECK(lib.names() == "[VSX-8 classic]");
  CHECK(lib("list").find("],\"error\":\"storage\",\"detail\":\"/some/where\"}") != std::string::npos);
  CHECK(lib("get", "\"name\":\"VSX-8 classic\"").find("\"text\"") != std::string::npos);
  CHECK(lib("export").find("\"text\"") != std::string::npos);
  CHECK(lib("get", "\"name\":\"My Oxygen\"") == storage);
  CHECK(lib("save", "\"name\":\"C\"") == storage);
  CHECK(lib("rename", "\"name\":\"B\",\"to\":\"C\"") == storage);
  CHECK(lib("delete", "\"name\":\"B\"") == storage);
  CHECK(lib("nothing") == "{\"error\":\"malformed\"}");
}

TEST_CASE("AC-D4.2 controller-map export names", "[files][D4][M5]") {
  auto file = [](const char* name) { return midiMapExportName(named(MidiMap{}, name)) + ".vsx8midi"; };
  CHECK(file("My Oxygen") == "My Oxygen.vsx8midi");
  CHECK(file("a/b:c.d") == "a_b_c_d.vsx8midi");
  CHECK(file("???") == "MIDI map.vsx8midi");
  CHECK(file("nul") == "nul_.vsx8midi");
  // a map without a name (from a damaged state) is written as one that can be read back
  MidiMap m;
  REQUIRE(readMidiMapFile(writeMidiMapFile(MidiMap{}), m));
  CHECK(std::string(m.name) == "MIDI map");
}
