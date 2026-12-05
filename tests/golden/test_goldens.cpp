// AC-E1.3: 18 renders, bit-identical to the committed goldens on every platform and in WASM.
// The goldens are 64-bit FNV-1a hashes of the rendered float samples (left, right interleaved,
// little-endian) in tests/golden/e13_renders.txt. Set VJP8_UPDATE_GOLDENS=1 to rewrite them, and
// only together with an intended change of the sound.
#include <catch_amalgamated.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>

#include "panel/panel.h"
#include "vjp8/instrument.h"

using namespace vjp8;

namespace {
uint64_t fnv1a(const std::vector<float>& v) {
  uint64_t h = 1469598103934665603ull;
  const auto* p = reinterpret_cast<const unsigned char*>(v.data());
  for (size_t i = 0; i < v.size() * sizeof(float); ++i) {
    h ^= p[i];
    h *= 1099511628211ull;
  }
  return h;
}

// 48 kHz, first-run state (variation 50 %), notes 48-60-67 held 1 s and released for 1 s.
std::vector<float> renderCase(bool preset, int index, int assign) {
  Instrument inst(48000.0, 512);
  StateBlob empty;
  empty.size = 0;
  inst.loadState(empty);
  Command c;
  if (preset) {
    c.type = CmdType::RecallPreset;
    c.a = index;
  } else {
    c.type = CmdType::SelectSlot;
    c.a = 0;  // Upper (WHOLE)
    c.b = index;
  }
  inst.post(c);
  Command a;
  a.type = CmdType::Perf;
  a.a = static_cast<int>(PerfId::Assign);
  a.c = assign;
  inst.post(a);
  std::vector<float> L(64), R(64), out;
  out.reserve(96000 * 2);
  float warm[64];
  inst.render(warm, warm + 0, 0);
  // 0.1 s for the slot's voltages to settle; then the chord at a control boundary
  for (int i = 0; i < 75; ++i) inst.render(L.data(), R.data(), 64);
  const uint8_t on[9] = {0x90, 48, 100, 0x90, 60, 100, 0x90, 67, 100};
  const uint8_t off[9] = {0x80, 48, 0, 0x80, 60, 0, 0x80, 67, 0};
  inst.midi(on, 9, 0);
  for (int i = 0; i < 1500; ++i) {  // 2 s in 64-sample blocks
    if (i == 750) inst.midi(off, 9, 0);
    inst.render(L.data(), R.data(), 64);
    for (int k = 0; k < 64; ++k) {
      out.push_back(L[static_cast<size_t>(k)]);
      out.push_back(R[static_cast<size_t>(k)]);
    }
  }
  return out;
}
}  // namespace

TEST_CASE("AC-E1.3 golden renders", "[golden][E1]") {
  std::map<std::string, std::string> got;
  for (int assign : {AM_POLY1, AM_UNISON})
    for (int slot = 0; slot < 8; ++slot) {
      char key[32];
      std::snprintf(key, sizeof key, "slot%d_%s", slot + 1, assign == AM_POLY1 ? "poly1" : "unison");
      char hex[17];
      std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(fnv1a(renderCase(false, slot, assign))));
      got[key] = hex;
    }
  for (int p : {3, 4}) {
    char key[32], hex[17];
    std::snprintf(key, sizeof key, "preset%c_poly1", 'A' + p);
    std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(fnv1a(renderCase(true, p, AM_POLY1))));
    got[key] = hex;
  }
  REQUIRE(got.size() == 18);
  const std::string path = std::string(VJP8_SOURCE_DIR) + "/tests/golden/e13_renders.txt";
  if (std::getenv("VJP8_UPDATE_GOLDENS")) {
    std::ofstream o(path);
    o << "# AC-E1.3 goldens: FNV-1a 64 of the float output (L, R interleaved), 48 kHz, 2 s per render.\n";
    for (const auto& kv : got) o << kv.first << " " << kv.second << "\n";
    WARN("goldens rewritten: " << path);
  }
  std::ifstream in(path);
  REQUIRE(in.good());
  std::map<std::string, std::string> want;
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::stringstream ss(line);
    std::string k, v;
    ss >> k >> v;
    want[k] = v;
  }
  REQUIRE(want.size() == 18);
  for (const auto& kv : got) {
    INFO(kv.first);
    CHECK(kv.second == want[kv.first]);
  }
}
