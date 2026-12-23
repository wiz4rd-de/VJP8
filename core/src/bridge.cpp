#include "src/bridge.h"

#include <cstdio>
#include <cstring>
#include <memory>

#include "files/files.h"
#include "files/json.h"
#include "files/names.h"
#include "panel/format.h"

namespace vsx8 {

namespace {

const char* const kPerfKeys[static_cast<int>(PerfId::Count)] = {
    "keyMode",   "splitPoint", "panelMode", "assign",     "holdLower", "holdUpper",  "arpMode",
    "arpRange",  "arpRate",    "arpClock",  "portaTime",  "portaMode", "bendVco",    "bendVcf",
    "bendVco1Sw", "bendVco2Sw", "bendVcfSw", "modVco",    "modVcf",    "modVcoSw",   "modVcfSw",
    "modRise",   "balance",    "tune",      "volume",     "midiChannel", "omni",     "memProtect"};
const char* const kSettingKeys[static_cast<int>(SettingId::Count)] = {
    "kcvBits", "variation", "routing", "velocity", "extClockDiv", "oversample", "keyboardPlay", "zoom"};
// The continuous performance controls with tooltips and typed entry, and their settings.
struct PerfCtl {
  const char* key;
  Ctl ctl;
  PerfId id;
};
const PerfCtl kPerfCtls[] = {{"volume", Ctl::Volume, PerfId::Volume},   {"balance", Ctl::Balance, PerfId::Balance},
                             {"arpRate", Ctl::ArpRate, PerfId::ArpRate}, {"tune", Ctl::Tune, PerfId::Tune},
                             {"bendVco", Ctl::BendVco, PerfId::BendVco}, {"bendVcf", Ctl::BendVcf, PerfId::BendVcf},
                             {"modVco", Ctl::ModVco, PerfId::ModVco},   {"modVcf", Ctl::ModVcf, PerfId::ModVcf},
                             {"modRise", Ctl::ModRise, PerfId::ModRise}, {"portaTime", Ctl::Porta, PerfId::PortaTime}};

int perfValue(const Perf& f, int i) {
  const uint8_t v[static_cast<int>(PerfId::Count)] = {
      f.keyMode,  f.splitPoint, f.panelMode, f.assign,     f.holdLower,  f.holdUpper,  f.arpMode,
      f.arpRange, f.arpRate,    f.arpClock,  f.portaTime,  f.portaMode,  f.bendVco,    f.bendVcf,
      f.bendVco1Sw, f.bendVco2Sw, f.bendVcfSw, f.modVco,   f.modVcf,     f.modVcoSw,   f.modVcfSw,
      f.modRise,  f.balance,    f.tune,      f.volume,     f.midiChannel, f.omni,      f.memProtect};
  return v[i];
}

std::string q(const std::string& s) { return jsonQuote(s); }

std::string halfJson(const HalfBuffer& h) {
  std::string o = "{\"b\":[";
  for (int i = 0; i < kNumBytes; ++i) o += (i ? "," : "") + std::to_string(h.patch.b[i]);
  o += "],\"w\":[";
  for (int i = 0; i < kNumSwitches; ++i) o += (i ? "," : "") + std::to_string(h.patch.sw(i));
  o += "],\"v\":[";
  for (int i = 0; i < kNumBytes; ++i) o += (i ? "," : "") + q(valueText(patchCtl(i), h.patch.b[i]));
  o += "],\"e\":[";
  for (int i = 0; i < kNumBytes; ++i) o += (i ? "," : "") + q(engineText(patchCtl(i), h.patch.b[i]));
  o += "],\"name\":" + q(h.name.c) + ",\"slot\":" + std::to_string(h.slot) +
       ",\"edited\":" + (h.edited ? "true" : "false") + ",\"manual\":" + (h.manual ? "true" : "false") + "}";
  return o;
}

int perfIdOf(const std::string& key) {
  for (int i = 0; i < static_cast<int>(PerfId::Count); ++i)
    if (key == kPerfKeys[i]) return i;
  return -1;
}
int settingIdOf(const std::string& key) {
  for (int i = 0; i < static_cast<int>(SettingId::Count); ++i)
    if (key == kSettingKeys[i]) return i;
  return -1;
}

}  // namespace

std::string midiMapJson(const MidiMap& map) {
  std::string o = "{\"name\":" + q(map.name) + ",\"map\":{";
  int ccs[CTL_COUNT];
  for (int& cc : ccs) cc = -1;
  for (int cc = 0; cc < kNumCcs; ++cc)
    if (map.control[cc] < CTL_COUNT) ccs[map.control[cc]] = cc;
  bool first = true;
  for (int c = CTL_NONE + 1; c < CTL_COUNT; ++c) {
    if (ccs[c] < 0) continue;
    o += (first ? "" : ",") + q(controlKey(c)) + ":{\"cc\":" + std::to_string(ccs[c]) +
         ",\"mode\":" + q(midiModeKey(map.mode[ccs[c]])) + "}";
    first = false;
  }
  return o + "}}";
}

std::string ViewEncoder::encode(const Snapshot& s, bool complete) {
  std::map<std::string, std::string> cur;
  const Model& m = s.model;
  cur["upper"] = halfJson(m.half[kUpper]);
  cur["lower"] = halfJson(m.half[kLower]);
  {
    std::string o = "{";
    for (int i = 0; i < static_cast<int>(PerfId::Count); ++i)
      o += (i ? ",\"" : "\"") + std::string(kPerfKeys[i]) + "\":" + std::to_string(perfValue(m.perf, i));
    cur["perf"] = o + "}";
  }
  {
    std::string o = "{";
    bool first = true;
    for (const PerfCtl& p : kPerfCtls) {
      const int b = perfValue(m.perf, static_cast<int>(p.id));
      o += (first ? "\"" : ",\"") + std::string(p.key) + "\":{\"v\":" + q(valueText(p.ctl, b)) +
           ",\"e\":" + q(engineText(p.ctl, b)) + "}";
      first = false;
    }
    cur["perfText"] = o + "}";
  }
  {
    const Settings& st = m.settings;
    cur["settings"] = "{\"kcvBits\":" + std::to_string(st.kcvBits) + ",\"variation\":" + std::to_string(st.variationPct) +
                      ",\"routing\":" + std::to_string(st.routing == Routing::Split ? 1 : 0) +
                      ",\"velocity\":" + (st.velocityToVca ? "1" : "0") +
                      ",\"extClockDiv\":" + std::to_string(st.extClockDiv) +
                      ",\"oversample\":" + std::to_string(st.oversample) +
                      ",\"keyboardPlay\":" + std::to_string(m.keyboardPlay) + ",\"zoom\":" + std::to_string(m.zoom) + "}";
  }
  {
    static const char* msgs[] = {"", "Pr", "Er", "ok", "rE"};
    std::string o = "{\"d\":[";
    for (int i = 0; i < 4; ++i) o += (i ? "," : "") + q(s.view.digit[i] ? std::string(1, s.view.digit[i]) : std::string());
    o += "],\"dp\":[";
    for (int i = 0; i < 4; ++i) o += (i ? "," : "") + std::string(s.view.dp[i] ? "true" : "false");
    o += "],\"msg\":" + q(msgs[static_cast<int>(s.view.msg)]) + "}";
    cur["display"] = o;
  }
  {
    std::string leds;
    for (bool b : s.view.led) leds.push_back(b ? '1' : '0');
    cur["leds"] = q(leds);
  }
  {
    std::string o = "[";
    for (int i = 0; i < kNumSlots; ++i) o += (i ? "," : "") + q(m.bank.slots[i].name.c);
    cur["names"] = o + "]";
    o = "[";
    for (int i = 0; i < kNumPresets; ++i) {
      const Preset& p = m.bank.presets[i];
      o += (i ? ",[" : "[") + std::to_string(p.keyMode) + "," + std::to_string(p.lower) + "," + std::to_string(p.upper) + "]";
    }
    cur["presets"] = o + "]";
  }
  cur["lastPreset"] = std::to_string(m.lastPreset);
  {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.4f", s.lever);
    cur["lever"] = buf;
  }
  cur["pad"] = s.padHeld ? "true" : "false";
  cur["pedal"] = s.pedalDown ? "true" : "false";
  cur["splitLearn"] = s.splitLearn ? "true" : "false";
  cur["writeArmed"] = s.writeArmed ? "true" : "false";
  cur["pending"] = std::to_string(s.pendingDigit);
  cur["midiMap"] = midiMapJson(m.midiMap);
  {
    const MidiLearn& l = s.learn;
    std::string o = "{\"armed\":" + q(controlKey(l.armed)) + ",\"result\":";
    if (l.control == CTL_NONE) o += "null";
    else
      o += "{\"n\":" + std::to_string(l.count) + ",\"control\":" + q(controlKey(l.control)) +
           ",\"cc\":" + std::to_string(l.cc) + ",\"mode\":" + q(midiModeKey(l.mode)) +
           ",\"lost\":" + q(controlKey(l.lost)) + "}";
    cur["midiLearn"] = o + "}";
  }

  if (complete) last_.clear();
  std::string out;
  for (const auto& kv : cur) {
    auto it = last_.find(kv.first);
    if (it != last_.end() && it->second == kv.second) continue;
    out += ",\"" + kv.first + "\":" + kv.second;
  }
  last_ = std::move(cur);
  if (out.empty()) return "";
  return std::string("{\"t\":\"view\",\"full\":") + (complete ? "true" : "false") + out + "}";
}

std::string loadFileText(Instrument& inst, const std::string& fileName, const std::string& text, int requestId) {
  auto endsWith = [&](const char* ext) {
    const size_t n = std::strlen(ext);
    if (fileName.size() < n) return false;
    for (size_t i = 0; i < n; ++i)
      if (std::tolower(static_cast<unsigned char>(fileName[fileName.size() - n + i])) != ext[i]) return false;
    return true;
  };
  Command err;
  err.type = CmdType::FileError;
  bool ok = false;
  if (text.size() <= kMaxFileBytes) {
    if (endsWith(".vsx8bank") || endsWith(".vjp8bank")) {  // .vjp8*: files from before the rename (D-124)
      std::unique_ptr<Bank> b(new Bank);
      if (readBankFile(text, *b)) {
        if (!inst.postBankLoad(*b, requestId)) return "busy";
        ok = true;
      }
    } else if (endsWith(".vsx8") || endsWith(".vjp8")) {
      Slot s;
      if (readPatchFile(text, s)) {
        if (!inst.postPatchLoad(s, requestId)) return "busy";
        ok = true;
      }
    }
  }
  if (!ok) {
    inst.post(err);
    return "malformed";
  }
  return "loaded";
}

UiRequest handleUiMessage(Instrument& inst, const std::string& json) {
  UiRequest r;
  JVal v;
  if (!parseJson(json, v) || v.type != JVal::Obj) {
    r.kind = UiRequest::Malformed;
    return r;
  }
  auto str = [&](const char* k) {
    const JVal* x = v.get(k);
    return x && x->type == JVal::Str ? x->s : std::string();
  };
  auto num = [&](const char* k, double def = 0.0) {
    const JVal* x = v.get(k);
    if (!x) return def;
    if (x->type == JVal::Int) return static_cast<double>(x->i);
    if (x->type == JVal::Num) return x->d;
    if (x->type == JVal::Bool) return x->b ? 1.0 : 0.0;
    return def;
  };
  auto flag = [&](const char* k) { return num(k) != 0.0; };
  const std::string t = str("t");
  Command c;
  if (t == "field") {
    c.type = CmdType::PatchField;
    c.source = Source::Panel;
    c.a = 2;
    c.b = static_cast<int>(num("f"));
    c.c = static_cast<int>(num("v"));
    inst.post(c);
  } else if (t == "perf") {
    const int id = perfIdOf(str("id"));
    if (id < 0) {
      r.kind = UiRequest::Malformed;
      return r;
    }
    c.type = CmdType::Perf;
    c.source = flag("panel") ? Source::Panel : Source::Ui;
    c.a = id;
    c.c = static_cast<int>(num("v"));
    inst.post(c);
  } else if (t == "typed") {
    // A typed value (R-U1): a patch byte (ctl 0..23, panel half) or a performance control by key.
    const std::string key = str("ctl");
    if (key.empty()) {
      const int f = static_cast<int>(num("ctl", -1));
      if (f < 0 || f >= kNumBytes) return r;
      const int b = parseTyped(patchCtl(f), str("text"));
      if (b < 0) return r;  // not a number: revert
      c.type = CmdType::PatchField;
      c.source = Source::Panel;
      c.a = 2;
      c.b = f;
      c.c = b;
      inst.post(c);
    } else {
      for (const PerfCtl& p : kPerfCtls)
        if (key == p.key) {
          const int b = parseTyped(p.ctl, str("text"));
          if (b < 0) return r;
          c.type = CmdType::Perf;
          c.source = Source::Panel;
          c.a = static_cast<int>(p.id);
          c.c = b;
          inst.post(c);
        }
    }
  } else if (t == "btn") {
    c.type = CmdType::Button;
    c.source = Source::Panel;
    c.a = static_cast<int>(num("b"));
    c.flags = flag("shift") ? 1 : 0;
    inst.post(c);
  } else if (t == "note") {
    c.type = CmdType::Note;
    c.source = Source::Ui;
    c.a = 0xFF00;  // the computer keyboard
    c.b = static_cast<int>(num("n"));
    c.c = flag("on") ? std::max(1, std::min(127, static_cast<int>(num("v", 100)))) : 0;
    inst.post(c);
  } else if (t == "lever") {
    c.type = CmdType::Lever;
    c.source = flag("panel") ? Source::Panel : Source::Ui;
    c.c = static_cast<int>(std::max(-1.0, std::min(1.0, num("v"))) * 1e6);
    c.flags = flag("drag") ? 1 : 0;
    inst.post(c);
  } else if (t == "pad") {
    c.type = CmdType::PadSource;
    c.a = static_cast<int>(num("src"));
    c.source = c.a <= 1 ? Source::Panel : Source::Ui;
    c.c = flag("on") ? 1 : 0;
    inst.post(c);
  } else if (t == "pedal") {
    c.type = CmdType::PedalSource;
    c.c = flag("on") ? 1 : 0;
    inst.post(c);
  } else if (t == "setting") {
    const int id = settingIdOf(str("id"));
    if (id < 0) {
      r.kind = UiRequest::Malformed;
      return r;
    }
    c.type = CmdType::Setting;
    c.a = id;
    c.c = static_cast<int>(num("v"));
    inst.post(c);
  } else if (t == "select") {
    c.type = CmdType::SelectSlot;
    c.a = 2;
    c.b = static_cast<int>(num("slot"));
    inst.post(c);
  } else if (t == "recall") {
    c.type = CmdType::RecallPreset;
    c.a = static_cast<int>(num("p"));
    inst.post(c);
  } else if (t == "copy") {
    c.type = CmdType::CopySlot;
    c.a = static_cast<int>(num("from"));
    c.b = static_cast<int>(num("to"));
    c.c = static_cast<int>(num("req"));
    inst.post(c);
  } else if (t == "toEdit") {
    c.type = CmdType::SlotToEdit;
    c.a = static_cast<int>(num("slot"));
    inst.post(c);
  } else if (t == "rename") {
    c.type = CmdType::Rename;
    c.a = static_cast<int>(num("slot"));
    c.c = static_cast<int>(num("req"));
    const Name n = normalizeName(str("name"));
    std::memcpy(c.text, n.c, kNameMax);
    inst.post(c);
  } else if (t == "midi") {
    const JVal* b = v.get("bytes");
    if (!b || b->type != JVal::Arr) {
      r.kind = UiRequest::Malformed;
      return r;
    }
    c.type = CmdType::Midi;
    c.source = Source::Midi;
    c.a = static_cast<int>(num("port"));
    size_t i = 0;
    while (i < b->arr.size()) {
      int n = 0;
      for (; n < 16 && i < b->arr.size(); ++n, ++i) c.text[n] = static_cast<char>(b->arr[i].i & 0xFF);
      c.b = n;
      inst.post(c);
    }
  } else if (t == "midiLearn" || t == "midiClear" || t == "midiMode") {
    const JVal* k = v.get("control");
    const std::string key = str("control");
    const int id = controlId(key.c_str());
    const bool cancel = t == "midiLearn" && k && k->type == JVal::Str && key.empty();
    c.type = t == "midiLearn" ? CmdType::LearnCc : t == "midiClear" ? CmdType::ClearCc : CmdType::CcMode;
    c.a = id;
    if (t == "midiMode") c.b = midiModeId(str("mode").c_str());
    if ((id == CTL_NONE && !cancel) || (t == "midiMode" && !controlHasMode(id, c.b))) {
      r.kind = UiRequest::Malformed;
      return r;
    }
    inst.post(c);
  } else if (t == "midiMapLoad") {
    MidiMap m;
    r.kind = UiRequest::LoadFile;
    r.requestId = static_cast<int>(num("req"));
    r.type = !readMidiMapFile(str("text"), m) ? "malformed" : inst.postMapLoad(m) ? "loaded" : "busy";
  } else if (t == "midiMapName") {
    MidiMap m;
    if (!setMidiMapName(m, str("name"))) {
      r.kind = UiRequest::Malformed;
      return r;
    }
    c.type = CmdType::NameMap;
    std::memcpy(c.text, m.name, kMapNameMax);
    inst.post(c);
  } else if (t == "fileError") {
    c.type = CmdType::FileError;
    inst.post(c);
  } else if (t == "exportDone") {
    c.type = CmdType::ExportDone;
    inst.post(c);
  } else if (t == "loadFile") {
    r.kind = UiRequest::LoadFile;
    r.name = str("name");
    r.requestId = static_cast<int>(num("req"));
    r.type = loadFileText(inst, r.name, str("text"), r.requestId);
  } else if (t == "exportBank") {
    r.kind = UiRequest::ExportBank;
  } else if (t == "exportPatch") {
    r.kind = UiRequest::ExportPatch;
  } else if (!t.empty()) {
    r.kind = UiRequest::Wrapper;
    r.type = t;
    r.name = str("name");
    r.text = json;
  } else {
    r.kind = UiRequest::Malformed;
  }
  return r;
}

}  // namespace vsx8
