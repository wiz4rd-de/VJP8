#include "Editor.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include "Processor.h"
#include "VJP8UiData.h"
#include "files/files.h"
#include "files/json.h"
#include "files/names.h"
#include "src/snapshot.h"

namespace vjp8plugin {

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
int gestureIndex(const vjp8::Snapshot& s, const vjp8::JVal& v) {
  const vjp8::JVal* f = v.get("f");
  if (f && f->type == vjp8::JVal::Int) {
    const int half = s.model.perf.panelMode == vjp8::PM_UPPER ? 0 : 1;
    return half * vjp8::kNumFields + static_cast<int>(f->i);
  }
  const vjp8::JVal* key = v.get("key");
  if (key && key->type == vjp8::JVal::Str) {
    static const std::map<std::string, int> perf = {{"arpRate", 6}, {"portaTime", 8}, {"bendVco", 10}, {"bendVcf", 11},
                                                    {"modVco", 15}, {"modVcf", 16}, {"modRise", 19}, {"balance", 20},
                                                    {"tune", 21}};
    const auto it = perf.find(key->s);
    if (it != perf.end()) return 2 * vjp8::kNumFields + it->second;
  }
  return -1;
}
}  // namespace

Editor::Editor(Processor& p) : AudioProcessorEditor(p), proc_(p) {
  auto options = juce::WebBrowserComponent::Options{}
                     .withNativeIntegrationEnabled()
                     .withKeepPageLoadedWhenBrowserIsHidden()
                     .withResourceProvider([this](const juce::String& url) { return resource(url); })
                     .withEventListener("vjp8", [this](const juce::var& v) {
                       const juce::String json = v.toString();
                       const juce::String reply = handle(json);
                       if (reply.isNotEmpty()) emit("vjp8Reply", reply);  // dialogs reply later
                     })
#if JUCE_WINDOWS
                     .withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
                     .withWinWebView2Options(juce::WebBrowserComponent::Options::WinWebView2{}.withUserDataFolder(
                         juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("VJP8-WebView2")))
#endif
      ;
  if (juce::WebBrowserComponent::areOptionsSupported(options)) {
    web_ = std::make_unique<juce::WebBrowserComponent>(options);
    addAndMakeVisible(*web_);
    web_->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
  } else {
    fallback_ = std::make_unique<juce::Label>("fallback", "VJP8 needs Microsoft Edge WebView2 / WebKitGTK to show its panel.");
    fallback_->setJustificationType(juce::Justification::centred);
    addAndMakeVisible(*fallback_);
  }
  proc_.onNotices = [this](const juce::String& n) { emit("vjp8Notice", n); };
  // Desktop windows keep the aspect ratio between 910 x 325 and 3640 x 1300 (§5.1).
  setResizable(true, true);
  if (auto* c = getConstrainer()) c->setFixedAspectRatio(static_cast<double>(kW) / kH);
  setResizeLimits(kW / 2, kH / 2, kW * 2, kH * 2);
  // The desktop window reopens at its last size (§4.5): the plugin keeps it for the instance, the
  // standalone app in its properties file.
  int width = proc_.lastEditorWidth;
  if (width <= 0 && proc_.isStandalone())
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
      if (holder->settings) width = holder->settings->getIntValue("vjp8EditorWidth", 0);
  if (width < kW / 2 || width > kW * 2) width = fitWidth();
  setSize(width, width * kH / kW);
  setWantsKeyboardFocus(true);
  startTimerHz(60);
}

Editor::~Editor() {
  stopTimer();
  proc_.onNotices = nullptr;
  // Closing the editor releases computer-keyboard notes and the pad and centres the lever (F-15).
  vjp8::Command c;
  c.type = vjp8::CmdType::ReleaseUi;
  proc_.instrument().post(c);
  for (auto& g : gestures_) g.second->endChangeGesture();
}

// Zoom (§4.5): a percentage sets the window size; Fit opens at 100 % if that fits the screen,
// otherwise at the largest 10 % step that fits.
int Editor::fitWidth() const {
  vjp8::Snapshot s;
  proc_.instrument().snapshot(s);
  if (s.model.zoom >= 50 && s.model.zoom <= 200) return kW * s.model.zoom / 100;
  auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
  const auto area = display ? display->userArea : juce::Rectangle<int>(0, 0, kW, kH);
  for (int pct = 100; pct >= 50; pct -= 10)
    if (kW * pct / 100 <= area.getWidth() && kH * pct / 100 <= area.getHeight() - 40) return kW * pct / 100;
  return kW / 2;
}

