// The sound engine (SPEC §7.1): 8 voices in two halves of four, each half with
// its own LFO, noise source and smoothed patch voltages.
#pragma once

#include <cstdint>
#include <vector>

#include "jp/constants.h"
#include "jp/decimator.h"
#include "jp/mathfn.h"
#include "vjp8/types.h"

namespace vjp8 {

// What the engine reads from the model at every control step.
struct EngineInputs {
  const Patch* patch[2] = {nullptr, nullptr};  // per half: the edit buffer it plays (WHOLE: both Upper)
  const Perf* perf = nullptr;
  const Settings* settings = nullptr;
};

#ifdef VJP8_TEST_BUILD
// Test-build signal points (SPEC §9.4 Test builds).
enum TapPoint : int {
  TAP_MIXER = 0,   // mixer output, before the DC blocker
  TAP_HPF_IN,      // HPF input, after the DC blocker
  TAP_VCF_IN,      // VCF input = HPF output
  TAP_VCF_OUT24,   // VCF -24 dB output (stage 4)
  TAP_VCF_OUT12,   // VCF -12 dB output (stage 2)
  TAP_VOICE_OUT,   // voice output, after the VCA
  TAP_COUNT
};

struct VoiceTaps {
  int injectPoint = -1;                 // TapPoint where the injected signal replaces the voice's signal
  const std::vector<double>* inject = nullptr;
  size_t injectPos = 0;                 // next oversampled sample to inject
  std::vector<double>* capture[TAP_COUNT] = {};  // appended per oversampled sample when set
};
#endif

struct Vco {
  // Phase and band-limiting.
  double phase = 0.0;
  double pend = 0.0;     // band-limited output of the previous oversampled sample
  double naive = 0.0;    // naive waveform value at the previous oversampled sample (cross-mod source)
  double freq = 0.0;     // frequency of the last oversampled sample, Hz
  // Key CV line (R-E3).
  double W = 1.0 / 12.0;
  double T = 8.0;
  double vdac = 0.0;     // DAC voltage for the voice's Kn
  double vlag = 0.0;     // lagged key voltage Vv (control rate)
  // Deviations (R-E14).
  double S = 1.0, O = 0.0, tauH = 0.0, P = 0.0, lv = 1.0;
  // Control-rate pitch components, previous and current control step.
  double xPrev = 0.0, xCur = 0.0;          // octaves: key voltage, range, fine, tune, bend, LFO, pad
  double envPrev = 0.0, envCur = 0.0;      // octaves per unit e1s (VCO ENV MOD, destination-gated)
#ifdef VJP8_TEST_BUILD
  bool forceFreq = false;
  double forcedFreq = 0.0;
  double cycles = 0.0;   // accumulated phase increments (mean frequency over any interval)
#endif
};

struct Env {
  enum Stage : uint8_t { Idle, Attack, Decay, Release };
  double e = 0.0;        // level at the current host sample
  double ePrev = 0.0;    // level at the previous host sample
  Stage stage = Idle;
  double cA = 1.0, cD = 1.0, cR = 1.0;  // per-sample coefficients, set per control step
  double sus = 0.0;
  double timeDev = 1.0;  // R-E14 multiplier of TA, TD, TR
#ifdef VJP8_TEST_BUILD
  bool force = false;
  double forced = 0.0;
#endif
};

struct Voice {
  Vco vco[2];
  Env env[2];
  bool gate = false;
  int kn = 24;                // key number being played
  double vk = 3.0;            // lagged nominal key voltage Vk
  bool started = false;       // a first note after prepare() has been played (portamento bypass)
  bool firstPending = false;  // the first note's pitch has not reached a control step yet
  bool damped = false;        // POLY 2 damped release until the next gate-on
  double vel = 1.0;           // velocity gain (R-E9)
  // Deviations (R-E14).
  double ddev = 0.0, cdev = 0.0, kdev = 1.0, gdev = 1.0;
  // Control-rate values, previous and current (linearly interpolated per oversampled sample).
  double xmodPrev = 0.0, xmodCur = 0.0;     // cross-mod depth, octaves per unit w2
  double dutyPrev = 0.5, dutyCur = 0.5;     // duty without the ENV-1 term
  double pwmEnvPrev = 0.0, pwmEnvCur = 0.0; // duty per unit e1s (PWM mode ENV-1)
  double mix1Prev = 1.0, mix1Cur = 1.0, mix2Prev = 0.0, mix2Cur = 0.0;  // source-mix gains of VCO-1 and VCO-2
  double hpfGPrev = 0.0, hpfGCur = 0.0;     // HPF TPT coefficient g
  double fcExpPrev = 0.0, fcExpCur = 0.0;   // cutoff exponent without the envelope term
  double fcEnvPrev = 0.0, fcEnvCur = 0.0;   // cutoff octaves per unit selected envelope
  double kPrev = 0.0, kCur = 0.0;           // resonance k
  double vcaPrev = 0.0, vcaCur = 0.0;       // VCA gain without e2
  // Host-rate values.
  double vcfGPrevHost = 0.0, vcfGHost = 0.0;  // VCF TPT g at the previous and current host sample
  double fc = 0.0;                            // cutoff at the current host sample, Hz
  double k = 0.0;                             // resonance of the current step
  double e1s = 0.0;                           // signed ENV-1 of the current host sample
  double nk = 60.0;                           // key note
  // Filter states.
  double dcS = 0.0;
  double hpfS = 0.0;
  double vcfS[4] = {0.0, 0.0, 0.0, 0.0};
  double vcfT[4] = {1.0, 1.0, 1.0, 1.0};      // tanh(z)/z of each stage from the previous sample
  double fbS = 0.0;                           // 3.4 Hz feedback coupling state
  double y[5] = {0.0, 0.0, 0.0, 0.0, 0.0};    // u0, y1..y4 of the last sample
  double out = 0.0;                           // voice output of the last oversampled sample
#ifdef VJP8_TEST_BUILD
  VoiceTaps taps;
  bool forceGate = false;
  bool forcedGate = false;
  bool resSwitch = false;  // the service notes' factory switch: k forced to resSwitchK
  double resSwitchK = 0.0;
#endif
};

// Law values that depend only on the half, computed once per control step by Engine::updateHalfLaws
// with exactly the expressions updateVoiceControl and updateEnvCoefficients used per voice (0.1.2).
struct HalfLaws {
  double vcoLfoOct = 0.0;  // law::vcoLfoModOct(s[B_VCO_LFO])
  double vcoEnvOct = 0.0;  // law::vcoEnvModOct(s[B_VCO_ENV])
  double vco2Range = 0.0;  // law::vco2RangeSemis(s[B_VCO2_RANGE]) / 12.0
  double vco2Fine = 0.0;   // law::fineCents(s[B_VCO2_FINE])
  double xmodOct = 0.0;    // law::xmodOct(s[B_XMOD])
  double pwSpan = 0.0;     // law::pwmDutySpan(s[B_PWM])
  double mix1 = 0.0;       // law::mixVco1(s[B_MIX])
  double mix2 = 0.0;       // law::mixVco2(s[B_MIX])
  double hpfG = 0.0;       // fm::tan(fm::kPi * fh / fsOs), fh the clamped law::hpfHz(s[B_HPF])
  double vcfFreqOct = 0.0; // law::vcfFreqOct(s[B_VCF_FREQ])
  double vcfLfoOct = 0.0;  // law::vcfLfoOct(s[B_VCF_LFO])
  double vcfKf = 0.0;      // law::vcfKeyFollow(s[B_VCF_KF])
  double vcfEnvOct = 0.0;  // law::vcfEnvOct(s[B_VCF_ENV])
  double resK = 0.0;       // law::resK(s[B_VCF_RES]), before the voice's kdev
  double trem = 1.0;       // law::tremGain(k::kTremDepth[p.sw(W_VCA_LFO)], hd.gDelay, hd.lfo)
  double vcaLevel = 0.0;   // law::vcaLevelGain(s[B_VCA_LEVEL])
  double envA[2] = {};     // law::envAttackSec(s[base]) for ENV-1, ENV-2, before the voice's multiplier
  double envD[2] = {};     // law::envDecaySec(s[base + 1])
  double envR[2] = {};     // law::envDecaySec(s[base + 3])
  double envS[2] = {};     // law::envSustain(s[base + 2])
};

struct HalfDsp {
  Patch ctl = {};                 // the half's patch as taken at the last control boundary
  double smooth[kNumBytes] = {};  // smoothed voltage bytes Vns (R-E16)
  double lfoPhase = 0.0;
  double lfo = 0.0;               // LFO value of the current control step
  double lfoRandom = 0.0;         // held random value
  double ldev = 1.0;
  double delayTime = 0.0;         // s since the last trigger
  bool delayTriggered = false;    // a trigger has happened since prepare()
  double gDelay = 1.0;
  HalfLaws law;                   // this control step's half-wide law values (0.1.2)
  double noise = 0.0;             // noise value of the current host sample
  fm::XorShift32 noiseGen;
  fm::XorShift32 lfoGen;
};

class Engine {
 public:
  Engine();

