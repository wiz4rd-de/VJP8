// The UI bridge shared by the desktop editor and the web page (R-S3): the state the UI shows, as
// JSON (complete on connect, then only the parts that changed), and UI messages turned into
// commands. Runs on the UI thread, never on the engine thread.
#pragma once

#include <map>
#include <string>

#include "src/snapshot.h"
#include "vsx8/instrument.h"

namespace vsx8 {

// A controller map as the view and the preset list (src/maplibrary.h) show it:
//   {"name":"VSX-8 classic","map":{"vcf_freq":{"cc":74,"mode":"value"},...}}
// Only assigned controls are listed, always in the order of their numbers, so two maps have the same
// assignments exactly when the texts of their "map" objects are equal.
std::string midiMapJson(const MidiMap& map);

class ViewEncoder {
 public:
  // The controller map and MIDI learn (R-M3, R-M4) in the view; controls and modes by their keys
  // (panel/controls.h: "vcf_freq", "btn_write", ...; "value", "step", "onoff"):
  //   midiMap    midiMapJson() of the active map
  //   midiLearn  {"armed":"mix","result":{"n":3,"control":"mix","cc":74,"mode":"value","lost":"vcf_freq"}}
  //              armed: "" when no learn is pending. result: the last completed learn, null before the
  //              first one and after a state load or the editor closing; lost: the control that had the
  //              CC until then, "" if none; n rises by one with every learn, so an equal result still
  //              shows as a change. A cancelled learn only sets armed to "". A later clear or mode
  //              change does not alter result: midiMap is the truth about the current assignments.
  // The complete view (forget what was sent before), or only the keys that changed since the last
  // call; "" when nothing changed.
  std::string encode(const Snapshot& s, bool complete);

 private:
  std::map<std::string, std::string> last_;
};

// What a UI message asks for.
struct UiRequest {
  enum Kind {
    None,          // handled: `command` was posted or nothing to do
    Malformed,     // not a message the bridge knows
    LoadFile,      // done: `type` is "loaded", "malformed" or "busy", for the wrapper's reply with `requestId`
    ExportBank,    // the wrapper writes the bank (desktop: save dialog; web: download)
    ExportPatch,   // the wrapper writes the panel half's edit buffer
    Wrapper,       // a wrapper-specific message (`type`), e.g. openDevices, openFile, zoom
  } kind = None;
  std::string type, name, text;
  int requestId = 0;
};

// Turns one UI message into commands posted to `inst`. The controller-map messages, none of which is
// panel input:
//   {"t":"midiLearn","control":"mix"}               the next CC goes to this control; "" cancels
//   {"t":"midiClear","control":"mix"}               the control loses its CC
//   {"t":"midiMode","control":"porta_mode","mode":"step"}  how its CC acts; no effect without a CC
//   {"t":"midiMapLoad","text":"<a .vsx8midi file>"}  replaces the active map and its name (R-M5); LoadFile
//                                                    with "loaded", or "malformed" or "busy" (no effect)
//   {"t":"midiMapName","name":"My Oxygen"}          names the active map (normalised); its assignments and a
//                                                    pending learn stay
// An unknown control, a mode the control does not have, or an empty map name is Malformed. The preset
// messages ("midiPresets") need storage and go to handleMapRequest (src/maplibrary.h) instead.
UiRequest handleUiMessage(Instrument& inst, const std::string& json);

// Reads a dropped or chosen file and posts its load (§4.6, F-13). Returns the bank-manager notice
// text kind: "loaded", "malformed", "unreadable", "busy".
std::string loadFileText(Instrument& inst, const std::string& fileName, const std::string& text, int requestId);

}  // namespace vsx8
