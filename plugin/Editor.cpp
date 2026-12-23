#include "Editor.h"

#include <algorithm>

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include "Processor.h"
#include "VSX8UiData.h"
#include "files/files.h"
#include "files/json.h"
#include "files/names.h"
#include "src/snapshot.h"

namespace vsx8plugin {

namespace {
constexpr int kW = 1820, kH = 650;

const char* mimeFor(const juce::String& name) {
  if (name.endsWithIgnoreCase(".html")) return "text/html";
  if (name.endsWithIgnoreCase(".js")) return "text/javascript";
  if (name.endsWithIgnoreCase(".css")) return "text/css";
  if (name.endsWithIgnoreCase(".woff2")) return "font/woff2";
  if (name.endsWithIgnoreCase(".svg")) return "image/svg+xml";
  if (name.endsWithIgnoreCase(".json")) return "application/json";
  return "application/octet-stream";
}

// Maps a gesture message to a host parameter index: patch bytes of the panel half, or performance.
int gestureIndex(const vsx8::Snapshot& s, const vsx8::JVal& v) {
  const vsx8::JVal* f = v.get("f");
  if (f && f->type == vsx8::JVal::Int) {
    const int half = s.model.perf.panelMode == vsx8::PM_UPPER ? 0 : 1;
    return half * vsx8::kNumFields + static_cast<int>(f->i);
  }
  const vsx8::JVal* key = v.get("key");
  if (key && key->type == vsx8::JVal::Str) {
    static const std::map<std::string, int> perf = {{"arpRate", 6}, {"portaTime", 8}, {"bendVco", 10}, {"bendVcf", 11},
                                                    {"modVco", 15}, {"modVcf", 16}, {"modRise", 19}, {"balance", 20},
                                                    {"tune", 21}};
    const auto it = perf.find(key->s);
    if (it != perf.end()) return 2 * vsx8::kNumFields + it->second;
  }
  return -1;
}

// §5.7: whether the platform web view can run. JUCE's Windows check is real (WebView2); macOS always
// has WKWebView; JUCE's Linux check does not look for WebKitGTK, so the libraries JUCE loads are
// tried here. VSX8_NO_WEBVIEW (tests) forces the fallback label.
bool webViewAvailable(const juce::WebBrowserComponent::Options& options) {
  if (juce::SystemStats::getEnvironmentVariable("VSX8_NO_WEBVIEW", {}).isNotEmpty()) return false;
#if JUCE_LINUX || JUCE_BSD
  juce::DynamicLibrary gtk, webkit;
  return juce::WebBrowserComponent::areOptionsSupported(options) && gtk.open("libgtk-3.so.0") &&
         (webkit.open("libwebkit2gtk-4.1.so.0") || webkit.open("libwebkit2gtk-4.0.so.37"));
#elif JUCE_MAC
  juce::ignoreUnused(options);
  return true;
#else
  return juce::WebBrowserComponent::areOptionsSupported(options);
#endif
}
}  // namespace

Editor::Editor(Processor& p) : AudioProcessorEditor(p), proc_(p), mapFiles_(StateStore::defaultDirectory().getChildFile("midi")) {
  auto options = juce::WebBrowserComponent::Options{}
                     .withNativeIntegrationEnabled()
                     .withKeepPageLoadedWhenBrowserIsHidden()
                     // The UI shows the "Audio/MIDI devices…" button only in the standalone (§5.6).
                     .withInitialisationData("vsx8Standalone", p.isStandalone())
                     .withResourceProvider([this](const juce::String& url) { return resource(url); })
                     .withEventListener("vsx8", [this](const juce::var& v) {
                       const juce::String json = v.toString();
                       const juce::String reply = handle(json);
                       if (reply.isNotEmpty()) emit("vsx8Reply", reply);  // dialogs reply later
                     })
#if JUCE_WINDOWS
                     .withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
                     .withWinWebView2Options(juce::WebBrowserComponent::Options::WinWebView2{}.withUserDataFolder(
                         juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("VSX-8-WebView2")))
#endif
      ;
  if (webViewAvailable(options)) {
    web_ = std::make_unique<juce::WebBrowserComponent>(options);
    addAndMakeVisible(*web_);
    web_->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
  } else {
    fallback_ = std::make_unique<juce::Label>("fallback", "VSX-8 needs Microsoft Edge WebView2 / WebKitGTK to show its panel.");
    fallback_->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(*fallback_);
  }
  proc_.onNotices = [this](const juce::String& n) { emit("vsx8Notice", n); };
  // The desktop window reopens at its last size (§4.5): the plugin keeps it for the instance, the
  // standalone app in its properties file. Read before the resize limits below make JUCE resize
  // the still empty editor to the minimum.
  int width = proc_.lastEditorWidth;
  if (width <= 0 && proc_.isStandalone())
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
      if (holder->settings) width = holder->settings->getIntValue("vsx8EditorWidth", 0);
  if (width < kW / 2 || width > kW * 2) width = fitWidth();
  // Desktop windows keep the aspect ratio between 910 x 325 and 3640 x 1300 (§5.1).
  setResizable(true, true);
  if (auto* c = getConstrainer()) c->setFixedAspectRatio(static_cast<double>(kW) / kH);
  setResizeLimits(kW / 2, kH / 2, kW * 2, kH * 2);
  setSize(width, width * kH / kW);
  constructed_ = true;
  rememberWidth();
  setWantsKeyboardFocus(true);
  startTimerHz(60);
}

Editor::~Editor() {
  stopTimer();
  proc_.onNotices = nullptr;
  // Closing the editor releases computer-keyboard notes and the pad and centres the lever (F-15).
  vsx8::Command c;
  c.type = vsx8::CmdType::ReleaseUi;
  proc_.instrument().post(c);
  proc_.pumpEvents();  // the last values of open drags reach the host before their gestures end
  for (auto& g : endingGestures_) g.param->endChangeGesture();
  for (auto& g : gestures_) g.second->endChangeGesture();
}

void Editor::rememberWidth() {
  proc_.lastEditorWidth = getWidth();
  if (proc_.isStandalone())
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
      if (holder->settings) holder->settings->setValue("vsx8EditorWidth", getWidth());
}

// The standalone window is JUCE's StandaloneFilterWindow; its "Options" title-bar menu (device
// settings, save/load/reset of JUCE's own state copy) is hidden: devices open from Settings, and the
// standalone keeps its own state.bin (R-D2).
void Editor::parentHierarchyChanged() {
  if (!proc_.isStandalone()) return;
  if (auto* window = findParentComponentOfClass<juce::StandaloneFilterWindow>())
    for (auto* child : window->getChildren())
      if (auto* button = dynamic_cast<juce::TextButton*>(child))
        if (button->getButtonText() == "Options") button->setVisible(false);
}

// Ends the gestures whose drag values have all been reported to the host: a render that started
// after the gesture's end was received has published (so it applied the drag's last value), and
// the core's events have been pumped to the host parameters since.
void Editor::finishGestures(bool all) {
  if (endingGestures_.empty()) return;
  vsx8::Snapshot s;
  proc_.instrument().snapshot(s);
  bool pumped = false;
  for (auto it = endingGestures_.begin(); it != endingGestures_.end();) {
    if (it->seen == 0 && s.samples > it->samples) {
      it->seen = 1;
      it->samples = s.samples;  // this render may have started before the end arrived: one more
    } else if (it->seen == 1 && s.samples > it->samples) {
      it->seen = 2;
    }
    if (it->seen == 2 || all) {
      if (!pumped) proc_.pumpEvents();
      pumped = true;
      it->param->endChangeGesture();
      it = endingGestures_.erase(it);
    } else {
      ++it;
    }
  }
}

// Zoom (§4.5): a percentage sets the window size; Fit opens at 100 % if that fits the screen,
// otherwise at the largest 10 % step that fits.
int Editor::fitWidth() const {
  vsx8::Snapshot s;
  proc_.instrument().snapshot(s);
  if (s.model.zoom >= 50 && s.model.zoom <= 200) return kW * s.model.zoom / 100;
  auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
  const auto area = display ? display->userBounds.toNearestInt() : juce::Rectangle<int>(0, 0, kW, kH);
  for (int pct = 100; pct >= 50; pct -= 10)
    if (kW * pct / 100 <= area.getWidth() && kH * pct / 100 <= area.getHeight() - 40) return kW * pct / 100;
  return kW / 2;
}

void Editor::resized() {
  if (web_) web_->setBounds(getLocalBounds());
  if (fallback_) fallback_->setBounds(getLocalBounds());
  if (!constructed_) return;  // the constructor's own sizing is not a last size or a user resize
  rememberWidth();
  if (userResizing_) return;
  // A user resize sets the scale directly and selects Fit (§4.5).
  vsx8::Snapshot s;
  proc_.instrument().snapshot(s);
  if (s.model.zoom != 0 && getWidth() != kW * s.model.zoom / 100 && isShowing()) {
    vsx8::Command c;
    c.type = vsx8::CmdType::Setting;
    c.a = static_cast<int>(vsx8::SettingId::Zoom);
    c.c = 0;
    proc_.instrument().post(c);
  }
}

// Keyboard focus belongs to the page: focus that lands on the editor itself (the window activated
// again, a closed dialog) goes on to the web view.
void Editor::focusGained(FocusChangeType) { focusWebView(); }

void Editor::focusWebView() {
  if (!web_ || !web_->isShowing()) return;
#if JUCE_LINUX || JUCE_BSD
  // The web view is an XEmbed child of the browser component; taking JUCE focus sends it XEMBED_FOCUS_IN.
  web_->grabKeyboardFocus();
#else
  // macOS: makes the WKWebView first responder; Windows: moves WebView2's focus into the page.
  web_->focusGainedWithDirection(focusChangedDirectly, FocusChangeDirection::unknown);
#endif
}

// After a file dialog closes the page has lost keyboard focus (Esc and the keys did nothing until a
// click). The window may get its activation back only after the dialog's callback, so the timer
// retries until the window has focus (for up to 3 s).
void Editor::refocusAfterDialog() {
  refocusUntil_ = juce::Time::getMillisecondCounterHiRes() + 3000.0;
}

juce::File Editor::exportFolder(const juce::File& documents, const juce::File& home) {
  return documents.isDirectory() ? documents : home;
}

juce::String Editor::writeExport(const juce::File& f, const std::string& content) {
  if (f == juce::File()) return "{\"ok\":false}";  // Cancel changes nothing
  if (f.replaceWithData(content.data(), content.size()))
    return "{\"ok\":true,\"name\":" + juce::String(vsx8::jsonQuote(f.getFileName().toStdString())) + "}";
  return "{\"error\":" + juce::String(vsx8::jsonQuote(f.getFullPathName().toStdString())) + "}";
}

juce::String Editor::readMidiMap(const juce::File& f) {
  if (f == juce::File()) return "null";  // Cancel changes nothing
  const std::string file = "{\"file\":" + vsx8::jsonQuote(f.getFileName().toStdString());
  if (f.getSize() > static_cast<juce::int64>(vsx8::kMaxFileBytes)) return file + ",\"error\":\"malformed\"}";
  juce::MemoryBlock data;
  if (!f.loadFileAsData(data)) return file + ",\"error\":\"unreadable\"}";
  vsx8::MidiMap map;
  if (!vsx8::readMidiMapFile(std::string(static_cast<const char*>(data.getData()), data.getSize()), map))
    return file + ",\"error\":\"malformed\"}";
  return file + ",\"text\":" + vsx8::jsonQuote(vsx8::writeMidiMapFile(map)) + "}";
}

void Editor::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff1a1817)); }

