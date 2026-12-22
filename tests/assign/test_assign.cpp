// R-A1..R-A4 voice assignment, hold and arpeggio.
#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cmath>
#include <functional>
#include <initializer_list>

#include "jp/mathfn.h"
#include "support/rig.h"

using namespace vsx8;
using namespace tst;

namespace {
int voiceOfNote(Rig& r, int note, int from = 0, int to = 8) {
  for (int v = from; v < to; ++v)
    if (r.eng->voices[v].gate && r.eng->voices[v].kn == note - 36) return v;
  return -1;
}
void settle(Rig& r) { r.render(k::kControlStep * 2); }

// Plays the arpeggio and records the notes of the next n steps.
std::vector<int> steps(Rig& r, int n) {
  std::vector<int> out;
  uint64_t seen = r.core->assigner.arpStepsPlayed();
  long guard = 0;
  while (static_cast<int>(out.size()) < n && guard++ < 10000000) {
    r.render(k::kControlStep);
    if (r.core->assigner.arpStepsPlayed() != seen) {
      seen = r.core->assigner.arpStepsPlayed();
      out.push_back(r.core->assigner.lastArpKn() + 36);
    }
  }
  return out;
}
// out repeats want's cycle, starting anywhere in it.
bool isRotationOf(const std::vector<int>& out, const std::vector<int>& want) {
  if (out.empty()) return false;
  for (size_t off = 0; off < want.size(); ++off) {
    bool ok = true;
    for (size_t i = 0; i < out.size() && ok; ++i) ok = out[i] == want[(i + off) % want.size()];
    if (ok) return true;
  }
  return false;
}
void arpOn(Rig& r, int mode, int range) {
  r.cmdPerf(PerfId::Assign, AM_POLY2);
  r.cmdPerf(PerfId::ArpRange, range);
  r.cmdPerf(PerfId::ArpRate, 255);
  r.cmdPerf(PerfId::ArpMode, mode);
}
}  // namespace

TEST_CASE("AC-A1.1 key modes and pools", "[assign][A1]") {
  {
    Rig r(48000.0);
    r.key(59);
    r.key(60);
    settle(r);
    CHECK(r.gated() == std::vector<int>{0, 1});
    CHECK(voiceOfNote(r, 59) == 0);
    CHECK(voiceOfNote(r, 60) == 1);
    // in WHOLE voices 5-8 use the Upper edit buffer
    r.patch(kUpper).b[B_VCF_FREQ] = 77;
    r.patch(kLower).b[B_VCF_FREQ] = 200;
    settle(r);
    CHECK(r.eng->halves[kLower].ctl.b[B_VCF_FREQ] == 77);
  }
  {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    r.key(59);
    r.key(60);
    settle(r);
    CHECK(voiceOfNote(r, 59) == 4);
    CHECK(voiceOfNote(r, 60) == 0);
    CHECK(r.gated().size() == 2);
  }
  {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_DUAL);
    r.key(59);
    settle(r);
    CHECK(r.gated() == std::vector<int>{0, 4});
    r.key(60);
    settle(r);
    CHECK(voiceOfNote(r, 60, 0, 4) == 1);
    CHECK(voiceOfNote(r, 60, 4, 8) == 5);
    CHECK(voiceOfNote(r, 59, 0, 4) == 0);
    CHECK(voiceOfNote(r, 59, 4, 8) == 4);
  }
}

TEST_CASE("AC-A2.1 POLY 1", "[assign][A2]") {
  Rig r(48000.0);
  for (int n = 60; n < 69; ++n) r.key(n);
  settle(r);
  for (int i = 0; i < 8; ++i) CHECK(voiceOfNote(r, 60 + i) == i);
  CHECK(voiceOfNote(r, 68) == -1);  // the 9th is silent: no voice gated for it
  CHECK(r.gated().size() == 8);
  r.keyOff(62);  // key 3 released: the 9th takes its voice in the same control step
  r.render(1);
  CHECK(voiceOfNote(r, 62) == -1);
  CHECK(voiceOfNote(r, 68) == 2);
  CHECK(r.gated().size() == 8);
  r.key(70);  // the new key waits
  settle(r);
  CHECK(voiceOfNote(r, 70) == -1);
  CHECK(r.gated().size() == 8);
  r.keyOff(65);  // and takes the next released voice
  r.render(1);
  CHECK(voiceOfNote(r, 70) == 5);
  r.keyOff(68);  // the 9th's key released: its voice's gate goes off
  r.render(1);
  CHECK(!r.eng->voices[2].gate);
  CHECK(r.gated().size() == 7);
  // Eight keys played, all released in order; three new keys take the voices in the order played.
  Rig s(48000.0);
  for (int n = 50; n < 58; ++n) s.key(n);
  settle(s);
  for (int n = 50; n < 58; ++n) s.keyOff(n);
  settle(s);
  s.key(80);
  s.key(81);
  s.key(82);
  settle(s);
  CHECK(voiceOfNote(s, 80) == 0);
  CHECK(voiceOfNote(s, 81) == 1);
  CHECK(voiceOfNote(s, 82) == 2);
  // A released note played again takes its previous voice.
  s.key(55);
  settle(s);
  CHECK(voiceOfNote(s, 55) == 5);
  // Fresh pool: A B C on voices 1 2 3 (the other five voices' keys stay down), released C, B, A:
  // three new keys take C's, then B's, then A's voice, the order the keys went up (FW 11C1, 12C8).
  Rig q(48000.0);
  for (int n : {60, 62, 64}) q.key(n);
  for (int n = 70; n < 75; ++n) q.key(n);
  settle(q);
  CHECK(voiceOfNote(q, 60) == 0);
  CHECK(voiceOfNote(q, 62) == 1);
  CHECK(voiceOfNote(q, 64) == 2);
  for (int n : {64, 62, 60}) q.keyOff(n);
  settle(q);
  q.key(80);
  settle(q);
  CHECK(voiceOfNote(q, 80) == 2);
  q.key(81);
  settle(q);
  CHECK(voiceOfNote(q, 81) == 1);
  q.key(82);
  settle(q);
  CHECK(voiceOfNote(q, 82) == 0);
}

TEST_CASE("AC-A2.1 waiting keys: lowest first, released while waiting, duplicates", "[assign][A2]") {
  {
    // A waiting key released before any voice frees never sounds.
    Rig r(48000.0);
    for (int n = 60; n < 69; ++n) r.key(n);
    settle(r);
    CHECK(r.core->assigner.isDown({kSrcKeyboard, 68}));
    r.keyOff(68);
    settle(r);
    CHECK(!r.core->assigner.isDown({kSrcKeyboard, 68}));
    r.keyOff(61);
    settle(r);
    CHECK(voiceOfNote(r, 68) == -1);
    CHECK(!r.eng->voices[1].gate);
    CHECK(r.gated().size() == 7);
  }
  {
    // A duplicate note-on of a waiting key is ignored: it still waits, and takes one voice only.
    Rig r(48000.0);
    for (int n = 60; n < 69; ++n) r.key(n);
    settle(r);
    r.key(68, 30);
    settle(r);
    CHECK(voiceOfNote(r, 68) == -1);
    r.keyOff(60);
    r.render(1);
    CHECK(voiceOfNote(r, 68) == 0);
    r.keyOff(61);
    r.render(1);
    CHECK(voiceOfNote(r, 68) == 0);  // not taken a second time
    CHECK(!r.eng->voices[1].gate);
    CHECK(r.gated().size() == 7);
  }
  {
    // Several keys wait: the lowest takes the first voice freed.
    Rig r(48000.0);
    for (int n = 60; n < 68; ++n) r.key(n);
    settle(r);
    r.key(80);
    r.key(70);
    r.key(75);
    settle(r);
    CHECK(r.gated().size() == 8);
    r.keyOff(63);
    r.render(1);
    CHECK(voiceOfNote(r, 70) == 3);
    r.keyOff(64);
    r.render(1);
    CHECK(voiceOfNote(r, 75) == 4);
    CHECK(voiceOfNote(r, 80) == -1);
  }
  {
    // POLY 2 waits the same way (60 on voice 8 down to 67 on voice 1, so 66 is on voice 2).
    Rig r(48000.0);
    r.cmdPerf(PerfId::Assign, AM_POLY2);
    for (int n = 60; n < 69; ++n) r.key(n);
    settle(r);
    CHECK(voiceOfNote(r, 68) == -1);
    CHECK(voiceOfNote(r, 66) == 1);
    r.keyOff(66);
    r.render(1);
    // 68 takes voice 2 inside the chord's settle window, so it joins the burst: pitch order again
    CHECK(voiceOfNote(r, 68) == 0);
    CHECK(voiceOfNote(r, 67) == 1);
    // After the window, a waiting key keeps the voice it takes.
    Rig q(48000.0);
    q.cmdPerf(PerfId::Assign, AM_POLY2);
    for (int n = 60; n < 69; ++n) q.key(n);
    q.seconds(0.05);
    q.keyOff(66);
    q.render(1);
    CHECK(voiceOfNote(q, 68) == 1);
    CHECK(voiceOfNote(q, 67) == 0);
  }
  {
    // DUAL: the 5th key waits in both pools and takes the released key's voice in each.
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_DUAL);
    for (int n = 60; n < 65; ++n) r.key(n);
    settle(r);
    CHECK(voiceOfNote(r, 64) == -1);
    r.keyOff(61);
    r.render(1);
    CHECK(voiceOfNote(r, 64, 0, 4) == 1);
    CHECK(voiceOfNote(r, 64, 4, 8) == 5);
  }
  {
    // F-8: a waiting key becomes stale and never sounds afterwards.
    Rig r(48000.0);
    for (int n = 60; n < 69; ++n) r.key(n);
    settle(r);
    r.cmdPerf(PerfId::Assign, AM_POLY2);
    settle(r);
    CHECK(r.gated().empty());
    CHECK(r.core->assigner.isStale({kSrcKeyboard, 68}));
    r.key(50);
    settle(r);
    r.keyOff(50);
    settle(r);
    CHECK(voiceOfNote(r, 68) == -1);
    CHECK(r.gated().empty());
  }
  {
    // UNISON with Hold: the list stays full while held; when a list key goes up the waiting key
    // takes its group (R-A3, AC-A3.2), and the hold end leaves the list as it is.
    Rig r(48000.0);
    r.cmdPerf(PerfId::Assign, AM_UNISON);
    r.cmdPerf(PerfId::HoldLower, 1);
    for (int n = 60; n < 69; ++n) r.key(n);
    settle(r);
    CHECK(voiceOfNote(r, 68) == -1);
    r.keyOff(60);
    settle(r);
    CHECK(voiceOfNote(r, 68) == 0);
    CHECK(voiceOfNote(r, 60) == -1);
    r.cmdPerf(PerfId::HoldLower, 0);
    settle(r);
    CHECK(voiceOfNote(r, 60) == -1);
    CHECK(voiceOfNote(r, 68) == 0);
    CHECK(r.gated().size() == 8);
  }
}