void Editor::resized() {
  if (web_) web_->setBounds(getLocalBounds());
  if (fallback_) fallback_->setBounds(getLocalBounds());
  proc_.lastEditorWidth = getWidth();
  if (proc_.isStandalone())
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
      if (holder->settings) holder->settings->setValue("vjp8EditorWidth", getWidth());
  if (userResizing_) return;
  // A user resize sets the scale directly and selects Fit (§4.5).
  vjp8::Snapshot s;
  proc_.instrument().snapshot(s);
  if (s.model.zoom != 0 && getWidth() != kW * s.model.zoom / 100 && isShowing()) {
    vjp8::Command c;
    c.type = vjp8::CmdType::Setting;
    c.a = static_cast<int>(vjp8::SettingId::Zoom);
    c.c = 0;
    proc_.instrument().post(c);
  }
}

void Editor::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff1a1817)); }

void Editor::emit(const juce::Identifier& id, const juce::String& payload) {
  if (web_) web_->emitEventIfBrowserIsVisible(id, payload);
}

void Editor::timerCallback() {
  vjp8::Snapshot s;
  proc_.instrument().snapshot(s);
  const std::string json = encoder_.encode(s, complete_);
  complete_ = false;
  if (!json.empty()) emit("vjp8View", juce::String::fromUTF8(json.data(), static_cast<int>(json.size())));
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
    if (st->status() != lastStatus_) {
      lastStatus_ = st->status();
      emit("vjp8Status", lastStatus_);
    }
  }
}

std::optional<juce::WebBrowserComponent::Resource> Editor::resource(const juce::String& url) {
  juce::String name = url.fromLastOccurrenceOf("/", false, false).upToFirstOccurrenceOf("?", false, false);
  if (name.isEmpty()) name = "index.html";
  for (int i = 0; i < vjp8ui::namedResourceListSize; ++i) {
    if (name == vjp8ui::originalFilenames[i]) {
      int size = 0;
      const char* data = vjp8ui::getNamedResource(vjp8ui::namedResourceList[i], size);
      if (!data) break;
      std::vector<std::byte> bytes(static_cast<size_t>(size));
      std::memcpy(bytes.data(), data, static_cast<size_t>(size));
      return juce::WebBrowserComponent::Resource{std::move(bytes), mimeFor(name)};
    }
  }
  return std::nullopt;
}

