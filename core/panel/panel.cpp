// Front-panel behaviour (SPEC §5.2-§5.4, F-2 to F-14) on the core.
#include <algorithm>
#include <cstring>

#include "src/core.h"

namespace vsx8 {

namespace {
constexpr double kMsgSec = 2.0;       // display message (§5.4)
constexpr double kDigitSec = 5.0;     // pending first digit (F-4)
constexpr double kBlinkSec = 0.4;     // 400 ms on, 400 ms off (§5.2)
constexpr double kTuneLedSec = 1.0;   // TUNE LED (F-12)
constexpr double kDataCheckSec = 2.0; // DATA CHECK LED (§5.2)

// Host parameter index of each performance setting (§4.8 order), -1 when it is not a host parameter.
constexpr int kPerfHost[static_cast<int>(PerfId::Count)] = {
    0,  -1, -1, 1,  2,  3,  4,  5,  6,  7,   // KeyMode, SplitPoint, PanelMode, Assign, HoldL, HoldU, ArpMode..ArpClock
    8,  9,  10, 11, 12, 13, 14, 15, 16, 17,  // PortaTime, PortaMode, BendVco, BendVcf, sw x3, ModVco, ModVcf, ModVcoSw
    18, 19, 20, 21, -1, -1, -1, -1};         // ModVcfSw, ModRise, Balance, Tune, Volume, Channel, Omni, Protect
}  // namespace

int perfHostIndex(PerfId id) {
  const int i = static_cast<int>(id);
  return i >= 0 && i < static_cast<int>(PerfId::Count) ? kPerfHost[i] : -1;
}

void Core::showMessage(Msg m) {
  panel.msg = m;
  panel.msgStart = engine.sampleCounter();
}

void Core::beginPanelInput(int button) {
  panel.msg = Msg::None;  // any panel input dismisses a message, then acts (§5.4)
  const bool patchNumber = button >= BTN_PATCH1 && button <= BTN_PATCH8;
  const bool preset = button >= BTN_PRESET_A && button <= BTN_PRESET_H;
  if (!patchNumber) panel.pendingDigit = 0;  // F-4: any other panel input drops the digit
  if (panel.writeArmed && !patchNumber && !preset && button != BTN_WRITE) panel.writeArmed = false;  // F-6
  if (panel.splitLearn && button != -2) panel.splitLearn = false;  // F-9 (-2: Shift+click on SPLIT)
}

void Core::panelButton(int b, bool shift) {
  if (b < 0 || b >= BTN_COUNT) return;
  const uint64_t now = engine.sampleCounter();
  // The disabled control: PANEL MODE LOWER in WHOLE does nothing and is not panel input.
  if (b == BTN_PANEL_LOWER && model.perf.keyMode == KM_WHOLE) return;
  const bool shiftSplit = shift && b == BTN_KEY_SPLIT;  // R-U4; Shift on any other control is a plain click
  beginPanelInput(shiftSplit ? -2 : b);
  touch();
  switch (b) {
    case BTN_ARP_RANGE1:
    case BTN_ARP_RANGE2:
    case BTN_ARP_RANGE3:
    case BTN_ARP_RANGE4: setPerf(PerfId::ArpRange, b - BTN_ARP_RANGE1 + 1, Source::Panel); break;
    case BTN_ARP_UP:
    case BTN_ARP_DOWN:
    case BTN_ARP_UD:
    case BTN_ARP_RANDOM: {
      const int mode = b - BTN_ARP_UP + 1;
      if (model.perf.arpMode == mode) {
        setPerf(PerfId::ArpMode, ARP_OFF, Source::Panel);  // the lit one turns the arpeggio off
      } else if (model.perf.arpMode == ARP_OFF) {
        setPerf(PerfId::ArpMode, mode, Source::Panel);  // on, in that mode, and POLY 2 (F-11, OM)
        setPerf(PerfId::Assign, AM_POLY2, Source::Panel);
      } else {
        setPerf(PerfId::ArpMode, mode, Source::Panel);
      }
      break;
    }
    case BTN_ASSIGN_SOLO:
    case BTN_ASSIGN_UNISON:
    case BTN_ASSIGN_POLY1:
    case BTN_ASSIGN_POLY2: setPerf(PerfId::Assign, b - BTN_ASSIGN_SOLO, Source::Panel); break;
    case BTN_HOLD_LOWER: setPerf(PerfId::HoldLower, model.perf.holdLower ? 0 : 1, Source::Panel); break;
    case BTN_HOLD_UPPER: setPerf(PerfId::HoldUpper, model.perf.holdUpper ? 0 : 1, Source::Panel); break;
    case BTN_KEY_DUAL: setPerf(PerfId::KeyMode, KM_DUAL, Source::Panel); break;
    case BTN_KEY_SPLIT:
      if (shiftSplit) {
        if (panel.splitLearn) {
          panel.splitLearn = false;  // Shift+click again ends split learn without change
        } else {
          panel.splitLearn = true;
          panel.splitStart = now;
        }
      } else {
        setPerf(PerfId::KeyMode, KM_SPLIT, Source::Panel);
      }
      break;
    case BTN_KEY_WHOLE: setPerf(PerfId::KeyMode, KM_WHOLE, Source::Panel); break;
    case BTN_PANEL_LOWER: setPerf(PerfId::PanelMode, PM_LOWER, Source::Panel); break;
    case BTN_PANEL_UPPER: setPerf(PerfId::PanelMode, PM_UPPER, Source::Panel); break;
    case BTN_MANUAL: {
      HalfBuffer& h = model.half[panelHalf()];
      h.manual = true;  // F-3: Manual and CLEAN; patch, slot and name unchanged
      h.edited = false;
      break;
    }
    case BTN_WRITE:
      if (panel.writeArmed) {
        panel.writeArmed = false;  // WRITE again cancels
      } else {
        panel.writeArmed = true;
        panel.writeStart = now;
      }
      break;
    case BTN_TUNE:
      engine.computunePass();
      engine.drawPostTuneOffsets();
      panel.tuneLed = true;
      panel.tuneStart = now;
      break;
    case BTN_TAPE_SAVE:
    case BTN_TAPE_VERIFY:
    case BTN_TAPE_LOAD: break;  // the UI opens the bank manager (and exports or opens the file dialog)
    default:
      if (b >= BTN_PATCH1 && b <= BTN_PATCH8) {
        const int d = b - BTN_PATCH1 + 1;
        if (panel.pendingDigit == 0) {
          panel.pendingDigit = d;
          panel.pendingStart = now;
        } else {
          const int slot = (panel.pendingDigit - 1) * 8 + (d - 1);
          panel.pendingDigit = 0;
          if (panel.writeArmed) writePatch(slot);
          else selectSlot(panelHalf(), slot);
        }
      } else if (b >= BTN_PRESET_A && b <= BTN_PRESET_H) {
        const int idx = b - BTN_PRESET_A;
        if (panel.writeArmed) writePreset(idx);
        else recallPreset(idx);
      }
      break;
  }
}

void Core::writePatch(int slot) {
  panel.writeArmed = false;
  if (model.perf.memProtect) {
    showMessage(Msg::Pr);  // F-6 step 4
    return;
  }
  HalfBuffer& h = model.half[panelHalf()];
  model.bank.slots[slot].patch = h.patch;
  model.bank.slots[slot].name = h.name;
  h.slot = static_cast<uint8_t>(slot);
  h.edited = false;
  h.manual = false;
  ++namesGen;
  showMessage(Msg::Ok);
}

void Core::writePreset(int index) {
  panel.writeArmed = false;
  if (model.perf.memProtect) {
    showMessage(Msg::Pr);
    return;
  }
  model.bank.presets[index] = Preset{model.perf.keyMode, static_cast<uint8_t>(model.half[kLower].slot + 1),
                                     static_cast<uint8_t>(model.half[kUpper].slot + 1)};
  model.lastPreset = static_cast<int8_t>(index);
  showMessage(Msg::Ok);
}

void Core::panelTick() {
  const uint64_t now = engine.sampleCounter();
  const double fs = engine.hostRate();
  auto elapsed = [&](uint64_t start, double sec) { return static_cast<double>(now - start) >= sec * fs; };
  if (panel.pendingDigit && elapsed(panel.pendingStart, kDigitSec)) panel.pendingDigit = 0;  // WRITE stays armed
  if (panel.msg != Msg::None && elapsed(panel.msgStart, kMsgSec)) panel.msg = Msg::None;
  if (panel.tuneLed && elapsed(panel.tuneStart, kTuneLedSec)) panel.tuneLed = false;
  if (panel.dataCheck && elapsed(panel.dataCheckStart, kDataCheckSec)) panel.dataCheck = false;
}

PanelView Core::computeView() const {
  PanelView v;
  const uint64_t now = engine.sampleCounter();
  const double fs = engine.hostRate();
  auto blinkOn = [&](uint64_t start) {
    const uint64_t period = static_cast<uint64_t>(kBlinkSec * fs + 0.5);
    return ((now - start) / period) % 2 == 0;
  };
  const Perf& f = model.perf;
  const bool whole = f.keyMode == KM_WHOLE;
  // Display (§5.3), lowest priority first.
  auto slotPair = [&](int half, char* d) {
    const HalfBuffer& h = model.half[half];
    if (h.manual) {
      d[0] = '-';
      d[1] = '-';
    } else {
      d[0] = static_cast<char>('1' + h.slot / 8);
      d[1] = static_cast<char>('1' + h.slot % 8);
    }
  };
  if (!whole) slotPair(kLower, v.digit);
  slotPair(kUpper, v.digit + 2);
  v.dp[0] = v.dp[1] = model.half[kLower].edited;  // EDITED shows in every state but a message (§5.3)
  v.dp[2] = v.dp[3] = model.half[kUpper].edited;
  if (panel.pendingDigit) {
    char* d = v.digit + (panelHalf() == kUpper ? 2 : 0);
    d[0] = static_cast<char>('0' + panel.pendingDigit);
    d[1] = '-';
  }
  if (panel.splitLearn) {
    v.digit[2] = 'S';
    v.digit[3] = 'P';
  }
  if (panel.msg != Msg::None) {
    static const char* texts[] = {"", "Pr", "Er", "ok", "rE"};
    const char* t = texts[static_cast<int>(panel.msg)];
    v.digit[0] = v.digit[1] = 0;
    v.digit[2] = t[0];
    v.digit[3] = t[1];
    for (bool& d : v.dp) d = false;
    v.msg = panel.msg;
  }
  // LEDs (§5.2).
  bool* L = v.led;
  L[LED_LFO_LOWER] = engine.halves[kLower].lfoPhase < 0.5;
  L[LED_LFO_UPPER] = engine.halves[kUpper].lfoPhase < 0.5;
  for (int i = 0; i < 4; ++i) L[LED_ARP_RANGE1 + i] = f.arpRange == i + 1;
  for (int i = 0; i < 4; ++i) L[LED_ARP_UP + i] = f.arpMode == i + 1;
  for (int i = 0; i < 4; ++i) L[LED_ASSIGN_SOLO + i] = f.assign == i;
  L[LED_HOLD_LOWER] = f.holdLower != 0;
  L[LED_HOLD_UPPER] = f.holdUpper != 0;
  L[LED_KEY_DUAL] = f.keyMode == KM_DUAL;
  L[LED_KEY_SPLIT] = panel.splitLearn ? blinkOn(panel.splitStart) : f.keyMode == KM_SPLIT;
  L[LED_KEY_WHOLE] = whole;
  L[LED_PANEL_LOWER] = f.panelMode == PM_LOWER;
  L[LED_PANEL_UPPER] = f.panelMode == PM_UPPER;
  L[LED_TUNE] = panel.tuneLed;
  const bool armedOn = panel.writeArmed && blinkOn(panel.writeStart);
  for (int i = 0; i < 8; ++i)
    L[LED_PATCH1 + i] = panel.writeArmed ? armedOn : panel.pendingDigit == i + 1;
  L[LED_MANUAL] = model.half[panelHalf()].manual;
  bool presetValid = false;
  if (model.lastPreset >= 0 && model.lastPreset < kNumPresets) {
    const Preset& p = model.bank.presets[model.lastPreset];
    presetValid = p.keyMode == f.keyMode && p.lower == model.half[kLower].slot + 1 &&
                  p.upper == model.half[kUpper].slot + 1 && !model.half[kLower].manual && !model.half[kUpper].manual;
  }
  for (int i = 0; i < 8; ++i)
    L[LED_PRESET_A + i] = panel.writeArmed ? armedOn : (presetValid && model.lastPreset == i);
  L[LED_MEMORY_PROTECT] = f.memProtect != 0;
  L[LED_WRITE] = armedOn;
  L[LED_DATA_CHECK] = panel.dataCheck;
  return v;
}

void Core::hostParams(int out[kNumHostParams]) const {
  for (int h = 0; h < 2; ++h) {
    const Patch& p = model.half[h == 0 ? kUpper : kLower].patch;
    int* o = out + h * kNumFields;
    for (int i = 0; i < kNumBytes; ++i) o[i] = p.b[i];
    for (int i = 0; i < kNumSwitches; ++i) o[kNumBytes + i] = p.sw(i);
  }
  const Perf& f = model.perf;
  const int perf[22] = {f.keyMode,    f.assign,     f.holdLower,  f.holdUpper, f.arpMode, f.arpRange - 1,
                        f.arpRate,    f.arpClock,   f.portaTime,  f.portaMode, f.bendVco, f.bendVcf,
                        f.bendVco1Sw, f.bendVco2Sw, f.bendVcfSw,  f.modVco,    f.modVcf,  f.modVcoSw,
                        f.modVcfSw,   f.modRise,    f.balance,    f.tune};
  for (int i = 0; i < 22; ++i) out[2 * kNumFields + i] = perf[i];
}

void Core::pushEvent(const Event& e) {
  if (!events_ || !events_->push(e)) ++droppedEvents_;
}

void Core::notice(Notice n, int requestId) {
  Event e;
  e.type = EvType::Notice;
  e.a = static_cast<uint8_t>(n);
  e.c = requestId;
  pushEvent(e);
}

void Core::reportChanges(bool force) {
  int cur[kNumHostParams];
  hostParams(cur);
  for (int i = 0; i < kNumHostParams; ++i) {
    if (!force && cur[i] == reported_[i]) continue;
    reported_[i] = cur[i];
    Event e;
    e.type = EvType::HostParam;
    e.b = i;
    e.c = cur[i];
    pushEvent(e);
  }
  if (namesGen != reportedNames_) {
    reportedNames_ = namesGen;
    Event e;
    e.type = EvType::ProgramNames;
    pushEvent(e);
  }
}

void Core::loadModel(const Model& m, bool resetMessage) {
  const Settings before = model.settings;
  model = m;
  updateInputs();
  panel = PanelState{};
  padMask_ = 0;
  engine.setPadHeld(false);
  leverDrag = false;
  releaseCcHold(CTL_LEVER);  // the loaded map may not have its CC
  endLearn();
  if (m.settings.variationPct != before.variationPct || m.settings.oversample != before.oversample) {
    resetEngine();  // acts like prepare(): voices stop, generators reseed, computune
  } else {
    assigner.reset();
    for (int v = 0; v < kNumVoices; ++v) engine.gateOff(v);
  }
  ++namesGen;
  touch();
  if (resetMessage) showMessage(Msg::RE);
}

}  // namespace vsx8