  // Allocates for every setting and both oversampling factors; then resets. `in` must outlive the engine.
  void prepare(double hostRate, const EngineInputs& in);
  // prepare() without allocation: voices stop, generators reseed, deviations are
  // redrawn and computune runs its two passes (R-E14, F-1). State is kept.
  // restartCounter: prepare() starts the absolute sample counter at 0; a settings-triggered
  // reset keeps it running, so queued events keep their positions (R-E1).
  void reset(bool restartCounter = true);

  // Renders n host samples. The caller splits blocks at control boundaries:
  // controlStep() is called at every boundary before the samples that follow it.
  void controlStep();
  void renderSamples(float* left, float* right, int n);

  // Voice control from the assigner (applied at a control boundary).
  void noteOn(int voice, int kn, double velGain);   // gate-on from the current level, with pitch Kn
  void setPitch(int voice, int kn);                 // pitch change without retrigger
  void gateOff(int voice);
  void setDamped(int voice, bool damped);
  void allSoundOff();                               // both envelopes of every voice to 0 at once
  void triggerDelay(int half);                      // LFO delay trigger (R-E11)

  // Bender and pad (R-E12).
  void setLever(double v) { lever_ = v; }
  void setPadHeld(bool held);

  // Computune (R-E3).
  void computunePass();
  // Computune passes run since construction (published in the snapshot: F-1 "computune has run").
  uint32_t computunePasses() const { return tunePasses_; }
  void resetTuneLines();
  void drawPostTuneOffsets();
  double deviationCents(const Vco& v, double volts, int kn) const;
  double vdacFor(const Vco& v, int kn) const;

