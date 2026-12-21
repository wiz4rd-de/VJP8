// The §9.1 benchmark: WHOLE, UNISON, 8 voices of the bench patch (INIT with sync on, cross mod 128,
// source mix 128, RES 128, VCO LFO mod 64), note 60 held, 2x oversampling, 48 kHz, 10 s; the median
// of 5 runs as a fraction of real time, and microseconds per 128-sample block.
// Usage: vsx8_bench [--enforce <max fraction>]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "vsx8/instrument.h"
#include "vsx8/types.h"

using namespace vsx8;

namespace {
void cmd(Instrument& inst, CmdType t, int a, int b, int c, Source src = Source::Host) {
  Command x;
  x.type = t;
  x.source = src;
  x.a = a;
  x.b = b;
  x.c = c;
  inst.post(x);
}

double runOnce() {
  const double fs = 48000.0;
  Instrument inst(fs, 128);
  StateBlob empty;
  empty.size = 0;
  inst.loadState(empty);
  float L[128], R[128];
  inst.render(L, R, 128);
  // the bench patch in the Upper edit buffer (slot 1 is INIT); WHOLE, UNISON, 2x
  cmd(inst, CmdType::Setting, static_cast<int>(SettingId::Oversample), 0, 2);
  cmd(inst, CmdType::Perf, static_cast<int>(PerfId::KeyMode), 0, KM_WHOLE);
  cmd(inst, CmdType::Perf, static_cast<int>(PerfId::Assign), 0, AM_UNISON);
  cmd(inst, CmdType::PatchField, kUpper, kNumBytes + W_SYNC, 1);
  cmd(inst, CmdType::PatchField, kUpper, B_XMOD, 128);
  cmd(inst, CmdType::PatchField, kUpper, B_MIX, 128);
  cmd(inst, CmdType::PatchField, kUpper, B_VCF_RES, 128);
  cmd(inst, CmdType::PatchField, kUpper, B_VCO_LFO, 64);
  inst.render(L, R, 128);
  const uint8_t on[3] = {0x90, 60, 100};
  inst.midi(on, 3, 0);
  const int blocks = static_cast<int>(10.0 * fs / 128);
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < blocks; ++i) inst.render(L, R, 128);
  const auto t1 = std::chrono::steady_clock::now();
  return std::chrono::duration<double>(t1 - t0).count() / 10.0;  // fraction of real time
}
}  // namespace

int main(int argc, char** argv) {
  double limit = -1.0;
  for (int i = 1; i < argc; ++i)
    if (std::strcmp(argv[i], "--enforce") == 0 && i + 1 < argc) limit = std::atof(argv[++i]);
  std::vector<double> runs;
  for (int r = 0; r < 5; ++r) runs.push_back(runOnce());
  std::vector<double> sorted = runs;
  std::sort(sorted.begin(), sorted.end());
  const double median = sorted[2];
  const double usPerBlock = median * 128.0 / 48000.0 * 1e6;
  std::printf("AC-N1.1 VSX-8 benchmark (WHOLE, UNISON, 8 voices, 2x, 48 kHz, 10 s), 5 runs:");
  for (double r : runs) std::printf(" %.2f%%", r * 100.0);
  std::printf("\nmedian: %.2f%% of real time, %.1f us per 128-sample block\n", median * 100.0, usPerBlock);
  if (limit > 0.0 && median >= limit) {
    std::printf("FAIL: above the threshold of %.0f%%\n", limit * 100.0);
    return 1;
  }
  return 0;
}
