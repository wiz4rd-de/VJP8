// The VSX-8 AudioProcessor (SPEC §4.8, §9.3, §9.4): host parameters and programs, the state calls,
// and the engine-thread handover when no audio runs.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <functional>
#include <memory>

#include "Params.h"
#include "StateStore.h"
#include "vsx8/instrument.h"

namespace vsx8plugin {

class Processor : public juce::AudioProcessor,
                  private juce::AudioProcessorParameter::Listener,
                  private juce::Timer,
                  private juce::Thread {
 public:
  Processor();
  ~Processor() override;

  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override;
  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
  using AudioProcessor::processBlock;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }
  const juce::String getName() const override { return "VSX-8"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 10.0; }

  int getNumPrograms() override { return 64; }
  int getCurrentProgram() override;
  void setCurrentProgram(int index) override;
  const juce::String getProgramName(int index) override;
  void changeProgramName(int, const juce::String&) override {}

  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  vsx8::Instrument& instrument() { return *inst_; }
  const std::vector<juce::RangedAudioParameter*>& params() const { return params_; }
  bool isStandalone() const { return wrapperType == wrapperType_Standalone; }
  StateStore* store() { return store_.get(); }
  // The editor's notice sink (bank-manager notices, §5.5); called on the message thread.
  std::function<void(const juce::String&)> onNotices;
  // The editor's window width, kept for reopening at the last size (§4.5 Zoom).
  int lastEditorWidth = 0;
  // Called on the message thread: pulls core events and reports host-parameter changes. Public so
  // that tests can pump it without a running message loop.
  void pumpEvents();
  // Test builds: the most threads ever inside render() at once (§9.4: never more than one).
  int maxConcurrentRenders() const { return maxConcurrent_.load(); }
  int renderCalls() const { return renderCalls_.load(); }
  double worstRenderLoad() const { return worstLoad_.load(); }
  // Test builds: threads inside render() right now (the engine thread when no audio runs).
  int rendersInProgress() const { return inRender_.load(); }
  // Test builds: host writes that changed a value and were posted to the core (R-S1).
  int hostWritesPosted() const { return hostWrites_.load(); }
  // Test builds: samples the engine thread rendered, and its largest render() call.
  long long fallbackSamples() const { return fallbackSamples_.load(); }
  // Test builds: the end of the time the last processBlock covers (§9.4 counts 50 ms from it).
  double audioCoveredUntilMs() const { return lastAudioMs_.load(); }
  int maxFallbackChunk() const { return maxFallbackChunk_.load(); }

 private:
  void parameterValueChanged(int index, float newValue) override;
  void parameterGestureChanged(int, bool) override {}
  void timerCallback() override;
  void run() override;
  bool renderGuarded(float* L, float* R, int n);

  std::unique_ptr<vsx8::Instrument> inst_;
  std::vector<juce::RangedAudioParameter*> params_;
  std::array<std::atomic<int>, kNumParams> lastValue_{};
  std::atomic<int> applyingFromCore_{-1};
  std::atomic<bool> rendering_{false};
  std::atomic<int> inRender_{0}, maxConcurrent_{0}, renderCalls_{0}, hostWrites_{0};
  std::atomic<double> worstLoad_{0.0};
  std::atomic<double> lastAudioMs_{-1e9};
  std::atomic<uint32_t> audioCallbacks_{0};
  std::atomic<long long> fallbackSamples_{0};
  std::atomic<int> maxFallbackChunk_{0};
  std::atomic<bool> prepared_{false};
  std::atomic<double> rate_{48000.0};
  std::atomic<int> maxBlock_{512};
  std::vector<float> scratchL_, scratchR_, fallbackL_, fallbackR_;
  std::unique_ptr<StateStore> store_;
  int reportedLatency_ = -1;
};

}  // namespace vsx8plugin
