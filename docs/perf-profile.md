# Native benchmark profile (0.1.2 performance pass)

Where the AC-N1.1 native benchmark (SPEC §9.1: WHOLE, UNISON, all 8 voices on note 60, sync, cross mod 128, source mix 128, RES 128 and VCO LFO mod 64 on, 2x oversampling, 48 kHz) spends its time, measured before any optimisation. Step 01 of the pass (#120); the later steps (#121, #122) act on the numbers below.

## Baseline

- Machine: Intel(R) Core(TM) i7-4770 CPU @ 3.40GHz, `nproc` 8, Manjaro host (Linux 6.18); `vjp8_bench` built in the `vjp8-u24` image (GCC, Release), profiled on the host with `perf` 7.3.
- Commit profiled: `develop` at `25392d7` (0.1.1 plus D-088).
- Date: 2026-12-07.
- Benchmark, `tools/dev/docker.sh tools/bench/run_native.sh build` on that commit, idle machine:

```
AC-N1.1 VJP8 benchmark (WHOLE, UNISON, 8 voices, 2x, 48 kHz, 10 s), 5 runs: 23.90% 23.88% 23.87% 23.80% 24.02%
median: 23.88% of real time, 636.9 us per 128-sample block
```

- Profile: `tools/bench/profile.sh build-prof` (Release, `-g -fno-omit-frame-pointer`), 35914 samples at 2999 Hz over the five runs. Under `perf` the same build reported a median of 23.93 % (638.2 us per block), so sampling barely disturbs it.

## Where the time goes

Self time of every sample, grouped by the inline stack of its address (`perf script --inline`): a sample in an inlined `fm::` function counts for the engine line that called it. A sample whose stack contains `law::otaX`, `law::otaS` or `law::ota` counts as control-stage solve, wherever it was called from.

| Row | Share of all samples | Functions and lines |
| --- | ---: | --- |
| Control-stage solve | **21.8 %** | `law::otaX` inlined into `Engine::updateVoiceControl` (18.3 %) and its out-of-line copy (3.5 %). Inside it: `laws.h:44` (the Newton step's `fm::exp`) 16.5 %, `laws.h:45` (the Newton update, one division) 3.6 %, `laws.h:41` (`fm::log`) 0.8 %, `laws.h:38-52` the rest 0.9 %. By calling line: `engine.cpp:392` `vcoLfoModOct` 3.8 %, `:396` `vcoEnvModOct` 3.4 %, `:399` `xmodOct` 3.3 %, `:434` `vcfKeyFollow` 2.4 %, `:422` `mixVco1` 1.8 %, `:441` `resK` 1.8 %, `:423` `mixVco2` 1.7 %, `:431` `vcfLfoOct` 1.0 %, `:402` `pwmDutySpan` 0.9 %, `:426` `hpfHz` 0.9 %, `:439` `vcfEnvOct` 0.8 %. The solves of `mixVco2`, `pwmDutySpan` and `hpfHz` run in the out-of-line copy of `otaX`; the call chains attribute its 3.5 % to them (`:423` 1.73 %, `:402` 0.87 %, `:426` 0.85 %, 0.03 % with the caller lost), and the 1.8 % at `:422` is `mixVco1`'s inlined solve alone. No sample falls on `laws.h:35` (`otaS`). |
| Other control-step laws | 2.8 % | `Engine::updateVoiceControl` outside the solve (1.6 %: `engine.cpp:392` `fm::pow(g, 1.5)` of `vcoLfoModOct` 0.7 %, `:428` `fm::tan` 0.2 %), `Engine::updateEnvCoefficients` (1.0 %: `engine.cpp:466-468` `fm::pow` 0.35 %, `:470-472` `fm::exp` 0.6 %), `Engine::controlStep` itself (0.2 %, `engine.cpp:269-341`). |
| VCOs | 19.8 % | `Engine::vcoStep` (19.1 %): `engine.cpp:588` `fm::exp2` in `freqOf` 10.8 %, `:589` its division and clamp 3.1 %, `:583-586` the interpolated pitch and cross mod 0.9 %, `:604-699` phases, BLEP/BLAMP, waveforms and sync 3.5 %, `:571-578` entry and setup 0.7 %. In `renderVoiceSample`: `engine.cpp:707-710` duty and the call 0.7 %. |
| VCF | **47.1 %** | Per oversampled sample in `renderVoiceSample` (`engine.cpp:747-795`, 36.3 %): `:780` `fm::tanhOverX` of the four stages 13.8 %, `:771` `fm::tanh` of the Newton step 12.6 %, `:772-774` the rest of the Newton step 5.8 %, `:768-770` the start value 0.9 %, `:753-764` stage coefficients 2.0 %, `:776-779` and `:781-795` the stage outputs and feedback 1.3 %. Per host sample in `renderSamples` (`engine.cpp:528-533`, 10.8 %): `:533` `fm::tan` of the cutoff 8.2 %, `:529` `fm::exp2` of the cutoff 2.1 %, `:530-531` 0.5 %. |
| HPF, VCA, envelopes | 2.9 % | `Engine::advanceEnvelope` (`engine.cpp:479-496`) 0.5 %, envelope selection in `renderSamples` (`engine.cpp:523-527`) 0.4 %, envelope interpolation in `renderVoiceSample` (`:703-706`) 0.4 %, HPF (`:736-743`) 0.9 %, VCA (`:797`, `law::vcaEnvGain`) 0.7 %. |
| Decimator, output | 1.3 % | `decimator.h:19-34` (the 143-tap half-band, `decimator.h:26` 1.1 %) through `engine.cpp:546-547`; output gains and float conversion (`engine.cpp:548-566`) under 0.1 %. |
| Other | 4.3 % | Mixer and DC blocker (`engine.cpp:712-731`) 1.6 %; `renderVoiceSample` entry and return (`engine.cpp:702`, `:803`) 1.0 %; the voice loop and the sums in `renderSamples` (`engine.cpp:538-545`) 1.0 %; noise (`engine.cpp:505-510`) 0.3 %; libc `frexp` (called by `fm::log2` in the control step) 0.2 %; `Core::reportChanges`, `Engine::vdacFor`, `Instrument::render`, the dynamic loader and the benchmark's setup together 0.2 %. |

Every sample is assigned. One small uncertainty: libc's `frexp` has no frame pointer, so its immediate caller is lost from the call chain; its 0.2 % is control-step work (`fm::log` in `otaX` and `fm::pow`), kept under Other. The out-of-line copy of `law::otaX` (3.5 %) is assigned to its calling lines through the recorded call chains, not through the inline stack (see the Control-stage solve row).

## Call counts per control step

Counted from the code for the benchmark patch (INIT with sync, XMOD 128, MIX 128, RES 128, VCO LFO 64; `kControlStep` = 32 host samples, `kNumVoices` = 8, `kOtaNewtonSteps` = 8).

`law::ota(u)` calls `law::otaX` for every u < 1 (u ≥ 1 returns 1 at once); for u ≤ 0, `otaX` returns 0 at once, and such calls count among the calls below. `law::otaX(v)` returns 0 at once for v ≤ 0; otherwise it evaluates `law::otaS()`, which is one `fm::exp(kOtaVebFull / kOtaSlope)` of a constant, in **every** call, then one `fm::log` (through `fm::log2`, which calls libc `frexp`) and 8 Newton steps of one `fm::exp` and one division each. The profile has no sample on `laws.h:35`, which suggests GCC folds `otaS()` in this build; the source still asks for it every time, and other compilers need not fold it.

Per voice, `Engine::updateVoiceControl` makes these calls (all through `law::ota` unless named):

| Line | Law | Calls | Constant argument |
| --- | --- | ---: | --- |
| `engine.cpp:392` | `law::vcoLfoModOct(s[B_VCO_LFO])`, once per VCO (also when `d[o]` is 0) | 2 | – |
| `engine.cpp:396` | `law::vcoEnvModOct(s[B_VCO_ENV])`, once per VCO | 2 | – |
| `engine.cpp:399` | `law::xmodOct(s[B_XMOD])` | 2 | `ota(0.5)` |
| `engine.cpp:402` | `law::pwmDutySpan(s[B_PWM])` | 1 | – |
| `engine.cpp:422-423` | `law::mixVco1(s[B_MIX])`, `law::mixVco2(s[B_MIX])` | 2 | – |
| `engine.cpp:426` | `law::hpfHz(s[B_HPF])` | 1 | – |
| `engine.cpp:431` | `law::vcfLfoOct(s[B_VCF_LFO])` | 1 | – |
| `engine.cpp:434` | `law::vcfKeyFollow(s[B_VCF_KF])` | 2 | `ota(kVcfKeyFollowAt / 255.0)` |
| `engine.cpp:439` | `law::vcfEnvOct(s[B_VCF_ENV])` | 1 | – |
| `engine.cpp:441` | `law::resK(s[B_VCF_RES])` | 1 | – |
| `engine.cpp:451` | `law::vcaLevelGain(s[B_VCA_LEVEL])`: two `law::otaX` | 2 | `otaX(kVcaLevelScale + kVcaLevelBias)` |

That is 17 call sites per voice, 3 of them with a constant argument. In the benchmark patch VCA LEVEL is 255, so `vcaLevelGain` returns 1 without a call: 15 `otaX` calls per voice, 2 of them constant, so **120 `otaX` calls per control step** (8 voices). B_VCO_ENV is 0, but its pot has a resistor under it (`law::potBase`), so its voltage byte is above 0 and the solve runs in full. B_PWM, B_HPF, B_VCF_LFO, B_VCF_KF and B_VCF_ENV are 0; their smoothed values settle at ±`kDenormalOffset / (2 - a)` (about ±5.2e-21) because `dcOff_` changes sign every control step, so on the steps where it is negative these 5 `otaX` calls per voice return at v ≤ 0, and on the others they run the full solve on a tiny v. The full solves therefore alternate between **120 on even and 80 on odd control steps, a mean of 100**: per step on average 100 `fm::log`, 800 Newton `fm::exp` and 100 `otaS` `fm::exp`. (The spec review confirmed this with an instrumented scratch build: 1,500,162 full solves in the 15,000 timed steps.) `Engine::controlStep` also calls `law::lfoDelayGain` once per half on every step, because the note-on triggers the LFO delay of both halves (`Assigner::triggerIfSilent`) and only `Engine::reset` clears it: 2 more `law::ota` calls and 4 `fm::exp` (`law::lfoDelaySec`) per step. With LFO DELAY at 0 the ramp is over after about 0.7 ms, so from the third step on `ota` gets 1 and returns without calling `otaX`.

**Values that depend only on the half, not on the voice.** Their inputs are `hd.smooth`, `hd.lfo`, `hd.gDelay`, the half's patch switches, the performance settings or the engine's rates; the four voices of a half compute them identically.

In `Engine::updateVoiceControl`:

- `law::vcoLfoModOct(s[B_VCO_LFO])` (with its `fm::pow(g, 1.5)`), and the whole `lfoTerm` = `d[o] * vcoLfoModOct * lfo * gd` (`d` from `W_MOD_DEST`);
- `law::vcoEnvModOct(s[B_VCO_ENV])`, so `c.envCur`;
- `law::xmodOct(s[B_XMOD])`, so `v.xmodCur`;
- `law::vco2RangeSemis(s[B_VCO2_RANGE])`, `law::fineCents(s[B_VCO2_FINE])`, the VCO-1 range and VCO-2 mode switches;
- `law::pwmDutySpan(s[B_PWM])` (the duty then adds the voice's `v.ddev`), and the `W_PWM_MODE` choice;
- `law::mixVco1(s[B_MIX])`, `law::mixVco2(s[B_MIX])`, so `v.mix1Cur`, `v.mix2Cur`;
- `law::hpfHz(s[B_HPF])` and `fm::tan(kPi * fh / fsOs)`, so `v.hpfGCur`;
- `law::vcfFreqOct(s[B_VCF_FREQ])`, `law::vcfLfoOct(s[B_VCF_LFO]) * lfo * gd`, `law::vcfKeyFollow(s[B_VCF_KF])` (then multiplied by the voice's `v.nk - 60`), `law::vcfEnvOct(s[B_VCF_ENV])`, so `v.fcEnvCur`;
- `law::resK(s[B_VCF_RES])` (then multiplied by the voice's `v.kdev`);
- `law::vcaLevelGain(s[B_VCA_LEVEL])` and `law::tremGain(kTremDepth[p.sw(W_VCA_LFO)], gd, lfo)` (then multiplied by `v.gdev * v.vel`);
- the performance-only terms, the same for every voice of both halves: `law::bendVcoCents(perf.bendVco) * lever`, `law::padVcoOct(perf.modVco) * lfo * gPad` (with the half's `lfo`), `law::fineCents(perf.tune)`, `law::portaTauSec(perf.portaTime)` and its `fm::exp`, `law::padVcfOct`, `law::bendVcfOct`.

In `Engine::updateEnvCoefficients`:

- `law::envAttackSec(s[base])`, `law::envDecaySec(s[base + 1])`, `law::envDecaySec(s[base + 3])`: three `fm::pow` per envelope, six per voice, all half-only;
- `law::envSustain(s[base + 2])` and the key-follow switches `W_ENV1_KF`, `W_ENV2_KF`.
- Not half-only: the multiplier `mul` (`kfMul` from the voice's `v.nk`, the voice's `e.timeDev`, `v.damped`), so the six `fm::exp` for `cA`, `cD`, `cR` stay per voice.

Per voice and control step that is 13 half-only `otaX` calls, 2 constant ones, 2 + 6 `fm::pow` and one `fm::tan` that four voices repeat.

## Conclusion

1. **VCF, 47.1 %.** The six `tanh`-family evaluations per voice and oversampled sample (two Newton `fm::tanh`, four `fm::tanhOverX`, each a [9/8] Padé with one division) and the per-host-sample `fm::tan` of the cutoff (two `sin2pi` and a division) dominate. Idea: lay the 8 voices out as arrays and let the compiler run the filter (and the cutoff `fm::tan`/`fm::exp2`) for several voices per SIMD instruction; with the same IEEE operations in the same order per lane and `-ffp-contract=off` this keeps the goldens bit-exact. A cheaper `tanh` or an interpolated cutoff would change samples and is ruled out.
2. **Control-stage solve, 21.8 %.** 120 `otaX` calls per control step, of which 120 (even steps) or 80 (odd steps) run the full solve, a mean of 100 (800 Newton `fm::exp`); of the full solves 16 compute constants on every step and 104 (even) or 64 (odd) repeat per voice what depends only on the half. Idea: compute the constants once (`ota(0.5)`, `ota(kVcfKeyFollowAt / 255.0)`, `otaX(kVcaLevelScale + kVcaLevelBias)`, `otaS()`), and the half-only laws once per half (or only when their smoothed byte changed); the same function of the same argument returns the same bits, so this keeps the goldens bit-exact.
3. **VCOs, 19.8 %.** Mostly `fm::exp2` of the pitch in `freqOf` (10.8 %) and its division (3.1 %), twice per voice and oversampled sample. Idea: the same voice-wise SIMD layout as for the VCF (bit-exact for the same reason); computing the frequency at host rate or from a table would change samples and is ruled out.
