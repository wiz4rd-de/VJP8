// A test instrument set to the §13 "test patch". Test-only code.
#pragma once

#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include "jp/engine.h"
#include "src/core.h"
#include "vjp8/instrument.h"

namespace tst {

struct Rig {
  explicit Rig(double fs = 96000.0, int oversample = 2, int variation = 0);

  vjp8::Patch& patch(int half) { return core->model.half[half].patch; }
  // Sets a byte or switch field in both edit buffers.
  void setB(int field, int v);
  void setW(int field, int v);
  void setPerf(vjp8::PerfId id, int v);
  // Re-runs prepare() so settings and deviations take effect from a fresh start.
  void reprepare();

  // Renders n host samples; appends the engine output before master volume if asked.
  void render(size_t n, std::vector<double>* left = nullptr, std::vector<double>* right = nullptr);
  void seconds(double s, std::vector<double>* left = nullptr, std::vector<double>* right = nullptr) {
    render(static_cast<size_t>(s * fs + 0.5), left, right);
  }
  void toBoundary();
  // Gate-on on a voice at a control boundary, playing MIDI note n.
  void play(int voice, int note, double vel = 1.0);
  void release(int voice);

  // Notes and MIDI, applied at the next control boundary.
  void key(int note, int vel = 100, uint16_t src = 0xFF00);
  void keyOff(int note, uint16_t src = 0xFF00);
  void midi(std::initializer_list<uint8_t> bytes);
  void cmd(const vjp8::Command& c);
  void cmdPerf(vjp8::PerfId id, int v);
  // Front panel.
  void btn(int button, bool shift = false);
  void panelField(int field, int value);  // a synthesizer control moved on the panel
  std::string display();                  // e.g. "_11" pairs: 4 chars, '_' blank, '.' after a lit point
  bool led(int which);
  // Voices (0-based) whose gate is on.
  std::vector<int> gated() const;

  void capture(int voice, int point, std::vector<double>& buf) { eng->voices[voice].taps.capture[point] = &buf; }
  void stopCapture(int voice, int point) { eng->voices[voice].taps.capture[point] = nullptr; }
  void inject(int voice, int point, const std::vector<double>& sig) {
    auto& t = eng->voices[voice].taps;
    t.injectPoint = point;
    t.inject = &sig;
    t.injectPos = 0;
  }

  double fs;
  double osRate() const { return eng->osRate(); }
  std::unique_ptr<vjp8::Instrument> inst;
  vjp8::Core* core;
  vjp8::Engine* eng;
};

}  // namespace tst
