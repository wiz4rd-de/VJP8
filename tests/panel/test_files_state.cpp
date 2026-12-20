// Files (§4.6, R-D3, R-D4), names (§4.4), state (§4.7, R-D1, R-D6), bank-manager commands (F-13).
#include <catch_amalgamated.hpp>

#include <cmath>
#include <cstring>
#include <memory>

#include "files/files.h"
#include "files/names.h"
#include "files/state.h"
#include "jp/laws.h"
#include "src/snapshot.h"
#include "support/rig.h"

using namespace vsx8;
using namespace tst;

namespace {
std::string withName(const std::string& text, const std::string& name) {
  const auto a = text.find("\"name\": \"") + 9;
  const auto b = text.find('"', a);
  return text.substr(0, a) + name + text.substr(b);
}
Slot slotOf(const char* name, uint8_t cutoff) {
  Slot s;
  s.patch = initPatch();
  s.patch.b[B_VCF_FREQ] = cutoff;
  s.name = makeName(name);
  return s;
}
bool same(const Model& a, const Model& b) {
  for (int i = 0; i < kNumSlots; ++i)
    if (a.bank.slots[i].patch != b.bank.slots[i].patch || a.bank.slots[i].name != b.bank.slots[i].name) return false;
  if (std::memcmp(a.bank.presets, b.bank.presets, sizeof a.bank.presets) != 0) return false;
  for (int h = 0; h < 2; ++h) {
    const HalfBuffer &x = a.half[h], &y = b.half[h];
    if (x.patch != y.patch || x.name != y.name || x.slot != y.slot || x.edited != y.edited || x.manual != y.manual)
      return false;
  }
  return a.lastPreset == b.lastPreset && std::memcmp(&a.perf, &b.perf, sizeof(Perf)) == 0 &&
         a.settings.kcvBits == b.settings.kcvBits && a.settings.variationPct == b.settings.variationPct &&
         a.settings.routing == b.settings.routing && a.settings.velocityToVca == b.settings.velocityToVca &&
         a.settings.extClockDiv == b.settings.extClockDiv && a.settings.oversample == b.settings.oversample &&
         a.keyboardPlay == b.keyboardPlay && a.zoom == b.zoom;
}
Model nonDefault() {
  Model m = firstRunModel(defaultBank(), true);
  m.bank.slots[10] = slotOf("X1", 7);
  m.bank.presets[2] = Preset{KM_DUAL, 9, 33};
  m.half[kUpper].patch.b[B_VCF_RES] = 99;
  m.half[kUpper].name = makeName("UP NAME");
  m.half[kUpper].slot = 40;
  m.half[kUpper].edited = true;
  m.half[kLower].slot = 12;
  m.half[kLower].manual = true;
  m.lastPreset = 5;
  Perf& f = m.perf;
  f.keyMode = KM_SPLIT; f.splitPoint = 50; f.panelMode = PM_LOWER; f.assign = AM_UNISON; f.holdLower = 1;
  f.holdUpper = 1; f.arpMode = ARP_UD; f.arpRange = 3; f.arpRate = 11; f.arpClock = 1; f.portaTime = 12;
  f.portaMode = PORTA_ON; f.bendVco = 13; f.bendVcf = 14; f.bendVco1Sw = 0; f.bendVco2Sw = 0; f.bendVcfSw = 1;
  f.modVco = 15; f.modVcf = 16; f.modVcoSw = 0; f.modVcfSw = 1; f.modRise = 17; f.balance = 18; f.tune = 19;
  f.volume = 20; f.midiChannel = 7; f.omni = 0; f.memProtect = 0;
  m.settings.kcvBits = 12; m.settings.variationPct = 30; m.settings.routing = Routing::Split;
  m.settings.velocityToVca = true; m.settings.extClockDiv = 12; m.settings.oversample = 4;
  m.keyboardPlay = 0;
  m.zoom = 150;
  return m;
}
Model loadedModel(Rig& r) {
  r.render(64);
  Snapshot s;
  r.inst->snapshot(s);
  return s.model;
}
}  // namespace

TEST_CASE("AC-D1.1 every state field round-trips", "[state][D1]") {
  const Model m = nonDefault();
  StateBlob blob;
  serializeState(m, blob);
  Rig r(48000.0);
  REQUIRE(r.inst->loadState(blob));
  StateBlob again;
  r.inst->saveState(again);  // before any render: the loaded state
  CHECK(again.size == blob.size);
  CHECK(std::memcmp(again.data, blob.data, blob.size) == 0);
  CHECK(same(loadedModel(r), m));
  r.inst->saveState(again);  // after the render applied it
  CHECK(std::memcmp(again.data, blob.data, blob.size) == 0);
}