  int latencySamples() const;
  // R-E9 velocity gain: (velocity/127)^0.5 with Velocity -> VCA on, else 1.
  static double velocityGain(int velocity, bool velocityToVca);
  double hostRate() const { return hostRate_; }
  double osRate() const { return hostRate_ * os_; }
  int oversample() const { return os_; }
  uint64_t sampleCounter() const { return counter_; }
  bool isFree(int voice) const;

  Voice voices[kNumVoices];
  HalfDsp halves[2];
  double lever = 0.0;
  double gPad = 0.0;
  double padTime = 0.0;
  bool padHeld = false;

  // Settings in effect (copied from the inputs at each control step or reset).
  int kcvBits = 14;

 private:
  void drawDeviations();
  void startPhases();
  void updateHalfLaws(HalfDsp& hd);
  void updateVoiceControl(int vi, double stepSec);
  void updateEnvCoefficients(Voice& v, const Patch& p, const HalfDsp& h);
  void advanceEnvelope(Env& e);
  void renderVoicePair(int vi, int half, const Patch& p, double ca, double ha, double out[2]);
  double voiceFront(Voice& v, int half, const Patch& p, double ca, double ha);
  void vcfPair(Voice& v0, Voice& v1, double x0, double x1, double ca, double ha, double y4[2], double y2[2]);
  double voiceBack(Voice& v, const Patch& p, double ca, double ha, double y4, double y2);
  void vcoStep(Voice& v, const Patch& p, double ca, double e1s, double duty, int half, double& w1,
               double& w2);

  const EngineInputs* in_ = nullptr;  // owned by the core; follows key-mode changes
  double hostRate_ = 48000.0;
  int os_ = 2;
  uint64_t counter_ = 0;     // absolute host-sample counter since prepare()
  uint32_t tunePasses_ = 0;
  double lever_ = 0.0;
  double leverPrev_ = 0.0;
  double outGPrev_[3] = {1.0, 1.0, 1.0}, outGCur_[3] = {1.0, 1.0, 1.0};  // gU, gL, volume
  double dcOff_ = k::kDenormalOffset;  // +/- 1e-20 by the parity of the absolute control step
  Decimator decU_, decL_;
  fm::XorShift32 varGen_, tuneGen_;
  bool prepared_ = false;
  bool primed_ = false;
  double dcG_ = 0.0;   // DC blocker TPT G (2 Hz)
  double fbG_ = 0.0;   // resonance-loop coupling TPT G (3.4 Hz)

 public:
#ifdef VJP8_TEST_BUILD
  double denormalOffset() const { return dcOff_; }
  double preVolume[2] = {0.0, 0.0};  // left, right of the last host sample before master volume and clip
  // Names the first state variable holding a subnormal value, or nullptr (AC-E15.1).
  const char* findSubnormal() const;
#endif
};

}  // namespace vjp8
