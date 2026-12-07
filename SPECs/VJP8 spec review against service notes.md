# VJP8 spec review against the JP-8 Service Notes

Dec 5, 2026 · review of `VJP8-SPEC.md` v1.2 against the JP-8 Service Notes, 2nd edition (user scan, 60 pages, 400 dpi). Page numbers are PDF pages ("SN p.N").

## Summary

Most of the spec holds. The architecture, key CV, computune, VCO tuning points, VCF topology and calibration anchors, and VCA level all match the service notes. The weak spot is the one the spec itself flagged as decided rather than measured: **how a slider position becomes a sound parameter.** The spec assumes the byte is the control voltage and every depth is linear in it (§4.1, "slider laws (identity)"). The schematics show two analog layers that bend that law, and neither is firmware:

1. **Eight panel pots are loaded by resistors** (panel boards C and D, SN p.27). So the voltage the CPU reads is not linear in slider travel for: LFO DELAY, VCO LFO MOD, VCO ENV MOD, and A, D, R of both envelopes.
2. **Almost every depth and level is an OTA (BA662) whose control current comes from an NPN transistor.** Its base is driven from the 0–5 V parameter voltage through about 22 kΩ plus a trimmer, with the emitter grounded. Below about 0.55–0.6 V on the base (about 11–12 % of the parameter range) the transistor is off and the depth is zero.

Together these explain the factory patches. LO STRINGS has VCO LFO MOD at about 1.5. Under the spec that is ±180 cents of vibrato; under the circuit it is a few tens of cents at most.

Smaller findings: the LFO tops out at 30 Hz by calibration (not 40 Hz); the LFO rate is smoothed by about 5 ms (not 150 ms); the LFO delay time is exponential in the slider and fades in as a ramp; the VCA tremolo is half-wave; the LFO-modulation pad rises as an RC charge; the VCA closes at about 6 % envelope.

## How a slider reaches the sound (SN p.6, 13–14, 18–19, 21, 27, 35)

- Panel pots are 10 kΩ linear (B) between the pot supply ("VR SUP", about 3.4 V) and ground (panel C and D, SN p.27).
- Panel A multiplexes the wipers (IC5–7, 4051) into an amplifier trimmed so that a pot at full scale reads +5.000 V (VR1 "VR DATA ADJ", calibration para 3, SN p.35).
- The interface board digitises that against its DAC and a comparator (IC31 LM311, "PANEL POT DATA 0–5 V", SN p.19). The CPU stores the patch value.
- Each module controller has its own 8-bit DAC ("Pot Data 0–5 V" at TP2, SN p.14) feeding sample-and-hold followers (IC18–IC33). These have per-parameter RC smoothing and drive the parameter lines at 0–5 V.
- Whether the firmware remaps the value between ADC and DAC is still unknown. Everything below is analog and documented.

## Findings

Severity: **High** = audibly wrong on many patches; **Medium** = audibly wrong on some patches or in some uses; **Low** = detail.

