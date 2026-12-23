// The web build's entry points (SPEC §15.2, §9.4): the core compiled to WASM, rendered by a Wasm
// Audio Worklet, and driven from the page's main thread through the exported functions below.
// The instrument lives in shared memory: the main thread posts commands and reads snapshots, the
// audio thread renders. When no audio callback has rendered for 50 ms (no audio device, a failed
// context), the main thread renders itself at real-time pace and discards the output; an atomic
// flag makes sure render() never runs on two threads at once.
#include <emscripten.h>
#include <emscripten/webaudio.h>

#include <atomic>
#include <cstring>
#include <memory>
#include <string>

#include "files/files.h"
#include "files/json.h"
#include "files/names.h"
#include "src/bridge.h"
#include "src/maplibrary.h"
#include "src/snapshot.h"
#include "vsx8/instrument.h"

using namespace vsx8;

namespace {
std::unique_ptr<Instrument> g_inst;
ViewEncoder g_view;
std::string g_reply;
StateBlob g_blob;
std::atomic<bool> g_rendering{false};
std::atomic<uint32_t> g_audioBlocks{0};
uint32_t g_seenBlocks = 0;
double g_lastAudioMs = 0.0, g_lastTickMs = -1.0, g_fallbackDebt = 0.0;
double g_rate = 48000.0;
alignas(16) uint8_t g_workletStack[256 * 1024];
float g_scratchL[4096], g_scratchR[4096];

bool renderGuarded(float* L, float* R, int n) {
  bool expected = false;
  if (!g_rendering.compare_exchange_strong(expected, true, std::memory_order_acquire)) return false;
  g_inst->render(L, R, n);
  g_rendering.store(false, std::memory_order_release);
  return true;
}

bool process(int, const AudioSampleFrame*, int numOutputs, AudioSampleFrame* outputs, int, const AudioParamFrame*,
             void*) {
  if (numOutputs < 1 || !g_inst) return true;
  AudioSampleFrame& out = outputs[0];
  const int n = out.samplesPerChannel;
  float* L = out.data;
  float* R = out.numberOfChannels > 1 ? out.data + n : g_scratchR;
  if (!renderGuarded(L, R, n)) {
    // the main thread is still rendering in place of audio: this block stays silent
    std::memset(L, 0, sizeof(float) * static_cast<size_t>(n));
    if (out.numberOfChannels > 1) std::memset(R, 0, sizeof(float) * static_cast<size_t>(n));
  }
  g_audioBlocks.fetch_add(1, std::memory_order_relaxed);
  return true;
}

EM_JS(void, vsx8_node_ready, (int node, int ok), {
  if (Module.onVsx8Node) Module.onVsx8Node(ok ? emscriptenGetAudioObject(node) : null);
});

void processorCreated(EMSCRIPTEN_WEBAUDIO_T ctx, bool ok, void*) {
  if (!ok) {
    vsx8_node_ready(0, 0);
    return;
  }
  int channels[1] = {2};
  EmscriptenAudioWorkletNodeCreateOptions o{};
  o.numberOfInputs = 0;
  o.numberOfOutputs = 1;
  o.outputChannelCounts = channels;
  const EMSCRIPTEN_WEBAUDIO_T node = emscripten_create_wasm_audio_worklet_node(ctx, "vsx8", &o, process, nullptr);
  vsx8_node_ready(node, 1);
}

void workletStarted(EMSCRIPTEN_WEBAUDIO_T ctx, bool ok, void*) {
  if (!ok) {
    vsx8_node_ready(0, 0);
    return;
  }
  WebAudioWorkletProcessorCreateOptions o{};
  o.name = "vsx8";
  emscripten_create_wasm_audio_worklet_processor_async(ctx, &o, processorCreated, nullptr);
}

// The presets that the page read from IndexedDB, for one request (R-M5). A request changes at most one
// entry; the page applies that change to its own array, so entries it does not understand survive.
class PageMaps : public MapStore {
 public:
  explicit PageMaps(const std::string& json) {
    error = "browser storage";
    ok_ = parseJson(json, stored_) && stored_.type == JVal::Arr;
  }
  bool read(std::vector<StoredMap>& out) override {
    for (size_t i = 0; ok_ && i < stored_.arr.size(); ++i) out.push_back({std::to_string(i), stored_.arr[i].s});
    return ok_;
  }
  bool write(const std::string& id, const std::string&, const std::string& text) override {
    edit_ = "{\"at\":" + (id.empty() ? "-1" : id) + ",\"text\":" + jsonQuote(text) + "}";
    return ok_;
  }
  bool remove(const std::string& id) override {
    edit_ = "{\"at\":" + id + ",\"text\":null}";
    return ok_;
  }
  const std::string& edit() const { return edit_; }

 private:
  JVal stored_;
  bool ok_ = false;
  std::string edit_ = "null";
};

const char* reply(std::string s) {
  g_reply = std::move(s);
  return g_reply.c_str();
}
}  // namespace

