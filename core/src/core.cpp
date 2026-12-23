#include "src/core.h"

#include <algorithm>
#include <cstring>

namespace vsx8 {

namespace {

// round(v x 255/127) with round(x) = floor(x + 0.5).
inline int ccByte(int v) { return (510 * v + 127) / 254; }
// Position of a switch with n positions.
inline int ccPosition(int v, int n) { return std::min(n - 1, v * n / 128); }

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
      leverFromCc_ = false;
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
      leverDrag = leverFromCc_ = false;
      engine.setLever(0.0);
      endLearn();
      break;
    case CmdType::LearnCc:
      if (c.a >= CTL_NONE && c.a < CTL_COUNT) learn.armed = static_cast<uint8_t>(c.a);
      break;
    case CmdType::ClearCc: {
      const int cc = ccOfControl(model.midiMap, c.a);
      if (cc < 0) break;
      model.midiMap.control[cc] = CTL_NONE;
      model.midiMap.mode[cc] = MM_VALUE;
      releaseCcHold(c.a);
      break;
    }
    case CmdType::CcMode: {
      const int cc = ccOfControl(model.midiMap, c.a);
      if (cc >= 0 && controlHasMode(c.a, c.b)) model.midiMap.mode[cc] = static_cast<uint8_t>(c.b);
      break;
    }
    case CmdType::LoadMap:
      if (payloads_ && c.a >= 0 && c.a < kPayloads) {
        model.midiMap = payloads_->items[c.a].map;
        payloads_->release(c.a);
        releaseCcHold(CTL_PAD);  // as after a state load: the new map may not have their CCs
        releaseCcHold(CTL_LEVER);
        endLearn();
      }
      break;
    case CmdType::NameMap:
      static_assert(sizeof c.text == kMapNameMax, "a map name fits a command");
      std::memset(model.midiMap.name, 0, sizeof model.midiMap.name);
      std::memcpy(model.midiMap.name, c.text, kMapNameMax);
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
        leverFromCc_ = false;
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
  if (cc < 0 || cc >= kNumCcs) return;
  const bool rising = ccPrev_[cc] < 64 && v >= 64;
  ccPrev_[cc] = static_cast<uint8_t>(v);  // also of a learned or unassigned CC: its release must not count later
  switch (cc) {  // fixed, never in a map (R-M1)
    case 64: assigner.pedal(1, v >= 64); return;
    case 120: assigner.allSoundOff(); return;
    case 123: assigner.allNotesOff(); return;
    default: break;
  }
  if (isReservedCc(cc)) return;
  if (learn.armed != CTL_NONE) {
    learnCc(cc, v);
    return;
  }
  const int control = model.midiMap.control[cc];
  if (control == CTL_NONE) return;
  if (control >= CTL_BUTTON1) {  // exactly like a click: panel input (R-S2)
    if (rising) panelButton(control - CTL_BUTTON1, false);
    return;
  }
  const int n = controlPositions(control);
  if (n > 0) {
    switch (model.midiMap.mode[cc]) {
      case MM_STEP:
        if (rising) setSwitch(control, (switchPosition(control) + 1) % n);
        break;
      case MM_ONOFF: setSwitch(control, v >= 64 ? PORTA_ON : PORTA_OFF); break;  // only PORTAMENTO MODE has it
      default: setSwitch(control, ccPosition(v, n)); break;
    }
    return;
  }
  if (control < CTL_FIELD1 + kNumBytes) {
    setPatchField(panelHalf(), control - CTL_FIELD1, ccByte(v), Source::Midi);
    return;
  }
  switch (control) {
    case CTL_VOLUME: setPerf(PerfId::Volume, ccByte(v), Source::Midi); break;
    case CTL_BALANCE: setPerf(PerfId::Balance, ccByte(v), Source::Midi); break;
    case CTL_ARP_RATE: setPerf(PerfId::ArpRate, ccByte(v), Source::Midi); break;
    case CTL_TUNE: setPerf(PerfId::Tune, ccByte(v), Source::Midi); break;
    case CTL_BEND_VCO: setPerf(PerfId::BendVco, ccByte(v), Source::Midi); break;
    case CTL_BEND_VCF: setPerf(PerfId::BendVcf, ccByte(v), Source::Midi); break;
    case CTL_MOD_VCO: setPerf(PerfId::ModVco, ccByte(v), Source::Midi); break;
    case CTL_MOD_VCF: setPerf(PerfId::ModVcf, ccByte(v), Source::Midi); break;
    case CTL_MOD_RISE: setPerf(PerfId::ModRise, ccByte(v), Source::Midi); break;
    case CTL_PORTA_TIME: setPerf(PerfId::PortaTime, ccByte(v), Source::Midi); break;
    case CTL_PAD: setPadSource(3, v >= 64); break;
    case CTL_LEVER:
      if (!leverDrag) {  // as pitch bend (R-U1)
        leverFromCc_ = true;
        engine.setLever(std::max(-1.0, std::min(1.0, (v - 64) / 63.0)));
      }
      break;
    default: break;
  }
}

int Core::switchPosition(int control) const {
  const Perf& f = model.perf;
  switch (control) {
    case CTL_ARP_CLOCK: return f.arpClock;
    case CTL_BEND_VCO1_SW: return f.bendVco1Sw;
    case CTL_BEND_VCO2_SW: return f.bendVco2Sw;
    case CTL_BEND_VCF_SW: return f.bendVcfSw;
    case CTL_MOD_VCO_SW: return f.modVcoSw;
    case CTL_MOD_VCF_SW: return f.modVcfSw;
    case CTL_PORTA_MODE: return f.portaMode;
    default: return model.half[panelHalf()].patch.sw(control - CTL_FIELD1 - kNumBytes);
  }
}

void Core::setSwitch(int control, int position) {
  switch (control) {
    case CTL_ARP_CLOCK: setPerf(PerfId::ArpClock, position, Source::Midi); break;
    case CTL_BEND_VCO1_SW: setPerf(PerfId::BendVco1Sw, position, Source::Midi); break;
    case CTL_BEND_VCO2_SW: setPerf(PerfId::BendVco2Sw, position, Source::Midi); break;
    case CTL_BEND_VCF_SW: setPerf(PerfId::BendVcfSw, position, Source::Midi); break;
    case CTL_MOD_VCO_SW: setPerf(PerfId::ModVcoSw, position, Source::Midi); break;
    case CTL_MOD_VCF_SW: setPerf(PerfId::ModVcfSw, position, Source::Midi); break;
    case CTL_PORTA_MODE: setPerf(PerfId::PortaMode, position, Source::Midi); break;
    default: setPatchField(panelHalf(), control - CTL_FIELD1, position, Source::Midi); break;
  }
}

void Core::learnCc(int cc, int v) {
  const int control = learn.armed;
  const int mode = v == 127 && controlHasMode(control, MM_STEP) ? MM_STEP : MM_VALUE;  // 127: a hardware button
  const int lost = assignCc(model.midiMap, cc, control, mode);
  releaseCcHold(control);
  releaseCcHold(lost);
  learn.armed = CTL_NONE;
  ++learn.count;
  learn.control = static_cast<uint8_t>(control);
  learn.cc = static_cast<uint8_t>(cc);
  learn.mode = static_cast<uint8_t>(mode);
  learn.lost = static_cast<uint8_t>(lost);
}

void Core::endLearn() { learn.armed = learn.control = CTL_NONE; }

void Core::releaseCcHold(int control) {
  if (control == CTL_PAD) setPadSource(3, false);
  if (control == CTL_LEVER && leverFromCc_) {
    leverFromCc_ = false;
    engine.setLever(0.0);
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

}  // namespace vsx8