TEST_CASE("AC-A2.2 POLY 2 fixed voice order, natural releases, chord settle", "[assign][A2]") {
  Rig r(48000.0);
  r.cmdPerf(PerfId::Assign, AM_POLY2);
  r.setB(B_ENV1_A, 0);  // 1 ms attacks: a gate-on is seen as the Attack stage for 1 ms
  r.setB(B_ENV2_A, 0);
  r.setB(B_ENV1_R, 191);
  r.setB(B_ENV2_R, 191);
  r.seconds(0.2);
  const double ms = 0.001;
  // A chord (60, 64, 67) pressed within 2 ms (one control step apart, 1.33 ms in all), out of
  // pitch order: it settles to 60 on voice 8.
  r.key(64);
  r.render(k::kControlStep);
  r.key(67);
  r.render(k::kControlStep);
  r.key(60);
  r.render(1);
  CHECK(r.gated() == std::vector<int>{5, 6, 7});
  CHECK(voiceOfNote(r, 60) == 7);
  CHECK(voiceOfNote(r, 64) == 6);
  CHECK(voiceOfNote(r, 67) == 5);
  r.seconds(0.3);
  for (int n : {60, 64, 67}) r.keyOff(n);
  r.seconds(0.05);
  double before[8];
  for (int v = 0; v < 8; ++v) before[v] = r.eng->voices[v].env[1].e;
  for (int v = 5; v < 8; ++v) {
    CHECK(r.eng->voices[v].env[1].stage == Env::Release);
    CHECK(before[v] > 0.5);  // natural release (TR about 1.9 s)
  }
  // One new key takes voice 8, which restarts from its level; voices 7 and 6 keep releasing.
  r.key(72);
  r.render(1);
  CHECK(voiceOfNote(r, 72) == 7);
  CHECK(r.gated() == std::vector<int>{7});
  CHECK(r.eng->voices[7].env[1].stage == Env::Attack);
  CHECK(r.eng->voices[7].env[1].e >= 0.99 * before[7]);  // from its level, not from 0
  r.seconds(0.3);
  for (int v = 5; v < 7; ++v) {
    CHECK(r.eng->voices[v].env[1].stage == Env::Release);
    CHECK(!r.eng->isFree(v));
    // natural release: e = e0 exp(-5 t / TR), TR about 1.9 s; a 1 ms release would be at 0
    CHECK(r.eng->voices[v].env[1].e > 0.3 * before[v]);
  }
  r.keyOff(72);
  r.seconds(0.05);
  // One key played and released four times always plays voice 8.
  for (int i = 0; i < 4; ++i) {
    r.key(62);
    r.render(1);
    CHECK(voiceOfNote(r, 62) == 7);
    CHECK(r.gated() == std::vector<int>{7});
    r.seconds(0.05);
    r.keyOff(62);
    r.seconds(0.05);
  }
  // 67, 60, 64 pressed 3 ms apart: the chord settles in pitch order, each voice gated once.
  r.key(67);
  r.render(1);
  CHECK(voiceOfNote(r, 67) == 7);
  CHECK(r.eng->voices[7].env[1].stage == Env::Attack);
  r.seconds(3 * ms);
  CHECK(r.eng->voices[7].env[1].stage != Env::Attack);
  r.key(60);
  r.render(1);
  CHECK(voiceOfNote(r, 60) == 7);  // voice 8 takes 60 without a new gate-on
  CHECK(voiceOfNote(r, 67) == 6);
  CHECK(r.eng->voices[7].env[1].stage != Env::Attack);
  CHECK(r.eng->voices[6].env[1].stage == Env::Attack);
  r.seconds(3 * ms);
  CHECK(r.eng->voices[6].env[1].stage != Env::Attack);
  r.key(64);
  r.render(1);
  CHECK(voiceOfNote(r, 60) == 7);
  CHECK(voiceOfNote(r, 64) == 6);
  CHECK(voiceOfNote(r, 67) == 5);
  CHECK(r.eng->voices[7].env[1].stage != Env::Attack);
  CHECK(r.eng->voices[6].env[1].stage != Env::Attack);
  CHECK(r.eng->voices[5].env[1].stage == Env::Attack);
  CHECK(r.gated() == std::vector<int>{5, 6, 7});
  // A key after the window starts a new burst: it takes the next voice down and stays there.
  r.seconds(0.05);
  r.key(48);
  r.render(1);
  CHECK(voiceOfNote(r, 48) == 4);
  CHECK(voiceOfNote(r, 60) == 7);
}

TEST_CASE("AC-A2.2 POLY 2 chord settle: window from the first key-down, velocity moves with its key",
          "[assign][A2]") {
  {
    // The window runs from the burst's first key-down, also when the burst's only voice is retaken.
    Rig r(48000.0);
    r.cmdPerf(PerfId::Assign, AM_POLY2);
    r.seconds(0.1);
    r.key(64);  // opens the burst at t = 0 on voice 8
    r.render(k::kControlStep);
    r.keyOff(64);
    r.render(k::kControlStep);
    r.key(72);  // 1.33 ms: retakes voice 8 and joins the burst
    r.render(k::kControlStep * 11);
    r.key(60);  // 8.67 ms: after the window, a new burst: voice 7, nothing moves
    r.render(1);
    CHECK(voiceOfNote(r, 72) == 7);
    CHECK(voiceOfNote(r, 60) == 6);
  }
  {
    // With Velocity -> VCA on, a key moved by the settle takes its velocity to its new voice (R-E9).
    Rig r(48000.0);
    r.core->model.settings.velocityToVca = true;
    r.cmdPerf(PerfId::Assign, AM_POLY2);
    r.seconds(0.1);
    r.key(67, 127);
    r.render(k::kControlStep * 3);
    r.key(60, 20);
    r.render(1);
    CHECK(voiceOfNote(r, 60) == 7);
    CHECK(voiceOfNote(r, 67) == 6);
    CHECK(r.eng->voices[7].vel == Catch::Approx(Engine::velocityGain(20, true)));
    CHECK(r.eng->voices[6].vel == Catch::Approx(Engine::velocityGain(127, true)));
  }
}

