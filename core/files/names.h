// Patch names (SPEC §4.4): normalisation and export file names.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "vjp8/types.h"

namespace vjp8 {

// UTF-8 -> code points (each invalid byte becomes U+FFFD).
std::vector<uint32_t> utf8Decode(const std::string& s);
// Unicode Normalization Form C.
std::vector<uint32_t> toNfc(const std::vector<uint32_t>& cps);
// §4.4: NFC; each character outside 0x20-0x7E becomes one '?'; truncate to 12; remove trailing spaces.
Name normalizeName(const std::string& utf8);
// §4.6 export name of a patch file (without the extension).
std::string patchExportName(const Name& name);

}  // namespace vjp8
