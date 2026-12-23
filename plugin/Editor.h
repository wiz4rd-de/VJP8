// The editor (SPEC §5, §9.4 UI bridge): the UI bundle in a WebBrowserComponent; without WebView2 or
// WebKitGTK a plain label (§5.7). The engine, MIDI, automation and state keep working either way.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <memory>

#include "MapFiles.h"
#include "src/bridge.h"

namespace vsx8plugin {

class Processor;

class Editor : public juce::AudioProcessorEditor, private juce::Timer {
 public:
  explicit Editor(Processor& p);
  ~Editor() override;
  void resized() override;
  void paint(juce::Graphics& g) override;
  void parentHierarchyChanged() override;
  void focusGained(FocusChangeType cause) override;

  // The save dialog's start folder: Documents when it exists, otherwise the home folder (§5.5).
  static juce::File exportFolder(const juce::File& documents, const juce::File& home);
  // Writes an export to the file chosen in the save dialog; returns the reply for the page:
  // {"ok":true,"name":<the chosen file's name>}, {"error":<path>}, or {"ok":false} for Cancel.
  static juce::String writeExport(const juce::File& chosen, const std::string& content);

  // Reads the controller-map file chosen in the open dialog; returns the reply for the page:
  // {"file":<its name>,"text":<its canonical text>}, {"file","error":"malformed"|"unreadable"}, or
  // null for Cancel.
  static juce::String readMidiMap(const juce::File& chosen);

  // Test hook: handles one UI message as the web view would send it, returns the reply JSON.
  juce::String handleForTest(const juce::String& json) { return handle(json); }
  bool usesWebView() const { return web_ != nullptr; }
  // Test hook: runs the editor's 60 Hz work once.
  void tickForTest() { timerCallback(); }

 private:
  void timerCallback() override;
  juce::String handle(const juce::String& json);
  void emit(const juce::Identifier& id, const juce::String& payload);
  std::optional<juce::WebBrowserComponent::Resource> resource(const juce::String& url);
  int fitWidth() const;
  void rememberWidth();
  void finishGestures(bool all);
  void focusWebView();
  void refocusAfterDialog();

  Processor& proc_;
  std::unique_ptr<juce::WebBrowserComponent> web_;
  std::unique_ptr<juce::Label> fallback_;
  vsx8::ViewEncoder encoder_;
  MapFiles mapFiles_;
  bool complete_ = true;
  bool connected_ = false;  // the page has sent `connect`: views may be sent
  bool userResizing_ = false;
  int lastZoom_ = -1;
  std::unique_ptr<juce::FileChooser> chooser_;
  std::map<int, juce::RangedAudioParameter*> gestures_;
  struct EndingGesture {
    int index;
    juce::RangedAudioParameter* param;
    uint64_t samples;  // the snapshot's sample counter to pass
    int seen;          // publications seen past it (2: the drag's values have been applied)
  };
  std::vector<EndingGesture> endingGestures_;
  bool constructed_ = false;
  bool statusSent_ = false;
  juce::String lastStatus_;
  double refocusUntil_ = 0;  // after a file dialog: give the web view focus once the window has it
};

}  // namespace vsx8plugin
