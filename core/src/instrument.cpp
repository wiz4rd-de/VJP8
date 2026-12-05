#include "vjp8/instrument.h"

#include <atomic>

#include "src/core.h"

namespace vjp8 {

struct Instrument::Impl {
  Core core;
  CommandQueue commands;
  std::atomic<int> latency{0};
};

Instrument::Instrument(double hostSampleRate, int maxBlock) : impl_(new Impl) {
  prepare(hostSampleRate, maxBlock);
}

Instrument::~Instrument() { delete impl_; }

void Instrument::prepare(double hostSampleRate, int maxBlock) {
  impl_->core.prepare(hostSampleRate, maxBlock);
  impl_->latency.store(impl_->core.engine.latencySamples());
}

bool Instrument::post(const Command& c) { return impl_->commands.push(c); }

bool Instrument::pollEvent(Event&) { return false; }

void Instrument::midi(const uint8_t* bytes, int len, int sampleOffset) {
  // The wrapper's stream (host, or the standalone's MIDI inputs) is port 16; the web page posts
  // its Web MIDI inputs as Midi commands with ports 0..15.
  const uint64_t at = impl_->core.engine.sampleCounter() + static_cast<uint64_t>(sampleOffset < 0 ? 0 : sampleOffset);
  impl_->core.midiIn(16, bytes, len, at);
}

void Instrument::render(float* L, float* R, int n) {
  if (n <= 0) return;
  impl_->core.render(L, R, n, impl_->commands);
  impl_->latency.store(impl_->core.engine.latencySamples(), std::memory_order_relaxed);
}

int Instrument::latencySamples() const { return impl_->latency.load(std::memory_order_relaxed); }

void Instrument::saveState(StateBlob& b) const { b.size = 0; }

bool Instrument::loadState(const StateBlob&) { return true; }

#ifdef VJP8_TEST_BUILD
Core& Instrument::core() { return impl_->core; }
Engine& Instrument::engine() { return impl_->core.engine; }
#endif

}  // namespace vjp8