| # | Sev. | Spec | What the spec says | What the service notes show | Proposed change |
|---|---|---|---|---|---|
| 1 | High | §4.1, §15.4 row 1, every depth in §7.1 | Byte = control voltage; depths linear in the byte | Two analog layers bend the law: pot loading (finding 2) and the OTA control stage (finding 3). Neither is a firmware question. | Replace "identity" with a two-stage law: pot law `u(x)` per control, then OTA law `g(u)` per depth. Mark both SCH with fitted constants. |
| 2 | High | §4.1 | Pots linear | Panel C (SN p.27): **VCO LFO MOD (VR3)** has 560 Ω (R3) under the pot and 4.7 kΩ (R2) from wiper to ground. **VCO ENV MOD (VR4)** has 560 Ω (R4) under the pot. **LFO DELAY (VR2)** has 6.8 kΩ (R1) from wiper to the pot supply. Panel D (SN p.27): **ENV-1 and ENV-2 A, D, R (VR8, 9, 11, 12, 13, 15)** each have 4.7 kΩ (R1–R6) from wiper to the pot supply. All other pots are plain. | Define `u(x)` from the resistor networks (formulas below). Apply it before the stored byte, so the byte keeps meaning "reading of the pot" and the panel slider stays linear in travel. |
| 3 | High | R-E4 (VCO LFO MOD, ENV MOD, cross mod), R-E5 (PWM), R-E6 (source mix), R-E7 (HPF), R-E8 (resonance, KF, ENV MOD), R-E9 (VCA LEVEL) | Linear depth | Each is a BA662 OTA with an NPN on its control pin, base fed from the parameter voltage, emitter grounded. VCO LFO MOD: TR21 with R116 22 k + VR6 10 kB (SN p.13). VCF LFO MOD: TR22 with VR7 22 kB. Voice board (SN p.15–16): VCO ENV MOD TR15A/R119A 22 k; PWM TR14A/R114A 22 k + VR12A; cross mod TR13A; VCO-2 level TR12A/R92A 22 k + VR15A; VCO-1 level TR5A; HPF TR18A/R140A 22 k (plus R132A 1 MΩ bias, so the HPF never fully closes); resonance TR17A/R131A 15 k + VR14A; VCF KF TR22A/R167A 22 k + VR16A; VCF ENV MOD TR23A/R182A 18 k + VR21A. VCA LEVEL at the module controller: TR17/R212 10 k. | Model each depth as `g(V) = 0` for `V < Vth`, then rising to the calibrated full-scale value at V = 5 V, with `Vth ≈ 0.6 V` (D, from the transistor). The shape above threshold depends on the BA662's control pin, which the service notes don't document. Start with linear-above-threshold (D) and list it in §15.4. One hardware sweep of any one of these depths fits the shape for all of them, because they share one topology. |
| 4 | High | R-E10 | Times exponential in the byte, 1 ms–5 s / 10 s | The time inputs of the IR3R01 go through 22 k / 19 k / 19 k with a 1.2 kΩ posistor (R216A, ERS-B33-122) on COM, a temperature-compensated exponential converter, so the exponential law is right (now SCH). But the A, D, R pots are pulled up (finding 2), so mid-slider gives about 67 % of the voltage. With the spec's endpoints: attack at 5 is about 310 ms (spec 71 ms); decay at 5 is about 495 ms (spec 100 ms). | Keep the exponential law and the endpoints; apply the pull-up `u(x)`. Table below. |
| 5 | Medium | R-E11 | LFO 0.05–40 Hz | Calibration para 21 (SN p.37): RATE at 10, scope at TP5, trim VR3 for **3 cycles in 100 ms = 30 Hz**. The rate converter is a matched transistor pair (TR11/TR12) with a 560 Ω posistor (R77), fed from the rate voltage through 15 kΩ (R73). That divider gives about 0.176 V for 0–5 V, about **9.8 octaves**. So the range is about 0.034–30 Hz. The 40 Hz figure is from the spec sheet, not a calibration. | Top = 30 Hz (SN calibration), span 9.8 octaves (SCH). |
| 6 | Medium | R-E1 | LFO rate smoothed with τ = 150 ms (15 kΩ, 10 µF) | The 10 µF node is loaded by the 560 Ω posistor and 27 kΩ, so the source impedance is about 530 Ω and **τ ≈ 5 ms**. The other RC values in R-E1 check out (about 10 ms). | τ = 5 ms for B0. |
| 7 | Medium | R-E11 | Delay Dt linear in the slider, 0–4 s; then a linear 0.2 s fade | SN p.13: the gate trigger (C54, TR27) resets a timing capacitor (C20 0.068 µF, IC17, TR24). It is charged by a current from an exponential converter with posistor compensation (TR25/TR26, R146 ERS-B33G561), set by the delay voltage through VR8 4.7 kB. The ramp drives the LFO OTA's control transistor (TR23 through R145 100 k into IC16). So the delay time is exponential in the delay voltage. The LFO fades in along the ramp, starting when the ramp passes the transistor threshold; it does not switch on after a fixed wait. The pot is also pulled up by 6.8 kΩ (finding 2). Calibration para 21: delay at 10 ≈ 4 s to modulation. | Delay time exponential in `u(x)`, anchored at 4 s for slider 10 (SN). Fade = linear ramp over the delay period, starting after a threshold fraction (D). The minimum delay at slider 0 needs a measurement. |
| 8 | Medium | R-E9 | Tremolo `1 − d × g × (1 − lfo)/2` (full wave) | The VCA MOD block (SN p.13) feeds the delayed LFO through IC13 with D15 and R118 120 k in its feedback: a half-wave rectifier. The rectified LFO is scaled by switched resistors (R111 180 k, R112 470 k, R113 470 k; TR18–TR20 decoded from the 2-bit switch) and modulates the VCA LEVEL OTA (IC12). So the tremolo dips on one half of each LFO cycle and is flat on the other. | Use a half-wave tremolo: `trem = 1 − d × g × max(0, −lfo)` (sign to be checked on hardware). Keep the spec's depths 0.3 / 0.6 / 1.0 (D): which resistors each switch position selects isn't fully traced, so the network doesn't yet give reliable ratios. |
| 9 | Medium | R-E12 | Pad gain rises linearly over 3 s × rise/255 | Bender board (SN p.24): the pad switch (SW7, TR7) charges C5 2.2 µF through R35 3.3 k + VR4 **500 kΩ audio taper** ("LFO MOD RISE TIME"). That voltage sets the current of the pad VCAs (TR1–TR4 into differential pairs TR2/TR3). So the gain approaches 1 as `1 − e^(−t/τ)` with τ from about 7 ms to 1.1 s, about 3.3 s to 95 %. The knob is audio taper. The bend and LFO-depth sensitivity pots after it (VR5–VR8, 50 kB) are linear. | `g_pad = 1 − e^(−t/τ)`, `τ = (3.3 kΩ + 500 kΩ × A(knob)) × 2.2 µF`, with A an audio taper (D). |
| 10 | Medium | R-E9 | VCA gain linear in ENV-2 | VCA CONT (SN p.16): ENV-2 (TP7A, 0–10 V) drives TR25A through R189A 56 k + VR18A; IC34A multiplies by LEVEL. So the VCA is shut until ENV-2 passes about 0.6 V (6 %). | `gain ∝ max(0, e2 − 0.06)/(1 − 0.06)`. Releases end slightly early and attacks start slightly late. |
| 11 | Low | R-E8 | Resonance `k = 3.8 r^1.5` (D) | Same OTA control stage as finding 3 (TR17A, R131A 15 k + VR14A), so there is a threshold and then the transistor law; no exponent 1.5 in the circuit. | Use the finding 3 law for the resonance control, then fit the maximum k as before. |
| 12 | Low | R-E11 | Random LFO uniform in [−1, 1) (D) | SN p.14: sample-and-hold of the noise generator, clocked by the LFO, so the values are roughly Gaussian. From S/N 202100 the source is pink noise when VCO-2 is in LOW (SN p.47, item 1). | Gaussian draws (sum of several uniforms), clipped to ±1. The pink-noise detail is optional. |
| 13 | Low | R-E10 | Attack 1 ms–5 s (spec sheet) | Calibration para 20 trims for a "6-sec attack period" (SN p.36), with no slider position stated. | Keep 5 s; note the 6 s figure in §15.4. |
| 14 | Low | R-E4 | Cross mod: 3 octaves at slider 5, linear to 10 | Para 10 confirms 3 octaves at 5. With finding 3, the slope above 5 is steeper than linear-through-zero would give. | Use the finding 3 law anchored at 5. |