TEST_CASE("AC-A2.3 UNISON", "[assign][A2]") {
  // Voice by voice: the key number of a voice whose gate is on, -1 for a silent voice.
  auto play = [](Rig& x, int from, int to) {
    std::vector<int> k;
    for (int v = from; v < to; ++v) k.push_back(x.eng->voices[v].gate ? x.eng->voices[v].kn : -1);
    return k;
  };
  // Voices in their attack stage: those that retriggered.
  auto attacks = [](Rig& x, int from, int to) {
    std::vector<int> a;
    for (int v = from; v < to; ++v)
      if (x.eng->voices[v].gate && x.eng->voices[v].env[1].stage == Env::Attack) a.push_back(v);
    return a;
  };
  auto kn = [](int note) { return note - 36; };
  Rig r(48000.0);
  r.cmdPerf(PerfId::Assign, AM_UNISON);
  r.setB(B_ENV2_A, 128);  // a 355 ms attack and sustain 0.5 make a retrigger visible
  r.setB(B_ENV2_S, 128);
  const int keys[9] = {60, 62, 64, 65, 67, 69, 71, 72, 74};
  const int A = kn(keys[0]), B = kn(keys[1]), C = kn(keys[2]);
  r.key(keys[0]);  // 8: g = 1
  settle(r);
  CHECK(play(r, 0, 8) == std::vector<int>{A, A, A, A, A, A, A, A});
  r.seconds(1.0);
  r.key(keys[1]);  // 4 + 4: g = 2, the new key takes group 1; group 0 keeps its key
  r.render(1);
  CHECK(play(r, 0, 8) == std::vector<int>{A, B, A, B, A, B, A, B});
  CHECK(attacks(r, 0, 8) == std::vector<int>{1, 3, 5, 7});
  r.seconds(1.0);
  r.key(keys[2]);  // 2 + 2 + 2 with 2 voices silent: g = 4, the new key takes group 3
  r.render(1);
  CHECK(play(r, 0, 8) == std::vector<int>{A, B, -1, C, A, B, -1, C});
  CHECK(attacks(r, 0, 8) == std::vector<int>{3, 7});
  r.key(keys[3]);  // group 2
  settle(r);
  CHECK(play(r, 0, 8) == std::vector<int>{A, B, kn(65), C, A, B, kn(65), C});
  for (int i = 4; i < 8; ++i) r.key(keys[i]);  // 1 each: g = 8, groups 7, 6, 5, 4
  settle(r);
  CHECK(play(r, 0, 8) == std::vector<int>{A, B, kn(65), C, kn(72), kn(71), kn(69), kn(67)});
  r.key(keys[8]);
  settle(r);
  CHECK(voiceOfNote(r, keys[8]) == -1);  // the 9th waits
  // One key released: the 9th joins and takes the freed group; only its voice retriggers.
  r.seconds(1.0);
  r.keyOff(keys[0]);
  r.render(1);
  CHECK(play(r, 0, 8) == std::vector<int>{kn(74), B, kn(65), C, kn(72), kn(71), kn(69), kn(67)});
  CHECK(attacks(r, 0, 8) == std::vector<int>{0});
  // After all keys are up, the same key pressed again gates all voices on.
  for (int i = 1; i < 9; ++i) r.keyOff(keys[i]);
  settle(r);
  CHECK(r.gated().empty());
  REQUIRE(r.eng->voices[0].kn == kn(74));  // the key voice 0 last played
  r.key(keys[8]);  // g is 1 again: all voices gate on
  settle(r);
  CHECK(play(r, 0, 8) == std::vector<int>(8, kn(74)));
  // With 2 keys held, releasing one gates off its 4 voices and leaves the other 4 unchanged; a new
  // key then takes the freed group and its 4 voices retrigger from their current level.
  {
    Rig u(48000.0);
    u.cmdPerf(PerfId::Assign, AM_UNISON);
    u.setB(B_ENV2_A, 128);
    u.setB(B_ENV2_S, 128);
    u.setB(B_ENV2_R, 191);  // a long release keeps the freed voices' level well above zero
    u.key(60);
    u.key(62);
    u.seconds(1.0);
    double lvl1[4];  // 62's group (voices 1, 3, 5, 7): unchanged by 60's key-up
    for (int j = 0; j < 4; ++j) lvl1[j] = u.eng->voices[2 * j + 1].env[1].e;
    u.keyOff(60);
    u.render(1);
    CHECK(play(u, 0, 8) == std::vector<int>{-1, B, -1, B, -1, B, -1, B});
    CHECK(attacks(u, 0, 8).empty());
    for (int j = 0; j < 4; ++j) CHECK(u.eng->voices[2 * j + 1].env[1].e == Catch::Approx(lvl1[j]).margin(1e-3));
    u.seconds(0.05);
    double lvl0[4];  // the freed group (voices 0, 2, 4, 6), still releasing
    for (int j = 0; j < 4; ++j) {
      lvl0[j] = u.eng->voices[2 * j].env[1].e;
      REQUIRE(lvl0[j] > 0.1);
    }
    u.key(64);  // g stays 2: the free group is group 0
    u.render(1);
    CHECK(play(u, 0, 8) == std::vector<int>{C, B, C, B, C, B, C, B});
    CHECK(attacks(u, 0, 8) == std::vector<int>{0, 2, 4, 6});
    for (int j = 0; j < 4; ++j)  // each from its current level
      CHECK(u.eng->voices[2 * j].env[1].e == Catch::Approx(lvl0[j]).margin(1e-2));
  }
  // A 4-voice pool: 4; 2 + 2; 1 + 1 + 1 with 1 voice silent.
  Rig s(48000.0);
  s.cmdPerf(PerfId::Assign, AM_UNISON);
  s.cmdPerf(PerfId::KeyMode, KM_SPLIT);
  s.key(72);
  settle(s);
  CHECK(play(s, 0, 4) == std::vector<int>{kn(72), kn(72), kn(72), kn(72)});
  s.key(74);
  settle(s);
  CHECK(play(s, 0, 4) == std::vector<int>{kn(72), kn(74), kn(72), kn(74)});
  s.key(65);  // also in the Upper pool (split point 60): g = 4, group 3
  settle(s);
  CHECK(play(s, 0, 4) == std::vector<int>{kn(72), kn(74), -1, kn(65)});
  s.key(67);  // 1 each
  settle(s);
  CHECK(play(s, 0, 4) == std::vector<int>{kn(72), kn(74), kn(67), kn(65)});
  s.key(62);  // the 5th waits
  settle(s);
  CHECK(voiceOfNote(s, 62, 0, 4) == -1);
  CHECK(play(s, 0, 4) == std::vector<int>{kn(72), kn(74), kn(67), kn(65)});
  s.keyOff(74);  // one released: the 5th joins and takes the freed group
  s.render(1);
  CHECK(play(s, 0, 4) == std::vector<int>{kn(72), kn(62), kn(67), kn(65)});
  CHECK(play(s, 4, 8) == std::vector<int>{-1, -1, -1, -1});
  // With Hold, a chord stays assigned after its keys are up and the next key-down replaces it.
  Rig h(48000.0);
  h.cmdPerf(PerfId::Assign, AM_UNISON);
  h.setB(B_ENV2_A, 128);
  h.setB(B_ENV2_S, 128);
  h.cmdPerf(PerfId::HoldLower, 1);
  h.key(60);
  h.key(64);
  settle(h);
  h.seconds(1.0);
  h.keyOff(60);
  h.keyOff(64);
  settle(h);
  CHECK(play(h, 0, 8) == std::vector<int>{24, 28, 24, 28, 24, 28, 24, 28});
  h.key(67);
  h.render(1);
  CHECK(play(h, 0, 8) == std::vector<int>(8, 31));
  CHECK(attacks(h, 0, 8) == std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7});
}

