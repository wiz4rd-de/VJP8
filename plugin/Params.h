// The 98 host parameters (SPEC §4.8): IDs, types, names, value strings, and their mapping to the core.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "vjp8/instrument.h"

namespace vjp8plugin {

constexpr int kNumParams = 98;

// Adds the 98 parameters to the processor, in §4.8 order, and returns them in that order.
std::vector<juce::RangedAudioParameter*> createParameters(juce::AudioProcessor& processor);

// The core value of a parameter (a byte, or a choice index) and back.
int valueOf(const juce::RangedAudioParameter& p);
// The command a host write of `value` to parameter `index` becomes (applied at the next boundary).
vjp8::Command hostWriteCommand(int index, int value);

// The §4.8 ID suffixes of the 24 bytes (the 14 switch keys are those of §4.6).
extern const char* const kByteIds[24];
extern const char* const kPerfIds[22];

}  // namespace vjp8plugin
