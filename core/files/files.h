// Patch and bank files (SPEC §4.6, R-D3, R-D4).
#pragma once

#include <string>

#include "vjp8/types.h"

namespace vjp8 {

constexpr size_t kMaxFileBytes = 1u << 20;  // a larger file is malformed (§4.6)

extern const char* const kSwitchKeys[kNumSwitches];

// Strict readers: false when the file is malformed (§4.6 Reading).
bool readPatchFile(const std::string& text, Slot& out);
bool readBankFile(const std::string& text, Bank& out);

// Canonical writers (R-D3): UTF-8, 2-space indent, keys in §4.6/§4.1 order, LF, final newline.
std::string writePatchFile(const Slot& slot);
std::string writeBankFile(const Bank& bank);

}  // namespace vjp8
