#include "files/files.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "files/json.h"
#include "files/names.h"
#include "jp/laws.h"

namespace vsx8 {

const char* const kSwitchKeys[kNumSwitches] = {"lfo_wave", "mod_dest",  "pwm_mode",  "vco1_range", "vco1_wave",
                                               "sync",     "vco2_mode", "vco2_wave", "vcf_slope",  "vcf_env_sel",
                                               "vca_lfo",  "env1_kf",   "env1_pol",  "env2_kf"};

namespace {

bool intIn(const JVal* v, int64_t lo, int64_t hi, int& out) {
  if (!v || v->type != JVal::Int || v->i < lo || v->i > hi) return false;
  out = static_cast<int>(v->i);
  return true;
}

bool readPatchObject(const JVal& o, Slot& out) {
  if (o.type != JVal::Obj) return false;
  const JVal* name = o.get("name");
  const JVal* bytes = o.get("bytes");
  const JVal* sw = o.get("switches");
  if (!name || name->type != JVal::Str) return false;
  if (!bytes || bytes->type != JVal::Arr || bytes->arr.size() != kNumBytes) return false;
  if (!sw || sw->type != JVal::Obj) return false;
  Slot s;
  for (int i = 0; i < kNumBytes; ++i) {
    int v;
    if (!intIn(&bytes->arr[static_cast<size_t>(i)], 0, 255, v)) return false;
    s.patch.b[i] = static_cast<uint8_t>(v);
  }
  for (int i = 0; i < kNumSwitches; ++i) {
    int v;
    if (!intIn(sw->get(kSwitchKeys[i]), 0, 255, v)) return false;
    s.patch.w[i] = static_cast<uint8_t>(v);  // stored as given; read as 0 when out of range (§4.1)
  }
  s.name = normalizeName(name->s);
  out = s;
  return true;
}

bool parseTop(const std::string& text, JVal& root, int& version) {
  if (text.empty() || text.size() > kMaxFileBytes) return false;
  if (!parseJson(text, root) || root.type != JVal::Obj) return false;
  const JVal* v = root.get("vsx8");
  if (!v) v = root.get("vjp8");  // the version key of files written before the rename (D-124)
  return intIn(v, 1, kFileVersion, version);
}

// ------------------------------------------------------------------ writer

void quote(std::string& out, const char* s) {
  out.push_back('"');
  for (const char* p = s; *p; ++p) {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c == '"' || c == '\\') {
      out.push_back('\\');
      out.push_back(static_cast<char>(c));
    } else if (c < 0x20) {
      static const char* hex = "0123456789abcdef";
      out += "\\u00";
      out.push_back(hex[c >> 4]);
      out.push_back(hex[c & 15]);
    } else {
      out.push_back(static_cast<char>(c));
    }
  }
  out.push_back('"');
}

void writePatchBody(std::string& o, const Slot& s, const std::string& ind) {
  o += ind + "\"name\": ";
  quote(o, s.name.c);
  o += ",\n" + ind + "\"bytes\": [\n";
  for (int i = 0; i < kNumBytes; ++i) {
    o += ind + "  " + std::to_string(s.patch.b[i]);
    o += i + 1 < kNumBytes ? ",\n" : "\n";
  }
  o += ind + "],\n" + ind + "\"switches\": {\n";
  for (int i = 0; i < kNumSwitches; ++i) {
    o += ind + "  ";
    quote(o, kSwitchKeys[i]);
    o += ": " + std::to_string(s.patch.w[i]);
    o += i + 1 < kNumSwitches ? ",\n" : "\n";
  }
  o += ind + "}\n";
}

}  // namespace

uint8_t migrateVco2RangeV1(uint8_t b6) {
  for (int s = 0; s <= 36; ++s)
    if (b6 == (s * 255 + 18) / 36) return static_cast<uint8_t>(law::vco2RangeSnap(s));  // round half up
  return b6;
}

void migrateVco2RangeV1(Patch& p) { p.b[B_VCO2_RANGE] = migrateVco2RangeV1(p.b[B_VCO2_RANGE]); }

bool readPatchFile(const std::string& text, Slot& out) {
  JVal root;
  int version;
  if (!parseTop(text, root, version)) return false;
  if (!readPatchObject(root, out)) return false;
  if (version == 1) migrateVco2RangeV1(out.patch);
  return true;
}

bool readBankFile(const std::string& text, Bank& out) {
  JVal root;
  int version;
  if (!parseTop(text, root, version)) return false;
  const JVal* patches = root.get("patches");
  const JVal* presets = root.get("presets");
  if (!patches || patches->type != JVal::Arr || patches->arr.size() != kNumSlots) return false;
  if (!presets || presets->type != JVal::Arr || presets->arr.size() != kNumPresets) return false;
  std::unique_ptr<Bank> b(new Bank);
  for (int i = 0; i < kNumSlots; ++i)
    if (!readPatchObject(patches->arr[static_cast<size_t>(i)], b->slots[i])) return false;
  for (int i = 0; i < kNumPresets; ++i) {
    const JVal& p = presets->arr[static_cast<size_t>(i)];
    if (p.type != JVal::Obj) return false;
    int km, lo, up;
    if (!intIn(p.get("key_mode"), 0, 2, km) || !intIn(p.get("lower"), 1, 64, lo) || !intIn(p.get("upper"), 1, 64, up))
      return false;
    b->presets[i] = Preset{static_cast<uint8_t>(km), static_cast<uint8_t>(lo), static_cast<uint8_t>(up)};
  }
  if (version == 1)
    for (Slot& s : b->slots) migrateVco2RangeV1(s.patch);
  out = *b;
  return true;
}

std::string writePatchFile(const Slot& slot) {
  std::string o = "{\n  \"vsx8\": " + std::to_string(kFileVersion) + ",\n";
  writePatchBody(o, slot, "  ");
  o += "}\n";
  return o;
}

std::string writeBankFile(const Bank& bank) {
  std::string o = "{\n  \"vsx8\": " + std::to_string(kFileVersion) + ",\n  \"patches\": [\n";
  for (int i = 0; i < kNumSlots; ++i) {
    o += "    {\n";
    writePatchBody(o, bank.slots[i], "      ");
    o += i + 1 < kNumSlots ? "    },\n" : "    }\n";
  }
  o += "  ],\n  \"presets\": [\n";
  for (int i = 0; i < kNumPresets; ++i) {
    const Preset& p = bank.presets[i];
    o += "    {\n      \"key_mode\": " + std::to_string(p.keyMode) + ",\n      \"lower\": " + std::to_string(p.lower) +
         ",\n      \"upper\": " + std::to_string(p.upper) + "\n    }";
    o += i + 1 < kNumPresets ? ",\n" : "\n";
  }
  o += "  ]\n}\n";
  return o;
}

}  // namespace vsx8
