#include "files/state.h"

#include <cstring>
#include <initializer_list>

#include "files/files.h"

namespace vsx8 {

namespace {

struct CrcTable {
  uint32_t t[256];
  CrcTable() {
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      t[i] = c;
    }
  }
};
const CrcTable kCrc;

class Writer {
 public:
  explicit Writer(StateBlob& b) : b_(b) { b_.size = 0; }
  void u8(uint32_t v) {
    if (b_.size < kStateBlobMax) b_.data[b_.size++] = static_cast<uint8_t>(v);
  }
  void u16(uint32_t v) {
    u8(v & 0xFF);
    u8(v >> 8);
  }
  void u32(uint32_t v) {
    u16(v & 0xFFFF);
    u16(v >> 16);
  }
  void bytes(const void* p, size_t n) {
    for (size_t i = 0; i < n; ++i) u8(static_cast<const uint8_t*>(p)[i]);
  }

 private:
  StateBlob& b_;
};

class Reader {
 public:
  Reader(const uint8_t* d, size_t n) : d_(d), n_(n) {}
  bool ok() const { return ok_; }
  uint32_t u8() {
    if (p_ >= n_) {
      ok_ = false;
      return 0;
    }
    return d_[p_++];
  }
  uint32_t u16() {
    const uint32_t a = u8();
    return a | (u8() << 8);
  }
  void bytes(void* out, size_t n) {
    for (size_t i = 0; i < n; ++i) static_cast<uint8_t*>(out)[i] = static_cast<uint8_t>(u8());
  }

 private:
  const uint8_t* d_;
  size_t n_;
  size_t p_ = 0;
  bool ok_ = true;
};

void writeSlotBody(Writer& w, const Patch& p, const Name& n) {
  w.bytes(p.b, kNumBytes);
  w.bytes(p.w, kNumSwitches);
  w.bytes(n.c, kNameMax + 1);
}

// Reads max + 1 bytes and keeps the stored-name invariant: ASCII 0x20-0x7E, no trailing spaces, NUL-padded.
void readName(Reader& r, char* c, int max) {
  r.bytes(c, static_cast<size_t>(max) + 1);
  int len = 0;
  while (len < max && c[len]) ++len;
  for (int i = 0; i < len; ++i)
    if (c[i] < 0x20 || c[i] > 0x7E) c[i] = '?';
  for (int i = len; i <= max; ++i) c[i] = 0;
  while (len > 0 && c[len - 1] == ' ') c[--len] = 0;
}

void readSlotBody(Reader& r, Patch& p, Name& n) {
  r.bytes(p.b, kNumBytes);
  r.bytes(p.w, kNumSwitches);
  readName(r, n.c, kNameMax);
}

uint8_t clampU8(uint32_t v, uint8_t lo, uint8_t hi) {
  return static_cast<uint8_t>(v < lo ? lo : (v > hi ? hi : v));
}

void perfFields(Perf& f, uint8_t* (&ptrs)[28]) {
  uint8_t* p[28] = {&f.keyMode,   &f.splitPoint, &f.panelMode, &f.assign,    &f.holdLower,  &f.holdUpper, &f.arpMode,
                    &f.arpRange,  &f.arpRate,    &f.arpClock,  &f.portaTime, &f.portaMode,  &f.bendVco,   &f.bendVcf,
                    &f.bendVco1Sw, &f.bendVco2Sw, &f.bendVcfSw, &f.modVco,   &f.modVcf,     &f.modVcoSw,  &f.modVcfSw,
                    &f.modRise,   &f.balance,    &f.tune,      &f.volume,    &f.midiChannel, &f.omni,     &f.memProtect};
  for (int i = 0; i < 28; ++i) ptrs[i] = p[i];
}

void sanitizePerf(Perf& f) {
  f.keyMode = clampU8(f.keyMode, 0, 2);
  f.splitPoint = clampU8(f.splitPoint, 37, 96);
  f.panelMode = clampU8(f.panelMode, 0, 1);
  if (f.keyMode == KM_WHOLE) f.panelMode = PM_UPPER;
  f.assign = clampU8(f.assign, 0, 3);
  f.holdLower = clampU8(f.holdLower, 0, 1);
  f.holdUpper = clampU8(f.holdUpper, 0, 1);
  f.arpMode = clampU8(f.arpMode, 0, 4);
  f.arpRange = clampU8(f.arpRange, 1, 4);
  f.arpClock = clampU8(f.arpClock, 0, 1);
  f.portaMode = clampU8(f.portaMode, 0, 2);
  f.bendVco1Sw = clampU8(f.bendVco1Sw, 0, 1);
  f.bendVco2Sw = clampU8(f.bendVco2Sw, 0, 1);
  f.bendVcfSw = clampU8(f.bendVcfSw, 0, 1);
  f.modVcoSw = clampU8(f.modVcoSw, 0, 1);
  f.modVcfSw = clampU8(f.modVcfSw, 0, 1);
  f.midiChannel = clampU8(f.midiChannel, 1, 16);
  f.omni = clampU8(f.omni, 0, 1);
  f.memProtect = clampU8(f.memProtect, 0, 1);
}

}  // namespace

uint32_t crc32(const uint8_t* data, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i) c = kCrc.t[(c ^ data[i]) & 0xFF] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