### Pot-law formulas (finding 2)

`x` = slider travel 0…1, pot 10 kΩ, result normalised so that `u(1) = 1`:

- **Wiper loaded to ground by RL with RB under the pot** (VCO LFO MOD: RL = 4.7 k, RB = 560): `Rb = RB + 10k·x`, `Rt = 10k·(1 − x)`, `u = (Rb‖RL) / (Rt + Rb‖RL)`, then divide by its value at x = 1. Gives u(0) = 0.048, u(0.15) = 0.144, u(0.5) = 0.34.
- **RB under the pot only** (VCO ENV MOD: RB = 560): `u = (RB + 10k·x)/(RB + 10k)`. Gives u(0) = 0.053.
- **Wiper pulled up to the supply by RP** (LFO DELAY: RP = 6.8 k; ENV A, D, R: RP = 4.7 k): `u = Rb / (Rb + Rt‖RP)` with `Rb = 10k·x`. Gives u(0.5) = 0.674 for 4.7 k.

### Envelope times with the pull-up (finding 4)

Spec endpoints, exponential law, pot curve applied:

| Slider | Attack, spec | Attack, with pull-up | Decay/Release, spec | Decay/Release, with pull-up |
|---|---|---|---|---|
| 1 | 2 ms | 8 ms | 3 ms | 10 ms |
| 3 | 13 ms | 81 ms | 16 ms | 116 ms |
| 5 | 71 ms | 310 ms | 100 ms | 495 ms |
| 7 | 388 ms | 855 ms | 631 ms | 1.48 s |
| 9 | 2.13 s | 2.45 s | 3.98 s | 4.62 s |

