#include "files/files.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "files/names.h"

namespace vjp8 {

const char* const kSwitchKeys[kNumSwitches] = {"lfo_wave", "mod_dest",  "pwm_mode",  "vco1_range", "vco1_wave",
                                               "sync",     "vco2_mode", "vco2_wave", "vcf_slope",  "vcf_env_sel",
                                               "vca_lfo",  "env1_kf",   "env1_pol",  "env2_kf"};

namespace {

// ------------------------------------------------------------------ a small strict JSON reader

struct JVal {
  enum Type { Null, Bool, Int, Num, Str, Arr, Obj } type = Null;
  bool b = false;
  int64_t i = 0;
  std::string s;
  std::vector<JVal> arr;
  std::vector<std::pair<std::string, JVal>> obj;

  const JVal* get(const char* key) const {
    const JVal* found = nullptr;
    for (const auto& kv : obj)
      if (kv.first == key) found = &kv.second;  // the last of duplicate keys wins (as JSON.parse)
    return found;
  }
};

class Parser {
 public:
  explicit Parser(const std::string& t) : t_(t) {}
  bool parse(JVal& v) {
    ws();
    if (!value(v, 0)) return false;
    ws();
    return p_ == t_.size();
  }

 private:
  void ws() {
    while (p_ < t_.size() && (t_[p_] == ' ' || t_[p_] == '\t' || t_[p_] == '\n' || t_[p_] == '\r')) ++p_;
  }
  bool lit(const char* w) {
    const size_t n = std::strlen(w);
    if (t_.compare(p_, n, w) != 0) return false;
    p_ += n;
    return true;
  }
  bool value(JVal& v, int depth) {
    if (depth > 64 || p_ >= t_.size()) return false;
    const char c = t_[p_];
    if (c == '{') return object(v, depth);
    if (c == '[') return array(v, depth);
    if (c == '"') {
      v.type = JVal::Str;
      return string(v.s);
    }
    if (c == 't') {
      v.type = JVal::Bool;
      v.b = true;
      return lit("true");
    }
    if (c == 'f') {
      v.type = JVal::Bool;
      return lit("false");
    }
    if (c == 'n') return lit("null");
    return number(v);
  }
  bool object(JVal& v, int depth) {
    v.type = JVal::Obj;
    ++p_;
    ws();
    if (p_ < t_.size() && t_[p_] == '}') {
      ++p_;
      return true;
    }
    for (;;) {
      ws();
      std::string key;
      if (p_ >= t_.size() || t_[p_] != '"' || !string(key)) return false;
      ws();
      if (p_ >= t_.size() || t_[p_] != ':') return false;
      ++p_;
      ws();
      JVal child;
      if (!value(child, depth + 1)) return false;
      v.obj.emplace_back(std::move(key), std::move(child));
      ws();
      if (p_ >= t_.size()) return false;
      if (t_[p_] == ',') {
        ++p_;
        continue;
      }
      if (t_[p_] == '}') {
        ++p_;
        return true;
      }
      return false;
    }
  }
  bool array(JVal& v, int depth) {
    v.type = JVal::Arr;
    ++p_;
    ws();
    if (p_ < t_.size() && t_[p_] == ']') {
      ++p_;
      return true;
    }
    for (;;) {
      ws();
      JVal child;
      if (!value(child, depth + 1)) return false;
      v.arr.push_back(std::move(child));
      ws();
      if (p_ >= t_.size()) return false;
      if (t_[p_] == ',') {
        ++p_;
        continue;
      }
      if (t_[p_] == ']') {
        ++p_;
        return true;
      }
      return false;
    }
  }
  static void putUtf8(std::string& s, uint32_t cp) {
    if (cp < 0x80) {
      s.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
      s.push_back(static_cast<char>(0xC0 | (cp >> 6)));
      s.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
      s.push_back(static_cast<char>(0xE0 | (cp >> 12)));
      s.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      s.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
      s.push_back(static_cast<char>(0xF0 | (cp >> 18)));
      s.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
      s.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
      s.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
  }
  bool hex4(uint32_t& out) {
    if (p_ + 4 > t_.size()) return false;
    out = 0;
    for (int k = 0; k < 4; ++k) {
      const char c = t_[p_++];
      out <<= 4;
      if (c >= '0' && c <= '9') out |= static_cast<uint32_t>(c - '0');
      else if (c >= 'a' && c <= 'f') out |= static_cast<uint32_t>(c - 'a' + 10);
      else if (c >= 'A' && c <= 'F') out |= static_cast<uint32_t>(c - 'A' + 10);
      else return false;
    }
    return true;
  }
  bool string(std::string& out) {
    ++p_;  // opening quote
    while (p_ < t_.size()) {
      const unsigned char c = static_cast<unsigned char>(t_[p_++]);
      if (c == '"') return true;
      if (c < 0x20) return false;
      if (c != '\\') {
        out.push_back(static_cast<char>(c));
        continue;
      }
      if (p_ >= t_.size()) return false;
      const char e = t_[p_++];
      switch (e) {
        case '"': out.push_back('"'); break;
        case '\\': out.push_back('\\'); break;
        case '/': out.push_back('/'); break;
        case 'b': out.push_back('\b'); break;
        case 'f': out.push_back('\f'); break;
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        case 't': out.push_back('\t'); break;
        case 'u': {
          uint32_t cp;
          if (!hex4(cp)) return false;
          if (cp >= 0xD800 && cp < 0xDC00 && p_ + 6 <= t_.size() && t_[p_] == '\\' && t_[p_ + 1] == 'u') {
            const size_t save = p_;
            p_ += 2;
            uint32_t lo;
            if (hex4(lo) && lo >= 0xDC00 && lo < 0xE000) cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
            else p_ = save;
          }
          if (cp >= 0xD800 && cp < 0xE000) cp = 0xFFFD;  // a lone surrogate
          putUtf8(out, cp);
          break;
        }
        default: return false;
      }
    }
    return false;
  }
  bool number(JVal& v) {
    const size_t start = p_;
    if (p_ < t_.size() && t_[p_] == '-') ++p_;
    if (p_ >= t_.size()) return false;
    if (t_[p_] == '0') {
      ++p_;
    } else if (t_[p_] >= '1' && t_[p_] <= '9') {
      while (p_ < t_.size() && t_[p_] >= '0' && t_[p_] <= '9') ++p_;
    } else {
      return false;
    }
    bool integer = true;
    if (p_ < t_.size() && t_[p_] == '.') {
      integer = false;
      ++p_;
      if (p_ >= t_.size() || t_[p_] < '0' || t_[p_] > '9') return false;
      while (p_ < t_.size() && t_[p_] >= '0' && t_[p_] <= '9') ++p_;
    }
    if (p_ < t_.size() && (t_[p_] == 'e' || t_[p_] == 'E')) {
      integer = false;
      ++p_;
      if (p_ < t_.size() && (t_[p_] == '+' || t_[p_] == '-')) ++p_;
      if (p_ >= t_.size() || t_[p_] < '0' || t_[p_] > '9') return false;
      while (p_ < t_.size() && t_[p_] >= '0' && t_[p_] <= '9') ++p_;
    }
    if (!integer) {
      v.type = JVal::Num;
      return true;
    }
    const std::string digits = t_.substr(start, p_ - start);
    if (digits.size() > 12) {  // far out of any accepted range; kept as an out-of-range integer
      v.type = JVal::Int;
      v.i = digits[0] == '-' ? -1000000 : 1000000;
      return true;
    }
    v.type = JVal::Int;
    v.i = std::stoll(digits);
    return true;
  }

  const std::string& t_;
  size_t p_ = 0;
};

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

bool parseTop(const std::string& text, JVal& root) {
  if (text.empty() || text.size() > kMaxFileBytes) return false;
  Parser p(text);
  if (!p.parse(root) || root.type != JVal::Obj) return false;
  int version;
  return intIn(root.get("vjp8"), 1, 1, version);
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

bool readPatchFile(const std::string& text, Slot& out) {
  JVal root;
  if (!parseTop(text, root)) return false;
  return readPatchObject(root, out);
}

bool readBankFile(const std::string& text, Bank& out) {
  JVal root;
  if (!parseTop(text, root)) return false;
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
  out = *b;
  return true;
}

std::string writePatchFile(const Slot& slot) {
  std::string o = "{\n  \"vjp8\": 1,\n";
  writePatchBody(o, slot, "  ");
  o += "}\n";
  return o;
}

std::string writeBankFile(const Bank& bank) {
  std::string o = "{\n  \"vjp8\": 1,\n  \"patches\": [\n";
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

}  // namespace vjp8
