#include "vsx8/instrument.h"

#include <atomic>

#include "files/state.h"
#include "src/core.h"
#include "src/snapshot.h"

namespace vsx8 {

#ifdef VSX8_TEST_BUILD
std::atomic<long> gTestLockCount{0};  // every lock the core takes (AC-E15.2)
#define VSX8_COUNT_LOCK() gTestLockCount.fetch_add(1)
#else
#define VSX8_COUNT_LOCK() (void)0
#endif

namespace {
// The reader-side lock of the state calls: a spinlock on an atomic flag, because the Wasm Workers
// build has no std::mutex. Only reader threads (UI, host state calls) contend for it, never the
// engine thread, and each holds it for a copy of the snapshot.
class SpinLock {
 public:
  void lock() {
    while (flag_.test_and_set(std::memory_order_acquire)) {
    }
  }
  void unlock() { flag_.clear(std::memory_order_release); }

 private:
  std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
};
struct Guard {
  explicit Guard(SpinLock& l) : l_(l) { l_.lock(); }
  ~Guard() { l_.unlock(); }
  SpinLock& l_;
};

// Single-writer single-reader triple buffer: the writer never waits, the reader always gets
// the newest complete value.
template <class T>
class TripleBuffer {
 public:
  T& back() { return buf_[back_]; }
  void publish() { back_ = mid_.exchange(back_ | kNew) & 3; }
  bool fetch() {
    if (!(mid_.load(std::memory_order_acquire) & kNew)) return false;
    front_ = mid_.exchange(front_) & 3;
    return true;
  }
  const T& front() const { return buf_[front_]; }

 private:
  static constexpr int kNew = 4;
  T buf_[3];
  std::atomic<int> mid_{1};
  int back_ = 0;
  int front_ = 2;
};

struct PendingLoad {
  Model model;
  bool reset = false;
  uint64_t seq = 0;
};
}  // namespace

struct Instrument::Impl {
  Core core;
  CommandQueue commands;
  EventQueue events;
  PayloadPool payloads;
  std::atomic<int> latency{0};

  // Engine thread -> readers.
  TripleBuffer<Snapshot> snaps;
  uint32_t publishedGen = 0;
  uint64_t lastPublish = 0;
  uint64_t appliedLoad = 0;

  // Loader -> engine thread.
  TripleBuffer<PendingLoad> loads;

  // Reader side (saveState, loadState, snapshot), serialised by readerMutex; never waits for the
  // engine thread.
  mutable SpinLock readerMutex;
  mutable bool haveFront = false;
  Model loaded;
  uint64_t loadedSeq = 0;

