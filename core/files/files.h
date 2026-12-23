// Patch, bank and controller-map files (SPEC §4.6, R-D3, R-D4).
#pragma once

#include <string>

#include "panel/controls.h"
#include "vsx8/types.h"

namespace vsx8 {

constexpr size_t kMaxFileBytes = 1u << 20;  // a larger file is malformed (§4.6)
constexpr int kFileVersion = 2;              // "vsx8" of the files written; version 1 is read and migrated (§4.6)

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

// `.vsx8midi` controller-map files. The reader is strict: a reserved or repeated CC, an unknown or
// repeated control, a mode the control does not have or an empty name make the file malformed, and
// `out` stays unchanged. A map without a name is written as kUnnamedMap, so the file can be read back.
constexpr int kMidiMapFileVersion = 1;
extern const char* const kUnnamedMap;
bool readMidiMapFile(const std::string& text, MidiMap& out);
std::string writeMidiMapFile(const MidiMap& map);
// Names a map: §4.4 with 24 characters. False when nothing is left; the map then keeps its name.
bool setMidiMapName(MidiMap& map, const std::string& utf8);
// §4.6 export name (without the extension).
std::string midiMapExportName(const MidiMap& map);

}  // namespace vsx8
