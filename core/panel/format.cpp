#include "panel/format.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "jp/constants.h"
#include "jp/mathfn.h"

namespace vjp8 {

namespace {

std::string fixed(double x, int decimals) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", decimals, x);
  std::string s(buf);
  if (s == "-0" || s.rfind("-0.", 0) == 0) {  // no negative zero
    bool allZero = true;
    for (char c : s)
      if (c >= '1' && c <= '9') allZero = false;
    if (allZero) s.erase(0, 1);
  }
  return s;
}

std::string signedFixed(double x, int decimals) {
  std::string s = fixed(x, decimals);
  bool zero = true;
  for (char c : s)
    if (c >= '1' && c <= '9') zero = false;
  if (!zero && s[0] != '-') s = "+" + s;
  return s;
}

int roundInt(double x) { return static_cast<int>(fm::roundHalfUp(x)); }

// Hz with three significant digits.
std::string hz(double f) {
  if (f <= 0.0) return "0 Hz";
  int e = static_cast<int>(std::floor(fm::log2(f) / 3.32192809488736234787));
  // correct the exponent against representation errors
  double p = 1.0;
  for (int i = 0; i < (e < 0 ? -e : e); ++i) p *= 10.0;
  double scale = e < 0 ? 1.0 / p : p;
  if (f >= scale * 10.0) {
    ++e;
    scale *= 10.0;
  } else if (f < scale) {
    --e;
    scale /= 10.0;
  }
  const double unit = scale / 100.0;  // the third significant digit
  double r = fm::roundHalfUp(f / unit) * unit;
  if (r >= scale * 10.0) ++e;  // rounding carried into a new digit
  const int decimals = e >= 2 ? 0 : 2 - e;
  return fixed(r, decimals) + " Hz";
}

std::string seconds(double s) {
  if (s < 1.0) return std::to_string(roundInt(s * 1000.0)) + " ms";
  return fixed(s, 2) + " s";
}

std::string db(double gain) {
  if (gain <= 0.0) return "-inf dB";
  return signedFixed(20.0 * fm::log2(gain) / 3.32192809488736234787, 1) + " dB";
}

std::string pct(double x) { return std::to_string(roundInt(x * 100.0)) + " %"; }
std::string oct(double x) { return fixed(x, 2) + " oct"; }
std::string swingCents(double x) { return "\xC2\xB1" + fixed(x, 1) + " cents"; }  // "±"
std::string swingOct(double x) { return "\xC2\xB1" + oct(x); }

double fineCents(int b) {
  double c = (b - 128.0) * k::kFineCents / 127.0;
  return c < -k::kFineCents ? -k::kFineCents : (c > k::kFineCents ? k::kFineCents : c);
}

std::string balanceText(int b) {
  if (b < 128) return "L " + std::to_string(roundInt((128.0 - b) * 100.0 / 128.0)) + " %";
  if (b == 128) return "CENTER";
  return "U " + std::to_string(roundInt((b - 128.0) * 100.0 / 127.0)) + " %";
}

int clampByte(double x) {
  const int v = roundInt(x);
  return v < 0 ? 0 : (v > 255 ? 255 : v);
}

const char* const kSwitchNames[kNumSwitches][4] = {
    {"SINE", "SAW", "SQUARE", "RANDOM"}, {"VCO-1", "BOTH", "VCO-2", nullptr}, {"LFO", "MANUAL", "ENV-1", nullptr},
    {"16'", "8'", "4'", "2'"},          {"TRIANGLE", "SAW", "PULSE", "SQUARE"}, {"OFF", "ON", nullptr, nullptr},
    {"NORMAL", "LOW FREQ", nullptr, nullptr}, {"SINE", "SAW", "PULSE", "NOISE"}, {"-12 dB", "-24 dB", nullptr, nullptr},
    {"ENV-1", "ENV-2", nullptr, nullptr}, {"0", "1", "2", "3"}, {"OFF", "ON", nullptr, nullptr},
    {"NORMAL", "INVERTED", nullptr, nullptr}, {"OFF", "ON", nullptr, nullptr}};

}  // namespace

std::string valueText(Ctl c, int b) {
  const int i = static_cast<int>(c);
  if (i == B_VCO2_RANGE) {
    const int s = roundInt(b * 36.0 / 255.0) - 12;
    return s > 0 ? "+" + std::to_string(s) : std::to_string(s);
  }
  if (i == B_VCO2_FINE || c == Ctl::Tune) return signedFixed(fineCents(b), 1);
  if (c == Ctl::Balance) return balanceText(b);
  return fixed(b / 25.5, 1);
}