TEST_CASE("D-124 a blob written before the rename (magic VJP8) loads", "[state][D1]") {
  const Model m = nonDefault();
  StateBlob blob;
  serializeState(m, blob);
  CHECK(std::memcmp(blob.data, "VSX8", 4) == 0);
  std::memcpy(blob.data, "VJP8", 4);
  const uint32_t c = crc32(blob.data, blob.size - 4);
  for (int i = 0; i < 4; ++i) blob.data[blob.size - 4 + i] = static_cast<uint8_t>(c >> (8 * i));
  Rig r(48000.0);
  REQUIRE(r.inst->loadState(blob));
  CHECK(same(loadedModel(r), m));
  StateBlob again;
  r.inst->saveState(again);
  CHECK(std::memcmp(again.data, "VSX8", 4) == 0);
}

TEST_CASE("AC-D1.2 corrupt, newer and empty blobs", "[state][D1]") {
  const Model m = nonDefault();
  StateBlob good;
  serializeState(m, good);
  auto expectReset = [&](StateBlob b, const char* what) {
    INFO(what);
    Rig r(48000.0);
    r.core->model = m;  // not first-run before the load
    CHECK(!r.inst->loadState(b));
    const Model got = loadedModel(r);
    CHECK(same(got, r.core->firstRun()));
    CHECK(r.display() == "__rE");
  };
  StateBlob crc = good;
  crc.data[100] ^= 1;
  expectReset(crc, "bad CRC");
  StateBlob magic = good;
  magic.data[0] = 'X';
  expectReset(magic, "bad magic");
  StateBlob trunc = good;
  trunc.size -= 10;
  expectReset(trunc, "truncated");
  StateBlob v0 = good;
  v0.data[4] = 0;
  v0.data[5] = 0;
  const uint32_t c0 = crc32(v0.data, v0.size - 4);
  std::memcpy(v0.data + v0.size - 4, &c0, 4);  // little-endian
  expectReset(v0, "version 0");
  // A newer version: bank, buffers and performance settings loaded, the rest kept, no message.
  {
    StateBlob nb;
    std::memcpy(nb.data, good.data, good.size - 4);
    nb.size = good.size - 4;
    nb.data[4] = 3;  // version 3
    for (int i = 0; i < 6; ++i) nb.data[nb.size++] = 0xAB;  // fields a later version appends
    const uint32_t c = crc32(nb.data, nb.size);
    std::memcpy(nb.data + nb.size, &c, 4);
    nb.size += 4;
    Rig r(48000.0);
    const Settings keep = r.core->model.settings;
    CHECK(r.inst->loadState(nb));
    const Model got = loadedModel(r);
    CHECK(got.bank.slots[10].name == m.bank.slots[10].name);
    CHECK(got.half[kUpper].patch == m.half[kUpper].patch);
    CHECK(got.half[kLower].manual);
    CHECK(std::memcmp(&got.perf, &m.perf, sizeof(Perf)) == 0);
    CHECK(got.settings.oversample == keep.oversample);
    CHECK(got.settings.variationPct == keep.variationPct);
    CHECK(r.display().find("rE") == std::string::npos);
  }
  // Zero length: first-run state, no message.
  {
    Rig r(48000.0);
    r.core->model = m;
    StateBlob empty;
    empty.size = 0;
    CHECK(r.inst->loadState(empty));
    CHECK(same(loadedModel(r), r.core->firstRun()));
    CHECK(r.display() == "__11");
  }
}

