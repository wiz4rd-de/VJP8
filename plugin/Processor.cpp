#include "Processor.h"

#include <cstring>

#include "Editor.h"
#include "src/snapshot.h"

namespace vjp8plugin {

namespace {
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
}  // namespace

Processor::Processor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread("VJP8 engine") {
  inst_ = std::make_unique<vjp8::Instrument>(48000.0, 512);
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
  keptBytes_.assign(65536, 0);
  keptEvents_.assign(4096, KeptEvent{0, 0});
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

void Processor::keepMidi(const juce::MidiBuffer& midi) {
  for (const auto meta : midi) {
    const size_t size = static_cast<size_t>(meta.numBytes);
    if (keptEventCount_ == keptEvents_.size() || keptByteCount_ + size > keptBytes_.size()) return;
    std::memcpy(keptBytes_.data() + keptByteCount_, meta.data, size);
    keptEvents_[keptEventCount_++] = KeptEvent{static_cast<uint32_t>(keptByteCount_), static_cast<uint32_t>(size)};
    keptByteCount_ += size;
  }
}

void Processor::deliverKeptMidi() {
  for (size_t i = 0; i < keptEventCount_; ++i)
    inst_->midi(keptBytes_.data() + keptEvents_[i].offset, static_cast<int>(keptEvents_[i].size), 0);
  keptEventCount_ = keptByteCount_ = 0;
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
  const double t0 = nowMs();
  lastAudioMs_.store(t0);
  audioCallbacks_.fetch_add(1);
  const int n = buffer.getNumSamples();
  const int channels = buffer.getNumChannels();
  bool expected = false;
  if (!rendering_.compare_exchange_strong(expected, true, std::memory_order_acquire)) {
    // The engine thread is still inside render() (it stops at its next check of lastAudioMs_): this
    // block stays silent and its MIDI is delivered at the start of the next rendered block.
    keepMidi(midi);
    buffer.clear();
    return;
  }
  const int inside = inRender_.fetch_add(1) + 1;
  if (inside > maxConcurrent_.load()) maxConcurrent_.store(inside);
  deliverKeptMidi();
  for (const auto meta : midi) inst_->midi(meta.data, meta.numBytes, meta.samplePosition);
  const int maxBlock = static_cast<int>(scratchL_.size());
  for (int pos = 0; pos < n; pos += maxBlock) {
    const int chunk = std::min(maxBlock, n - pos);
    inst_->render(scratchL_.data(), scratchR_.data(), chunk);
    if (channels >= 2) {
      std::memcpy(buffer.getWritePointer(0, pos), scratchL_.data(), sizeof(float) * static_cast<size_t>(chunk));
      std::memcpy(buffer.getWritePointer(1, pos), scratchR_.data(), sizeof(float) * static_cast<size_t>(chunk));
    } else if (channels == 1) {
      vjp8::monoFromStereo(scratchL_.data(), scratchR_.data(), buffer.getWritePointer(0, pos), chunk);
    }
  }
  for (int ch = 2; ch < channels; ++ch) buffer.clear(ch, 0, n);
  inRender_.fetch_sub(1);
  rendering_.store(false, std::memory_order_release);
  renderCalls_.fetch_add(1);
  const double load = (nowMs() - t0) / (1000.0 * n / rate_.load());
  if (load > worstLoad_.load()) worstLoad_.store(load);
}

// §9.4 No audio running: when no audio callback has rendered for 50 ms, this thread renders at
// real-time pace in blocks of at most the prepared maximum and discards the output. It stops at
// once when an audio callback arrives, between two of its render() calls.
void Processor::run() {
  double debt = 0.0, last = nowMs();
  while (!threadShouldExit()) {
    wait(5);
    const double now = nowMs();
    const double elapsed = now - last;
    last = now;
    const uint32_t callbacks = audioCallbacks_.load();
    if (!prepared_ || now - lastAudioMs_.load() < 50.0) {
      debt = 0.0;
      continue;
    }
    debt += elapsed * rate_.load() / 1000.0;
    if (debt > rate_.load()) debt = rate_.load();  // never more than 1 s behind
    const int maxBlock = std::min(maxBlock_.load(), static_cast<int>(fallbackL_.size()));
    while (debt >= 1.0 && !threadShouldExit() && audioCallbacks_.load() == callbacks) {
      const int chunk = static_cast<int>(std::min<double>(debt, maxBlock));
      if (!renderGuarded(fallbackL_.data(), fallbackR_.data(), chunk)) break;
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
  vjp8::Event e;
  juce::String notices;
  bool programs = false;
  while (inst_->pollEvent(e)) {
    if (e.type == vjp8::EvType::HostParam && e.b >= 0 && e.b < kNumParams) {
      auto* p = params_[static_cast<size_t>(e.b)];
      lastValue_[static_cast<size_t>(e.b)].store(e.c);
      if (valueOf(*p) != e.c) {
        applyingFromCore_.store(e.b);
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(e.c)));
        applyingFromCore_.store(-1);
      }
    } else if (e.type == vjp8::EvType::ProgramNames) {
      programs = true;
    } else if (e.type == vjp8::EvType::Notice) {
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
  vjp8::Snapshot s;
  inst_->snapshot(s);
  return s.model.half[s.model.perf.panelMode == vjp8::PM_UPPER ? vjp8::kUpper : vjp8::kLower].slot;
}

void Processor::setCurrentProgram(int index) {
  vjp8::Command c;
  c.type = vjp8::CmdType::HostProgram;
  c.source = vjp8::Source::Host;
  c.a = index;
  inst_->post(c);
}

const juce::String Processor::getProgramName(int index) {
  if (index < 0 || index >= 64) return {};
  vjp8::Snapshot s;
  inst_->snapshot(s);
  return juce::String(s.model.bank.slots[index].name.c);
}

void Processor::getStateInformation(juce::MemoryBlock& destData) {
  vjp8::StateBlob blob;
  inst_->saveState(blob);
  destData.replaceAll(blob.data, blob.size);
}

void Processor::setStateInformation(const void* data, int sizeInBytes) {
  if (isStandalone()) return;  // the standalone keeps its own state.bin (R-D2)
  vjp8::StateBlob blob;
  blob.size = sizeInBytes > 0 && static_cast<size_t>(sizeInBytes) <= vjp8::kStateBlobMax ? static_cast<uint32_t>(sizeInBytes) : 0u;
  if (sizeInBytes > 0 && blob.size == 0) {
    std::memcpy(blob.data, "OVERSIZED!", 10);  // larger than any state: discarded with rE
    blob.size = 10;
  } else if (blob.size) {
    std::memcpy(blob.data, data, blob.size);
  }
  inst_->loadState(blob);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

}  // namespace vjp8plugin

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new vjp8plugin::Processor(); }
