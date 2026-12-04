#include "src/core.h"

#include <algorithm>

namespace vjp8 {

Core::Core() {
  model = firstRunModel(initBank(), true);
  inputs.perf = &model.perf;
  inputs.settings = &model.settings;
  updateInputs();
}

void Core::updateInputs() {
  inputs.patch[kUpper] = &model.half[kUpper].patch;
  inputs.patch[kLower] =
      model.perf.keyMode == KM_WHOLE ? &model.half[kUpper].patch : &model.half[kLower].patch;
}

void Core::prepare(double hostRate, int /*maxBlock*/) {
  hostRate_ = hostRate;
  updateInputs();
  engine.prepare(hostRate, inputs);
}

void Core::resetEngine() {
  updateInputs();
  engine.reset();
}

void Core::controlBoundary(CommandQueue& q) {
  const uint64_t now = engine.sampleCounter();
  for (;;) {
    if (!haveHead_) {
      if (!q.pop(head_)) break;
      haveHead_ = true;
    }
    if (head_.at > now) break;  // timed command: waits, and keeps the order of the queue
    haveHead_ = false;
    applyCommand(head_);
  }
  updateInputs();
  engine.controlStep();
}

void Core::render(float* L, float* R, int n, CommandQueue& q) {
  while (n > 0) {
    const int pos = static_cast<int>(engine.sampleCounter() % k::kControlStep);
    if (pos == 0) controlBoundary(q);
    const int chunk = std::min(n, k::kControlStep - pos);
    engine.renderSamples(L, R, chunk);
    L += chunk;
    R += chunk;
    n -= chunk;
  }
}

void Core::applyCommand(const Command& c) {
  switch (c.type) {
    case CmdType::PatchField: {
      int half = c.a;
      if (half == 2) half = model.perf.panelMode == PM_UPPER ? kUpper : kLower;
      setPatchField(half, c.b, c.c);
      break;
    }
    case CmdType::Perf: setPerf(static_cast<PerfId>(c.a), c.c); break;
    case CmdType::Setting: setSetting(static_cast<SettingId>(c.a), c.c); break;
    case CmdType::Tune:
      engine.computunePass();
      engine.drawPostTuneOffsets();
      break;
    case CmdType::None: break;
  }
}

void Core::setPatchField(int half, int field, int value) {
  if (half < 0 || half > 1 || field < 0 || field >= kNumFields) return;
  Patch& p = model.half[half].patch;
  const uint8_t v = static_cast<uint8_t>(std::max(0, std::min(255, value)));
  uint8_t& dst = field < kNumBytes ? p.b[field] : p.w[field - kNumBytes];
  if (dst == v) return;  // a write of an unchanged value is not a change (R-P2)
  dst = v;
  model.half[half].edited = true;
}

void Core::setPerf(PerfId id, int value) {
  Perf& f = model.perf;
  const uint8_t v = static_cast<uint8_t>(std::max(0, std::min(255, value)));
  switch (id) {
    case PerfId::KeyMode: f.keyMode = std::min<uint8_t>(v, 2); break;
    case PerfId::SplitPoint: f.splitPoint = std::max<uint8_t>(37, std::min<uint8_t>(v, 96)); break;
    case PerfId::PanelMode: f.panelMode = std::min<uint8_t>(v, 1); break;
    case PerfId::Assign: f.assign = std::min<uint8_t>(v, 3); break;
    case PerfId::HoldLower: f.holdLower = v ? 1 : 0; break;
    case PerfId::HoldUpper: f.holdUpper = v ? 1 : 0; break;
    case PerfId::ArpMode: f.arpMode = std::min<uint8_t>(v, 4); break;
    case PerfId::ArpRange: f.arpRange = std::max<uint8_t>(1, std::min<uint8_t>(v, 4)); break;
    case PerfId::ArpRate: f.arpRate = v; break;
    case PerfId::ArpClock: f.arpClock = v ? 1 : 0; break;
    case PerfId::PortaTime: f.portaTime = v; break;
    case PerfId::PortaMode: f.portaMode = std::min<uint8_t>(v, 2); break;
    case PerfId::BendVco: f.bendVco = v; break;
    case PerfId::BendVcf: f.bendVcf = v; break;
    case PerfId::BendVco1Sw: f.bendVco1Sw = v ? 1 : 0; break;
    case PerfId::BendVco2Sw: f.bendVco2Sw = v ? 1 : 0; break;
    case PerfId::BendVcfSw: f.bendVcfSw = v ? 1 : 0; break;
    case PerfId::ModVco: f.modVco = v; break;
    case PerfId::ModVcf: f.modVcf = v; break;
    case PerfId::ModVcoSw: f.modVcoSw = v ? 1 : 0; break;
    case PerfId::ModVcfSw: f.modVcfSw = v ? 1 : 0; break;
    case PerfId::ModRise: f.modRise = v; break;
    case PerfId::Balance: f.balance = v; break;
    case PerfId::Tune: f.tune = v; break;
    case PerfId::Volume: f.volume = v; break;
    case PerfId::MidiChannel: f.midiChannel = std::max<uint8_t>(1, std::min<uint8_t>(v, 16)); break;
    case PerfId::Omni: f.omni = v ? 1 : 0; break;
    case PerfId::MemProtect: f.memProtect = v ? 1 : 0; break;
    case PerfId::Count: break;
  }
}

void Core::setSetting(SettingId id, int value) {
  Settings& s = model.settings;
  switch (id) {
    case SettingId::KcvBits: s.kcvBits = value == 12 ? 12 : 14; break;  // next control boundary, no pass
    case SettingId::Variation: {
      const int v = std::max(0, std::min(100, (value / 10) * 10));
      if (v != s.variationPct) {
        s.variationPct = v;
        resetEngine();
      }
      break;
    }
    case SettingId::Routing: s.routing = value ? Routing::Split : Routing::Mix; break;
    case SettingId::VelocityToVca: s.velocityToVca = value != 0; break;
    case SettingId::ExtClockDiv: s.extClockDiv = (value == 12 || value == 8) ? value : 6; break;
    case SettingId::Oversample: {
      const int v = value == 4 ? 4 : 2;
      if (v != s.oversample) {
        s.oversample = v;
        resetEngine();
      }
      break;
    }
    case SettingId::KeyboardPlay: model.keyboardPlay = value ? 1 : 0; break;
    case SettingId::Zoom: model.zoom = static_cast<uint8_t>(value); break;
    case SettingId::Count: break;
  }
}

}  // namespace vjp8