std::string engineText(Ctl c, int b) {
  const double x = b / 255.0;
  switch (c) {
    case Ctl::Volume: return db(x * x);
    case Ctl::Balance: return balanceText(b);
    case Ctl::ArpRate: return fixed(fm::pow(k::kArpRateRatio, x), 2) + " steps/s";
    case Ctl::Tune: return signedFixed(fineCents(b), 1) + " cents";
    case Ctl::BendVco: return swingCents(k::kBendVcoMaxCents * x);
    case Ctl::BendVcf: return swingOct(k::kVcfBendOct * x);
    case Ctl::ModVco: return swingCents(1200.0 * k::kPadVcoOct * x);
    case Ctl::ModVcf: return swingOct(k::kVcfPadOct * x);
    case Ctl::ModRise: return seconds(k::kPadRiseMax * x);
    case Ctl::Porta: return b == 0 ? "off" : seconds(k::kPortaTauMin * fm::pow(k::kPortaTauRatio, x));
    case Ctl::Count: return "";
    default: break;
  }
  switch (static_cast<int>(c)) {
    case B_LFO_RATE: return hz(k::kLfoMinHz * fm::pow(k::kLfoRatio, x));
    case B_LFO_DELAY: return seconds(k::kLfoDelayMax * x);
    case B_VCO_LFO: return swingCents(1200.0 * k::kVcoLfoModOct * x);
    case B_VCO_ENV: return "+" + oct(k::kVcoEnvModOct * x);
    case B_PWM: return pct(k::kPwmDutyCentre + k::kPwmDutySpan * x);
    case B_XMOD: return swingOct(k::kXmodOct * x);
    case B_VCO2_RANGE: {
      const int s = roundInt(b * 36.0 / 255.0) - 12;
      if (s == -12) return "16'";
      if (s == 0) return "8'";
      if (s == 12) return "4'";
      if (s == 24) return "2'";
      return valueText(c, b);
    }
    case B_VCO2_FINE: return signedFixed(fineCents(b), 1) + " cents";
    case B_MIX:
      return "VCO-1 " + std::to_string(roundInt((1.0 - x) * 100.0)) + " % \xC2\xB7 VCO-2 " +
             std::to_string(roundInt(x * 100.0)) + " %";
    case B_HPF: return hz(k::kHpfMinHz + k::kHpfSpanHz * x);
    case B_VCF_FREQ: return hz(k::kVcfBaseHz * fm::exp2(k::kVcfSpanOct * x));
    case B_VCF_RES: return fixed(x > 0.0 ? k::kResMax * fm::pow(x, k::kResExponent) : 0.0, 2);
    case B_VCF_ENV: return oct(k::kVcfEnvOct * x);
    case B_VCF_LFO: return swingOct(k::kVcfLfoOct * x);
    case B_VCF_KF: return pct(k::kVcfKeyFollowMax * x);
    case B_VCA_LEVEL: return db(x);
    case B_ENV1_A:
    case B_ENV2_A: return seconds(k::kEnvAttackMin * fm::pow(k::kEnvAttackRatio, x));
    case B_ENV1_D:
    case B_ENV1_R:
    case B_ENV2_D:
    case B_ENV2_R: return seconds(k::kEnvDecayMin * fm::pow(k::kEnvDecayRatio, x));
    case B_ENV1_S:
    case B_ENV2_S: return pct(x);
    default: return "";
  }
}

int parseTyped(Ctl c, const std::string& raw) {
  std::string t;
  for (char ch : raw)
    if (!std::isspace(static_cast<unsigned char>(ch))) t.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
  if (!t.empty() && t.back() == '%') t.pop_back();
  if (c == Ctl::Balance) {
    if (t == "CENTER" || t == "C") return 128;
    if (!t.empty() && (t[0] == 'L' || t[0] == 'U')) {
      char* end = nullptr;
      const double n = std::strtod(t.c_str() + 1, &end);
      if (end == t.c_str() + 1 || *end) return -1;
      const double pctv = n < 0 ? 0 : (n > 100 ? 100 : n);
      return t[0] == 'L' ? clampByte(128.0 - pctv * 128.0 / 100.0) : clampByte(128.0 + pctv * 127.0 / 100.0);
    }
  }
  if (t.empty()) return -1;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end == t.c_str() || *end) return -1;
  if (v != v) return -1;  // NaN
  const int i = static_cast<int>(c);
  if (i == B_VCO2_RANGE) {
    int s = roundInt(v);
    s = s < -12 ? -12 : (s > 24 ? 24 : s);
    return roundInt((s + 12) * 255.0 / 36.0);
  }
  if (i == B_VCO2_FINE || c == Ctl::Tune) {
    // the byte whose cents are nearest to the typed value
    int best = 0;
    double bestErr = 1e9;
    for (int b = 0; b < 256; ++b) {
      const double err = std::fabs(fineCents(b) - v);
      if (err < bestErr) {
        bestErr = err;
        best = b;
      }
    }
    return best;
  }
  return clampByte(v * 25.5);
}

const char* switchValueName(int f, int v) {
  if (f < 0 || f >= kNumSwitches || v < 0 || v >= kSwitchPositions[f]) return "";
  return kSwitchNames[f][v];
}

int switchValueCount(int f) { return f >= 0 && f < kNumSwitches ? kSwitchPositions[f] : 0; }

}  // namespace vjp8
