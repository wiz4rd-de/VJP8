#include "Processor.h"

#include <algorithm>
#include <cstring>
#include <thread>
#if !defined(_WIN32)
#include <time.h>
#endif
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
#include <immintrin.h>
#endif

#include "Editor.h"
#include "src/snapshot.h"

namespace vsx8plugin {

namespace {
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
// The time the calling thread has spent on a CPU (ms), for the render load (AC-PL3): it leaves out
// the time the OS ran other threads, which on a busy or throttled machine can be longer than the
// render itself. Windows has no fine-grained equivalent (GetThreadTimes counts in scheduler ticks of
// about 15.6 ms), so there it is the wall clock.
double threadCpuMs() {
#if defined(_WIN32)
  return nowMs();
#else
  timespec ts{};
  clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
  return 1000.0 * static_cast<double>(ts.tv_sec) + 1e-6 * static_cast<double>(ts.tv_nsec);
#endif
}
constexpr int kFallbackChunk = 64;  // samples per engine-thread render() call
constexpr double kSpinMs = 2.0;     // processBlock spins this long for the engine thread before yielding
// A CPU hint inside a busy-wait loop.
inline void cpuRelax() {
#if defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86)
  _mm_pause();
#elif defined(__aarch64__) || defined(__arm__)
  __asm__ __volatile__("yield");
#endif
}
}  // namespace

Processor::Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread("VSX-8 engine") {
  inst_ = std::make_unique<vsx8::Instrument>(48000.0, 512);
  // Computer keyboard play: on in the standalone, off in the plugin (§4.5).
  inst_->setKeyboardPlayDefault(isStandalone());
  params_ = createParameters(*this);
  for (size_t i = 0; i < params_.size(); ++i) {
    lastValue_[i].store(valueOf(*params_[i]));
    params_[i]->addListener(this);
  }
  scratchL_.assign(8192, 0.0f);
  scratchR_.assign(8192, 0.0f);
  fallbackL_.assign(8192, 0.0f);
  fallbackR_.assign(8192, 0.0f);
  if (isStandalone()) {
    store_ = std::make_unique<StateStore>(*inst_, StateStore::defaultDirectory());
    store_->load();  // F-1: before the first render; notes work from the first render
  }
  prepared_ = true;
  startTimerHz(60);
  startThread(juce::Thread::Priority::high);
}

Processor::~Processor() {
  stopThread(2000);
  stopTimer();
  if (store_) store_->save();  // the final save on quit (F-15)
  for (auto* p : params_) p->removeListener(this);
}

void Processor::prepareToPlay(double sampleRate, int samplesPerBlock) {
  // prepare() may allocate and must not run while another thread renders: take the engine.
  bool expected = false;
  while (!rendering_.compare_exchange_weak(expected, true)) {
    expected = false;
    juce::Thread::sleep(1);
  }
  rate_ = sampleRate;
  maxBlock_ = std::max(1, samplesPerBlock);
  inst_->prepare(sampleRate, std::max(1, samplesPerBlock));
  if (static_cast<int>(scratchL_.size()) < samplesPerBlock) {
    scratchL_.assign(static_cast<size_t>(samplesPerBlock), 0.0f);
    scratchR_.assign(static_cast<size_t>(samplesPerBlock), 0.0f);
  }
  rendering_ = false;
  setLatencySamples(inst_->latencySamples());
  reportedLatency_ = inst_->latencySamples();
}

void Processor::releaseResources() {}

bool Processor::isBusesLayoutSupported(const BusesLayout& layouts) const {
  if (layouts.inputBuses.size() > 0 && !layouts.getMainInputChannelSet().isDisabled()) return false;
  const auto out = layouts.getMainOutputChannelSet();
  return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

bool Processor::renderGuarded(float* L, float* R, int n) {
  bool expected = false;
  if (!rendering_.compare_exchange_strong(expected, true, std::memory_order_acquire)) return false;
  const int inside = inRender_.fetch_add(1) + 1;
  if (inside > maxConcurrent_.load()) maxConcurrent_.store(inside);
  inst_->render(L, R, n);
  inRender_.fetch_sub(1);
  rendering_.store(false, std::memory_order_release);
  return true;
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
  const double t0 = nowMs();
  const int n = buffer.getNumSamples();
  const int channels = buffer.getNumChannels();
  // "No audio running" (§9.4) is counted from the end of the time this block covers, so a host
  // block period longer than 50 ms does not count as stopped audio.
  lastAudioMs_.store(t0 + 1000.0 * n / rate_.load());
  audioCallbacks_.fetch_add(1);
  // The engine thread may be inside one of its short render() calls (at most kFallbackChunk
  // samples); it renders no further once it sees audioCallbacks_ change. Wait for that call to end,
  // outside render(), so this block is always rendered with its own MIDI.
  // It spins (without lock or allocation) for up to kSpinMs, then yields between tries.
  bool expected = false;
  for (int spins = 0; !rendering_.compare_exchange_weak(expected, true, std::memory_order_acquire); ++spins) {
    expected = false;
    if ((spins & 63) != 63 || nowMs() - t0 < kSpinMs) cpuRelax();
    else std::this_thread::yield();
  }
  const int inside = inRender_.fetch_add(1) + 1;
  if (inside > maxConcurrent_.load()) maxConcurrent_.store(inside);
  const double renderStart = threadCpuMs();  // the render load excludes the wait above
  for (const auto meta : midi) inst_->midi(meta.data, meta.numBytes, meta.samplePosition);
  const int maxBlock = static_cast<int>(scratchL_.size());
  for (int pos = 0; pos < n; pos += maxBlock) {
    const int chunk = std::min(maxBlock, n - pos);
    inst_->render(scratchL_.data(), scratchR_.data(), chunk);
    if (channels >= 2) {
      std::memcpy(buffer.getWritePointer(0, pos), scratchL_.data(), sizeof(float) * static_cast<size_t>(chunk));
      std::memcpy(buffer.getWritePointer(1, pos), scratchR_.data(), sizeof(float) * static_cast<size_t>(chunk));
    } else if (channels == 1) {
      vsx8::monoFromStereo(scratchL_.data(), scratchR_.data(), buffer.getWritePointer(0, pos), chunk);
    }
  }
  for (int ch = 2; ch < channels; ++ch) buffer.clear(ch, 0, n);
  inRender_.fetch_sub(1);
  rendering_.store(false, std::memory_order_release);
  renderCalls_.fetch_add(1);
  const double load = (threadCpuMs() - renderStart) / (1000.0 * n / rate_.load());
  if (load > worstLoad_.load()) worstLoad_.store(load);
}

// §9.4 No audio running: when no audio callback has rendered for 50 ms, this thread renders at
// real-time pace in calls of at most kFallbackChunk samples (below the prepared maximum) and
// discards the output. It stops when an audio callback arrives, between two of its render() calls,
// so an arriving processBlock waits for at most one short call.
void Processor::run() {
  double debt = 0.0, last = nowMs();
  while (!threadShouldExit()) {
    wait(5);
    const double now = nowMs();
    const double elapsed = now - last;
    last = now;
    const uint32_t callbacks = audioCallbacks_.load();
    const double stoppedAt = lastAudioMs_.load() + 50.0;  // audio counts as stopped from here
    if (!prepared_ || now < stoppedAt) {
      debt = 0.0;
      continue;
    }
    // real-time pace from the moment audio counts as stopped, not from this thread's previous wake
    debt += std::min(elapsed, now - stoppedAt) * rate_.load() / 1000.0;
    if (debt > rate_.load()) debt = rate_.load();  // never more than 1 s behind
    const int maxBlock = std::min({maxBlock_.load(), kFallbackChunk, static_cast<int>(fallbackL_.size())});
    while (debt >= 1.0 && !threadShouldExit() && audioCallbacks_.load() == callbacks) {
      const int chunk = static_cast<int>(std::min<double>(debt, maxBlock));
      if (!renderGuarded(fallbackL_.data(), fallbackR_.data(), chunk)) break;
      fallbackSamples_.fetch_add(chunk);
      if (chunk > maxFallbackChunk_.load()) maxFallbackChunk_.store(chunk);
      debt -= chunk;
    }
  }
}

// A host write (automation, or a host setting a value): posted to the core, applied at the next
// control boundary. Values the core itself reported back are not applied a second time (R-S3).
void Processor::parameterValueChanged(int index, float) {
  if (index < 0 || index >= kNumParams) return;
  if (applyingFromCore_.load() == index) return;
  const int v = valueOf(*params_[static_cast<size_t>(index)]);
  if (lastValue_[static_cast<size_t>(index)].exchange(v) == v) return;  // unchanged: no effect
  inst_->post(hostWriteCommand(index, v));
  hostWrites_.fetch_add(1);
}

void Processor::pumpEvents() {
  vsx8::Event e;
  juce::String notices;
  bool programs = false;
  while (inst_->pollEvent(e)) {
    if (e.type == vsx8::EvType::HostParam && e.b >= 0 && e.b < kNumParams) {
      auto* p = params_[static_cast<size_t>(e.b)];
      lastValue_[static_cast<size_t>(e.b)].store(e.c);
      if (valueOf(*p) != e.c) {
        applyingFromCore_.store(e.b);
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(e.c)));
        applyingFromCore_.store(-1);
      }
    } else if (e.type == vsx8::EvType::ProgramNames) {
      programs = true;
    } else if (e.type == vsx8::EvType::Notice) {
      notices += juce::String(notices.isEmpty() ? "" : ",") + "{\"notice\":" + juce::String(e.a) +
                 ",\"req\":" + juce::String(e.c) + "}";
    }
  }
  if (programs) updateHostDisplay(ChangeDetails().withProgramChanged(true));
  if (notices.isNotEmpty() && onNotices) onNotices("[" + notices + "]");
  const int latency = inst_->latencySamples();
  if (latency != reportedLatency_) {
    reportedLatency_ = latency;
    setLatencySamples(latency);  // an oversampling change updates the reported latency (R-E1)
  }
}

