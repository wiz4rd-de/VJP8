// vjp8_capture (SPEC §14 tools/capture, §15.4): renders one step of the hardware measurement protocol
// through the model, and measures a recording (of the hardware or of the model) with the analysis
// code of the engine tests (tests/support/dsp.cpp), so both sides are measured the same way.
//
//   vjp8_capture render <step file> <out.wav>       model render, 96 kHz, 32-bit float, mono (left)
//   vjp8_capture measure <kind> <in.wav> [start dur] kind: pitch, level, spectrum, envelope, modrate
//
// Step files are written by tools/capture/protocol.py (one directive per line):
//   seconds <s>                      length of the render
//   field <0..37> <value>            patch field (bytes 0..23, switches 24..37) in both edit buffers
//   perf <PerfId name> <value>       performance setting, e.g. "perf Assign 0"
//   note <on s> <off s> <note> <velocity>
// Measurement windows (start, dur) are seconds after the onset: the first sample whose level reaches
// -40 dB relative to the recording's peak. Results are printed as name=value lines.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "support/dsp.h"
#include "vjp8/instrument.h"
#include "vjp8/types.h"

using namespace vjp8;

namespace {

constexpr double kRate = 96000.0;

[[noreturn]] void fail(const std::string& msg) {
  std::fprintf(stderr, "vjp8_capture: %s\n", msg.c_str());
  std::exit(1);
}

// ---- WAV files

struct Wav {
  double fs = 0.0;
  std::vector<double> x;  // the first channel
};

uint32_t u32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
uint16_t u16(const unsigned char* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }

Wav readWav(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) fail("cannot open " + path);
  std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0)
    fail(path + " is not a WAV file");
  int format = 0, channels = 0, bits = 0;
  Wav w;
  size_t pos = 12;
  while (pos + 8 <= d.size()) {
    const uint32_t len = u32(&d[pos + 4]);
    const unsigned char* c = &d[pos + 8];
    if (pos + 8 + len > d.size()) break;
    if (std::memcmp(&d[pos], "fmt ", 4) == 0) {
      format = u16(c);
      channels = u16(c + 2);
      w.fs = u32(c + 4);
      bits = u16(c + 14);
      if (format == 0xFFFE && len >= 26) format = u16(c + 24);  // WAVE_FORMAT_EXTENSIBLE
    } else if (std::memcmp(&d[pos], "data", 4) == 0) {
      if (channels == 0) fail(path + ": data before fmt");
      const int bytes = bits / 8;
      const size_t frames = len / (bytes * channels);
      w.x.resize(frames);
      for (size_t i = 0; i < frames; ++i) {
        const unsigned char* s = c + i * bytes * channels;
        double v = 0.0;
        if (format == 3 && bits == 32) {
          float fv;
          std::memcpy(&fv, s, 4);
          v = fv;
        } else if (format == 1 && bits == 16) {
          v = static_cast<int16_t>(u16(s)) / 32768.0;
        } else if (format == 1 && bits == 24) {
          int32_t iv = (s[0] << 8) | (s[1] << 16) | (s[2] << 24);
          v = (iv >> 8) / 8388608.0;
        } else if (format == 1 && bits == 32) {
          v = static_cast<int32_t>(u32(s)) / 2147483648.0;
        } else {
          fail(path + ": unsupported sample format (PCM 16/24/32 bit or float 32 bit)");
        }
        w.x[i] = v;
      }
    }
    pos += 8 + len + (len & 1);
  }
  if (w.x.empty()) fail(path + ": no samples");
  return w;
}

void writeWav(const std::string& path, const std::vector<float>& x, double fs) {
  std::ofstream f(path, std::ios::binary);
  if (!f) fail("cannot write " + path);
  auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) f.put(static_cast<char>((v >> (8 * i)) & 0xFF)); };
  auto put16 = [&](uint16_t v) { f.put(static_cast<char>(v & 0xFF)); f.put(static_cast<char>(v >> 8)); };
  const uint32_t data = static_cast<uint32_t>(x.size() * 4);
  f.write("RIFF", 4); put32(36 + data); f.write("WAVE", 4);
  f.write("fmt ", 4); put32(16); put16(3); put16(1); put32(static_cast<uint32_t>(fs));
  put32(static_cast<uint32_t>(fs) * 4); put16(4); put16(32);
  f.write("data", 4); put32(data);
  f.write(reinterpret_cast<const char*>(x.data()), static_cast<std::streamsize>(data));
}

// ---- render