TEST_CASE("AC-D6.1 first run", "[state][D6]") {
  Instrument inst(48000.0, 512);
  StateBlob empty;
  empty.size = 0;
  inst.loadState(empty);
  float L[64], R[64];
  inst.render(L, R, 64);
  Snapshot s;
  inst.snapshot(s);
  const Model& m = s.model;
  for (int h = 0; h < 2; ++h) {
    CHECK(m.half[h].slot == 0);
    CHECK(!m.half[h].edited);
    CHECK(!m.half[h].manual);
    CHECK(m.half[h].patch == defaultBank().slots[0].patch);
  }
  CHECK(m.bank.slots[1].name == defaultBank().slots[1].name);
  const Perf d;
  CHECK(std::memcmp(&m.perf, &d, sizeof(Perf)) == 0);
  CHECK(m.perf.keyMode == KM_WHOLE);
  CHECK(m.perf.splitPoint == 60);
  CHECK(m.perf.panelMode == PM_UPPER);
  CHECK(m.perf.holdLower == 0);
  CHECK(m.perf.holdUpper == 0);
  CHECK(m.perf.arpMode == ARP_OFF);
  CHECK(m.perf.arpClock == 0);
  CHECK(m.perf.portaTime == 0);
  CHECK(m.perf.bendVcf == 0);
  CHECK(m.perf.bendVco1Sw == 1);
  CHECK(m.perf.bendVco2Sw == 1);
  CHECK(m.perf.bendVcfSw == 0);
  CHECK(m.perf.modVcf == 0);
  CHECK(m.perf.modVcoSw == 1);
  CHECK(m.perf.modVcfSw == 0);
  CHECK(m.perf.modRise == 0);
  CHECK(m.perf.assign == AM_POLY1);
  CHECK(m.perf.arpRange == 4);
  CHECK(m.perf.arpRate == 128);
  CHECK(m.perf.portaMode == PORTA_OFF);
  CHECK(m.perf.bendVco == 34);
  CHECK(m.perf.modVco == 8);
  CHECK(m.perf.balance == 128);
  CHECK(m.perf.tune == 128);
  CHECK(m.perf.volume == 255);
  CHECK(m.perf.midiChannel == 1);
  CHECK(m.perf.omni == 1);
  CHECK(m.perf.memProtect == 1);
  CHECK(m.settings.kcvBits == 14);
  CHECK(m.settings.variationPct == 50);
  CHECK(m.settings.routing == Routing::Mix);
  CHECK(!m.settings.velocityToVca);
  CHECK(m.settings.extClockDiv == 6);
  CHECK(m.settings.oversample == 2);
  CHECK(m.keyboardPlay == 1);
  CHECK(m.zoom == 0);
  CHECK(m.lastPreset == -1);
}

TEST_CASE("AC-D3.1 canonical files round-trip", "[files][D3]") {
  const std::string bankText = writeBankFile(defaultBank());
  std::unique_ptr<Bank> b(new Bank);
  REQUIRE(readBankFile(bankText, *b));
  CHECK(writeBankFile(*b) == bankText);
  const Slot s = slotOf("BRASS 1", 77);
  const std::string patchText = writePatchFile(s);
  Slot s2;
  REQUIRE(readPatchFile(patchText, s2));
  CHECK(writePatchFile(s2) == patchText);
  CHECK(patchText.back() == '\n');
  CHECK(patchText.find('\r') == std::string::npos);
  CHECK(patchText.substr(0, 18) == "{\n  \"vsx8\": 2,\n  \"");
  // A hand-written bank with reordered keys at every level: identical values in canonical form.
  std::unique_ptr<Bank> want(new Bank(defaultBank()));
  want->slots[9] = slotOf("HAND", 42);
  want->slots[9].patch.w[W_VCO1_WAVE] = 3;
  want->presets[6] = Preset{KM_SPLIT, 17, 33};
  std::string hand = "{\"presets\":[";
  for (int i = 0; i < kNumPresets; ++i) {
    const Preset& pr = want->presets[i];
    hand += std::string(i ? "," : "") + "{\"upper\":" + std::to_string(pr.upper) + ",\"key_mode\":" + std::to_string(pr.keyMode) +
            ",\"lower\":" + std::to_string(pr.lower) + "}";
  }
  hand += "],\"patches\":[";
  for (int i = 0; i < kNumSlots; ++i) {
    const Slot& sl = want->slots[i];
    hand += std::string(i ? "," : "") + "{\"switches\":{";
    for (int k = kNumSwitches - 1; k >= 0; --k)
      hand += std::string(k == kNumSwitches - 1 ? "" : ",") + "\"" + kSwitchKeys[k] + "\":" + std::to_string(sl.patch.w[k]);
    hand += "},\"bytes\":[";
    for (int k = 0; k < kNumBytes; ++k) hand += std::string(k ? "," : "") + std::to_string(sl.patch.b[k]);
    hand += std::string("],\"name\":\"") + sl.name.c + "\"}";
  }
  hand += "],\"vsx8\":2}";
  std::unique_ptr<Bank> got(new Bank);
  REQUIRE(readBankFile(hand, *got));
  CHECK(writeBankFile(*got) == writeBankFile(*want));
}

