// The UI bridge shared by the desktop editor and the web page (R-S3): the state the UI shows, as
// JSON (complete on connect, then only the parts that changed), and UI messages turned into
// commands. Runs on the UI thread, never on the engine thread.
#pragma once

#include <map>
#include <string>

#include "src/snapshot.h"
#include "vjp8/instrument.h"

namespace vjp8 {

class ViewEncoder {
 public:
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

// Turns one UI message into commands posted to `inst`.
UiRequest handleUiMessage(Instrument& inst, const std::string& json);

// Reads a dropped or chosen file and posts its load (§4.6, F-13). Returns the bank-manager notice
// text kind: "loaded", "malformed", "unreadable", "busy".
std::string loadFileText(Instrument& inst, const std::string& fileName, const std::string& text, int requestId);

}  // namespace vjp8