void Editor::emit(const juce::Identifier& id, const juce::String& payload) {
  if (web_) web_->emitEventIfBrowserIsVisible(id, payload);
}

void Editor::timerCallback() {
  finishGestures(false);
  if (refocusUntil_ > 0) {
    auto* peer = getPeer();
    if (juce::Time::getMillisecondCounterHiRes() > refocusUntil_) {
      refocusUntil_ = 0;
    } else if (peer && peer->isFocused()) {
      refocusUntil_ = 0;
#if JUCE_LINUX || JUCE_BSD
      grabKeyboardFocus();  // off the XEmbed child and back (focusGained), so it is told again
#else
      focusWebView();
#endif
    }
  }
  vsx8::Snapshot s;
  proc_.instrument().snapshot(s);
  // R-S3: nothing before the page's `connect`; then the complete view first
  const std::string json = connected_ ? encoder_.encode(s, complete_) : std::string();
  if (connected_) complete_ = false;
  if (!json.empty()) emit("vsx8View", juce::String::fromUTF8(json.data(), static_cast<int>(json.size())));
  if (lastZoom_ != s.model.zoom) {
    const bool first = lastZoom_ < 0;
    lastZoom_ = s.model.zoom;
    if (!first && s.model.zoom >= 50 && s.model.zoom <= 200) {  // a percentage chosen in Settings
      userResizing_ = true;
      setSize(kW * s.model.zoom / 100, kH * s.model.zoom / 100);
      userResizing_ = false;
    }
  }
  if (auto* st = proc_.store()) {
    if (!statusSent_ || st->status() != lastStatus_) {
      statusSent_ = true;
      lastStatus_ = st->status();
      emit("vsx8Status", lastStatus_);
    }
  }
}