TEST_CASE("D-124 files written before the rename (key vjp8) are read", "[files][D3]") {
  const std::string bankText = writeBankFile(defaultBank());
  const Slot s = slotOf("BRASS 1", 77);
  const std::string patchText = writePatchFile(s);
  auto legacy = [](std::string t) { return t.replace(t.find("\"vsx8\""), 6, "\"vjp8\""); };
  std::unique_ptr<Bank> b(new Bank);
  REQUIRE(readBankFile(legacy(bankText), *b));
  CHECK(writeBankFile(*b) == bankText);
  Slot s2;
  REQUIRE(readPatchFile(legacy(patchText), s2));
  CHECK(writePatchFile(s2) == patchText);
}

TEST_CASE("AC-D3.1 version-1 files migrate VCO-2 RANGE", "[files][D3]") {
  // §4.6: B6 on one of the 37 old snap bytes round(s x 255/36) takes the new snap byte of the same s.
  auto v1 = [](const std::string& v2text) {
    std::string t = v2text;
    t.replace(t.find("\"vsx8\": 2"), 9, "\"vsx8\": 1");
    return t;
  };
  Slot s = slotOf("OLD", 10);
  s.patch.b[B_VCO2_RANGE] = 92;  // 13 semitones in version 1
  Slot got;
  REQUIRE(readPatchFile(v1(writePatchFile(s)), got));
  CHECK(got.patch.b[B_VCO2_RANGE] == 97);
  CHECK(law::vco2RangeStep(97) == 13);
  const std::string out = writePatchFile(got);
  CHECK(out.substr(0, 18) == "{\n  \"vsx8\": 2,\n  \"");
  Slot again;
  REQUIRE(readPatchFile(out, again));
  CHECK(again.patch.b[B_VCO2_RANGE] == 97);
  CHECK(writePatchFile(again) == out);
  // An unmigrated byte is kept; a version-2 file is not migrated.
  s.patch.b[B_VCO2_RANGE] = 90;
  REQUIRE(readPatchFile(v1(writePatchFile(s)), got));
  CHECK(got.patch.b[B_VCO2_RANGE] == 90);
  s.patch.b[B_VCO2_RANGE] = 92;
  REQUIRE(readPatchFile(writePatchFile(s), got));
  CHECK(got.patch.b[B_VCO2_RANGE] == 92);
  // Every old snap byte keeps its semitone.
  for (int st = 0; st <= 36; ++st) {
    const int old = static_cast<int>(std::floor(st * 255.0 / 36.0 + 0.5));
    INFO("step " << st << " old byte " << old);
    CHECK(migrateVco2RangeV1(static_cast<uint8_t>(old)) == law::vco2RangeSnap(st));
  }
  // A version-1 bank migrates every slot.
  std::unique_ptr<Bank> b(new Bank(defaultBank()));
  b->slots[20].patch.b[B_VCO2_RANGE] = 92;
  b->slots[21].patch.b[B_VCO2_RANGE] = 90;
  b->slots[22].patch.b[B_VCO2_RANGE] = 205;  // old 29 semitones
  std::unique_ptr<Bank> gb(new Bank);
  REQUIRE(readBankFile(v1(writeBankFile(*b)), *gb));
  CHECK(gb->slots[20].patch.b[B_VCO2_RANGE] == 97);
  CHECK(gb->slots[21].patch.b[B_VCO2_RANGE] == 90);
  CHECK(gb->slots[22].patch.b[B_VCO2_RANGE] == 207);
  CHECK(writeBankFile(*gb).substr(0, 18) == "{\n  \"vsx8\": 2,\n  \"");
}

TEST_CASE("AC-D1.2 a version-1 state migrates VCO-2 RANGE", "[state][D1]") {
  Model m = nonDefault();
  m.bank.slots[30].patch.b[B_VCO2_RANGE] = 92;
  m.bank.slots[31].patch.b[B_VCO2_RANGE] = 90;
  m.half[kUpper].patch.b[B_VCO2_RANGE] = 135;  // old +7
  m.half[kLower].patch.b[B_VCO2_RANGE] = 0;
  StateBlob blob;
  serializeState(m, blob);
  CHECK((blob.data[4] | (blob.data[5] << 8)) == 2);
  blob.data[4] = 1;
  blob.data[5] = 0;
  const uint32_t c = crc32(blob.data, blob.size - 4);
  std::memcpy(blob.data + blob.size - 4, &c, 4);  // little-endian
  Rig r(48000.0);
  REQUIRE(r.inst->loadState(blob));
  const Model got = loadedModel(r);
  CHECK(got.bank.slots[30].patch.b[B_VCO2_RANGE] == 97);
  CHECK(got.bank.slots[31].patch.b[B_VCO2_RANGE] == 90);
  CHECK(got.half[kUpper].patch.b[B_VCO2_RANGE] == 133);
  CHECK(got.half[kLower].patch.b[B_VCO2_RANGE] == 0);
  CHECK(got.zoom == m.zoom);
  CHECK(r.display().find("rE") == std::string::npos);
}

