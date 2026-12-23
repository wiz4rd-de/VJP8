#include "src/model.h"

#include <cstring>

namespace vsx8 {

Patch initPatch() {
  Patch p;
  std::memset(&p, 0, sizeof p);
  p.b[B_LFO_RATE] = 128;
  p.b[B_VCO2_RANGE] = 85;
  p.b[B_VCO2_FINE] = 128;
  p.b[B_VCF_FREQ] = 255;
  p.b[B_VCA_LEVEL] = 255;
  p.b[B_ENV1_S] = 255;
  p.b[B_ENV2_S] = 255;
  p.w[W_LFO_WAVE] = 0;     // sine
  p.w[W_MOD_DEST] = 1;     // BOTH
  p.w[W_PWM_MODE] = 1;     // MANUAL
  p.w[W_VCO1_RANGE] = 1;   // 8'
  p.w[W_VCO1_WAVE] = 1;    // saw
  p.w[W_SYNC] = 0;
  p.w[W_VCO2_MODE] = 0;    // NORMAL
  p.w[W_VCO2_WAVE] = 1;    // saw
  p.w[W_VCF_SLOPE] = 1;    // -24 dB
  p.w[W_VCF_ENV_SEL] = 0;  // ENV-1
  p.w[W_VCA_LFO] = 0;
  p.w[W_ENV1_KF] = 0;
  p.w[W_ENV1_POL] = 0;
  p.w[W_ENV2_KF] = 0;
  return p;
}

Name makeName(const char* ascii) {
  Name n;
  std::memset(n.c, 0, sizeof n.c);
  std::strncpy(n.c, ascii, kNameMax);
  return n;
}

Bank initBank() {
  Bank b;
  for (Slot& s : b.slots) {
    s.patch = initPatch();
    s.name = makeName("INIT");
  }
  for (Preset& p : b.presets) p = Preset{KM_WHOLE, 1, 1};
  return b;
}

Model firstRunModel(const Bank& bank, bool keyboardPlayDefault) {
  Model m;
  m.bank = bank;
  for (HalfBuffer& h : m.half) {
    h.patch = bank.slots[0].patch;
    h.name = bank.slots[0].name;
    h.slot = 0;
    h.edited = false;
    h.manual = false;
  }
  m.lastPreset = -1;
  m.perf = Perf{};
  m.settings = Settings{};
  m.keyboardPlay = keyboardPlayDefault ? 1 : 0;
  m.zoom = 0;
  m.midiMap = classicMidiMap();
  return m;
}

}  // namespace vsx8