extern "C" {

// Creates the instrument at the context's rate (48 kHz when no context could start).
EMSCRIPTEN_KEEPALIVE void vsx8_init(double rate, int keyboardPlayDefault) {
  g_rate = rate;
  g_inst = std::make_unique<Instrument>(rate, 4096);
  g_inst->setKeyboardPlayDefault(keyboardPlayDefault != 0);
}

// Loads a state and renders one control step (output discarded), so the loaded state is applied
// and the next view already shows it (R-S3: the page shows no value from before the load).
EMSCRIPTEN_KEEPALIVE int vsx8_load_state(const uint8_t* data, int len) {
  if (!g_inst) return 0;
  g_blob.size = (len <= 0 || static_cast<size_t>(len) > kStateBlobMax) ? 0u : static_cast<uint32_t>(len);
  if (g_blob.size) std::memcpy(g_blob.data, data, g_blob.size);
  const int ok = g_inst->loadState(g_blob) ? 1 : 0;
  renderGuarded(g_scratchL, g_scratchR, 32);
  return ok;
}

EMSCRIPTEN_KEEPALIVE const uint8_t* vsx8_save_state() {
  g_inst->saveState(g_blob);
  return g_blob.data;
}
EMSCRIPTEN_KEEPALIVE int vsx8_state_size() { return static_cast<int>(g_blob.size); }

EMSCRIPTEN_KEEPALIVE int vsx8_model_gen() {
  Snapshot s;
  g_inst->snapshot(s);
  return static_cast<int>(s.modelGen);
}

// A UI message (src/bridge.h); returns a JSON reply for the page.
EMSCRIPTEN_KEEPALIVE const char* vsx8_ui(const char* json) {
  const UiRequest r = handleUiMessage(*g_inst, json);
  switch (r.kind) {
    case UiRequest::LoadFile:
      return reply("{\"t\":\"loadFile\",\"status\":\"" + r.type + "\",\"req\":" + std::to_string(r.requestId) + "}");
    case UiRequest::ExportBank: {
      Snapshot s;
      g_inst->snapshot(s);
      return reply("{\"t\":\"export\",\"name\":\"VSX-8 bank.vsx8bank\",\"text\":" + jsonQuote(writeBankFile(s.model.bank)) +
                   "}");
    }
    case UiRequest::ExportPatch: {
      Snapshot s;
      g_inst->snapshot(s);
      const HalfBuffer& h = s.model.half[s.model.perf.panelMode == PM_UPPER ? kUpper : kLower];
      Slot slot{h.patch, h.name};
      return reply("{\"t\":\"export\",\"name\":" + jsonQuote(patchExportName(h.name) + ".vsx8") +
                   ",\"text\":" + jsonQuote(writePatchFile(slot)) + "}");
    }
    case UiRequest::Malformed: return reply("{\"t\":\"error\"}");
    default: return reply("{}");
  }
}

// A preset message (src/maplibrary.h). `stored` is the page's array of preset files as JSON, or null when
// the browser's storage failed. Returns {"reply":...,"edit":null|{"at":index,"text":...}}: the entry to
// replace (at -1: to add; text null: to remove).
EMSCRIPTEN_KEEPALIVE const char* vsx8_midi_presets(const char* json, const char* stored) {
  Snapshot s;
  g_inst->snapshot(s);
  PageMaps maps(stored);
  const std::string r = handleMapRequest(maps, s.model.midiMap, json);
  return reply("{\"reply\":" + r + ",\"edit\":" + maps.edit() + "}");
}

// The view for the UI: complete, or the changes since the last call ("" when none).
EMSCRIPTEN_KEEPALIVE const char* vsx8_view(int complete) {
  Snapshot s;
  g_inst->snapshot(s);
  return reply(g_view.encode(s, complete != 0));
}

// Events for the page: bank-manager notices.
EMSCRIPTEN_KEEPALIVE const char* vsx8_events() {
  std::string out = "[";
  Event e;
  bool first = true;
  while (g_inst->pollEvent(e)) {
    if (e.type != EvType::Notice) continue;
    out += (first ? "" : ",") + std::string("{\"notice\":") + std::to_string(e.a) + ",\"req\":" + std::to_string(e.c) + "}";
    first = false;
  }
  return reply(out + "]");
}

// Starts audio on a context registered with emscriptenRegisterAudioObject.
EMSCRIPTEN_KEEPALIVE void vsx8_start_audio(int ctx) {
  emscripten_start_wasm_audio_worklet_thread_async(ctx, g_workletStack, sizeof g_workletStack, workletStarted, nullptr);
}

// Called by the page every ~10 ms. When no audio callback has rendered for 50 ms, renders the
// elapsed time itself and discards the output (§9.4 No audio running). Returns 1 when it rendered.
EMSCRIPTEN_KEEPALIVE int vsx8_fallback_tick(double nowMs) {
  if (!g_inst) return 0;
  const uint32_t blocks = g_audioBlocks.load(std::memory_order_relaxed);
  if (blocks != g_seenBlocks) {
    g_seenBlocks = blocks;
    g_lastAudioMs = nowMs;
    g_lastTickMs = nowMs;
    g_fallbackDebt = 0.0;
    return 0;
  }
  if (g_lastTickMs < 0.0) {
    g_lastTickMs = nowMs;
    g_lastAudioMs = nowMs;
  }
  const double elapsed = nowMs - g_lastTickMs;
  g_lastTickMs = nowMs;
  if (nowMs - g_lastAudioMs < 50.0) return 0;
  g_fallbackDebt += elapsed * g_rate / 1000.0;
  if (g_fallbackDebt > g_rate) g_fallbackDebt = g_rate;  // never more than 1 s behind
  int rendered = 0;
  while (g_fallbackDebt >= 1.0) {
    const int n = static_cast<int>(g_fallbackDebt > 4096.0 ? 4096.0 : g_fallbackDebt);
    if (!renderGuarded(g_scratchL, g_scratchR, n)) break;
    g_fallbackDebt -= n;
    rendered = 1;
  }
  return rendered;
}

EMSCRIPTEN_KEEPALIVE int vsx8_audio_blocks() { return static_cast<int>(g_audioBlocks.load()); }

}  // extern "C"