std::optional<juce::WebBrowserComponent::Resource> Editor::resource(const juce::String& url) {
  juce::String name = url.fromLastOccurrenceOf("/", false, false).upToFirstOccurrenceOf("?", false, false);
  if (name.isEmpty()) name = "index.html";
  for (int i = 0; i < vsx8ui::namedResourceListSize; ++i) {
    if (name == vsx8ui::originalFilenames[i]) {
      int size = 0;
      const char* data = vsx8ui::getNamedResource(vsx8ui::namedResourceList[i], size);
      if (!data) break;
      std::vector<std::byte> bytes(static_cast<size_t>(size));
      std::memcpy(bytes.data(), data, static_cast<size_t>(size));
      return juce::WebBrowserComponent::Resource{std::move(bytes), mimeFor(name)};
    }
  }
  return std::nullopt;
}

// One UI message: {"id", "msg"} from the page; the reply goes back as "vsx8Reply" {"id", "reply"}.
juce::String Editor::handle(const juce::String& json) {
  vsx8::JVal root;
  const std::string text = json.toStdString();
  if (!vsx8::parseJson(text, root) || root.type != vsx8::JVal::Obj) return "{\"id\":0,\"reply\":null}";
  const vsx8::JVal* idv = root.get("id");
  const int id = idv && idv->type == vsx8::JVal::Int ? static_cast<int>(idv->i) : 0;
  const vsx8::JVal* msgv = root.get("msg");
  auto reply = [id](const std::string& r) { return juce::String("{\"id\":") + juce::String(id) + ",\"reply\":" + juce::String(r) + "}"; };
  if (!msgv || msgv->type != vsx8::JVal::Obj) return reply("null");
  const vsx8::JVal& msg = *msgv;
  const vsx8::JVal* tv = msg.get("t");
  const std::string t = tv && tv->type == vsx8::JVal::Str ? tv->s : "";
  // Re-serialise the message for the shared bridge.
  const std::string msgJson = [&] {
    const auto start = text.find("\"msg\"");
    if (start == std::string::npos) return std::string("{}");
    const auto open = text.find('{', start);
    int depth = 0;
    bool inStr = false;
    for (size_t i = open; i < text.size(); ++i) {
      const char c = text[i];
      if (inStr) {
        if (c == '\\') ++i;
        else if (c == '"') inStr = false;
      } else if (c == '"') {
        inStr = true;
      } else if (c == '{') {
        ++depth;
      } else if (c == '}' && --depth == 0) {
        return text.substr(open, i - open + 1);
      }
    }
    return std::string("{}");
  }();

  if (t == "connect") {
    complete_ = true;    // the next view is the complete state (R-S3)
    connected_ = true;
    statusSent_ = false;  // and the status line is sent again (F-15)
    return reply("{}");
  }
  if (t == "uiBlur") return reply("{}");
  if (t == "openDevices") {
    if (auto* holder = juce::StandalonePluginHolder::getInstance()) holder->showAudioSettingsDialog();
    return reply("{}");
  }
  if (t == "gesture") {
    vsx8::Snapshot s;
    proc_.instrument().snapshot(s);
    const int idx = gestureIndex(s, msg);
    const vsx8::JVal* on = msg.get("on");
    if (idx >= 0 && idx < kNumParams) {
      auto* p = proc_.params()[static_cast<size_t>(idx)];
      if (on && on->b) {
        if (!gestures_.count(idx)) {
          if (std::any_of(endingGestures_.begin(), endingGestures_.end(), [idx](const EndingGesture& g) { return g.index == idx; }))
            finishGestures(true);  // a new drag of the same control: the previous one ends first
          gestures_[idx] = p;
          p->beginChangeGesture();
        }
      } else if (gestures_.count(idx)) {
        // The drag's last value is still on its way through the core: the end follows it (R-S3).
        gestures_.erase(idx);
        endingGestures_.push_back(EndingGesture{idx, p, s.samples, 0});
      }
    }
    return reply("{}");
  }
  if (t == "openFile") {
    // The OS open dialog; the result goes back as the reply (name, status, req) for the notice.
    chooser_ = std::make_unique<juce::FileChooser>("Load file", juce::File(), "*.vsx8;*.vsx8bank;*.vjp8;*.vjp8bank");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, id](const juce::FileChooser& fc) {
                            const juce::File f = fc.getResult();
                            refocusAfterDialog();
                            if (f == juce::File()) {
                              emit("vsx8Reply", "{\"id\":" + juce::String(id) + ",\"reply\":null}");  // Cancel
                              return;
                            }
                            const int req = juce::Random::getSystemRandom().nextInt(1 << 30);
                            juce::MemoryBlock data;
                            std::string status;
                            if (f.getSize() > static_cast<juce::int64>(vsx8::kMaxFileBytes)) {
                              status = vsx8::loadFileText(proc_.instrument(), f.getFileName().toStdString(),
                                                          std::string(vsx8::kMaxFileBytes + 1, ' '), req);
                            } else if (!f.loadFileAsData(data)) {
                              vsx8::Command c;
                              c.type = vsx8::CmdType::FileError;
                              proc_.instrument().post(c);
                              status = "unreadable";
                            } else {
                              status = vsx8::loadFileText(proc_.instrument(), f.getFileName().toStdString(),
                                                          std::string(static_cast<const char*>(data.getData()), data.getSize()), req);
                            }
                            emit("vsx8Reply", "{\"id\":" + juce::String(id) + ",\"reply\":{\"name\":" +
                                                  juce::String(vsx8::jsonQuote(f.getFileName().toStdString())) +
                                                  ",\"status\":\"" + juce::String(status) + "\",\"req\":" + juce::String(req) + "}}");
                          });
    return {};  // the reply follows from the dialog
  }
  if (t == "midiPresets") {  // src/maplibrary.h
    // The folder is read, checked and written as one step, also when the standalone and a host run at once.
    juce::InterProcessLock lock("vsx8-midi-presets");
    if (!lock.enter(2000)) return reply("{\"error\":\"busy\"}");
    vsx8::Snapshot s;
    proc_.instrument().snapshot(s);
    return reply(vsx8::handleMapRequest(mapFiles_, s.model.midiMap, msgJson));
  }
  if (t == "midiOpenFile") {
    chooser_ = std::make_unique<juce::FileChooser>("Import MIDI map", juce::File(), "*.vsx8midi");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, id](const juce::FileChooser& fc) {
                            refocusAfterDialog();
                            emit("vsx8Reply", "{\"id\":" + juce::String(id) + ",\"reply\":" + readMidiMap(fc.getResult()) + "}");
                          });
    return {};
  }
  if (t == "saveExport") {
    const vsx8::JVal* name = msg.get("name");
    const vsx8::JVal* body = msg.get("text");
    const juce::String fileName = name && name->type == vsx8::JVal::Str ? juce::String::fromUTF8(name->s.c_str()) : "export";
    const std::string content = body && body->type == vsx8::JVal::Str ? body->s : "";
    // The dialog starts in Documents, or in the home folder where there is no Documents folder
    // (a missing start folder left the dialog's Save doing nothing).
    const juce::File folder = exportFolder(juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
                                           juce::File::getSpecialLocation(juce::File::userHomeDirectory));
    chooser_ = std::make_unique<juce::FileChooser>("Export", folder.getChildFile(fileName),
                                                   fileName.endsWith(".vsx8bank")   ? "*.vsx8bank"
                                                   : fileName.endsWith(".vsx8midi") ? "*.vsx8midi"
                                                                                    : "*.vsx8");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, id, content](const juce::FileChooser& fc) {
                            refocusAfterDialog();
                            // the reply names the file chosen, for the "Exported" notice (§5.5)
                            emit("vsx8Reply", "{\"id\":" + juce::String(id) + ",\"reply\":" + writeExport(fc.getResult(), content) + "}");
                          });
    return {};
  }
  const vsx8::UiRequest r = vsx8::handleUiMessage(proc_.instrument(), msgJson);
  switch (r.kind) {
    case vsx8::UiRequest::ExportBank: {
      vsx8::Snapshot s;
      proc_.instrument().snapshot(s);
      return reply("{\"t\":\"export\",\"name\":\"VSX-8 bank.vsx8bank\",\"text\":" + vsx8::jsonQuote(vsx8::writeBankFile(s.model.bank)) + "}");
    }
    case vsx8::UiRequest::ExportPatch: {
      vsx8::Snapshot s;
      proc_.instrument().snapshot(s);
      const vsx8::HalfBuffer& h = s.model.half[s.model.perf.panelMode == vsx8::PM_UPPER ? vsx8::kUpper : vsx8::kLower];
      vsx8::Slot slot{h.patch, h.name};
      return reply("{\"t\":\"export\",\"name\":" + vsx8::jsonQuote(vsx8::patchExportName(h.name) + ".vsx8") +
                   ",\"text\":" + vsx8::jsonQuote(vsx8::writePatchFile(slot)) + "}");
    }
    case vsx8::UiRequest::LoadFile:
      return reply("{\"t\":\"loadFile\",\"status\":\"" + r.type + "\",\"req\":" + std::to_string(r.requestId) + "}");
    default: return reply("{}");
  }
}

}  // namespace vsx8plugin
