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
- Not half-only: the multiplier `mul` (`kfMul` from the voice's `v.nk`, the voice's `e.timeDev`, `v.damped`, which 0.2.0 removed with the damped release, D-104), so the six `fm::exp` for `cA`, `cD`, `cR` stay per voice.

Per voice and control step that is 13 half-only `otaX` calls, 2 constant ones, 2 + 6 `fm::pow` and one `fm::tan` that four voices repeat.

## Conclusion

1. **VCF, 47.1 %.** The six `tanh`-family evaluations per voice and oversampled sample (two Newton `fm::tanh`, four `fm::tanhOverX`, each a [9/8] Padé with one division) and the per-host-sample `fm::tan` of the cutoff (two `sin2pi` and a division) dominate. Idea: lay the 8 voices out as arrays and let the compiler run the filter (and the cutoff `fm::tan`/`fm::exp2`) for several voices per SIMD instruction; with the same IEEE operations in the same order per lane and `-ffp-contract=off` this keeps the goldens bit-exact. A cheaper `tanh` or an interpolated cutoff would change samples and is ruled out.
2. **Control-stage solve, 21.8 %.** 120 `otaX` calls per control step, of which 120 (even steps) or 80 (odd steps) run the full solve, a mean of 100 (800 Newton `fm::exp`); of the full solves 16 compute constants on every step and 104 (even) or 64 (odd) repeat per voice what depends only on the half. Idea: compute the constants once (`ota(0.5)`, `ota(kVcfKeyFollowAt / 255.0)`, `otaX(kVcaLevelScale + kVcaLevelBias)`, `otaS()`), and the half-only laws once per half (or only when their smoothed byte changed); the same function of the same argument returns the same bits, so this keeps the goldens bit-exact.
3. **VCOs, 19.8 %.** Mostly `fm::exp2` of the pitch in `freqOf` (10.8 %) and its division (3.1 %), twice per voice and oversampled sample. Idea: the same voice-wise SIMD layout as for the VCF (bit-exact for the same reason); computing the frequency at host rate or from a table would change samples and is ruled out.

## After steps 02 and 03

