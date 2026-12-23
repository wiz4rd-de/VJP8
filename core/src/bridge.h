// The UI bridge shared by the desktop editor and the web page (R-S3): the state the UI shows, as
// JSON (complete on connect, then only the parts that changed), and UI messages turned into
// commands. Runs on the UI thread, never on the engine thread.
#pragma once

#include <map>
#include <string>

#include "src/snapshot.h"
#include "vsx8/instrument.h"

namespace vsx8 {

class ViewEncoder {
 public:
  // The controller map and MIDI learn (R-M3, R-M4) in the view; controls and modes by their keys
  // (panel/controls.h: "vcf_freq", "btn_write", ...; "value", "step", "onoff"):
  //   midiMap    {"name":"VSX-8 classic","map":{"vcf_freq":{"cc":74,"mode":"value"},...}}
  //              only assigned controls are listed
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
    LoadFile,      // `name`, `text`, `requestId`: the wrapper parses it (loadFileText)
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
// An unknown control, or a mode the control does not have, is Malformed.
UiRequest handleUiMessage(Instrument& inst, const std::string& json);

// Reads a dropped or chosen file and posts its load (§4.6, F-13). Returns the bank-manager notice
// text kind: "loaded", "malformed", "unreadable", "busy".
std::string loadFileText(Instrument& inst, const std::string& fileName, const std::string& text, int requestId);

}  // namespace vsx8
