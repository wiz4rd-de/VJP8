#include "src/core.h"

#include <algorithm>
#include <cstring>

namespace vjp8 {

namespace {

// R-M1 patch control changes: CC number -> patch field (0..23 bytes, 24..37 switches), -1 none.
struct CcMap {
  int8_t field[128];
  CcMap() {
    std::memset(field, -1, sizeof field);
    const int S = kNumBytes;  // switch offset
    auto set = [&](int cc, int f) { field[cc] = static_cast<int8_t>(f); };
    set(3, B_LFO_RATE); set(9, B_LFO_DELAY); set(12, S + W_LFO_WAVE);
    set(13, B_VCO_LFO); set(14, B_VCO_ENV); set(15, S + W_MOD_DEST);
    set(16, B_PWM); set(17, S + W_PWM_MODE);
    set(18, B_XMOD); set(19, S + W_VCO1_RANGE); set(20, S + W_VCO1_WAVE);
    set(21, S + W_SYNC); set(22, S + W_VCO2_MODE); set(23, B_VCO2_RANGE); set(24, B_VCO2_FINE);
    set(25, S + W_VCO2_WAVE);
    set(26, B_MIX); set(27, B_HPF);
    set(74, B_VCF_FREQ); set(71, B_VCF_RES); set(28, S + W_VCF_SLOPE); set(29, B_VCF_ENV);
    set(30, S + W_VCF_ENV_SEL); set(31, B_VCF_LFO); set(70, B_VCF_KF);
    set(78, B_VCA_LEVEL); set(79, S + W_VCA_LFO);
    set(102, B_ENV1_A); set(103, B_ENV1_D); set(104, B_ENV1_S); set(105, B_ENV1_R);
    set(106, S + W_ENV1_KF); set(107, S + W_ENV1_POL);
    set(73, B_ENV2_A); set(75, B_ENV2_D); set(76, B_ENV2_S); set(72, B_ENV2_R); set(77, S + W_ENV2_KF);
  }
};
const CcMap kCcMap;

// round(v x 255/127) with round(x) = floor(x + 0.5).
inline int ccByte(int v) { return (510 * v + 127) / 254; }

}  // namespace

Core::Core() {
  model = firstRun();
  inputs.perf = &model.perf;
  inputs.settings = &model.settings;
  updateInputs();
  assigner.init(&engine, &model);
}

void Core::updateInputs() {
  inputs.patch[kUpper] = &model.half[kUpper].patch;
  inputs.patch[kLower] =
      model.perf.keyMode == KM_WHOLE ? &model.half[kUpper].patch : &model.half[kLower].patch;
}

Model Core::firstRun() const { return firstRunModel(defaultBank(), kbdPlayDefault_); }

void Core::prepare(double hostRate, int /*maxBlock*/) {
  hostRate_ = hostRate;
  updateInputs();
  engine.prepare(hostRate, inputs);
  assigner.reset();
  padMask_ = 0;
  engine.setPadHeld(false);
  midiHead_ = midiTail_ = 0;
  for (MidiParser& p : parsers_) p.reset();
  // Panel transients survive prepare(); their timers restart with the new sample counter.
  panel.msgStart = panel.writeStart = panel.splitStart = panel.pendingStart = 0;
  panel.tuneStart = panel.dataCheckStart = 0;
  hostParams(reported_);
  reportedNames_ = namesGen;
}

void Core::resetEngine() {
  updateInputs();
  engine.reset(false);  // the absolute counter keeps running: queued MIDI and commands keep their positions
  assigner.reset();
  padMask_ = 0;  // like prepare(): voices stop, and every pad and pedal source counts as released
  engine.setPadHeld(false);
}

void Core::midiIn(int port, const uint8_t* bytes, int len, uint64_t at) {
  if (port < 0 || port >= kMidiPorts) return;
  for (int i = 0; i < len; ++i) {
    parsers_[port].feed(bytes[i], [&](uint8_t st, uint8_t d1, uint8_t d2) {
      const size_t next = (midiTail_ + 1) % kMidiQueue;
      if (next == midiHead_) return;  // full: dropped
      MidiMsg& m = midiQ_[midiTail_];
      m.at = at;
      m.port = static_cast<uint8_t>(port);
      m.status = st;
      m.d1 = d1;
      m.d2 = d2;
      midiTail_ = next;
    });
  }
}

void Core::controlBoundary(CommandQueue& q) {
  const uint64_t now = engine.sampleCounter();
  // MIDI due at this boundary, in order of arrival.
  while (midiHead_ != midiTail_ && midiQ_[midiHead_].at <= now) {
    const MidiMsg m = midiQ_[midiHead_];
    midiHead_ = (midiHead_ + 1) % kMidiQueue;
    handleMidi(m.port, m.status, m.d1, m.d2);
  }
  // Commands, in order; a timed command waits for its position.
  for (;;) {
    if (!haveHead_) {
      if (!q.pop(head_)) break;
      haveHead_ = true;
    }
    if (head_.at > now) break;
    haveHead_ = false;
    applyCommand(head_);
  }
  updateInputs();
  panelTick();
  assigner.controlStep(k::kControlStep / hostRate_);
  engine.controlStep();
  reportChanges(false);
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
  touch();
  const bool fromPanel = c.source == Source::Panel;
  switch (c.type) {
    case CmdType::PatchField: {
      if (fromPanel) beginPanelInput(-1);
      const int half = c.a == 2 ? panelHalf() : c.a;
      setPatchField(half, c.b, c.c, c.source);
      if (c.source == Source::Host && half >= 0 && half <= 1 && c.b >= 0 && c.b < kNumFields) {
        int cur[kNumHostParams];
        hostParams(cur);
        const int idx = (half == kUpper ? 0 : kNumFields) + c.b;
        reported_[idx] = cur[idx];  // a host write is not reported back to the host (R-S3)
      }
      break;
    }
    case CmdType::Perf: {
      const PerfId id = static_cast<PerfId>(c.a);
      if (fromPanel) {
        // PANEL MODE LOWER is disabled in WHOLE: no effect, not panel input (§5.2).
        if (id == PerfId::PanelMode && c.c == PM_LOWER && model.perf.keyMode == KM_WHOLE) break;
        beginPanelInput(-1);
      }
      setPerf(id, c.c, c.source);
      const int hi = perfHostIndex(id);
      if (c.source == Source::Host && hi >= 0) {
        int cur[kNumHostParams];
        hostParams(cur);
        reported_[2 * kNumFields + hi] = cur[2 * kNumFields + hi];  // only the written parameter
      }
      break;
    }
    case CmdType::Setting: setSetting(static_cast<SettingId>(c.a), c.c); break;
    case CmdType::Tune: panelButton(BTN_TUNE, false); break;
    case CmdType::Note: noteFromSource(static_cast<uint16_t>(c.a), c.b, c.c); break;
    case CmdType::Lever:
      if (fromPanel && (c.flags & 1) && !leverDrag) beginPanelInput(-1);  // a mouse-down on the lever
      leverDrag = (c.flags & 1) != 0;
      engine.setLever(std::max(-1.0, std::min(1.0, c.c / 1e6)));
      break;
    case CmdType::PadSource:
      if (fromPanel && c.c) beginPanelInput(-1);
      setPadSource(c.a, c.c != 0);
      break;
    case CmdType::PedalSource: assigner.pedal(0, c.c != 0); break;
    case CmdType::Midi: {
      uint8_t bytes[16];
      const int n = std::max(0, std::min(16, c.b));
      std::memcpy(bytes, c.text, static_cast<size_t>(n));
      const int port = std::max(0, std::min(kMidiPorts - 1, c.a));
      for (int i = 0; i < n; ++i)
        parsers_[port].feed(bytes[i], [&](uint8_t st, uint8_t d1, uint8_t d2) { handleMidi(port, st, d1, d2); });
      break;
    }
    case CmdType::SelectSlot: selectSlot(c.a == 2 ? panelHalf() : c.a, c.b); break;
    case CmdType::RecallPreset: recallPreset(c.a); break;
    case CmdType::Button: panelButton(c.a, (c.flags & 1) != 0); break;
    case CmdType::HostProgram:
      // Selecting the program that equals the panel half's current slot does nothing (§4.8).
      if (c.a >= 0 && c.a < kNumSlots && c.a != model.half[panelHalf()].slot) selectSlot(panelHalf(), c.a);
      break;
    case CmdType::CopySlot:
      if (model.perf.memProtect) {
        showMessage(Msg::Pr);
        notice(Notice::Protected, c.c);
      } else if (c.a >= 0 && c.a < kNumSlots && c.b >= 0 && c.b < kNumSlots) {
        model.bank.slots[c.b] = model.bank.slots[c.a];
        ++namesGen;
        notice(Notice::Done, c.c);
      }
      break;
    case CmdType::SlotToEdit:
      if (c.a >= 0 && c.a < kNumSlots) {
        HalfBuffer& h = model.half[panelHalf()];
        h.patch = model.bank.slots[c.a].patch;
        h.name = model.bank.slots[c.a].name;
        h.manual = true;
        h.edited = false;
      }
      break;
    case CmdType::Rename:
      if (model.perf.memProtect) {
        showMessage(Msg::Pr);
        notice(Notice::Protected, c.c);
      } else if (c.a >= 0 && c.a < kNumSlots) {
        Name n;
        std::memset(n.c, 0, sizeof n.c);
        std::memcpy(n.c, c.text, kNameMax);
        model.bank.slots[c.a].name = n;
        for (HalfBuffer& h : model.half)
          if (h.slot == c.a && !h.manual) h.name = n;
        ++namesGen;
        notice(Notice::Done, c.c);
      }
      break;
    case CmdType::LoadPatch:
      if (payloads_ && c.a >= 0 && c.a < kPayloads) {
        HalfBuffer& h = model.half[panelHalf()];
        h.patch = payloads_->items[c.a].slot.patch;
        h.name = payloads_->items[c.a].slot.name;
        h.manual = true;
        h.edited = false;
        payloads_->release(c.a);
        panel.dataCheck = true;
        panel.dataCheckStart = engine.sampleCounter();
        notice(Notice::Done, c.c);
      }
      break;
    case CmdType::LoadBank:
      if (payloads_ && c.a >= 0 && c.a < kPayloads) {
        if (model.perf.memProtect) {
          showMessage(Msg::Pr);
          notice(Notice::Protected, c.c);
        } else {
          model.bank = payloads_->items[c.a].bank;
          ++namesGen;
          panel.dataCheck = true;
          panel.dataCheckStart = engine.sampleCounter();
          notice(Notice::Done, c.c);
        }
        payloads_->release(c.a);
      }
      break;
    case CmdType::FileError: showMessage(Msg::Er); break;
    case CmdType::ReleaseUi:
      assigner.releaseSource(kSrcKeyboard);
      for (int bit = 0; bit < 3; ++bit) setPadSource(bit, false);  // mouse, Enter, key 3
      assigner.pedal(0, false);                                    // Space
      leverDrag = false;
      engine.setLever(0.0);
      break;
    case CmdType::ExportDone:
      panel.dataCheck = true;
      panel.dataCheckStart = engine.sampleCounter();
      break;
    case CmdType::None: break;
  }
}

// ------------------------------------------------------------------ MIDI

void Core::handleMidi(int port, uint8_t status, uint8_t d1, uint8_t d2) {
  touch();
  if (status >= 0xF8) {
    if (status == 0xF8) assigner.midiClock();
    else if (status == 0xFA) assigner.midiStart();
    return;  // FB, FC and the rest have no effect
  }
  const int ch = status & 0x0F;
  if (!model.perf.omni && ch + 1 != model.perf.midiChannel) return;
  const uint16_t src = midiSource(port, ch);
  switch (status & 0xF0) {
    case 0x90:
      if (d2 > 0) noteFromSource(src, d1, d2);
      else noteFromSource(src, d1, 0);
      break;
    case 0x80: noteFromSource(src, d1, 0); break;
    case 0xE0:
      if (!leverDrag) {
        const int v = (d2 << 7) | d1;
        engine.setLever(std::max(-1.0, std::min(1.0, (v - 8192) / 8191.0)));
      }
      break;
    case 0xB0: controlChange(d1, d2); break;
    case 0xC0: programChange(d1); break;
    default: break;  // aftertouch and the rest are ignored
  }
}

void Core::noteFromSource(uint16_t src, int note, int velocity) {
  const KeyRef key{src, static_cast<uint8_t>(note)};
  if (velocity <= 0) {
    assigner.noteOff(key);
    return;
  }
  if (note < 24 || note > 127) return;
  if (panel.splitLearn && note >= 37 && note <= 96 && !assigner.isDown(key)) {
    // F-9: the note sets the split point, does not sound, and ends split learn.
    model.perf.splitPoint = static_cast<uint8_t>(note);
    panel.splitLearn = false;
    return;
  }
  assigner.noteOn(key, velocity);
}

void Core::setPadSource(int bit, bool held) {
  if (bit < 0 || bit > 7) return;
  if (held) padMask_ |= static_cast<uint8_t>(1u << bit);
  else padMask_ &= static_cast<uint8_t>(~(1u << bit));
  engine.setPadHeld(padMask_ != 0);
}

void Core::controlChange(int cc, int v) {
  if (cc < 0 || cc > 127) return;
  const int f = kCcMap.field[cc];
  if (f >= 0) {
    int value;
    if (f < kNumBytes) {
      value = ccByte(v);
    } else {
      const int n = kSwitchPositions[f - kNumBytes];
      value = std::min(n - 1, v * n / 128);
    }
    setPatchField(panelHalf(), f, value, Source::Midi);
    return;
  }
  switch (cc) {
    case 1: setPadSource(3, v >= 64); break;
    case 5: setPerf(PerfId::PortaTime, ccByte(v), Source::Midi); break;
    case 65: setPerf(PerfId::PortaMode, v >= 64 ? PORTA_ON : PORTA_OFF, Source::Midi); break;
    case 7: setPerf(PerfId::Volume, ccByte(v), Source::Midi); break;
    case 8: setPerf(PerfId::Balance, ccByte(v), Source::Midi); break;
    case 64: assigner.pedal(1, v >= 64); break;
    case 120: assigner.allSoundOff(); break;
    case 123: assigner.allNotesOff(); break;
    default: break;  // not listed: ignored
  }
}

void Core::programChange(int pc) {
  if (pc < 64) selectSlot(panelHalf(), pc);
  else if (pc < 72) recallPreset(pc - 64);
}

// ------------------------------------------------------------------ model

void Core::setPatchField(int half, int field, int value, Source /*src*/) {
  if (half < 0 || half > 1 || field < 0 || field >= kNumFields) return;
  Patch& p = model.half[half].patch;
  const uint8_t v = static_cast<uint8_t>(std::max(0, std::min(255, value)));
  uint8_t& dst = field < kNumBytes ? p.b[field] : p.w[field - kNumBytes];
  if (dst == v) return;  // a write of an unchanged value is not a change (R-P2)
  dst = v;
  model.half[half].edited = true;
}

void Core::setKeyMode(int v) {
  if (v == model.perf.keyMode) return;
  model.perf.keyMode = static_cast<uint8_t>(v);
  if (v == KM_WHOLE && model.perf.panelMode != PM_UPPER) {
    model.perf.panelMode = PM_UPPER;  // F-8 step 2
    panel.pendingDigit = 0;           // a panel-mode change drops a pending digit (F-8 step 3)
  }
  assigner.keyModeChanged();
  updateInputs();
}

void Core::setPerf(PerfId id, int value, Source /*src*/) {
  Perf& f = model.perf;
  const uint8_t v = static_cast<uint8_t>(std::max(0, std::min(255, value)));
  switch (id) {
    case PerfId::KeyMode: setKeyMode(std::min<uint8_t>(v, 2)); break;
    case PerfId::SplitPoint: f.splitPoint = std::max<uint8_t>(37, std::min<uint8_t>(v, 96)); break;
    case PerfId::PanelMode: {
      const uint8_t pm = std::min<uint8_t>(v, 1);
      if (f.keyMode == KM_WHOLE && pm == PM_LOWER) break;  // LOWER is not available in WHOLE
      if (pm != f.panelMode) panel.pendingDigit = 0;     // F-8 step 3
      f.panelMode = pm;
      break;
    }
    case PerfId::Assign: {
      const uint8_t a = std::min<uint8_t>(v, 3);
      if (a != f.assign) {
        f.assign = a;
        assigner.assignModeChanged();
      }
      break;
    }
    case PerfId::HoldLower:
      f.holdLower = v ? 1 : 0;
      assigner.holdChanged();
      break;
    case PerfId::HoldUpper:
      f.holdUpper = v ? 1 : 0;
      assigner.holdChanged();
      break;
    case PerfId::ArpMode: {
      const uint8_t m = std::min<uint8_t>(v, 4);
      const bool wasOn = f.arpMode != ARP_OFF, nowOn = m != ARP_OFF;
      if (wasOn != nowOn) {
        if (wasOn) assigner.arpOnOff();  // gates off the arpeggio pool while it is still the arpeggio pool
        f.arpMode = m;
        if (nowOn) assigner.arpOnOff();
      } else {
        f.arpMode = m;  // a change between modes keeps the note list and the step counter
      }
      break;
    }
    case PerfId::ArpRange:
      f.arpRange = std::max<uint8_t>(1, std::min<uint8_t>(v, 4));
      assigner.arpRangeChanged();
      break;
    case PerfId::ArpRate: f.arpRate = v; break;
    case PerfId::ArpClock:
      if ((v ? 1 : 0) != f.arpClock) {
        f.arpClock = v ? 1 : 0;
        assigner.arpClockChanged();
      }
      break;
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
    case PerfId::MidiChannel: {
      const uint8_t ch = std::max<uint8_t>(1, std::min<uint8_t>(v, 16));
      if (ch != f.midiChannel) {
        f.midiChannel = ch;
        assigner.allNotesOff();  // acts as CC123 (R-M1)
      }
      break;
    }
    case PerfId::Omni:
      if ((v ? 1 : 0) != f.omni) {
        f.omni = v ? 1 : 0;
        assigner.allNotesOff();
      }
      break;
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

void Core::selectSlot(int half, int slot) {
  if (half < 0 || half > 1 || slot < 0 || slot >= kNumSlots) return;
  HalfBuffer& h = model.half[half];
  h.patch = model.bank.slots[slot].patch;
  h.name = model.bank.slots[slot].name;
  h.slot = static_cast<uint8_t>(slot);
  h.edited = false;
  h.manual = false;
}

void Core::recallPreset(int index) {
  if (index < 0 || index >= kNumPresets) return;
  const Preset p = model.bank.presets[index];
  setKeyMode(std::min<uint8_t>(p.keyMode, 2));
  selectSlot(kLower, std::max(1, std::min(64, static_cast<int>(p.lower))) - 1);
  selectSlot(kUpper, std::max(1, std::min(64, static_cast<int>(p.upper))) - 1);
  model.perf.panelMode = PM_UPPER;
  model.lastPreset = static_cast<int8_t>(index);
  panel.pendingDigit = 0;  // F-5
}

}  // namespace vjp8