int perfId(const std::string& name) {
  static const char* names[] = {"KeyMode", "SplitPoint", "PanelMode", "Assign", "HoldLower", "HoldUpper", "ArpMode",
                                "ArpRange", "ArpRate", "ArpClock", "PortaTime", "PortaMode", "BendVco", "BendVcf",
                                "BendVco1Sw", "BendVco2Sw", "BendVcfSw", "ModVco", "ModVcf", "ModVcoSw", "ModVcfSw",
                                "ModRise", "Balance", "Tune", "Volume", "MidiChannel", "Omni", "MemProtect"};
  static_assert(sizeof names / sizeof names[0] == static_cast<int>(PerfId::Count), "PerfId names");
  for (int i = 0; i < static_cast<int>(PerfId::Count); ++i)
    if (name == names[i]) return i;
  fail("unknown performance setting " + name);
}

int render(const std::string& stepPath, const std::string& outPath) {
  std::ifstream in(stepPath);
  if (!in) fail("cannot open " + stepPath);
  double seconds = 10.0;
  std::vector<Command> cmds;
  std::multimap<long, std::vector<uint8_t>> midi;  // sample position -> message
  std::string line;
  while (std::getline(in, line)) {
    std::istringstream s(line);
    std::string op;
    if (!(s >> op) || op[0] == '#') continue;
    Command c;
    c.source = Source::Host;
    if (op == "seconds") {
      s >> seconds;
    } else if (op == "field") {
      int f = 0, v = 0;
      s >> f >> v;
      if (f < 0 || f >= kNumFields) fail("field out of range: " + line);
      for (int half : {kUpper, kLower}) {
        c.type = CmdType::PatchField;
        c.a = half;
        c.b = f;
        c.c = v;
        cmds.push_back(c);
      }
    } else if (op == "perf") {
      std::string name;
      int v = 0;
      s >> name >> v;
      c.type = CmdType::Perf;
      c.a = perfId(name);
      c.c = v;
      cmds.push_back(c);
    } else if (op == "note") {
      double on = 0, off = 0;
      int note = 60, vel = 100;
      s >> on >> off >> note >> vel;
      midi.insert({std::lround(on * kRate), {0x90, static_cast<uint8_t>(note), static_cast<uint8_t>(vel)}});
      midi.insert({std::lround(off * kRate), {0x80, static_cast<uint8_t>(note), 0}});
    } else {
      fail("unknown directive: " + line);
    }
  }
  constexpr int kBlock = 64;
  Instrument inst(kRate, kBlock);
  StateBlob empty;
  empty.size = 0;
  inst.loadState(empty);  // first-run state: both edit buffers INIT, WHOLE, POLY 1, 2x oversampling
  float L[kBlock], R[kBlock];
  inst.render(L, R, kBlock);
  for (const Command& c : cmds)
    if (!inst.post(c)) fail("command queue full");
  const long total = std::lround(seconds * kRate);
  std::vector<float> out;
  out.reserve(static_cast<size_t>(total));
  auto next = midi.begin();
  for (long pos = 0; pos < total; pos += kBlock) {
    while (next != midi.end() && next->first < pos + kBlock) {
      inst.midi(next->second.data(), static_cast<int>(next->second.size()), static_cast<int>(next->first - pos));
      ++next;
    }
    inst.render(L, R, kBlock);
    out.insert(out.end(), L, L + std::min<long>(kBlock, total - pos));
  }
  writeWav(outPath, out, kRate);
  return 0;
}

// ---- measure

size_t onsetOf(const std::vector<double>& x) {
  double peak = 0.0;
  for (double v : x) peak = std::max(peak, std::fabs(v));
  const double th = peak * 0.01;  // -40 dB
  for (size_t i = 0; i < x.size(); ++i)
    if (std::fabs(x[i]) >= th) return i;
  return 0;
}

// RMS envelope in windows of win samples, one value per hop samples.
std::vector<double> envelopeOf(const std::vector<double>& x, size_t win, size_t hop) {
  std::vector<double> e;
  for (size_t i = 0; i + win <= x.size(); i += hop) e.push_back(tst::rms(x, i, win));
  return e;
}

void window(const Wav& w, int argc, char** argv, size_t& off, size_t& n) {
  const size_t on = onsetOf(w.x);
  const double start = argc > 4 ? std::atof(argv[4]) : 0.0;
  const double dur = argc > 5 ? std::atof(argv[5]) : (w.x.size() - on) / w.fs - start;
  off = on + static_cast<size_t>(std::max(0.0, start) * w.fs);
  n = static_cast<size_t>(dur * w.fs);
  if (off >= w.x.size()) fail("the window starts after the end of the recording");
  n = std::min(n, w.x.size() - off);
}

