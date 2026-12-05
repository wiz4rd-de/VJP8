// Front-panel state (SPEC §5.2-§5.4, F-2 to F-14): buttons, display, LEDs and the
// panel transients that are not saved (§4.7).
#pragma once

#include <cstdint>

namespace vjp8 {

enum class Msg : uint8_t { None = 0, Pr, Er, Ok, RE };

// Panel buttons (§5.2 rows 2 and 3), in panel order.
enum Button : int {
  BTN_ARP_RANGE1 = 0, BTN_ARP_RANGE2, BTN_ARP_RANGE3, BTN_ARP_RANGE4,
  BTN_ARP_UP, BTN_ARP_DOWN, BTN_ARP_UD, BTN_ARP_RANDOM,
  BTN_ASSIGN_SOLO, BTN_ASSIGN_UNISON, BTN_ASSIGN_POLY1, BTN_ASSIGN_POLY2,
  BTN_HOLD_LOWER, BTN_HOLD_UPPER,
  BTN_KEY_DUAL, BTN_KEY_SPLIT, BTN_KEY_WHOLE,
  BTN_PANEL_LOWER, BTN_PANEL_UPPER,
  BTN_PATCH1, BTN_PATCH2, BTN_PATCH3, BTN_PATCH4, BTN_PATCH5, BTN_PATCH6, BTN_PATCH7, BTN_PATCH8,
  BTN_MANUAL,
  BTN_PRESET_A, BTN_PRESET_B, BTN_PRESET_C, BTN_PRESET_D, BTN_PRESET_E, BTN_PRESET_F, BTN_PRESET_G, BTN_PRESET_H,
  BTN_WRITE,
  BTN_TUNE,
  BTN_TAPE_SAVE, BTN_TAPE_VERIFY, BTN_TAPE_LOAD,
  BTN_COUNT
};

// LEDs (§5.2 LEDs).
enum Led : int {
  LED_LFO_LOWER = 0, LED_LFO_UPPER,
  LED_ARP_RANGE1, LED_ARP_RANGE2, LED_ARP_RANGE3, LED_ARP_RANGE4,
  LED_ARP_UP, LED_ARP_DOWN, LED_ARP_UD, LED_ARP_RANDOM,
  LED_ASSIGN_SOLO, LED_ASSIGN_UNISON, LED_ASSIGN_POLY1, LED_ASSIGN_POLY2,
  LED_HOLD_LOWER, LED_HOLD_UPPER,
  LED_KEY_DUAL, LED_KEY_SPLIT, LED_KEY_WHOLE,
  LED_PANEL_LOWER, LED_PANEL_UPPER,
  LED_TUNE,
  LED_PATCH1, LED_PATCH2, LED_PATCH3, LED_PATCH4, LED_PATCH5, LED_PATCH6, LED_PATCH7, LED_PATCH8,
  LED_MANUAL,
  LED_PRESET_A, LED_PRESET_B, LED_PRESET_C, LED_PRESET_D, LED_PRESET_E, LED_PRESET_F, LED_PRESET_G, LED_PRESET_H,
  LED_MEMORY_PROTECT,
  LED_WRITE,
  LED_DATA_CHECK,
  LED_COUNT
};

// Panel transients (not saved).
struct PanelState {
  Msg msg = Msg::None;
  uint64_t msgStart = 0;
  bool writeArmed = false;
  uint64_t writeStart = 0;
  bool splitLearn = false;
  uint64_t splitStart = 0;
  int pendingDigit = 0;  // 1..8, 0 = none
  uint64_t pendingStart = 0;
  bool tuneLed = false;
  uint64_t tuneStart = 0;
  bool dataCheck = false;
  uint64_t dataCheckStart = 0;
};

// What the display and the LEDs show (§5.2, §5.3).
struct PanelView {
  char digit[4] = {0, 0, 0, 0};  // LOWER pair, UPPER pair; 0 = blank; else one of 0-9 P r E o k S -
  bool dp[4] = {false, false, false, false};
  bool led[LED_COUNT] = {};
  Msg msg = Msg::None;
};

}  // namespace vjp8
