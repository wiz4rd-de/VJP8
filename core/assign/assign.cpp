#include "assign/assign.h"

#include <algorithm>

#include "jp/laws.h"

namespace vsx8 {

void Assigner::init(Engine* engine, Model* model) {
  eng_ = engine;
  model_ = model;
  reset();
}

void Assigner::reset() {
  numKeys_ = 0;
  seq_ = 0;
  keySeq_ = 0;
  pedalMask_ = 0;
  for (VoiceSlot& v : voices_) v = VoiceSlot{};
  buildPools();
  for (Pool& p : pools_) {
    p.listLen = 0;
    p.groups = 1;
    p.burstOpen = false;
    p.burstVoices = 0;
  }
  arpGen_.seed(k::kSeedArp);
  arpClear();
  arpPhase_ = 0.0;  // the INT clock starts here and when the arpeggio is turned on
  for (int i = 0; i < numPools_; ++i) pools_[i].held = computeHeld(i);
  arpHeldPrev_ = arpHeld();
}

void Assigner::buildPools() {
  if (model_->perf.keyMode == KM_WHOLE) {
    numPools_ = 1;
    pools_[0].first = 0;
    pools_[0].count = kNumVoices;
    pools_[0].halfMask = 3;
  } else {
    numPools_ = 2;
    pools_[0].first = 0;  // Upper pool: voices 1-4
    pools_[0].count = kVoicesPerHalf;
    pools_[0].halfMask = 1;
    pools_[1].first = kVoicesPerHalf;  // Lower pool: voices 5-8
    pools_[1].count = kVoicesPerHalf;
    pools_[1].halfMask = 2;
  }
}

int Assigner::poolForNote(int note, int which) const {
  switch (model_->perf.keyMode) {
    case KM_WHOLE: return which == 0 ? 0 : -1;
    case KM_SPLIT: return which == 0 ? (note < model_->perf.splitPoint ? 1 : 0) : -1;
    default: return which;  // DUAL: both pools
  }
}

bool Assigner::isArpPool(int pool) const {
  if (model_->perf.arpMode == ARP_OFF) return false;
  if (model_->perf.keyMode == KM_SPLIT) return pool == 1;
  return true;  // WHOLE: the pool; DUAL: both pools
}

bool Assigner::computeHeld(int pool) const {
  const Perf& f = model_->perf;
  const bool pedal = pedalMask_ != 0;
  if (f.keyMode == KM_SPLIT) return pool == 0 ? f.holdUpper != 0 : (f.holdLower != 0 || pedal);
  return f.holdLower != 0 || f.holdUpper != 0 || pedal;
}

bool Assigner::poolHeld(int pool) const { return pool < numPools_ && pools_[pool].held; }

bool Assigner::arpHeld() const { return computeHeld(model_->perf.keyMode == KM_SPLIT ? 1 : 0); }

bool Assigner::anyGateOn(const Pool& p) const {
  for (int i = 0; i < p.count; ++i)
    if (eng_->voices[p.first + i].gate) return true;
  return false;
}

void Assigner::triggerIfSilent(const Pool& p) {
  if (anyGateOn(p)) return;
  if (p.halfMask & 1) eng_->triggerDelay(kUpper);
  if (p.halfMask & 2) eng_->triggerDelay(kLower);
}

double Assigner::velGain(int vel) const { return Engine::velocityGain(vel, model_->settings.velocityToVca); }

Assigner::KeyEntry* Assigner::findKey(KeyRef key) {
  for (int i = 0; i < numKeys_; ++i)
    if (keys_[i].key == key) return &keys_[i];
  return nullptr;
}

void Assigner::removeKey(KeyRef key) {
  for (int i = 0; i < numKeys_; ++i)
    if (keys_[i].key == key) {
      keys_[i] = keys_[numKeys_ - 1];
      --numKeys_;
      return;
    }
}

bool Assigner::isStale(KeyRef key) const {
  for (int i = 0; i < numKeys_; ++i)
    if (keys_[i].key == key) return keys_[i].stale;
  return false;
}

bool Assigner::isDown(KeyRef key) const {
  for (int i = 0; i < numKeys_; ++i)
    if (keys_[i].key == key) return !keys_[i].stale;
  return false;
}

// ------------------------------------------------------------------ incoming keys

void Assigner::noteOn(KeyRef key, int velocity) {
  if (key.note < 24 || key.note > 127) return;  // notes 24-127 (R-E3)
  if (findKey(key)) return;                     // the same note twice from one source
  if (numKeys_ >= kMaxKeys) return;
  KeyEntry e;
  e.key = key;
  e.vel = static_cast<uint8_t>(velocity);
  e.downSeq = ++keySeq_;
  const bool dual = model_->perf.keyMode == KM_DUAL;
  for (int which = 0; which < (dual ? 2 : 1); ++which) {
    const int pool = poolForNote(key.note, which);
    if (pool < 0) continue;
    if (isArpPool(pool)) {
      if (!e.arp && !e.arpWait) {  // DUAL: one slot for both pools
        if (arpKeyDown(key, key.note, velocity)) e.arp = true;
        else e.arpWait = true;  // every slot's key is down: the key waits (R-A2 step 3)
      }
    } else if (keyDown(pool, key, key.note - 36, velocity)) {
      e.poolMask |= static_cast<uint8_t>(1u << pool);
    } else if (model_->perf.assign != AM_SOLO) {
      e.waitMask |= static_cast<uint8_t>(1u << pool);  // no voice (POLY) or a full list (UNISON): waits
    }
  }
  keys_[numKeys_++] = e;
}

void Assigner::releaseSource(uint16_t src) {
  for (int i = numKeys_ - 1; i >= 0; --i)
    if (i < numKeys_ && keys_[i].key.src == src) noteOff(keys_[i].key);
}

void Assigner::noteOff(KeyRef key) {
  KeyEntry* e = findKey(key);
  if (!e) return;  // never taken, or below 24: ignored
  const KeyEntry copy = *e;
  removeKey(key);
  if (copy.stale) return;  // a stale key's note-off is ignored (F-8)
  if (copy.arp) {
    arpKeyUp(key);
    arpTakeWaiting();
  }
  // A waiting key's key-up only removes it (R-A2 step 3).
  for (int pool = 0; pool < numPools_; ++pool)
    if (copy.poolMask & (1u << pool)) {
      keyUp(pool, key);
      takeWaiting(pool);
    }
}

// Keys that found no voice wait while they are down; whenever the pool can take a key again, the
// lowest waiting key (ties: earliest key-down) takes it as a key-down (R-A2 step 3, FW 128F).
void Assigner::takeWaiting(int pool) {
  const uint8_t bit = static_cast<uint8_t>(1u << pool);
  for (;;) {
    KeyEntry* best = nullptr;
    for (int i = 0; i < numKeys_; ++i) {
      KeyEntry& e = keys_[i];
      if (!(e.waitMask & bit)) continue;
      if (!best || e.key.note < best->key.note || (e.key.note == best->key.note && e.downSeq < best->downSeq))
        best = &e;
    }
    if (!best) return;
    if (!keyDown(pool, best->key, best->key.note - 36, best->vel, true)) return;  // still no voice
    best->waitMask = static_cast<uint8_t>(best->waitMask & ~bit);
    best->poolMask |= bit;
  }
}

bool Assigner::keyDown(int pool, KeyRef key, int kn, int vel, bool waiting) {
  Pool& p = pools_[pool];
  switch (model_->perf.assign) {
    case AM_SOLO: return soloDown(p, key, kn, vel);
    case AM_UNISON: return unisonDown(p, key, kn, vel);
    default: return polyDown(p, key, kn, vel, waiting ? Settle::JoinOnly : Settle::JoinOrOpen);
  }
}

void Assigner::keyUp(int pool, KeyRef key) {
  Pool& p = pools_[pool];
  switch (model_->perf.assign) {
    case AM_SOLO: soloUp(p, key); break;
    case AM_UNISON: unisonUp(p, key); break;
    default: polyUp(p, key); break;
  }
}

// ------------------------------------------------------------------ POLY 1 / POLY 2

bool Assigner::polyDown(Pool& p, KeyRef key, int kn, int vel, Settle settle) {
  const bool poly2 = model_->perf.assign == AM_POLY2;
  int pick = -1;
  if (poly2) {
    // POLY 2: a fixed scan from the highest voice down; the first voice whose key is up, free,
    // releasing or sustained by Hold (FW 12E7)
    for (int i = p.count - 1; i >= 0 && pick < 0; --i)
      if (!voices_[p.first + i].keyDown) pick = p.first + i;
  } else {
    // 1. a voice whose key is up that last played the same key number, lowest index first
    for (int i = 0; i < p.count && pick < 0; ++i) {
      const VoiceSlot& s = voices_[p.first + i];
      if (!s.keyDown && s.used && s.kn == kn) pick = p.first + i;
    }
  }
  // 2. the head of the release queue: the voice whose key went up longest ago; never used
  //    (upSeq 0) comes first, ties by lowest index (FW 11C1, 12C8)
  if (pick < 0 && !poly2) {
    for (int i = 0; i < p.count; ++i) {
      const int vi = p.first + i;
      const VoiceSlot& s = voices_[vi];
      if (s.keyDown) continue;
      if (pick < 0 || s.upSeq < voices_[pick].upSeq) pick = vi;
    }
  }
  // 3. every voice's key is down: the key waits (takeWaiting())
  if (pick < 0) return false;
  triggerIfSilent(p);
  eng_->noteOn(pick, kn, velGain(vel));  // a releasing voice restarts from its level
  VoiceSlot& s = voices_[pick];
  s.key = key;
  s.keyDown = true;
  s.used = true;
  s.kn = kn;
  s.vel = static_cast<uint8_t>(vel);
  // A voice taken by anything but a key-down of the burst leaves the burst.
  p.burstVoices = static_cast<uint8_t>(p.burstVoices & ~(1u << pick));
  if (poly2) poly2Settle(p, pick, settle);
  return true;
}

// POLY 2 chord settle (R-A2, FW 110D, 1183): keys that go down within kPoly2SettleSec of a burst's
// first key-down are redistributed over the burst's voices in pitch order, the lowest key on the
// highest voice. A voice whose key changes takes the new pitch, and the key's velocity (R-E9),
// without a new gate-on. Whether a key joins depends only on the time since the burst began.
void Assigner::poly2Settle(Pool& p, int pick, Settle settle) {
  const uint64_t now = eng_->sampleCounter();
  const bool joins = p.burstOpen &&
                     static_cast<double>(now - p.burstStart) < k::kPoly2SettleSec * eng_->hostRate();
  if (!joins) {
    if (settle != Settle::JoinOrOpen) return;  // a waiting key taking a voice opens no burst
    p.burstOpen = true;
    p.burstStart = now;
    p.burstVoices = static_cast<uint8_t>(1u << pick);
    return;
  }
  p.burstVoices = static_cast<uint8_t>(p.burstVoices | (1u << pick));
  // The burst's voices whose key is still down, highest index first, and their keys.
  int vis[kNumVoices];
  VoiceSlot slots[kNumVoices];
  int n = 0;
  for (int i = p.count - 1; i >= 0; --i) {
    const int vi = p.first + i;
    if ((p.burstVoices & (1u << vi)) && voices_[vi].keyDown) {
      vis[n] = vi;
      slots[n++] = voices_[vi];
    }
  }
  // Keys by key number, lowest first; equal key numbers keep their voice order (an insertion sort:
  // stable and without allocation on the audio thread).
  for (int j = 1; j < n; ++j)
    for (int m = j; m > 0 && slots[m].kn < slots[m - 1].kn; --m) std::swap(slots[m], slots[m - 1]);
  for (int j = 0; j < n; ++j) {
    VoiceSlot& s = voices_[vis[j]];
    if (s.kn != slots[j].kn) eng_->setPitch(vis[j], slots[j].kn);  // portamento still applies
    if (s.vel != slots[j].vel) eng_->setVelocity(vis[j], velGain(slots[j].vel));
    s.key = slots[j].key;
    s.kn = slots[j].kn;
    s.vel = slots[j].vel;
  }
}

void Assigner::polyUp(Pool& p, KeyRef key) {
  for (int i = 0; i < p.count; ++i) {
    VoiceSlot& s = voices_[p.first + i];
    if (s.keyDown && s.key == key) {
      slotUp(s);  // also under Hold: the key-up itself counts (R-A3)
      if (!p.held) eng_->gateOff(p.first + i);
      return;
    }
  }
}

// ------------------------------------------------------------------ UNISON

// UNISON (R-A2, FW 1239, 13B6): the pool's voices form g groups, g the smallest power of two that
// covers the keys of the list, at most N; voice i belongs to group i mod g. Each key of the list
// owns one group; a group without a key is silent.
bool Assigner::unisonDown(Pool& p, KeyRef key, int kn, int vel) {
  bool replaced = false;
  if (p.held && p.listLen > 0) {
    bool anyDown = false;
    for (int i = 0; i < p.listLen; ++i) anyDown = anyDown || p.list[i].down;
    if (!anyDown) {
      p.listLen = 0;  // the first key-down after all keys are up replaces the list (R-A3)
      p.groups = 1;
      replaced = true;
    }
  }
  int held = -1;  // the key's own list entry, its key up (only under Hold)
  for (int i = 0; i < p.listLen; ++i)
    if (p.list[i].key == key && !p.list[i].down) held = i;
  if (held >= 0) {
    // A list key pressed again under Hold while another list key is down is set down again in its
    // place, with no second entry: g and the other groups stay, and the voices of its group get
    // gate-on from their current level (R-A3).
    ListEntry& e = p.list[held];
    e.vel = static_cast<uint8_t>(vel);
    e.down = true;
    e.upSeq = 0;
    for (int i = 0; i < p.count; ++i) {
      if (i % p.groups != e.group) continue;
      const int vi = p.first + i;
      VoiceSlot& s = voices_[vi];
      eng_->noteOn(vi, e.kn, velGain(e.vel));
      s.used = true;
      s.kn = e.kn;
      s.key = e.key;
      s.keyDown = true;
    }
    return true;
  }
  if (p.listLen >= p.count) {
    // A full list under Hold: the key takes the place and group of the list key that went up
    // longest ago; only that group's voices change key and get gate-on (R-A3). With every list key
    // down it waits (takeWaiting()).
    if (!p.held) return false;
    int take = -1;
    for (int i = 0; i < p.listLen; ++i)
      if (!p.list[i].down && (take < 0 || p.list[i].upSeq < p.list[take].upSeq)) take = i;
    if (take < 0) return false;
    ListEntry& e = p.list[take];
    e.key = key;
    e.kn = static_cast<int8_t>(kn);
    e.vel = static_cast<uint8_t>(vel);
    e.down = true;
    e.upSeq = 0;
    // The group's voices forget their key, so they get gate-on even when the new key is the same
    // key pressed again (KeyRef{} is never a key: notes below 24 are ignored).
    for (int i = 0; i < p.count; ++i)
      if (i % p.groups == e.group) voices_[p.first + i].key = KeyRef{};
    triggerIfSilent(p);
    unisonRecompute(p, false);
    return true;
  }
  ListEntry& e = p.list[p.listLen++];
  e.key = key;
  e.kn = static_cast<int8_t>(kn);
  e.vel = static_cast<uint8_t>(vel);
  e.down = true;
  e.upSeq = 0;
  e.group = -1;
  // g doubles while the list outgrows it; the other keys keep their group numbers.
  while (p.groups < p.listLen && p.groups < p.count) p.groups *= 2;
  // The new key takes the highest-numbered free group (one is free: the list is at most g long).
  int group = p.groups - 1;
  while (group > 0 && unisonOwner(p, group) >= 0) --group;
  e.group = static_cast<int8_t>(group);
  triggerIfSilent(p);
  unisonRecompute(p, replaced);
  return true;
}

void Assigner::unisonUp(Pool& p, KeyRef key) {
  // A key is in the list at most once: pressed again under Hold, it takes its own entry back
  // (unisonDown()).
  int idx = -1;
  for (int i = 0; i < p.listLen; ++i)
    if (p.list[i].key == key) idx = i;
  if (idx < 0) return;
  if (p.held) {
    p.list[idx].down = false;  // the group keeps its key until Hold ends (holdEnd())
    p.list[idx].upSeq = ++seq_;  // or until a key-down takes its group (unisonDown())
    for (int i = 0; i < p.count; ++i)
      if (voices_[p.first + i].key == key) slotUp(voices_[p.first + i]);
    return;
  }
  // The key's group becomes free: its voices get gate-off (unisonRecompute()).
  for (int i = idx; i + 1 < p.listLen; ++i) p.list[i] = p.list[i + 1];
  --p.listLen;
  unisonRecompute(p, false);
}

int Assigner::unisonOwner(const Pool& p, int group) const {
  for (int i = 0; i < p.listLen; ++i)
    if (p.list[i].group == group) return i;
  return -1;
}

// Every voice plays the key of its group (FW 13B6). A voice whose key changed or whose gate is off
// takes its pitch and gets gate-on from its current level; the voices of a free group get
// gate-off. An empty list turns all gates off and g returns to 1.
void Assigner::unisonRecompute(Pool& p, bool retriggerAll) {
  if (p.listLen == 0) {
    p.groups = 1;
    for (int i = 0; i < p.count; ++i) {
      eng_->gateOff(p.first + i);
      slotUp(voices_[p.first + i]);
    }
    return;
  }
  for (int i = 0; i < p.count; ++i) {
    const int vi = p.first + i;
    VoiceSlot& s = voices_[vi];
    const int owner = unisonOwner(p, i % p.groups);
    if (owner < 0) {  // a group without a key is silent
      if (eng_->voices[vi].gate) eng_->gateOff(vi);
      slotUp(s);
      continue;
    }
    const ListEntry& e = p.list[owner];
    if (retriggerAll || !(s.key == e.key) || !eng_->voices[vi].gate) {
      eng_->noteOn(vi, e.kn, velGain(e.vel));
    }
    s.used = true;
    s.kn = e.kn;
    s.key = e.key;
    if (e.down) s.keyDown = true;
    else slotUp(s);
  }
}

// ------------------------------------------------------------------ SOLO

int Assigner::soloLowest(const Pool& p) const {
  int best = 0;
  for (int i = 1; i < p.listLen; ++i)
    if (p.list[i].kn < p.list[best].kn) best = i;
  return best;
}

// The voice moves to the lowest key of the list, a pitch change without a new gate-on, and takes
// that key's note-on velocity (R-A2, R-E9). Nothing changes when it already plays that key.
void Assigner::soloFallback(Pool& p) {
  const ListEntry& low = p.list[soloLowest(p)];
  VoiceSlot& s = voices_[p.first];
  if (s.key == low.key) return;
  eng_->setPitch(p.first, low.kn);
  if (s.vel != low.vel) eng_->setVelocity(p.first, velGain(low.vel));
  s.kn = low.kn;
  s.vel = low.vel;
  s.key = low.key;
}

// SOLO (R-A2, low-note priority): the voice plays the lowest key of the list. Its gate goes on
// when the list becomes non-empty; a new key lower than all others takes over legato, a higher
// one only joins the list.
bool Assigner::soloDown(Pool& p, KeyRef key, int kn, int vel) {
  bool replaced = false;
  if (p.held && p.listLen > 0) {
    bool anyDown = false;
    for (int i = 0; i < p.listLen; ++i) anyDown = anyDown || p.list[i].down;
    if (!anyDown) {
      p.listLen = 0;  // the first key-down after all keys are up replaces the list (R-A3)
      replaced = true;
    }
  }
  for (int i = 0; i < p.listLen; ++i) {
    if (!(p.list[i].key == key) || p.list[i].down) continue;
    // A list key pressed again under Hold while another list key is down is set down again in its
    // place, with no second entry; the voice is unchanged (R-A3).
    p.list[i].vel = static_cast<uint8_t>(vel);
    p.list[i].down = true;
    return true;
  }
  if (p.listLen >= kMaxList) return false;
  const int vi = p.first;
  const bool wasEmpty = p.listLen == 0;
  ListEntry& e = p.list[p.listLen++];
  e.key = key;
  e.kn = static_cast<int8_t>(kn);
  e.vel = static_cast<uint8_t>(vel);
  e.down = true;
  if (replaced || wasEmpty || !eng_->voices[vi].gate) {
    const ListEntry& low = p.list[soloLowest(p)];
    triggerIfSilent(p);
    eng_->noteOn(vi, low.kn, velGain(low.vel));  // gate-on from the current level
    VoiceSlot& s = voices_[vi];
    s.used = true;
    s.kn = low.kn;
    s.vel = low.vel;
    s.key = low.key;
    s.keyDown = true;
    return true;
  }
  soloFallback(p);  // legato to the new key when it is now the lowest; otherwise nothing changes
  return true;
}

void Assigner::soloUp(Pool& p, KeyRef key) {
  int idx = -1;
  for (int i = 0; i < p.listLen; ++i)
    if (p.list[i].key == key) idx = i;
  if (idx < 0) return;
  if (p.held) {
    p.list[idx].down = false;  // the key stays in the list until Hold ends (holdEnd())
    return;
  }
  for (int i = idx; i + 1 < p.listLen; ++i) p.list[i] = p.list[i + 1];
  --p.listLen;
  if (p.listLen == 0) {
    eng_->gateOff(p.first);
    slotUp(voices_[p.first]);
  } else {
    soloFallback(p);  // the lowest key left takes over, legato
  }
}

// ------------------------------------------------------------------ hold, clearing

void Assigner::holdEnd(Pool& p) {
  switch (model_->perf.assign) {
    case AM_SOLO:
    case AM_UNISON: {
      int w = 0;
      for (int i = 0; i < p.listLen; ++i)
        if (p.list[i].down) p.list[w++] = p.list[i];
      const bool changed = w != p.listLen;
      p.listLen = w;
      if (model_->perf.assign == AM_UNISON) {
        if (changed) unisonRecompute(p, false);
      } else if (p.listLen == 0) {
        eng_->gateOff(p.first);
        slotUp(voices_[p.first]);
      } else {
        soloFallback(p);  // Hold ended: the lowest key still down takes over, legato
      }
      break;
    }
    default:
      for (int i = 0; i < p.count; ++i) {
        const int vi = p.first + i;
        if (!voices_[vi].keyDown && eng_->voices[vi].gate) eng_->gateOff(vi);
      }
      break;
  }
}

void Assigner::slotUp(VoiceSlot& s) {
  if (!s.keyDown) return;
  s.keyDown = false;
  s.upSeq = ++seq_;
}

void Assigner::holdChanged() {
  const bool arpWasHeld = arpHeldPrev_;
  for (int i = 0; i < numPools_; ++i) {
    const bool h = computeHeld(i);
    Pool& p = pools_[i];
    if (p.held && !h && !isArpPool(i)) {  // an arpeggio pool's voices belong to the steps
      p.held = false;
      holdEnd(p);
      takeWaiting(i);
    }
    p.held = h;
  }
  const bool arpNow = arpHeld();
  if (arpWasHeld && !arpNow && arpLen_ > 0) {
    // The hold ends: the slots whose keys are up are emptied (R-A4).
    const int before = arpLen_;
    for (int i = 0; i < arpSlotCount(); ++i) {
      ArpSlot& s = arpSlots_[i];
      if (s.occupied && !s.down) {
        s.occupied = false;
        --arpLen_;
      }
    }
    const int assign = model_->perf.assign;
    if (assign == AM_UNISON || assign == AM_SOLO) arpCompact();
    if (arpLen_ != before) {
      if (arpLen_ == 0) arpListEmptied();
      else arpCounter_ %= static_cast<uint32_t>(arpCycleLength());
    }
    arpTakeWaiting();
  }
  arpHeldPrev_ = arpNow;
}

void Assigner::pedal(int source, bool down) {
  const uint8_t before = pedalMask_;
  if (down) pedalMask_ |= static_cast<uint8_t>(1u << source);
  else pedalMask_ &= static_cast<uint8_t>(~(1u << source));
  if (before != 0 && pedalMask_ == 0) {
    // The pedal going up turns off the HOLD settings of the pools it controls (F-10, OM).
    model_->perf.holdLower = 0;
    if (model_->perf.keyMode != KM_SPLIT) model_->perf.holdUpper = 0;
  }
  holdChanged();
}

void Assigner::clearPool(Pool& p) {
  for (int i = 0; i < p.count; ++i) {
    eng_->gateOff(p.first + i);
    slotUp(voices_[p.first + i]);
  }
  p.listLen = 0;
  p.groups = 1;
  p.burstOpen = false;
  p.burstVoices = 0;
}

void Assigner::makeStale(uint8_t poolMask, bool arpKeys) {
  for (int i = 0; i < numKeys_; ++i) {
    KeyEntry& e = keys_[i];
    if ((e.poolMask & poolMask) || (e.waitMask & poolMask) || (arpKeys && (e.arp || e.arpWait))) {
      e.stale = true;
      e.poolMask = 0;
      e.waitMask = 0;
      e.arp = false;
      e.arpWait = false;
    }
  }
}

void Assigner::clearAll() {
  for (int i = 0; i < numPools_; ++i) clearPool(pools_[i]);
  makeStale(0xFF, true);
  arpClear();
}

void Assigner::keyModeChanged() {
  clearAll();
  buildPools();
  for (int i = 0; i < numPools_; ++i) {
    pools_[i].listLen = 0;
    pools_[i].groups = 1;
    pools_[i].held = computeHeld(i);
  }
  arpHeldPrev_ = arpHeld();
}

void Assigner::assignModeChanged() { clearAll(); }

void Assigner::arpOnOff() {
  uint8_t mask = 0;
  const bool split = model_->perf.keyMode == KM_SPLIT;
  for (int i = 0; i < numPools_; ++i) {
    if (split && i == 0) continue;  // SPLIT: the arpeggio pool is the Lower pool
    clearPool(pools_[i]);
    mask |= static_cast<uint8_t>(1u << i);
  }
  makeStale(mask, true);
  arpClear();
  arpPhase_ = 0.0;
}

void Assigner::allNotesOff() {
  clearAll();
  pedalMask_ = 0;  // both pedal sources count as up, without the side effect of F-10
  for (int i = 0; i < numPools_; ++i) pools_[i].held = computeHeld(i);
  arpHeldPrev_ = arpHeld();
}

void Assigner::allSoundOff() {
  allNotesOff();
  eng_->allSoundOff();
}

// ------------------------------------------------------------------ arpeggio

void Assigner::arpClear() {
  if (arpStepOn_) arpStepOff();
  for (ArpSlot& s : arpSlots_) s = ArpSlot{};
  arpLen_ = 0;
  arpSeq_ = 0;
  arpBurstOpen_ = false;
  arpBurstSlots_ = 0;
  arpCounter_ = 0;  // the INT clock's phase keeps running (FW 1172)
  arpVoice_[0] = arpVoice_[1] = -1;  // the arpeggio starts: the first step takes the highest voice
  arpExtArmed_ = false;
  arpExtCount_ = 0;
  arpStartPending_ = false;
}

int Assigner::arpCycleLength() const {
  const int n = arpLen_ * model_->perf.arpRange;
  if (n <= 0) return 1;
  if (model_->perf.arpMode == ARP_UD) return n == 1 ? 1 : 2 * n - 2;
  return n;
}

int Assigner::arpSlotCount() const {
  return model_->perf.keyMode == KM_WHOLE ? kNumVoices : kVoicesPerHalf;  // 8 in WHOLE, 4 in SPLIT and DUAL
}

int Assigner::arpSlotAt(int i) const {
  for (int slot = arpSlotCount() - 1; slot >= 0; --slot)
    if (arpSlots_[slot].occupied && i-- == 0) return slot;
  return 0;
}

// A key-down of the arpeggio pool takes a slot by the assign mode's rule for voices (R-A2, R-A4):
// POLY 2 the highest slot whose key is up (an empty slot, or a held note: FW 12E7), with the chord
// settle; POLY 1 the release queue of R-A2. UNISON and SOLO append to the list in key-down order;
// under Hold the list follows R-A3's rules for the voice lists (D-107, D-130): the first key-down
// after all keys are up replaces it, a list key pressed again takes its own place back, and with
// the list full another key takes the place of the list key that went up longest ago.
bool Assigner::arpKeyDown(KeyRef key, int note, int vel, bool waiting) {
  const int n = arpSlotCount();
  const int assign = model_->perf.assign;
  const bool wasEmpty = arpLen_ == 0;
  int pick = -1;
  if (assign == AM_UNISON || assign == AM_SOLO) {
    if (arpHeld() && arpLen_ > 0) {
      bool anyDown = false;
      for (int i = 0; i < n; ++i) anyDown = anyDown || (arpSlots_[i].occupied && arpSlots_[i].down);
      if (!anyDown) {
        for (int i = 0; i < n; ++i) arpSlots_[i].occupied = false;
        arpLen_ = 0;
      }
    }
    // Only under Hold is a slot occupied while its key is up.
    int oldest = -1;
    for (int i = 0; i < n; ++i) {
      const ArpSlot& s = arpSlots_[i];
      if (!s.occupied || s.down) continue;
      if (s.key == key) pick = i;  // the key's own place, no second entry
      if (oldest < 0 || s.upSeq < arpSlots_[oldest].upSeq) oldest = i;
    }
    // A key not in the list: the next slot (the list is compacted to the highest slots), or with
    // every slot taken the place of the key that went up longest ago.
    if (pick < 0) pick = arpLen_ < n ? n - 1 - arpLen_ : oldest;
  } else if (assign == AM_POLY2) {
    for (int i = n - 1; i >= 0 && pick < 0; --i)
      if (!arpSlots_[i].down) pick = i;
  } else {
    // POLY 1: a slot whose key is up that last held the same note, lowest first; then the slot
    // whose key went up longest ago (never used first), ties by lowest index.
    for (int i = 0; i < n && pick < 0; ++i) {
      const ArpSlot& s = arpSlots_[i];
      if (!s.down && s.used && s.kn == note) pick = i;
    }
    if (pick < 0)
      for (int i = 0; i < n; ++i) {
        const ArpSlot& s = arpSlots_[i];
        if (s.down) continue;
        if (pick < 0 || s.upSeq < arpSlots_[pick].upSeq) pick = i;
      }
  }
  if (pick < 0) return false;  // every slot's key is down: the key waits (arpTakeWaiting())
  ArpSlot& s = arpSlots_[pick];
  if (!s.occupied) ++arpLen_;
  s.key = key;
  s.kn = static_cast<int8_t>(note);
  s.vel = static_cast<uint8_t>(vel);
  s.occupied = true;
  s.down = true;
  s.used = true;
  arpBurstSlots_ = static_cast<uint8_t>(arpBurstSlots_ & ~(1u << pick));
  if (assign == AM_POLY2) arpSettle(pick, waiting ? Settle::JoinOnly : Settle::JoinOrOpen);
  if (wasEmpty) arpListChanged(true);
  else arpCounter_ %= static_cast<uint32_t>(arpCycleLength());
  return true;
}

// The chord settle of POLY 2 over the slots (R-A2, FW 110D), as poly2Settle(): keys within
// kPoly2SettleSec of a burst's first key-down are listed in pitch order, the lowest key on the
// highest slot.
void Assigner::arpSettle(int pick, Settle settle) {
  const uint64_t now = eng_->sampleCounter();
  const bool joins = arpBurstOpen_ &&
                     static_cast<double>(now - arpBurstStart_) < k::kPoly2SettleSec * eng_->hostRate();
  if (!joins) {
    if (settle != Settle::JoinOrOpen) return;
    arpBurstOpen_ = true;
    arpBurstStart_ = now;
    arpBurstSlots_ = static_cast<uint8_t>(1u << pick);
    return;
  }
  arpBurstSlots_ = static_cast<uint8_t>(arpBurstSlots_ | (1u << pick));
  int idx[kNumVoices];
  ArpSlot slots[kNumVoices];
  int n = 0;
  for (int i = arpSlotCount() - 1; i >= 0; --i)
    if ((arpBurstSlots_ & (1u << i)) && arpSlots_[i].down) {
      idx[n] = i;
      slots[n++] = arpSlots_[i];
    }
  for (int j = 1; j < n; ++j)
    for (int m = j; m > 0 && slots[m].kn < slots[m - 1].kn; --m) std::swap(slots[m], slots[m - 1]);
  for (int j = 0; j < n; ++j) {
    ArpSlot& s = arpSlots_[idx[j]];
    s.key = slots[j].key;
    s.kn = slots[j].kn;
    s.vel = slots[j].vel;
  }
}

void Assigner::arpCompact() {
  const int n = arpSlotCount();
  int w = n - 1;
  for (int i = n - 1; i >= 0; --i)
    if (arpSlots_[i].occupied) {
      if (w != i) {
        arpSlots_[w] = arpSlots_[i];
        arpSlots_[i].occupied = false;
        arpSlots_[i].down = false;
      }
      --w;
    }
}

void Assigner::arpKeyUp(KeyRef key) {
  int idx = -1;
  for (int i = 0; i < arpSlotCount() && idx < 0; ++i)
    if (arpSlots_[i].occupied && arpSlots_[i].down && arpSlots_[i].key == key) idx = i;
  if (idx < 0) return;
  ArpSlot& s = arpSlots_[idx];
  s.down = false;
  s.upSeq = ++arpSeq_;
  if (arpHeld()) return;  // the note stays in its slot until a key-down takes the slot (R-A4)
  s.occupied = false;
  --arpLen_;
  const int assign = model_->perf.assign;
  if (assign == AM_UNISON || assign == AM_SOLO) arpCompact();
  if (arpLen_ == 0) arpListEmptied();
  else arpCounter_ %= static_cast<uint32_t>(arpCycleLength());
}

// Keys that found no slot wait while they are down; whenever a slot's key goes up, also under Hold,
// the lowest waiting key (ties: earliest key-down) takes the slot (R-A2 step 3, FW 128F).
void Assigner::arpTakeWaiting() {
  for (;;) {
    KeyEntry* best = nullptr;
    for (int i = 0; i < numKeys_; ++i) {
      KeyEntry& e = keys_[i];
      if (!e.arpWait) continue;
      if (!best || e.key.note < best->key.note || (e.key.note == best->key.note && e.downSeq < best->downSeq))
        best = &e;
    }
    if (!best) return;
    if (!arpKeyDown(best->key, best->key.note, best->vel, true)) return;  // still no slot
    best->arpWait = false;
    best->arp = true;
  }
}

void Assigner::arpListChanged(bool becameNonEmpty) {
  if (!becameNonEmpty) return;
  // A trigger of the LFO delay for the arpeggio pool's halves (R-E11).
  const bool split = model_->perf.keyMode == KM_SPLIT;
  if (split) eng_->triggerDelay(kLower);
  else {
    eng_->triggerDelay(kUpper);
    eng_->triggerDelay(kLower);
  }
  arpCounter_ = 0;
  // INT: the clock runs freely (FW 1172), so the first step waits for its next tick.
  if (model_->perf.arpClock == 1) {
    arpExtArmed_ = true;
    arpExtCount_ = 0;
  }
}

void Assigner::arpListEmptied() {
  if (arpStepOn_) arpStepOff();  // the step in progress gets its gate-off at once
  arpVoice_[0] = arpVoice_[1] = -1;
  arpCounter_ = 0;  // the INT clock's phase keeps running (FW 1172)
  arpExtArmed_ = false;
  arpExtCount_ = 0;
}

void Assigner::arpClockChanged() {
  if (arpStepOn_) arpStepOff();
  arpPhase_ = 0.0;
  arpExtCount_ = 0;
  arpExtArmed_ = model_->perf.arpClock == 1;          // EXT: the next F8 plays a step
  arpStartPending_ = model_->perf.arpClock == 0 && arpLen_ > 0;  // INT: a step at this boundary
}

void Assigner::arpRangeChanged() {
  if (arpLen_ > 0) arpCounter_ %= static_cast<uint32_t>(arpCycleLength());
}

void Assigner::arpStep() {
  if (arpLen_ == 0) return;
  if (arpStepOn_) arpStepOff();  // the previous step's gate goes off as this one starts (FW 163E)
  const int L = arpLen_, R = model_->perf.arpRange;
  const int n = L * R;
  const int mode = model_->perf.arpMode;
  // A transposed entry above the top key is out of range (FW 1628); octave 0 always plays.
  auto outOfRange = [&](int j) {
    return j >= L && arpSlots_[arpSlotAt(j % L)].kn - 36 + 12 * (j / L) > k::kArpTopKn;
  };
  int j = 0;
  if (mode == ARP_RANDOM) {
    // An out-of-range draw is drawn again (two draws each time); octave 0 after the bound.
    for (int t = 0; t < k::kArpRandomDraws; ++t) {
      const int idx = std::min(static_cast<int>((arpGen_.uniform() + 1.0) / 2.0 * L), L - 1);
      const int oct = std::min(static_cast<int>((arpGen_.uniform() + 1.0) / 2.0 * R), R - 1);
      j = idx + L * oct;
      if (!outOfRange(j)) break;
      j = idx;
    }
    ++arpCounter_;
  } else {
    const int len = arpCycleLength();
    auto entry = [&](int c) {
      if (mode == ARP_DOWN) return n - 1 - c;
      if (mode == ARP_UD) return c < n ? c : 2 * n - 2 - c;
      return c;
    };
    const int c0 = static_cast<int>(arpCounter_ % static_cast<uint32_t>(len));
    int c = c0;
    j = entry(c);
    // At most one full cycle: every cycle holds entry 0, which is in range.
    for (int t = 0; t < len && outOfRange(j); ++t) {
      if (mode == ARP_UP) {
        c = 0;  // the end of the cycle: start over
      } else if (mode == ARP_UD && c < n) {
        // The ascending half turns: the last in-range entry (j - 1) is the top of the run, so the
        // descending half continues with j - 2.
        c = j <= 2 ? 0 : 2 * n - j;
      } else {
        c = (c + 1) % len;  // DOWN, and U&D's descending half: skip the entry
      }
      j = entry(c);
    }
    if (outOfRange(j)) j %= L;
    if (c == c0) ++arpCounter_;
    else arpCounter_ = static_cast<uint32_t>(c + 1);
  }
  const int idx = j % L, oct = j / L;
  const ArpSlot& e = arpSlots_[arpSlotAt(idx)];
  const int kn = e.kn - 36 + 12 * oct;
  const KeyRef stepKey{kSrcArp, static_cast<uint8_t>(kn + 12)};
  // The step plays the next voice of each arpeggio pool in turn, from the highest down and
  // wrapping, whatever the assign mode (FW 150C): in DUAL voice v of the Upper pool and v + 4.
  const bool split = model_->perf.keyMode == KM_SPLIT;
  for (int i = 0; i < numPools_; ++i) {
    if (split && i == 0) continue;
    const Pool& p = pools_[i];
    arpVoice_[i] = arpVoice_[i] <= 0 ? p.count - 1 : arpVoice_[i] - 1;
    const int vi = p.first + arpVoice_[i];
    eng_->noteOn(vi, kn, velGain(e.vel));  // gate-on from the current level
    VoiceSlot& s = voices_[vi];
    s.key = stepKey;
    s.keyDown = true;
    s.used = true;
    s.kn = kn;
    s.vel = e.vel;
    arpStepVoice_[i] = vi;
  }
  arpStepOn_ = true;
  lastArpKn_ = kn;
  ++arpStepsPlayed_;
}

// The step's gate goes off, also under Hold: Hold acts on the note list only (R-A4).
void Assigner::arpStepOff() {
  for (int& vi : arpStepVoice_) {
    if (vi < 0) continue;
    eng_->gateOff(vi);
    slotUp(voices_[vi]);
    vi = -1;
  }
  arpStepOn_ = false;
}

// The INT clock runs freely, whether the list is empty or not, and steps on each tick while the
// list is non-empty (FW 1172: a hardware clock that never restarts on a key-down).
void Assigner::controlStep(double stepSec) {
  if (model_->perf.arpMode == ARP_OFF || model_->perf.arpClock != 0) {
    arpStartPending_ = false;
    return;
  }
  if (arpStartPending_) {  // a switch to INT: the phase starts at 0 with a step here (D-021)
    arpStartPending_ = false;
    if (arpLen_ > 0) {
      arpPhase_ = 0.0;
      arpStep();
      return;
    }
  }
  const double f = law::arpRateHz(model_->perf.arpRate);
  arpPhase_ += f * stepSec;
  if (arpPhase_ >= 1.0) {
    arpPhase_ -= 1.0;
    if (arpLen_ > 0) arpStep();
  }
}

void Assigner::midiClock() {
  if (model_->perf.arpMode == ARP_OFF || model_->perf.arpClock != 1 || arpLen_ == 0) return;
  if (arpExtArmed_) {
    arpExtArmed_ = false;
    arpExtCount_ = 0;
    arpStep();
    return;
  }
  const int n = model_->settings.extClockDiv;
  ++arpExtCount_;
  if (arpExtCount_ >= n) {
    arpExtCount_ = 0;
    arpStep();
  }
}

void Assigner::midiStart() {
  arpExtArmed_ = true;
  arpExtCount_ = 0;
}

}  // namespace vsx8
