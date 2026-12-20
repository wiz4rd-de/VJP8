// VSX-8 data model (SPEC §4).
#pragma once

#include <cstdint>
#include <cstring>

namespace vsx8 {

constexpr int kNumBytes = 24;
constexpr int kNumSwitches = 14;
constexpr int kNumFields = kNumBytes + kNumSwitches;  // patch field index: 0..23 bytes, 24..37 switches
constexpr int kNameMax = 12;
constexpr int kNumSlots = 64;
constexpr int kNumPresets = 8;
constexpr int kNumVoices = 8;
constexpr int kVoicesPerHalf = 4;

// Halves: index 0 = Upper (voices 1-4), 1 = Lower (voices 5-8).
constexpr int kUpper = 0;
constexpr int kLower = 1;

// Byte fields (§4.1).
enum ByteField : int {
  B_LFO_RATE = 0, B_LFO_DELAY, B_VCO_LFO, B_VCO_ENV, B_PWM, B_XMOD, B_VCO2_RANGE, B_VCO2_FINE,
  B_MIX, B_HPF, B_VCF_FREQ, B_VCF_RES, B_VCF_ENV, B_VCF_LFO, B_VCF_KF, B_VCA_LEVEL,
  B_ENV1_A, B_ENV1_D, B_ENV1_S, B_ENV1_R, B_ENV2_A, B_ENV2_D, B_ENV2_S, B_ENV2_R
};

// Switch fields (§4.1).
enum SwitchField : int {
  W_LFO_WAVE = 0, W_MOD_DEST, W_PWM_MODE, W_VCO1_RANGE, W_VCO1_WAVE, W_SYNC, W_VCO2_MODE,
  W_VCO2_WAVE, W_VCF_SLOPE, W_VCF_ENV_SEL, W_VCA_LFO, W_ENV1_KF, W_ENV1_POL, W_ENV2_KF
};

// Number of positions of each switch field; a value outside the range reads as 0 (§4.1).
constexpr uint8_t kSwitchPositions[kNumSwitches] = {4, 3, 3, 4, 4, 2, 2, 4, 2, 2, 4, 2, 2, 2};

struct Patch {
  uint8_t b[kNumBytes];
  uint8_t w[kNumSwitches];

  // The §4.1 reading of a switch field.
  int sw(int i) const { return w[i] < kSwitchPositions[i] ? w[i] : 0; }
  bool operator==(const Patch& o) const {
    return std::memcmp(b, o.b, sizeof b) == 0 && std::memcmp(w, o.w, sizeof w) == 0;
  }
  bool operator!=(const Patch& o) const { return !(*this == o); }
};

struct Name {
  char c[kNameMax + 1];  // NUL-terminated, already normalised (§4.4)
  bool operator==(const Name& o) const { return std::strcmp(c, o.c) == 0; }
  bool operator!=(const Name& o) const { return !(*this == o); }
};

struct Slot {
  Patch patch;
  Name name;
};

enum KeyMode : uint8_t { KM_DUAL = 0, KM_SPLIT = 1, KM_WHOLE = 2 };
enum AssignMode : uint8_t { AM_SOLO = 0, AM_UNISON = 1, AM_POLY1 = 2, AM_POLY2 = 3 };
enum PanelMode : uint8_t { PM_LOWER = 0, PM_UPPER = 1 };
enum ArpMode : uint8_t { ARP_OFF = 0, ARP_UP = 1, ARP_DOWN = 2, ARP_UD = 3, ARP_RANDOM = 4 };
enum PortaMode : uint8_t { PORTA_UPPER_ONLY = 0, PORTA_OFF = 1, PORTA_ON = 2 };

struct Preset {
  uint8_t keyMode;  // KeyMode
  uint8_t lower;    // slot 1..64
  uint8_t upper;    // slot 1..64
};

struct Bank {
  Slot slots[kNumSlots];
  Preset presets[kNumPresets];
};

// Performance settings (§4.3), with their defaults.
struct Perf {
  uint8_t keyMode = KM_WHOLE;
  uint8_t splitPoint = 60;
  uint8_t panelMode = PM_UPPER;
  uint8_t assign = AM_POLY1;
  uint8_t holdLower = 0;
  uint8_t holdUpper = 0;
  uint8_t arpMode = ARP_OFF;
  uint8_t arpRange = 4;
  uint8_t arpRate = 128;
  uint8_t arpClock = 0;  // 0 INT, 1 EXT
  uint8_t portaTime = 0;
  uint8_t portaMode = PORTA_OFF;
  uint8_t bendVco = 34;
  uint8_t bendVcf = 0;
  uint8_t bendVco1Sw = 1;
  uint8_t bendVco2Sw = 1;
  uint8_t bendVcfSw = 0;
  uint8_t modVco = 8;
  uint8_t modVcf = 0;
  uint8_t modVcoSw = 1;
  uint8_t modVcfSw = 0;
  uint8_t modRise = 0;
  uint8_t balance = 128;
  uint8_t tune = 128;
  uint8_t volume = 255;
  uint8_t midiChannel = 1;  // 1..16
  uint8_t omni = 1;
  uint8_t memProtect = 1;
};

enum class Routing { Mix, Split };

// Engine settings (§4.5, §9.4 public API).
struct Settings {
  int kcvBits = 14;
  int variationPct = 50;
  Routing routing = Routing::Mix;
  bool velocityToVca = false;
  int extClockDiv = 6;
  int oversample = 2;
};

}  // namespace vsx8
