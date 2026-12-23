// VSX-8 engine constants.
//
// Every constant decided by the spec (provenance D, SPEC preface) is one named
// value in this file, tagged in its comment. Values with SN, OM, SCH or FW provenance
// that the engine needs are listed too, with their tag, so the whole model can be
// read in one place. SN, OM, SCH and FW values are never changed to make a test pass;
// a retuned D constant carries its old value and the reason here and in
// DECISIONS.md.
#pragma once

#include <cstdint>

namespace vsx8::k {

// ---------------------------------------------------------------- rates (R-E1)
constexpr int kControlStep = 32;                 // host samples per control step (spec, R-E1 / glossary)
constexpr double kCornerClampRatio = 0.45;       // filter corners and VCO frequency clamp at 0.45 x rate (spec)
constexpr double kTauSmoothLfoRate = 0.00025;    // s, B0 smoothing (SCH: C9 0.47 uF x 528 Ohm = 15 kOhm || 560 Ohm posistor || 27 kOhm || ~245 kOhm)
constexpr double kTauSmoothDefault = 0.010;      // s, other bytes (SCH: 1 kOhm, 10 uF)
constexpr double kDenormalOffset = 1e-20;        // added + / - on even / odd control steps (spec, R-E15)

// ---------------------------------------------------------------- slider laws (R-E16)
constexpr double kPotOhm = 10000.0;              // panel pots, 10 kOhm linear (SCH)
constexpr double kPotDelayPullUpOhm = 6800.0;    // LFO DELAY: wiper to the pot supply (SCH: panel C R1)
constexpr double kPotLfoModBaseOhm = 560.0;      // VCO LFO MOD: under the pot (SCH: panel C R3)
constexpr double kPotLfoModLoadOhm = 4700.0;     // VCO LFO MOD: wiper to ground (SCH: panel C R2)
constexpr double kPotEnvModBaseOhm = 560.0;      // VCO ENV MOD: under the pot (SCH: panel C R4)
constexpr double kPotEnvTimePullUpOhm = 4700.0;  // ENV-1/2 A, D, R: wiper to the pot supply (SCH: panel D R1-R6)
constexpr double kOtaSlope = 0.0051704;          // control stage: V_T / 5 V, V_T = 25.852 mV (kT/q at 300 K) (SCH: 2SA1015 common base)
constexpr double kOtaVebFull = 0.1276417;        // control stage: V_EB at full-scale current / 5 V (0.638 V); g(0.5) = 0.38/0.88 (D: knee at 0.12)
constexpr int kOtaNewtonSteps = 8;               // Newton steps of the control-stage solve (R-E16, §9.4)

// ---------------------------------------------------------------- source mix (R-E6)
// The VCO LEVEL shaper of the module controller (service notes p.46, board OPH123A, S/N 202100 up).
constexpr double kMixFullScale = 5.0;            // V, parameter voltage at byte 255 (SCH: "5v / 0v" at the DAC output)
constexpr double kMixSupply = 15.0;              // V, magnitude of the -15 V rail behind R14, R18 and R26 (SCH)
constexpr double kMixR100 = 1e3;                 // Ohm, sample-and-hold to the SOURCE MIX line (SCH)
constexpr double kMixR19 = 39e3, kMixR18 = 120e3, kMixR17 = 56e3;    // VCO-1 half: input, offset, feedback (SCH)
constexpr double kMixR16 = 27e3, kMixR14 = 150e3;                    // VCO-1 half: D1 network (SCH)
constexpr double kMixR20 = 330e3, kMixR21 = 47e3;                    // VCO-2 half: input divider (SCH)
constexpr double kMixR24 = 12e3, kMixR23 = 120e3;                    // VCO-2 half: gain (SCH)
constexpr double kMixR25 = 39e3, kMixR26 = 220e3;                    // VCO-2 half: D2 network (SCH)
constexpr double kMixLineLoad = 1.0 / (1.0 + kMixR100 / kMixR19 + kMixR100 / (kMixR20 + kMixR21));  // 0.9725: R100 loaded by both halves (SCH)
constexpr double kMixDiodeIs = 2.52e-9;          // A, saturation current of D1 and D2 (D: a small-signal silicon diode; the part is a 1S2473)
constexpr double kMixDiodeNVt = 0.045293;        // V, emission coefficient 1.752 x V_T 25.852 mV (D, as above)

// ---------------------------------------------------------------- levels (R-E2)
constexpr double kVcfPassbandGain = 0.4533;      // 68 kOhm / 150 kOhm (SCH)
constexpr double kVcaConstant = 0.662;           // 3 Vp-p at TP6 for a 10 Vp-p square (SN)
constexpr double kOutputFactor = 0.210;          // engine output factor, one voice = -24 dBFS (D)

// ---------------------------------------------------------------- key CV (R-E3)
constexpr double kKeyVoltBase = 1.0;             // V at Kn 0 (SN)
constexpr double kVoltsPerOctave = 1.0;          // (SN)
constexpr double kTuneLowVolts = 3.0;            // computune low point, Kn 24 (SN)
constexpr double kTuneHighVolts = 8.0;           // computune high point, Kn 84 (SN)
constexpr double kDacFullScale = 10.0;           // V (SN)
constexpr double kPortaTauMin = 0.002;           // s, portamento tau at time byte 1..0 (D: 2 ms ... 1.5 s)
constexpr double kPortaTauRatio = 750.0;         // tau_p = kPortaTauMin * ratio^(t/255) (D)

// ---------------------------------------------------------------- VCO (R-E4, R-E5)
constexpr double kVcoRefVolts = 3.75;            // x = (Vv - 3.75) + ... ; Kn 33 (A, 440 Hz at 8') (SN: 1 V/oct, lowest key 1 V)
constexpr double kLowFreqVolts = -7.75;          // LOW FREQ replaces (Vv - 3.75): 2.04 Hz at 8' (D)
constexpr int kVco2RangeCounts = 6;              // VCO-2 RANGE: pot counts per semitone between the octaves (FW 0418, table at 042C)
constexpr int kVco2RangeOctLo[4] = {0, 74, 160, 246};    // first byte of the dead zone at 16', 8', 4', 2' (FW 042C)
constexpr int kVco2RangeOctHi[4] = {7, 93, 179, 255};    // last byte of each dead zone (FW 042C)
constexpr int kVco2RangeOctByte[4] = {0, 85, 170, 255};  // knob snap byte of 16', 8', 4', 2' (OM)
constexpr double kFineCents = 50.0;              // VCO-2 fine +/-50 cents (OM)
constexpr double kBendVcoMaxCents = 1500.0;      // bend VCO at sensitivity 255 (D)
constexpr double kVcoLfoModOct = 1.0;            // full VCO LFO MOD: +/-1 oct (2-octave swing) (SN)
constexpr double kVcoLfoModExponent = 1.5;       // VCO LFO MOD depth = g^1.5 (D: owner's listening, MID STRINGS 2.0 / CHORUS ORGAN 2.2; the circuit is linear in g)
constexpr double kVcoEnvModOct = 3.0;            // full VCO ENV MOD: 3 octaves (SN)
constexpr double kPadVcoOct = 1.0;               // pad (LFO mod VCO) depth at sensitivity 255 (D)
constexpr double kXmodOctAtFive = 1.5;           // cross mod at slider 5: 1.5 octaves per 5 V of VCO-2, +3 octaves for a held-high square (SN: calibration para 10)
constexpr double kPwmDutyCentre = 0.5;           // square at PWM 0 (OM)
constexpr double kPwmDutySpan = 0.4921;          // full PWM: 30 us space at middle C (SN)
constexpr double kPwmDutyMin = 0.0079;           // duty clamp (SN)
constexpr double kPwmDutyMax = 0.9921;           // duty clamp (SN)

// ---------------------------------------------------------------- noise, mix (R-E6)
constexpr int kNoiseDraws = 4;                   // sum of 4 uniform draws per host sample (D)
constexpr double kNoiseScale = 0.289;            // RMS 0.167 (D; from SN "about 5 Vp-p dense peaks")
constexpr double kDcBlockHz = 2.0;               // DC blocker after the mixer (D)

// ---------------------------------------------------------------- HPF (R-E7)
constexpr double kHpfMinHz = 8.0;                // (D)
constexpr double kHpfSpanHz = 3992.0;            // 8 Hz ... 4 kHz, linear in g(u), the control stage of R-E16 (D)

// ---------------------------------------------------------------- VCF (R-E8)
constexpr double kVcfVsat = 1.27;                // stage saturation (SCH: 122 x 52 mV)
constexpr double kVcfVfb = 0.70;                 // feedback saturation (SCH: 67.7 x 52 mV)
constexpr double kVcfFbCouplingHz = 3.4;         // AC coupling of the resonance loop (SCH: 0.47 uF, 100 kOhm)
constexpr double kResCompensation = 0.23;        // g_in = 0.4533 (1 + 0.23 k) (D, VJN6 model)
constexpr double kResMax = 3.8;                  // k = 3.8 g(u) kdev: maximum (D), control stage of R-E16
constexpr double kVcfBaseHz = 36.80;             // fc at byte 0, key follow term 0 (D, from SN span and tuning point)
constexpr double kVcfSpanOct = 8.966;            // cutoff span (SN)
constexpr double kVcfEnvOct = 6.0;               // full VCF ENV MOD (SN)
constexpr double kVcfLfoOct = 3.0;               // VCF LFO MOD depth (D)
constexpr double kVcfPadOct = 3.0;               // pad (LFO mod VCF) depth (D)
constexpr double kVcfBendOct = 3.0;              // bend VCF depth (D)
constexpr double kVcfKeyFollowAt = 191.0;        // byte (slider 7.5) of 1:1 key follow (SN: calibration para 13); full scale 1/g(191/255) = 1.40
constexpr double kVcfMinHz = 10.0;               // cutoff clamp (spec)

// ---------------------------------------------------------------- VCA (R-E9)
constexpr double kTremDepthFull = 1.0;         // VCA LFO MOD at 3: full depth, level 0 at the LFO's negative peak (D, D-075)
constexpr double kTremDepth[4] = {0.0, 0.234 * kTremDepthFull, 0.532 * kTremDepthFull, kTremDepthFull};  // VCA LFO MOD 0..3: depths relative to full (SCH: 47k + 180k, 2 x (47k + 470k), TR18-20)
constexpr double kTremOffset = 1.427;            // IC13 offset against the LFO swing: 3 x R119/R117 = 3 x 390k/820k (SCH, revised board)
constexpr double kVelocityExponent = 0.5;        // vel = (v/127)^0.5 with Velocity -> VCA on (D)
constexpr double kVcaEnvThreshold = 0.06;         // ENV-2 level below which the VCA is shut: 0.6 V of 10 V (D)
constexpr double kVcaLevelScale = 0.9622;         // LEVEL line: R92/(R91 + R92) = 560k/582k (SCH, module controller)
constexpr double kVcaLevelBias = 0.1134;          // LEVEL line: 15 V x R91/(R91 + R92) = 0.567 V, over 5 V (SCH: R92 560k to +15 V)

// ---------------------------------------------------------------- envelopes (R-E10)
constexpr double kEnvAttackMin = 0.001;          // s (SN)
constexpr double kEnvAttackRatio = 6000.0;       // 1 ms ... 6 s (SN: calibration para 20, ATTACK 10 = 6 s, VR22), exponential law (SCH)
constexpr double kEnvDecayMin = 0.001;           // s (SN)
constexpr double kEnvDecayRatio = 12000.0;      // 1 ms ... 12 s (D: scaled with the attack by the one VR22 trim), exponential law (SCH)
constexpr double kEnvAttackTarget = 1.5;         // attack charges toward 1.5, ends at 1.0 (D, IR3R01 model of VJN6)
constexpr double kEnvTimeConstants = 5.0;        // a slider time is five time constants (D)
constexpr double kEnvKeyFollowSemis = 60.0;      // times x 1/(1 + (nk - 36)/60): halved at the top key (D)
constexpr double kFreeLevel = 0.001;             // a voice is free when ENV-2 < 0.001 with the gate off (spec)

// ---------------------------------------------------------------- LFO (R-E11)
constexpr double kLfoMaxHz = 30.0;               // rate at slider 10: 3 cycles in 100 ms (SN, calibration)
constexpr double kLfoSpanOct = 9.8;              // exponential converter span over the slider (SCH: 15 kOhm into the 560 Ohm posistor)
constexpr double kLfoDelayMax = 4.0;             // s, ramp time at slider 10 (SN)
constexpr double kLfoDelayExp = 9.369;           // delay converter: 5 V x 560/(11k + 560) = 0.2422 V on the TR25 pair = 9.369 V_T (SCH, revised board, V_T 25.852 mV)
constexpr double kLfoDelayVr8Offset = 0.0;      // VR8 offset on the TR25 pair, in V_T: at balance (D, D-074; its +/-18 mV range is +/-0.70 V_T)
constexpr int kLfoRandomDraws = 4;               // RANDOM: sum of 4 uniform draws per value (D)
constexpr double kLfoRandomScale = 0.433;        // times the sum: sigma 0.5, then clipped to +/-1 (D)

// ---------------------------------------------------------------- bender, pad (R-E12)
constexpr double kPadRiseSeriesOhm = 3300.0;     // (SCH: bender board R35)
constexpr double kPadRisePotOhm = 500000.0;      // rise-time pot, audio taper (SCH: VR4)
constexpr double kPadRiseFarad = 2.2e-6;         // (SCH: C5)
constexpr double kPadTaperBase = 32.11;          // audio taper A(x) = (b^x - 1)/(b - 1): 15 % at the centre (D)

// ---------------------------------------------------------------- assignment (R-A2)
constexpr double kPoly2SettleSec = 0.008;        // s, POLY 2 chord settle: 8 keyboard scans (FW 110D; scan period D)

// ---------------------------------------------------------------- arpeggio (R-A4)
constexpr double kArpRateRatio = 20.0;           // f = 20^(rate/255) steps/s (SN: 1-20 Hz; law D)
constexpr int kArpTopKn = 60;                     // Kn of the top key (MIDI 96): no transposed step above it (FW 1628)
constexpr int kArpRandomDraws = 256;              // RANDOM: draws per step before octave 0 is taken (D: bounds render(), §9.4; R-A4; (3/4)^256 at range 4)

// ---------------------------------------------------------------- voice variation (R-E14), full deviations (D)
constexpr double kVarScale = 0.001;              // S = 1 +/- 0.1 %
constexpr double kVarOffsetCents = 10.0;         // O
constexpr double kVarTauH = 0.3e-6;              // s, tau_h
constexpr double kVarPostTuneCents = 2.0;        // P
constexpr double kVarDuty = 0.01;                // duty centre
constexpr double kVarLevel = 0.03;               // lv
constexpr double kVarCutoffCents = 20.0;         // cdev
constexpr double kVarRes = 0.03;                 // kdev
constexpr double kVarGainDb = 0.5;               // gdev
constexpr double kVarEnvTime = 0.05;             // envelope times
constexpr double kVarLfoRate = 0.015;            // ldev

// ---------------------------------------------------------------- generator seeds (R-E14)
constexpr uint32_t kSeedVariation = 0x564A5038u;
constexpr uint32_t kSeedTune = 0x54554E45u;
constexpr uint32_t kSeedNoiseUpper = 0x4E4F4955u;
constexpr uint32_t kSeedNoiseLower = 0x4E4F494Cu;
constexpr uint32_t kSeedLfoUpper = 0x52414E55u;
constexpr uint32_t kSeedLfoLower = 0x52414E4Cu;
constexpr uint32_t kSeedArp = 0x41525047u;

}  // namespace vsx8::k