void Processor::timerCallback() {
  pumpEvents();
  if (store_) store_->tick(nowMs());
}

int Processor::getCurrentProgram() {
  vsx8::Snapshot s;
  inst_->snapshot(s);
  return s.model.half[s.model.perf.panelMode == vsx8::PM_UPPER ? vsx8::kUpper : vsx8::kLower].slot;
}

void Processor::setCurrentProgram(int index) {
  vsx8::Command c;
  c.type = vsx8::CmdType::HostProgram;
  c.source = vsx8::Source::Host;
  c.a = index;
  inst_->post(c);
}

const juce::String Processor::getProgramName(int index) {
  if (index < 0 || index >= 64) return {};
  vsx8::Snapshot s;
  inst_->snapshot(s);
  return juce::String::fromUTF8(s.model.bank.slots[index].name.c);
}

void Processor::getStateInformation(juce::MemoryBlock& destData) {
  vsx8::StateBlob blob;
  inst_->saveState(blob);
  destData.replaceAll(blob.data, blob.size);
}

void Processor::setStateInformation(const void* data, int sizeInBytes) {
  if (isStandalone()) return;  // the standalone keeps its own state.bin (R-D2)
  vsx8::StateBlob blob;
  blob.size = sizeInBytes > 0 && static_cast<size_t>(sizeInBytes) <= vsx8::kStateBlobMax ? static_cast<uint32_t>(sizeInBytes) : 0u;
  if (sizeInBytes > 0 && blob.size == 0) {
    std::memcpy(blob.data, "OVERSIZED!", 10);  // larger than any state: discarded with rE
    blob.size = 10;
  } else if (blob.size) {
    std::memcpy(blob.data, data, blob.size);
  }
  inst_->loadState(blob);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

}  // namespace vsx8plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new vsx8plugin::Processor(); }