// One UI message: {"id", "msg"} from the page; the reply goes back as "vjp8Reply" {"id", "reply"}.
juce::String Editor::handle(const juce::String& json) {
  vjp8::JVal root;
  const std::string text = json.toStdString();
  if (!vjp8::parseJson(text, root) || root.type != vjp8::JVal::Obj) return "{\"id\":0,\"reply\":null}";
  const vjp8::JVal* idv = root.get("id");
  const int id = idv && idv->type == vjp8::JVal::Int ? static_cast<int>(idv->i) : 0;
  const vjp8::JVal* msgv = root.get("msg");
  auto reply = [id](const std::string& r) { return juce::String("{\"id\":") + juce::String(id) + ",\"reply\":" + juce::String(r) + "}"; };
  if (!msgv || msgv->type != vjp8::JVal::Obj) return reply("null");
  const vjp8::JVal& msg = *msgv;
  const vjp8::JVal* tv = msg.get("t");
  const std::string t = tv && tv->type == vjp8::JVal::Str ? tv->s : "";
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
    complete_ = true;  // the next view is the complete state (R-S3)
    return reply("{}");
  }
  if (t == "uiBlur") return reply("{}");
  if (t == "openDevices") {
    if (auto* holder = juce::StandalonePluginHolder::getInstance()) holder->showAudioSettingsDialog();
    return reply("{}");
  }
  if (t == "gesture") {
    vjp8::Snapshot s;
    proc_.instrument().snapshot(s);
    const int idx = gestureIndex(s, msg);
    const vjp8::JVal* on = msg.get("on");
    if (idx >= 0 && idx < kNumParams) {
      auto* p = proc_.params()[static_cast<size_t>(idx)];
      if (on && on->b) {
        if (!gestures_.count(idx)) {
          gestures_[idx] = p;
          p->beginChangeGesture();
        }
      } else if (gestures_.count(idx)) {
        gestures_.erase(idx);
        p->endChangeGesture();
      }
    }
    return reply("{}");
  }
  if (t == "openFile") {
    // The OS open dialog; the result goes back as the reply (name, status, req) for the notice.
    chooser_ = std::make_unique<juce::FileChooser>("Load file", juce::File(), "*.vjp8;*.vjp8bank");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, id](const juce::FileChooser& fc) {
                            const juce::File f = fc.getResult();
                            if (f == juce::File()) {
                              emit("vjp8Reply", "{\"id\":" + juce::String(id) + ",\"reply\":null}");  // Cancel
                              return;
                            }
                            const int req = juce::Random::getSystemRandom().nextInt(1 << 30);
                            juce::MemoryBlock data;
                            std::string status;
                            if (f.getSize() > static_cast<juce::int64>(vjp8::kMaxFileBytes)) {
                              status = vjp8::loadFileText(proc_.instrument(), f.getFileName().toStdString(),
                                                          std::string(vjp8::kMaxFileBytes + 1, ' '), req);
                            } else if (!f.loadFileAsData(data)) {
                              vjp8::Command c;
                              c.type = vjp8::CmdType::FileError;
                              proc_.instrument().post(c);
                              status = "unreadable";
                            } else {
                              status = vjp8::loadFileText(proc_.instrument(), f.getFileName().toStdString(),
                                                          std::string(static_cast<const char*>(data.getData()), data.getSize()), req);
                            }
                            emit("vjp8Reply", "{\"id\":" + juce::String(id) + ",\"reply\":{\"name\":" +
                                                  juce::String(vjp8::jsonQuote(f.getFileName().toStdString())) +
                                                  ",\"status\":\"" + juce::String(status) + "\",\"req\":" + juce::String(req) + "}}");
                          });
    return {};  // the reply follows from the dialog
  }
  if (t == "saveExport") {
    const vjp8::JVal* name = msg.get("name");
    const vjp8::JVal* body = msg.get("text");
    const juce::String fileName = name && name->type == vjp8::JVal::Str ? juce::String::fromUTF8(name->s.c_str()) : "export";
    const std::string content = body && body->type == vjp8::JVal::Str ? body->s : "";
    chooser_ = std::make_unique<juce::FileChooser>(
        "Export", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(fileName),
        fileName.endsWith(".vjp8bank") ? "*.vjp8bank" : "*.vjp8");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, id, content](const juce::FileChooser& fc) {
                            const juce::File f = fc.getResult();
                            juce::String r;
                            if (f == juce::File()) r = "{\"ok\":false}";  // Cancel changes nothing
                            else if (f.replaceWithData(content.data(), content.size())) r = "{\"ok\":true}";
                            else r = "{\"error\":" + juce::String(vjp8::jsonQuote(f.getFullPathName().toStdString())) + "}";
                            emit("vjp8Reply", "{\"id\":" + juce::String(id) + ",\"reply\":" + r + "}");
                          });
    return {};
  }
  const vjp8::UiRequest r = vjp8::handleUiMessage(proc_.instrument(), msgJson);
  switch (r.kind) {
    case vjp8::UiRequest::ExportBank: {
      vjp8::Snapshot s;
      proc_.instrument().snapshot(s);
      return reply("{\"t\":\"export\",\"name\":\"VJP8 bank.vjp8bank\",\"text\":" + vjp8::jsonQuote(vjp8::writeBankFile(s.model.bank)) + "}");
    }
    case vjp8::UiRequest::ExportPatch: {
      vjp8::Snapshot s;
      proc_.instrument().snapshot(s);
      const vjp8::HalfBuffer& h = s.model.half[s.model.perf.panelMode == vjp8::PM_UPPER ? vjp8::kUpper : vjp8::kLower];
      vjp8::Slot slot{h.patch, h.name};
      return reply("{\"t\":\"export\",\"name\":" + vjp8::jsonQuote(vjp8::patchExportName(h.name) + ".vjp8") +
                   ",\"text\":" + vjp8::jsonQuote(vjp8::writePatchFile(slot)) + "}");
    }
    case vjp8::UiRequest::LoadFile:
      return reply("{\"t\":\"loadFile\",\"status\":\"" + r.type + "\",\"req\":" + std::to_string(r.requestId) + "}");
    default: return reply("{}");
  }
}

}  // namespace vjp8plugin
