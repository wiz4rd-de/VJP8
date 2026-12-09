// Voice assignment (SPEC §7.2): pools per key mode, POLY 1/POLY 2/UNISON/SOLO,
// stale keys, Hold and the hold pedal (F-10), and the arpeggio (R-A4, F-11).
#pragma once

#include <cstdint>

#include "jp/engine.h"
#include "src/model.h"

namespace vjp8 {

// Note sources (R-A1): MIDI port and channel, the computer keyboard, the host.
constexpr uint16_t kSrcKeyboard = 0xFF00;
constexpr uint16_t kSrcHost = 0xFF01;
constexpr uint16_t kSrcArp = 0xFF02;  // internal: arpeggio steps
inline uint16_t midiSource(int port, int channel) { return static_cast<uint16_t>(port * 16 + channel); }

struct KeyRef {
  uint16_t src = 0;
  uint8_t note = 0;
  bool operator==(const KeyRef& o) const { return src == o.src && note == o.note; }
};

class Assigner {
 public:
  static constexpr int kMaxKeys = 256;   // keys down at once across all sources
  static constexpr int kMaxList = 256;   // SOLO list capacity (UNISON is limited to N)

  void init(Engine* engine, Model* model);
  // Everything cleared (prepare(), a state load); the pools follow the key mode.
  void reset();

  void noteOn(KeyRef key, int velocity);
  void noteOff(KeyRef key);
  // Note-offs for every key of one source that is down (closing the editor releases its keys).
  void releaseSource(uint16_t src);

  // F-8 step 1 on all pools: gates off, lists cleared, keys down become stale.
  void clearAll();
  void keyModeChanged();     // F-8: the pools are rebuilt, then clearAll()
  void assignModeChanged();  // F-8 step 4
  void arpOnOff();           // F-11 step 4: on the arpeggio pool
  void arpRangeChanged();
  void arpClockChanged();  // ends the step in progress and restarts the new clock
  void allNotesOff();        // CC123
  void allSoundOff();        // CC120
  // HOLD settings or pedal changed: hold ends are processed (F-10, R-A3).
  void holdChanged();
  // Hold pedal sources (F-10): 0 = Space, 1 = CC64.
  void pedal(int source, bool down);
  bool pedalDown() const { return pedalMask_ != 0; }

  // Arpeggio clocks (R-A4): once per control step (internal), MIDI F8 / FA (external).
  void controlStep(double stepSec);
  void midiClock();
  void midiStart();

  // State for tests and the UI.
  // The note list (R-A4): the occupied slots, highest slot first.
  int arpListLength() const { return arpLen_; }
  int arpListNote(int i) const { return arpSlots_[arpSlotAt(i)].kn; }  // the note number
  uint32_t arpStepCount() const { return arpCounter_; }
  bool isStale(KeyRef key) const;
  bool isDown(KeyRef key) const;
  int numPools() const { return numPools_; }
  bool poolHeld(int pool) const;
  // The Kn of the last arpeggio step played, -1 if none.
  int lastArpKn() const { return lastArpKn_; }
  uint64_t arpStepsPlayed() const { return arpStepsPlayed_; }

 private:
  struct KeyEntry {
    KeyRef key;
    uint8_t vel = 0;
    uint8_t poolMask = 0;  // pools that took the key
    uint8_t waitMask = 0;  // pools in which the key waits for a voice (R-A2 step 3)
    uint64_t downSeq = 0;  // key-down order, for ties among waiting keys
    bool arp = false;      // the key is in the arpeggio note list
    bool arpWait = false;  // the key waits for a slot of the arpeggio note list (R-A2 step 3)
    bool stale = false;
  };
  struct ListEntry {
    KeyRef key;
    int8_t kn = 0;
    uint8_t vel = 0;
    bool down = true;
    int8_t group = 0;  // UNISON: the group of voices the key owns (R-A2)
    uint64_t upSeq = 0;  // UNISON under Hold: when the key went up; the smallest gives its group first (R-A3)
  };
  // A note slot of the arpeggio pool (R-A4): slot i stands for the pool's voice i, and the note
  // list is the occupied slots, highest slot first (FW 1606, 15E4).
  struct ArpSlot {
    KeyRef key;
    int8_t kn = 0;  // the note number
    uint8_t vel = 0;
    bool occupied = false;
    bool down = false;     // the slot's key is down; an occupied slot whose key is up is held
    bool used = false;     // ever occupied since the list was cleared (POLY 1 step 1)
    uint64_t upSeq = 0;    // when the slot's key went up (POLY 1 release queue); 0 = never
  };
  struct Pool {
    int first = 0;
    int count = 8;
    int halfMask = 3;  // halves whose LFO delay this pool triggers (bit 0 Upper, bit 1 Lower)
    ListEntry list[kMaxList];
    int listLen = 0;
    bool held = false;
    // UNISON (R-A2, FW 1239): the number of voice groups g, 1, 2, 4 or 8; voice i belongs to
    // group i mod g. It grows with the list and returns to 1 only when the list is empty.
    int groups = 1;
    KeyRef soloKey;  // SOLO: the key the voice plays (R-A2); it sounds while it is in the list
    // POLY 2 chord settle (R-A2, FW 110D): whether a burst has begun, the sample position of its
    // first key-down, and the voices taken in it whose key may still be down (bit = voice index).
    bool burstOpen = false;
    uint64_t burstStart = 0;
    uint8_t burstVoices = 0;
  };
  struct VoiceSlot {
    KeyRef key;
    bool keyDown = false;
    bool used = false;
    int kn = 0;
    uint8_t vel = 0;  // the note-on velocity of the slot's key (POLY: moves with it in a settle)
    // When the slot's key went up (R-A2 step 2, FW 11C1): the smallest is the head of the
    // release queue. 0 = never used, so those voices come first in index order.
    uint64_t upSeq = 0;
  };

