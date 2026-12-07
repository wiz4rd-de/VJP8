#include "jp/engine.h"
#include "jp/laws.h"
#include "jp/simd2.h"

#include <algorithm>
#include <cmath>

namespace vjp8 {

namespace {

constexpr double kLn3 = 1.09861228866810969140;

inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double clampd(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

// One-pole TPT coefficient G = g / (1 + g), g = tan(pi f / fs).
inline double tptG(double f, double fs) {
  const double g = fm::tan(fm::kPi * f / fs);
  return g / (1.0 + g);
}

// Band-limiting residuals (2-point polyBLEP / polyBLAMP, SPEC §14 Band-limiting method).
// An event at time n-1+tau (0 < tau <= 1) between the pending sample n-1 and the new sample n.
inline void blepStep(double& pend, double& cur, double tau, double h) {
  const double a = 1.0 - tau;
  pend += h * (a * a * 0.5);
  cur -= h * (tau * tau * 0.5);
}
inline void blampRamp(double& pend, double& cur, double tau, double s) {
  const double a = 1.0 - tau;
  pend += s * (a * a * a / 6.0);
  cur += s * (tau * tau * tau / 6.0);
}

// Naive waveform values (R-E5).
inline double vco1Naive(int wave, double p, double duty) {
  switch (wave) {
    case 0: return 4.0 * std::fabs(p - 0.5) - 1.0;  // triangle
    case 1: return 2.0 * p - 1.0;                   // saw
    case 2: return p < duty ? 1.0 : -1.0;           // pulse
    default: return p < 0.5 ? 1.0 : -1.0;           // square
  }
}
inline double vco2Naive(int wave, double p, double duty, double noise) {
  switch (wave) {
    case 0: return fm::cos2pi(p);                   // sine
    case 1: return 2.0 * p - 1.0;                   // saw
    case 2: return p < duty ? 1.0 : -1.0;           // pulse
    default: return noise;                          // noise of the half
  }
}

// One value of the LFO's RANDOM wave (R-E11): roughly Gaussian, clipped.
inline double lfoRandomValue(fm::XorShift32& g) {
  double acc = 0.0;
  for (int d = 0; d < k::kLfoRandomDraws; ++d) acc += g.uniform();
  return clampd(k::kLfoRandomScale * acc, -1.0, 1.0);
}

#ifdef VJP8_TEST_BUILD
// A test-build signal point (SPEC §9.4): replaces sig by the injected signal there, and captures it.
inline void tapAt(VoiceTaps& tp, int point, double& sig) {
  if (tp.injectPoint == point && tp.inject) {
    sig = tp.injectPos < tp.inject->size() ? (*tp.inject)[tp.injectPos] : 0.0;
    ++tp.injectPos;
  }
  if (tp.capture[point]) tp.capture[point]->push_back(sig);
}
#endif

}  // namespace

Engine::Engine() = default;

void Engine::prepare(double hostRate, const EngineInputs& in) {
  hostRate_ = hostRate;
  in_ = &in;
  prepared_ = true;
  reset();
}

void Engine::reset(bool restartCounter) {
  const Settings& st = *in_->settings;
  os_ = st.oversample == 4 ? 4 : 2;
  kcvBits = st.kcvBits == 12 ? 12 : 14;
  dcG_ = tptG(k::kDcBlockHz, hostRate_ * os_);
  fbG_ = tptG(k::kVcfFbCouplingHz, hostRate_ * os_);
  if (restartCounter) counter_ = 0;
  dcOff_ = k::kDenormalOffset;
  varGen_.seed(k::kSeedVariation);
  tuneGen_.seed(k::kSeedTune);
  halves[kUpper].noiseGen.seed(k::kSeedNoiseUpper);
  halves[kLower].noiseGen.seed(k::kSeedNoiseLower);
  halves[kUpper].lfoGen.seed(k::kSeedLfoUpper);
  halves[kLower].lfoGen.seed(k::kSeedLfoLower);

  for (Voice& v : voices) {
    const Voice fresh;
    v = fresh;
  }
  drawDeviations();
  startPhases();

  for (int h = 0; h < 2; ++h) {
    HalfDsp& hd = halves[h];
    const Patch& p = *in_->patch[h];
    hd.ctl = p;
    for (int i = 0; i < kNumBytes; ++i) hd.smooth[i] = law::volt(i, p.b[i]);
    hd.lfoPhase = 0.0;
    hd.lfoRandom = lfoRandomValue(hd.lfoGen);  // the first draw at prepare() (R-E11)
    hd.delayTime = 0.0;
    hd.delayTriggered = false;
    hd.gDelay = 1.0;
    hd.noise = 0.0;
  }
  padTime = 0.0;
  gPad = 0.0;

  resetTuneLines();
  for (int pass = 0; pass < 2; ++pass) {
    computunePass();
    drawPostTuneOffsets();
  }

  decU_.reset();
  decL_.reset();

  // Prime the control values so the first step does not ramp from zero.
  controlStep();
  for (Voice& v : voices) {
    for (Vco& o : v.vco) {
      o.xPrev = o.xCur;
      o.envPrev = o.envCur;
    }
    v.xmodPrev = v.xmodCur;
    v.dutyPrev = v.dutyCur;
    v.pwmEnvPrev = v.pwmEnvCur;
    v.mix1Prev = v.mix1Cur;
    v.mix2Prev = v.mix2Cur;
    v.hpfGPrev = v.hpfGCur;
    v.fcExpPrev = v.fcExpCur;
    v.fcEnvPrev = v.fcEnvCur;
    v.kPrev = v.kCur;
    v.vcaPrev = v.vcaCur;
  }
  for (int i = 0; i < 3; ++i) outGPrev_[i] = outGCur_[i];
  // Priming must not advance the free-running parts: they start at prepare().
  for (HalfDsp& hd : halves) {
    hd.lfoPhase = 0.0;
    hd.delayTime = 0.0;
  }
  padTime = 0.0;
  primed_ = true;
}

void Engine::drawDeviations() {
  const double g = in_->settings->variationPct / 100.0;
  for (Voice& v : voices) {
    for (Vco& o : v.vco) {
      o.S = 1.0 + k::kVarScale * varGen_.uniform() * g;
      o.O = k::kVarOffsetCents * varGen_.uniform() * g;
      o.tauH = k::kVarTauH * varGen_.uniform() * g;
    }
    v.ddev = k::kVarDuty * varGen_.uniform() * g;
    v.vco[0].lv = 1.0 + k::kVarLevel * varGen_.uniform() * g;
    v.vco[1].lv = 1.0 + k::kVarLevel * varGen_.uniform() * g;
    v.cdev = k::kVarCutoffCents * varGen_.uniform() * g;
    v.kdev = 1.0 + k::kVarRes * varGen_.uniform() * g;
    v.gdev = fm::exp2(k::kVarGainDb * varGen_.uniform() * g / 20.0 * 3.32192809488736234787);  // 10^(dB/20)
    v.env[0].timeDev = 1.0 + k::kVarEnvTime * varGen_.uniform() * g;
    v.env[1].timeDev = 1.0 + k::kVarEnvTime * varGen_.uniform() * g;
  }
  halves[kUpper].ldev = 1.0 + k::kVarLfoRate * varGen_.uniform() * g;
  halves[kLower].ldev = 1.0 + k::kVarLfoRate * varGen_.uniform() * g;
}

void Engine::startPhases() {
  for (Voice& v : voices) {
    v.vco[0].phase = varGen_.unit();
    v.vco[1].phase = varGen_.unit();
  }
}

void Engine::resetTuneLines() {
  for (Voice& v : voices)
    for (Vco& o : v.vco) {
      o.W = 1.0 / 12.0;
      o.T = 8.0;
    }
}

double Engine::vdacFor(const Vco& v, int kn) const {
  const double q = k::kDacFullScale / static_cast<double>(1 << kcvBits);
  double d = q * fm::roundHalfUp((v.T - v.W * (84.0 - kn)) / q);
  return clampd(d, 0.0, k::kDacFullScale - q);
}

double Engine::deviationCents(const Vco& v, double volts, int kn) const {
  const double x = volts - k::kVcoRefVolts;
  const double fi = 440.0 * fm::exp2(v.S * x + v.O / 1200.0);
  const double f = fi / (1.0 + v.tauH * fi);
  return 1200.0 * (fm::log2(f / 440.0) - (kn - 33) / 12.0);
}

void Engine::computunePass() {
  ++tunePasses_;
  for (Voice& v : voices)
    for (Vco& o : v.vco) {
      const double va = vdacFor(o, 24), vb = vdacFor(o, 84);
      const double ca = deviationCents(o, va, 24), cb = deviationCents(o, vb, 84);
      o.W = (vb - va) / (60.0 + (cb - ca) / 100.0);
      o.T = vb - o.W * cb / 100.0;
    }
}

void Engine::drawPostTuneOffsets() {
  const double g = in_->settings->variationPct / 100.0;
  for (Voice& v : voices)
    for (Vco& o : v.vco) o.P = k::kVarPostTuneCents * tuneGen_.uniform() * g;
}

int Engine::latencySamples() const { return Decimator::latency(os_); }

double Engine::velocityGain(int velocity, bool on) {
  if (!on) return 1.0;
  const int v = std::max(1, std::min(127, velocity));
  return fm::pow(v / 127.0, k::kVelocityExponent);
}

bool Engine::isFree(int vi) const {
  const Voice& v = voices[vi];
  return !v.gate && v.env[1].e < k::kFreeLevel;
}

void Engine::noteOn(int vi, int kn, double velGain) {
  Voice& v = voices[vi];
  v.kn = kn;
  v.vel = velGain;
  v.gate = true;
  v.damped = false;
  if (!v.started) {
    v.started = true;
    v.firstPending = true;
  }
  for (Env& e : v.env) e.stage = Env::Attack;
}

void Engine::setPitch(int vi, int kn) { voices[vi].kn = kn; }

void Engine::gateOff(int vi) {
  Voice& v = voices[vi];
  if (!v.gate) return;
  v.gate = false;
  for (Env& e : v.env)
    if (e.stage != Env::Idle) e.stage = Env::Release;
}

void Engine::setDamped(int vi, bool d) { voices[vi].damped = d; }

void Engine::allSoundOff() {
  for (Voice& v : voices)
    for (Env& e : v.env) {
      e.e = 0.0;
      e.ePrev = 0.0;
    }
}

void Engine::triggerDelay(int half) {
  halves[half].delayTime = 0.0;
  halves[half].delayTriggered = true;
}

void Engine::setPadHeld(bool held) {
  if (held && !padHeld) padTime = 0.0;
  padHeld = held;
}

// ---------------------------------------------------------------------------- control step

void Engine::controlStep() {
  const double stepSec = k::kControlStep / hostRate_;
  const Perf& perf = *in_->perf;
  kcvBits = in_->settings->kcvBits == 12 ? 12 : 14;
  // + on even and - on odd control steps of the absolute counter (R-E15)
  dcOff_ = ((counter_ / k::kControlStep) & 1u) == 0 ? k::kDenormalOffset : -k::kDenormalOffset;

  const double aLfoRate = 1.0 - fm::exp(-stepSec / k::kTauSmoothLfoRate);
  const double aDefault = 1.0 - fm::exp(-stepSec / k::kTauSmoothDefault);

  for (int h = 0; h < 2; ++h) {
    HalfDsp& hd = halves[h];
    hd.ctl = *in_->patch[h];  // switch fields and B6 change at the control boundary
    const Patch& p = hd.ctl;
    // Control-voltage smoothing (R-E1): B6 and the envelope times A, D, R are not smoothed.
    for (int i = 0; i < kNumBytes; ++i) {
      if (i == B_VCO2_RANGE) {
        hd.smooth[i] = p.b[i];
        continue;
      }
      if (i >= B_ENV1_A && i != B_ENV1_S && i != B_ENV2_S) {  // B16, B17, B19, B20, B21, B23
        hd.smooth[i] = law::volt(i, p.b[i]);
        continue;
      }
      const double a = i == B_LFO_RATE ? aLfoRate : aDefault;
      hd.smooth[i] += (law::volt(i, p.b[i]) - hd.smooth[i]) * a + dcOff_;
    }
    // LFO (R-E11): the value of this step, then the phase advances to the next step.
    const int wave = p.sw(W_LFO_WAVE);
    const double ph = hd.lfoPhase;
    switch (wave) {
      case 0: hd.lfo = fm::sin2pi(ph); break;
      case 1: hd.lfo = 1.0 - 2.0 * ph; break;
      case 2: hd.lfo = ph < 0.5 ? 1.0 : -1.0; break;
      default: hd.lfo = hd.lfoRandom; break;
    }
    const double f = law::lfoRateHz(hd.smooth[B_LFO_RATE]) * hd.ldev;
    hd.lfoPhase += f * stepSec;
    if (hd.lfoPhase >= 1.0) {
      hd.lfoPhase -= std::floor(hd.lfoPhase);
      hd.lfoRandom = lfoRandomValue(hd.lfoGen);
    }
    // Delay (R-E11): the LFO fades in along the delay ramp.
    if (!hd.delayTriggered) {
      hd.gDelay = 1.0;
    } else {
      hd.gDelay = law::lfoDelayGain(hd.delayTime, law::lfoDelaySec(hd.smooth[B_LFO_DELAY]));
    }
    if (hd.delayTriggered) hd.delayTime += stepSec;
    updateHalfLaws(hd);
  }

  // Pad (R-E12).
  if (padHeld) {
    gPad = 1.0 - fm::exp(-padTime / law::padTauSec(perf.modRise));
    padTime += stepSec;
  } else {
    gPad = 0.0;
  }
  lever = lever_;

  for (int vi = 0; vi < kNumVoices; ++vi) updateVoiceControl(vi, stepSec);

  // Output stage gains (R-E13).
  double gU = 1.0, gL = 1.0;
  if (perf.keyMode != KM_WHOLE) {
    gL = law::balanceLowerGain(perf.balance);
    gU = law::balanceUpperGain(perf.balance);
  }
  const double vol = law::volumeGain(perf.volume);
  for (int i = 0; i < 3; ++i) outGPrev_[i] = outGCur_[i];
  outGCur_[0] = gU;
  outGCur_[1] = gL;
  outGCur_[2] = vol;
}

// The law values every voice of a half shares (0.1.2): the same expressions as in updateVoiceControl
// and updateEnvCoefficients, evaluated once per half, so the voices get bit-identical values.
void Engine::updateHalfLaws(HalfDsp& hd) {
  const Patch& p = hd.ctl;
  const double* s = hd.smooth;
  HalfLaws& L = hd.law;
  L.vcoLfoOct = law::vcoLfoModOct(s[B_VCO_LFO]);
  L.vcoEnvOct = law::vcoEnvModOct(s[B_VCO_ENV]);
  L.vco2Range = law::vco2RangeSemis(s[B_VCO2_RANGE]) / 12.0;
  L.vco2Fine = law::fineCents(s[B_VCO2_FINE]);
  L.xmodOct = law::xmodOct(s[B_XMOD]);
  L.pwSpan = law::pwmDutySpan(s[B_PWM]);
  L.mix1 = law::mixVco1(s[B_MIX]);
  L.mix2 = law::mixVco2(s[B_MIX]);
  const double fsOs = hostRate_ * os_;
  const double fh = std::min(law::hpfHz(s[B_HPF]), k::kCornerClampRatio * fsOs);
  L.hpfG = fm::tan(fm::kPi * fh / fsOs);
  L.vcfFreqOct = law::vcfFreqOct(s[B_VCF_FREQ]);
  L.vcfLfoOct = law::vcfLfoOct(s[B_VCF_LFO]);
  L.vcfKf = law::vcfKeyFollow(s[B_VCF_KF]);
  L.vcfEnvOct = law::vcfEnvOct(s[B_VCF_ENV]);
  L.resK = law::resK(s[B_VCF_RES]);
  L.trem = law::tremGain(k::kTremDepth[p.sw(W_VCA_LFO)], hd.gDelay, hd.lfo);
  L.vcaLevel = law::vcaLevelGain(s[B_VCA_LEVEL]);
  for (int i = 0; i < 2; ++i) {
    const int base = i == 0 ? B_ENV1_A : B_ENV2_A;
    L.envA[i] = law::envAttackSec(s[base]);
    L.envD[i] = law::envDecaySec(s[base + 1]);
    L.envR[i] = law::envDecaySec(s[base + 3]);
    L.envS[i] = law::envSustain(s[base + 2]);
  }
}

void Engine::updateVoiceControl(int vi, double stepSec) {
  Voice& v = voices[vi];
  const int h = vi < kVoicesPerHalf ? kUpper : kLower;
  const HalfDsp& hd = halves[h];
  const Patch& p = hd.ctl;
  const Perf& perf = *in_->perf;
  const HalfLaws& L = hd.law;

  // Key CV and portamento (R-E3).
  const int kn = std::max(-12, std::min(108, v.kn));
  const double vn = k::kKeyVoltBase + kn / 12.0;
  for (Vco& o : v.vco) o.vdac = vdacFor(o, kn);
  const bool bypass = law::portaBypassed(perf.portaTime) || perf.portaMode == PORTA_OFF ||
                      (perf.portaMode == PORTA_UPPER_ONLY && vi >= kVoicesPerHalf) || v.firstPending ||
                      !v.started;
  v.firstPending = false;
  if (bypass) {
    for (Vco& o : v.vco) o.vlag = o.vdac;
    v.vk = vn;
  } else {
    const double tau = law::portaTauSec(perf.portaTime);
    const double a = 1.0 - fm::exp(-stepSec / tau);
    for (Vco& o : v.vco) o.vlag += (o.vdac - o.vlag) * a + dcOff_;
    v.vk += (vn - v.vk) * a + dcOff_;
  }
  v.nk = 36.0 + 12.0 * (v.vk - 1.0);

  const double lfo = hd.lfo;
  const double gd = hd.gDelay;
  const int dest = p.sw(W_MOD_DEST);
  const double d[2] = {dest <= 1 ? 1.0 : 0.0, dest >= 1 ? 1.0 : 0.0};
  const double bendC = law::bendVcoCents(perf.bendVco) * lever;
  const double padVco = perf.modVcoSw ? law::padVcoOct(perf.modVco) * lfo * gPad : 0.0;
  const double tune = law::fineCents(perf.tune);

  for (int o = 0; o < 2; ++o) {
    Vco& c = v.vco[o];
    double base = c.vlag - k::kVcoRefVolts;
    if (o == 1 && p.sw(W_VCO2_MODE) == 1) base = k::kLowFreqVolts;
    double r;
    if (o == 0) {
      r = p.sw(W_VCO1_RANGE) - 1.0;
    } else {
      r = L.vco2Range;
    }
    const double fine = o == 1 ? L.vco2Fine : 0.0;
    const bool bendOn = o == 0 ? perf.bendVco1Sw != 0 : perf.bendVco2Sw != 0;
    const double bend = bendOn ? bendC : 0.0;
    const double lfoTerm = d[o] * L.vcoLfoOct * lfo * gd;
    c.xPrev = c.xCur;
    c.xCur = base + r + (fine + tune + bend) / 1200.0 + lfoTerm + padVco;
    c.envPrev = c.envCur;
    c.envCur = d[o] * L.vcoEnvOct;
  }
  v.xmodPrev = v.xmodCur;
  v.xmodCur = L.xmodOct;

  // PWM (R-E5).
  const double pwSpan = L.pwSpan;
  v.dutyPrev = v.dutyCur;
  v.pwmEnvPrev = v.pwmEnvCur;
  switch (p.sw(W_PWM_MODE)) {
    case 0:  // LFO, not delayed
      v.dutyCur = k::kPwmDutyCentre + v.ddev + pwSpan * (1.0 + lfo) * 0.5;
      v.pwmEnvCur = 0.0;
      break;
    case 1:  // MANUAL
      v.dutyCur = k::kPwmDutyCentre + v.ddev + pwSpan;
      v.pwmEnvCur = 0.0;
      break;
    default:  // ENV-1
      v.dutyCur = k::kPwmDutyCentre + v.ddev;
      v.pwmEnvCur = pwSpan;
      break;
  }

  v.mix1Prev = v.mix1Cur;
  v.mix2Prev = v.mix2Cur;
  v.mix1Cur = L.mix1;
  v.mix2Cur = L.mix2;

  v.hpfGPrev = v.hpfGCur;
  v.hpfGCur = L.hpfG;

  // Cutoff exponent without the envelope term (R-E8).
  double ex = L.vcfFreqOct + L.vcfLfoOct * lfo * gd;
  if (perf.modVcfSw) ex += law::padVcfOct(perf.modVcf) * lfo * gPad;
  if (perf.bendVcfSw) ex += law::bendVcfOct(perf.bendVcf) * lever;
  ex += L.vcfKf * (v.nk - 60.0) / 12.0;
  ex += v.cdev / 1200.0;
  v.fcExpPrev = v.fcExpCur;
  v.fcExpCur = ex;
  v.fcEnvPrev = v.fcEnvCur;
  v.fcEnvCur = L.vcfEnvOct;

  double kk = L.resK * v.kdev;
#ifdef VJP8_TEST_BUILD
  if (v.resSwitch) kk = v.resSwitchK;
#endif
  v.kPrev = v.kCur;
  v.kCur = kk;
  v.k = kk;

  const double trem = L.trem;
  v.vcaPrev = v.vcaCur;
  v.vcaCur = k::kVcaConstant * L.vcaLevel * trem * v.gdev * v.vel;

  updateEnvCoefficients(v, p, hd);
}

void Engine::updateEnvCoefficients(Voice& v, const Patch& p, const HalfDsp& hd) {
  const HalfLaws& L = hd.law;
  const double fs = hostRate_;
  const double nkc = clampd(v.nk, 36.0, 132.0);
  const double kfMul = 1.0 / (1.0 + (nkc - 36.0) / k::kEnvKeyFollowSemis);
  for (int i = 0; i < 2; ++i) {
    Env& e = v.env[i];
    const bool kf = (i == 0 ? p.sw(W_ENV1_KF) : p.sw(W_ENV2_KF)) != 0;
    const double mul = (kf ? kfMul : 1.0) * e.timeDev;
    const double ta = L.envA[i] * mul;
    const double td = L.envD[i] * mul;
    double tr = L.envR[i] * mul;
    if (v.damped) tr = k::kEnvDampedRelease;
    e.cA = 1.0 - fm::exp(-1.0 / ((ta / kLn3) * fs));
    e.cD = 1.0 - fm::exp(-1.0 / ((td / k::kEnvTimeConstants) * fs));
    e.cR = 1.0 - fm::exp(-1.0 / ((tr / k::kEnvTimeConstants) * fs));
    e.sus = L.envS[i];
  }
}

// ---------------------------------------------------------------------------- samples

void Engine::advanceEnvelope(Env& e) {
  e.ePrev = e.e;
  switch (e.stage) {
    case Env::Attack:
      e.e += (k::kEnvAttackTarget - e.e) * e.cA + dcOff_;
      if (e.e >= 1.0) {
        e.e = 1.0;
        e.stage = Env::Decay;
      }
      break;
    case Env::Decay: e.e += (e.sus - e.e) * e.cD + dcOff_; break;
    case Env::Release: e.e += (0.0 - e.e) * e.cR + dcOff_; break;
    case Env::Idle: break;
  }
#ifdef VJP8_TEST_BUILD
  if (e.force) e.e = e.forced;
#endif
}

void Engine::renderSamples(float* left, float* right, int n) {
  static_assert(kVoicesPerHalf % 2 == 0, "a voice pair must not span two halves");
  const int os = os_;
  const double fsOs = hostRate_ * os;
  const double fcMax = k::kCornerClampRatio * fsOs;
  double sumU[4], sumL[4];
  for (int j = 0; j < n; ++j) {
    const int pos = static_cast<int>(counter_ % k::kControlStep);
    // Noise (R-E6): one value per host-rate sample per half.
    for (HalfDsp& hd : halves) {
      double acc = 0.0;
      for (int d = 0; d < k::kNoiseDraws; ++d) acc += hd.noiseGen.uniform() * 0.5;
      hd.noise = acc * k::kNoiseScale;
    }
    for (int o = 0; o < os; ++o) sumU[o] = sumL[o] = 0.0;
    const double ctlHost = (pos + 1.0) / k::kControlStep;
    double fcArg[kNumVoices];  // each voice's cutoff exponent at this host sample
    for (int vi = 0; vi < kNumVoices; ++vi) {
      Voice& v = voices[vi];
      const int h = vi < kVoicesPerHalf ? kUpper : kLower;
      const Patch& p = halves[h].ctl;
#ifdef VJP8_TEST_BUILD
      if (v.forceGate && v.forcedGate != v.gate) {
        if (v.forcedGate) noteOn(vi, v.kn, v.vel);
        else gateOff(vi);
      }
#endif
      advanceEnvelope(v.env[0]);
      advanceEnvelope(v.env[1]);
      const bool inv = p.sw(W_ENV1_POL) == 1;
      v.e1s = inv ? -v.env[0].e : v.env[0].e;
      const double esel = p.sw(W_VCF_ENV_SEL) == 0 ? v.e1s : v.env[1].e;
      fcArg[vi] = lerp(v.fcExpPrev, v.fcExpCur, ctlHost) + lerp(v.fcEnvPrev, v.fcEnvCur, ctlHost) * esel;
    }
    // The cutoff and the VCF's TPT g of two voices at once (0.1.2, core/jp/simd2.h): per lane exactly
    // fc = clamp(kVcfBaseHz exp2(fcArg)) and g = tan(pi fc / fsOs).
    for (int vi = 0; vi < kNumVoices; vi += 2) {
      using simd::D2;
      double fc[2], g[2];
      (D2::splat(k::kVcfBaseHz) * simd::exp2(D2::set(fcArg[vi], fcArg[vi + 1]))).store(fc);
      for (int l = 0; l < 2; ++l) {
        Voice& v = voices[vi + l];
        fc[l] = clampd(fc[l], k::kVcfMinHz, fcMax);
        v.fc = fc[l];
        v.vcfGPrevHost = v.vcfGHost;
      }
      simd::tan(D2::splat(fm::kPi) * D2::set(fc[0], fc[1]) / D2::splat(fsOs)).store(g);
      voices[vi].vcfGHost = g[0];
      voices[vi + 1].vcfGHost = g[1];
    }
    // The voices are independent within a host sample: rendering all voices for each oversampled
    // sample in turn (rather than each voice's sub-samples in turn) lets the processor overlap the
    // voices' serial filter chains. The sums keep the same voice order, so the output is unchanged.
    for (int o = 0; o < os; ++o) {
      const double ca = (pos * os + o + 1.0) / (k::kControlStep * os);
      const double ha = (o + 1.0) / os;
      double out[kNumVoices];
      for (int vi = 0; vi < kNumVoices; vi += 2) {
        const int h = vi < kVoicesPerHalf ? kUpper : kLower;
        renderVoicePair(vi, h, halves[h].ctl, ca, ha, out + vi);
      }
      // The sums in voice order, as before.
      for (int vi = 0; vi < kNumVoices; ++vi) {
        const int h = vi < kVoicesPerHalf ? kUpper : kLower;
        (h == kUpper ? sumU : sumL)[o] += out[vi];
      }
    }
    const double U = decU_.process(sumU, os);
    const double L = decL_.process(sumL, os);
    const double gU = lerp(outGPrev_[0], outGCur_[0], ctlHost);
    const double gL = lerp(outGPrev_[1], outGCur_[1], ctlHost);
    const double vol = lerp(outGPrev_[2], outGCur_[2], ctlHost);
    double l, r;
    if (in_->settings->routing == Routing::Split) {
      l = k::kOutputFactor * gL * L;
      r = k::kOutputFactor * gU * U;
    } else {
      l = r = k::kOutputFactor * (gU * U + gL * L);
    }
    l = clampd(l * vol, -1.0, 1.0);
    r = clampd(r * vol, -1.0, 1.0);
#ifdef VJP8_TEST_BUILD
    preVolume[0] = k::kOutputFactor * (in_->settings->routing == Routing::Split ? gL * L : gU * U + gL * L);
    preVolume[1] = k::kOutputFactor * (in_->settings->routing == Routing::Split ? gU * U : gU * U + gL * L);
#endif
    left[j] = static_cast<float>(l);
    right[j] = static_cast<float>(r);
    ++counter_;
  }
}

void Engine::vcoStep(Voice& v, const Patch& p, double ca, double e1s, double duty, int half, double& w1,
                     double& w2) {
  Vco& a = v.vco[0];
  Vco& b = v.vco[1];
  const double fsOs = hostRate_ * os_;
  const double fMax = k::kCornerClampRatio * fsOs;
  const double noise = halves[half].noise;
  const int wave1 = p.sw(W_VCO1_WAVE);
  const int wave2 = p.sw(W_VCO2_WAVE);
  const bool sync = p.sw(W_SYNC) == 1;

  // Pitch (R-E4); cross-mod uses VCO-2's level from 0 V (saw and pulse 0..+10 V) of the previous
  // oversampled sample (D).
  const double xmod = lerp(v.xmodPrev, v.xmodCur, ca);
  const double x1 =
      lerp(a.xPrev, a.xCur, ca) + lerp(a.envPrev, a.envCur, ca) * e1s + xmod * law::xmodLevel(wave2, b.naive);
  const double x2 = lerp(b.xPrev, b.xCur, ca) + lerp(b.envPrev, b.envCur, ca) * e1s;
  // Both VCOs' frequencies at once, VCO-1 in lane 0 and VCO-2 in lane 1 (0.1.2, core/jp/simd2.h): per
  // lane exactly fi = 440 exp2(S x + (O + P) / 1200), then fi / (1 + tauH fi), clamped.
  double fr[2];
  {
    using simd::D2;
    const D2 fi = D2::splat(440.0) * simd::exp2(D2::set(a.S, b.S) * D2::set(x1, x2) +
                                               D2::set((a.O + a.P) / 1200.0, (b.O + b.P) / 1200.0));
    (fi / (D2::splat(1.0) + D2::set(a.tauH, b.tauH) * fi)).store(fr);
  }
  double f1 = clampd(fr[0], 0.01, fMax), f2 = clampd(fr[1], 0.01, fMax);
#ifdef VJP8_TEST_BUILD
  if (a.forceFreq) f1 = a.forcedFreq;
  if (b.forceFreq) f2 = b.forcedFreq;
#endif
  a.freq = f1;
  b.freq = f2;
  const double dt1 = f1 / fsOs, dt2 = f2 / fsOs;
#ifdef VJP8_TEST_BUILD
  a.cycles += dt1;
  b.cycles += dt2;
#endif

  // ---- VCO-1
  double cur1 = 0.0;
  double syncTau = -1.0;
  {
    const double p0 = a.phase;
    double pn = p0 + dt1;
    const double d1 = wave1 == 3 ? 0.5 : duty;
    // events in (p0, pn]
    if (wave1 >= 2) {
      // falling edge at d1
      if (p0 < d1 && pn >= d1) blepStep(a.pend, cur1, (d1 - p0) / dt1, -2.0);
      if (pn >= 1.0) {
        const double tw = (1.0 - p0) / dt1;
        blepStep(a.pend, cur1, tw, 2.0);
        if (pn - 1.0 >= d1) blepStep(a.pend, cur1, (1.0 - p0 + d1) / dt1, -2.0);
      }
    } else if (wave1 == 1) {
      if (pn >= 1.0) blepStep(a.pend, cur1, (1.0 - p0) / dt1, -2.0);
    } else {
      if (p0 < 0.5 && pn >= 0.5) blampRamp(a.pend, cur1, (0.5 - p0) / dt1, 8.0 * dt1);
      if (pn >= 1.0) {
        blampRamp(a.pend, cur1, (1.0 - p0) / dt1, -8.0 * dt1);
        if (pn - 1.0 >= 0.5) blampRamp(a.pend, cur1, (1.5 - p0) / dt1, 8.0 * dt1);
      }
    }
    if (pn >= 1.0) {
      syncTau = (1.0 - p0) / dt1;
      pn -= 1.0;
    }
    a.phase = pn;
    double nv = vco1Naive(wave1, pn, d1);
    // A pulse level change not explained by a crossing (duty moved across the phase).
    if (wave1 >= 2) {
      const double expect = vco1Naive(wave1, p0, d1);
      const double prevLevel = a.naive;
      if (prevLevel != expect && (prevLevel == 1.0 || prevLevel == -1.0))
        blepStep(a.pend, cur1, 0.5, expect - prevLevel);
    }
    cur1 += nv;
    a.naive = nv;
  }

  // ---- VCO-2
  double cur2 = 0.0;
  {
    const double p0 = b.phase;
    const double w2prev = b.naive;
    auto segment = [&](double ps, double tStart, double tEnd, double& pEnd) {
      // advances from phase ps over sample time (tStart, tEnd], events at time tStart + (phase - ps)/dt2
      double pe = ps + dt2 * (tEnd - tStart);
      if (wave2 == 1) {
        if (pe >= 1.0) blepStep(b.pend, cur2, tStart + (1.0 - ps) / dt2, -2.0);
      } else if (wave2 == 2) {
        if (ps < duty && pe >= duty) blepStep(b.pend, cur2, tStart + (duty - ps) / dt2, -2.0);
        if (pe >= 1.0) {
          blepStep(b.pend, cur2, tStart + (1.0 - ps) / dt2, 2.0);
          if (pe - 1.0 >= duty) blepStep(b.pend, cur2, tStart + (1.0 - ps + duty) / dt2, -2.0);
        }
      }
      if (pe >= 1.0) pe -= 1.0;
      pEnd = pe;
    };
    double pn;
    if (sync && syncTau > 0.0) {
      double ps;
      segment(p0, 0.0, syncTau, ps);
      // reset to phase 0 at syncTau: value and slope discontinuities
      if (wave2 != 3) {
        const double before = vco2Naive(wave2, ps, duty, noise);
        const double after = vco2Naive(wave2, 0.0, duty, noise);
        if (before != after) blepStep(b.pend, cur2, syncTau, after - before);
        if (wave2 == 0) {
          // d/dp cos(2 pi p) = -2 pi sin(2 pi p): slope after the reset is 0
          const double slopeBefore = -fm::kTwoPi * fm::sin2pi(ps) * dt2;
          blampRamp(b.pend, cur2, syncTau, 0.0 - slopeBefore);
        }
      }
      segment(0.0, syncTau, 1.0, pn);
    } else {
      segment(p0, 0.0, 1.0, pn);
    }
    b.phase = pn;
    const double nv = vco2Naive(wave2, pn, duty, noise);
    if (wave2 == 2) {
      const double expect = vco2Naive(2, p0, duty, noise);
      if (w2prev != expect && (w2prev == 1.0 || w2prev == -1.0) && !(sync && syncTau > 0.0))
        blepStep(b.pend, cur2, 0.5, expect - w2prev);
    }
    cur2 += nv;
    b.naive = nv;
  }

  w1 = a.pend;
  w2 = b.pend;
  a.pend = cur1;
  b.pend = cur2;
}

// Two voices of one half for one oversampled sample (0.1.2): each voice's VCOs, mixer, DC blocker and HPF,
// then the VCF of both voices at once, two lanes (core/jp/simd2.h), then each voice's VCA. The voices
// are independent within an oversampled sample, so the order changes no value.
void Engine::renderVoicePair(int vi, int half, const Patch& p, double ca, double ha, double out[2]) {
  Voice& v0 = voices[vi];
  Voice& v1 = voices[vi + 1];
  const double x0 = voiceFront(v0, half, p, ca, ha);
  const double x1 = voiceFront(v1, half, p, ca, ha);
  double y4[2], y2[2];
  vcfPair(v0, v1, x0, x1, ca, ha, y4, y2);
  out[0] = voiceBack(v0, p, ca, ha, y4[0], y2[0]);
  out[1] = voiceBack(v1, p, ca, ha, y4[1], y2[1]);
}

// One voice from its VCOs to the HPF output, the VCF input.
double Engine::voiceFront(Voice& v, int half, const Patch& p, double ca, double ha) {
  const bool inv = p.sw(W_ENV1_POL) == 1;
  const double e1Prev = inv ? -v.env[0].ePrev : v.env[0].ePrev;
  const double e1s = lerp(e1Prev, v.e1s, ha);
  const double duty = clampd(lerp(v.dutyPrev, v.dutyCur, ca) + lerp(v.pwmEnvPrev, v.pwmEnvCur, ca) * e1s,
                             k::kPwmDutyMin, k::kPwmDutyMax);
  double w1, w2;
  vcoStep(v, p, ca, e1s, duty, half, w1, w2);

  // Mixer (R-E6).
  double x = lerp(v.mix1Prev, v.mix1Cur, ca) * v.vco[0].lv * w1 + lerp(v.mix2Prev, v.mix2Cur, ca) * v.vco[1].lv * w2;
#ifdef VJP8_TEST_BUILD
  tapAt(v.taps, TAP_MIXER, x);
#endif
  // DC blocker (R-E6).
  {
    const double v1 = (x - v.dcS) * dcG_;
    const double lp = v1 + v.dcS;
    v.dcS = lp + v1 + dcOff_;
    x = x - lp;
  }
#ifdef VJP8_TEST_BUILD
  tapAt(v.taps, TAP_HPF_IN, x);
#endif
  // HPF (R-E7).
  {
    const double g = lerp(v.hpfGPrev, v.hpfGCur, ca);
    const double G = g / (1.0 + g);
    const double v1 = (x - v.hpfS) * G;
    const double lp = v1 + v.hpfS;
    v.hpfS = lp + v1 + dcOff_;
    x = x - lp;
  }
#ifdef VJP8_TEST_BUILD
  tapAt(v.taps, TAP_VCF_IN, x);
#endif
  return x;
}

// The VCF (R-E8) of two voices, one per lane: four TPT stages, each tanh linearised with the previous
// sample's argument, and Newton-Raphson on the feedback tanh. Every lane does exactly the operations of
// the one-voice code, in the same order (core/jp/simd2.h), so each voice gets the same bits.
void Engine::vcfPair(Voice& v0, Voice& v1, double x0, double x1, double ca, double ha, double y4[2],
                     double y2[2]) {
  using simd::D2;
  // Multiplying by the reciprocals saves six divisions per sample (two on the Newton path).
  constexpr double kInvVfb = 1.0 / k::kVcfVfb, kInvVsat = 1.0 / k::kVcfVsat;
  const D2 one = D2::splat(1.0);
  const D2 caV = D2::splat(ca), haV = D2::splat(ha);
  // lerp(a, b, t) = a + (b - a) * t
  const D2 g = D2::set(v0.vcfGPrevHost, v1.vcfGPrevHost) +
               (D2::set(v0.vcfGHost, v1.vcfGHost) - D2::set(v0.vcfGPrevHost, v1.vcfGPrevHost)) * haV;
  const D2 kk = D2::set(v0.kPrev, v1.kPrev) + (D2::set(v0.kCur, v1.kCur) - D2::set(v0.kPrev, v1.kPrev)) * caV;
  const D2 gin = D2::splat(k::kVcfPassbandGain) * (one + D2::splat(k::kResCompensation) * kk);
  D2 a[4], bb[4];
  for (int i = 0; i < 4; ++i) {
    const D2 G = g * D2::set(v0.vcfT[i], v1.vcfT[i]);
    const D2 inv = one / (one + G);
    a[i] = G * inv;
    bb[i] = D2::set(v0.vcfS[i], v1.vcfS[i]) * inv;
  }
  const D2 A = a[0] * a[1] * a[2] * a[3];
  const D2 B = ((bb[0] * a[1] + bb[1]) * a[2] + bb[2]) * a[3] + bb[3];
  const D2 c = D2::splat(1.0 - fbG_) * A;
  const D2 dd = D2::splat(1.0 - fbG_) * (B - D2::set(v0.fbS, v1.fbS));
  const D2 in = gin * D2::set(x0, x1);
  D2 u = (in - kk * dd) / (one + kk * c);
  const int iters = os_ == 2 ? 2 : 1;
  for (int it = 0; it < iters; ++it) {
    const D2 t = simd::tanh((c * u + dd) * D2::splat(kInvVfb));
    const D2 F = u - in + kk * D2::splat(k::kVcfVfb) * t;
    const D2 dF = one + kk * c * (one - t * t);
    u = u - F / dF;
  }
  // The four stages, both voices at once.
  const D2 two = D2::splat(2.0), dcOff = D2::splat(dcOff_);
  D2 yin = u;
  D2 ys[4];
  double t[2], sNew[2];
  for (int i = 0; i < 4; ++i) {
    ys[i] = a[i] * yin + bb[i];
    simd::tanhOverX((yin - ys[i]) * D2::splat(kInvVsat)).store(t);
    (two * ys[i] - D2::set(v0.vcfS[i], v1.vcfS[i]) + dcOff).store(sNew);
    v0.vcfT[i] = t[0];
    v1.vcfT[i] = t[1];
    v0.vcfS[i] = sNew[0];
    v1.vcfS[i] = sNew[1];
    yin = ys[i];
  }
  const D2 fbS = D2::set(v0.fbS, v1.fbS);
  const D2 lp = D2::splat(fbG_) * (ys[3] - fbS) + fbS;
  double fbNew[2];
  (two * lp - fbS + dcOff).store(fbNew);
  v0.fbS = fbNew[0];
  v1.fbS = fbNew[1];
  double yL[5][2];
  u.store(yL[0]);
  for (int i = 0; i < 4; ++i) ys[i].store(yL[i + 1]);
  for (int i = 0; i < 5; ++i) {
    v0.y[i] = yL[i][0];
    v1.y[i] = yL[i][1];
  }
  y4[0] = yL[4][0];
  y4[1] = yL[4][1];
  y2[0] = yL[2][0];
  y2[1] = yL[2][1];
}

// One voice from the VCF outputs to the voice output: the slope switch and the VCA.
double Engine::voiceBack(Voice& v, const Patch& p, double ca, double ha, double y4, double y2) {
#ifdef VJP8_TEST_BUILD
  tapAt(v.taps, TAP_VCF_OUT24, y4);
  tapAt(v.taps, TAP_VCF_OUT12, y2);
#endif
  const double y = p.sw(W_VCF_SLOPE) == 1 ? y4 : y2;
  const double e2 = lerp(v.env[1].ePrev, v.env[1].e, ha);
  // VCA (R-E9).
  double out = y * lerp(v.vcaPrev, v.vcaCur, ca) * law::vcaEnvGain(e2);
#ifdef VJP8_TEST_BUILD
  tapAt(v.taps, TAP_VOICE_OUT, out);
#endif
  v.out = out;
  return out;
}

#ifdef VJP8_TEST_BUILD
const char* Engine::findSubnormal() const {
  auto sub = [](double x) { return std::fpclassify(x) == FP_SUBNORMAL; };
  for (const Voice& v : voices) {
    for (const Vco& o : v.vco)
      if (sub(o.phase) || sub(o.pend) || sub(o.naive) || sub(o.vlag) || sub(o.xPrev) || sub(o.xCur) ||
          sub(o.envPrev) || sub(o.envCur))
        return "vco";
    for (const Env& e : v.env)
      if (sub(e.e) || sub(e.ePrev)) return "envelope";
    if (sub(v.vk) || sub(v.dcS) || sub(v.hpfS) || sub(v.fbS) || sub(v.out)) return "voice filter state";
    for (int i = 0; i < 4; ++i)
      if (sub(v.vcfS[i]) || sub(v.vcfT[i])) return "vcf stage";
    for (double y : v.y)
      if (sub(y)) return "vcf output";
    if (sub(v.xmodCur) || sub(v.dutyCur) || sub(v.pwmEnvCur) || sub(v.mix1Cur) || sub(v.mix2Cur) || sub(v.hpfGCur) ||
        sub(v.fcExpCur) || sub(v.fcEnvCur) || sub(v.kCur) || sub(v.vcaCur) || sub(v.vcfGHost) || sub(v.e1s))
      return "voice control value";
  }
  for (const HalfDsp& h : halves) {
    for (double s : h.smooth)
      if (sub(s)) return "smoothed byte";
    if (sub(h.lfo) || sub(h.lfoPhase) || sub(h.gDelay) || sub(h.noise)) return "half";
  }
  if (sub(gPad) || sub(lever)) return "pad or lever";
  return nullptr;
}
#endif

}  // namespace vjp8