TEST_CASE("AC-A2.4 SOLO", "[assign][A2]") {
  // Low-note priority (R-A2): the voice plays the lowest key of the list; a lower key takes over
  // and a higher one does nothing, every change legato.
  for (int split = 0; split < 2; ++split) {
    Rig r(48000.0);
    r.cmdPerf(PerfId::Assign, AM_SOLO);
    r.setB(B_ENV2_A, 128);  // a 355 ms attack and sustain 0.5 make a retrigger visible
    r.setB(B_ENV2_S, 128);
    int v0 = 0;
    if (split) {
      r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
      r.cmdPerf(PerfId::SplitPoint, 70);  // every key in the Lower pool
      v0 = 4;
    }
    const auto noAttack = [&] { return r.eng->voices[v0].env[1].stage != Env::Attack; };
    r.key(60);
    r.seconds(1.5);
    CHECK(r.gated() == std::vector<int>{v0});
    CHECK(r.eng->voices[v0].kn == 24);
    r.key(65);  // higher: nothing changes
    r.render(1);
    CHECK(r.gated() == std::vector<int>{v0});
    CHECK(r.eng->voices[v0].kn == 24);
    CHECK(noAttack());
    r.key(55);  // lower: it takes over, legato
    r.render(1);
    CHECK(r.gated() == std::vector<int>{v0});
    CHECK(r.eng->voices[v0].kn == 19);
    CHECK(noAttack());
    r.keyOff(55);  // back to the lowest key left, legato
    r.render(1);
    CHECK(r.gated() == std::vector<int>{v0});
    CHECK(r.eng->voices[v0].kn == 24);
    CHECK(noAttack());
    r.keyOff(65);
    r.render(1);
    CHECK(r.gated() == std::vector<int>{v0});
    CHECK(r.eng->voices[v0].kn == 24);
    CHECK(noAttack());
    r.keyOff(60);
    r.render(1);
    CHECK(r.gated().empty());
  }
  SECTION("the key it goes to brings its velocity (R-E9)") {
    Rig r(48000.0);
    r.cmdPerf(PerfId::Assign, AM_SOLO);
    r.core->model.settings.velocityToVca = true;
    r.key(60, 127);
    r.render(1);
    CHECK(r.eng->voices[0].kn == 24);
    CHECK(r.eng->voices[0].vel == Catch::Approx(Engine::velocityGain(127, true)));
    r.key(65, 50);
    r.render(1);
    CHECK(r.eng->voices[0].kn == 24);
    CHECK(r.eng->voices[0].vel == Catch::Approx(Engine::velocityGain(127, true)));
    r.key(55, 20);
    r.render(1);
    CHECK(r.eng->voices[0].kn == 19);
    CHECK(r.eng->voices[0].vel == Catch::Approx(Engine::velocityGain(20, true)));
    r.keyOff(55);
    r.render(1);
    CHECK(r.eng->voices[0].kn == 24);
    CHECK(r.eng->voices[0].vel == Catch::Approx(Engine::velocityGain(127, true)));
  }
  SECTION("the key it goes to brings its velocity (R-E9), SPLIT, Lower pool") {
    Rig r(48000.0);
    r.cmdPerf(PerfId::Assign, AM_SOLO);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    r.cmdPerf(PerfId::SplitPoint, 70);  // every key in the Lower pool
    r.core->model.settings.velocityToVca = true;
    r.key(60, 127);
    r.render(1);
    CHECK(r.gated() == std::vector<int>{4});
    CHECK(r.eng->voices[4].kn == 24);
    CHECK(r.eng->voices[4].vel == Catch::Approx(Engine::velocityGain(127, true)));
    r.key(65, 50);
    r.render(1);
    CHECK(r.eng->voices[4].kn == 24);
    CHECK(r.eng->voices[4].vel == Catch::Approx(Engine::velocityGain(127, true)));
    r.key(55, 20);
    r.render(1);
    CHECK(r.eng->voices[4].kn == 19);
    CHECK(r.eng->voices[4].vel == Catch::Approx(Engine::velocityGain(20, true)));
    r.keyOff(55);
    r.render(1);
    CHECK(r.eng->voices[4].kn == 24);
    CHECK(r.eng->voices[4].vel == Catch::Approx(Engine::velocityGain(127, true)));
    r.keyOff(65);
    r.render(1);
    CHECK(r.eng->voices[4].kn == 24);
    CHECK(r.eng->voices[4].vel == Catch::Approx(Engine::velocityGain(127, true)));
    r.keyOff(60);
    r.render(1);
    CHECK(r.gated().empty());
  }
  SECTION("Hold (R-A3)") {
    Rig r(48000.0);
    r.cmdPerf(PerfId::Assign, AM_SOLO);
    r.setB(B_ENV2_A, 128);
    r.setB(B_ENV2_S, 128);
    r.cmdPerf(PerfId::HoldLower, 1);
    const auto noAttack = [&] { return r.eng->voices[0].env[1].stage != Env::Attack; };
    r.key(60);
    r.seconds(1.5);
    CHECK(r.gated() == std::vector<int>{0});
    CHECK(r.eng->voices[0].kn == 24);
    r.key(55);
    r.render(1);
    CHECK(r.gated() == std::vector<int>{0});
    CHECK(r.eng->voices[0].kn == 19);
    CHECK(noAttack());
    r.keyOff(55);  // held: still the lowest key of the list
    r.render(1);
    CHECK(r.gated() == std::vector<int>{0});
    CHECK(r.eng->voices[0].kn == 19);
    CHECK(noAttack());
    r.cmdPerf(PerfId::HoldLower, 0);  // Hold ends: 55 leaves the list, the voice goes to 60
    r.render(1);
    CHECK(r.gated() == std::vector<int>{0});
    CHECK(r.eng->voices[0].kn == 24);
    CHECK(noAttack());
    r.cmdPerf(PerfId::HoldLower, 1);
    r.keyOff(60);
    r.seconds(1.5);
    CHECK(r.gated() == std::vector<int>{0});  // held after every key is up
    CHECK(r.eng->voices[0].kn == 24);
    r.key(67);  // the first key-down after all keys are up replaces the list, with a gate-on
    r.render(1);
    CHECK(r.gated() == std::vector<int>{0});
    CHECK(r.eng->voices[0].kn == 31);
    CHECK(r.eng->voices[0].env[1].stage == Env::Attack);
    r.seconds(1.5);
    r.key(62);  // lower: it takes over, legato
    r.render(1);
    CHECK(r.gated() == std::vector<int>{0});
    CHECK(r.eng->voices[0].kn == 26);
    CHECK(noAttack());
    r.cmdPerf(PerfId::HoldLower, 0);  // both keys are down: nothing changes
    r.render(1);
    CHECK(r.gated() == std::vector<int>{0});
    CHECK(r.eng->voices[0].kn == 26);
    CHECK(noAttack());
    r.keyOff(62);
    r.render(1);
    CHECK(r.gated() == std::vector<int>{0});
    CHECK(r.eng->voices[0].kn == 31);
    CHECK(noAttack());
    r.keyOff(67);
    r.render(1);
    CHECK(r.gated().empty());
  }
}

TEST_CASE("AC-A3.1 Hold and the hold pedal", "[assign][A3]") {
  // WHOLE, POLY 1, HOLD LOWER.
  Rig r(48000.0);
  r.cmdPerf(PerfId::HoldLower, 1);
  for (int n : {60, 64, 67}) r.key(n);
  settle(r);
  for (int n : {67, 64, 60}) r.keyOff(n);  // released in reverse order
  settle(r);
  CHECK(r.gated() == std::vector<int>{0, 1, 2});  // the chord sustains
  // never-used voices first, then the sustained voices in the order their keys went up
  const int expect[9] = {3, 4, 5, 6, 7, 2, 1, 0, 3};
  for (int i = 0; i < 9; ++i) {
    const int n = 72 + i;
    r.key(n);
    settle(r);
    CHECK(voiceOfNote(r, n) == expect[i]);
    r.keyOff(n);
    settle(r);
  }
  CHECK(r.gated().size() == 8);
  r.cmdPerf(PerfId::HoldLower, 0);
  settle(r);
  CHECK(r.gated().empty());  // hold off releases voices whose key is up
  // Pedal down, chord, HOLD UPPER on, pedal up: the HOLD settings turn off and the voices release.
  Command ped;
  ped.type = CmdType::PedalSource;
  ped.c = 1;
  r.cmd(ped);
  for (int n : {60, 64}) r.key(n);
  for (int n : {60, 64}) r.keyOff(n);
  r.cmdPerf(PerfId::HoldUpper, 1);
  settle(r);
  CHECK(r.gated().size() == 2);
  ped.c = 0;
  r.cmd(ped);
  settle(r);
  CHECK(r.core->model.perf.holdUpper == 0);
  CHECK(r.core->model.perf.holdLower == 0);
  CHECK(r.gated().empty());
  // Space and CC64 both down, Space released: still down; CC64 = 0: up.
  ped.c = 1;
  r.cmd(ped);
  r.midi({0xB0, 64, 127});
  r.key(60);
  r.keyOff(60);
  ped.c = 0;
  r.cmd(ped);
  settle(r);
  CHECK(r.core->assigner.pedalDown());
  CHECK(r.gated().size() == 1);
  r.midi({0xB0, 64, 0});
  settle(r);
  CHECK(!r.core->assigner.pedalDown());
  CHECK(r.gated().empty());

  // SPLIT: HOLD LOWER holds only the Lower pool, the pedal only the Lower pool.
  Rig s(48000.0);
  s.cmdPerf(PerfId::KeyMode, KM_SPLIT);
  s.cmdPerf(PerfId::HoldLower, 1);
  s.key(48);
  s.key(72);
  s.keyOff(48);
  s.keyOff(72);
  settle(s);
  CHECK(s.gated() == std::vector<int>{4});
  s.cmdPerf(PerfId::HoldLower, 0);
  settle(s);
  CHECK(s.gated().empty());
  ped.c = 1;
  s.cmd(ped);
  s.key(48);
  s.key(72);
  s.keyOff(48);
  s.keyOff(72);
  settle(s);
  CHECK(s.gated() == std::vector<int>{4});
  s.cmdPerf(PerfId::HoldUpper, 1);
  s.cmdPerf(PerfId::HoldLower, 1);
  ped.c = 0;
  s.cmd(ped);
  settle(s);
  CHECK(s.core->model.perf.holdLower == 0);  // the pedal controls the Lower pool only
  CHECK(s.core->model.perf.holdUpper == 1);
  CHECK(s.gated().empty());
}