TEST_CASE("AC-D4.1 malformed files and the reading rules", "[files][D4]") {
  const std::string good = writePatchFile(slotOf("OK", 10));
  Slot s;
  REQUIRE(readPatchFile(good, s));
  auto bad = [](const std::string& t) {
    Slot x;
    return !readPatchFile(t, x);
  };
  CHECK(bad(""));                                                           // 0 bytes
  CHECK(bad(good + std::string((1u << 20) + 1 - good.size(), ' ')));         // 1 MiB + 1
  CHECK(bad(std::string(good).replace(good.find("\"vsx8\": 2"), 9, "\"vsx8\": 3")));
  CHECK(bad(std::string(good).replace(good.find("\"vsx8\": 2"), 9, "\"vsx8\": 0")));
  {
    std::string t = good;
    const auto a = t.find("    \"lfo_wave\": 0,\n");
    CHECK(bad(t.erase(a, std::strlen("    \"lfo_wave\": 0,\n"))));  // a missing key
  }
  {
    std::string t = good;
    const auto a = t.find("    10,\n");  // the cutoff byte line: 23 bytes
    CHECK(bad(t.erase(a, std::strlen("    10,\n"))));
  }
  CHECK(bad(std::string(good).replace(good.find("    10,\n"), 7, "    256,")));  // a byte of 256
  CHECK(bad(std::string(good).replace(good.find("    10,\n"), 7, "    1.5,")));  // a float
  {
    std::string bank = writeBankFile(defaultBank());
    const auto a = bank.find("\"upper\": 2\n");
    Bank b;
    CHECK(!readBankFile(std::string(bank).replace(a, 10, "\"upper\": 65"), b));  // a preset slot of 65
  }
  // A 20-character name is truncated to 12; an extra key is ignored; a switch of 9 is stored and read as 0.
  {
    std::string t = withName(good, "ABCDEFGHIJKLMNOPQRST");
    t.insert(t.find("\"name\""), "\"extra\": [1, 2, {\"x\": null}],\n  ");
    t.replace(t.find("\"vco1_range\": 1"), 15, "\"vco1_range\": 9");
    Slot x;
    REQUIRE(readPatchFile(t, x));
    CHECK(std::string(x.name.c) == "ABCDEFGHIJKL");
    CHECK(x.patch.w[W_VCO1_RANGE] == 9);
    CHECK(x.patch.sw(W_VCO1_RANGE) == 0);
  }
}

TEST_CASE("AC-D4.2 patch export names", "[files][D4]") {
  CHECK(patchExportName(makeName("BRASS 1")) + ".vsx8" == "BRASS 1.vsx8");
  CHECK(patchExportName(makeName("")) + ".vsx8" == "patch.vsx8");
  CHECK(patchExportName(makeName("___")) + ".vsx8" == "patch.vsx8");
  CHECK(patchExportName(makeName("con")) + ".vsx8" == "con_.vsx8");
  CHECK(patchExportName(makeName("A/B:C")) == "A_B_C");
  CHECK(patchExportName(makeName("LPT9")) == "LPT9_");
}

