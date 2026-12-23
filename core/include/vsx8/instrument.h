// VSX-8 public API (SPEC §9.4). The signatures of Instrument are binding; the
// contents of Command, Event and StateBlob are the implementer's (§14).
#pragma once

#include <cstddef>
#include <cstdint>

#include "vsx8/types.h"

namespace vsx8 {

// Where a change comes from (R-S1, R-S2, R-S3).
enum class Source : uint8_t {
  Panel = 0,  // a front-panel control: panel input (glossary)
  Host = 1,   // host automation or a host program
  Midi = 2,   // MIDI received through midi() or a Midi command
  Ui = 3,     // the UI, but not panel input (overlays, computer keyboard, ...)
};

// Performance settings (§4.3), in table order.
enum class PerfId : uint8_t {
  KeyMode, SplitPoint, PanelMode, Assign, HoldLower, HoldUpper, ArpMode, ArpRange, ArpRate, ArpClock,
  PortaTime, PortaMode, BendVco, BendVcf, BendVco1Sw, BendVco2Sw, BendVcfSw, ModVco, ModVcf, ModVcoSw,
  ModVcfSw, ModRise, Balance, Tune, Volume, MidiChannel, Omni, MemProtect, Count
};

// Settings (§4.5) that live in the core's state.
enum class SettingId : uint8_t {
  KcvBits, Variation, Routing, VelocityToVca, ExtClockDiv, Oversample, KeyboardPlay, Zoom, Count
};

enum class CmdType : uint8_t {
  None = 0,
  PatchField,   // a: half (0 Upper, 1 Lower, 2 the panel half), b: field 0..37, c: value
  Perf,         // a: PerfId, c: value
  Setting,      // a: SettingId, c: value
  Tune,         // one computune pass at the next control boundary (F-12)
  Note,         // a: source (kSrcKeyboard, kSrcHost, or a MIDI port * 16 + channel), b: note, c: velocity (0 = off)
  Lever,        // c: lever x 1e6 (-1e6..1e6); flags bit 0: the mouse is dragging it (pitch bend ignored)
  PadSource,    // a: source bit (0 mouse, 1 Enter, 2 key 3), c: 1 held / 0 released
  PedalSource,  // a: source (0 = Space), c: 1 down / 0 up
  Midi,         // a: MIDI input port, b: byte count (<= 16), text: the bytes
  SelectSlot,   // a: half (0 Upper, 1 Lower, 2 the panel half), b: slot 0..63
  RecallPreset, // a: preset 0..7 (not panel input: program change, bank-manager double-click)
  Button,       // a: panel Button (panel/panel.h); flags bit 0: Shift held
  HostProgram,  // a: host program 0..63 (§4.8 Host programs)
  CopySlot,     // a: from slot, b: to slot (bank-manager row drop); c: request id
  SlotToEdit,   // a: slot (row dropped on the edit-buffer target)
  Rename,       // a: slot, text: the normalised name; c: request id
  LoadPatch,    // a: payload index (a Slot); c: request id
  LoadBank,     // a: payload index (a Bank); c: request id
  FileError,    // a file could not be read or was malformed: Er
  ExportDone,   // an export succeeded: the DATA CHECK LED
  ReleaseUi,    // the editor closed: computer-keyboard notes, the pad, the Space pedal and the lever are released,
                // a pending MIDI learn ends
  LearnCc,      // a: control id (panel/controls.h) that takes the next CC, 0 cancels (R-M4); not panel input
  ClearCc,      // a: control id that loses its CC; not panel input
  CcMode,       // a: control id, b: MidiMode of its CC; no effect without a CC or if the control lacks the mode
  LoadMap,      // a: payload index (a MidiMap): replaces the active map (R-M5); not panel input
  NameMap,      // text: the normalised name for the active map; not panel input
};

struct Command {
  CmdType type = CmdType::None;
  Source source = Source::Ui;
  uint8_t flags = 0;
  uint8_t reserved = 0;
  int32_t a = 0;
  int32_t b = 0;
  int32_t c = 0;
  uint64_t at = 0;    // absolute sample position: applied at the first control boundary at or after it
  char text[24] = {};
};

enum class EvType : uint8_t {
  None = 0,
  HostParam,     // b: host parameter index 0..97 (§4.8 order), c: its value (byte, or choice index)
  ProgramNames,  // a slot name changed: the host's program names need updating
  Notice,        // a: Notice, c: request id of the command that caused it
};

// Results of bank-manager commands (§5.5 notices).
enum class Notice : uint8_t { Done = 0, Protected = 1 };

struct Event {
  EvType type = EvType::None;
  uint8_t a = 0;
  int32_t b = 0;
  int32_t c = 0;
};

constexpr size_t kStateBlobMax = 16384;

// A mono host bus gets (left + right) / 2 (R-E13).
inline void monoFromStereo(const float* L, const float* R, float* M, int n) {
  for (int i = 0; i < n; ++i) M[i] = (L[i] + R[i]) * 0.5f;
}

struct StateBlob {
  uint32_t size = 0;
  uint8_t data[kStateBlobMax];
};

class Core;
class Engine;
struct MidiMap;
struct Snapshot;

class Instrument {
 public:
  explicit Instrument(double hostSampleRate, int maxBlock);  // allocates everything here
  ~Instrument();
  Instrument(const Instrument&) = delete;
  Instrument& operator=(const Instrument&) = delete;

  void prepare(double hostSampleRate, int maxBlock);          // may allocate; not on the audio thread
  bool post(const Command&);                                  // one producer thread
  bool pollEvent(Event&);                                     // one consumer thread
  void midi(const uint8_t* bytes, int len, int sampleOffset); // engine thread
  void render(float* L, float* R, int n);                     // engine thread, no alloc/lock/log
  int latencySamples() const;
  void saveState(StateBlob&) const;
  bool loadState(const StateBlob&);  // any thread (State calls)

  // Extensions beyond §9.4 (any thread unless noted).
  // The latest state published by the engine thread for a UI (src/snapshot.h); the reader side is
  // serialised internally, so any thread may call it.
  void snapshot(Snapshot& out) const;
  // Bank-manager loads: the parsed file travels in a preallocated payload (false: none free).
  bool postPatchLoad(const Slot& slot, int requestId);
  bool postBankLoad(const Bank& bank, int requestId);
  bool postMapLoad(const MidiMap& map);
  // First-run default of Computer keyboard play (§4.5: on in the standalone and web, off in the
  // plugin). Call before the first loadState().
  void setKeyboardPlayDefault(bool on);

#ifdef VSX8_TEST_BUILD
  // Test-build interface (§9.4 Test builds).
  Core& core();
  Engine& engine();
#endif

 private:
  struct Impl;
  Impl* impl_;
};

}  // namespace vsx8