TEST_CASE("AC-A3.2 UNISON under Hold with a full list", "[assign][A3]") {
  // Voice by voice: the key number of a voice whose gate is on, -1 for a silent voice.
  auto play = [](Rig& x, int from, int to) {
    std::vector<int> k;
    for (int v = from; v < to; ++v) k.push_back(x.eng->voices[v].gate ? x.eng->voices[v].kn : -1);
    return k;
  };
  // Voices in their attack stage: those that retriggered.
  auto attacks = [](Rig& x, int from, int to) {
    std::vector<int> a;
    for (int v = from; v < to; ++v)
      if (x.eng->voices[v].gate && x.eng->voices[v].env[1].stage == Env::Attack) a.push_back(v);
    return a;
  };
  Rig h(48000.0);
  h.cmdPerf(PerfId::Assign, AM_UNISON);
  h.setB(B_ENV2_A, 128);  // a 355 ms attack and sustain 0.5 make a retrigger visible
  h.setB(B_ENV2_S, 128);
  h.cmdPerf(PerfId::HoldLower, 1);
  for (int n : {60, 62, 64, 65, 67, 69, 71, 72}) h.key(n);
  settle(h);
  // 1. AC-A2.3's layout: g = 8, voice i plays group i; groups taken 0, 1, 3, 2, 7, 6, 5, 4.
  const std::vector<int> full = {24, 26, 29, 28, 36, 35, 33, 31};
  CHECK(play(h, 0, 8) == full);
  // 2. Every list key is down: a new key waits.
  h.key(74);
  settle(h);
  CHECK(play(h, 0, 8) == full);
  CHECK(voiceOfNote(h, 74) == -1);
  // 3. A list key goes up: the waiting key takes its group at once; only that voice retriggers.
  h.seconds(1.0);
  const double lvl = h.eng->voices[1].env[1].e;
  h.keyOff(62);
  h.render(1);
  CHECK(play(h, 0, 8) == std::vector<int>{24, 38, 29, 28, 36, 35, 33, 31});
  CHECK(attacks(h, 0, 8) == std::vector<int>{1});
  CHECK(h.eng->voices[1].env[1].e == Catch::Approx(lvl).margin(1e-2));  // from its current level
  // 4. Held keys going up change nothing.
  h.seconds(1.0);
  h.keyOff(67);
  h.keyOff(65);
  settle(h);
  CHECK(play(h, 0, 8) == std::vector<int>{24, 38, 29, 28, 36, 35, 33, 31});
  CHECK(h.gated().size() == 8);
  CHECK(attacks(h, 0, 8).empty());
  // 5. A new key takes the group of the key that went up longest ago: 67's (voice 8).
  h.seconds(1.0);
  h.key(76);
  h.render(1);
  CHECK(play(h, 0, 8) == std::vector<int>{24, 38, 29, 28, 36, 35, 33, 40});
  CHECK(attacks(h, 0, 8) == std::vector<int>{7});
  // 6. The next takes 65's (voice 3).
  h.seconds(1.0);
  h.key(77);
  h.render(1);
  CHECK(play(h, 0, 8) == std::vector<int>{24, 38, 41, 28, 36, 35, 33, 40});
  CHECK(attacks(h, 0, 8) == std::vector<int>{2});
  // 7. Every list key is down again: the next key waits.
  h.key(78);
  settle(h);
  CHECK(play(h, 0, 8) == std::vector<int>{24, 38, 41, 28, 36, 35, 33, 40});
  CHECK(voiceOfNote(h, 78) == -1);
  // 8. All keys up: the held list sounds on. The waiting 78 goes up first; were it still waiting
  // when 60 goes up, it would take 60's group.
  for (int n : {78, 60, 64, 69, 71, 72, 74, 76, 77}) h.keyOff(n);
  settle(h);
  CHECK(play(h, 0, 8) == std::vector<int>{24, 38, 41, 28, 36, 35, 33, 40});
  CHECK(h.gated().size() == 8);
  // 9. The first key-down after all keys are up replaces the list: all voices gate on.
  h.seconds(1.0);
  h.key(79);
  h.render(1);
  CHECK(play(h, 0, 8) == std::vector<int>(8, 43));
  CHECK(attacks(h, 0, 8) == std::vector<int>{0, 1, 2, 3, 4, 5, 6, 7});
  // A held key pressed again while another list key is down is set down again in its own place:
  // only its own group retriggers, even with a full list where 60 went up longer ago; its key-up
  // then counts, so the next key-down after all keys are up replaces the list.
  Rig d(48000.0);
  d.cmdPerf(PerfId::Assign, AM_UNISON);
  d.setB(B_ENV2_A, 128);
  d.setB(B_ENV2_S, 128);
  d.cmdPerf(PerfId::HoldLower, 1);
  for (int n : {60, 62, 64, 65, 67, 69, 71, 72}) d.key(n);
  d.seconds(1.0);
  d.keyOff(60);
  d.keyOff(62);
  d.key(62);
  d.render(1);
  CHECK(play(d, 0, 8) == std::vector<int>{24, 26, 29, 28, 36, 35, 33, 31});
  CHECK(attacks(d, 0, 8) == std::vector<int>{1});
  for (int n : {62, 64, 65, 67, 69, 71, 72}) d.keyOff(n);
  settle(d);
  CHECK(d.gated().size() == 8);
  d.key(79);
  settle(d);
  CHECK(play(d, 0, 8) == std::vector<int>(8, 43));
  // UNISON: 60 and 64 held, 60 released and pressed again. 60 keeps its one entry, so g stays 2:
  // 60's voices retrigger and 64's sound on; a second entry would make g = 4 and silence voices.
  Rig u(48000.0);
  u.cmdPerf(PerfId::Assign, AM_UNISON);
  u.setB(B_ENV2_A, 128);
  u.setB(B_ENV2_S, 128);
  u.cmdPerf(PerfId::HoldLower, 1);
  u.key(60);
  u.key(64);
  settle(u);
  u.seconds(1.0);
  CHECK(play(u, 0, 8) == std::vector<int>{24, 28, 24, 28, 24, 28, 24, 28});
  u.keyOff(60);
  settle(u);
  u.seconds(1.0);
  CHECK(play(u, 0, 8) == std::vector<int>{24, 28, 24, 28, 24, 28, 24, 28});
  CHECK(attacks(u, 0, 8).empty());
  u.key(60);
  u.render(1);
  CHECK(play(u, 0, 8) == std::vector<int>{24, 28, 24, 28, 24, 28, 24, 28});
  CHECK(attacks(u, 0, 8) == std::vector<int>{0, 2, 4, 6});
  // The list still has two keys: 67 is the third, g = 4, and group 3 has no key.
  u.seconds(1.0);
  u.key(67);
  settle(u);
  CHECK(play(u, 0, 8) == std::vector<int>{24, 28, -1, 31, 24, 28, -1, 31});
  // SOLO: 60 and 64 held, 64 released and pressed again: the voice plays as before, without a
  // gate-on, and no second entry is left behind when Hold ends.
  Rig o(48000.0);
  o.cmdPerf(PerfId::Assign, AM_SOLO);
  o.setB(B_ENV2_A, 128);
  o.setB(B_ENV2_S, 128);
  o.cmdPerf(PerfId::HoldLower, 1);
  o.key(60);
  o.seconds(1.5);
  o.key(64);
  o.render(1);
  CHECK(o.gated() == std::vector<int>{0});
  CHECK(o.eng->voices[0].kn == 24);  // 60 is the lower key and sounds first
  o.keyOff(64);
  o.render(1);
  o.seconds(1.5);
  CHECK(o.gated() == std::vector<int>{0});
  CHECK(o.eng->voices[0].kn == 24);
  o.key(64);
  o.render(1);
  CHECK(o.gated() == std::vector<int>{0});
  CHECK(o.eng->voices[0].kn == 24);
  CHECK(o.eng->voices[0].env[1].stage != Env::Attack);
  o.cmdPerf(PerfId::HoldLower, 0);
  o.keyOff(64);
  o.keyOff(60);
  o.render(1);
  CHECK(o.gated().empty());
}