TEST_CASE("AC-F13.1 names and bank-manager commands (core)", "[files][F13]") {
  CHECK(std::string(normalizeName("\xC3\xA9\xF0\x9F\x98\x80" "abcdefghijklm").c) == "??abcdefghij");
  CHECK(std::string(normalizeName("e\xCC\x81x").c) == "?x");      // e + combining acute: one character after NFC
  CHECK(std::string(normalizeName("A  ").c) == "A");              // trailing spaces removed
  CHECK(std::string(normalizeName("\xD7\xA9\xD7\x9C").c) == "??"); // RTL text
  CHECK(std::string(normalizeName("\xEA\xB0\x80").c) == "?");     // a Hangul syllable
  CHECK(std::string(normalizeName("\xE1\x84\x80\xE1\x85\xA1").c) == "?");  // jamo L + V compose to one syllable

  Rig r(48000.0);
  r.core->model = r.core->firstRun();
  r.cmdPerf(PerfId::MemProtect, 0);
  // .vsx8: the panel half's edit buffer, Manual, CLEAN, DATA CHECK.
  REQUIRE(r.inst->postPatchLoad(slotOf("LOADED", 3), 7));
  r.render(64);
  CHECK(r.core->model.half[kUpper].patch.b[B_VCF_FREQ] == 3);
  CHECK(std::string(r.core->model.half[kUpper].name.c) == "LOADED");
  CHECK(r.core->model.half[kUpper].manual);
  CHECK(!r.core->model.half[kUpper].edited);
  CHECK(r.led(LED_DATA_CHECK));
  Event e;
  bool sawNotice = false;
  while (r.inst->pollEvent(e))
    if (e.type == EvType::Notice && e.c == 7 && e.a == static_cast<uint8_t>(Notice::Done)) sawNotice = true;
  CHECK(sawNotice);
  // .vsx8bank protected / not.
  std::unique_ptr<Bank> nb(new Bank(defaultBank()));
  nb->slots[3].name = makeName("NEW");
  r.cmdPerf(PerfId::MemProtect, 1);
  REQUIRE(r.inst->postBankLoad(*nb, 8));
  r.render(64);
  CHECK(std::string(r.core->model.bank.slots[3].name.c) == "PAD");
  CHECK(r.display() == "__Pr");
  r.cmdPerf(PerfId::MemProtect, 0);
  const Patch editBefore = r.core->model.half[kUpper].patch;
  REQUIRE(r.inst->postBankLoad(*nb, 9));
  r.render(64);
  CHECK(std::string(r.core->model.bank.slots[3].name.c) == "NEW");
  CHECK(r.core->model.half[kUpper].patch == editBefore);  // edit buffers unchanged
  // Rename protected / not; the half on that slot (not Manual) takes the name.

  r.btn(BTN_PATCH1);
  r.btn(BTN_PATCH2);  // slot 2
  Command c;
  c.type = CmdType::Rename;
  c.a = 1;
  const Name nn = normalizeName("\xC3\xA9\xF0\x9F\x98\x80" "abcdefghijklm");
  std::memcpy(c.text, nn.c, kNameMax);
  r.cmdPerf(PerfId::MemProtect, 1);
  r.cmd(c);
  CHECK(std::string(r.core->model.bank.slots[1].name.c) == "BRASS");
  r.cmdPerf(PerfId::MemProtect, 0);
  r.cmd(c);
  CHECK(std::string(r.core->model.bank.slots[1].name.c) == "??abcdefghij");
  CHECK(std::string(r.core->model.half[kUpper].name.c) == "??abcdefghij");
  // Drag row 2 -> 9: patch and name copied, edit buffers and current slots unchanged.
  const HalfBuffer upBefore = r.core->model.half[kUpper];
  c = Command{};
  c.type = CmdType::CopySlot;
  c.a = 1;
  c.b = 8;
  r.cmd(c);
  CHECK(r.core->model.bank.slots[8].name == r.core->model.bank.slots[1].name);
  CHECK(r.core->model.bank.slots[8].patch == r.core->model.bank.slots[1].patch);
  CHECK(r.core->model.half[kUpper].slot == upBefore.slot);
  // Drag a row onto the edit buffer: patch and name, Manual.
  c = Command{};
  c.type = CmdType::SlotToEdit;
  c.a = 4;
  r.cmd(c);
  CHECK(std::string(r.core->model.half[kUpper].name.c) == "BASS");
  CHECK(r.core->model.half[kUpper].manual);
  // Double-click on a preset row recalls it.
  c = Command{};
  c.type = CmdType::RecallPreset;
  c.a = 4;
  r.cmd(c);
  CHECK(r.core->model.perf.keyMode == KM_DUAL);
  // A malformed file: Er.
  c = Command{};
  c.type = CmdType::FileError;
  r.cmd(c);
  CHECK(r.display() == "__Er");
  // An export: DATA CHECK.
  r.seconds(2.5);
  CHECK(!r.led(LED_DATA_CHECK));
  c = Command{};
  c.type = CmdType::ExportDone;
  r.cmd(c);
  r.render(1);
  CHECK(r.led(LED_DATA_CHECK));
}