void serializeState(const Model& m, StateBlob& out) {
  Writer w(out);
  w.bytes("VSX8", 4);
  w.u16(kStateVersion);
  for (const Slot& s : m.bank.slots) writeSlotBody(w, s.patch, s.name);
  for (const Preset& p : m.bank.presets) {
    w.u8(p.keyMode);
    w.u8(p.lower);
    w.u8(p.upper);
  }
  for (const HalfBuffer& h : {m.half[kUpper], m.half[kLower]}) {
    writeSlotBody(w, h.patch, h.name);
    w.u8(h.slot);
    w.u8((h.edited ? 1u : 0u) | (h.manual ? 2u : 0u));
  }
  Perf f = m.perf;
  uint8_t* pf[28];
  perfFields(f, pf);
  for (uint8_t* p : pf) w.u8(*p);
  w.u8(static_cast<uint8_t>(m.lastPreset));
  w.u8(static_cast<uint32_t>(m.settings.kcvBits));
  w.u8(static_cast<uint32_t>(m.settings.variationPct));
  w.u8(m.settings.routing == Routing::Split ? 1u : 0u);
  w.u8(m.settings.velocityToVca ? 1u : 0u);
  w.u8(static_cast<uint32_t>(m.settings.extClockDiv));
  w.u8(static_cast<uint32_t>(m.settings.oversample));
  w.u8(m.keyboardPlay);
  w.u8(m.zoom);
  w.bytes(m.midiMap.name, kMapNameMax + 1);
  w.bytes(m.midiMap.control, kNumCcs);
  w.bytes(m.midiMap.mode, kNumCcs);
  w.u32(crc32(out.data, out.size));
}

StateLoad deserializeState(const StateBlob& blob, const Model& current, const Model& firstRun, Model& out) {
  if (blob.size == 0) {
    out = firstRun;
    return StateLoad::Empty;
  }
  const size_t n = blob.size > kStateBlobMax ? kStateBlobMax : blob.size;
  // "VJP8": blobs written before the product was renamed VSX-8 (D-124) have the same layout.
  if (n < 10 || (std::memcmp(blob.data, "VSX8", 4) != 0 && std::memcmp(blob.data, "VJP8", 4) != 0)) {
    out = firstRun;
    return StateLoad::Reset;
  }
  const uint32_t stored = static_cast<uint32_t>(blob.data[n - 4]) | (static_cast<uint32_t>(blob.data[n - 3]) << 8) |
                          (static_cast<uint32_t>(blob.data[n - 2]) << 16) | (static_cast<uint32_t>(blob.data[n - 1]) << 24);
  if (crc32(blob.data, n - 4) != stored) {
    out = firstRun;
    return StateLoad::Reset;
  }
  Reader r(blob.data + 4, n - 8);
  const uint32_t version = r.u16();
  if (version < 1) {
    out = firstRun;
    return StateLoad::Reset;
  }
  Model m = current;
  for (Slot& s : m.bank.slots) readSlotBody(r, s.patch, s.name);
  for (Preset& p : m.bank.presets) {
    p.keyMode = clampU8(r.u8(), 0, 2);
    p.lower = clampU8(r.u8(), 1, 64);
    p.upper = clampU8(r.u8(), 1, 64);
  }
  for (int h : {kUpper, kLower}) {
    HalfBuffer& hb = m.half[h];
    readSlotBody(r, hb.patch, hb.name);
    hb.slot = clampU8(r.u8(), 0, 63);
    const uint32_t flags = r.u8();
    hb.edited = (flags & 1) != 0;
    hb.manual = (flags & 2) != 0;
  }
  uint8_t* pf[28];
  perfFields(m.perf, pf);
  for (uint8_t* p : pf) *p = static_cast<uint8_t>(r.u8());
  sanitizePerf(m.perf);
  if (version > kStateVersion) {
    if (!r.ok()) {
      out = firstRun;
      return StateLoad::Reset;
    }
    out = m;
    return StateLoad::Newer;
  }
  const uint32_t lp = r.u8();
  m.lastPreset = lp < 8 ? static_cast<int8_t>(lp) : static_cast<int8_t>(-1);
  const uint32_t kcv = r.u8();
  m.settings.kcvBits = kcv == 12 ? 12 : 14;
  const uint32_t var = r.u8();
  m.settings.variationPct = var > 100 ? 100 : static_cast<int>(var / 10 * 10);
  m.settings.routing = r.u8() ? Routing::Split : Routing::Mix;
  m.settings.velocityToVca = r.u8() != 0;
  const uint32_t div = r.u8();
  m.settings.extClockDiv = (div == 12 || div == 8) ? static_cast<int>(div) : 6;
  m.settings.oversample = r.u8() == 4 ? 4 : 2;
  m.keyboardPlay = r.u8() ? 1 : 0;
  const uint32_t zoom = r.u8();
  m.zoom = (zoom >= 50 && zoom <= 200 && zoom % 10 == 0) ? static_cast<uint8_t>(zoom) : 0;
  if (version >= 3) {
    readName(r, m.midiMap.name, kMapNameMax);
    r.bytes(m.midiMap.control, kNumCcs);
    r.bytes(m.midiMap.mode, kNumCcs);
    sanitizeMidiMap(m.midiMap);
  } else {
    m.midiMap = classicMidiMap();  // the fixed assignments of the versions that wrote it
  }
  if (!r.ok()) {
    out = firstRun;
    return StateLoad::Reset;
  }
  if (version == 1) {  // the VCO-2 RANGE table changed in version 2 (R-E3, §4.6)
    for (Slot& s : m.bank.slots) migrateVco2RangeV1(s.patch);
    for (HalfBuffer& h : m.half) migrateVco2RangeV1(h.patch);
  }
  out = m;
  return StateLoad::Ok;
}

}  // namespace vsx8
