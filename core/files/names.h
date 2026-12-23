// Patch names (SPEC §4.4): normalisation and export file names.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "vsx8/types.h"

namespace vsx8 {

// UTF-8 -> code points (each invalid byte becomes U+FFFD).
std::vector<uint32_t> utf8Decode(const std::string& s);
// Unicode Normalization Form C.
std::vector<uint32_t> toNfc(const std::vector<uint32_t>& cps);
// §4.4: NFC; each character outside 0x20-0x7E becomes one '?'; truncate to `max`; remove trailing spaces.
std::string normalizeText(const std::string& utf8, int max);
// A patch name: normalizeText with 12 characters.
Name normalizeName(const std::string& utf8);
// §4.6 export name of a file without the extension: safe on every file system; `fallback` when nothing
// of the name is left.
std::string exportName(const std::string& name, const char* fallback);
std::string patchExportName(const Name& name);

}  // namespace vsx8
