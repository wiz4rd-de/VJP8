#include "Params.h"

#include "files/files.h"
#include "panel/format.h"
#include "src/model.h"

namespace vjp8plugin {

using namespace vjp8;

const char* const kByteIds[24] = {"lfo_rate", "lfo_delay", "vco_lfo", "vco_env", "pwm",      "xmod",
                                  "vco2_range", "vco2_fine", "mix",   "hpf",     "vcf_freq", "vcf_res",
                                  "vcf_env",  "vcf_lfo",   "vcf_kf",  "vca_level", "env1_a", "env1_d",
                                  "env1_s",   "env1_r",    "env2_a",  "env2_d",  "env2_s",   "env2_r"};

namespace {
// §4.1 parameter names, with the envelope rows expanded.
const char* const kByteNames[24] = {
    "LFO rate", "LFO delay time", "VCO LFO mod", "VCO ENV mod", "Pulse width mod", "Cross mod", "VCO-2 range",
    "VCO-2 fine tune", "Source mix", "HPF cutoff", "VCF cutoff", "VCF resonance", "VCF ENV mod", "VCF LFO mod",
    "VCF key follow", "VCA level", "ENV-1 attack", "ENV-1 decay", "ENV-1 sustain", "ENV-1 release", "ENV-2 attack",
    "ENV-2 decay", "ENV-2 sustain", "ENV-2 release"};
const char* const kSwitchNames[14] = {
    "LFO waveform", "Frequency mod destination", "PWM mode", "VCO-1 range", "VCO-1 waveform", "Sync",
    "VCO-2 mode", "VCO-2 waveform", "VCF slope", "VCF envelope select", "VCA LFO mod", "ENV-1 key follow",
    "ENV-1 polarity", "ENV-2 key follow"};

struct PerfParam {
  const char* id;
  const char* name;
  PerfId perf;
  std::vector<const char*> choices;  // empty: AudioParameterInt 0..255
  Ctl ctl;                           // value strings of the Int parameters
  int defaultValue;                  // core value
};
const std::vector<PerfParam>& perfParams() {
  static const std::vector<PerfParam> p = {
      {"f_key_mode", "Key mode", PerfId::KeyMode, {"DUAL", "SPLIT", "WHOLE"}, Ctl::Count, 2},
      {"f_assign", "Assign mode", PerfId::Assign, {"SOLO", "UNISON", "POLY 1", "POLY 2"}, Ctl::Count, 2},
      {"f_hold_lower", "Hold Lower", PerfId::HoldLower, {"OFF", "ON"}, Ctl::Count, 0},
      {"f_hold_upper", "Hold Upper", PerfId::HoldUpper, {"OFF", "ON"}, Ctl::Count, 0},
      {"f_arp_mode", "Arpeggio mode", PerfId::ArpMode, {"OFF", "UP", "DOWN", "U&D", "RANDOM"}, Ctl::Count, 0},
      {"f_arp_range", "Arpeggio range", PerfId::ArpRange, {"1", "2", "3", "4"}, Ctl::Count, 3},
      {"f_arp_rate", "Arpeggio rate", PerfId::ArpRate, {}, Ctl::ArpRate, 128},
      {"f_arp_clock", "Arpeggio clock", PerfId::ArpClock, {"INT", "EXT"}, Ctl::Count, 0},
      {"f_porta_time", "Portamento time", PerfId::PortaTime, {}, Ctl::Porta, 0},
      {"f_porta_mode", "Portamento mode", PerfId::PortaMode, {"UPPER ONLY", "OFF", "ON"}, Ctl::Count, 1},
      {"f_bend_vco", "Bend VCO sensitivity", PerfId::BendVco, {}, Ctl::BendVco, 34},
      {"f_bend_vcf", "Bend VCF sensitivity", PerfId::BendVcf, {}, Ctl::BendVcf, 0},
      {"f_bend_vco1_sw", "Bend VCO-1 switch", PerfId::BendVco1Sw, {"OFF", "ON"}, Ctl::Count, 1},
      {"f_bend_vco2_sw", "Bend VCO-2 switch", PerfId::BendVco2Sw, {"OFF", "ON"}, Ctl::Count, 1},
      {"f_bend_vcf_sw", "Bend VCF switch", PerfId::BendVcfSw, {"OFF", "ON"}, Ctl::Count, 0},
      {"f_mod_vco", "LFO mod VCO sensitivity", PerfId::ModVco, {}, Ctl::ModVco, 8},
      {"f_mod_vcf", "LFO mod VCF sensitivity", PerfId::ModVcf, {}, Ctl::ModVcf, 0},
      {"f_mod_vco_sw", "LFO mod VCO switch", PerfId::ModVcoSw, {"OFF", "ON"}, Ctl::Count, 1},
      {"f_mod_vcf_sw", "LFO mod VCF switch", PerfId::ModVcfSw, {"OFF", "ON"}, Ctl::Count, 0},
      {"f_mod_rise", "LFO mod rise time", PerfId::ModRise, {}, Ctl::ModRise, 0},
      {"f_balance", "Balance", PerfId::Balance, {}, Ctl::Balance, 128},
      {"f_tune", "Master tune", PerfId::Tune, {}, Ctl::Tune, 128},
  };
  return p;
}

// Value strings (§4.8): bytes as v (R-P4), with the controls whose v differs; performance Int
// parameters use the value text of their panel control, except that the plain sensitivities and
// times show v on the 0.0-10.0 scale like the bytes.
juce::String byteText(int field, int v) { return juce::String(valueText(patchCtl(field), v)); }
}  // namespace

const char* const kPerfIds[22] = {"f_key_mode", "f_assign", "f_hold_lower", "f_hold_upper", "f_arp_mode",
                                  "f_arp_range", "f_arp_rate", "f_arp_clock", "f_porta_time", "f_porta_mode",
                                  "f_bend_vco", "f_bend_vcf", "f_bend_vco1_sw", "f_bend_vco2_sw", "f_bend_vcf_sw",
                                  "f_mod_vco", "f_mod_vcf", "f_mod_vco_sw", "f_mod_vcf_sw", "f_mod_rise",
                                  "f_balance", "f_tune"};

std::vector<juce::RangedAudioParameter*> createParameters(juce::AudioProcessor& processor) {
  std::vector<juce::RangedAudioParameter*> out;
  const Patch init = initPatch();
  for (int half = 0; half < 2; ++half) {
    const juce::String prefix = half == 0 ? "u_" : "l_";
    const juce::String label = half == 0 ? "Upper " : "Lower ";
    for (int i = 0; i < 24; ++i) {
      auto attr = juce::AudioParameterIntAttributes()
                      .withStringFromValueFunction([i](int v, int) { return byteText(i, v); })
                      .withValueFromStringFunction([i](const juce::String& s) {
                        const int b = parseTyped(patchCtl(i), s.toStdString());
                        return b < 0 ? 0 : b;
                      });
      auto* p = new juce::AudioParameterInt(juce::ParameterID{prefix + kByteIds[i], 1}, label + kByteNames[i], 0, 255,
                                            init.b[i], attr);
      processor.addParameter(p);
      out.push_back(p);
    }
    for (int i = 0; i < 14; ++i) {
      juce::StringArray choices;
      for (int k = 0; k < switchValueCount(i); ++k) choices.add(switchValueName(i, k));
      auto* p = new juce::AudioParameterChoice(juce::ParameterID{prefix + kSwitchKeys[i], 1}, label + kSwitchNames[i],
                                               choices, init.sw(i));
      processor.addParameter(p);
      out.push_back(p);
    }
  }
  for (const PerfParam& pp : perfParams()) {
    juce::RangedAudioParameter* p;
    if (pp.choices.empty()) {
      const Ctl ctl = pp.ctl;
      const bool special = ctl == Ctl::Balance || ctl == Ctl::Tune;
      auto attr = juce::AudioParameterIntAttributes()
                      .withStringFromValueFunction([ctl, special](int v, int) {
                        return juce::String(special ? valueText(ctl, v) : valueText(patchCtl(B_VCF_FREQ), v));
                      })
                      .withValueFromStringFunction([ctl, special](const juce::String& s) {
                        const int b = parseTyped(special ? ctl : patchCtl(B_VCF_FREQ), s.toStdString());
                        return b < 0 ? 0 : b;
                      });
      p = new juce::AudioParameterInt(juce::ParameterID{pp.id, 1}, pp.name, 0, 255, pp.defaultValue, attr);
    } else {
      juce::StringArray choices;
      for (const char* c : pp.choices) choices.add(c);
      p = new juce::AudioParameterChoice(juce::ParameterID{pp.id, 1}, pp.name, choices, pp.defaultValue);
    }
    processor.addParameter(p);
    out.push_back(p);
  }
  jassert(out.size() == static_cast<size_t>(kNumParams));
  return out;
}

int valueOf(const juce::RangedAudioParameter& p) {
  if (auto* c = dynamic_cast<const juce::AudioParameterChoice*>(&p)) return c->getIndex();
  if (auto* i = dynamic_cast<const juce::AudioParameterInt*>(&p)) return i->get();
  return 0;
}

Command hostWriteCommand(int index, int value) {
  Command c;
  c.source = Source::Host;
  if (index < 2 * kNumFields) {
    c.type = CmdType::PatchField;
    c.a = index < kNumFields ? kUpper : kLower;
    c.b = index % kNumFields;
    c.c = value;
  } else {
    const PerfParam& pp = perfParams()[static_cast<size_t>(index - 2 * kNumFields)];
    c.type = CmdType::Perf;
    c.a = static_cast<int>(pp.perf);
    c.c = pp.perf == PerfId::ArpRange ? value + 1 : value;  // the range's choice index is range - 1
  }
  return c;
}

}  // namespace vjp8plugin
