// A small strict JSON reader and string quoting (files, the UI bridge).
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace vsx8 {

struct JVal {
  enum Type { Null, Bool, Int, Num, Str, Arr, Obj } type = Null;
  bool b = false;
  int64_t i = 0;
  double d = 0.0;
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

// A text with more values is refused: 1 MiB of small values would need more memory than the web build has.
// The largest file VSX-8 writes, a bank, has fewer than 3000.
constexpr int kMaxJsonValues = 100000;

// One JSON value with surrounding whitespace; false when malformed.
bool parseJson(const std::string& text, JVal& out);
// A JSON string literal; bytes 0x00-0x1F, '"' and '\\' are escaped, other bytes copied (UTF-8).
std::string jsonQuote(const std::string& s);

}  // namespace vsx8
