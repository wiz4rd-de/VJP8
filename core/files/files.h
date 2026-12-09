// Patch and bank files (SPEC §4.6, R-D3, R-D4).
#pragma once

#include <string>

#include "vjp8/types.h"

namespace vjp8 {

constexpr size_t kMaxFileBytes = 1u << 20;  // a larger file is malformed (§4.6)
constexpr int kFileVersion = 2;              // "vjp8" of the files written; version 1 is read and migrated (§4.6)

// Version-1 files and state (§4.6, §4.7): a B6 equal to one of the 37 old snap bytes
// round(s x 255/36) becomes the snap byte of the same step s under the firmware table (R-E3);
// other bytes are kept.
uint8_t migrateVco2RangeV1(uint8_t b6);
void migrateVco2RangeV1(Patch& p);

extern const char* const kSwitchKeys[kNumSwitches];

// Strict readers: false when the file is malformed (§4.6 Reading).
bool readPatchFile(const std::string& text, Slot& out);
bool readBankFile(const std::string& text, Bank& out);

// Canonical writers (R-D3): UTF-8, 2-space indent, keys in §4.6/§4.1 order, LF, final newline.
std::string writePatchFile(const Slot& slot);
std::string writeBankFile(const Bank& bank);

}  // namespace vjp8
