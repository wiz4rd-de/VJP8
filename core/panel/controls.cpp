#include "panel/controls.h"

#include <cstring>

namespace vsx8 {

namespace {

const char* const kControlKeys[CTL_COUNT] = {
    "",
    // 1..24: bytes B0..B23
    "lfo_rate", "lfo_delay", "vco_lfo", "vco_env", "pwm", "xmod", "vco2_range", "vco2_fine", "mix", "hpf",
    "vcf_freq", "vcf_res", "vcf_env", "vcf_lfo", "vcf_kf", "vca_level",
    "env1_a", "env1_d", "env1_s", "env1_r", "env2_a", "env2_d", "env2_s", "env2_r",
    // 25..38: switches W0..W13
    "lfo_wave", "mod_dest", "pwm_mode", "vco1_range", "vco1_wave", "sync", "vco2_mode", "vco2_wave",
    "vcf_slope", "vcf_env_sel", "vca_lfo", "env1_kf", "env1_pol", "env2_kf",
    // 39..57: performance controls
    "volume", "balance", "arp_rate", "arp_clock", "tune",
    "bend_vco1_sw", "bend_vco2_sw", "bend_vcf_sw", "mod_vco_sw", "mod_vcf_sw",
    "bend_vco", "bend_vcf", "mod_vco", "mod_vcf", "mod_rise", "pad", "porta_time", "porta_mode", "lever",
    // 58..95: panel buttons
    "btn_arp_range1", "btn_arp_range2", "btn_arp_range3", "btn_arp_range4",
    "btn_arp_up", "btn_arp_down", "btn_arp_ud", "btn_arp_random",
    "btn_assign_solo", "btn_assign_unison", "btn_assign_poly1", "btn_assign_poly2",
    "btn_hold_lower", "btn_hold_upper", "btn_key_dual", "btn_key_split", "btn_key_whole",
    "btn_panel_lower", "btn_panel_upper",
    "btn_patch1", "btn_patch2", "btn_patch3", "btn_patch4", "btn_patch5", "btn_patch6", "btn_patch7", "btn_patch8",
    "btn_manual",
    "btn_preset_a", "btn_preset_b", "btn_preset_c", "btn_preset_d", "btn_preset_e", "btn_preset_f", "btn_preset_g",
    "btn_preset_h",
    "btn_write", "btn_tune"};

constexpr int kNumModes = 3;
const char* const kModeKeys[kNumModes] = {"value", "step", "onoff"};

struct Assignment {
  uint8_t cc, control;
};
constexpr uint8_t B(int field) { return static_cast<uint8_t>(CTL_FIELD1 + field); }
constexpr uint8_t W(int field) { return static_cast<uint8_t>(CTL_FIELD1 + kNumBytes + field); }

// R-M1's table; all in mode Value, except CC65 (On/Off).
constexpr Assignment kClassic[] = {
    {1, CTL_PAD}, {5, CTL_PORTA_TIME}, {65, CTL_PORTA_MODE}, {7, CTL_VOLUME}, {8, CTL_BALANCE},
    {3, B(B_LFO_RATE)}, {9, B(B_LFO_DELAY)}, {12, W(W_LFO_WAVE)},
    {13, B(B_VCO_LFO)}, {14, B(B_VCO_ENV)}, {15, W(W_MOD_DEST)},
    {16, B(B_PWM)}, {17, W(W_PWM_MODE)},
    {18, B(B_XMOD)}, {19, W(W_VCO1_RANGE)}, {20, W(W_VCO1_WAVE)},
    {21, W(W_SYNC)}, {22, W(W_VCO2_MODE)}, {23, B(B_VCO2_RANGE)}, {24, B(B_VCO2_FINE)}, {25, W(W_VCO2_WAVE)},
    {26, B(B_MIX)}, {27, B(B_HPF)},
    {74, B(B_VCF_FREQ)}, {71, B(B_VCF_RES)}, {28, W(W_VCF_SLOPE)}, {29, B(B_VCF_ENV)},
    {30, W(W_VCF_ENV_SEL)}, {31, B(B_VCF_LFO)}, {70, B(B_VCF_KF)},
    {78, B(B_VCA_LEVEL)}, {79, W(W_VCA_LFO)},
    {102, B(B_ENV1_A)}, {103, B(B_ENV1_D)}, {104, B(B_ENV1_S)}, {105, B(B_ENV1_R)},
    {106, W(W_ENV1_KF)}, {107, W(W_ENV1_POL)},
    {73, B(B_ENV2_A)}, {75, B(B_ENV2_D)}, {76, B(B_ENV2_S)}, {72, B(B_ENV2_R)}, {77, W(W_ENV2_KF)}};

}  // namespace

const char* controlKey(int control) { return control > CTL_NONE && control < CTL_COUNT ? kControlKeys[control] : ""; }

int controlId(const char* key) {
  for (int c = CTL_NONE + 1; c < CTL_COUNT; ++c)
    if (std::strcmp(key, kControlKeys[c]) == 0) return c;
  return CTL_NONE;
}

int controlPositions(int control) {
  if (control >= W(0) && control < W(kNumSwitches)) return kSwitchPositions[control - W(0)];
  if (control == CTL_ARP_CLOCK || (control >= CTL_BEND_VCO1_SW && control <= CTL_MOD_VCF_SW)) return 2;
  return control == CTL_PORTA_MODE ? 3 : 0;
}

const char* midiModeKey(int mode) { return mode >= 0 && mode < kNumModes ? kModeKeys[mode] : ""; }

int midiModeId(const char* key) {
  for (int m = 0; m < kNumModes; ++m)
    if (std::strcmp(key, kModeKeys[m]) == 0) return m;
  return -1;
}

bool isReservedCc(int cc) { return cc == 0 || cc == 32 || cc == 64 || cc >= 120; }

bool controlHasMode(int control, int mode) {
  if (control <= CTL_NONE || control >= CTL_COUNT) return false;
  switch (mode) {
    case MM_VALUE: return true;
    case MM_STEP: return controlPositions(control) > 0;
    case MM_ONOFF: return control == CTL_PORTA_MODE;
    default: return false;
  }
}

void sanitizeMidiMap(MidiMap& m) {
  bool used[CTL_COUNT] = {};
  for (int cc = 0; cc < kNumCcs; ++cc) {
    const int c = m.control[cc];
    if (isReservedCc(cc) || !controlHasMode(c, m.mode[cc]) || used[c]) {
      m.control[cc] = CTL_NONE;
      m.mode[cc] = MM_VALUE;
      continue;
    }
    used[c] = true;
  }
}

int ccOfControl(const MidiMap& m, int control) {
  if (control <= CTL_NONE || control >= CTL_COUNT) return -1;
  for (int cc = 0; cc < kNumCcs; ++cc)
    if (m.control[cc] == control) return cc;
  return -1;
}

int assignCc(MidiMap& m, int cc, int control, int mode) {
  if (cc < 0 || cc >= kNumCcs || isReservedCc(cc) || !controlHasMode(control, mode)) return CTL_NONE;
  const int before = m.control[cc], old = ccOfControl(m, control);
  if (old >= 0) {
    m.control[old] = CTL_NONE;
    m.mode[old] = MM_VALUE;
  }
  m.control[cc] = static_cast<uint8_t>(control);
  m.mode[cc] = static_cast<uint8_t>(mode);
  return before == control ? CTL_NONE : before;
}

MidiMap classicMidiMap() {
  MidiMap m;
  std::strncpy(m.name, "VSX-8 classic", kMapNameMax);
  for (const Assignment& a : kClassic) m.control[a.cc] = a.control;
  m.mode[65] = MM_ONOFF;
  return m;
}

MidiMap factoryMidiMap(int /*index*/) { return classicMidiMap(); }

}  // namespace vsx8
