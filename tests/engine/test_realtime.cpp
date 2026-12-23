// R-E15 real-time safety: no allocation, lock or log in render()/midi() (AC-E15.2); host block sizes
// (AC-E15.3).
#include <catch_amalgamated.hpp>

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <vector>

#include "panel/controls.h"
#include "panel/panel.h"
#include "src/snapshot.h"
#include "support/rig.h"

namespace vsx8 {
extern std::atomic<long> gTestLockCount;
}

namespace {
std::atomic<bool> gTrack{false};
std::atomic<long> gAllocs{0};
void* track(size_t n) {
  if (gTrack.load(std::memory_order_relaxed)) gAllocs.fetch_add(1);
  void* p = std::malloc(n ? n : 1);
  if (!p) throw std::bad_alloc();
  return p;
}
void untrack(void* p) {
  if (p && gTrack.load(std::memory_order_relaxed)) gAllocs.fetch_add(1);
  std::free(p);
}
}  // namespace

void* operator new(size_t n) { return track(n); }
void* operator new[](size_t n) { return track(n); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return std::malloc(n ? n : 1); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return std::malloc(n ? n : 1); }
void operator delete(void* p) noexcept { untrack(p); }
void operator delete[](void* p) noexcept { untrack(p); }
void operator delete(void* p, size_t) noexcept { untrack(p); }
void operator delete[](void* p, size_t) noexcept { untrack(p); }

using namespace vsx8;
using namespace tst;

namespace {
Command perfCmd(PerfId id, int v) {
  Command c;
  c.type = CmdType::Perf;
  c.a = static_cast<int>(id);
  c.c = v;
  return c;
}
Command mapCmd(CmdType type, int control, int mode = 0) {
  Command c;
  c.type = type;
  c.a = control;
  c.b = mode;
  return c;
}
Command btnCmd(int b) {
  Command c;
  c.type = CmdType::Button;
  c.source = Source::Panel;
  c.a = b;
  return c;
}
}  // namespace

TEST_CASE("AC-E15.2 no allocation, lock or log in render() and midi()", "[engine][E15]") {
  Instrument inst(48000.0, 512);
  float L[512], R[512];
  std::ostringstream sink;
  auto* coutBuf = std::cout.rdbuf(sink.rdbuf());
  auto* cerrBuf = std::cerr.rdbuf(sink.rdbuf());
  long allocs = 0, locks = 0;
  auto rt = [&](auto&& f) {
    const long l0 = gTestLockCount.load();
    gAllocs = 0;
    gTrack = true;
    f();
    gTrack = false;
    allocs += gAllocs.load();
    locks += gTestLockCount.load() - l0;
  };
  const int blocks = static_cast<int>(10.0 * 48000 / 512);
  std::vector<int> freeCcs;
  for (int cc = 1; cc < 120; ++cc)
    if (!isReservedCc(cc) && cc != 74) freeCcs.push_back(cc);
  for (int b = 0; b < blocks; ++b) {
    // commands, prepared outside the real-time calls
    switch (b % 40) {
      case 0: inst.post(perfCmd(PerfId::KeyMode, (b / 40) % 3)); break;
      case 5: inst.post(btnCmd(BTN_TUNE)); break;
      case 9: inst.post(perfCmd(PerfId::Assign, (b / 40) % 4)); break;
      case 13: inst.post(btnCmd(BTN_PATCH1 + (b / 40) % 8)); break;
      case 17: inst.post(btnCmd(BTN_PRESET_A + (b / 40) % 8)); break;
      case 21: inst.post(perfCmd(PerfId::ArpMode, (b / 40) % 5)); break;
      case 25: inst.post(perfCmd(PerfId::HoldLower, (b / 40) % 2)); break;
      default: break;
    }
    // MIDI learn over all 95 controls, one CC each, then mapped CCs pressing and releasing them (R-M3, R-M4)
    if (b < 95) inst.post(mapCmd(CmdType::LearnCc, 1 + b));
    if (b % 100 == 99) inst.post(mapCmd(CmdType::ClearCc, 1 + b % 95));
    if (b > 95 && b % 200 == 0) {  // the learned map loaded again (R-M5), and a new name for it
      auto learned = std::make_unique<Snapshot>();
      inst.snapshot(*learned);
      CHECK(inst.postMapLoad(learned->model.midiMap));
      inst.post(mapCmd(CmdType::NameMap, 0));
    }
    if (b % 50 == 49) inst.post(mapCmd(CmdType::CcMode, CTL_PORTA_MODE, (b / 50) % 3));
    const uint8_t mapped = static_cast<uint8_t>(freeCcs[static_cast<size_t>((b < 95 ? b : b / 2) % 95)]);
    const uint8_t cc2[3] = {0xB0, mapped, static_cast<uint8_t>(b < 95 || b % 2 ? 127 : 0)};
    const uint8_t note = static_cast<uint8_t>(48 + (b * 7) % 30);
    const uint8_t on[3] = {0x90, note, 100}, off[3] = {0x80, static_cast<uint8_t>(48 + ((b - 3) * 7) % 30), 0};
    const uint8_t cc[3] = {0xB0, 74, static_cast<uint8_t>(b % 128)}, pb[3] = {0xE0, 0, static_cast<uint8_t>(b % 128)};
    rt([&] {
      inst.midi(on, 3, 10);
      inst.midi(off, 3, 200);
      inst.midi(cc, 3, 300);
      inst.midi(pb, 3, 400);
      inst.midi(cc2, 3, 450);
      inst.render(L, R, 512);
    });
    Event e;
    while (inst.pollEvent(e)) {
    }
  }
  std::cout.rdbuf(coutBuf);
  std::cerr.rdbuf(cerrBuf);
  auto s = std::make_unique<Snapshot>();
  inst.snapshot(*s);
  CHECK(s->learn.count == 95);
  CHECK(allocs == 0);
  CHECK(locks == 0);
  CHECK(sink.str().empty());
}