The same measurement on `develop` after the control-stage constants (step 02, #121) and the half-wide law values (step 03, #122). Step 04 of the pass (#123).

- Machine: as for the baseline (i7-4770, Manjaro host, `vjp8_bench` built in the `vjp8-u24` image, `perf` 7.3 on the host).
- Commit profiled: `develop` at `371bb1a` (step 03, #127).
- Date: 2026-12-07.
- Benchmark, `tools/dev/docker.sh tools/bench/run_native.sh build` on that commit, idle machine:

```
AC-N1.1 VJP8 benchmark (WHOLE, UNISON, 8 voices, 2x, 48 kHz, 10 s), 5 runs: 19.15% 19.08% 19.06% 19.07% 19.15%
median: 19.08% of real time, 508.7 us per 128-sample block
```

  That is 128.2 µs per block (20.1 %) less than the baseline's 636.9 µs.
- Profile: `build-prof/` rebuilt from that commit, `tools/bench/profile.sh build-prof`, 28975 samples at 2999 Hz over the five runs; under `perf` the median was 19.25 % (513.4 µs per block).

### Where the time goes

Grouped as for the baseline (self time, inline stack of each sample's address; a sample with `law::otaX`, `law::otaS` or `law::ota` in its stack counts as control-stage solve). The µs columns are the share times the median µs per 128-sample block of the run on the same commit (baseline 636.9 µs, now 508.7 µs). The new µs and changes are computed from the unrounded shares (sample counts out of 28975), so the rounded µs of a column can differ from its total by 0.2.

| Row | Baseline | Baseline µs | Now | Now µs | Change µs |
| --- | ---: | ---: | ---: | ---: | ---: |
| Control-stage solve | 21.8 % | 138.8 | 4.6 % | 23.3 | −115.5 |
| Other control-step laws | 2.8 % | 17.8 | 1.7 % | 8.4 | −9.4 |
| VCOs | 19.8 % | 126.1 | 25.3 % | 128.9 | +2.8 |
| VCF | 47.1 % | 300.0 | **58.3 %** | 296.8 | −3.2 |
| HPF, VCA, envelopes | 2.9 % | 18.5 | 3.5 % | 17.7 | −0.7 |
| Decimator, output | 1.3 % | 8.3 | 1.4 % | 7.1 | −1.2 |
| Other | 4.3 % | 27.4 | 5.2 % | 26.3 | −1.1 |
| Total | 100 % | 636.9 | 100 % | 508.7 | −128.2 |

What the rows hold now (line numbers of `core/jp/engine.cpp` at `371bb1a`):

- **Control-stage solve, 4.6 %.** All of it in `Engine::updateHalfLaws` (`engine.cpp:347-376`), 4.3 % inlined and 0.3 % in the out-of-line copy of `law::otaX`. Inside the solve: `laws.h:48` (the Newton step's `fm::exp`) 3.6 %, `laws.h:49` (the Newton update) 0.7 %, `laws.h:45` (`fm::log`) 0.2 %, the rest 0.1 %. By calling line: `:366` `resK` 0.65 %, `:352` `vcoEnvModOct` 0.60 %, `:351` `vcoLfoModOct` 0.56 %, `:358` `mixVco2` 0.56 %, `:355` `xmodOct` 0.52 %, `:357` `mixVco1` 0.51 %, `:356` `pwmDutySpan` 0.27 %, `:363` `vcfLfoOct` 0.25 %, `:360` `hpfHz` 0.23 %, `:364` `vcfKeyFollow` 0.22 %, `:365` `vcfEnvOct` 0.21 %. That is 11 laws per half, so 22 solves on even and 12 on odd control steps (a mean of 17, against 100 in the baseline), which matches the drop from 138.8 to 23.3 µs.
- **Other control-step laws, 1.7 %.** `Engine::updateEnvCoefficients` 0.8 % (its six `fm::exp` per voice at `engine.cpp:501-503`), `Engine::updateHalfLaws` outside the solve 0.4 %, `Engine::controlStep` 0.25 %, `Engine::updateVoiceControl` 0.2 %.
- **VCOs, 25.3 %.** `Engine::vcoStep` (`engine.cpp:601-731`) 24.6 %: `:619` `fm::exp2` in `freqOf` 14.0 %, `:620` its division and clamp 3.9 %, `:614-617` the interpolated pitch and cross mod 1.2 %, `:622-731` phases, BLEP/BLAMP, waveforms and sync 4.8 %, `:601-611` entry and setup 0.7 %. In `renderVoiceSample`: `:738-741` duty and the call 0.75 %.
- **VCF, 58.3 %.** Per oversampled sample in `renderVoiceSample` (`engine.cpp:778-826`, 45.2 %): `:811` `fm::tanhOverX` of the four stages 17.2 %, `:802` `fm::tanh` of the Newton step 15.8 %, `:803-805` the rest of the Newton step 7.1 %, `:799-801` the start value 1.0 %, `:784-798` stage coefficients 2.5 %, `:806-826` without `:811` the stage outputs and feedback 1.7 %. Per host sample in `renderSamples` (`engine.cpp:558-564`, 13.2 %): `:564` `fm::tan` of the cutoff 9.9 %, `:559-560` `fm::exp2` of the cutoff 2.5 %, `:558`, `:561-563` 0.8 %. In `mathfn.h`, `fm::tanhRatio` (shared by `tanh` and `tanhOverX`) holds 15.6 % of all samples: its numerator polynomial (`mathfn.h:132`) 11.3 %, its denominator polynomial (`:133`) 1.7 %, the division `p / q` (`:134`) 2.6 %.
- **HPF, VCA, envelopes, 3.5 %.** HPF (`engine.cpp:766-774`) 1.1 %, VCA (`:827-828`, `law::vcaEnvGain`) 0.9 %, `Engine::advanceEnvelope` (`:510-527`) 0.7 %, envelope interpolation in `renderVoiceSample` (`:734-737`) 0.5 %, envelope selection in `renderSamples` (`:554-557`) 0.4 %.
- **Decimator, output, 1.4 %.** `decimator.h:19-34` 1.3 % (`decimator.h:26` 1.2 %), output gains and float conversion (`engine.cpp:577-597`) 0.1 %.
- **Other, 5.2 %.** Mixer and DC blocker (`engine.cpp:743-762`) 1.9 %; `renderVoiceSample` entry and return (`:733`, `:832-834`) 1.4 %; the voice loops and the sums in `renderSamples` (`:534-535`, `:542-547`, `:565-576`) 1.3 %; noise (`:536-541`) 0.3 %; libc `frexp` 0.05 %; `Core::reportChanges`, `Core::hostParams`, `Engine::vdacFor`, `Instrument::render` and the rest together 0.3 %.

Every sample is assigned; the rows other than the two control rows changed by at most 3.2 µs, as steps 02 and 03 did not touch them. The per-sample path (VCF, VCOs, HPF, VCA, mixer, decimator) is now about 93 % of the time.

## Candidates

The largest remaining items, from the table above, largest first. Each estimate is derived from the item's share, not measured: it assumes that running two lanes per instruction roughly halves the time of the vectorised part, which a step would have to confirm. "Two lanes" means 128-bit SIMD of doubles, the widest that every target has without a runtime switch (SSE2 on x86-64 including Windows, NEON on macOS arm64, SIMD128 on WASM). A vector path keeps the goldens bit-exact as long as every lane does the same IEEE operations in the same order as the scalar code (`-ffp-contract=off` stays, vector additions, multiplications and divisions round exactly like the scalar ones, and a branch becomes a select of the same two values); the scalar path stays as the reference and for platforms without the vector code.

1. **VCF Newton step.** `Engine::renderVoiceSample`, `engine.cpp:799-805`: the start value, then two iterations at 2x of `fm::tanh` (`mathfn.h:137-145`, a [9/8] Padé with one division) and the update `u -= F / dF`. **23.9 %, 121.5 µs.** It is the longest serial chain of a voice sample (five divisions in a row at 2x: the start value at `:799`, then `p / q` inside `fm::tanh` and `F / dF` in each iteration). Cheaper: run this block for two voices per instruction. The voices are already independent inside one oversampled sample (`engine.cpp:569-575` loops over the voices within the sample), so the VCF block can take a pair of voices, with the filter state of the pair side by side. Estimate: about half, 50 to 60 µs (the benchmark from 19.1 % to about 17 %). **Bit-exact: yes.** The alternative of one Newton iteration at 2x instead of two (`:800`) would save a similar amount but is not bit-exact: every VCF output sample changes by the residual of the second iteration, which is not measured; it is expected far below audibility at low resonance and largest near self-oscillation (RES 128, as in the benchmark). Every golden hash (AC-E1.3) would move, and the filter tests with tolerances would have to be checked again; owner's decision.
2. **VCF stage nonlinearity.** `Engine::renderVoiceSample`, `engine.cpp:807-814`: four `fm::tanhOverX` per voice and oversampled sample (`:811`, one division each). **17.2 % (87.3 µs), with the stage outputs and feedback (`:806-826`) 18.8 % (95.8 µs).** The four calls do not depend on one another (each needs only `yin` and `ys[i]`, which follow from `a`, `bb` and `u` by one multiply-add each), so the cheapest change needs no new voice layout: compute the four arguments first, then evaluate `tanhOverX` on two pairs of lanes. Done together with candidate 1 (voice pairs), the same applies with the voice as the lane. Estimate: 35 to 45 µs (about 1.5 points). **Bit-exact: yes.** A cheaper `tanh` approximant would change every VCF sample (the current one is within 6.8e-6 of `tanh`) and is ruled out as in the baseline.
3. **VCO pitch to frequency.** `Engine::vcoStep`, `freqOf` at `engine.cpp:618-621`: `fm::exp2` (`mathfn.h:28-50`, a degree-11 Taylor series, `std::floor` and the exponent bits) and the division by `1 + tauH f`, for both VCOs of every voice at every oversampled sample. **17.9 %, 91.0 µs** (`:619` 14.0 %, `:620` 3.9 %). Cheaper: `f1` and `f2` do not depend on each other (VCO-1's cross mod uses VCO-2's previous level), so evaluate both `freqOf` calls as one two-lane call; `std::floor` for |x| ≤ 1000 can be done exactly by truncating conversion and a correction, so no SSE4.1 is needed. Estimate: 40 to 45 µs (about 1.6 points). **Bit-exact: yes.** Computing the frequency at host rate and interpolating, or stepping it by multiplication, would change the pitch of every sample and is ruled out as in the baseline.
4. **VCF cutoff per host sample.** `Engine::renderSamples`, `engine.cpp:558-564`: `fm::exp2` of the cutoff (`:559-560`) and `fm::tan` of `pi fc / fsOs` (`:564`; `mathfn.h:120-123`, two `sin2pi` with a degree-21 Taylor series each, and one division), for each voice at every host sample. **13.2 %, 66.9 µs** (`:564` 9.9 %, 50.2 µs). Cheaper, in two sizes: (a) inside `fm::tan`, `sin2pi(p)` and `cos2pi(p) = sin2pi(p + 0.25)` are the same function of two arguments, so evaluate them as two lanes of one call (no change outside `mathfn.h`; it also speeds up `L.hpfG` in `updateHalfLaws`); (b) evaluate the whole loop at `:544-565` for two voices per instruction. Estimate: (a) 15 to 20 µs, (b) 25 to 35 µs (about 0.6 to 1.3 points). **Bit-exact: yes.** A shorter polynomial for `sin2pi` (degree 21 is more than double precision needs on [−π/2, π/2]) would be cheaper still but not bit-exact: `g` would change in its last bits (relative differences around 1e-16), which is inaudible, but every golden hash (AC-E1.3) would move; owner's decision. `fm::sin2pi` and `fm::cos2pi` also make the VCO-2 sine (`engine.cpp:46`), the LFO sine (`:300`), the sync slope correction (`:708`) the HPF coefficient through `fm::tan` (`:361`), and through `tptG` (`:17-20`) the DC-blocker and feedback-coupling coefficients `dcG_` and `fbG_` set in `prepare`; they would change in their last bits as well, unless the shorter polynomial became a separate function used only by the VCF cutoff.
5. **What is left of the control-stage solve.** `Engine::updateHalfLaws`, `engine.cpp:347-376`: 11 laws per half through `law::otaX` (`laws.h:42-54`, eight Newton steps of one `fm::exp` and one division each), on every control step although the benchmark patch never changes; plus the six `fm::exp` per voice of `Engine::updateEnvCoefficients` (`engine.cpp:501-503`). **4.6 % (23.3 µs) plus 0.8 % (4.1 µs).** Cheaper: keep, per half, each law's last input and result (two of each for the five bytes at 0, whose smoothed value changes sign with `dcOff_` every step) and evaluate the law only when the smoothed input differs in its bits; likewise the envelope coefficients when `ta`, `td`, `tr` are unchanged. Whether every smoothed byte of the benchmark settles to a fixed value or a two-step cycle is not verified; a step would count the misses. Estimate: up to 25 µs (about 1 point) in the benchmark, nothing when the patch moves. **Bit-exact: yes** (the same function of the same argument returns the same bits).

Checked and not on the list:

- **BLEP/BLAMP and the synced VCO-2.** All of `engine.cpp:622-731` (phases, BLEP/BLAMP, waveforms, sync of both VCOs) is 4.8 % (24.3 µs); the sync and BLEP/BLAMP part alone is smaller. Branchy and per voice; no cheap bit-exact change worth a step of its own.
- **Decimator.** 1.3 % (6.6 µs), the 143-tap half-band at `decimator.h:26`. The Upper and Lower decimators use the same coefficients, so they could run as two lanes, bit-exact, for at most about 3 µs.
- **Silent voices** (`env` at 0 after release). The benchmark holds note 60 on all eight voices for the whole 10 s, so no voice is silent and skipping them would save nothing here. It would also not be bit-exact: `dcOff_` keeps a released voice's filter, DC blocker and envelope states moving, and its VCOs keep running, so a skipped voice would start its next note from different states; every golden that releases and retriggers a voice would move (inaudible phase and state differences, but not the same samples).

The four bit-exact SIMD candidates (1 to 4) overlap in the voice-pair layout they need. Done together, they could bring the benchmark from about 509 µs to roughly 325 to 360 µs per block (about 12 to 13.5 % on this machine); candidate 5 is independent and small. The owner decides which candidates become steps before the release step 05 (#124).
