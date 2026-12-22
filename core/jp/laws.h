// The engine's control laws (SPEC §7.1): how a patch byte or performance byte becomes the engine
// quantity it controls. The engine computes its control values through these functions, so the
// tooltip values (R-P4, core/panel/format.cpp) can be checked against the engine's own mapping
// (AC-P4.1). The argument of every law is the voltage byte as a double (the engine passes the
// smoothed voltage byte Vns, R-E16); callers that start from a stored byte go through law::volt.
// Each function keeps the exact arithmetic the engine used inline.
#pragma once

#include "jp/constants.h"
#include "jp/mathfn.h"
#include "vsx8/types.h"

namespace vsx8::law {

inline double clamp(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

// ---------------------------------------------------------------- slider laws (R-E16)
// Pot stage: slider travel x = byte/255 -> wiper voltage u as a fraction of full scale; u(1) = 1.
inline double potPullUp(double x, double pullUpOhm) {  // wiper pulled up to the pot supply
  const double rb = k::kPotOhm * x, rt = k::kPotOhm * (1.0 - x);
  const double rtp = rt * pullUpOhm / (rt + pullUpOhm);
  return rb / (rb + rtp);
}
inline double potBase(double x, double baseOhm) {  // a resistor under the pot
  return (baseOhm + k::kPotOhm * x) / (baseOhm + k::kPotOhm);
}
inline double potLoaded(double x, double baseOhm, double loadOhm) {  // resistor under the pot, wiper loaded to ground
  const double rb = baseOhm + k::kPotOhm * x, rt = k::kPotOhm * (1.0 - x);
  const double par = rb * loadOhm / (rb + loadOhm);
  return par / (rt + par);
}
// Control stage (R-E16): the OTA's control current from a common-base PNP whose emitter is fed through
// a resistor. With x = I R / 5 V and the drive v (fraction of 5 V): v = x + n ln(1 + x/s), n = V_T / 5 V.
// s makes x = 1 - kOtaVebFull at v = 1.
// Computed once, on first use (0.1.2): the same expression, so the same value as before.
inline double otaS() {
  static const double s = (1.0 - k::kOtaVebFull) / (fm::exp(k::kOtaVebFull / k::kOtaSlope) - 1.0);
  return s;
}
// x(v) of v = x + n ln(1 + x/s) by Newton's method on w = ln(1 + x/s): the residual s (e^w - 1) + n w - v
// is convex and increasing in w, and both start values are above the root, so the steps fall
// monotonically onto it. Also solves the diodes of the source-mix shaper (R-E6).
inline double kneeX(double v, double n, double s) {
  if (v <= 0.0) return 0.0;
  const double wLog = fm::log(1.0 + v / s), wLin = v / n;
  double w = wLog < wLin ? wLog : wLin;
  for (int i = 0; i < k::kOtaNewtonSteps; ++i) {
    const double e = fm::exp(w);
    w -= (s * (e - 1.0) + n * w - v) / (s * e + n);
  }
  // For v below about 5.7e-19, v - n w is rounding noise and can fall just below 0; clamp it.
  const double x = v - n * w;
  return x < 0.0 ? 0.0 : x;
}
inline double otaX(double v) { return kneeX(v, k::kOtaSlope, otaS()); }
// g(u): 0 at u <= 0, exactly 1 at u >= 1, never negative.
inline double ota(double u) { return u >= 1.0 ? 1.0 : otaX(u) / (1.0 - k::kOtaVebFull); }

// Voltage byte Vn = 255 u(Bn/255) of patch byte `field` (R-E16). A plain pot returns the byte itself, bit for bit.
inline double volt(int field, double byte) {
  switch (field) {
    case B_ENV1_A: case B_ENV1_D: case B_ENV1_R:
    case B_ENV2_A: case B_ENV2_D: case B_ENV2_R:
      return 255.0 * potPullUp(byte / 255.0, k::kPotEnvTimePullUpOhm);
    case B_LFO_DELAY: return 255.0 * potPullUp(byte / 255.0, k::kPotDelayPullUpOhm);
    case B_VCO_LFO: return 255.0 * potLoaded(byte / 255.0, k::kPotLfoModBaseOhm, k::kPotLfoModLoadOhm);
    case B_VCO_ENV: return 255.0 * potBase(byte / 255.0, k::kPotEnvModBaseOhm);
    default: return byte;
  }
}

// ---------------------------------------------------------------- LFO (R-E11)
inline double lfoRateHz(double b) { return k::kLfoMaxHz * fm::exp2(-k::kLfoSpanOct * (1.0 - b / 255.0)); }  // before ldev
inline double lfoDelaySec(double b) {  // ramp time Td: differential-pair converter, 4 s at slider 10 (R-E11)
  return k::kLfoDelayMax * (1.0 + fm::exp(k::kLfoDelayExp * (b / 255.0) + k::kLfoDelayVr8Offset)) /
         (1.0 + fm::exp(k::kLfoDelayExp + k::kLfoDelayVr8Offset));
}
inline double lfoDelayGain(double t, double td) { return ota(t < td ? t / td : 1.0); }  // g_delay at time t after the trigger

// ---------------------------------------------------------------- VCO (R-E4, R-E5)
inline double vcoLfoModOct(double b) {  // peak, per unit LFO: g^1.5 (R-E4, D)
  const double g = ota(b / 255.0);
  return g > 0.0 ? k::kVcoLfoModOct * fm::pow(g, k::kVcoLfoModExponent) : 0.0;
}
inline double vcoEnvModOct(double b) { return k::kVcoEnvModOct * ota(b / 255.0); }  // per unit ENV-1
inline double xmodOct(double b) {  // per 5 V of VCO-2
  static const double g5 = ota(0.5);  // the anchor, computed once (0.1.2)
  return k::kXmodOctAtFive * ota(b / 255.0) / g5;
}
// VCO-2's waveform w2 (R-E5) as its voltage from 0 V, in units of 5 V: saw and pulse run 0..+10 V,
// sine and noise are +/-5 V (R-E4).
inline double xmodLevel(int wave2, double w2) { return wave2 == 1 || wave2 == 2 ? w2 + 1.0 : w2; }
inline double pwmDutySpan(double b) { return k::kPwmDutySpan * ota(b / 255.0); }    // duty above the centre at cv = g(b/255)
inline double pwmDuty(double b) { return k::kPwmDutyCentre + pwmDutySpan(b); }   // MANUAL duty, no deviation
// VCO-2 RANGE (R-E3, FW 0418): the knob's semitone step s = 0..36 for byte b. Dead zones at the
// octaves, one step per kVco2RangeCounts counts between them.
inline int vco2RangeStep(int b) {
  b = b < 0 ? 0 : (b > 255 ? 255 : b);
  for (int o = 0; o < 4; ++o) {
    if (b > k::kVco2RangeOctHi[o]) continue;
    if (b >= k::kVco2RangeOctLo[o]) return 12 * o;
    return 12 * (o - 1) + 1 + (b - k::kVco2RangeOctHi[o - 1] - 1) / k::kVco2RangeCounts;
  }
  return 36;
}
// The knob's snap byte of step s (§5.2): the footage bytes at the octaves, else the centre of the
// step's zone (rounded up).
inline int vco2RangeSnap(int s) {
  s = s < 0 ? 0 : (s > 36 ? 36 : s);
  const int o = s / 12, n = s % 12;
  if (n == 0) return k::kVco2RangeOctByte[o];
  return k::kVco2RangeOctHi[o] + 1 + (n - 1) * k::kVco2RangeCounts + k::kVco2RangeCounts / 2;
}
inline double vco2RangeSemis(double b) { return vco2RangeStep(static_cast<int>(fm::roundHalfUp(b))) - 12.0; }
inline double fineCents(double b) { return clamp((b - 128.0) * k::kFineCents / 127.0, -k::kFineCents, k::kFineCents); }

// ---------------------------------------------------------------- mixer, HPF (R-E6, R-E7)
// The VCO LEVEL shaper (R-E6): the SOURCE MIX line voltage vm becomes two level voltages, VCO-1's
// falling and VCO-2's rising. a is a line without its diode; e > 0 is the voltage that makes the
// diode conduct, and x the part of it across the loop resistance, which pulls the line down.
inline double mixLineV(double b) { return k::kMixFullScale * k::kMixLineLoad * (b / 255.0); }
inline double mixLevel1V(double b) {
  const double a = k::kMixSupply * k::kMixR17 / k::kMixR18 - mixLineV(b) * k::kMixR17 / k::kMixR19;
  const double r = k::kMixR16 / k::kMixR14, loop = k::kMixR16 + k::kMixR17;
  const double e = a - k::kMixSupply * r;
  return a - kneeX(e, k::kMixDiodeNVt * (1.0 + r), k::kMixDiodeIs * loop) * k::kMixR17 / loop;
}
inline double mixLevel2V(double b) {
  const double vp = mixLineV(b) * k::kMixR21 / (k::kMixR20 + k::kMixR21);
  const double a = vp * (1.0 + k::kMixR23 / k::kMixR24);
  const double r = k::kMixR25 / k::kMixR26, loop = k::kMixR25 + k::kMixR23;
  const double e = a - vp * (1.0 + r) - k::kMixSupply * r;
  return a - kneeX(e, k::kMixDiodeNVt * (1.0 + r), k::kMixDiodeIs * loop) * k::kMixR23 / loop;
}
// Each gain relative to its own end stop, as the trimmers VR13 and VR15 set it. The end-stop values
// are computed once; updateHalfLaws calls both in the priming control step, so render() never does.
inline double mixVco1(double b) {
  static const double full = otaX(mixLevel1V(0.0) / k::kMixFullScale);
  return otaX(mixLevel1V(b) / k::kMixFullScale) / full;
}
inline double mixVco2(double b) {
  static const double full = otaX(mixLevel2V(255.0) / k::kMixFullScale);
  return otaX(mixLevel2V(b) / k::kMixFullScale) / full;
}
inline double hpfHz(double b) { return k::kHpfMinHz + k::kHpfSpanHz * ota(b / 255.0); }

// ---------------------------------------------------------------- VCF (R-E8)
inline double vcfFreqOct(double b) { return k::kVcfSpanOct * b / 255.0; }   // octaves above kVcfBaseHz
inline double vcfFreqHz(double b) { return k::kVcfBaseHz * fm::exp2(vcfFreqOct(b)); }  // note 60, no modulation
inline double resK(double b) { return k::kResMax * ota(clamp(b / 255.0, 0.0, 1.0)); }  // before kdev
inline double vcfEnvOct(double b) { return k::kVcfEnvOct * ota(b / 255.0); }
inline double vcfLfoOct(double b) { return k::kVcfLfoOct * ota(b / 255.0); }
inline double vcfKeyFollow(double b) {  // octaves per octave, 1 at 191
  static const double gAt = ota(k::kVcfKeyFollowAt / 255.0);  // computed once (0.1.2)
  return ota(b / 255.0) / gAt;
}

// ---------------------------------------------------------------- VCA, envelopes (R-E9, R-E10)
inline double vcaLevelGain(double b) {  // before kVcaConstant: biased input network, knee near byte 2 (R-E9)
  // Computed once (0.1.2), before the early return, so the priming control step in prepare() initialises
  // it (INIT has VCA LEVEL 255) and render() never takes the first-use guard (R-E15).
  static const double xFull = otaX(k::kVcaLevelScale + k::kVcaLevelBias);
  if (b >= 255.0) return 1.0;
  return otaX(k::kVcaLevelScale * (b / 255.0) + k::kVcaLevelBias) / xFull;
}
inline double envAttackSec(double b) { return k::kEnvAttackMin * fm::pow(k::kEnvAttackRatio, b / 255.0); }
inline double envDecaySec(double b) { return k::kEnvDecayMin * fm::pow(k::kEnvDecayRatio, b / 255.0); }  // D and R
inline double envSustain(double b) { return b / 255.0; }
inline double vcaEnvGain(double e2) { return e2 > k::kVcaEnvThreshold ? (e2 - k::kVcaEnvThreshold) / (1.0 - k::kVcaEnvThreshold) : 0.0; }
inline double tremGain(double depth, double gDelay, double lfo) {  // full wave with an offset (R-E9)
  return 1.0 - depth * (k::kTremOffset - gDelay * lfo) / (1.0 + k::kTremOffset);
}

// ---------------------------------------------------------------- performance (R-E12, R-E13, R-A4, R-E3)
inline double volumeGain(double b) { return (b / 255.0) * (b / 255.0); }
inline double balanceLowerGain(double b) {  // in DUAL and SPLIT
  const double g = (255.0 - b) / 127.0;
  return g < 1.0 ? g : 1.0;
}
inline double balanceUpperGain(double b) {
  const double g = b / 128.0;
  return g < 1.0 ? g : 1.0;
}
inline double arpRateHz(double b) { return fm::pow(k::kArpRateRatio, b / 255.0); }  // steps/s
inline double bendVcoCents(double b) { return k::kBendVcoMaxCents * (b / 255.0); }  // at full lever
inline double bendVcfOct(double b) { return k::kVcfBendOct * (b / 255.0); }
inline double padVcoOct(double b) { return k::kPadVcoOct * (b / 255.0); }  // peak, per unit LFO, pad fully up
inline double padVcfOct(double b) { return k::kVcfPadOct * (b / 255.0); }
inline double padTaper(double x) { return (fm::pow(k::kPadTaperBase, x) - 1.0) / (k::kPadTaperBase - 1.0); }
inline double padTauSec(double b) { return (k::kPadRiseSeriesOhm + k::kPadRisePotOhm * padTaper(b / 255.0)) * k::kPadRiseFarad; }
inline double padRiseSec(double b) { return 3.0 * padTauSec(b); }  // tooltip: time to 95 %
inline bool portaBypassed(double b) { return b == 0.0; }
inline double portaTauSec(double b) { return k::kPortaTauMin * fm::pow(k::kPortaTauRatio, b / 255.0); }

}  // namespace vsx8::law