TEST_CASE("AC-E15.3 host block sizes", "[engine][E15]") {
  struct Midi {
    uint64_t at;
    uint8_t b[3];
  };
  std::vector<Midi> midi;
  for (int i = 0; i < 40; ++i) {
    const uint64_t t = 1000 + static_cast<uint64_t>(i) * 3301;
    midi.push_back({t, {0x90, static_cast<uint8_t>(48 + (i * 5) % 24), 100}});
    midi.push_back({t + 2111, {0x80, static_cast<uint8_t>(48 + (i * 5) % 24), 0}});
    midi.push_back({t + 777, {0xB0, 74, static_cast<uint8_t>((i * 13) % 128)}});
    midi.push_back({t + 1501, {0xE0, 0, static_cast<uint8_t>((i * 29) % 128)}});
  }
  std::sort(midi.begin(), midi.end(), [](const Midi& a, const Midi& b) { return a.at < b.at; });
  std::vector<Command> cmds;
  auto timed = [&](Command c, uint64_t at) {
    c.at = at;
    cmds.push_back(c);
  };
  timed(perfCmd(PerfId::Assign, AM_UNISON), 30000);
  timed(btnCmd(BTN_TUNE), 41234);
  timed(perfCmd(PerfId::KeyMode, KM_SPLIT), 60001);
  timed(btnCmd(BTN_PRESET_E), 80500);
  timed(perfCmd(PerfId::ArpMode, ARP_UP), 100007);
  timed(perfCmd(PerfId::KeyMode, KM_WHOLE), 120123);
  const size_t total = 150000;
  auto run = [&](int block) {
    Instrument inst(48000.0, 512);
    for (const Command& c : cmds) inst.post(c);
    std::vector<float> out;
    out.reserve(total * 2);
    std::vector<float> L(8192), R(8192);
    size_t pos = 0, mi = 0;
    while (pos < total) {
      const size_t n = std::min<size_t>(static_cast<size_t>(block), total - pos);
      while (mi < midi.size() && midi[mi].at < pos + n) {
        inst.midi(midi[mi].b, 3, static_cast<int>(midi[mi].at - pos));
        ++mi;
      }
      inst.render(L.data(), R.data(), static_cast<int>(n));
      for (size_t i = 0; i < n; ++i) {
        out.push_back(L[i]);
        out.push_back(R[i]);
      }
      pos += n;
      inst.render(L.data(), R.data(), 0);  // 0 renders nothing
    }
    return out;
  };
  const auto ref = run(64);
  double energy = 0.0;
  for (float x : ref) energy += x * x;
  REQUIRE(energy > 0.0);
  for (int block : {1, 7, 513, 8192}) {
    const auto got = run(block);
    INFO("block " << block);
    REQUIRE(got.size() == ref.size());
    CHECK(std::memcmp(got.data(), ref.data(), got.size() * sizeof(float)) == 0);
  }
}