  void buildPools();
  int poolForNote(int note, int which) const;  // which-th target pool of a note, -1 when none
  bool isArpPool(int pool) const;
  bool computeHeld(int pool) const;
  bool anyGateOn(const Pool& p) const;
  void triggerIfSilent(const Pool& p);
  double velGain(int vel) const;

  // waiting: a waiting key taking a freed voice (takeWaiting()). Its voice-taking follows a key-up,
  // so in POLY 2 it joins a burst whose window is open but never opens one.
  bool keyDown(int pool, KeyRef key, int kn, int vel, bool waiting = false);
  void keyUp(int pool, KeyRef key);
  enum class Settle { JoinOnly, JoinOrOpen };
  bool polyDown(Pool& p, KeyRef key, int kn, int vel, Settle settle);
  void poly2Settle(Pool& p, int pick, Settle settle);
  void polyUp(Pool& p, KeyRef key);
  bool unisonDown(Pool& p, KeyRef key, int kn, int vel);
  void unisonUp(Pool& p, KeyRef key);
  bool soloDown(Pool& p, KeyRef key, int kn, int vel);
  void soloUp(Pool& p, KeyRef key);
  void unisonRecompute(Pool& p, bool retriggerAll);
  int unisonOwner(const Pool& p, int group) const;  // list index of the group's key, -1 when free
  int soloLowest(const Pool& p) const;
  int soloSounding(const Pool& p) const;
  void soloFallback(Pool& p);
  void holdEnd(Pool& p);
  void slotUp(VoiceSlot& s);  // the slot's key goes up: it joins the end of the release queue
  void takeWaiting(int pool);
  void clearPool(Pool& p);
  void makeStale(uint8_t poolMask, bool arpKeys);

  // Arpeggio. arpKeyDown() returns false when no slot is free: the key waits (arpTakeWaiting()).
  bool arpKeyDown(KeyRef key, int note, int vel, bool waiting = false);
  void arpKeyUp(KeyRef key);
  void arpTakeWaiting();
  void arpSettle(int pick, Settle settle);
  void arpCompact();  // UNISON, SOLO: the occupied slots move up to the highest slots, in order
  int arpSlotCount() const;  // N: the arpeggio pool's voice count
  int arpSlotAt(int i) const;  // the slot of list entry i
  bool arpHeld() const;
  void arpListChanged(bool becameNonEmpty);
  void arpListEmptied();
  void arpStep();
  void arpStepOff();
  int arpCycleLength() const;
  void arpClear();

  KeyEntry* findKey(KeyRef key);
  void removeKey(KeyRef key);

  Engine* eng_ = nullptr;
  Model* model_ = nullptr;
  Pool pools_[2];
  int numPools_ = 1;
  VoiceSlot voices_[kNumVoices];
  KeyEntry keys_[kMaxKeys];
  int numKeys_ = 0;
  uint64_t seq_ = 0;  // release order (VoiceSlot::upSeq, ListEntry::upSeq)
  uint64_t keySeq_ = 0;
  uint8_t pedalMask_ = 0;

  ArpSlot arpSlots_[kNumVoices];
  int arpLen_ = 0;  // occupied slots
  uint64_t arpSeq_ = 0;  // ArpSlot::upSeq
  // POLY 2 chord settle over the slots (R-A2, FW 110D), as Pool's burst fields.
  bool arpBurstOpen_ = false;
  uint64_t arpBurstStart_ = 0;
  uint8_t arpBurstSlots_ = 0;
  uint32_t arpCounter_ = 0;
  double arpPhase_ = 0.0;
  // The step voices (R-A4, FW 150C, 163E): per pool, the pool index of the voice the last step
  // played, -1 = none since the arpeggio started or the list emptied (the next step takes the
  // pool's highest voice); and the voice whose gate the step in progress holds, -1 = none.
  int arpVoice_[2] = {-1, -1};
  int arpStepVoice_[2] = {-1, -1};
  bool arpStepOn_ = false;
  bool arpExtArmed_ = false;
  int arpExtCount_ = 0;
  int lastArpKn_ = -1;
  uint64_t arpStepsPlayed_ = 0;
  bool arpHeldPrev_ = false;
  bool arpStartPending_ = false;
  fm::XorShift32 arpGen_;
};

}  // namespace vjp8