TEST_CASE("AC-A4.1 arpeggio orders", "[assign][A4]") {
  auto run = [](int mode, int range, int n) {
    Rig r(48000.0);
    arpOn(r, mode, range);
    r.key(60);
    r.key(64);
    r.key(67);
    return steps(r, n);
  };
  // The three keys arrive at one boundary: the first step plays when the list is already C-E-G.
  CHECK(run(ARP_UP, 2, 12) == std::vector<int>{60, 64, 67, 72, 76, 79, 60, 64, 67, 72, 76, 79});
  CHECK(run(ARP_DOWN, 2, 6) == std::vector<int>{79, 76, 72, 67, 64, 60});
  CHECK(run(ARP_UD, 1, 8) == std::vector<int>{60, 64, 67, 64, 60, 64, 67, 64});
  // RANDOM, range 2: index and octave from the arpeggio generator, two draws per step.
  {
    auto got = run(ARP_RANDOM, 2, 10);
    fm::XorShift32 g;
    g.seed(k::kSeedArp);
    const int notes[3] = {60, 64, 67};
    std::vector<int> want;
    for (int i = 0; i < 10; ++i) {
      const int idx = static_cast<int>((g.uniform() + 1.0) / 2.0 * 3);
      const int oct = static_cast<int>((g.uniform() + 1.0) / 2.0 * 2);
      want.push_back(notes[idx] + 12 * oct);
    }
    CHECK(got == want);
  }
  // List 84, 91, range 3: no transposed note above the top key, MIDI 96 (FW 1628). UP starts over
  // at 103, DOWN skips 115, 108 and 103, RANDOM draws again.
  {
    auto top = [](int mode, int range, int n, std::initializer_list<int> keys) {
      Rig r(48000.0);
      arpOn(r, mode, range);
      for (int key : keys) r.key(key);
      return steps(r, n);
    };
    CHECK(top(ARP_UP, 3, 9, {84, 91}) == std::vector<int>{84, 91, 96, 84, 91, 96, 84, 91, 96});
    CHECK(top(ARP_DOWN, 3, 9, {84, 91}) == std::vector<int>{96, 91, 84, 96, 91, 84, 96, 91, 84});
    const auto rnd = top(ARP_RANDOM, 3, 60, {84, 91});
    REQUIRE(rnd.size() == 60);
    for (int note : rnd) CHECK((note == 84 || note == 91 || note == 96));
    for (int note : {84, 91, 96}) CHECK(std::count(rnd.begin(), rnd.end(), note) > 0);
    // U&D turns at the top key: 96 is the top of the run.
    CHECK(top(ARP_UD, 3, 8, {84, 91}) == std::vector<int>{84, 91, 96, 91, 84, 91, 96, 91});
    // Range 1: a list note above MIDI 96 (octave 0) plays unchanged.
    CHECK(top(ARP_UP, 1, 4, {100, 103}) == std::vector<int>{100, 103, 100, 103});
    CHECK(top(ARP_DOWN, 1, 4, {100, 103}) == std::vector<int>{103, 100, 103, 100});
  }
  // A 9-key list: 8 slots in WHOLE; the 9th key waits and joins when a key is released, in the
  // released key's slot.
  {
    Rig r(48000.0);
    arpOn(r, ARP_UP, 1);
    for (int n = 60; n < 69; ++n) r.key(n);
    settle(r);
    CHECK(r.core->assigner.arpListLength() == 8);
    for (int i = 0; i < 8; ++i) CHECK(r.core->assigner.arpListNote(i) == 60 + i);
    r.render(4800);  // past the chord-settle window
    r.keyOff(61);
    settle(r);
    CHECK(r.core->assigner.arpListLength() == 8);
    CHECK(r.core->assigner.arpListNote(1) == 68);
    r.keyOff(68);
    settle(r);
    CHECK(r.core->assigner.arpListLength() == 7);
  }
  // Releasing 64 and adding 62: 62 takes 64's place.
  {
    Rig r(48000.0);
    arpOn(r, ARP_UP, 1);
    for (int n : {60, 64, 67}) r.key(n);
    settle(r);
    r.render(4800);
    r.keyOff(64);
    settle(r);
    r.key(62);
    settle(r);
    REQUIRE(r.core->assigner.arpListLength() == 3);
    CHECK(r.core->assigner.arpListNote(0) == 60);
    CHECK(r.core->assigner.arpListNote(1) == 62);
    CHECK(r.core->assigner.arpListNote(2) == 67);
    const auto got = steps(r, 6);
    REQUIRE(got.size() == 6);
    CHECK(isRotationOf(got, {60, 62, 67}));
  }
  // SPLIT: 4 slots in the Lower pool; the 5th key waits.
  {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    arpOn(r, ARP_UP, 1);
    for (int n : {40, 42, 44, 46, 48}) r.key(n);
    settle(r);
    CHECK(r.core->assigner.arpListLength() == 4);
    for (int i = 0; i < 4; ++i) CHECK(r.core->assigner.arpListNote(i) == 40 + 2 * i);
    r.render(4800);
    r.keyOff(44);
    settle(r);
    CHECK(r.core->assigner.arpListLength() == 4);
    CHECK(r.core->assigner.arpListNote(2) == 48);
  }
  // 60, 64, 67 pressed within 2 ms in the order 67, 60, 64: the chord settles into pitch order.
  {
    Rig r(48000.0);
    arpOn(r, ARP_UP, 1);
    r.key(67);
    r.render(k::kControlStep);
    r.key(60);
    r.render(k::kControlStep);
    r.key(64);
    settle(r);
    REQUIRE(r.core->assigner.arpListLength() == 3);
    CHECK(r.core->assigner.arpListNote(0) == 60);
    CHECK(r.core->assigner.arpListNote(1) == 64);
    CHECK(r.core->assigner.arpListNote(2) == 67);
    CHECK(isRotationOf(steps(r, 6), {60, 64, 67}));
  }
  // The same keys played 2 s apart: the order played.
  {
    Rig r(48000.0);
    arpOn(r, ARP_UP, 1);
    for (int n : {67, 60, 64}) {
      r.key(n);
      r.render(96000);
    }
    REQUIRE(r.core->assigner.arpListLength() == 3);
    CHECK(r.core->assigner.arpListNote(0) == 67);
    CHECK(r.core->assigner.arpListNote(1) == 60);
    CHECK(r.core->assigner.arpListNote(2) == 64);
    CHECK(isRotationOf(steps(r, 6), {67, 60, 64}));
  }
}