### VCO LFO MOD worked example (the question that started this review)

LO STRINGS has VCO LFO MOD at about 1.5:
- **Pot:** u(0.15) = 0.144, so 0.72 V on the parameter line. Slider 0 gives 0.24 V; the 560 Ω under the pot puts the floor just under the threshold.
- **Control stage:** this is just above the threshold of TR21 (about 0.55–0.65 V).
- **Linear-above-threshold model:** ±20–45 cents peak, depending on the exact threshold.
- **Spec as written:** ±180 cents.

Slider 1.0 gives almost nothing; slider 3 gives about ±1.3 semitones; slider 10 gives ±1 octave (para 22). The factory strings, organs and choir (1.1–2.2) land in the range of a normal vibrato. The exact value at 1.5 needs a measurement, because it sits on the threshold.

## Confirmed (no change)

- **Architecture:** two halves of four voices; one LFO, noise generator, sample-and-hold and set of parameter voltages per half (SN p.6–7).
- **Key CV and computune:** the 14-bit algorithm, two passes at power-on and one on TUNE, measurements at Kn 24 and Kn 84, the worked example W = 0.084, T = 8.025 (SN p.49, para 4 and 6). The spec's R-E3 matches line by line.
- **VCO tuning points:** A3 = 884 Hz, A1 = 221 Hz, A3 at 2′ = 3536 Hz (para 6). VCO ENV MOD 3 octaves at 10 (para 8). Cross mod 3 octaves at 5 (para 10). Pulse space 30 µs (para 11). VCO level 10 Vp-p (para 12).
- **VCF:** IR3109 with stage values and taps as in the spec; resonance AC-coupled; resonance switch for factory use only (SN p.47, item 4). Calibration paras 13–17 as in the spec. Cutoff exponential (posistor R156A into the IR3109 converter).
- **VCA:** 3 Vp-p with a square wave (para 18).
- **LFO:** waveform order sine, saw, square, random (4052 X0–X3, SN p.13). The saw is falling at TP5, built from the triangle with a mid-ramp join that VR2 trims (para 21 figure), so it runs at the LFO rate. The rate is exponential (now SCH).
- **VCO LFO MOD full scale:** ±1 octave (para 22).
- **Bend:** the octave is reached below the top of the VCO BEND slider (para 25-1), so 1500 cents at maximum is consistent. Bend and LFO-depth sensitivity pots are linear.
- **VCO-2:** range quantised to semitones by a resistor ladder (SN p.14). LOW FREQ disconnects the key CV.
- **Revision choices:** the post-202100 module controller behaviour (matched LFO pairs, symmetric source mix) is a reasonable default.

## Open questions and the measurements that close them

1. **The BA662 control law above threshold** (finding 3). One sweep settles all depths: VCO LFO MOD at slider 1, 1.5, 2, 3, 5, 7, 10 with a square LFO, pitch read at both extremes.
2. **Firmware remapping between the ADC and the module-controller DAC.** Check by reading TP2 or a sample-and-hold output while moving one plain pot, such as VCF CUTOFF. If the DAC voltage is proportional to travel, there is no table.
3. **LFO delay** minimum time and fade shape (finding 7): scope the vibrato onset at delay 0, 5, 10.
4. **Tremolo polarity and depths** (finding 8).
5. **VCF LFO depth:** "50 % modulation" in para 23 still has no clear meaning; the spec's 3 octaves stays a decision.

## Effect on the factory bank

`VJP8 factory recreation.vjp8bank` stores slider positions, which the sheets give. It needs no change. Once findings 1–4 are in the engine, its vibrato, envelope and modulation depths come out close to the hardware.
