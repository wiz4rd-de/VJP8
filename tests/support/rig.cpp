#include "support/rig.h"

#include <algorithm>

using namespace vjp8;

namespace tst {

Rig::Rig(double rate, int oversample, int variation) : fs(rate) {
  inst = std::make_unique<Instrument>(rate, 512);
  core = &inst->core();
  eng = &inst->engine();
  Model& m = core->model;
  m.half[kUpper].patch = initPatch();
  m.half[kLower].patch = initPatch();
  m.settings = Settings{};
  m.settings.kcvBits = 14;
  m.settings.variationPct = variation;
  m.settings.oversample = oversample;
  m.settings.routing = Routing::Mix;
  m.settings.velocityToVca = false;
  m.perf = Perf{};
  m.perf.keyMode = KM_WHOLE;
  m.perf.assign = AM_POLY1;
  m.perf.bendVco = 0;
  m.perf.modVco = 0;
  reprepare();
}

void Rig::reprepare() { inst->prepare(fs, 512); }

void Rig::setB(int field, int v) {
  for (auto& h : core->model.half) h.patch.b[field] = static_cast<uint8_t>(v);
}
void Rig::setW(int field, int v) {
  for (auto& h : core->model.half) h.patch.w[field] = static_cast<uint8_t>(v);
}
void Rig::setPerf(PerfId id, int v) {
  Command c;
  c.type = CmdType::Perf;
  c.a = static_cast<int>(id);
  c.c = v;
  core->applyCommand(c);
}

void Rig::render(size_t n, std::vector<double>* left, std::vector<double>* right) {
  float L[256], R[256];
  while (n > 0) {
    const int chunk = static_cast<int>(std::min<size_t>(n, 256));
    inst->render(L, R, chunk);
    if (left || right) {
      // The output before master volume is the clipped output divided by the volume gain;
      // tests run with volume 255 unless they say so, where the two are equal.
      for (int i = 0; i < chunk; ++i) {
        if (left) left->push_back(L[i]);
        if (right) right->push_back(R[i]);
      }
    }
    n -= static_cast<size_t>(chunk);
  }
}

void Rig::toBoundary() {
  const int pos = static_cast<int>(eng->sampleCounter() % k::kControlStep);
  if (pos != 0) render(static_cast<size_t>(k::kControlStep - pos));
}

void Rig::play(int voice, int note, double vel) {
  toBoundary();
  eng->noteOn(voice, note - 36, vel);
}

void Rig::release(int voice) {
  toBoundary();
  eng->gateOff(voice);
}

void Rig::key(int note, int vel, uint16_t src) {
  Command c;
  c.type = CmdType::Note;
  c.a = src;
  c.b = note;
  c.c = vel;
  cmd(c);
}
void Rig::keyOff(int note, uint16_t src) { key(note, 0, src); }

void Rig::midi(std::initializer_list<uint8_t> bytes) {
  std::vector<uint8_t> b(bytes);
  toBoundary();
  inst->midi(b.data(), static_cast<int>(b.size()), 0);
  render(1);  // the boundary applies it
}

void Rig::cmd(const Command& c) {
  toBoundary();
  core->applyCommand(c);
}

void Rig::cmdPerf(PerfId id, int v) {
  Command c;
  c.type = CmdType::Perf;
  c.a = static_cast<int>(id);
  c.c = v;
  cmd(c);
}

std::vector<int> Rig::gated() const {
  std::vector<int> g;
  for (int i = 0; i < kNumVoices; ++i)
    if (eng->voices[i].gate) g.push_back(i);
  return g;
}

void Rig::btn(int button, bool shift) {
  Command c;
  c.type = CmdType::Button;
  c.source = Source::Panel;
  c.a = button;
  c.flags = shift ? 1 : 0;
  cmd(c);
}

void Rig::panelField(int field, int value) {
  Command c;
  c.type = CmdType::PatchField;
  c.source = Source::Panel;
  c.a = 2;
  c.b = field;
  c.c = value;
  cmd(c);
}

std::string Rig::display() {
  const PanelView v = core->computeView();
  std::string s;
  for (int i = 0; i < 4; ++i) {
    s.push_back(v.digit[i] ? v.digit[i] : '_');
    if (v.dp[i]) s.push_back('.');
  }
  return s;
}

bool Rig::led(int which) { return core->computeView().led[which]; }

}  // namespace tst