int measure(const std::string& kind, int argc, char** argv) {
  const Wav w = readWav(argv[3]);
  size_t off = 0, n = 0;
  window(w, argc, argv, off, n);
  std::printf("onset_s=%.6f\n", onsetOf(w.x) / w.fs);
  if (kind == "pitch") {
    // Mean frequency from the timing of rising crossings of the segment's mean (the tests' method).
    double mean = 0.0;
    for (size_t i = 0; i < n; ++i) mean += w.x[off + i];
    mean /= static_cast<double>(n);
    std::printf("hz=%.6f\n", tst::crossingFrequency(w.x, off, n, w.fs, true, mean));
  } else if (kind == "level") {
    std::printf("dbfs=%.3f\n", 20.0 * std::log10(std::max(1e-12, tst::rms(w.x, off, n))));
  } else if (kind == "spectrum") {
    // Averaged power spectrum (the tests' Blackman-Harris amplitude spectrum, 2^15-point segments with
    // 50 % overlap), smoothed over 1/12 octave: peak frequency, peak level relative to 100 Hz, and the
    // lowest frequency within 3 dB of the peak (with white noise in, the high-pass corner).
    const size_t seg = 1 << 15;
    if (n < seg) fail("the window is shorter than one spectrum segment");
    std::vector<double> p(seg / 2 + 1, 0.0);
    int count = 0;
    for (size_t s = off; s + seg <= off + n; s += seg / 2, ++count) {
      const auto a = tst::amplitudeSpectrum(w.x, s, seg);
      for (size_t i = 0; i < p.size(); ++i) p[i] += a[i] * a[i];
    }
    const double bin = w.fs / seg;
    auto level = [&](double f) {
      const size_t lo = static_cast<size_t>(f * std::pow(2.0, -1.0 / 24.0) / bin);
      const size_t hi = std::max(lo + 1, static_cast<size_t>(f * std::pow(2.0, 1.0 / 24.0) / bin));
      double sum = 0.0;
      for (size_t i = lo; i <= hi && i < p.size(); ++i) sum += p[i];
      return 10.0 * std::log10(std::max(1e-30, sum / count / static_cast<double>(hi - lo + 1)));
    };
    double peakHz = 0.0, peakDb = -1e9;
    for (double f = 20.0; f < 20000.0; f *= std::pow(2.0, 1.0 / 96.0)) {
      const double l = level(f);
      if (l > peakDb) { peakDb = l; peakHz = f; }
    }
    double corner = 0.0;
    for (double f = 4.0; f < 20000.0; f *= std::pow(2.0, 1.0 / 96.0))
      if (level(f) >= peakDb - 3.0) { corner = f; break; }
    std::printf("peak_hz=%.3f\npeak_db_re_100hz=%.3f\ncorner_hz=%.3f\n", peakHz, peakDb - level(100.0), corner);
  } else if (kind == "envelope") {
    // RMS envelope (2 ms windows, 0.5 ms hop): 10-90 % rise of the first attack, 90-10 % fall after
    // the last time the envelope is at 90 % of its maximum.
    const size_t hop = static_cast<size_t>(w.fs * 0.0005);
    const std::vector<double> part(w.x.begin() + static_cast<long>(off), w.x.begin() + static_cast<long>(off + n));
    const auto e = envelopeOf(part, static_cast<size_t>(w.fs * 0.002), hop);
    const double mx = *std::max_element(e.begin(), e.end());
    auto firstAt = [&](size_t from, double lvl, bool up) {
      for (size_t i = from; i < e.size(); ++i)
        if (up ? e[i] >= lvl : e[i] <= lvl) return i;
      return e.size();
    };
    const size_t r10 = firstAt(0, 0.1 * mx, true), r90 = firstAt(r10, 0.9 * mx, true);
    size_t last90 = 0;
    for (size_t i = 0; i < e.size(); ++i)
      if (e[i] >= 0.9 * mx) last90 = i;
    const size_t f10 = firstAt(last90, 0.1 * mx, false);
    const double dt = static_cast<double>(hop) / w.fs;
    std::printf("rise_10_90_s=%.4f\nfall_90_10_s=%.4f\n", (r90 - r10) * dt,
                f10 < e.size() ? (f10 - last90) * dt : -1.0);
  } else if (kind == "modrate") {
    // Rate of an amplitude modulation: the crossing frequency of the RMS envelope (1 ms windows,
    // 0.25 ms hop) around its mean.
    const size_t hop = static_cast<size_t>(w.fs * 0.00025);
    const std::vector<double> part(w.x.begin() + static_cast<long>(off), w.x.begin() + static_cast<long>(off + n));
    const auto e = envelopeOf(part, static_cast<size_t>(w.fs * 0.001), hop);
    double mean = 0.0;
    for (double v : e) mean += v;
    mean /= static_cast<double>(e.size());
    std::printf("hz=%.5f\n", tst::crossingFrequency(e, 0, e.size(), w.fs / hop, true, mean));
  } else {
    fail("unknown measurement " + kind);
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc >= 4 && std::strcmp(argv[1], "render") == 0) return render(argv[2], argv[3]);
  if (argc >= 4 && std::strcmp(argv[1], "measure") == 0) return measure(argv[2], argc, argv);
  std::fprintf(stderr,
               "usage: vjp8_capture render <step file> <out.wav>\n"
               "       vjp8_capture measure <pitch|level|spectrum|envelope|modrate> <in.wav> [start_s dur_s]\n");
  return 2;
}