  void publish() {
    Snapshot& s = snaps.back();
    s.model = core.model;
    s.view = core.computeView();
    s.lever = core.engine.lever;
    s.padHeld = core.engine.padHeld;
    s.pedalDown = core.assigner.pedalDown();
    s.splitLearn = core.panel.splitLearn;
    s.writeArmed = core.panel.writeArmed;
    s.pendingDigit = core.panel.pendingDigit;
    s.learn = core.learn;
    s.modelGen = core.modelGen;
    s.namesGen = core.namesGen;
    s.samples = core.engine.sampleCounter();
    s.loadSeq = appliedLoad;
    s.latency = core.engine.latencySamples();
    s.tunePasses = core.engine.computunePasses();
    snaps.publish();
    publishedGen = core.modelGen;
    lastPublish = s.samples;
  }
};

Instrument::Instrument(double hostSampleRate, int maxBlock) : impl_(new Impl) {
  impl_->core.attach(&impl_->events, &impl_->payloads);
  prepare(hostSampleRate, maxBlock);
}

Instrument::~Instrument() { delete impl_; }

void Instrument::prepare(double hostSampleRate, int maxBlock) {
  impl_->core.prepare(hostSampleRate, maxBlock);
  impl_->latency.store(impl_->core.engine.latencySamples());
  impl_->publish();
}

bool Instrument::post(const Command& c) { return impl_->commands.push(c); }

bool Instrument::pollEvent(Event& e) { return impl_->events.pop(e); }

void Instrument::midi(const uint8_t* bytes, int len, int sampleOffset) {
  // The wrapper's stream (host, or the standalone's MIDI inputs) is port 16; the web page posts
  // its Web MIDI inputs as Midi commands with ports 0..15.
  const uint64_t at = impl_->core.engine.sampleCounter() + static_cast<uint64_t>(sampleOffset < 0 ? 0 : sampleOffset);
  impl_->core.midiIn(16, bytes, len, at);
}

void Instrument::render(float* L, float* R, int n) {
  if (n <= 0) return;
  Impl& m = *impl_;
  if (m.loads.fetch()) {
    const PendingLoad& p = m.loads.front();
    m.core.loadModel(p.model, p.reset);
    m.appliedLoad = p.seq;
    m.publishedGen = m.core.modelGen - 1;  // force a publication
  }
  m.core.render(L, R, n, m.commands);
  m.latency.store(m.core.engine.latencySamples(), std::memory_order_relaxed);
  // Publish when the state changed, and for the display and LEDs at least every 256 samples.
  if (m.core.modelGen != m.publishedGen || m.core.engine.sampleCounter() - m.lastPublish >= 256) m.publish();
}

int Instrument::latencySamples() const { return impl_->latency.load(std::memory_order_relaxed); }

void Instrument::snapshot(Snapshot& out) const {
  VSX8_COUNT_LOCK();
  Guard lock(impl_->readerMutex);
  impl_->snaps.fetch();
  out = impl_->snaps.front();
}

void Instrument::saveState(StateBlob& b) const {
  VSX8_COUNT_LOCK();
  Guard lock(impl_->readerMutex);
  impl_->snaps.fetch();
  const Snapshot& s = impl_->snaps.front();
  // The more recent of the last loaded state and the state at the end of the last render().
  if (impl_->loadedSeq > s.loadSeq) serializeState(impl_->loaded, b);
  else serializeState(s.model, b);
}

bool Instrument::loadState(const StateBlob& b) {
  VSX8_COUNT_LOCK();
  Guard lock(impl_->readerMutex);
  impl_->snaps.fetch();
  const Snapshot& s = impl_->snaps.front();
  const Model& current = impl_->loadedSeq > s.loadSeq ? impl_->loaded : s.model;
  Model m;
  const StateLoad r = deserializeState(b, current, impl_->core.firstRun(), m);
  impl_->loaded = m;
  impl_->loadedSeq = impl_->loadedSeq + 1 > s.loadSeq ? impl_->loadedSeq + 1 : s.loadSeq + 1;
  PendingLoad& p = impl_->loads.back();
  p.model = m;
  p.reset = r == StateLoad::Reset;
  p.seq = impl_->loadedSeq;
  impl_->loads.publish();
  return r != StateLoad::Reset;
}

bool Instrument::postPatchLoad(const Slot& slot, int requestId) {
  const int i = impl_->payloads.claim();
  if (i < 0) return false;
  impl_->payloads.items[i].slot = slot;
  impl_->payloads.ready(i);
  Command c;
  c.type = CmdType::LoadPatch;
  c.a = i;
  c.c = requestId;
  if (!post(c)) {
    impl_->payloads.release(i);
    return false;
  }
  return true;
}

bool Instrument::postBankLoad(const Bank& bank, int requestId) {
  const int i = impl_->payloads.claim();
  if (i < 0) return false;
  impl_->payloads.items[i].bank = bank;
  impl_->payloads.ready(i);
  Command c;
  c.type = CmdType::LoadBank;
  c.a = i;
  c.c = requestId;
  if (!post(c)) {
    impl_->payloads.release(i);
    return false;
  }
  return true;
}

bool Instrument::postMapLoad(const MidiMap& map) {
  const int i = impl_->payloads.claim();
  if (i < 0) return false;
  impl_->payloads.items[i].map = map;
  impl_->payloads.ready(i);
  Command c;
  c.type = CmdType::LoadMap;
  c.a = i;
  if (!post(c)) {
    impl_->payloads.release(i);
    return false;
  }
  return true;
}

void Instrument::setKeyboardPlayDefault(bool on) {
  impl_->core.setKeyboardPlayDefault(on);
  impl_->core.model.keyboardPlay = on ? 1 : 0;
  impl_->publish();
}

#ifdef VSX8_TEST_BUILD
Core& Instrument::core() { return impl_->core; }
Engine& Instrument::engine() { return impl_->core.engine; }
#endif

}  // namespace vsx8