TEST_CASE("AC-A4.2 arpeggio clocks", "[assign][A4]") {
  // INT: rates; each step gates the next voice (8, 7, ... 1, 8 in WHOLE) and the previous
  // voice's gate goes off at the same control step, so a gate lasts one whole step.
  const int rates[3] = {0, 128, 255};
  const double sps[3] = {1.0, 4.50, 20.0};
  for (int i = 0; i < 3; ++i) {
    Rig r(48000.0);
    arpOn(r, ARP_UP, 1);
    r.cmdPerf(PerfId::ArpRate, rates[i]);
    r.key(60);
    // control-step indices of each step, the voices gated right after it, and per voice the
    // control steps of its gate-on and gate-off
    std::vector<long> ons;
    std::vector<std::vector<int>> gatedAt;
    std::vector<std::pair<long, long>> gates;  // (on, off) of each completed gate
    long onAt[8];
    for (long& v : onAt) v = -1;
    uint64_t seen = r.core->assigner.arpStepsPlayed();
    const long nSteps = static_cast<long>((10.5 / sps[i]) * r.fs / k::kControlStep);
    for (long s = 0; s < nSteps; ++s) {
      r.render(k::kControlStep);
      if (r.core->assigner.arpStepsPlayed() != seen) {
        seen = r.core->assigner.arpStepsPlayed();
        ons.push_back(s);
        gatedAt.push_back(r.gated());
      }
      for (int v = 0; v < 8; ++v) {
        const bool on = r.eng->voices[v].gate;
        if (on && onAt[v] < 0) onAt[v] = s;
        if (!on && onAt[v] >= 0) {
          gates.emplace_back(onAt[v], s);
          onAt[v] = -1;
        }
      }
    }
    REQUIRE(ons.size() >= 10);
    const double dt = k::kControlStep / r.fs;
    const double got = (ons.size() - 1) / ((ons.back() - ons.front()) * dt);
    INFO("rate " << rates[i] << " steps/s " << got);
    CHECK(got == Catch::Approx(sps[i]).epsilon(0.02));
    // the voices in turn from the highest down, wrapping; only the step's voice is gated
    for (size_t j = 0; j < gatedAt.size(); ++j) {
      INFO("step " << j);
      CHECK(gatedAt[j] == std::vector<int>{7 - static_cast<int>(j % 8)});
    }
    // every gate lasts one whole step, within one control step
    const double whole = 1.0 / std::pow(k::kArpRateRatio, rates[i] / 255.0) / dt;
    REQUIRE(gates.size() >= ons.size() - 1);
    for (const auto& g : gates) CHECK(std::fabs((g.second - g.first) - whole) <= 1.0 + 1e-9);
  }
  // INT runs freely (FW 1172), rate 128. A key plays until a tick; `release` fires `relAt`
  // periods after that tick and a new key goes down `pressAt` periods after it. Returns the
  // control steps from the tick and from the press to the first step after the press.
  struct FreeRun {
    double period, fromTick, fromPress;
  };
  auto freeRun = [](double relAt, double pressAt, const std::function<void(Rig&)>& release) {
    Rig r(48000.0);
    arpOn(r, ARP_UP, 1);
    r.cmdPerf(PerfId::ArpRate, 128);
    r.key(60);
    const double dt = k::kControlStep / r.fs;
    const double period = 1.0 / std::pow(k::kArpRateRatio, 128 / 255.0) / dt;  // control steps
    auto now = [&] { return static_cast<long>(r.eng->sampleCounter() / k::kControlStep); };
    uint64_t seen = r.core->assigner.arpStepsPlayed();
    long tick = -1;
    for (long g = 0; tick < 0 && g < 10 * static_cast<long>(period); ++g) {
      r.render(k::kControlStep);
      if (r.core->assigner.arpStepsPlayed() != seen) tick = now();
    }
    REQUIRE(tick >= 0);
    seen = r.core->assigner.arpStepsPlayed();
    const long rel = tick + std::max(1L, std::lround(relAt * period));
    const long press = tick + std::lround(pressAt * period);
    while (now() < rel) r.render(k::kControlStep);
    release(r);
    r.toBoundary();
    while (now() < press) r.render(k::kControlStep);
    CHECK(r.core->assigner.arpStepsPlayed() == seen);  // nothing plays with an empty list
    CHECK(r.gated().empty());
    r.key(64);
    long first = -1;
    for (long g = 0; first < 0 && g < 3 * static_cast<long>(period); ++g) {
      r.render(k::kControlStep);
      if (r.core->assigner.arpStepsPlayed() != seen) first = now();
    }
    REQUIRE(first >= 0);
    INFO("period " << period << " tick " << tick << " press " << press << " first " << first);
    return FreeRun{period, static_cast<double>(first - tick), static_cast<double>(first - press)};
  };
  auto keyUp = [](Rig& r) { r.keyOff(60); };
  {
    // Released right after a tick, pressed 0.37 periods after it: the first step comes 0.63
    // periods after the press, one period after the tick.
    const FreeRun f = freeRun(0.0, 0.37, keyUp);
    CHECK(std::fabs(f.fromPress - 0.63 * f.period) <= 1.0);
    CHECK(std::fabs(f.fromTick - f.period) <= 1.0);
  }
  {
    // Released off the grid (0.25 periods after a tick), pressed half a period after the
    // release: the same grid continues, one period after the tick (0.25 periods after the press).
    const FreeRun f = freeRun(0.25, 0.75, keyUp);
    CHECK(std::fabs(f.fromTick - f.period) <= 1.0);
    CHECK(std::fabs(f.fromPress - 0.25 * f.period) <= 1.0);
  }
  // The list emptied by CC123 or an assign-mode change: the clock keeps running too.
  for (int how = 0; how < 2; ++how) {
    INFO("how " << how);
    const FreeRun f = freeRun(0.25, 0.75, [how](Rig& r) {
      if (how == 0) r.midi({0xB0, 123, 0});
      else r.cmdPerf(PerfId::Assign, AM_POLY1);
      r.keyOff(60);
    });
    CHECK(std::fabs(f.fromTick - f.period) <= 1.0);
  }
  // EXT with divisions 12, 8, 6.
  for (int div : {12, 8, 6}) {
    Rig r(48000.0);
    r.core->model.settings.extClockDiv = div;
    arpOn(r, ARP_UP, 1);
    r.cmdPerf(PerfId::ArpClock, 1);
    r.key(60);
    r.key(64);
    settle(r);
    CHECK(r.core->assigner.arpStepsPlayed() == 0);  // nothing without clock
    std::vector<int> stepAt;
    uint64_t seen = 0;
    for (int clk = 0; clk < 3 * div + 1; ++clk) {
      r.midi({0xF8});
      if (r.core->assigner.arpStepsPlayed() != seen) {
        seen = r.core->assigner.arpStepsPlayed();
        stepAt.push_back(clk);
      }
      // the step's voice stays gated until the next step's F8 gates the next voice
      INFO("div " << div << " F8 " << clk);
      CHECK(r.gated() == std::vector<int>{7 - static_cast<int>((seen - 1) % 8)});
    }
    CHECK(stepAt == std::vector<int>{0, div, 2 * div, 3 * div});
    // After FA, the next F8 steps.
    r.midi({0xFA});
    r.midi({0xF8});
    CHECK(r.core->assigner.arpStepsPlayed() == seen + 1);
    // Releasing all keys gates the step off at once.
    CHECK(!r.gated().empty());
    r.keyOff(60);
    r.keyOff(64);
    r.render(1);
    CHECK(r.gated().empty());
  }
  SECTION("the voice turn starts again at the highest voice (R-A4)") {
    const std::pair<const char*, std::function<void(Rig&)>> restarts[] = {
        {"all keys released", [](Rig& r) { r.keyOff(60); }},
        {"assign-mode change", [](Rig& r) { r.cmdPerf(PerfId::Assign, AM_POLY1); }},
        {"arpeggio turned off and on",
         [](Rig& r) {
           r.cmdPerf(PerfId::ArpMode, ARP_OFF);
           settle(r);
           r.cmdPerf(PerfId::ArpMode, ARP_UP);
         }},
        // Back to WHOLE, so that the same pool plays before and after.
        {"key mode WHOLE, SPLIT, WHOLE",
         [](Rig& r) {
           r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
           settle(r);
           r.cmdPerf(PerfId::KeyMode, KM_WHOLE);
         }},
        {"CC123", [](Rig& r) { r.midi({0xB0, 123, 0}); }},
    };
    for (const auto& [name, restart] : restarts) {
      INFO(name);
      Rig r(48000.0);
      arpOn(r, ARP_UP, 1);
      r.key(60);
      // Voices 8, 7, 6: a turn that went on would play voice 5 next.
      for (int v : {7, 6, 5}) {
        REQUIRE(steps(r, 1).size() == 1);
        REQUIRE(r.gated() == std::vector<int>{v});
      }
      restart(r);
      settle(r);
      CHECK(r.core->assigner.arpListLength() == 0);
      CHECK(r.gated().empty());
      r.key(64);  // a new key-down: key 60 is up, or stale (F-8)
      for (int v : {7, 6}) {
        CHECK(steps(r, 1) == std::vector<int>{64});
        CHECK(r.gated() == std::vector<int>{v});
      }
    }
  }
}

TEST_CASE("AC-A4.3 arpeggio pools and hold", "[assign][A4]") {
  SECTION("SPLIT: only Lower keys arpeggiate") {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    arpOn(r, ARP_UP, 1);
    r.key(48);  // Lower: arpeggiates
    r.key(72);  // Upper: plays normally
    settle(r);
    CHECK(r.core->assigner.arpListLength() == 1);
    CHECK(voiceOfNote(r, 72, 0, 4) == 3);  // POLY 2: the Upper pool's highest voice
    for (int i = 0; i < 20; ++i) {
      r.render(k::kControlStep * 10);
      CHECK(r.eng->voices[3].gate);  // the Upper key keeps sounding
      for (int v = 0; v < 3; ++v) CHECK(!r.eng->voices[v].gate);
    }
  }
  // DUAL: each step gates voice v and voice v + 4, v = 4, 3, 2, 1, 4 ...
  SECTION("DUAL: each step gates a voice of both pools") {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_DUAL);
    arpOn(r, ARP_UP, 1);
    r.key(60);
    r.key(64);
    uint64_t seen = r.core->assigner.arpStepsPlayed();
    int n = 0;
    for (long guard = 0; n < 9 && guard < 100000; ++guard) {
      r.render(k::kControlStep);
      if (r.core->assigner.arpStepsPlayed() == seen) continue;
      seen = r.core->assigner.arpStepsPlayed();
      const int v = 3 - n % 4;
      INFO("step " << n);
      REQUIRE(r.gated() == std::vector<int>{v, v + 4});
      CHECK(r.eng->voices[v].kn == r.core->assigner.lastArpKn());
      CHECK(r.eng->voices[v + 4].kn == r.core->assigner.lastArpKn());
      ++n;
    }
    CHECK(n == 9);
  }
  SECTION("POLY 2 under Hold: a new key replaces one held note") {
    Rig r(48000.0);
    r.cmdPerf(PerfId::KeyMode, KM_SPLIT);
    arpOn(r, ARP_UP, 1);
    r.cmdPerf(PerfId::HoldLower, 1);
    r.key(48);
    r.key(52);
    settle(r);
    r.keyOff(48);
    r.keyOff(52);
    auto s = steps(r, 4);
    CHECK(s.size() == 4);
    CHECK(r.core->assigner.arpListLength() == 2);  // keeps running after the keys are up
    // A new key replaces the first note of the held pattern; the others keep playing.
    r.key(55);
    settle(r);
    REQUIRE(r.core->assigner.arpListLength() == 2);
    CHECK(r.core->assigner.arpListNote(0) == 55);
    CHECK(r.core->assigner.arpListNote(1) == 52);
    CHECK(isRotationOf(steps(r, 4), {55, 52}));
    // A second key replaces the next held note.
    r.render(4800);
    r.key(57);
    settle(r);
    REQUIRE(r.core->assigner.arpListLength() == 2);
    CHECK(r.core->assigner.arpListNote(0) == 55);
    CHECK(r.core->assigner.arpListNote(1) == 57);
    // Hold off: the slots whose keys are up are emptied.
    r.keyOff(55);
    r.cmdPerf(PerfId::HoldLower, 0);
    settle(r);
    REQUIRE(r.core->assigner.arpListLength() == 1);
    CHECK(r.core->assigner.arpListNote(0) == 57);
  }

  // UNISON and SOLO under Hold: the list follows R-A3's rules for the voice lists (D-130).
  using Notes = std::vector<int>;
  struct Setup {
    const char* name;
    int assign, keyMode;
    Notes keys;  // fills every slot; not in pitch order, so the order played is the key-down order
  };
  const Setup setups[] = {
      {"UNISON, SPLIT", AM_UNISON, KM_SPLIT, {52, 48, 55, 50}},
      {"UNISON, DUAL", AM_UNISON, KM_DUAL, {52, 48, 55, 50}},
      {"UNISON, WHOLE", AM_UNISON, KM_WHOLE, {52, 48, 55, 50, 57, 45, 53, 47}},
      {"SOLO, SPLIT", AM_SOLO, KM_SPLIT, {52, 48, 55, 50}},
      {"SOLO, DUAL", AM_SOLO, KM_DUAL, {52, 48, 55, 50}},
      {"SOLO, WHOLE", AM_SOLO, KM_WHOLE, {52, 48, 55, 50, 57, 45, 53, 47}},
  };
  // Arpeggio UP over one octave with Hold on and the first n keys down.
  auto start = [](Rig& r, const Setup& u, size_t n) {
    r.cmdPerf(PerfId::KeyMode, u.keyMode);
    arpOn(r, ARP_UP, 1);
    r.cmdPerf(PerfId::Assign, u.assign);
    r.cmdPerf(PerfId::HoldLower, 1);
    for (size_t i = 0; i < n; ++i) r.key(u.keys[i]);
    settle(r);
  };
  auto list = [](Rig& r) {
    Notes l;
    for (int i = 0; i < r.core->assigner.arpListLength(); ++i) l.push_back(r.core->assigner.arpListNote(i));
    return l;
  };
  // Two cycles as played are the list in its order, each note once per cycle.
  auto plays = [](Rig& r, const Notes& want) {
    return isRotationOf(steps(r, 2 * static_cast<int>(want.size())), want);
  };

  for (const Setup& u : setups) {
    const size_t N = u.keys.size();
    DYNAMIC_SECTION(u.name << " under Hold: a list key pressed again keeps its one place") {
      Rig r(48000.0);
      r.core->model.settings.velocityToVca = true;
      start(r, u, 3);
      const Notes want(u.keys.begin(), u.keys.begin() + 3);
      REQUIRE(list(r) == want);
      r.keyOff(want[0]);
      settle(r);
      REQUIRE(steps(r, 3).size() == 3);
      while (r.core->assigner.lastArpKn() != want[0] - 36) steps(r, 1);
      r.key(want[0], 20);  // pressed again while its own step plays, softer
      settle(r);
      CHECK(list(r) == want);  // no second entry
      // The cycle goes on where it was: the second note is next, and no note comes twice.
      CHECK(steps(r, 6) == Notes{want[1], want[2], want[0], want[1], want[2], want[0]});
      // The step of the key pressed again has its new velocity; the others keep theirs.
      REQUIRE(!r.gated().empty());
      CHECK(r.eng->voices[r.gated()[0]].vel == Catch::Approx(Engine::velocityGain(20, true)));
      steps(r, 1);
      REQUIRE(!r.gated().empty());
      CHECK(r.eng->voices[r.gated()[0]].vel == Catch::Approx(Engine::velocityGain(100, true)));
      // Its key is down again: the end of Hold leaves it in its place, and no copy of it.
      r.cmdPerf(PerfId::HoldLower, 0);
      settle(r);
      CHECK(list(r) == want);
      r.keyOff(want[0]);
      settle(r);
      CHECK(list(r) == Notes{want[1], want[2]});
      CHECK(plays(r, {want[1], want[2]}));
    }
    DYNAMIC_SECTION(u.name << " under Hold, full list: a list key pressed again takes its own place") {
      Rig r(48000.0);
      start(r, u, N);
      REQUIRE(list(r) == u.keys);
      r.keyOff(u.keys[0]);  // went up longest ago, but the key pressed again is keys[1]
      settle(r);
      r.keyOff(u.keys[1]);
      settle(r);
      r.key(u.keys[1]);
      settle(r);
      CHECK(list(r) == u.keys);
      CHECK(plays(r, u.keys));
      // keys[1] is down in its own place, not waiting: only keys[0] leaves with Hold.
      r.cmdPerf(PerfId::HoldLower, 0);
      settle(r);
      const Notes left(u.keys.begin() + 1, u.keys.end());
      CHECK(list(r) == left);
      CHECK(plays(r, left));
    }
    DYNAMIC_SECTION(u.name << " under Hold, full list: a new key takes the place that went up longest ago") {
      Rig r(48000.0);
      start(r, u, N);
      REQUIRE(list(r) == u.keys);
      r.keyOff(u.keys[2]);
      settle(r);
      r.keyOff(u.keys[0]);
      settle(r);
      CHECK(list(r) == u.keys);
      while (r.core->assigner.lastArpKn() != u.keys[1] - 36) steps(r, 1);
      Notes want = u.keys;
      r.key(58);  // keys[2] went up first
      settle(r);
      want[2] = 58;
      CHECK(list(r) == want);
      CHECK(steps(r, 1) == Notes{58});  // the cycle goes on: the third place is next
      CHECK(plays(r, want));
      r.key(56);  // then keys[0]
      settle(r);
      want[0] = 56;
      CHECK(list(r) == want);
      CHECK(plays(r, want));
      // A key that lost its place is a new key: it takes the next place that goes up.
      r.keyOff(u.keys[3]);
      settle(r);
      r.key(u.keys[0]);
      settle(r);
      want[3] = u.keys[0];
      CHECK(list(r) == want);
      CHECK(plays(r, want));
    }
    DYNAMIC_SECTION(u.name << " under Hold, full list: keys wait only while every list key is down") {
      Rig r(48000.0);
      start(r, u, N);
      for (int n : {58, 56, 54}) r.key(n);
      settle(r);
      CHECK(list(r) == u.keys);  // every list key is down: they wait
      CHECK(plays(r, u.keys));
      r.keyOff(54);  // a waiting key's key-up only removes it
      settle(r);
      Notes want = u.keys;
      r.keyOff(u.keys[2]);  // the lowest waiting key takes the place at once
      settle(r);
      want[2] = 56;
      CHECK(list(r) == want);
      CHECK(plays(r, want));
      r.keyOff(u.keys[0]);
      settle(r);
      want[0] = 58;
      CHECK(list(r) == want);
      CHECK(plays(r, want));
      r.keyOff(u.keys[1]);  // nothing waits any more: the note is held
      settle(r);
      CHECK(list(r) == want);
      CHECK(plays(r, want));
    }
    DYNAMIC_SECTION(u.name << " under Hold: the first key after all keys are up replaces the list") {
      Rig r(48000.0);
      start(r, u, N);
      for (int n : u.keys) r.keyOff(n);
      settle(r);
      CHECK(list(r) == u.keys);
      CHECK(plays(r, u.keys));
      r.key(58);
      settle(r);
      CHECK(list(r) == Notes{58});
      CHECK(plays(r, {58}));
      r.key(56);
      settle(r);
      CHECK(list(r) == Notes{58, 56});
      CHECK(plays(r, {58, 56}));
      // Also when that key is itself in the list.
      r.keyOff(58);
      r.keyOff(56);
      settle(r);
      r.key(56);
      settle(r);
      CHECK(list(r) == Notes{56});
      CHECK(plays(r, {56}));
    }
    DYNAMIC_SECTION(u.name << " under Hold: the end of Hold leaves only the keys that are down") {
      Rig r(48000.0);
      start(r, u, N);
      r.keyOff(u.keys[1]);
      settle(r);
      r.key(58);  // takes keys[1]'s place
      settle(r);
      r.keyOff(u.keys[2]);
      settle(r);
      r.cmdPerf(PerfId::HoldLower, 0);
      settle(r);
      Notes want = u.keys;
      want[1] = 58;
      want.erase(want.begin() + 2);
      CHECK(list(r) == want);
      CHECK(plays(r, want));
    }
  }
}
