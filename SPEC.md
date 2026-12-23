# VSX-8 — Product Spec

Dec 23, 2026 · Marco Funk · v1.11

This is the single source of truth for building VSX-8. Sections 1–13 and 15 are decided. §14 lists what is deliberately left to the implementer. Anything this spec does not cover is handled by the rule in KICKOFF.md: choose the simplest behaviour consistent with the overview, glossary and existing rules — the one that adds no new state, setting or UI — record it in `DECISIONS.md`, and continue.

The spec is self-contained. The documents named in the preface and in §15.5 are provenance; none of them is needed, or available, during the build.

## Preface: what the model rests on

Every engine constant in §7 carries a provenance, and the provenance decides what a test may pin.

| Tag | Meaning |
| --- | --- |
| **SN** | Roland JP-8 Service Notes, 2nd edition (Dec 1982): printed specifications, the 26 calibration procedures, and the Part 2 description of the 14-bit auto-tune. |
| **OM** | Roland Jupiter-8 Owner's Manual: behaviour and printed ranges. |
| **SCH** | Component values and topology read from the service-note schematics (first-hand transcription, see the research notes). |
| **D** | Decided for this spec. Listed again in §15.4 as something a hardware owner can measure and replace. |
| **FW** | Roland JP-8 firmware v3.2 (ROMs A, B, C), read from a disassembly (`docs/fw-review-2026-12-06.md`); addresses are given as `FW 12E7`. |

| Block | Established (SN, OM, SCH, FW) | Decided (D) |
| --- | --- | --- |
| Architecture | 8 voices on 4 boards; two halves (Upper voices 1–4, Lower 5–8), each with its own LFO, noise source and patch control voltages; one key CV per VCO | — |
| Key CV, tuning | 1 V/octave, lowest key 1 V; auto-tune fits a line through measurements at 3 V and 8 V per VCO; 14-bit DAC over 10 V (12-bit on early units); analog portamento as a one-pole lag per VCO | size of VCO scale, offset and high-frequency errors; portamento time range |
| VCO | saw-core, 10 Vp-p; VCO-1 triangle/saw/pulse/square, 16′–2′; VCO-2 sine/saw/pulse/noise, 16′–2′ in semitones, ±50 cents fine, LOW FREQ; hard sync (VCO-1 master); cross-mod is exponential FM by VCO-2's selected waveform, DC-coupled, +3 octaves at slider 5 for a held-high square (saw and pulse run 0…+10 V, so they modulate upward only); pulse space 30 µs at middle C at full PWM; ENV-1 to pitch 3 octaves; LFO to pitch 2-octave swing at slider 10 | waveform polarities, LOW FREQ frequency, PWM mapping in LFO and ENV-1 modes, VCO LFO MOD curve (g^1.5) |
| Mix, HPF | two OTAs, each with its own level voltage from the VCO LEVEL shaper, close to equal power and equal at the centre; one-pole OTA high-pass with a tap that feeds the resonance compensation | the shaper's diode constants, HPF range and law, noise level |
| VCF | IR3109, four stages 68 kΩ / 560 Ω / 240 pF; input through 150 kΩ; −12 dB output is stage 2 of the same resonant four-stage loop; resonance loop AC-coupled at 3.4 Hz; cutoff span 8.97 octaves; 442 Hz at slider 4; ENV MOD 6 octaves; key follow 1:1 at slider 7.5 by calibration (0–140 %) about middle C; **no self-oscillation** | resonance maximum, compensation strength, LFO and bender depths |
| VCA | BA662 OTA, ENV-2 × LEVEL; 3 Vp-p voice output for a 10 Vp-p square; LFO MOD switch 0–3, full-wave with an offset, relative depths 0.234 : 0.532 : 1; shut below about 6 % of the envelope | tremolo full depth and polarity, envelope threshold value |
| Envelopes | two IR3R01 per voice; A 1 ms–6 s (calibration: ATTACK 10 = 6 s), exponential in the time voltage; key follow shortens A, D, R with pitch, with a duty that is linear in the key voltage | attack shape, key-follow amount, D and R maxima (12 s, scaled with the attack) |
| LFO | one per half; sine, falling saw, square, random; exponential rate over 9.8 octaves, 30 Hz at slider 10 by calibration (0.034–30 Hz); delay time from a differential-pair exponential converter, 4 s at slider 10, 12.5 octaves, the LFO fading in along the delay ramp | delay converter balance (0.68 ms at slider 0), onset threshold, random distribution |
| Assign, arpeggio | Solo (low-note priority), Unison, Poly 1, Poly 2; Dual / Split / Whole; arpeggio Up / Down / U&D / Random, 1–4 octaves, 1–20 Hz, notes from the arpeggio pool's voice slots (8 in WHOLE, 4 in SPLIT and DUAL), each step on the next voice in turn; Hold | details neither the manual nor the firmware fixes (the keyboard scan period of the POLY 2 chord settle, UNISON under Hold, the arpeggio list in UNISON and SOLO, the restart of the voice turn, the internal clock's rate law) |
| Panel, memory | complete control inventory and legends; 64 patches (11–88), 8 patch presets, 4-digit display; all pots 10 kΩ linear read at 8 bits; nine of them loaded by resistors; depths and levels set through OTA control stages, each a common-base transistor fed through a resistor, with a soft knee near 0.6 V (R-E16); no firmware table between pot and DAC except VCO-2 RANGE (FW 032F, 0418; R-E4); the VCO-2 FINE TUNE pot has a dead zone at the centre (FW 0B6E, not modelled) | the position of the knee; colours not named in the manual |

The engine is built "exact where Roland is exact, parametric where the record is soft". Every D constant is a single named value in `core/jp/constants.h`, so a later measurement replaces it without touching logic.

**Precedence when numbers collide.** If an acceptance criterion that asserts an SN, OM, SCH or FW value cannot be met with the D constants as written, the D constant is retuned by the smallest change that passes, and the new value and the reason go into `DECISIONS.md` and `constants.h`. SN, OM, SCH and FW values and the formulas of §7 are never changed to make a test pass. Acceptance criteria that assert a D value assert the value in `constants.h`, so they follow a retuned constant.

**Precedence when sources disagree.** For what the CPU decides (§7.2: voice assignment, Hold, the arpeggio), FW ranks above OM: the manual describes the behaviour, the firmware is the code that ran. For the analog circuit, SN and SCH rank first; the firmware only sets the key CV, where it agrees with SN (R-E3). An observation of the owner on the original instrument ranks above an FW reading, because the firmware was read by hand from a disassembly that was never run.

**Corrections to `Jupiter-8 research notes.md`.** Four readings changed while writing this spec. Where the notes and this spec differ, this spec wins.

1. **Key names.** The service notes name keys C0 (lowest) to C5 (highest). "A1 = 221 Hz, A3 = 884 Hz" are therefore MIDI 57 and 81 at 8′, and "C2" is middle C (MIDI 60).
2. **Key CV span.** The 1–9 V key CV (key numbers 0–96) covers the 61 keys plus the three octaves of the footage ranges: the firmware adds the VCO-1 and VCO-2 range offsets (0–36 semitones) to the key number before the DAC (SN p.50; FW 060E). VSX-8 adds them as a separate analog term instead (r in R-E4; D, a simplification). The pitch differs only in that computune's fitted slope does not reach that term, so neither a VCO's scale error S nor the share of τh that the two-point fit folds into the slope is corrected on it: at the default voice variation of 50 % (R-E14) up to ±2.0 cents at 2′ and ±1.0 cent at 16′ (±1.2 and ±0.6 of it from S), twice that at 100 %, none at 0 beyond one step of DAC rounding. Arpeggio transposition stays within the 61 keys (R-A4). Fine tune, master tune and all modulation are separate analog voltages summed at each VCO.
3. **Resonance.** The original does not self-oscillate at RES 10. The calibration turns the resonance trimmer fully up (or uses a factory-only switch) to force oscillation, and a hardware replica of this filter states that the original did not self-oscillate. Gap 5 of the notes ("self-oscillation just at 10") is replaced by R-E8.
4. **Cutoff range.** Only the span (8.97 octaves) and the tuning point (442 Hz at slider 4) are binding. The 50 Hz and 25 kHz scope readings were taken with trimmers and sliders moved for convenience and are not end points.

**v1.4 (Dec 5, 2026).** A review against the service-note schematics (`docs/sn-review-2026-12-05.md`) replaced the identity slider law of v1.3 by the two-stage law of R-E16 and corrected R-E1 and R-E4 to R-E12: LFO range, smoothing, delay and random wave; half-wave tremolo; VCA envelope threshold; resonance law; cross-mod slope; pad rise. The stored byte is still the slider's travel, so files, state and host parameters are unchanged.

**v1.5 (Dec 6, 2026).** A second pass over the service manual (`docs/sn-review-2026-12-05.md`, section "Second pass") corrected R-E1 (LFO rate smoothing 0.25 ms; envelope times not smoothed), R-E4 (cross mod from 0 V: saw and pulse modulate upward only), R-E9 (full-wave tremolo with an offset; VCA LEVEL through its biased input network), R-E10 (envelope maxima 6 s and 12 s from the calibration), R-E11 (differential-pair delay converter, 0.68 ms at slider 0) and R-E16 (soft knee of the control stage). The owner decided two calibration anchors, ATTACK 10 = 6 s (R-E10, calibration ¶20) and VCF key follow 1:1 at slider 7.5 (R-E8, calibration ¶13), and one deviation, a VCO LFO MOD depth of g^1.5 (R-E4, D). Files, state and host parameters are unchanged.

**v1.6.** A review of the v3.2 firmware (`docs/fw-review-2026-12-06.md`) adds the provenance tag FW, corrects correction 2 above (the key-CV span serves the footage ranges) and closes the §15.4 question on a firmware table between pot and DAC. The assignment and arpeggio rules of §7.2 follow the firmware from v1.6 on (later steps of the same series).

**v1.7 (Dec 9, 2026).** The open points of the firmware pass (tracking issue #158). SOLO is low-note priority again, which the owner confirmed on the original instrument, and an observation of the owner on the instrument now ranks above a firmware reading. FW joins SN, OM and SCH in the precedence rules. Under Hold, UNISON gives a list key's group to a new or waiting key once that key is up, and a re-pressed list key keeps its entry. The VCO range offsets stay a separate analog term (R-E4), recorded as a simplification of correction 2. Stale rows and references of v1.6 are corrected (later steps of the same series).

**v1.8 (Dec 20, 2026).** The product is renamed VSX-8, identifiers included (D-124): product and plugin name, wordmark, UI texts, the plugin IDs of §9.3, the file extensions `.vsx8` and `.vsx8bank`, the state blob's magic `VSX8`, the standalone's state folder (R-D2), the code identifiers and the build options. Hosts see a new plugin. The files' version key is `"vsx8"`. Files with the old extensions `.vjp8` and `.vjp8bank` or the old key `"vjp8"` (exported again with `"vsx8"`), and blobs with the old magic `VJP8` are still read, and the standalone and the web page take over VJP8's saved state when they have none of their own.

**v1.9 (Dec 21, 2026).** The open points of the assignment and arpeggio rules (0.2.3 series). Under Hold, the arpeggio's note list in UNISON and SOLO follows R-A3's rules for the voice lists: a re-pressed list key keeps its entry, and with a full list a new or waiting key takes the place of the list key that went up longest ago (R-A4, D-130). The restart of the arpeggio's voice turn at the highest voice is listed as a D detail and pinned by AC-A4.2, with its behaviour unchanged (D-128). The UNISON group split stays in §15.4 as a precisely worded check on the hardware (D-129). R-A3's full-list rule for UNISON says that it covers only keys not in the list. Files, state and host parameters are unchanged.

**v1.10 (Dec 22, 2026).** SOURCE MIX follows the original's VCO LEVEL shaper (`docs/source-mix-review-2026-12-21.md`, tracking issue #212): R-E6 drives the two level stages with the shaper's voltages instead of m and 1 − m, so both VCOs are at 0.68 at the centre, and AC-E6.2 pins the shaper. The firmware's dead zone on the VCO-2 FINE TUNE pot is recorded and not modelled (§4.1).

**v1.11 (Dec 23, 2026).** MIDI CC assignments become data (0.3.0 series, tracking issue #222): the active controller map (R-M3) is part of the state, and the fixed CC table of R-M1 becomes the factory map `VSX-8 classic`. MIDI learn is no longer out of scope (§12). The state goes to version 3 (§4.7); older states load with `VSX-8 classic`, so every CC acts as before. Patch and bank files keep their format, but one with more than 100 000 JSON values is now malformed (§4.6). Host parameters are unchanged. A CC can act on each of the 95 assignable controls, with a Step mode for switches and rotaries (R-M3); a CC on a button is a panel input (R-S2). New R-M4: a control learns the next CC received. New R-M5: controller maps are saved as presets that all instances share, and exchanged as `.vsx8midi` files (§4.6, R-D2, R-D5). New R-U5: learn mode, in which the panel shows every assignment and learns new ones. New §5.8: the MIDI button (§5.2) opens the MIDI window, which lists the assignments, manages the presets and starts learn mode; a dropped `.vsx8midi` file opens it too (F-13). Closing an overlay by a click outside it now returns the focus as Esc does (R-U3).

Sources are listed in §15.5.

## 1. Overview

VSX-8 is an eight-voice virtual-analog polysynth that reproduces the sound and the front-panel workflow of the Roland Jupiter-8. One voice (two VCOs with sync and cross-modulation → mixer → HPF → VCF → VCA, two envelopes) is modelled from the service-note schematics and calibration targets. The instrument's two-half architecture is kept: the Upper and Lower halves each have four voices, their own LFO and noise source and their own patch, which gives the Dual, Split and Whole key modes.

VSX-8 runs in three builds, from one engine and one UI:

- a standalone desktop app;
- a VST3/AU instrument plugin;
- a locally hosted web page.

The core loop is: pick a patch or a patch preset → play it (MIDI, computer keyboard or DAW) → move controls on the panel → write the patch to one of 64 memories → load and save banks.

What VSX-8 does not try to be: a clone of one particular unit, or a bit-exact emulation. The engine is a circuit model whose constants come from Roland's documents; where those are silent, the constant is decided, named and listed for later measurement (§15.4).

## 2. Glossary

Every term below is used with exactly this meaning in the rest of the spec.

| Term | Definition |
| --- | --- |
| **Voice** | One of the 8 synthesis voices (§7.1). Voices 1–4 belong to the Upper half, 5–8 to the Lower half. |
| **Half** | **Upper** or **Lower**: four voices that share one LFO, one noise source and one edit buffer. |
| **Key mode** | **WHOLE**, **SPLIT** or **DUAL** (R-A1). Other "modes" are always qualified: assign mode, panel mode, arpeggio mode, PWM mode, VCO-2 mode. |
| **Pool** | The set of voices that one assign rule works on. WHOLE: one pool, voices 1–8. SPLIT and DUAL: the Upper pool (voices 1–4) and the Lower pool (voices 5–8). |
| **Patch** | One complete sound: 24 bytes B0–B23 (0–255) and 14 switch fields W0–W13 (§4.1). "Program" is used only for MIDI program change and host programs. |
| **Patch name** | 0–12 characters, ASCII 0x20–0x7E (§4.4). Carried by every slot and edit buffer; not part of the patch. |
| **Character** | One Unicode code point after NFC normalisation. |
| **Slot** | One of the 64 patch memories. Slot *s* (1–64) is displayed as two digits `bn`, b = 1 + (s − 1) div 8, n = 1 + (s − 1) mod 8: `11` = 1, `18` = 8, `88` = 64. |
| **Patch preset** | One of 8 memories A–H holding a key mode, a Lower slot and an Upper slot (§4.2). |
| **Bank** | All 64 slots with names and the 8 patch presets. |
| **Edit buffer** | The patch currently sounding in a half, plus its patch name. There are two: Upper and Lower. In WHOLE all eight voices use the Upper edit buffer. |
| **Current slot** | Per half: the slot its edit buffer was last loaded from or written to. |
| **EDITED / CLEAN** | Per half. EDITED: a patch field of the edit buffer changed since the last event that clears it (R-P2). Otherwise CLEAN. |
| **Manual** | Per half: the state after MANUAL (F-3) or after an edit-buffer load that does not select a slot (F-13). The display pair shows `--`. Left by selecting or writing a slot or recalling a patch preset. |
| **Panel mode** | UPPER or LOWER: the half that the panel's synthesizer controls, the PATCH NUMBER buttons, MANUAL, WRITE, MIDI control changes and program changes act on. In WHOLE it is always UPPER. |
| **Panel half** | The half selected by the panel mode. |
| **Performance setting** | A value that is not part of a patch or patch preset (§4.3). |
| **Setting** | An option of §4.5. |
| **Controller map** | The assignment of MIDI CC numbers to panel controls (R-M3). One map is active. |
| **Key number (Kn)** | Incoming note − 36, plus the arpeggio's octave transposition. Kn 0 is the lowest key of the 61-key keyboard at 1 V; Kn 24 is middle C at 3 V. |
| **Key down / key up** | A note is *down* from its note-on to its note-off. |
| **Stale key** | A key that was down when F-8, F-11 or CC123 cleared its pool. Until its note-off it is in no pool or list, does not count as down, and never sounds; its note-off is ignored (F-8). |
| **Gate** | Per voice. On while the voice is held by a key, by Hold, or by an arpeggio step; off otherwise. |
| **Held / releasing / free** | A voice is **held** while its gate is on, **releasing** after gate-off until it is free, and **free** when ENV-2 is below 0.001 with the gate off, or before its first note. |
| **Control step** | Every 32 host-rate samples on the absolute sample counter started by `prepare()`. A **control boundary** is the start of a control step. |
| **Lever** | The bender: a spring-loaded horizontal control, −1…+1. |
| **Pad** | The LFO MODULATION touch pad of the performance box: on while any of its sources holds it (R-E12). |
| **Computune** | The auto-tune of R-E3: a two-point fit of each VCO's key-CV line. |
| **WRITE armed** | The state between pressing WRITE and its completion or cancellation (F-6). |
| **MIDI learn** | The state in which a control waits for a CC (R-M4). |
| **Learn mode** | The state of the panel in which it shows the CC assignments and a click arms a control instead of operating it (R-U5). |
| **Split learn** | The state between Shift+click on SPLIT and the next note-on (F-9). |
| **Panel input** | A mouse-down, wheel or typed action on a front-panel control, one of the shortcuts Alt+M, Alt+W, Alt+1…8, or a press through a CC assigned to a button (R-M3). Not panel input: hovering, mouse movement without a pressed button, moving keyboard focus, opening or using an overlay, the computer-keyboard map of §7.7, every other MIDI message, host automation, and any action on a disabled control (§5.2). |
| **Front panel** | The UI reproducing the hardware panel and performance box (§5). |
| **Overlay** | The bank manager, Settings or MIDI window modal. |
| **Display message** | A 2-second notice on the display (§5.4). |
| **Core** | The C++ library `vsx8_core` that owns all synth and panel state (§9.4). |
| **Engine thread** | The one thread that calls the core's `render()` and `midi()` at a given moment: the audio thread while audio runs, otherwise the wrapper's own thread (§9.4). |
| **Host** | The DAW running the plugin. |
| **SN / OM / SCH / FW / D** | Provenance of a constant (preface). |

## 3. Actors & access

- **One local user.** No accounts, no sign-in, no network features; VSX-8 never makes a network request at runtime. The web build loads its files from localhost only.
- **Host (plugin build).** Automates the host parameters (§4.8), saves and restores state per instance, and sends MIDI.
- **External MIDI devices.** Send notes, pitch bend, controllers, program changes and clock. VSX-8 transmits no MIDI (the hardware has none).
- **Several instances.** Plugin instances are independent. Two standalone processes or two browser tabs run independently and share saved state; the last writer wins.

## 4. Data model

### 4.1 Patch

A patch is 24 bytes plus 14 switch fields, in panel order from left to right. Byte *n* is written **Bn**, switch field *n* **Wn**. Bytes are 0–255, as the hardware reads its controls at 8 bits.

| Field | Parameter | Range |
| --- | --- | --- |
| B0 | LFO rate | 0–255 |
| B1 | LFO delay time | 0–255 |
| B2 | VCO LFO mod | 0–255 |
| B3 | VCO ENV mod | 0–255 |
| B4 | Pulse width mod | 0–255 |
| B5 | Cross mod | 0–255 |
| B6 | VCO-2 range | 0–255 (37 semitone steps, R-E4) |
| B7 | VCO-2 fine tune | 0–255, 128 = 0 cents |
| B8 | Source mix | 0–255, 0 = VCO-1 only, 255 = VCO-2 only |
| B9 | HPF cutoff | 0–255 |
| B10 | VCF cutoff | 0–255 |
| B11 | VCF resonance | 0–255 |
| B12 | VCF ENV mod | 0–255 |
| B13 | VCF LFO mod | 0–255 |
| B14 | VCF key follow | 0–255 |
| B15 | VCA level | 0–255 |
| B16–B19 | ENV-1 attack, decay, sustain, release | 0–255 |
| B20–B23 | ENV-2 attack, decay, sustain, release | 0–255 |
| W0 | LFO waveform | 0 sine, 1 saw, 2 square, 3 random |
| W1 | Frequency mod destination | 0 VCO-1, 1 BOTH, 2 VCO-2 |
| W2 | PWM mode | 0 LFO, 1 MANUAL, 2 ENV-1 |
| W3 | VCO-1 range | 0 = 16′, 1 = 8′, 2 = 4′, 3 = 2′ |
| W4 | VCO-1 waveform | 0 triangle, 1 saw, 2 pulse, 3 square |
| W5 | Sync | 0 off, 1 on |
| W6 | VCO-2 mode | 0 NORMAL, 1 LOW FREQ |
| W7 | VCO-2 waveform | 0 sine, 1 saw, 2 pulse, 3 noise |
| W8 | VCF slope | 0 = −12 dB/oct, 1 = −24 dB/oct |
| W9 | VCF envelope select | 0 ENV-1, 1 ENV-2 |
| W10 | VCA LFO mod | 0–3 |
| W11 | ENV-1 key follow | 0 off, 1 on |
| W12 | ENV-1 polarity | 0 normal, 1 inverted |
| W13 | ENV-2 key follow | 0 off, 1 on |

A switch field outside its range is read as 0. The hardware's panel pots are linear and are read, stored and sent to the voice at 8 bits. In VSX-8 the byte is the slider's travel: byte/255 is the position x of R-E16, which turns it into the control voltage (the pot stage) and, for depths and levels, into a control current (the control stage). There is no firmware table between pot and voltage (FW 032F: every other pot byte goes to the voice unchanged), except for VCO-2 RANGE (B6), which follows the firmware table of R-E4 (FW 0418). The firmware also gives the VCO-2 FINE TUNE pot (B7) a dead zone at the centre: readings 123–133 become 128 and all others move 5 counts towards it, so it stores only 5–250 (FW 0B6E–0B82). VSX-8 does not model this (D): its knob writes the stored byte itself over 0–255.

### 4.2 Patch preset

| Field | Range |
| --- | --- |
| Key mode | WHOLE, SPLIT, DUAL |
| Lower slot | 1–64 |
| Upper slot | 1–64 |

### 4.3 Performance settings (not in a patch or patch preset)

| Setting | Range | Default |
| --- | --- | --- |
| Key mode | 0 DUAL, 1 SPLIT, 2 WHOLE | 2 |
| Split point | note 37–96: the lowest note of the Upper pool | 60 |
| Panel mode | 0 LOWER, 1 UPPER | 1 |
| Assign mode | 0 SOLO, 1 UNISON, 2 POLY 1, 3 POLY 2 | 2 |
| Hold Lower / Hold Upper | 0–1 each | 0 / 0 |
| Arpeggio mode | 0 off, 1 UP, 2 DOWN, 3 U&D, 4 RANDOM | 0 |
| Arpeggio range | 1–4 octaves | 4 |
| Arpeggio rate | 0–255 | 128 |
| Arpeggio clock | 0 INT, 1 EXT | 0 |
| Portamento time | 0–255 | 0 |
| Portamento mode | 0 UPPER ONLY, 1 OFF, 2 ON | 1 |
| Bend VCO sensitivity / VCF sensitivity | 0–255 each | 34 / 0 |
| Bend switches VCO-1 / VCO-2 / VCF | 0–1 each | 1 / 1 / 0 |
| LFO mod VCO sensitivity / VCF sensitivity | 0–255 each | 8 / 0 |
| LFO mod switches VCO / VCF | 0–1 each | 1 / 0 |
| LFO mod rise time | 0–255 | 0 |
| Balance | 0–255, 0 = Lower only, 128 = both, 255 = Upper only | 128 |
| Master tune | 0–255, 128 = 0; cents = clamp((v − 128) × 50/127, −50, +50) | 128 |
| Master volume | 0–255; gain = (v/255)² | 255 |
| MIDI receive channel / omni | 1–16 / on–off | 1 / on |
| Memory protect | on/off | on |

Performance settings are saved in state. Recalling a patch preset changes the key mode and sets the panel mode to UPPER; nothing else in this table.

### 4.4 Bank, buffers and names

- One bank always exists. On first run it is the VSX-8 default bank (§15.3).
- Each half has an edit buffer, a current slot and its EDITED and Manual flags. On first run both halves are slot 1, CLEAN, not Manual.
- **Names.** Each slot and each edit buffer carry a patch name of 0–12 characters (ASCII 0x20–0x7E), stored and written to files without trailing spaces. Names are a VSX-8 addition. Every name entering VSX-8 (typing, pasting, files) is normalised in this order: NFC; each character outside 0x20–0x7E becomes one `?`; truncate to 12 characters; remove trailing spaces. An empty name is allowed and shown blank.
  - Loading a slot into an edit buffer copies the slot's name. WRITE copies the edit buffer's name to the target slot. A bank-manager row drop copies the name with the patch.
  - Loading a patch file sets the edit-buffer name from the file.
  - Renaming a row in the bank manager changes that slot's name; every half whose current slot is that slot and which is not Manual takes the new name. Renaming is a write to the slot and is blocked by memory protect (F-7).

### 4.5 Settings

| Setting | Values | Default | Saved in |
| --- | --- | --- | --- |
| Key CV resolution | 14-bit / 12-bit (R-E3) | 14-bit | state |
| Voice variation | 0–100 % in steps of 10 (R-E14); a change acts like `prepare()` | 50 % | state |
| Output routing | MIX (both halves on both channels) / SPLIT (Lower left, Upper right) | MIX | state |
| Velocity → VCA | off / on | off (hardware ignores velocity) | state |
| External clock division | 8th (12 clocks) / 8th triplet (8) / 16th (6) per arpeggio step | 16th | state |
| Oversampling | 2× / 4× | 2× | state |
| Computer keyboard play | on/off | on (standalone, web), off (plugin) | state |
| Zoom | Fit, 50–200 % in steps of 10 | Fit | state |
| Audio/MIDI devices | standalone: JUCE's standard device selector (output device, sample rate, buffer size, MIDI inputs); web: Web MIDI inputs (checkboxes) | standalone: system default output, all MIDI inputs; web: all inputs | standalone: the JUCE standalone properties file; web: IndexedDB key `devices` (R-D5) |

The Settings overlay shows these plus the split point, MIDI receive channel, omni and memory protect.

**Controller map.** The active controller map (R-M3) is saved in state; its default is the factory map `VSX-8 classic`. It is shown in the MIDI window (§5.8), not in the Settings overlay.

**Zoom.** Desktop (plugin and standalone): a percentage sets the window size (percentage × 1820 × 650); Fit opens the window at 100 % if that fits the screen, otherwise at the largest 10 % step that fits; resizing the window afterwards sets the scale directly and selects Fit. The desktop window reopens at its last size. Web: a percentage caps the scale and the canvas fits the viewport up to that cap; Fit fits the viewport. Choosing a percentage leaves Fit; choosing Fit returns to it.

### 4.6 Files

| File | Content |
| --- | --- |
| `.vsx8` patch | JSON: `{"vsx8":2, "name", "bytes":[24], "switches":{…}}` with the 14 switch fields keyed lfo\_wave, mod\_dest, pwm\_mode, vco1\_range, vco1\_wave, sync, vco2\_mode, vco2\_wave, vcf\_slope, vcf\_env\_sel, vca\_lfo, env1\_kf, env1\_pol, env2\_kf (integer values as §4.1). |
| `.vsx8bank` | JSON: `{"vsx8":2, "patches":[64 × patch], "presets":[8 × {"key_mode", "lower", "upper"}]}`, each patch as in a `.vsx8` file without the `"vsx8"` key; `key_mode` 0–2 as §4.3; `lower` and `upper` 1–64. |
| `.vsx8midi` controller map | JSON: `{"vsx8midi":1, "name", "map":[{"cc", "control", "mode"}]}`, one entry per assigned CC; `control` is the key and `mode` one of `value`, `step`, `onoff` (R-M3). |

Files with `"vsx8": 1` are read, and each B6 equal to one of the 37 old snap bytes round(s × 255/36) is replaced by the new snap byte of the same s (R-E4); other B6 values are kept. Files are always written as version 2.

**Reading.** Accepted only with `"vsx8": 1` or `2`, all keys present, arrays of the exact length and integer values in range (bytes 0–255, switches 0–255 with the §4.1 reading for out-of-range values, slots 1–64, key mode 0–2); names are normalised (§4.4); unknown keys are ignored. Anything else, and any file over 1 MiB, is malformed: `Er` (§5.4) and the bank-manager notice.

A file with more than 100 000 JSON values is malformed too, because 1 MiB of small values needs more memory than the web build has.

**Controller-map files.** A `.vsx8midi` file is accepted only with `"vsx8midi": 1`, a name that is not empty after normalisation (§4.4, with 24 characters instead of 12) and a list `map` in which every entry has an integer `cc`, a control key and a mode that keep the rules of R-M3: no reserved CC, no unknown control, no mode the control does not have, and no CC or control twice. The entries may be in any order, unknown keys are ignored, and the limits on size and number of values apply. Anything else is malformed: the whole file is refused, nothing changes, and the display shows no message.

**Export names.** Bank: `VSX-8 bank.vsx8bank`. Patch: the panel half's edit-buffer name with characters outside `A–Z a–z 0–9 - _ space` replaced by `_`; empty or only `_` → `patch`; a Windows reserved name (CON, PRN, AUX, NUL, COM1–9, LPT1–9, any case) gets `_` appended. Controller map: the same rule for the map's name, with `MIDI map` in place of `patch`.

### 4.7 State

State contains the bank, both edit buffers with their names, current slots and EDITED and Manual flags, the last recalled patch preset (or none), the performance settings (§4.3), the §4.5 settings marked "state" and the active controller map with its name (R-M3). Panel transients (display messages, WRITE armed, split learn, a pending MIDI learn (R-M4), a pending first digit, held notes, Hold-sustained notes, the arpeggio note list) are not saved.

The blob begins with the magic `"VSX8"` (`"VJP8"` is also read, from blobs written before the rename) and a u16 version (3), and ends with a CRC32 (IEEE 802.3) of everything before it. The field layout is latitude (§14) and documented in `docs/STATE.md`. The version-1 fields form a prefix that later versions only append to; version 2 has the same fields, and a version-1 blob is read with the B6 migration of §4.6 (bank and both edit buffers); version 3 appends the controller map. A version-1 or version-2 blob loads with the factory map `VSX-8 classic`. A map entry that breaks a rule of R-M3 is read as unassigned: an unknown control id, a reserved CC, a mode the control does not have, or a control that a lower CC already has. Newer version: load bank, buffers and performance settings, ignore the rest (settings and controller map stay as they are), no message. Bad magic, CRC, truncation or unknown older version: discard, first-run state, display message `rE`. Zero-length blob (a new plugin instance): first-run state, no message.

### 4.8 Host parameters (plugin)

| Group | Parameters | Type | ID |
| --- | --- | --- | --- |
| Upper bytes | 24 | `AudioParameterInt` 0–255 | `u_` + `lfo_rate`, `lfo_delay`, `vco_lfo`, `vco_env`, `pwm`, `xmod`, `vco2_range`, `vco2_fine`, `mix`, `hpf`, `vcf_freq`, `vcf_res`, `vcf_env`, `vcf_lfo`, `vcf_kf`, `vca_level`, `env1_a`, `env1_d`, `env1_s`, `env1_r`, `env2_a`, `env2_d`, `env2_s`, `env2_r` |
| Upper switches | 14 | `AudioParameterChoice` with the §4.1 value names | `u_` + the 14 switch keys of §4.6 |
| Lower bytes, Lower switches | 24 + 14 | as Upper | `l_` + the same suffixes |
| Performance | 22 | Int or Choice, as listed below the table | `f_key_mode`, `f_assign`, `f_hold_lower`, `f_hold_upper`, `f_arp_mode`, `f_arp_range`, `f_arp_rate`, `f_arp_clock`, `f_porta_time`, `f_porta_mode`, `f_bend_vco`, `f_bend_vcf`, `f_bend_vco1_sw`, `f_bend_vco2_sw`, `f_bend_vcf_sw`, `f_mod_vco`, `f_mod_vcf`, `f_mod_vco_sw`, `f_mod_vcf_sw`, `f_mod_rise`, `f_balance`, `f_tune` |

That is 38 + 38 + 22 = **98** host parameters, in the order of this table (Upper bytes, Upper switches, Lower bytes, Lower switches, performance). Display names: `Upper ` or `Lower ` followed by the §4.1 parameter name, with the envelope rows expanded (`Upper LFO rate`, `Lower VCF slope`, `Upper ENV-1 attack`). The performance parameters are named, in ID order: `Key mode`, `Assign mode`, `Hold Lower`, `Hold Upper`, `Arpeggio mode`, `Arpeggio range`, `Arpeggio rate`, `Arpeggio clock`, `Portamento time`, `Portamento mode`, `Bend VCO sensitivity`, `Bend VCF sensitivity`, `Bend VCO-1 switch`, `Bend VCO-2 switch`, `Bend VCF switch`, `LFO mod VCO sensitivity`, `LFO mod VCF sensitivity`, `LFO mod VCO switch`, `LFO mod VCF switch`, `LFO mod rise time`, `Balance`, `Master tune`.

**Performance parameter types.** `AudioParameterInt` 0–255: `f_arp_rate`, `f_porta_time`, `f_bend_vco`, `f_bend_vcf`, `f_mod_vco`, `f_mod_vcf`, `f_mod_rise`, `f_balance`, `f_tune`. `AudioParameterChoice` for the other 13, including the two-state ones (`f_hold_lower`, `f_hold_upper` and the five bend and LFO-mod switches, each `OFF`, `ON`); `f_arp_mode` has the choices `OFF`, `UP`, `DOWN`, `U&D`, `RANDOM`, and `f_arp_range` the choices `1`–`4`. VSX-8 uses no `AudioParameterBool`.

Value strings follow R-P4 and R-P5 and are the value v alone, without the legend or the tooltip's engine value: bytes as 0.0–10.0 (`v/25.5`, one decimal) except VCO-2 range (`-12`…`+24` semitones), VCO-2 fine and master tune (cents, one decimal, signed) and balance (`L ‹n› %`, `CENTER`, `U ‹n› %` as R-P4). Choices use the value names of §4.1 and §4.3 in upper case (`SINE`, `SAW`, `SQUARE`, `RANDOM`; `VCO-1`, `BOTH`, `VCO-2`; `LFO`, `MANUAL`, `ENV-1`; `TRIANGLE`, `PULSE`, `NOISE`; `NORMAL`, `LOW FREQ`, `INVERTED`; `SOLO`, `UNISON`, `POLY 1`, `POLY 2`; `DUAL`, `SPLIT`, `WHOLE`; `UP`, `DOWN`, `U&D`; `INT`, `EXT`; `UPPER ONLY`), with these exceptions: ranges `16'`, `8'`, `4'`, `2'`; slope `-12 dB`, `-24 dB`; two-state fields `OFF`, `ON`; VCA LFO mod `0`–`3`; arpeggio range `1`–`4`. The `u_` and `l_` parameters write the Upper and Lower edit buffer whatever the panel mode; in WHOLE the `l_` parameters have no audible effect. A host write of an unchanged value has no effect. Split point, panel mode, master volume, MIDI channel, omni, memory protect, names, the bank and the §4.5 settings live only in state.

**Host programs:** 64, one per slot, named after the slot name; renames and imports update the host's program names. Selecting program *i* selects slot *i* + 1 for the panel half (F-4). Selecting the program that equals the panel half's current slot does nothing (so a host's restore call does not reload an EDITED buffer). The current program is the panel half's current slot − 1.

## 5. Screens

### 5.1 Canvas and scaling

One fixed layout of **1820 × 650 logical px** (2.8:1), drawn entirely as SVG/HTML vectors; no raster images. The layout is scaled uniformly to fit the window, keeping its aspect ratio and letterboxing the remainder in `--body`; the scale is clamped to 50–200 %, and the layout never reflows. Desktop windows have a fixed-aspect constrainer, minimum 910 × 325, maximum 3640 × 1300; on the web the scale stops at 50 % and the page scrolls. Zoom behaviour is §4.5. Overlays are **960 × 520 logical px**, scaled with the canvas and centred.

There is no separate programmer view: the hardware shows every parameter, so the front panel is the whole UI. Every slider and knob shows its value on hover and accepts typed entry (R-U1, R-P4).

### 5.2 Panel layout

Three rows. Boxes are (x, y, w, h); inside each box the controls appear in the order listed, left to right. The 20 px strips at the left and right edges of the canvas are the end cheeks. The synthesizer row and its order follow the hardware panel (OM Figure 1).

**Row 1, synthesizer** (y = 50, h = 290). Each box has a header bar with its legend.

| Section | x, w | Contents |
| --- | --- | --- |
| (master) | 20, 190 | VOLUME knob; BALANCE knob (LOWER … UPPER); ARPEGGIO RATE slider; INT/EXT switch |
| LFO | 218, 120 | RATE slider with two LEDs above it (LOWER, UPPER); DELAY TIME slider; WAVE FORM 4-position rotary (sine, saw, square, RANDOM) |
| VCO MODULATOR | 346, 200 | LFO MOD slider; ENV MOD slider; switch VCO-1 / BOTH / VCO-2; PULSE WIDTH MOD slider; switch LFO / MANUAL / ENV-1 |
| VCO-1 | 554, 140 | CROSS MOD slider; RANGE 4-position rotary (16′, 8′, 4′, 2′); WAVEFORM 4-position rotary (triangle, saw, pulse, square) |
| VCO-2 | 702, 230 | SYNC switch OFF / ON; switch NORMAL / LOW FREQ; RANGE knob (16′ … 2′, 37 detents); FINE TUNE knob; WAVEFORM 4-position rotary (sine, saw, pulse, NOISE) |
| (mixer) | 940, 70 | SOURCE MIX knob (VCO-1 … VCO-2) |
| HPF | 1018, 60 | CUTOFF FREQ slider |
| VCF | 1086, 250 | CUTOFF FREQ slider; RES slider; SLOPE switch (−12 dB/OCT top, −24 dB/OCT bottom); ENV MOD slider; switch ENV-1 (top) / ENV-2 (bottom); LFO MOD slider; KEY FOLLOW slider |
| VCA | 1344, 90 | LEVEL slider; LFO MOD 4-position switch (0 bottom … 3 top) |
| ENV-1 | 1442, 190 | A, D, S, R sliders; KEY FOLLOW switch OFF / ON; POLARITY switch (normal top, inverted bottom) |
| ENV-2 | 1640, 160 | A, D, S, R sliders; KEY FOLLOW switch OFF / ON |

**Row 2, buttons and display** (y = 350, h = 90).

| Section | x, w | Contents |
| --- | --- | --- |
| (tune) | 20, 150 | MASTER TUNE knob; TUNE button |
| ARPEGGIO | 178, 256 | RANGE 1, 2, 3, 4; MODE UP, DOWN, U&D, RANDOM |
| ASSIGN MODE | 442, 136 | SOLO, UNISON, POLY 1, POLY 2 |
| HOLD | 586, 76 | LOWER, UPPER |
| KEY MODE | 670, 106 | DUAL, SPLIT, WHOLE |
| PANEL MODE | 784, 76 | LOWER, UPPER |
| PATCH NUMBER (display) | 868, 150 | four 7-segment digits: a LOWER pair and an UPPER pair |
| PATCH NUMBER 11–88 | 1026, 286 | buttons 1–8; MANUAL |
| PATCH PRESET | 1320, 316 | buttons A–H; MEMORY PROTECT LED; WRITE |
| TAPE MEMORY | 1644, 156 | SAVE, VERIFY, LOAD; DATA CHECK LED |

**Row 3** (y = 450, h = 180).

| Section | x, w | Contents |
| --- | --- | --- |
| Performance box | 20, 620 | switches VCO-1 BEND, VCO-2 BEND, VCF BEND, VCO MOD, VCF MOD (each OFF / ON); sliders BEND VCO, BEND VCF, LFO MOD VCO, LFO MOD VCF; LFO MOD RISE TIME knob; LFO MODULATION pad; PORTAMENTO knob; switch UPPER ONLY / OFF / ON; BENDER lever |
| (right) | 1500, 300 | text buttons BANK, SETTINGS and MIDI; wordmark `VSX-8` |

The row between the two boxes (x 640–1500) is plain panel: there is no on-screen keyboard (§12). In learn mode it holds the status line (R-U5).

Sliders are 20 × 180 px in row 1 and 20 × 100 px in the performance box, with a tick scale 0–10. Every slider and knob position is its byte: position = byte/255. The VCO-2 RANGE knob snaps to its 37 semitone positions, the centre of each firmware zone of R-E4 (0, 11, 17, … 85 … 170 … 243, 255). Buttons are 24 × 34 px with an LED. Knobs are 40 px rotary. Switches with n positions are vertical slide switches; 4-position rotaries are drawn as rotary selectors.

**Button behaviour.**

- ARPEGGIO RANGE: four radio buttons. ARPEGGIO MODE: clicking an unlit mode button selects that arpeggio mode, turning the arpeggio on if it was off; clicking the lit one turns the arpeggio off (F-11).
- ASSIGN MODE, KEY MODE, PANEL MODE: radio buttons. In WHOLE, PANEL MODE LOWER is disabled (below).
- HOLD LOWER, HOLD UPPER: toggles (F-10).
- PATCH NUMBER 1–8, MANUAL, PATCH PRESET A–H, WRITE: F-3 to F-6.
- TUNE: F-12.
- TAPE MEMORY: each button opens the bank manager; SAVE then acts as its Export bank button and LOAD as its Load file… button, and VERIFY only opens it (the hardware's cassette interface is replaced by files, F-13).
- BANK, SETTINGS and MIDI open their overlays (§5.5, §5.6, §5.8). In learn mode MIDI ends it and returns to the MIDI window (R-U5).
- The pad is held while any of its sources holds it (R-E12). The mouse holds it from mouse-down until mouse-up anywhere, window blur or editor close; with keyboard focus on the pad, Enter holds it while Enter is down.
- **Disabled control.** Outside learn mode (R-U5) the only one is PANEL MODE LOWER while the key mode is WHOLE. Its cap and caption are drawn at 40 % opacity, its tooltip reads `Not available in WHOLE`, and it stays in the Tab order with `aria-disabled="true"`. A click or Enter on it does nothing and is not panel input.

**LEDs.**

| LED | Lit |
| --- | --- |
| LFO RATE LOWER / UPPER | during the first half of each cycle of that half's LFO, as sampled at each UI update; in WHOLE both follow their own LFO |
| ARPEGGIO RANGE | the selected range |
| ARPEGGIO MODE | the active mode; none when the arpeggio is off |
| ASSIGN MODE, KEY MODE, PANEL MODE | the selected one |
| HOLD LOWER / UPPER | while that hold is on |
| TUNE | for 1 s after a press |
| PATCH NUMBER 1–8 | the first digit while it is pending (F-4); all eight blink while WRITE is armed; otherwise off |
| MANUAL | while the panel half is Manual |
| PATCH PRESET A–H | the last recalled or written preset, while the key mode and both current slots still equal that preset and neither half is Manual; all eight blink while WRITE is armed |
| MEMORY PROTECT | while memory protect is on |
| WRITE | blinks while WRITE is armed |
| DATA CHECK | for 2 s after a file was loaded or exported successfully |
| SPLIT | blinks during split learn (F-9), whatever the key mode; otherwise as KEY MODE |

Every blinking LED is on for 400 ms and off for 400 ms, starting on at the moment its blinking state begins.

### 5.3 Display

Four red 7-segment digits with decimal points, in two pairs labelled LOWER and UPPER.

| State | LOWER pair | UPPER pair |
| --- | --- | --- |
| Slot selected | the Lower half's current slot, `bn` | the Upper half's current slot |
| WHOLE | blank | as above |
| Manual (per half) | `--` | `--` |
| EDITED (per half) | both decimal points of that pair lit | same |
| First digit pending | the panel half's pair shows the digit and `-` (`3-`) | same |
| Split learn | unchanged | `SP` |
| Display message | blank | the message text (§5.4) |

**Priority** (highest first): display message → `SP` → pending digit → slot display. The decimal points show EDITED in every state except during a display message. When a message ends, the state below it shows again. The display's tooltip shows both halves in full (`UPPER 23 BRASS · LOWER 15 BASS`, `UPPER MANUAL BRASS`); in WHOLE only the Upper half.

**Glyphs** (segments a top, b upper right, c lower right, d bottom, e lower left, f upper left, g middle): digits 0–9 standard; `P` = a b e f g; `r` = e g; `E` = a d e f g; `o` = c d e g; `k` = a c e f g; `S` = a c d f g; `-` = g.

### 5.4 Display messages (2 s, shown on the UPPER pair and as a tooltip under the display)

| Message | Text | Tooltip |
| --- | --- | --- |
| Memory protected | `Pr` | MEMORY PROTECTED |
| Not a valid file | `Er` | FILE ERROR |
| Write completed | `ok` | WRITE COMPLETED |
| State reset | `rE` | STATE RESET |

A new message replaces the current one and restarts its 2 s. Any panel input dismisses a message, then acts.

### 5.5 Bank manager (overlay, 960 × 520, centred)

- **Patch list:** 64 rows: slot display (`11`…`88`) and patch name. Rows that are the current slot of a half are marked `U`, `L` or `UL`. The list scrolls.
- **Preset list:** 8 rows A–H: key mode, Lower slot, Upper slot with both names (`SPLIT · L 15 BASS · U 12 BRASS`).
- **Renaming:** a double-click on a name cell edits it (a double-click on the slot cell of a row selects the slot for the panel half; rows are dragged by the slot cell); Enter or leaving the cell commits (normalised, §4.4); Esc reverts; closing the overlay commits. Under memory protect the commit is refused with `Pr` and the notice.
- **Edit-buffer target:** a drop area labelled `EDIT BUFFER (UPPER)` or `EDIT BUFFER (LOWER)` after the panel half, showing that edit buffer's name.
- **Buttons:** Load file… (`.vsx8`, `.vsx8bank`); Export bank; Export patch (the panel half's edit buffer); Memory protect toggle; Close.
- **Rows:** drag a patch row onto a patch row: copies patch and name over the target, without confirmation, honouring memory protect; edit buffers and current slots are unchanged. Drag a patch row onto the edit-buffer target: loads patch and name into the panel half's edit buffer, Manual. A double-click on a preset row recalls it (F-5).
- **Notices** (inline, 4 s; file names longer than 40 characters are shortened in the middle with `…`): "Not a VSX-8 file: ‹file name›" (with `Er`); "Could not read ‹file name›" (with `Er`); "Memory is protected." (with `Pr`); "Loaded ‹file name›"; "Exported ‹file name›"; "Could not write ‹path›" (standalone export failure).
- **File dialogs:** the OS open/save dialog (web: the browser's file picker; exports are downloads). Cancel changes nothing. Esc, Close, or a click outside the overlay closes it.

### 5.6 Settings (overlay, 960 × 520)

- **Contents:** the §4.5 settings; split point (a note name and number, `C4 (60)`, typed as a number 37–96); MIDI receive channel, omni and memory protect; the device section.
- **Device section, standalone:** an "Audio/MIDI devices…" button that opens JUCE's standard device selector.
- **Device section, web:** checkboxes for the Web MIDI inputs.
- **States:** no Web MIDI (unsupported or permission denied): the MIDI part reads "MIDI not available — use the computer keyboard." Unplugged devices disappear from the lists without an error.
- A one-line status area shows "Could not save state: ‹reason›" when saving fails (F-15). Settings changes apply immediately.

### 5.7 Web page and fallback states

| State | What is shown |
| --- | --- |
| Before the first user gesture | The full panel with the display blank and all LEDs off. A centred card reads "Click or press any key to start VSX-8". The click or key that dismisses the card is not passed on to any control or to the keyboard. Then audio starts, Web MIDI is requested, and the panel lights. |
| Not cross-origin isolated, no AudioWorklet, or WASM failed to load | The UI is replaced by a centred message naming the problem and how to fix it, for example: "VSX-8 needs to be opened from http://localhost:5173 (cross-origin isolation is off)." |
| No audio output possible (the context fails to start) | "No audio output available." Everything else stays usable: the core runs without audio output as §9.4 (No audio running) describes. |
| Desktop (plugin or standalone) without WebView2 / WebKitGTK | The editor shows a plain JUCE label: "VSX-8 needs Microsoft Edge WebView2 / WebKitGTK to show its panel." The engine, MIDI, automation and state keep working. |

### 5.8 MIDI window (overlay, 960 × 520)

- **Active map:** its name, followed by "(edited)" when its assignments differ from those of the preset it is named after, or by "(not saved)" when no preset has its name. Buttons: Learn; Save; Save as…; Export….
- **Presets** (R-M5): the factory presets first, then the saved ones by name. The factory presets and the one the active map is named after are marked. One preset is chosen: at first the active map's, then the one clicked, saved, renamed or imported last. Buttons for the chosen preset: Load, Rename, Delete, Export…; and Import….
- **Assignments:** one row per assigned control, in the order of the panel (R-U3): the control's ARIA name, its CC, its mode and a Clear button. The mode of a switch or rotary can be changed to another one it has (R-M3). An empty map reads "No assignments. Press Learn to start."
- **Learn** closes the window and starts learn mode; leaving learn mode with Esc or the MIDI button returns to the window (R-U5).
- **Save** stores the active map under its name. It is disabled when that is the name of a factory preset and when nothing has changed. **Save as…** asks for a name.
- **Load** makes the chosen preset the active map; a double-click on a preset does the same.
- **Export…** beside the active map writes it as it is, changes included; **Export…** under the presets writes the chosen preset.
- **Import…** adds a file and chooses it; the active map stays. A name in use asks to replace that preset or for another name; a factory preset's name asks for another name.
- **Questions.** The window asks once before it replaces a preset, before it deletes one, and before Load when the active map has the contents of no preset, so that its changes would be lost. Cancel changes nothing. The second click of a double-click presses no button, so it never answers a question that the first one opened. Questions and name fields appear in the bottom line of the window; until they are answered or cancelled, everything else in it except Close is disabled. A refused name (R-M5) says why and asks for another one.
- **Notices** (inline, 4 s, file names shortened as in §5.5): "Loaded ‹name›"; "Saved ‹name›"; "Renamed ‹name› to ‹name›"; "Deleted ‹name›"; "Imported ‹name›"; "Exported ‹file name›"; "Not a VSX-8 MIDI map: ‹file name›"; "Could not read ‹file name or path›"; "Could not write ‹path›"; "‹name› is no longer there." (deleted by another instance); "VSX-8 is busy. Try again." Names of presets stand in quotation marks. While the saved presets cannot be read, the list says so.
- **Closing:** Close, a click outside the window, or Esc. While a question or name field is open, Esc cancels only that. The focus returns to the MIDI button. When a focused button disappears or is disabled, the focus moves on inside the window.

## 6. Flows

### F-1 Start

1. **Standalone:** load `state.bin` (R-D2); if it is unreadable or fails §4.7, rename it to `state.bad` (replacing an older one) and start from first-run state with `rE`. Open the window (§4.5 Zoom). MIDI and notes work from the first render.
2. **Plugin:** first-run state, or the host's saved state. The editor shows the current state when opened.
3. **Web:** load state from IndexedDB (R-D5); show the start card (§5.7); on the first click or key, start audio and request Web MIDI; then the panel lights.
4. In every build `prepare()` runs computune (R-E3), as the hardware does at power-on.

### F-2 Panel edits

1. A move of a synthesizer control (row 1 except the master box) that changes a patch field writes it to the panel half's edit buffer and sets that half EDITED. Performance controls change their setting and never set EDITED.
2. A Manual half stays Manual. Edits never change a current slot.
3. A panel input while WRITE is armed cancels the write (F-6), then acts; exceptions are listed in F-6.
4. The synthesizer controls always show the panel half's edit buffer. Changing the panel mode redraws them.

### F-3 Manual

Pressing MANUAL makes the panel half Manual and CLEAN. In software the controls already show the edit buffer, so the patch is unchanged; the display pair shows `--`; the current slot and the name are unchanged.

### F-4 Selecting a slot

A slot is selected for the panel half by two presses of the PATCH NUMBER buttons, a MIDI program change 0–63, a host program, or a double-click on a slot cell in the bank manager.

1. **Two digits.** The first press sets the pending digit *b* (its LED lights, the pair shows `b-`). A second press *n* within 5 s selects slot (b − 1) × 8 + n. After 5 s without a second press, or on any other panel input, the pending digit is dropped (OM: the display reverts) and that input then acts.
2. Load the slot's patch and name into the half's edit buffer: CLEAN, not Manual, current slot = that slot.
3. Sounding voices keep sounding and take the new patch at the next control boundary, through the control-voltage smoothing of R-E1.

### F-5 Recalling a patch preset

Pressing PATCH PRESET *X* (or a double-click on its row): set the key mode; load the preset's Lower slot into the Lower half and its Upper slot into the Upper half as F-4 steps 2–3; panel mode UPPER; a pending digit is dropped. If the preset changes the key mode, F-8 applies; if the key mode stays the same, sounding voices keep sounding and take the new patches (F-4 step 3).

### F-6 Write

1. WRITE arms (LEDs blink, §5.2). WRITE again cancels. Any other panel input except PATCH NUMBER and PATCH PRESET cancels and then acts. Notes, MIDI, host automation and overlays do not cancel, except a press through a CC assigned to a button, which is a panel input (R-S2).
2. **Patch:** two PATCH NUMBER presses (as F-4 step 1; the 5 s timeout drops the first digit and keeps WRITE armed) → target slot.
3. **Patch preset:** one PATCH PRESET press → target preset.
4. Memory protect on → `Pr`, nothing written, disarm.
5. Otherwise, patch: write the panel half's edit buffer (patch and name) to the slot; that half: current slot = target, CLEAN, not Manual; `ok`. Patch preset: write the key mode and both halves' current slots; the preset LED lights; `ok`.

### F-7 Memory protect

A toggle in the bank manager and in Settings; on by default; saved. It blocks WRITE, renames, bank-manager row drops onto slots, and `.vsx8bank` loads. Edit buffers are never protected. A blocked action shows `Pr` (and the notice in the bank manager). The hardware's per-patch protect is not reproduced (§12).

### F-8 Key mode and panel mode

1. A key-mode change (button, patch preset or host) takes effect at the next control boundary: all gates go off and the voices release; Hold-sustained notes, the UNISON and SOLO key lists and the arpeggio note list are cleared; the Hold settings, the hold pedal and the arpeggio mode are kept. Keys that are down at that moment become stale (glossary): they never re-sound, do not count as down for R-A2, and their note-off is ignored.
2. Entering WHOLE sets the panel mode to UPPER. The Lower edit buffer and current slot are kept and return when leaving WHOLE (OM: entering SPLIT from WHOLE keeps the WHOLE patch on the Upper half).
3. A panel-mode change redraws the synthesizer controls and drops a pending digit. It does not affect sound.
4. An assign-mode change acts as step 1 on all pools.

### F-9 Split point

Shift+click on SPLIT (keyboard: Shift+Enter) starts split learn in any key mode (`SP`, the SPLIT LED blinks). The next note-on in 37–96 from any source sets the split point to that note, does not sound, and ends split learn; notes outside 37–96 play as usual and learning continues. Shift+click again or any other panel input ends split learn without change (the other input then acts). MIDI and host changes, including a key-mode change, do not end it, except a press through a CC assigned to a button, which is a panel input (R-S2). The split point can also be typed in Settings. A split-point change acts on notes played afterwards.

### F-10 Hold

- **Which pools.** WHOLE and DUAL: every pool is held while HOLD LOWER or HOLD UPPER is on. SPLIT: each pool has its own HOLD.
- **Effect.** While a pool is held, a key-up does not turn a gate off. When the hold ends, the voices whose key is up are gated off. R-A3 has the details per assign mode, R-A4 for the arpeggio.
- **Hold pedal (CC64 ≥ 64, Space key).** The pedal is down while either source holds it down, and goes up when the last of them goes up. WHOLE and DUAL: the pedal holds every pool while it is down. SPLIT: the Lower pool only. The pedal going up also turns off the HOLD settings of the pools it controls (OM).

### F-11 Arpeggio

1. Clicking an unlit ARPEGGIO MODE button while the arpeggio is off turns it on in that mode and sets the assign mode to POLY 2 (OM). Clicking an unlit button while the arpeggio is on only changes the arpeggio mode. Turning the arpeggio on through the host parameter does not change the assign mode. The arpeggio range is the last one selected (4 at first run; OM: range 4 after power-on) and is saved like every performance setting. The assign mode can be changed afterwards and stays when the arpeggio is turned off.
2. The arpeggio pool: SPLIT: the Lower pool; WHOLE: the pool; DUAL: both pools (each step plays one voice in each).
3. While the arpeggio is on, keys of the arpeggio pool do not gate voices directly; they form the note list and the steps play (R-A4).
4. Turning the arpeggio on or off, from any source, gates off every voice of the arpeggio pool and clears the note list; keys of the arpeggio pool that are down at that moment become stale (F-8). A key-mode change or an assign-mode change does the same (F-8). A change from one arpeggio mode to another keeps the note list and the step counter (R-A4).

### F-12 Tune

Pressing TUNE runs one computune pass (R-E3) at the next control boundary and lights the TUNE LED for 1 s. Sounding voices are not interrupted (D: the hardware mutes for about three seconds).

### F-13 Bank manager and files

- **Load file…** (or TAPE MEMORY LOAD, which opens the bank manager first, or a file dropped anywhere on the window: only the first file of a drop is used; the bank manager opens to show the result, except for `.vsx8midi`, below): `.vsx8` → the panel half's edit buffer with its name, Manual, CLEAN, notice "Loaded ‹file›", DATA CHECK LED. `.vsx8bank` → replaces all 64 slots, names and the 8 patch presets (memory protect on: `Pr`, nothing written); edit buffers, current slots and flags are unchanged.
- **Export bank** (or TAPE MEMORY SAVE, which opens the bank manager first) writes the bank; **Export patch** writes the panel half's edit buffer.
- An import or row drop that overwrites a current slot does not change an edit buffer.
- A `.vsx8midi` file dropped on the window opens the MIDI window (§5.8) and is imported there (R-M5).

### F-14 Program change

Program change 0–63: select slot pc + 1 for the panel half (F-4 steps 2–3). 64–71: recall patch preset A–H (F-5). 72–127: ignored. A program change or a host program selection does not cancel an armed WRITE or split learn; a slot selection leaves a pending digit in place.

### F-15 Close, reload, relaunch

- **Standalone:** state is saved 1 s after the last change, at least every 5 s during continuous changes, and on quit, by writing a temporary file and renaming it over `state.bin`; `bank.vsx8bank` (canonical, R-D3) is written beside it at the same time as a copy for the user and is never read back. If the directory cannot be created or written, the Settings status line shows "Could not save state: ‹reason›" and VSX-8 keeps running.
- **Plugin:** state is saved whenever the host asks. Closing the editor releases computer-keyboard notes and the pad, returns the lever to centre, and leaves the engine running.
- **Web:** the same timing as the standalone, plus a final save on `visibilitychange` (hidden) and `pagehide`, into IndexedDB (R-D5). Without IndexedDB, or when a write fails, VSX-8 keeps running in memory and shows a one-line banner "Changes will not be saved in this browser."
- An action interrupted by a close or reload is lost, with any edits after the last save. The next start shows the last saved state.

## 7. Rules

The sound-engine rules define what VSX-8 sounds like; the engine tests in §13.1 check them numerically. Every constant has a provenance (SN, OM, SCH, FW, D; preface). Units: pitch in cents or octaves, times in seconds, voltages in volts where the hardware's key CV is meant, and signal levels in a normalised unit where **1.0 = 5 V** (the hardware's VCO waveforms are 10 Vp-p). All D constants live in `core/jp/constants.h`, one named value each. A byte written as a letter with the suffix *s* (B10s) is the smoothed byte of R-E1. Everywhere in this spec `round(x) = floor(x + 0.5)`.

### 7.1 Sound engine

**R-E1 Rates, control, smoothing.**

- The engine runs at the host sample rate; supported and tested host rates are 44.1–192 kHz (below 44.1 kHz it runs, with every filter corner clamped to 0.45 × its rate, untested). The voice path (R-E4 to R-E9) runs at 2× or 4× oversampling (Settings) with a half-band decimator of ≥ 100 dB stop-band attenuation; the output stage runs at the host rate.
- LFOs, delay and pad gains, the lever, key-CV lags and all modulation sums are computed at each control step and linearly interpolated per sample. Envelopes are computed per host-rate sample. Values computed per control step or per host-rate sample are linearly interpolated to the oversampled rate where the voice path uses them. Cross-modulation and sync are computed per oversampled sample.
- **Control-voltage smoothing.** The hardware refreshes each patch voltage through a sample-and-hold with an RC filter. Every patch byte is used through a one-pole low-pass on its voltage byte (R-E16), computed per control step: τ = 0.25 ms for B0 (LFO rate; SCH, p.13 and p.46: C9 is 0.47 µF and sees 15 kΩ ∥ the 560 Ω posistor ∥ 27 kΩ ∥ about 245 kΩ = 528 Ω, τ = 0.248 ms; at 44.1–96 kHz this is shorter than a control step, so B0 follows its byte within two control steps) and τ = 10 ms for all other smoothed bytes (SCH: 1 kΩ, 10 µF on most lines). Not smoothed, so they take their new voltage byte at the next control boundary: the six envelope times A, D and R of both envelopes (B16, B17, B19, B20, B21, B23; SCH, both controller boards and p.16: their sample-and-hold outputs go straight to the module, where the IR3R01 time inputs have only series resistors, 22 kΩ, 19 kΩ and 19 kΩ, and no capacitor), B6 (VCO-2 range) and all switch fields. The sustain bytes keep τ = 10 ms. A slot selection therefore moves the smoothed voltages over about 10 ms and changes the envelope times at once.
- All incoming events (MIDI, commands) take effect at the first control boundary at or after their absolute sample position, so results do not depend on host block size.
- Latency is the decimator's group delay; `latencySamples()` reports it and the plugin calls `setLatencySamples`. Changing the oversampling acts like `prepare` (voices stop, state kept) and updates the reported latency.
- Web: an AudioWorklet runs the same `vsx8_core` compiled to WASM at the context's rate; no resampler.

**R-E2 Levels.**

| Signal | Level | Source |
| --- | --- | --- |
| Every VCO waveform | ±1.0 (10 Vp-p) | SN: 10 Vp-p at TP4 |
| Noise | RMS 0.167, peaks within ±0.58 (R-E6) | SN: "≈5 Vp-p dense peaks"; the distribution is D |
| VCF pass-band gain | 0.4533 (68 kΩ / 150 kΩ) | SCH |
| VCA constant | 0.662, so a ±1.0 square gives ±0.30 at the voice output with LEVEL 255, filter open, RES 0 | SN: 3 Vp-p at TP6 |
| Engine output factor | 0.210, so that single voice is −24 dBFS | D |

**R-E3 Key CV, computune, portamento.**

- **Key voltage.** The nominal key voltage is `Vn(Kn) = 1 + Kn/12` volts (SN: 1 V/octave, key numbers 0–96 = 1–9 V). Incoming notes 24–127 are played, others are ignored including their note-off; Kn is clamped to −12…108 (0–10 V).
- **Per-VCO line.** Each of the 16 VCOs has a pair (W, T): volts per semitone and the voltage of Kn 84. Its DAC voltage is `Vdac = q · round((T − W·(84 − Kn)) / q)`, `q = 10 / 2^bits` (bits = 14 or 12, Settings), clamped to 0…10 − q (SN: `VKn = T − W·(84 − Kn)`; 0.61 mV steps at 14 bits).
- **Deviation.** For a VCO at voltage V, `c(V, Kn)` is its pitch in cents relative to `440 · 2^((Kn − 33)/12)` Hz, computed from R-E4 with range 8′, fine tune, master tune, bend and all modulation at zero and the post-tune offset P at zero.
- **One pass**, per VCO: with the current (W, T), let `Va = Vdac(24)`, `Vb = Vdac(84)`, `ca = c(Va, 24)`, `cb = c(Vb, 84)`. Then `W ← (Vb − Va) / (60 + (cb − ca)/100)` and `T ← Vb − W·cb/100` (SN; with Va = 3 V and Vb = 8 V this is the printed algorithm: +20 cents at 3 V and −30 cents at 8 V give W = 0.084 V and T = 8.025 V).
- **When.** `prepare()` resets every VCO to W = 1/12, T = 8 and runs two passes (SN: two passes at power-on). TUNE runs one pass from the current values (F-12). After each pass the post-tune offsets P are redrawn (R-E14).
- **Portamento.** Each VCO's key voltage Vv follows its Vdac, and each voice's nominal key voltage Vk follows Vn, through a one-pole lag `V' = (target − V)/τp` computed per control step (SCH: an IR3109 used as four slew limiters per half). `τp = 0.002 · 750^(t/255)` s for portamento time byte t ≥ 1 (D: 2 ms…1.5 s). The lag is bypassed (V = target) when t = 0, when the portamento mode is OFF, for voices 5–8 when the mode is UPPER ONLY (SCH: separate Upper and Lower gating), and for a voice's first note after `prepare()`.
- **Key note.** `nk = 36 + 12·(Vk − 1)`: the voice's key as a fractional note number, including portamento and arpeggio transposition, excluding range, bend and modulation. It drives the VCF key follow and the envelope key follow.

**R-E4 VCO pitch.** For VCO v ∈ {1, 2} of a voice:

```
x  = (Vv − 3.75) + r + (fine + tune + bend)/1200 + m          [octaves]
fi = 440 · 2^( S·x + (O + P)/1200 )
f  = fi / (1 + τh·fi)          clamped to 0.01 Hz … 0.45 × oversampled rate
```

- S, O, τh: the VCO's scale factor, offset in cents and high-frequency time constant (R-E14); P its post-tune offset. With variation 0 they are 1, 0, 0, 0.
- **Range r.** VCO-1: W3 − 1 octaves (16′ = −1 … 2′ = +2). VCO-2: `(s − 12)/12` with s from the firmware table (FW 0418): s = 0 for B6 ≤ 7; ⌊(B6 − 2)/6⌋ for 8–73; 12 for 74–93; ⌊(B6 − 16)/6⌋ for 94–159; 24 for 160–179; ⌊(B6 − 30)/6⌋ for 180–245; 36 for B6 ≥ 246 (OM: quantised to semitones; 16′ at byte 0, 8′ at 85, 4′ at 170, 2′ at 255). r is an analog term outside the tuned key-CV line, while the firmware adds the range to the key number before the DAC (preface correction 2; D).
- **fine:** VCO-2 only, `clamp((B7s − 128) × 50/127, −50, +50)` cents (OM ±50). **tune:** master tune in cents (§4.3).
- **bend:** `1500 × (bend VCO sensitivity/255) × lever` cents, for VCO-1 only if its bend switch is on, for VCO-2 only if its switch is on (SN: the calibration reaches ±1 octave below the slider's maximum; the 1500-cent maximum is D).
- **Modulation m** (octaves), with d1 = 1 if W1 ∈ {0, 1} and d2 = 1 if W1 ∈ {1, 2}, else 0:
  - `dv × 1.0 × g(B2s/255)^1.5 × lfo × g_delay` (SN: full LFO MOD is a 2-octave swing, ±1200 cents at slider 10, adjustment 22, p.37; pot network of B2 and g: R-E16. The power 1.5 is D, a deliberate deviation from the circuit, which is linear in g: the owner's listening against factory patches (MID STRINGS at 2.0, CHORUS ORGAN at 2.2) puts their vibrato at about ±17 and ±22 cents, which the linear law gives only at 1.3 and 1.4; the power matches both and keeps the knee and the full-scale calibration. Slider 1.5 gives about ±9 cents, 2.0 ±21, 2.2 ±26, 3.0 ±53, 5 ±150 cents);
  - `dv × 3.0 × g(B3s/255) × e1s` (SN: full ENV MOD is 3 octaves; e1s is the signed ENV-1 of R-E10; pot network of B3 and g: R-E16. Slider 0.7 gives about 0.05 octave, 5 gives 1.39 octaves);
  - `1.0 × (LFO mod VCO sensitivity/255) × lfo × g_pad`, both VCOs, when the LFO mod VCO switch is on (R-E12; depth D);
  - VCO-1 only: `1.5 × g(B5s/255)/g(0.5) × c2`, with c2 VCO-2's selected waveform w2 of R-E5 measured from 0 V in units of 5 V: `c2 = w2 + 1` (0…2, that is 0…+10 V) for saw and pulse, `c2 = w2` (±1, ±5 V) for sine and noise (SCH: at the VCO-2 mux, p.15, the saw runs 0…+10 V, the pulse switches between 0 and +10 V, the sine is ±5 V and the noise is AC-coupled through C1, p.14; the cross-mod path, R102A 100 kΩ into OTA IC18A, is DC-coupled; SN: calibration ¶9, p.33, nulls its balance at 0 V input and ¶10 sets VR11 so that a held-high square, +10 V, raises VCO-1 by 3 octaves at slider 5; g: R-E16). So at slider 5 a saw or pulse moves VCO-1 between its own pitch and 3 octaves above it, a sine ±1.5 octaves. Full scale is 6.95 octaves per 10 V; below slider 1.0 it is under 0.03 octave per 10 V.
- **VCO-2 LOW FREQ** (W6 = 1): the term `(Vv − 3.75)` is replaced by −7.75, so VCO-2 ignores the keyboard and runs at 2.04 Hz at 8′ (1.02 Hz at 16′, 8.18 Hz at 2′) before fine tune and modulation (OM: keyboard-independent low-frequency signals; the frequency is D).
- lfo is the LFO of the voice's half (R-E11).

**R-E5 VCO waveforms, sync, PWM.** Each VCO has a phase p ∈ [0, 1) that advances by f divided by the oversampled rate per oversampled sample and wraps at the reset. Phases are free-running: VCOs run from `prepare()` regardless of gates and start at phases drawn from the variation generator (R-E14). Phases and their increments are kept in double precision or in fixed point of at least 32 fractional bits.

| Waveform | Definition | Source |
| --- | --- | --- |
| Saw | `2p − 1` (rising) | SCH |
| Triangle (VCO-1) | `4·|p − 0.5| − 1` | SCH: full-wave rectified saw; polarity D |
| Square (VCO-1) | +1 for p < 0.5, else −1 | SCH |
| Pulse | +1 for p < duty, else −1 | SCH |
| Sine (VCO-2) | `cos(2πp)` | SCH: shaped from the triangle; ideal shape D |
| Noise (VCO-2) | the noise signal of the voice's half (R-E6) | SCH |

- **Pulse width.** `duty = clamp(0.5 + ddev + 0.4921·cv, 0.0079, 0.9921)` for both VCOs, ddev the voice's duty-centre deviation of R-E14 (SN: at full PWM the space is 30 µs at middle C with A = 442 Hz, 0.79 % of the period; OM: slider 0 is a square). cv by PWM mode: MANUAL `g(B4s/255)`; LFO `g(B4s/255) × (1 + lfo)/2`, lfo not delayed (OM: the pulse swings from the square to the limit set by the slider and back; mapping D); ENV-1 `g(B4s/255) × e1s` (D: with inverted polarity the duty goes below 50 %). g is the control stage of R-E16 (SCH: voice board TR14A).
- **Sync** (W5 = 1): at each wrap of VCO-1, VCO-2's phase is set to 0 at the same sub-sample instant (SCH: VCO-1's reset pulse resets VCO-2's integrator). It also applies in LOW FREQ.
- **Cross-modulation** uses VCO-2's level c2 of R-E4 from the previous oversampled sample (D).
- **Band-limiting.** Every step and slope discontinuity (resets, pulse and square edges, sync resets of any waveform) is band-limited: with sync and cross-modulation off, at a 96 kHz host rate and 2× oversampling, all alias components of a saw below 20 kHz are more than 70 dB below its fundamental (AC-E5.4). The hardware's ≈1 µs reset time and the notch it leaves on the triangle are not modelled (§12).

**R-E6 Noise and source mix.**

- One noise generator per half (SCH: one selected transistor per module controller), so the four voices of a half share one noise signal. Each host-rate sample is the sum of four draws u/2 (u as in R-E14, so each is uniform in [−0.5, 0.5)) from the half's generator × 0.289 (RMS 0.167; the ±1.0 limit of R-E2 is never reached). Each value is held for the oversampled samples of its host-rate sample (zero-order hold, D).
- `x = g1·lv1·w1 + g2·lv2·w2`, w1 and w2 the selected waveforms, lv1 and lv2 the level deviations of R-E14. Each VCO level is its own OTA behind a control stage (SCH), and the module controller's VCO LEVEL shaper makes the two drive voltages from the one SOURCE MIX voltage (SCH: IC2 with D1 and D2, board OPH123A, S/N 202100 up, SN p.46). With m = B8s/255 and the line voltage `vm = 0.9725 × 5 V × m` (R100 1 kΩ loaded by both halves):
  - VCO-1: `a1 = 15·R17/R18 − vm·R17/R19 = 7.000 − 1.4359·vm`, `V1 = a1 − i1·R17`, where i1, the current of D1 with d the voltage across it, solves `(a1 − i1·R17 − d)/R16 = (d + 15)/R14 + i1`; R19 = 39 kΩ, R18 = 120 kΩ, R17 = 56 kΩ, R16 = 27 kΩ, R14 = 150 kΩ.
  - VCO-2: `vp = vm·R21/(R20 + R21)`, `a2 = vp·(1 + R23/R24) = 1.3714·vm`, `V2 = a2 − i2·R23`, where i2, the current of D2, solves `(a2 − i2·R23 − vp − d)/R25 = (vp + d + 15)/R26 + i2`; R20 = 330 kΩ, R21 = 47 kΩ, R24 = 12 kΩ, R23 = 120 kΩ, R25 = 39 kΩ, R26 = 220 kΩ.
  - Diode: `i = Is·(e^(d/nV_T) − 1)`, Is = 2.52 nA, nV_T = 45.293 mV (D: a generic small-signal silicon diode; the part is a 1S2473). Both equations have the form `v = x + n·ln(1 + x/s)` of R-E16 and use its 8 Newton steps; no current flows for v ≤ 0.
  - Gains: `g1 = x(V1/5 V)/x(V1(m = 0)/5 V)`, `g2 = x(V2/5 V)/x(V2(m = 1)/5 V)`, x the control stage of R-E16. Each is 1 at its own end (SN: calibration 12 trims both ends to 10 Vp-p at TP-4).
  - Values: V1 = 4.452, 3.860, 3.231, 1.770, 0.018 V and V2 = 0, 1.674, 3.301, 3.963, 4.538 V at bytes 0, 64, 128, 191, 255. At the centre each gain is 0.68, so two detuned VCOs together are 0.3 dB below one alone; over the travel their power sum stays within 1.1 dB (SN change information, item 9: both levels equal at the knob's centre).
- Then a one-pole DC blocker at 2 Hz (D).

**R-E7 HPF.** One-pole high-pass, `fh = 8 + 3992 × g(B9s/255)` Hz, g the control stage of R-E16 (OM: −6 dB/octave, unchanged at LOW; SCH: an OTA integrator in a subtracting loop whose transconductance is linear in its control current, which comes through a control stage; a 1 MΩ bias keeps the filter from closing fully, which is the 8 Hz floor; the 8 Hz and 4 kHz end points are D). Implemented as a TPT section at the oversampled rate.

**R-E8 VCF.** Four cascaded OTA integrator stages with a feedback OTA, solved as a zero-delay-feedback system at the oversampled rate.

- **Stage:** `yi' = ω · Vsat · tanh((u(i−1) − yi) / Vsat)`, i = 1…4, `ω = 2π·fc`, **Vsat = 1.27** (SCH: 68 kΩ into 560 Ω divides the stage input by 122; 2·VT = 52 mV; 122 × 52 mV = 6.37 V).
- **Input and feedback:** `u0 = g_in·x_hpf − k · Vfb · tanh(h / Vfb)`, **Vfb = 0.70** (SCH: the BA662 sees stage 4 through 100 kΩ : 1.5 kΩ; 67.7 × 52 mV = 3.52 V), where h is y4 through a one-pole high-pass at 3.4 Hz (SCH: 0.47 µF and 100 kΩ in the loop). Because of this coupling the feedback does not act at DC: after a step at its input the filter output settles with a slow tail of time constant (1 + k)/(2π × 3.4 Hz), up to 0.22 s. That is the circuit's behaviour, not a defect to remove.
- **Resonance compensation:** `g_in = 0.4533 × (1 + 0.23·k)` (SCH: the HPF output also feeds the resonance OTA's input; the factor 0.23 is D, taken from the VJN6 model of the same topology).
- **Resonance law:** `k = 3.8 × g(B11s/255) × kdev`, g the control stage of R-E16 (SCH: the resonance OTA has the same control stage as the other depths; the maximum 3.8 is D). k stays below 4, so the filter rings and does not self-oscillate (SN: oscillation for calibration needs the trimmer fully up or the factory switch).
- **Output:** y4 for −24 dB/oct (W8 = 1), y2 for −12 dB/oct (W8 = 0) (SCH: JFET switches select the stage-4 or stage-2 buffer; the feedback always comes from stage 4).
- **Small-signal responses** (for the tests), with `s = jf/fc` and `a = jf/(jf + 3.4 Hz)` (the coupling of the feedback path): `H24 = g_in / ((1 + s)^4 + k·a)`, `H12 = g_in·(1 + s)^2 / ((1 + s)^4 + k·a)`. The factor a matters: at RES 255 it lowers the peak at 442 Hz by about 1.2 dB, and at the lowest cutoff settings it removes most of the resonance.
- **Cutoff:**

```
fc = 36.80 · 2^( 8.966·F/255 + 6.0·g(E/255)·esel + 3.0·g(L/255)·lfo·g_delay
                 + 3.0·(mVCF/255)·lfo·g_pad + 3.0·(bVCF/255)·lever
                 + g(K/255)/g(191/255)·(nk − 60)/12 + cdev/1200 )  Hz
```

  clamped to 10 Hz … 0.45 × oversampled rate, with F = B10s, E = B12s, L = B13s, K = B14s; esel = e1s (W9 = 0) or e2 (W9 = 1); mVCF = LFO mod VCF sensitivity, counted only when its switch is on; bVCF = bend VCF sensitivity, counted only when its switch is on; cdev the cutoff deviation of R-E14. g is the control stage of R-E16 on ENV MOD, LFO MOD and KEY FOLLOW (SCH); the cutoff, pad and bender terms are linear in their bytes.
  - SN: span 8.966 octaves (ratio 500); 442 Hz at slider 4 (byte 102); full ENV MOD is 6 octaves (500 Hz → 32 kHz); key follow is 1:1 at slider 7.5 (calibration ¶13, p.35: one cycle at C2 becomes four cycles at C4), so the key-follow term is normalised by g(191/255) and its full scale is 1/g(191/255) = 1.40 (0–140 % about middle C). The printed specification's 0–120 % (p.1) is superseded.
  - D: 36.80 Hz follows from the two SN values with the key-follow term at zero; LFO, pad and bender depths of 3 octaves.

**R-E9 VCA.** `out = y × 0.662 × ge(e2) × gL(B15s/255) × trem × gdev × vel`.

- LEVEL reaches the control stage of R-E16 through a biased input network: `gL(u) = x(0.9622·u + 0.1134)/x(1.0756)`, x the control-stage current of R-E16 and u = B15s/255; gL = 1 exactly at byte 255 (SCH, p.13 and p.46: the LEVEL sample-and-hold feeds the line through R91 22 kΩ, with C14 0.47 µF; R92 560 kΩ pulls the line to +15 V; the line drives the emitter of TR17 through R212 10 kΩ. Its Thevenin voltage is 0.962·V + 0.567 V, so the knee lies at about 0.03 V, 0.7 % of the travel, byte 2). LEVEL acts over its whole travel: byte 128 is 0.498 (−6.1 dB), byte 30 0.116, and at byte 0 about 1 % (0.0098, −40.2 dB) remains (D: the residual follows from the soft knee and is not measured).
- e2 is ENV-2 (R-E10) and `ge(e2) = max(0, e2 − 0.06)/0.94` (SCH: ENV-2, 0–10 V, drives the VCA's control transistor, which is off below about 0.6 V; the value 0.06 and the linear law above it are D). Attacks therefore start slightly late and releases end slightly early. A voice is still free only when ENV-2 is below 0.001 with the gate off (§2).
- `trem = 1 − d × (1.427 − g_delay × lfo)/2.427`, d = 0, 0.234, 0.532, 1.0 for W10 = 0…3 (SCH, p.13 and revised board p.46: IC13 sums the delayed LFO through R119 390 kΩ and −15 V through R117 820 kΩ with R118 12 kΩ in feedback, so its output follows the whole LFO with an offset, 0.22 V against a swing of ±0.154 V, a ratio of 3 × 390/820 = 1.427; D15 across R118 never conducts for a ±5 V LFO, so nothing is rectified; the three switch positions pass the signal through 47 kΩ + 180 kΩ and 2 × (47 kΩ + 470 kΩ), shunted by TR18–TR20, for relative depths 0.234 : 0.532 : 1. OM: three progressively deeper levels. D: that position 3 takes the level to 0 at the LFO's negative peak, and that the negative half is the deeper one; the op-amp drawings do not settle either). The offset is not delayed: with the switch on, the level drops to 1 − 0.588 d at once (0.86, 0.69, 0.41) and the LFO swings it between 1 − d and 1 − 0.176 d.
- vel = 1, or `(velocity/127)^0.5` with Velocity → VCA on, using the note-on velocity of the key the voice is playing (for an arpeggio step, the velocity of the listed key).

**R-E10 Envelopes.** Two per voice. Sustain S = byte/255. Times from the voltage bytes, which are not smoothed (R-E1; R-E16: the A, D and R pots have the 4.7 kΩ pull-up), u = Vn/255:

| | Attack | Decay | Release |
| --- | --- | --- | --- |
| T(u) | `0.001 × 6000^u` s (1 ms…6 s) | `0.001 × 12000^u` s (1 ms…12 s) | `0.001 × 12000^u` s |

(Attack end points SN: calibration ¶20, p.36, trims VR22, the envelope total-time trimmer, so that ATTACK 10 with D, S and R at 0 takes 6 s from gate-on to the end of the attack; the printed 5 s and 10 s are superseded. Decay and release reach 12 s: D, scaled with the attack because the one trimmer scales all three times. The exponential law is SCH: the IR3R01 time inputs are fed through a posistor-compensated exponential converter. With the pull-up, slider 5 gives 355 ms attack and 566 ms decay.)

- **Shape** (per sample): attack charges toward 1.5 with τA = TA / ln 3 and ends when the level reaches 1.0 (D, the IR3R01 model of VJN6); decay `e' = (S − e)/τD`, τD = TD/5; release `e' = −e/τR`, τR = TR/5 (D: a slider time is five time constants).
- **Key follow** (W11 for ENV-1, W13 for ENV-2): TA, TD and TR are multiplied by `1 / (1 + (clamp(nk, 36, 132) − 36)/60)`: 1.0 at the lowest key, 0.5 at the highest (OM: shorter with higher pitch; SCH: the modulating duty is linear in the key voltage; the amount is D).
- **Gate.** Gate-on starts the attack from the current level; gate-off at any stage starts the release.
- **Signed ENV-1:** `e1s = e1` (W12 = 0) or `−e1` (W12 = 1) (SCH: 0…+10 V or 0…−10 V). It feeds VCO ENV MOD, PWM and, when selected, the VCF.
- Envelope times carry the deviations of R-E14.

**R-E11 LFO.** One per half, free-running from `prepare()` with phase φ ∈ [0, 1) starting at 0.

- **Rate:** `f = 30 × 2^(−9.8 × (1 − B0s/255)) × ldev` Hz: 0.0337 Hz at slider 0, 1.02 Hz at 5, 30 Hz at 10 (SN: the calibration sets 3 cycles in 100 ms at RATE 10; SCH: an exponential converter with a posistor, whose input divider gives 9.8 octaves over the slider. The 40 Hz of the printed specification is not a calibration value).
- **Waveforms** (all −1…+1; SCH: all 10 Vp-p): sine `sin(2πφ)`; saw `1 − 2φ` (OM: inverted sawtooth); square +1 for φ < 0.5, else −1; random: a value held for one cycle, `clamp(0.433 × (u1 + u2 + u3 + u4), −1, 1)` with four successive draws u of the half's random generator (R-E14), the first value at `prepare()` and the next at each phase wrap (SCH: sample-and-hold of the noise generator clocked by the LFO, so the values are roughly Gaussian; the scale, a standard deviation of 0.5, and the clip are D; the pink noise of later units with VCO-2 in LOW is not modelled).
- **Delay.** The delay time is `Td = 4 s × (1 + e^(9.369·u))/(1 + e^9.369)`, u = B1s/255 (SN: 4 s at slider 10, calibration step 21, p.37; SCH, revised board p.46: the delay voltage, from a pot with a 6.8 kΩ pull-up (R-E16), reaches one base of the matched PNP differential pair TR25 (tail R147 8.2 kΩ to +15 V, other base grounded) through R148 11 kΩ into the 560 Ω posistor, 0.242 V = 9.369 V_T at slider 10; the pair's output current `I_tail/(1 + e^(V/V_T))` charges the timing capacitor. So Td is exponential near the top, 13.5 octaves per unit of u, and flattens near slider 0, where the pair is balanced: 12.5 octaves in all, 0.68 ms at slider 0, 132 ms at slider 5. D: the offset trimmer VR8 at balance; its ±18 mV range gives 11.9–12.9 octaves). With t the time since the half's last trigger, the ramp is `r = min(1, t/Td)` and `g_delay = g(r)`, g the control stage of R-E16 (SCH: the ramp drives the control transistor of the LFO's OTA, so the LFO fades in along the ramp; the knee position is D): 0 at the trigger, below 0.001 until t = 0.093 Td, 0.016 at 0.12 Td, within 0.006 of `(t/Td − 0.12)/0.88` from 0.2 Td, and 1 from t = Td. There is no setting without a delay: slider 0 is a 0.68 ms ramp. After `prepare()` and before the first trigger g_delay is 1. A trigger is: for a pool that the arpeggio does not play, a gate-on in the half's pool at a moment when no voice of that pool has its gate on; for an arpeggio pool, the note list becoming non-empty (the steps that follow do not trigger). In WHOLE both halves' delay generators are triggered together.
- g_delay applies to VCO LFO MOD, VCF LFO MOD and VCA LFO MOD (OM); it does not apply to PWM or to the pad path.

**R-E12 Bender and pad.**

- **Lever:** −1…+1. MIDI pitch bend v = 0…16383 → `clamp((v − 8192)/8191, −1, 1)`; the CC assigned to it as in R-M3.
- **Pad gain g_pad:** the pad is held while any of its sources holds it: the mouse or Enter (§5.2), key 3, or a last received value ≥ 64 of the CC assigned to it (R-M3; CC1 in `VSX-8 classic`). While it is held, `g_pad = 1 − e^(−t/τ)`, with t the time since the first source pressed and `τ = (3.3 kΩ + 500 kΩ × A(rise/255)) × 2.2 µF`, `A(x) = (32.11^x − 1)/31.11` (SCH: the pad switch charges 2.2 µF through 3.3 kΩ and the 500 kΩ audio-taper rise-time pot, and that voltage sets the gain of the pad's VCAs; the taper, 15 % at the centre, is D). τ runs from 7.3 ms at rise 0 to 1.11 s at rise 255, so the gain reaches 95 % after 22 ms to 3.3 s. It is 0 once the last source has released. The pad path uses each half's own LFO at full level.

**R-E13 Output stage.** `U` = sum of voices 1–4, `L` = sum of voices 5–8. Balance gains from the balance value v: in SPLIT and DUAL `gL = min(1, (255 − v)/127)`, `gU = min(1, v/128)`; in WHOLE both are 1 (OM: inoperative in WHOLE). Routing MIX: left = right = `0.210 × (gU·U + gL·L)`. Routing SPLIT: left = `0.210 × gL·L`, right = `0.210 × gU·U` (the hardware's separate Upper and Lower outputs). Then the master volume gain (§4.3) and a hard clip to ±1.0. A mono host bus gets (left + right)/2. Eight in-phase voices at full level reach −6 dBFS; master volume is the remedy for clipping.

**R-E14 Voice variation.** Deterministic deviations scaled by the Settings value (0 = none, 100 % = full).

| Quantity | Full deviation | Source |
| --- | --- | --- |
| VCO scale S (each VCO) | 1 ± 0.1 % | D (after the SN width trim) |
| VCO offset O (each VCO) | ±10 cents | D |
| VCO high-frequency constant τh (each VCO) | ±0.3 µs | D (after the SN linearity trim) |
| Post-tune offset P (each VCO, redrawn per computune pass) | ±2 cents | D |
| Pulse duty centre (per voice) | ±1 % of the period | D |
| VCO level lv (each VCO) | 1 ± 3 % | D |
| Cutoff cdev | ±20 cents | D |
| Resonance kdev | 1 ± 3 % | D |
| VCA gain gdev | ±0.5 dB | D |
| Envelope times (each envelope) | ±5 % | D |
| LFO rate ldev (per half) | 1 ± 1.5 % | D (SN: Roland later matched the pairs to reduce the Upper/Lower difference) |

**Generators:** xorshift32 (`x ^= x << 13; x ^= x >> 17; x ^= x << 5`); each draw first advances the generator and then uses x; `u = (x >> 8) / 2^23 − 1` ∈ [−1, 1). With g = the Voice variation setting / 100 and one draw u per value: `S = 1 + 0.001·u·g`; `O = 10·u·g` cents; `τh = 0.3 µs × u·g` (it can be negative); `P = 2·u·g` cents; `ddev = 0.01·u·g`; `lv = 1 + 0.03·u·g`; `cdev = 20·u·g` cents; `kdev = 1 + 0.03·u·g`; `gdev = 10^(0.5·u·g/20)`; `ldev = 1 + 0.015·u·g`; and each envelope's TA, TD and TR are all multiplied by `1 + 0.05·u·g`, with one draw per envelope.

- **Variation generator**, seeded 0x564A5038 at `prepare()`. Draws, in order: for voice 1…8: VCO-1 S, O, τh; VCO-2 S, O, τh; duty centre; lv1; lv2; cdev; kdev; gdev; ENV-1 times; ENV-2 times. Then ldev for Upper, Lower. Then for voice 1…8 the start phases of VCO-1 and VCO-2, `p = (x >> 8) / 2^24`; start phases do not depend on the setting.
- **Tune generator**, seeded 0x54554E45 at `prepare()`: after each computune pass, 16 draws for P (voice 1 VCO-1, voice 1 VCO-2, voice 2 VCO-1, …).
- **Noise generators** 0x4E4F4955 (Upper), 0x4E4F494C (Lower); **LFO random generators** 0x52414E55 (Upper), 0x52414E4C (Lower); **arpeggio random generator** 0x41525047. All are reseeded at `prepare()`.

Values are fixed between computune passes; there is no slow drift (§12). A change of the Voice variation setting acts like `prepare()`: voices stop, state is kept, all generators reseed, the deviations are redrawn at the new setting and computune runs its two passes.

**R-E15 Real-time safety.** No allocation, locks, logging or exceptions inside `render()` or `midi()`. Every recursive float path (filters, envelopes, lags) adds a 1e−20 DC offset to its state update, + on even and − on odd control steps of the absolute counter, which keeps values out of the subnormal range without flush-to-zero. Host block sizes 1–8192 are accepted; n = 0 is a no-op; blocks larger than the prepared maximum are processed in chunks.

**R-E16 Slider laws: pot stage and control stage.** A patch byte is a slider's travel, x = byte/255. Two analog layers stand between it and the sound (SCH: panel boards C and D, module controller, voice boards).

- **Pot stage.** The panel pots are 10 kΩ linear between the pot supply and ground. Nine are loaded by resistors, so their wiper voltage u, as a fraction of full scale, is not x. With `Rb = 10k·x`, `Rt = 10k·(1 − x)` and `a‖b = a·b/(a + b)`:

  | Byte | Network (SCH) | u(x) |
  | --- | --- | --- |
  | B1 LFO delay | 6.8 kΩ from the wiper to the pot supply | `Rb / (Rb + Rt‖6.8k)` |
  | B2 VCO LFO mod | 560 Ω under the pot, 4.7 kΩ from the wiper to ground | `((560 + Rb)‖4.7k) / (Rt + (560 + Rb)‖4.7k)` |
  | B3 VCO ENV mod | 560 Ω under the pot | `(560 + Rb) / 10560` |
  | B16, B17, B19, B20, B21, B23 (A, D, R of both envelopes) | 4.7 kΩ from the wiper to the pot supply | `Rb / (Rb + Rt‖4.7k)` |
  | every other byte | none | `x` |

  u(1) = 1 for all of them (SN: the panel amplifier is trimmed so that full scale reads 5.000 V). Reference values: 4.7 kΩ pull-up u(0.5) = 0.674; 6.8 kΩ pull-up u(0.5) = 0.634; B2 u(0) = 0.048 and u(0.5) = 0.337; B3 u(0) = 0.053. The **voltage byte** of a patch byte is `Vn = 255·u(Bn/255)`; for an unloaded pot it is the byte itself.
- **Use.** Wherever §7.1 reads a patch byte (Bn, or Bns for the smoothed value of R-E1) it reads the voltage byte: the engine forms Vn at each control step and R-E1 smooths Vn. Tooltips (R-P4) show the engine value of the stored byte's voltage byte. Files, state, host parameters, MIDI and the panel carry the travel byte. VSX-8 does not re-quantise u to 8 bits (D).
- **Control stage.** Each depth and level named below is set by an OTA whose control current comes from a common-base PNP transistor (2SA1015) whose emitter is fed from the 0–5 V parameter voltage through a resistor (SCH: for example TR21 with R116 22 kΩ + VR6). The emitter current solves `V = I·R + V_T·ln(1 + I/I_s)`: there is no hard threshold; the current rises smoothly through a knee near 0.6 V and is nearly linear above it. With u = Vns/255 the drive is v = u (in units of 5 V), and the normalised current x = I·R/5 V solves `v = x + n·ln(1 + x/s)`, `n = V_T/5 V = 0.0051704` (V_T = 25.852 mV at 300 K), `s = (1 − β)/(e^(β/n) − 1)`, so that x = 1 − β at v = 1. Then `g(u) = x(u)/(1 − β)`, 0 for u ≤ 0 and exactly 1 for u ≥ 1, so every full-scale value keeps its calibration. **β = 0.1276417** (D: the base-emitter voltage at full-scale current, 0.638 V, placed so that g(0.5) = 0.38/0.88, the value of a hard knee at θ = 0.12; from u = 0.2 up g stays within 0.006 of `(u − 0.12)/0.88`). Reference values: g(0.05) = 3·10⁻⁷, g(0.1) = 0.0029, g(0.12) = 0.0158, g(0.2) = 0.0968, g(0.5) = 0.4318. g is computed by 8 Newton steps on `w = ln(1 + x/s)` starting at `min(ln(1 + v/s), v/n)`, then `x = v − n·w`, clamped to ≥ 0 because below v ≈ 6·10⁻¹⁹ that difference is rounding noise and can fall just below 0 (the residual is convex and increasing in w and both start values lie above the root, so the steps converge from above; the same operations on every platform, §9.4). g applies to VCO LFO MOD (raised to the power 1.5 there, R-E4), VCO ENV MOD, PULSE WIDTH MOD, CROSS MOD, both SOURCE MIX gains (driven by the shaper of R-E6), HPF, RES, VCF ENV MOD, VCF LFO MOD, VCF KEY FOLLOW and VCA LEVEL (each rule gives its formula; VCA LEVEL reaches its stage through a biased input network, R-E9) and to the LFO delay ramp (R-E11). On a plain pot g is below 0.001 for bytes 0–23 and 0.014 at byte 30.
- Performance controls (§4.3) have plain pots and no control stage; the pad's rise-time pot has an audio taper (R-E12).

### 7.2 Voice assignment

**R-A1 Key modes and pools.** A note is keyed by (source, note), where the source is the MIDI input port and channel, the computer keyboard, or the host.

- **WHOLE:** every note goes to the one pool of voices 1–8; both halves (voices, LFO, noise, smoothed bytes) read the Upper edit buffer.
- **SPLIT:** notes below the split point go to the Lower pool, the others to the Upper pool.
- **DUAL:** every note goes to both pools; each pool assigns it independently.

A note-off goes to the pool or pools that took its note-on, whatever the split point is by then.

**R-A2 Assign modes** (one setting for all pools; a pool has N voices, in index order).

- **POLY 1** (OM: first-note priority). On a key-down:
  1. if a voice of the pool whose key is up last played the same key number, take it (lowest index first);
  2. otherwise take the voice of the pool whose key went up longest ago (free, releasing, or sustained by Hold). Released voices join the end of a queue and a key-down takes its head; at reset the queue holds the pool's voices in index order, so voices never used come first, lowest index first (FW 11C1, 12C8);
  3. if every voice's key is down, the key waits (FW 128F: assignment is rebuilt from the keys that are down). A waiting key has no voice and makes no sound. Whenever a voice of the pool gets its key up while keys of the pool wait, the lowest waiting key takes it as a key-down (with its own velocity). A waiting key's key-up only removes it (OM: no new notes until one of the held keys is released).

  The taken voice gets gate-on (R-E10). A key-up turns the voice's gate off unless the pool is held (R-A3).
- **POLY 2:** on a key-down, take the highest-index voice of the pool whose key is up (free, releasing, or sustained by Hold); if there is none, the key waits as in POLY 1 step 3. A voice taken while it releases gets gate-on from its current level, so only reused voices lose their release; the others keep their natural release (FW 12E7: a fixed scan from the highest voice down; the CPU drives the gates only and has no way to shorten a release. OM: only the last notes get their natural release). **Chord settle:** keys that go down within `kPoly2SettleSec` of the first key-down of a burst are assigned in pitch order, the lowest key on the highest voice: when such a key arrives, the burst's keys are redistributed over the burst's voices, and a voice whose key changes takes the new pitch without a new gate-on (FW 110D, 1183: 8 keyboard scans; the scan period is D).
- **UNISON:** the pool keeps the list of keys that are down, in key-down order, at most N; further keys wait as in POLY 1 step 3 and join the list, lowest first, when a key of the list goes up. The pool's voices form g groups, g the smallest power of two that is at least the number of keys in the list, at most N (1, 2, 4 or 8); voice i (0-based within the pool) belongs to group `i mod g`. Each key of the list owns one group: a new key takes the highest-numbered free group, and a key-up frees its group, whose voices get gate-off unless the pool is held. A group without a key is silent. g grows when the list outgrows it and returns to 1 only when the list is empty (FW 1239, 13B6. OM: all voices on one key, four each for two keys, down to one each). Whenever g or a group's key changes, every voice whose key changes, or whose gate is off, takes its pitch and gets gate-on from its current level; a voice that keeps its key keeps sounding, also when g grows (FW 13B6). When the list becomes empty, all gates go off unless the pool is held.
- **SOLO:** only the first voice of the pool plays (voice 1, or voice 5 for the Lower pool). The pool keeps the list of keys that are down, without a limit; the voice plays the lowest key of the list (OM: low-note priority; the owner on the original instrument: a lower key takes over, a higher key does nothing). Its gate goes on when the list becomes non-empty and off when it becomes empty, unless the pool is held. A change to another key in between, lower or back to the lowest key left, is legato: no new gate-on, and the voice takes that key's velocity (R-E9; owner, on the instrument).

Pitch changes always pass through the portamento lag (R-E3). Stale keys (F-8) take no part in any of these rules.

**R-A3 Hold.** While a pool is held (F-10):

- POLY 1 and POLY 2: a key-up leaves the gate on. Such a voice counts as "key up" in R-A2 and can be taken: in POLY 1 in the order its key went up (step 2; FW 11C1; OM: voices are taken in the order they were used, as long as their keys are not physically held), in POLY 2 by voice index, the highest first (FW 12E7).
- UNISON and SOLO: a key-up does not remove its key from the list. The first key-down after all keys of the pool are up replaces the list, and every voice that plays gets gate-on from its current level (D).
- UNISON with a full list: a key-down of a key not in the list, new or waiting, takes the list place and the group of the list key that went up longest ago, and the voices of that group get gate-on from their current level, as POLY takes a held voice; it waits only while every key of the list is down, and a waiting key takes a group as soon as a list key goes up (D).
- UNISON and SOLO, a key of the list pressed again while its key is up and another key of the list is down: it is set down again in its list place, with its new velocity, and no second entry is made; in UNISON the voices of its group get gate-on from their current level, in SOLO the voice is unchanged (D).
- When the hold ends: in POLY 1 and POLY 2 every voice of the pool whose key is up gets gate-off; in UNISON and SOLO the keys that are up leave the list and the assignment is recomputed as R-A2.

**R-A4 Arpeggio.**

- **Note list:** the arpeggio pool has N note slots (8 in WHOLE, 4 in SPLIT and DUAL: the pool's voice count) and the list is the occupied slots, highest slot first (FW 1606, 15E4: the arpeggio reads the pool's voice table). A key-down takes a free slot by the rules of the assign mode for voices (R-A2): under POLY 2, forced when the arpeggio starts (F-11), the highest free slot, so keys played one at a time are listed in the order played (OM: the order in which the keys were played), keys within the chord-settle window in pitch order, and a key that fills the slot of a released key plays at that position. With every slot taken, further keys wait (R-A2 step 3). A key-up empties its slot, unless the pool is held; then the note stays in its slot until a key-down takes that slot, highest first, so a held pattern is replaced one note at a time (FW 12E7). When the hold ends, the slots whose keys are up are emptied. UNISON and SOLO fill the slots by a rule of their own (D): the list holds the keys in key-down order, at most N in both modes, a new key joins at its end, and a key-up closes the gap. Under Hold a key-up leaves its key in the list, and the list follows R-A3's rules for the voice lists: the first key-down after all keys are up replaces the list; otherwise a key of the list pressed again while its key is up is set down again in its own place, with its new velocity and no second entry; and with the list full, a key-down of a key not in the list, new or waiting, takes the place of the list key that went up longest ago. It waits only while every key of the list is down, and a waiting key takes a place as soon as a list key goes up. When the hold ends, the keys that are up leave the list and the others close up in order. In every assign mode Hold acts on the note list only: the key-up of a step always turns its gate off.
- **Cycle** for L notes and range R, with entry j = (note index j mod L, octave j div L), j = 0…L·R − 1: **UP** plays the entries in order; **DOWN** in reverse order; **U&D** plays UP followed by DOWN without DOWN's first and last entries (length 2·L·R − 2, or 1 when L·R = 1); **RANDOM** draws the note index and the octave independently and uniformly from the arpeggio random generator at every step (two draws per step, index = floor((u + 1)/2 × L), octave likewise with R). The step counter runs from the start of the list; when the list or range changes, it is taken modulo the new cycle length. An entry with octave ≥ 1 whose Kn (below) is above 60, the top key, is out of range (FW 1628: transposition stays on the keyboard): UP treats it as the end of the cycle and starts over, U&D turns there, DOWN skips it and RANDOM draws again.
- **A step** plays Kn = note − 36 + 12 × octave on the next voice of the arpeggio pool in turn: from the pool's highest voice down, wrapping after the lowest, whatever the assign mode (FW 150C). The turn starts again at the highest voice when the arpeggio is turned on, when the note list becomes empty, and after a key-mode or assign-mode change or CC123 (D). The voice gets gate-on from its current level, and the previous step's voice gets gate-off at the same moment, so each gate lasts one whole step and release tails overlap (FW 163E). In DUAL each step plays voice v of the Upper pool and voice v + 4 of the Lower pool.
- **Internal clock:** `f = 20^(rate/255)` steps per second (SN: 1–20 Hz; exponential law D). The clock runs freely, whether the list is empty or not: its phase advances by f × the control-step duration per control step, with the current rate, and a step happens each time it reaches 1 (the phase then drops by 1) (FW 1172: a hardware clock on port C5 bit 1, one step per rising edge). When the list becomes non-empty, the first step waits for the clock's next step time.
- **External clock** (arpeggio clock EXT): steps happen only on MIDI clock: the first F8 after the list becomes non-empty, or after FA, plays a step, then every Nth F8 (N = 12, 8 or 6, §4.5). Without clock nothing plays. The plugin uses only F8 in its MIDI input, not the host transport.
- When the list becomes empty, the step in progress gets its key-up at once and the step counter resets; the INT clock's phase keeps running. With an empty list nothing plays.

### 7.3 MIDI

**R-M1 Receive.** Channel messages are accepted on the receive channel, or any channel while omni is on, in every build. The fixed messages are listed here; every other CC acts through the active controller map (R-M3). Messages neither listed nor assigned are ignored. VSX-8 transmits nothing.

| Message | Behaviour |
| --- | --- |
| Note on/off | Velocity ignored (hardware); with Velocity → VCA on, R-E9. Velocity 0 = off. Notes 24–127. |
| Pitch bend | lever (R-E12) |
| CC64 | Hold pedal (F-10): ≥ 64 down, < 64 up |
| CC120 | All sound off: as CC123, and both envelopes of every voice are set to 0 at once |
| CC123 | All notes off: all gates off; keys that are down become stale (F-8); Hold-sustained notes, the UNISON and SOLO lists and the arpeggio note list are cleared; both hold-pedal sources count as up, without the side effect of F-10. The HOLD settings and the arpeggio mode are kept. |
| Program change | F-14 |
| F8 / FA | Clock and start drive the arpeggio in EXT (R-A4); FB, FC have no effect |

**Factory map `VSX-8 classic`.** It is active at first run. All modes are Value, except On/Off for CC65.

| CC | Control |
| --- | --- |
| 1 | Pad |
| 5, 65 | Portamento time, portamento mode |
| 7, 8 | Master volume, balance |
| 3, 9, 12 | LFO rate, delay, waveform |
| 13, 14, 15 | VCO LFO mod, VCO ENV mod, frequency mod destination |
| 16, 17 | Pulse width mod, PWM mode |
| 18, 19, 20 | Cross mod, VCO-1 range, VCO-1 waveform |
| 21, 22, 23, 24, 25 | Sync, VCO-2 mode, VCO-2 range, VCO-2 fine tune, VCO-2 waveform |
| 26, 27 | Source mix, HPF cutoff |
| 74, 71, 28, 29, 30, 31, 70 | VCF cutoff, resonance, slope, ENV mod, envelope select, LFO mod, key follow |
| 78, 79 | VCA level, VCA LFO mod |
| 102, 103, 104, 105, 106, 107 | ENV-1 A, D, S, R, key follow, polarity |
| 73, 75, 76, 72, 77 | ENV-2 A, D, S, R, key follow |

Changing the receive channel or omni, or a MIDI input disappearing, acts as CC123. The CC numbers are VSX-8's own (the hardware has no MIDI).

**R-M2 Stream robustness.** Running status is supported. System-exclusive messages are skipped whole, of any length and across `midi()` calls; realtime bytes (0xF8–0xFF) inside them are acted on.

**R-M3 Controller map.** A controller map has a name of up to 24 characters (ASCII 0x20–0x7E, no trailing spaces) and assigns CC numbers to controls. A CC has at most one control, and a control has at most one CC. Each assignment has a mode. One map is active; it is saved in state (§4.7).

- **Scope.** The map applies to every CC that R-M1 accepts by receive channel and omni. An assigned patch field is written in the panel half's edit buffer; the performance controls act as in §4.3.
- **Reserved CCs.** CC 0, 32, 64 and 120–127 are never assigned.
- **Modes**, with v the received value:

| Mode | Id | Controls | Effect |
| --- | --- | --- | --- |
| Value | 0 | all | Slider or knob: the byte `round(v × 255/127)`. Switch or rotary with n positions: position `min(n − 1, v × n div 128)`. Pad: held for v ≥ 64, released for v < 64 (R-E12). Bender: lever `clamp((v − 64)/63, −1, 1)`, ignored while the mouse drags the lever (R-U1). Button: a rising edge presses it. |
| Step | 1 | switches and rotaries | A rising edge moves to the next position in the order of §4.1 or §4.3, and from the last to the first |
| On/Off | 2 | portamento mode | ON for v ≥ 64, OFF for v < 64 |

- **Rising edge.** The CC's previous value was below 64 and the new one is 64 or above. The previous value is kept per CC, for all channels and inputs together, from every CC that R-M1 accepts, also while the CC is unassigned or being learned. It starts at 0 and is not saved.
- **Buttons.** A press through a CC acts exactly like a click without Shift: it is a panel input (R-S2). PANEL MODE LOWER does nothing in WHOLE (§5.2).
- **Losing a CC.** When the pad's CC is learned, cleared or given to another control, the hold of the pad through that CC ends. When this happens to the bender's CC, the lever returns to 0 if that CC set it last; so it does when a state is loaded. Loading a map (R-M5) lets go of both in the same way. A release that can no longer arrive leaves neither of them held.
- **Controls.** The 95 assignable controls have a number and a key. Both are saved by users and never change: a control is never renumbered or renamed, a number is never reused, and a new control takes the next free number. 0 means unassigned.

| Numbers | Keys, in the order of the numbers |
| --- | --- |
| 1–24 | the bytes B0–B23 (§4.1), keyed by the suffixes of §4.8: `lfo_rate` … `env2_r` |
| 25–38 | the switch fields W0–W13 (§4.1), keyed as in §4.6: `lfo_wave` … `env2_kf` |
| 39–43 | `volume`, `balance`, `arp_rate`, `arp_clock` (INT/EXT), `tune` (MASTER TUNE) |
| 44–53 | `bend_vco1_sw`, `bend_vco2_sw`, `bend_vcf_sw`, `mod_vco_sw`, `mod_vcf_sw`, `bend_vco`, `bend_vcf`, `mod_vco`, `mod_vcf`, `mod_rise` |
| 54–57 | `pad`, `porta_time`, `porta_mode`, `lever` (BENDER) |
| 58–65 | `btn_arp_range1`, `btn_arp_range2`, `btn_arp_range3`, `btn_arp_range4`, `btn_arp_up`, `btn_arp_down`, `btn_arp_ud`, `btn_arp_random` |
| 66–71 | `btn_assign_solo`, `btn_assign_unison`, `btn_assign_poly1`, `btn_assign_poly2`, `btn_hold_lower`, `btn_hold_upper` |
| 72–76 | `btn_key_dual`, `btn_key_split`, `btn_key_whole`, `btn_panel_lower`, `btn_panel_upper` |
| 77–85 | `btn_patch1` … `btn_patch8`, `btn_manual` |
| 86–95 | `btn_preset_a` … `btn_preset_h`, `btn_write`, `btn_tune` |

BANK, SETTINGS and the TAPE MEMORY buttons are not assignable, because they open overlays or file dialogs.

**R-M4 Learn.** MIDI learn assigns a CC to a control by receiving it.

- **Arming.** One control at a time is armed. Arming another control moves the learn to it. Arming, cancelling, clearing and changing a mode are not panel input.
- **Learning.** While a control is armed, the next CC that R-M1 accepts by receive channel and omni and that is not reserved (R-M3) is assigned to the control, and the learn ends. That message has no other effect than the assignment. All other messages act as usual and do not end the learn.
- **Moving.** The CC the control had before becomes unassigned. If the learned CC belonged to another control, that control loses it, and the result names that control.
- **Mode.** For a switch or rotary, a first value of 127 selects Step and any other value Value. Every other control gets Value.
- **Ending.** Cancelling, loading a state, loading a map (R-M5) and closing the editor end a pending learn without an assignment. It has no time limit and is not saved.
- **Editing.** A control's assignment can be cleared, and its mode changed to another mode the control has. The map's name stays.
- **Result.** The UI view (R-S3) holds the active map, the armed control and the result of the last learn: control, CC, mode, the control that lost the CC, and a count of the completed learns. Loading a state, loading a map and closing the editor remove the result.

**R-M5 Map presets.** A map preset is a controller map saved under its name. The presets are a library that belongs to the player: all instances of the desktop builds share one, and all tabs of a browser share one (R-D2, R-D5). The active map belongs to the state (§4.7), and a change to the library never changes another instance's active map.

- **Names** have 1 to 24 characters, normalised as in §4.4, and are unique without regard to case.
- **Factory presets** are built in and listed first: `VSX-8 classic` (R-M1). They cannot be replaced, renamed or deleted, and no saved preset takes the name of one.
- **Save** stores the active map under a name, and the active map takes that name. **Rename** gives a saved preset another name; an active map with the old name is renamed with it. **Delete** removes a saved preset; the active map stays.
- **Load** makes a preset the active map, with its name. It is not panel input, makes no patch EDITED, ends a pending learn (R-M4) and lets go of what the old map's CCs hold (R-M3).
- **Import** adds a `.vsx8midi` file (§4.6) to the library, under the name in the file or another one; the active map stays. **Export** writes a preset or the active map as such a file.
- **No silent loss.** A save or import under the name of a saved preset replaces that preset only when the player has confirmed it; a rename to such a name is refused. An operation that fails changes nothing: neither the library nor the active map or its name.
- **Damaged entries.** A stored preset that cannot be read as a controller-map file, or whose name a factory preset or an earlier entry already has, is not listed and is left as it is.
- **Storage errors.** When the library cannot be read or written, the operation reports the place that failed. The active map, the factory presets and the export of the active map keep working.

### 7.4 Front panel

**R-P1 Control map.** Every synthesizer control is bound to its §4.1 field of the panel half's edit buffer; performance controls to §4.3. The binding is the panel legend; there are no hidden pages.

**R-P2 EDITED.** Set for a half by any change to a patch field of its edit buffer from any source (panel, host automation, CC). A write of an unchanged value is not a change. Cleared only by slot selection (F-4, F-14), patch-preset recall (F-5), write (F-6), Manual (F-3) and patch loads that enter Manual (F-13).

**R-P3 Display and LEDs.** §5.3 and §5.2 for every state.

**R-P4 Display values.** Every slider and knob shows `<legend> <v> = <engine value>` in its tooltip; switches show their legend. v is `byte/25.5` with one decimal (0.0–10.0), also the typed scale, except where noted.

| Control | Engine value in the tooltip |
| --- | --- |
| LFO RATE, DELAY TIME | Hz; s |
| VCO LFO MOD, ENV MOD, CROSS MOD | ± cents; + octaves; octaves per 10 V of VCO-2 (the shift of a full saw or pulse; a sine swings ± half of it) |
| PULSE WIDTH MOD | duty % at cv = g(B4/255) |
| VCO-2 RANGE | v shown and typed as semitones `-12`…`+24`; engine value the same, with `16'`, `8'`, `4'`, `2'` at −12, 0, +12, +24 |
| VCO-2 FINE TUNE, MASTER TUNE | v shown and typed in cents, one decimal, −50.0…+50.0 |
| SOURCE MIX | `VCO-1 ‹a› % · VCO-2 ‹b› %`, the two gains of R-E6 |
| HPF, VCF CUTOFF | Hz (VCF at note 60, no modulation) |
| RES | k, two decimals |
| VCF ENV MOD, LFO MOD | octaves, signed for LFO |
| KEY FOLLOW | % |
| VCA LEVEL, VOLUME | dB (`20·log10` of the gain; gain 0 shows `-inf dB`) |
| A, D, R | the slider time without key follow |
| S | % |
| BALANCE | v shown as `L ‹n› %` with n = round((128 − v) × 100/128) for v < 128, `CENTER` at 128, `U ‹n› %` with n = round((v − 128) × 100/127) for v > 128; engine value the same |
| ARPEGGIO RATE | steps/s |
| BEND VCO, BEND VCF, LFO MOD VCO, LFO MOD VCF | ± cents; ± octaves; ± cents; ± octaves |
| LFO MOD RISE TIME, PORTAMENTO | time to 95 % (3τ of R-E12) in ms or s; time constant in ms or s (`off` at 0) |

Formats: times under 1 s in ms without decimals, others in s with two decimals; Hz with three significant digits; dB and cents with one decimal and a sign; octaves with two decimals; % as integers. Tooltips use the stored byte, not the smoothed one.

**R-P5 Identical values.** The panel, the host value strings and the tooltips agree for the same byte.

**R-P6 INIT patch.** The patch of empty slots: all bytes 0 except LFO rate 128, VCO-2 range 85 (8′), VCO-2 fine 128, VCF cutoff 255, VCA level 255, ENV-1 sustain 255, ENV-2 sustain 255; switches: LFO sine, destination BOTH, PWM MANUAL, VCO-1 8′, VCO-1 saw, sync off, NORMAL, VCO-2 saw, −24 dB, ENV-1 for the VCF, VCA LFO 0, both key follows off, polarity normal. Name `INIT`.

### 7.5 Synchronisation

**R-S1** Panel, host automation and MIDI CC change the same core state and produce identical results for the same field and value, with one parameter-changed event per actual change.

**R-S2** External parameter changes (host automation, and a CC assigned to anything but a button) never change a current slot or the Manual state, and never cancel an armed WRITE or split learn; they set EDITED when a patch field changes. They leave the panel mode and a pending digit alone, with one exception: a host write that sets the key mode to WHOLE sets the panel mode to UPPER, which drops a pending digit (F-8). A press through a CC assigned to a button (R-M3) is not an external change but a panel input: it can cancel an armed WRITE, end split learn, drop a pending digit and dismiss a message, as a click does.

**R-S3 Host round trip, UI snapshot, update rate.**

- Changes that do not come from the host (panel, CC, program change, slot and preset selection, file loads) are reported to the host as parameter changes, one notification per changed host parameter; these reports are not applied back to the core a second time. A host write takes effect at the first control boundary (R-E1). Panel drags report begin/end gestures to the host.
- Whenever the UI connects (editor opens, page loads or reloads), it first receives the complete current state — both edit buffers, every performance setting and setting, the display and LEDs, the slot names and patch presets — and only then shows values.
- The UI receives state changes at up to 60 Hz; a change from any source is visible within 100 ms, also while no audio runs (§9.4).

### 7.6 Files and persistence

**R-D1** State as §4.7; one plugin instance = one blob, so DAW projects are self-contained.

**R-D2** Standalone files live in `~/Library/Application Support/VSX-8/` (macOS), `%APPDATA%\VSX-8\` (Windows) or `~/.config/VSX-8/` (Linux), created if missing: `state.bin`, `state.bad` (if any) and `bank.vsx8bank`. The folder `midi/` beside them holds the map presets (R-M5) of the standalone and of every plugin instance, one `.vsx8midi` file each. It is created by the first save and read again for every operation. The name inside a file is the preset's name. The file is named as in §4.6; when another file or folder already has that name in any case, a number is added (`-2`, `-3`, …), so no file of another preset is overwritten. Each file is written as a temporary file and renamed.

**R-D3** A `.vsx8` or `.vsx8bank` file that VSX-8 wrote, imported then exported, is byte-identical; the canonical form is UTF-8, 2-space indent, keys in the order of §4.6 and §4.1, names without trailing spaces, LF line ends, a final newline. The same holds for a `.vsx8midi` file, whose entries are sorted by CC and written on one line each (`{ "cc": 33, "control": "env1_a", "mode": "value" }`). Files written by other tools round-trip with identical values. Both hold for version-2 files; a version-1 file is written back as version 2 with the B6 migration of §4.6.

**R-D4** File reading as §4.6.

**R-D5** Web storage: IndexedDB database `vsx8`, store `state`, keys `current` (the state blob), `devices` (§4.5) and `midi` (the map presets of R-M5: a list of `.vsx8midi` texts). Two tabs each save on their own; the last write wins. The map presets are read, changed and written in one transaction, so a tab never loses a preset that another tab saved.

**R-D6** First run (and state reset): the default bank (§15.3), both halves on slot 1, CLEAN, defaults of §4.3 and §4.5, and the controller map `VSX-8 classic`.

### 7.7 Computer keyboard (`ui/src/keyboard.ts`)

**R-K1 Map.** Keys are matched by `KeyboardEvent.code` (physical position), never by character.

| Keys (QWERTY positions) | Function |
| --- | --- |
| A S D F G H J K L ; ' | White keys C D E F G A B C D E F; the base is C = MIDI 60 |
| W E T Y U O P | Black keys C# D# F# G# A# C# D# |
| Z / X | Octave down / up: the base moves in 12s within 24…108; notes above 127 are not played |
| C / V | Velocity −20 / +20, default 100, clamped 1–127 (used only when Velocity → VCA is on) |
| Space (hold) | Hold pedal (one of its two sources, F-10) |
| 1 / 2 (hold) | Lever fully left / right; centre on release |
| 3 (hold) | Pad (one of its sources, R-E12) |
| M or F9 | Toggle keyboard play |

Keys 4–8 have no function. These keys are not panel input (glossary).

**R-K2 Behaviour.**

- A note-on happens only if the key is not already held and `event.repeat` is false. The note-off uses the note stored at key-down, even after an octave change.
- Events with Ctrl, Cmd, Alt/Option or Meta held, and events with `isComposing`, never play; with Alt held, only the R-U2 shortcut acts.
- All keys are released on window blur, on toggling play off, when a text field gains focus, and when the editor closes.
- While play is on, mapped keys are captured with `preventDefault`. Tab is never captured. Space is the hold pedal, so focused buttons are activated with Enter while play is on; with play off, Space activates focused buttons as usual.
- A focused text field (bank-manager rename, typed entry) suspends the map entirely.
- Play is on in the standalone and web builds and off in the plugin. M or F9 toggles it whenever the UI has keyboard focus and no text field is focused.

### 7.8 UI interaction

**R-U1** Sliders and knobs: drag vertically (1 byte per px, Ctrl/Cmd 1 byte per 4 px), wheel ±1 (Shift ±10), double-click to type (R-P4 scale; Enter commits the nearest byte, Esc reverts, out-of-range clamps, non-numbers revert). Hover shows the tooltip (R-P4) and never changes a value. VCO-2 RANGE moves in semitone positions (drag 1 position per 5 px, wheel ±1 position). Switches and rotary selectors: click a position, or wheel ±1 position. Buttons: click. **Lever:** mouse-down anywhere on it starts a drag; horizontal movement sets the lever, full deflection at ±60 px from the mouse-down point; it springs back to centre on release (also when released outside the window, on blur and on editor close). The lever shows the last value from any source; while the mouse drags it, incoming pitch bend and the CC assigned to it (R-M3) are ignored.

**R-U1a Keyboard on focused controls** (when keyboard play is off or the key is not in the §7.7 map): sliders and knobs Up/Right +1, Down/Left −1, with Shift ±10, Home/End min/max; switches and selectors Up/Down one position; buttons Enter; the lever Left/Right deflect fully while held.

**R-U2 Shortcuts** (Alt = Option on macOS, the same in every build): Alt+B bank manager, Alt+, settings, Alt+M MANUAL, Alt+W WRITE, Alt+1…8 PATCH NUMBER 1–8, Esc closes an overlay (in the MIDI window it first cancels a question, §5.8). Shortcuts never play notes.

**R-U3 Accessibility and contrast.**

- Every control is reachable with Tab in visual order: row 1 left to right, row 2, row 3; overlays in reading order. Tab stays inside an open overlay, and closing it returns the focus to where it was (MIDI window: to the MIDI button).
- Every control has an ARIA name equal to its legend or label (with its section: `VCF CUTOFF FREQ`, `ENV-2 A`). The visible focus ring is 2 px `--legend`.
- These text/background pairs reach at least 4.5:1: overlay text (`--legend` on `--overlay`), tooltip text (`--legend` on `--tooltip`), and in learn mode the badges (`--legend` and `--legend-dim` on `--tooltip`, armed `--header-text` on `--accent`) and the status line and its help text (`--legend` and `--legend-dim` on `--panel`). Panel legends, button captions and the display are exempt as a hardware replica and keep their ARIA names. If a checked pair fails, the foreground token is adjusted by the smallest change that passes, and the change is recorded in `DECISIONS.md`.

**R-U4 Shift+click.** Shift+click (keyboard: Shift+Enter) on SPLIT starts or ends split learn (F-9); its tooltip names it. Shift+click on any other control acts as a plain click.

**R-U5 Learn mode.** Learn in the MIDI window (§5.8) starts learn mode, in which the panel assigns CCs to its controls (R-M4). Starting, using and leaving it is not panel input.

- **Badges.** Each of the 95 assignable controls (R-M3) shows a badge with its CC, or a dash when it has none: on the lower half of a button's cap, below every other control. Badges cover no legend, position label, LED or other control. The badge of the armed control blinks (400 ms on, 400 ms off, starting on) and follows the core: a learn that ends for another reason (R-M4) ends the blinking.
- **Buttons without a CC.** BANK, SETTINGS and the TAPE MEMORY buttons are drawn at 40 % opacity, have `aria-disabled="true"` and do nothing. PANEL MODE LOWER is drawn normally and can be armed, also in WHOLE. The MIDI button is lit and has `aria-pressed="true"`; outside learn mode it is a plain button like BANK.
- **Arming.** A click on a control (with or without Shift), or Enter on the focused one, arms it and moves the focus to it; Space does so too while keyboard play is off (R-K2). Arming another control moves the learn. Delete or Backspace clears the CC of the focused control.
- **Leaving.** Esc cancels the armed control; with none armed, it leaves learn mode. The MIDI button leaves it directly. Both return to the MIDI window. A file dropped on the window leaves learn mode and is then handled as in F-13, in the overlay named there. Leaving, and the page going away, also cancel the armed control.
- **No panel action.** No click, drag, wheel, double-click or key reaches a control, and the other R-U2 shortcuts do nothing. A drag, a control held by a key and a typed entry that are in progress when learn mode starts end there: the drag keeps its last value, the lever and the pad are released, the typed text is dropped. The release that ends an old drag arms nothing.
- **What still works.** MIDI acts as in R-M4, the computer keyboard plays (R-K1), Tab moves the focus, and hovering shows a tooltip with the control's ARIA name and its CC, or that it cannot be assigned.
- **Status line.** An `aria-live="polite"` line in the free area of row 3 says what to do, names the armed control, and after a learn names the control, its CC, the mode if it is Step, and the control that lost the CC. A result from before learn mode started is not shown. Without a MIDI input (web: Web MIDI unsupported or denied, or no input connected and enabled) it reads as in §5.6: "MIDI not available — use the computer keyboard."
- **Accessibility.** The Tab order and names are those of R-U3. The badge is the control's ARIA description ("CC 74", "no CC").

### 7.9 Licensing and branding

**R-L1 JUCE licence.** JUCE 9 **Starter** (free) applies only while the licensee's revenue or funding over the previous 12 months is at most $20,000. VSX-8 is a personal project owned by Marco Funk. If the cap is exceeded, the options are JUCE Indie or relicensing VSX-8 under the AGPLv3. The JUCE EULA forbids combining JUCE with anything that would force JUCE under an open-source licence, so nothing GPL or AGPL is ever linked or shipped. VSX-8's own code is under the MIT licence (`LICENSE`, shipped in every package); MIT puts no terms on JUCE, so it fits the Starter EULA, and it stays compatible with the AGPLv3 fallback.

**R-L2 Sources.**

| Source | Licence | Rule |
| --- | --- | --- |
| JUCE 9.x | Starter EULA | Git submodule, unmodified |
| VST3 SDK | MIT | Via JUCE |
| Svelte | MIT | Shipped in the UI bundle |
| Vite, Vitest, Playwright, Catch2, Pamplejuce | MIT / Apache-2.0 / BSL-1.0 | Build and test only |
| Barlow Condensed, Oswald | SIL OFL 1.1 | Bundled as woff2 |
| pluginval | GPL-3 | Downloaded by CI as a separate tool; never in the repo, never linked |
| Roland service notes and owner's manual | Roland copyright | Numbers only; no scans, images or text in the repo |
| Roland Jupiter-8 firmware v3.2 and 3.4D | Roland copyright | Read for behaviour only: addresses and numbers in the docs; no ROM image, disassembly listing or code in the repo |
| Other Jupiter-8 emulations, open or closed | various | Not used: no code, tables or presets from any of them |
| Factory patch data | Roland | **Not shipped.** VSX-8 ships its own default bank (§15.3). |

**R-L3 Licence check (CI).** The build fails if any git-tracked first-party file contains the full title of the GNU GPL (the phrase "General Public License" preceded by "GNU") or of the GNU AGPL (the word "Affero" preceded by "GNU"). Excluded from the check: the JUCE submodule, `docs/`, `SPEC.md` and `KICKOFF.md`. The check's own source and its test name these titles only in pieces joined at run time, so that they do not trip it.

**R-L4 `docs/LICENSES.md`** lists every shipped component with its licence: JUCE (Starter), VST3 SDK (MIT), Svelte (MIT), the fonts (OFL); and the build and test tools separately.

**R-L5 Branding.** "Roland", "JUPITER", "Jupiter-8", "JP-8" and Roland's logos never appear in `ui/src`, `plugin/`, the built plugin metadata or the product name. The panel shows the wordmark `VSX-8` where the hardware shows its maker and model.

## 8. Edge cases

| Case | Behaviour |
| --- | --- |
| RES 255 with no input | Silence: the filter does not self-oscillate (R-E8). |
| Source mix at 0 with VCO-2 as cross-mod or sync slave | VCO-2 keeps running and modulating; it is only inaudible in the mix. |
| VCO-2 waveform NOISE with cross mod | VCO-1 is frequency-modulated by the half's noise. |
| Sync on with VCO-2 below VCO-1 | VCO-2 never completes a cycle; its waveform is the first part of each cycle, repeated at VCO-1's frequency. |
| Cross mod, bend and envelope push a VCO out of range | The frequency clamps at 0.01 Hz and 0.45 × the oversampled rate. |
| Cutoff modulation beyond range | fc clamps at 10 Hz and 0.45 × the oversampled rate. |
| 9th key in POLY 1 / POLY 2 / UNISON (WHOLE), 5th in a SPLIT or DUAL pool | Waits silently; takes the first voice whose key goes up while it is still down (R-A2). |
| A key held while its voice was taken through Hold stealing | Cannot happen: only voices whose key is up are taken. |
| Same note from MIDI and computer keyboard | Two key-downs, two voices in POLY modes; each note-off releases its own. |
| Same note twice from one source without a note-off | The second note-on is ignored. |
| Note below 24 | Ignored, including its note-off. |
| SPLIT with split point 60, note 59 and 60 | 59 → Lower pool, 60 → Upper pool. |
| DUAL with one pool full | The note sounds in the other pool only. |
| WHOLE with UPPER ONLY portamento | Voices 1–4 glide, voices 5–8 do not (R-E3, hardware wiring). |
| Hold pedal released while HOLD LOWER is on (WHOLE) | Both HOLD settings turn off and the sustained voices release (F-10). |
| Pad held by the mouse and by CC1 (its CC in `VSX-8 classic`), then the mouse released | The pad stays held until CC1 < 64 (R-E12). The hold pedal behaves the same with Space and CC64 (F-10). |
| Arpeggio with more keys than note slots (8 in WHOLE, 4 in SPLIT and DUAL) | Further keys wait and take the next slot that frees while they are down (R-A4, R-A2 step 3). |
| Arpeggio EXT without MIDI clock | Nothing plays; the note list is kept. |
| Arpeggio entry transposed above Kn 60 | Out of range: UP starts over, U&D turns, DOWN skips it and RANDOM draws again (R-A4). |
| Key-mode or assign-mode change, or the arpeggio turned on or off, with keys down | All gates off; the keys become stale and do not re-sound, also in UNISON and SOLO when a new key is pressed (F-8, F-11). A change between two arpeggio modes keeps the note list running. |
| A stale key released, then pressed again | The release does nothing; the new press plays normally (F-8). |
| First digit pressed, then a slider moved | The digit is dropped; the slider applies. |
| Hovering a control while a digit is pending, WRITE is armed or a message shows | Nothing changes: hover is not panel input. |
| WRITE armed, first digit pressed, 5 s pass | The digit is dropped; WRITE stays armed. |
| WRITE armed, then a note is played | The note sounds; WRITE stays armed. |
| WRITE armed, then PANEL MODE LOWER clicked in WHOLE | Nothing happens; WRITE stays armed (§5.2, disabled control). |
| WRITE a patch preset while a half is Manual | The preset stores that half's current slot (the last slot it was loaded from). |
| Recalling a patch preset whose slots were overwritten | The current contents of those slots load. |
| LOWER controls in WHOLE | PANEL MODE LOWER is disabled; `l_` host parameters change the Lower edit buffer silently. |
| Slot selection while a note sounds | The voice takes the new patch over about 10 ms (the smoothed voltages; the envelope times change at once), without retrigger. |
| TUNE while notes sound | Pitches move to the new tuning at the next control boundary. |
| Key CV resolution changed | Takes effect at the next control boundary; no computune pass is run. |
| Voice variation changed | Acts like `prepare()` (R-E14): voices stop and computune runs. |
| A DC step into the VCF (for example a fast pulse-width change) | The output settles with the slow tail of R-E8. |
| Several files dropped at once | Only the first is used. |
| Host calls `prepare` again or oversampling changes | State kept, voices stop, generators reseed, computune runs its two passes. |
| No audio running (no audio device, a host that stops processing, a failed audio context) | Panel, display, LEDs, timers, files and state work as usual; only the sound is missing (§9.4). |
| Corrupt or foreign state | Reset with `rE`; standalone keeps the old file as `state.bad` (F-1). |
| Disk or IndexedDB unavailable | VSX-8 keeps running with the F-15 notice. |
| Two standalone instances or tabs | Independent; last writer wins. The map presets are shared (R-M5). |
| Long MIDI device names | One line, shortened in the middle with `…`, full name in a tooltip. |
| Name with non-ASCII, emoji or RTL text | Each such character becomes one `?` (§4.4). |

## 9. Non-functional requirements

### 9.1 Performance

- **Native benchmark** (`tools/bench`): WHOLE, UNISON, 8 voices of the bench patch (INIT with sync on, cross mod 128, source mix 128, RES 128, VCO LFO mod 64), note 60 held, 2× oversampling, 48 kHz, 10 s, on a GitHub `ubuntu-24.04` runner: render time < 20 % of real time, median of 5 runs. The tanh stages are the hot spot; a rational approximation with ≤ 1e−4 absolute error is allowed and must be the same function in native and WASM builds.
- **WASM benchmark:** the same benchmark compiled with emcc, run in Node 22 on the same runner: < 60 % of real time.
- **UI:** a change from any source is visible within 100 ms.

### 9.2 Platforms and formats

- **Desktop:** macOS 13+ (universal binary): Standalone, VST3, AU. Windows 10 22H2+ / 11 x64: Standalone, VST3. Ubuntu 24.04 x64 with webkit2gtk-4.1: Standalone, VST3.
- **Web:** current Chrome and Edge, with Web MIDI; Safari 17+ with the computer keyboard only; Firefox may work but is not tested.

### 9.3 Plugin identity

```cmake
juce_add_plugin(VSX8
    PRODUCT_NAME "VSX-8"  PLUGIN_NAME "VSX-8"  VERSION 0.2.4
    COMPANY_NAME "Marco Funk"  COMPANY_COPYRIGHT "© 2026 Marco Funk"
    BUNDLE_ID com.marcofunk.vsx8
    PLUGIN_MANUFACTURER_CODE Mfnk  PLUGIN_CODE Vsx8
    DESCRIPTION "8-voice virtual-analog synthesizer"
    FORMATS Standalone VST3 AU  IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE  NEEDS_MIDI_OUTPUT FALSE  IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth  AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEBVIEW2 TRUE  NEEDS_WEB_BROWSER TRUE
    MICROPHONE_PERMISSION_ENABLED FALSE  HARDENED_RUNTIME_ENABLED TRUE
    COPY_PLUGIN_AFTER_BUILD TRUE)
```

Never change the codes or bundle ID after the first saved DAW project; hosts key saved state on them. Buses: no audio input; stereo output (mono if the host asks: (left + right)/2).

### 9.4 Binding technical constraints

- **Stack:** one C++17 static library `vsx8_core` with no JUCE dependency, used unchanged by the plugin and by the Emscripten web build; JUCE 9 `AudioProcessor` with a `WebBrowserComponent` editor; UI in Svelte 5 + TypeScript, one bundle for all builds.
- **Allocation:** the constructor and `prepare()` allocate for both oversampling factors and every setting, so that a command (including a change of oversampling, Voice variation or key-CV resolution) never allocates in `render()`.
- **Threading:** `vsx8_core` owns all state. One thread at a time, the *engine thread*, calls `render()` and `midi()`; while audio runs, that is the audio thread. Other threads talk to the core through fixed-size, lock-free, allocation-free queues (commands in, events out), applied in order. A command posted before a `render()` call takes effect in that call (at its first control boundary).
- **No audio running.** When no audio callback has called `render()` for 50 ms — no audio device in the standalone, a host that stops processing, an audio context that failed to start, an editor opened before playback — the wrapper calls `render()` itself from a non-audio thread, at real-time pace, in blocks of at most the prepared maximum, and discards the output. Panel, display, LEDs, timers, files and state therefore behave exactly as with audio. When audio callbacks resume they take over. `render()` never runs on two threads at once, and the handover takes no lock inside `render()`. On the web, when the audio context fails, the page runs the same core outside the audio context (main thread or a Worker) in the same way.
- **State calls.** `saveState` and `loadState` may be called from any thread at any time and never wait for the engine thread. `saveState` returns the more recent of the last state passed to `loadState` and the state as of the end of the last `render()` call. `loadState` replaces the state seen by `saveState` before it returns, and the sounding state at the start of the next `render()` call.
- **Public API** (signatures binding; `Command`, `Event`, `StateBlob` contents are latitude):

```cpp
namespace vsx8 {
enum class Routing { Mix, Split };
struct Settings { int kcvBits = 14; int variationPct = 50; Routing routing = Routing::Mix;
                  bool velocityToVca = false; int extClockDiv = 6; int oversample = 2; };
class Instrument {
public:
  explicit Instrument(double hostSampleRate, int maxBlock);   // allocates everything here
  void prepare(double hostSampleRate, int maxBlock);          // may allocate; not on the audio thread
  bool post(const Command&);                                  // one producer thread
  bool pollEvent(Event&);                                     // one consumer thread
  void midi(const uint8_t* bytes, int len, int sampleOffset); // engine thread
  void render(float* L, float* R, int n);                     // engine thread, no alloc/lock/log
  int  latencySamples() const;
  void saveState(StateBlob&) const;  bool loadState(const StateBlob&);  // any thread (State calls)
};
}
```

- **Determinism:** the same MIDI, commands and settings render bit-identically on all platforms and in WASM: compile with `-ffp-contract=off`, no fast-math, no platform `tanh`/`exp`/`pow`/`sin`/`cos`/`log2` in the signal path (own approximations), and all generators are the seeded xorshift32 instances of R-E14. Computune and the control-rate laws use the same own functions.
- **Test builds** expose, through a test-only interface: signal injection and capture at the mixer output (before the DC blocker), the HPF input (after it), the VCF input (the HPF output), both VCF outputs and the voice output (after the VCA); forcing a voice's envelope values, gate, VCO phases and frequencies; setting a VCO's S, O, τh and P and a voice's other deviations directly; reading each VCO's W, T, Vdac, lagged voltage and frequency, each voice's nk, fc, k and gate state, each voice's envelope values (e1, e1s, e2), deviations and VCO phases, each half's smoothed bytes, LFO value, phase, g_delay and g_pad, and every filter state variable; a "resonance switch" that sets k to a given value (the service notes' factory switch).

### 9.5 Other

English only; no network access or telemetry; no raster assets in the UI; fonts bundled, nothing loads from a CDN.

## 10. External services

None. VSX-8 uses no APIs, accounts or keys. Local platform services have defined fallbacks:

| Service | Fallback |
| --- | --- |
| Audio devices (standalone) | JUCE device selector; no device → silent, everything else works (§9.4, No audio running) |
| Web Audio | §5.7 and §9.4 |
| Web MIDI | §5.6 |
| WebView2 / WebKitGTK | §5.7 |
| IndexedDB / file system | F-15; map presets: R-M5 |

**For tests:** Web MIDI is mocked by a test double for `navigator.requestMIDIAccess` that can inject messages and records any attempt to send; audio is checked with an `AnalyserNode` tap exposed only in test builds.

## 11. Visual direction

**Look** (tuned against a photo of the original panel, D-125). One skin: a near-black panel with a vent grille in the top strip and the wordmark at its right; orange header bars carrying dark legends over row 1, with a thin guide line and arrowhead from each bar down to each control's legend; thin grey rules between the rows and between the groups of a row (row 1: master | synthesizer, VCO-2 | mixer, VCA | envelopes); bracketed group legends in row 2, with RANGE and MODE brackets under the ARPEGGIO buttons; black slider caps with a white index line, knurled black knobs, silver slide switches; colour-coded buttons with the red LED in the top of the cap; brushed-metal end cheeks drawn as vector gradients; a red 4-digit display in a framed, recessed window; the performance box as a darker inset. The panel's own styling (fonts, wordmark, legend colours) stays VSX-8's: no maker's logo, model logo or lettering is copied.

**Button colours** (from the photo): ARPEGGIO RANGE orange, ARPEGGIO MODE yellow, ASSIGN MODE cream, HOLD green, KEY MODE teal, PANEL MODE blue, PATCH NUMBER cream, MANUAL green, PATCH PRESET A–D yellow and E–H orange, WRITE red, TAPE MEMORY teal (no LED), TUNE red.

**Tokens**, in `ui/src/theme.css`:

```css
:root {
  --body: #141312;  --panel: #201F1E;  --header: #0C0C0C;  --accent: #DA662C;  --header-text: #15110E;
  --overlay: #24221F;  --tooltip: #0E0E0E;  --cheek: #8C8A86;  --rule: #8A867F;  --perf: #171615;
  --legend: #ECE8DC;  --legend-dim: #A9A49A;
  --cap-white: #ECE4CB;  --cap-green: #46AE4E;  --cap-teal: #2F9A82;  --cap-blue: #3265B0;
  --cap-red: #D2382E;  --cap-yellow: #EFCF3C;  --cap-orange: #EE7A2C;
  --slider-track: #050505;  --slider-cap: #1A1A1A;  --switch: #C9C9C6;
  --led-on: #FF3B2F;  --led-off: #3A1512;  --digit-on: #FF3B2F;  --digit-off: #2A0F0D;
}
```

**Fonts.** Barlow Condensed 500/600 for legends and tick numbers (`font-variant-numeric: tabular-nums`); Oswald 500 for the wordmark. Both bundled as woff2.

**Display.** Drawn as SVG from `ui/src/display/segments.ts` with the §5.3 glyphs.

## 12. Out of scope

- CLAP, AUv3, iOS; signed or notarised installers; public web hosting and a non-threaded web build
- Undo/redo (MANUAL and patch reload are the hardware's safety nets)
- Cassette tape save/load emulation (the TAPE MEMORY buttons act on files); per-patch write protect
- The DCB interface, the external-control jacks (VCF and VCA pedals, portamento switch, external arpeggio trigger, highest-note CV and gate outputs)
- Import or export of retrofit MIDI system-exclusive formats (their byte layouts are not publicly documented); MIDI transmit of any kind
- Factory patch data
- Slow tuning drift over time, temperature, warm-up, ageing; power-on mute during computune; the service notes' test modes
- Differences between hardware revisions other than the key-CV resolution: the earlier source-mix law, noise circuit and LFO matching
- The VCO reset time and the notch it leaves on derived waveforms; distortion of the sine shaper; envelope and VCA control feedthrough clicks
- Velocity, aftertouch and MPE beyond the one Velocity → VCA setting; separate MIDI channels per half; microtuning; effects of any kind
- A voice count other than 8; unison detune or spread controls beyond R-E14
- Host transport sync for the arpeggio (only MIDI clock)
- An on-screen piano keyboard; localisation; touch layouts; layouts below 910 × 325

## 13. Acceptance criteria

Every criterion is an automated test whose name contains its AC ID. Core criteria (Catch2) run natively and under WASM (Node 22, the same test binary compiled with emcc) with identical expectations; UI criteria run with Playwright against the web build in Chromium and WebKit on Linux; keyboard criteria run in Vitest.

**Where criteria run.** The build environment is taken to be Linux x64; if it is macOS or Windows, that system's criteria move from the CI list to the local list.

- **Local** (must pass in the build environment): every core criterion natively and under WASM; AC-E1.3 for Linux native and WASM, which must match each other bit for bit; AC-PL1 for VST3 under xvfb; every Playwright criterion in Chromium and WebKit; every Vitest criterion; AC-L, AC-B1 for Ubuntu and emcc, AC-B2; the §9.1 benchmarks, with their numbers reported.
- **CI only:** the macOS and Windows builds and their test runs; AU and its pluginval run; the cross-OS comparison of AC-E1.3; the thresholds of AC-N1.1, which are defined for the GitHub runner. These must pass in CI, which runs them on the release pull request into `main` (§15.1), where the CI can be run. Where it cannot, the workflows are still written, and REPORT.md lists each such criterion as not run, with the reason.
- A criterion that needs something the build environment lacks (for example audio output in headless WebKit) runs every part it can; the missing part is listed in REPORT.md in the same way. A criterion is never reported as passed when it did not run, and none is silently skipped.

**Test patch.** Where a criterion says "test patch": the INIT patch (R-P6) in both edit buffers, variation 0 %, key CV 14-bit, 2× oversampling, routing MIX, velocity off, key mode WHOLE, assign POLY 1, all performance settings at their defaults except bend VCO sensitivity 0 and LFO mod VCO sensitivity 0, note 60 placed on a control boundary, measured on the engine output before master volume, after the control-voltage smoothing has settled (≥ 1 s after the last patch change). Spectral measurements use a 2^17-point FFT of steady state at 96 kHz host rate unless stated; responses are transfer functions from the injected signal to the captured one (cross-spectrum divided by the input's auto-spectrum, Welch-averaged over ≥ 16 segments). Tests use the test-build interface of §9.4. Pitch is measured as the fundamental over ≥ 1 s.

### 13.1 Sound engine

| ID | Given | When | Then |
| --- | --- | --- | --- |
| AC-E1.1 | Host rates 44.1, 48, 96 kHz; 2× and 4× | An impulse is injected at the voice output of voice 1 (after the VCA, so only the decimator follows) | The output peak arrives `latencySamples()` ± 1 host sample later; left = right |
| AC-E1.2 | Test patch, 96 kHz | B10 is stepped 0 → 255; B0 is stepped 0 → 255; ENV-1 A set to 128 and ENV-2 R to 255 a few samples before a control boundary; ENV-1 S stepped 0 → 255 | B10's smoothed byte follows a one-pole step with τ = 10 ms ± 5 %; B0's smoothed byte after each of the first 8 control steps equals `255 × (1 − e^(−n·Δ/0.25 ms))` within 0.01 (Δ = 32/96 kHz = 0.333 ms is longer than τ, so no 63 % time is read): 187.78, 237.28, 250.33, 253.77, …; a switch field, B6 and the envelope times change at the next control boundary (the times to their voltage byte of R-E16 exactly); ENV-1 S follows τ = 10 ms ± 5 % |
| AC-E1.3 (goldens) | 18 renders at 48 kHz, variation 50 %, notes 48-60-67 held 1 s + 1 s released: slots 1–8 of the default bank in WHOLE with POLY 1 and with UNISON (16), and patch presets D and E with POLY 1 (2) | Rendered on all three OSes and WASM | Bit-identical to committed goldens; regenerated only with an intended change |
| AC-E1.4 | 48 kHz, latency read at 2× | Oversampling switched to 4× while a note sounds | Voices stop; `latencySamples()` changes to the 4× value and the plugin reports it to the host |
| AC-E2.1 | Test patch with VCO-1 square | Levels measured (the HPF and DC blocker tilt the plateaus, so the fundamental is measured: its amplitude is 4/π × the plateau) | Mixer output: plateaus ±1.0 ± 1 % (mean of the middle half of each half-period; the band-limited edges overshoot); fundamental amplitude 0.382 ± 2 % at the voice output (plateau 0.30) and 0.0802 ± 0.3 dB at the engine output (plateau 0.063 = −24 dBFS) |
| AC-E2.2 | Test patch, source mix 255, VCO-2 noise | 10 s rendered | Noise RMS 0.167 ± 5 % at the mixer output; never beyond ±1.0; identical in voices 1–4 and in voices 5–8 (correlation > 0.999), uncorrelated between the halves (< 0.05) |
| AC-E3.1 | Variation 0; 14-bit and 12-bit | Vdac read for Kn 0, 1, …, 96 on all 16 VCOs after `prepare()` | Equals `q·round((1 + Kn/12)/q)` exactly; pitch error versus equal temperament ≤ 0.37 cent (14-bit) / ≤ 1.47 cents (12-bit) |
| AC-E3.2 | One VCO set to S = 0.9916667, O = +12.5 cents, τh = 0, P = 0; W, T reset | One computune pass | Before the pass its deviation is +20.0 cents at 3 V and −30.0 cents at 8 V (± 0.01); after it W = 0.0840336 ± 1e−6 and T = 8.025210 ± 1e−5; pitch at Kn 24 and Kn 84 within ± 0.45 cent of target |
| AC-E3.3 | One VCO set to τh = 0.3 µs, S = 1.001, O = −10 cents | `prepare()` (two passes) | Pitch at Kn 24 and Kn 84 within ± 0.45 cent; pitch at Kn 0, 12, …, 96 equals the R-E3 and R-E4 formulas evaluated in double precision ± 0.05 cent |
| AC-E3.4 | Variation 100 % | TUNE pressed | One pass runs for all 16 VCOs; the 16 P values equal the next 16 draws of the tune generator × 2 cents; a sounding note is not retriggered |
| AC-E3.5 | Portamento time 128, mode ON; then UPPER ONLY; then a first note after `prepare()` | Notes 48 then 60 | The key voltage approaches its target exponentially with τ = 55.5 ms ± 3 % (63.2 % of the interval after τ), for both VCOs; in UPPER ONLY voices 1–4 glide and voices 5–8 jump; the first note does not glide; time 0 jumps |
| AC-E4.1 | Test patch; VCO-1 ranges 16′–2′; notes 36, 60, 96 | VCO-1 fundamental | `440 × 2^((n − 69)/12 + r)` ± 0.5 cent |
| AC-E4.2 | Source mix 255, VCO-2 saw | B6 = 0, 7, 8, 85, 92, 94, 170, 180, 245, 255; B7 = 0, 1, 128, 255 | Offsets −12, −12, −11, 0, 0, +1, +12, +13, +23, +24 semitones ± 0.5 cent; fine −50, −50, 0, +50 cents ± 0.5 |
| AC-E4.3 | Test patch | ENV MOD 255 with ENV-1 forced to 1, both polarities; LFO MOD 255 with a square LFO, delay 0; destination VCO-1 / BOTH / VCO-2; bend VCO sensitivity 34 and 255 with lever ±1 and each bend switch; master tune 0, 128, 255 | ±3 octaves ± 3 cents; ±1 octave ± 3 cents; only the selected VCOs move; ±200 and ±1500 cents ± 2 cents on the switched VCOs only; −50, 0, +50 cents ± 0.5 |
| AC-E4.4 | VCO-2 LOW FREQ, pulse with PWM 0 (a square), range byte 85, sync off, cross mod 128 | VCO-1 pitch observed; notes 36 and 96 | VCO-1 alternates between its own pitch and 3.015 octaves above it, each ± 5 cents; VCO-2 runs at 2.044 Hz ± 0.5 % for both notes |
| AC-E4.5 | Test patch, square LFO, delay 0 | VCO LFO MOD bytes 0, 38, 51, 56, 128 | Pitch swing of both VCOs 0, ±8.8, ±20.6, ±25.9, ±150.2 cents, each ± 1 cent |
| AC-E4.6 | Test patch, ENV-1 forced to 1 | VCO ENV MOD bytes 0, 18, 128 | Pitch of both VCOs raised by 0, 56.6, 1670.1 cents (1.3917 octaves), each ± 3 cents |
| AC-E4.7 | Test patch, VCO-2 LOW FREQ, sync off, cross mod 128, PWM 0; VCO-2 sine, saw, pulse | VCO-1's frequency read at every host sample for 1 s | Lowest and highest pitch against VCO-1's own: sine −1809.3 and +1809.3 cents; saw and pulse 0 and +3618.6 cents; each ± 3 cents |
| AC-E5.1 | Each waveform of each VCO, forced frequency 100 Hz, phase forced to 0 | One period at the mixer output | Matches the R-E5 definition within 2 % of full scale outside 2 % of the period around each discontinuity; the saw rises; the triangle and the sine are at +1 at the reset |
| AC-E5.2 | Pulse on VCO-1 and VCO-2; PWM MANUAL bytes 0, 30, 128, 255; LFO mode byte 255 with a square LFO; ENV-1 mode byte 255, ENV-1 forced to 1, both polarities | Duty measured; low time at note 60 | 50.0 %, 50.68 %, 71.36 %, 99.21 % ± 0.3 %; low time 30 µs ± 2 µs at byte 255; LFO mode alternates 50.0 % and 99.21 %; ENV-1 99.21 % (normal) and 0.79 % (inverted) |
| AC-E5.3 | Sync on, VCO-1 at 220 Hz, VCO-2 saw at 330 Hz and at 150 Hz | Spectrum at the mixer output with source mix 255 | Below 20 kHz only harmonics of 220 Hz (other components more than 70 dB below the fundamental); fundamental 220 Hz ± 0.1 cent |
| AC-E5.4 | Test patch, saw, notes 60 and 96 | Spectrum at the mixer output | All alias components below 20 kHz are more than 70 dB below the fundamental |
| AC-E6.1 | VCO-1 square 200 Hz, VCO-2 sine 300 Hz (forced); source mix 0, 64, 128, 191, 255 | Component levels at the mixer output | VCO-1 gain 1, 0.846, 0.683, 0.306, 0 and VCO-2 gain 0, 0.275, 0.686, 0.854, 1, ± 1 % |
| AC-E6.2 | The source-mix shaper of R-E6 | Bytes 0, 64, 127.5, 191, 255; the whole travel in steps of 0.1 | V1 4.4522, 3.8603, 3.2361, 1.7703, 0.0181 V and V2 0, 1.6736, 3.2924, 3.9628, 4.5376 V, each ± 0.001 V; gains exactly 1 at their own ends, equal within 0.002 at 127.5, monotonic; power sum between −1.1 and 0 dB |
| AC-E7.1 | White noise injected at the HPF input; B9 = 0, 64, 255 | Response | Within ± 0.5 dB of a one-pole high-pass at 8, 617 and 4000 Hz from 20 Hz to 20 kHz |
| AC-E8.1 | White noise at −60 dBFS injected at the VCF input; (B10, B11) = (102, 0), (102, 128), (102, 255), (153, 255); both slopes | Response at the VCF output, from 40 Hz to 20 kHz or to where the analytic response is 60 dB below its maximum, whichever is lower | Within ± 0.75 dB up to 4 fc and ± 1.5 dB above, of H24 or H12 of R-E8 with fc = 442.0 Hz or 1532 Hz and k = 3.8 × g(B11/255) (0, 1.649 and 3.8) |
| AC-E8.2 | As AC-E8.1 at (102, 255) and (191, 255), −24 dB; then B10 = 102 and the voice's fc read through the test interface | Peak frequency of the response; fc with ENV MOD 255 and the selected envelope forced 0 then 1, for ENV-1 normal and ENV-2, and from B10 = 191 for ENV-1 inverted; key follow 191 at notes 60 and 84; VCF LFO MOD 255 with a square LFO, delay 0; bend VCF 255, switch on, lever ±1; LFO mod VCF 255, switch on, pad held, rise 0 | Peaks at 437 Hz and 3819 Hz ± 1 %; fc ratio 64 (1/64 inverted); 4 (1:1); 8 each side, for each of the three; every ratio ± 0.1 % |
| AC-E8.3 | RES 255, cutoff bytes 0, 102, 191, both slopes, a saw burst of amplitude 1.0 for 20/fc then silence at the VCF input | The ringing after the burst: the VCF output minus its moving average over 1/fc (this removes the slow tail of R-E8) | Its peak level 105/fc after the burst is at least 60 dB below its level 5/fc after the burst; with the test resonance switch at k = 4.5 it keeps oscillating instead (peak above −40 dB re 1.0 at 400/fc) at a frequency between 0.85 fc and 1.05 fc |
| AC-E8.4 | White noise at −60 dBFS at the VCF input, B10 = 191, RES 255, both slopes | Gain at 100 Hz, VCF input → output | `0.4533 × (1 + 0.23 × 3.8)/(1 + 3.8)` = 0.177 ± 3 % for −24 dB and for −12 dB |
| AC-E8.5 | B10 = 102; the voice's fc read through the test interface | ENV MOD 30 and 128 with ENV-1 forced 0 then 1; VCF LFO MOD 30 and 128 with a square LFO, delay 0; key follow 30 and 128 at notes 60 and 84 | fc ratios 1.059 and 6.081; 1.029 and 2.466 each side of the unmodulated cutoff; 1.027 and 2.322; every ratio ± 0.1 % |
| AC-E9.1 | Test patch with VCO-1 square | VCA LEVEL 0, 30, 128, 255; VCA LFO MOD 0–3 with a square LFO, delay 0; Velocity → VCA on with velocities 1, 64, 127 | Gains 0.0098, 0.116, 0.498, 1 ± 1 %; during the LFO's negative half the gain is 1, 0.766, 0.468, 0 ± 1 % and during the positive half 1, 0.959, 0.906, 0.824 ± 1 %; velocity gains (v/127)^0.5 ± 1 % |
| AC-E9.2 | Test patch, sine LFO at rate byte 128, delay 0; the VCA control value read through the test interface at every control step | VCA LFO MOD 0–3, over 8 LFO cycles | The gain is `1 − d × (1.427 − lfo)/2.427` at every control step, within 1e−9; its minimum is 1 − d = 1, 0.766, 0.468, 0 ± 1 %; its mean is `1 − 0.588 d` = 1, 0.862, 0.687, 0.412 ± 1 % |
| AC-E9.3 | Test patch with VCO-1 square, ENV-2 forced to 0.03, 0.06, 0.10, 0.50, 1.0 | Gain measured as in AC-E9.1 | 0, 0, 0.0426, 0.4681, 1, each ± 1 % (± 0.01 absolute where the value is 0) |
| AC-E9.4 | Test patch, square LFO, LFO DELAY 255 (Td = 4 s), a key through the assigner (it triggers the delay); the VCA control value read through the test interface at every control step | VCA LFO MOD 0–3; the first 0.3 s after gate-on, then 1.45 s from Td + 50 ms | The tremolo offset is not delayed: until 0.3 s g_delay < 0.001 and the gain is `1 − d × 1.427/2.427` = 1, 0.862, 0.687, 0.412 ± 0.001 absolute; after the delay g_delay = 1 and the gain is the full wave of AC-E9.1, `1 − d × 0.427/2.427` = 1, 0.959, 0.906, 0.824 on the LFO's positive half and 1 − d = 1, 0.766, 0.468, 0 on its negative half, each within 1e−9 absolute, both halves present |
| AC-E10.1 | Sustain 128; A, D, R bytes 0, 128, 255; both envelopes | Times (attack 0 → 1; decay 1 → S + 0.0067(1 − S); release from level Lv to 0.0067 Lv) | A 1 ms / 354.7 ms / 6 s; D and R 1 ms / 566.2 ms / 12 s; ± 3 % or ± 2 host samples, whichever is larger |
| AC-E10.2 | Attack byte 191 | Shape; gate-off at level 0.5 then gate-on | Matches 1.5(1 − e^(−t/τ)) within 1 % until 1.0; the new attack starts from the current level |
| AC-E10.3 | Key follow on for each envelope; D = 128; notes 36, 66, 96 | Decay time | × 1.0, 0.667, 0.5 ± 3 %; with key follow off × 1.0 for all |
| AC-E10.4 | ENV-1 polarity inverted | e1s read | −e1 exactly; ENV-2 unaffected |
| AC-E11.1 | LFO rate bytes 0, 128, 255; each waveform | Frequency over ≥ 10 periods; shape over one period | 0.0337, 1.018, 30 Hz ± 2 %; shapes match R-E11 within 1 %; RANDOM takes a new value once per cycle, at the wrap, and its first 8 values, starting with the value at `prepare()`, equal the R-E11 formula applied to the generator's first 32 draws, four per value |
| AC-E11.2 | Delay 255; then delay 0 | Note-on after silence; a second note while the first is held; all notes released and a new note | g_delay is below 0.001 until 0.371 s ± 20 ms after the trigger, 0.0158 ± 0.001 at 0.48 s, within 0.007 of (t/4 s − 0.12)/0.88 from 0.8 s, and 1 from 4.0 s ± 20 ms; the second note does not restart it; the new note does; with delay 0 g_delay is 1 from 2.7 ms after the trigger (Td = 0.68 ms) |
| AC-E11.3 | Variation 0, WHOLE; then SPLIT with LFO rates 64 (Lower) and 191 (Upper) | Both LFOs read | WHOLE: identical values at every control step; SPLIT: 0.185 Hz and 5.45 Hz ± 2 %, and a note in the Lower pool triggers only the Lower delay |
| AC-E12.1 | LFO mod VCO sensitivity 255, switch on, square LFO; rise 0 and 128 | Pad pressed (mouse, key 3, CC1 = 127), then released; mouse and CC1 = 127 both pressing, then the mouse released, then CC1 = 0 | Pitch swing ±1 octave ± 3 cents from 0.1 s after the press (rise 0: τ = 7.3 ms); at rise 128 g_pad follows 1 − e^(−t/τ) with τ = 0.1736 s within 0.01 and passes 63.2 % at 0.174 s ± 20 ms; 0 on release; with two sources, releasing the mouse leaves g_pad unchanged and CC1 = 0 sets it to 0; with the switch off no swing; pitch bend 0, 8192, 16383 → lever −1, 0, +1 |
| AC-E13.1 | SPLIT, a note in each pool, VCO-1 square; balance 0, 128, 255; routing MIX and SPLIT; then WHOLE with balance 0 | Left and right levels | MIX: Lower gain 1, 1, 0 and Upper gain 0, 1, 1 on both channels; SPLIT routing: Lower on the left only, Upper on the right only, same gains; WHOLE: all eight voices at gain 1; volume 128 → (128/255)² ± 0.01 dB; a mono bus gets (left + right)/2 |
| AC-E13.2 | WHOLE, UNISON, VCO-1 square, VCO phases forced equal | Fundamental amplitude before the clip | 8 × 0.0802 = 0.642 ± 1 % (plateau 0.504) |
| AC-E14.1 | Variation 0 vs 100 %, phases forced equal | Per-voice and per-half deviations read | 0 %: all voices identical; 100 %: every deviation equals the value computed from the R-E14 generator and table ± 1e−6 relative; start phases equal the generator's at both settings; after the setting is changed, every deviation, W and T equals that of a fresh `prepare()` at the new setting |
| AC-E15.1 | Native build with subnormal checks | 60 s of decay at 44.1/48/96 kHz | No subnormal in any state variable |
| AC-E15.2 | Allocation hook | 10 s of notes, commands, key-mode changes, TUNE, learning a CC for each of the 95 controls, clearing, mode changes, mapped CCs | Zero allocations, locks or logs in `render()`/`midi()` |
| AC-E15.3 | Host block sizes 1, 7, 64, 513, 8192, 0 | Same MIDI and commands | Bit-identical to the render with host block size 64; 0 renders nothing |
| AC-E16.1 | The pot-stage functions of R-E16 | u at bytes 0, 64, 128, 191, 255 (x = byte/255) | 6.8 kΩ pull-up: 0, 0.413203, 0.635841, 0.803377, 1; B2 network: 0.047654, 0.198664, 0.338723, 0.541779, 1; B3 network: 0.053030, 0.290701, 0.528372, 0.762329, 1; 4.7 kΩ pull-up: 0, 0.464977, 0.674889, 0.820725, 1; each ± 1e−6, and the values printed as 0 and 1 exactly |
| AC-E16.2 | The control-stage function g of R-E16 | u = 0, 0.05, 0.1, 0.12, 0.2, 0.3, 0.5, 1; the solve for v = 0.1 … 1.1 | 0, 0.0000003, 0.002915, 0.015817, 0.096786, 0.206915, 0.431818, 1, each ± 1e−6; exactly 0 at and below 0 and exactly 1 at 1; x(1) = 1 − β ± 1e−12; `x + n·ln(1 + x/s)` returns v within 1e−12; g strictly increasing |

### 13.2 Voice assignment and MIDI

| ID | Given | When | Then |
| --- | --- | --- | --- |
| AC-A1.1 | WHOLE; SPLIT (split 60); DUAL | Notes 59 and 60 | WHOLE: voices 1 and 2; SPLIT: voice 5 and voice 1; DUAL: voices 5 and 1 for the first note, 6 and 2 for the second; in WHOLE voices 5–8 use the Upper edit buffer |
| AC-A2.1 | WHOLE, POLY 1 | 9 keys held; then one released and a new key; then keys 1–3 played and released in order and three new keys; then keys A, B, C played and released C, B, A and three new keys; then a released note played again | The 9th is silent until one key is released, then takes that key's voice at once; the new key then waits and takes the next released voice; the three new keys take the voices in the order originally played; after the release C, B, A they take C's, then B's, then A's voice; the repeated note takes its previous voice |
| AC-A2.2 | WHOLE, POLY 2, release 191 | A 3-key chord (60, 64, 67) pressed within 2 ms and released; then one new key; then one key played and released four times; then 67, 60, 64 pressed 3 ms apart | The chord plays voices 8, 7, 6 with 60 on voice 8; the new key takes voice 8, which restarts from its level, while voices 7 and 6 keep their natural release; the repeated key always plays voice 8; the second chord also ends with 60 on voice 8, 64 on 7, 67 on 6, each voice gated once |
| AC-A2.3 | WHOLE, UNISON; then a 4-voice pool | 1, 2, 3, 8 and 9 keys held in turn; one key released | Voices per key 8; 4 + 4; 2 + 2 + 2 with 2 voices silent; 1 each; the 9th waits and joins when a key is released; with 2 keys held, releasing one gates off its 4 voices and leaves the other 4 unchanged; a new key then takes the freed group and its 4 voices retrigger from their current level; after all keys are up, the same key pressed again gates all voices on; in a 4-voice pool 4; 2 + 2; 1 + 1 + 1 with 1 voice silent; with Hold, a chord stays assigned after its keys are up and the next key-down replaces it |
| AC-A2.4 | SOLO, WHOLE and SPLIT | Keys 60, then 65 added, then 55 added, then 55 released, then 65 released, then 60 released | One voice (voice 1; voice 5 for the Lower pool); the pitch stays 60 when 65 is added, goes to 55 when 55 is added and back to 60 when 55 is released, each change without a new attack and with the velocity of the key it goes to; it stays 60 when 65 is released; gate off at the end |
| AC-A3.1 | WHOLE and SPLIT, POLY 1 | HOLD LOWER on, a chord, keys released; 9 more notes one at a time; hold off; hold pedal down, chord, HOLD UPPER on, pedal up; Space and CC64 = 127 both down, Space released, then CC64 = 0 | The chord sustains; the 9 notes take the never-used voices first, then the sustained voices in the order their keys went up; hold off releases voices whose key is up; in SPLIT HOLD LOWER holds only the Lower pool and the pedal only the Lower pool; releasing the pedal turns the controlled HOLD settings off and releases; with two sources the pedal stays down until CC64 = 0 |
| AC-A3.2 | WHOLE, UNISON, HOLD LOWER on, ENV-2 attack 128 and sustain 128 | 8 keys held (60, 62, 64, 65, 67, 69, 71, 72); 74 added; 62 released; 67, then 65 released; 76 and 77 added; 78 added; all keys released; 79 added | 74 waits, then takes 62's group (voice 2) when 62 goes up, with a gate-on from its level, while the other 7 voices sound on; releasing 67 and 65 changes nothing; 76 takes 67's group (voice 8) and 77 takes 65's (voice 3) at once, each with a gate-on; 78 waits; after all keys are up, 79 replaces the list and plays on all 8 voices, each with a gate-on; in a new run, 60 and 64 held, 60 released and pressed again: 60's voices (1, 3, 5, 7) retrigger and 64's sound on, still 4 + 4; then 67 added: 2 + 2 + 2 with voices 3 and 7 silent; in SOLO, 60 and 64 held, 64 released and pressed again: the voice plays as before, without a gate-on |
| AC-A4.1 | Arpeggio, list C-E-G (60, 64, 67), POLY 2 | UP, DOWN, U&D with range 1 and 2; RANDOM range 2; list 84, 91 with range 3 in UP, DOWN and RANDOM; a 9-key list; releasing 64 and adding 62; in SPLIT a 5-key list | UP range 2: 60 64 67 72 76 79 repeating; DOWN: the reverse; U&D range 1: 60 64 67 64; list 84, 91, range 3: UP 84 91 96 repeating, DOWN 96 91 84 repeating, RANDOM only 84, 91 and 96; RANDOM: the notes given by the arpeggio generator; the 9th key waits and joins when a key is released; 62 takes 64's place: UP 60 62 67; in SPLIT the 5th key waits |
| AC-A4.2 | Arpeggio rate 0, 128, 255; INT; then EXT with divisions 12, 8, 6; the restart of the voice turn: WHOLE, INT, a key played until voices 8, 7 and 6 have stepped | Step timing and gate; for the restart: all keys released, or an assign-mode change, the arpeggio turned off and on, key mode WHOLE → SPLIT → WHOLE, or CC123; then a new key | 1, 4.50, 20 steps/s ± 2 %; INT: the clock runs while the list is empty, so the first step after a key-down comes at the clock's next step time (within one period), and a key-down half a period after a release continues the same grid; each step gates the next voice of the pool (8, 7, … 1, 8 in WHOLE) and the previous voice's gate goes off at the same control step; EXT: a step on the first F8 after the list fills and every Nth after, the previous step's gate off on each step's F8; after FA the next F8 steps; EXT without clock: no steps; releasing all keys gates the step off at once; restart: in each case the next step plays voice 8 again, not voice 5, and the one after it voice 7 |
| AC-A4.3 | SPLIT; DUAL; Hold on the arpeggio pool; then UNISON and SOLO with Hold in SPLIT, DUAL and WHOLE | Arpeggio on, keys on both sides of the split; keys released; a new key; in UNISON and SOLO, UP range 1: 52, 48, 55 held, 52 released and pressed again; a full list (52, 48, 55, 50 in SPLIT and DUAL) with 55, then 52 released and 58, then 56 added; a full list with every key down, 58 and 56 added, then 55, then 52 released; all keys released and 58 added; a full list with 48 released, 58 added, 55 released and Hold off | SPLIT: only Lower keys arpeggiate, Upper keys play normally; DUAL: each step gates voice v and voice v + 4, v = 4, 3, 2, 1, 4 …; with Hold the list keeps running after the keys are up; a new key replaces the first note of the held pattern and the others keep playing; in UNISON and SOLO: the cycle stays 52 48 55, each note once, and goes on where it was, 52 with its new velocity; 58 takes 55's place and 56 takes 52's: 56 48 58 50; with every list key down 58 and 56 wait, then 56 takes 55's place and 58 takes 52's: 58 48 56 50; after all keys are up, 58 alone replaces the list; at the end of Hold only the keys that are down stay, in order: 52 58 50 |
| AC-M1.1 | Channel 3, omni off / on | Notes on channels 1 and 3; notes 23 and 24 | Only 3 / both sound; 23 ignored with its note-off, 24 plays |
| AC-M1.2 | Factory map `VSX-8 classic`: each CC of R-M1; panel mode UPPER then LOWER (SPLIT) | Sent | The stated effect on the panel half only; CC74 64 → B10 = 129; CC12 100 → W0 = 3; CC19 0, 32, 64, 127 → W3 = 0, 1, 2, 3; CC65 127 / 0 → portamento ON / OFF; an unlisted CC → no change |
| AC-M1.3 | Notes held and sustained by HOLD LOWER, the hold pedal down, arpeggio running | CC120; CC123; receive-channel change | Silence at once; release; release — in each case sustained notes and the note list are cleared, the pedal counts as up, the held keys are stale, and HOLD LOWER and the arpeggio mode are still on |
| AC-M2.1 | Running-status notes; a 5000-byte system-exclusive message in 1-byte chunks with an interleaved F8; any input | Received; send attempts recorded | All notes play; the message is skipped and the F8 acted on; VSX-8 never sends a MIDI message |
| AC-M3.1 | The control table of R-M3; the factory map | Read | The 95 numbers and keys equal a literal table and are unique; the map has exactly the 43 CCs of R-M1 with their controls and modes, no reserved CC is assigned, and it is the first-run map; each control has exactly the modes of R-M3; portamento mode in Value: 0, 43, 85, 127 → UPPER ONLY, OFF, OFF, ON |
| AC-M3.2 | Each of the 95 controls in turn assigned to a CC; SPLIT, panel mode UPPER then LOWER; WRITE armed, split learn and a pending digit for the sliders and switches | Slider and knob: 0, 64, 100, 127. Switch and rotary: every value in Value; presses and releases in Step, once around and one further. Pad: 63, 64, 127, 0. Bender: 0, 1, 64, 127, also during a mouse drag. Button: 63, 64, 127, 64, 63, 0, three times, beside an instrument that is clicked. WRITE, PATCH NUMBER, TUNE and a slider through CCs; PANEL MODE LOWER in WHOLE | Bytes 0, 129, 201, 255; position `floor(v × n/128)`; one position per rising edge, wrapping; held at 64 and above; lever −1, −1, 0, 1, unchanged during the drag. These change the panel half or the setting only, report each change to the host once, and leave WRITE, split learn and the digit alone. A button gives the same state as the click, once per rising edge. WRITE arms, cancels on a second press and on TUNE but not on the slider, and writes the slot; PANEL MODE LOWER does nothing |
| AC-M4.1 | `VSX-8 classic` or an empty map; a control armed | A free CC, for each of the 95 controls; the CC of another control; the same CC again; values 0, 64, 126, 127 for a switch; a press, its release and the next press; reserved CCs, a wrong channel, notes, pitch bend, a program change and a click; cancel, another control armed, editor close, state load; clear and mode changes; the pad and the bender held by their CC when it is learned, moved, cleared or replaced by a state; save and load; the UI messages and view | The CC is assigned and learn ends; the old CC is free and the other control is named as the loser; the result's count rises, nobody loses; Value, Value, Value, Step; the learned press and its release change no patch, setting or tuning and report nothing to the host, the next press acts; learn stays pending and those messages act as usual; learn ends unassigned or moves to the new control; the map changes accordingly, a mode the control lacks is refused, no patch becomes EDITED; pad released and lever 0, unless another source holds them; the map is saved, the pending learn is not; the view shows the map, the armed control and the result, and an equal result shows as a change |
| AC-M5.1 | Files with some, no and all 43 assignments of `VSX-8 classic`; another tool's file with keys and entries in another order; malformed: 0 bytes, 1 MiB + 1, 500 000 values, no JSON object, version missing, 0 or 2, a patch file, name or list missing, of a wrong type or empty (name), an entry with a missing key or a wrong type, a CC of −1, 128, 0, 32, 64, 120 or 127, a CC or control twice, an unknown control or mode, a mode the control does not have; a map whose CCs hold the pad and the bender, with a learn pending and WRITE armed | Read, written and read again; loaded | Byte-identical; canonical form; each malformed file is refused, with the active map and the pending learn unchanged; a good file replaces the map and its name, pad released, lever 0, learn ended, WRITE still armed, no patch EDITED, the state counts as changed |
| AC-M5.2 | An empty library, on the desktop and the web; two instances or tabs | Save, list, load, rename, delete, import, export; names in another case, names with the same file name, `../up`, `con`; a factory preset's name; a restart; both tabs saving at once; damaged entries; storage that cannot be read or written | As in R-M5: the list has factory presets first, then the saved ones by name, with their contents; an existing name is refused until replacing is asked for; no other preset's file changes and nothing is written outside the folder; factory presets stay; the presets are there after the restart and in the other instance; no tab's preset is lost; damaged entries stay and are not listed; the error names the place, and library, active map and its name are unchanged |

### 13.3 Panel, flows, files

All file and import criteria run with memory protect off unless stated.

| ID | Given | When | Then |
| --- | --- | --- | --- |
| AC-P1.1 | Every control of §5.2 | Moved | The §4.1 field of the panel half or the §4.3 setting changes; in SPLIT with panel mode LOWER the Lower buffer changes and the Upper does not; in WHOLE, PANEL MODE LOWER shows the tooltip `Not available in WHOLE`, and clicking it neither changes the panel mode nor cancels an armed WRITE |
| AC-P2.1 | CLEAN | Each edit source; an unchanged-value host write; then MANUAL | EDITED for that half only; still CLEAN after the unchanged write (tested first); MANUAL clears it; a performance control does not set it |
| AC-P3.1 | Every §5.3 state and priority combination and every §5.2 LED rule, including the 400 ms blink | Display, decimal points and LEDs read | Match a golden matrix derived by hand from §5.2 and §5.3 |
| AC-P3.2 | A display message showing | Hovering a slider; a panel input; a second message | Hovering leaves the message; the input dismisses it and acts; the new message replaces it and restarts 2 s |
| AC-P4.1 | Every slider and knob at bytes 0, 128, 255 | Panel, tooltip, host strings | Identical values; tooltip values equal the engine's, formatted per R-P4 (VCF CUTOFF 255 → `18400 Hz`; VCO-2 RANGE 85 → `0` and `8'`; VCA LEVEL 0 → `-40.2 dB`; VOLUME 0 → `-inf dB`; BALANCE 0, 128, 191 → `L 100 %`, `CENTER`, `U 50 %`) |
| AC-P6.1 | — | An empty slot of the default bank is read | Bytes, switches and name equal R-P6 |
| AC-F1.1 | Standalone with saved state (Upper slot 5, SPLIT); a corrupt `state.bin`; web | Start | The saved state shown, a MIDI note at the first render sounds, computune has run; corrupt: `rE`, `state.bad` exists; web: the start card shows first, and its dismissing click activates nothing |
| AC-F3.1 | EDITED on slot 3 | MANUAL | The pair shows `--`, CLEAN, slot 3 still current, the patch bytes unchanged |
| AC-F4.1 | EDITED on slot 3 | PATCH NUMBER 2 then 7; 2 then 6 s wait; 2 then a slider | Slot 15 loads with its name, CLEAN, display `27`; after 2 the pair shows `2-` and LED 2 is lit; the wait drops the digit; the slider drops the digit and applies |
| AC-F4.2 | A note held on slot 3 | Slot 15 selected | The sounding voice takes the new patch without retrigger; the cutoff voltage moves with τ = 10 ms |
| AC-F5.1 | Preset D = SPLIT, Lower 5, Upper 2; WHOLE, panel mode UPPER | PATCH PRESET D; then a slot selected for one half | Key mode SPLIT, Lower slot 5 and Upper slot 2 loaded CLEAN, panel mode UPPER, LED D lit, display `15 12`; the slot selection turns LED D off |
| AC-F6.1 | Protect off / on | WRITE, 4, 5; WRITE, PATCH PRESET B | Slot 29 written with name, `ok`, current slot 29, CLEAN / `Pr`, unchanged; preset B = current key mode and both current slots, `ok`, LED B lit / `Pr` |
| AC-F6.2 | WRITE armed | A note; a first digit then 6 s; a slider move; WRITE again | Note sounds, still armed; digit dropped, still armed; cancelled and the slider applies; cancelled; all PATCH NUMBER, PATCH PRESET and WRITE LEDs blink while armed |
| AC-F8.1 | Notes held, a hold on, arpeggio running, Lower on slot 9 | Key mode WHOLE → SPLIT → WHOLE; an assign-mode change; in UNISON, two keys held through a key-mode change, then a new key, then the two keys released | Each change: gates off, sustained notes and note list cleared, hold and arpeggio settings kept, held keys silent; WHOLE forces panel mode UPPER and blanks the LOWER pair; the Lower buffer is still slot 9 after returning to SPLIT; in UNISON the new key plays on all voices alone and releasing the stale keys changes nothing |
| AC-F9.1 | Any key mode | Shift+click SPLIT, note 30, note 72; Shift+click SPLIT twice; Shift+click then a slider | `SP` shown; note 30 sounds and learning continues; split point 72, the note silent, learn ended; second Shift+click ends learn without change; the slider ends learn and applies |
| AC-F11.1 | Assign POLY 1, range 2 selected earlier, a key held | ARPEGGIO UP clicked; assign set to POLY 1, then DOWN clicked; DOWN clicked again; `prepare()` then DOWN; assign POLY 1 and `f_arp_mode` set to UP by the host | Arpeggio UP, assign POLY 2, range 2, the held key silent and not in the note list; arpeggio DOWN, assign still POLY 1; arpeggio off, assign still POLY 1; range still 2; arpeggio UP with assign POLY 1 |
| AC-F12.1 | — | TUNE | One computune pass at the next control boundary; TUNE LED lit 1 s |
| AC-F13.1 | Bank manager | Load `.vsx8`; `.vsx8bank` protected / not; rename a row to `é😀abcdefghijklm` protected / not; drag row 2 → 9; drag a row → edit buffer; double-click a preset row; export bank and patch; with the bank manager closed, TAPE MEMORY SAVE, VERIFY, LOAD; a `.wav`; two files dropped; Cancel in the file dialog | Each as F-13/§4.4/§4.6/§5.5 with the stated notices, display messages and the DATA CHECK LED; each TAPE MEMORY button opens the bank manager, SAVE exports the bank and LOAD opens the file dialog; the name becomes `??abcdefghij`; Cancel changes nothing |
| AC-F13.2 | Web; the panel, an open bank manager, an open MIDI window with a question, learn mode | Two `.vsx8midi` files dropped; one with the extension in capitals; one with a name in use; a malformed one; `.vsx8` and `.vsx8bank` dropped on the MIDI window | The MIDI window opens and imports the first file; the active map stays; the pending question is cancelled; the window asks; "Not a VSX-8 MIDI map: ‹file name›"; the bank manager opens in its place and shows its notice |
| AC-F14.1 | SPLIT, panel mode LOWER | Program change 9; 67; 100 | Lower slot 10 loads; preset D recalled; ignored |
| AC-F15.1 | Standalone (test-overridden state directory) and web, protect off | A slider edit and a WRITE, quit within 1 s / reload; a failed standalone write; IndexedDB disabled | `state.bin` holds both and `bank.vsx8bank` equals the saved bank / the same state returns; the failed write leaves the previous `state.bin` intact and shows the status line; the banner shows |
| AC-D1.1 | Every §4.7 field set to non-default values | `saveState` → `loadState` | All fields equal, including a controller map with its name and modes; the loaded map decides what a CC does, while CC64 and CC123 act as before |
| AC-D1.2 | Blobs with bad CRC, bad magic, truncated, version 0; a newer-version blob; a zero-length blob; a version-1 blob with B6 = 92, 90 and 135; a version-2 blob written by 0.2.4; a version-3 blob whose map has unknown controls, reserved CCs, modes the control does not have and two CCs for one control | Loaded | First-run state and `rE`; bank, buffers and performance settings loaded, settings and controller map kept, no message; first-run state, no message; loaded with B6 = 97, 90 and 133 and `VSX-8 classic`, no message; every field loaded unchanged with `VSX-8 classic`, no message; each broken entry unassigned (of two CCs for one control the lower stays), everything else loaded, no message |
| AC-D3.1 | A `.vsx8bank` and a `.vsx8` written by VSX-8; a hand-written bank with reordered keys; a version-1 `.vsx8` with B6 = 92, and with B6 = 90 | Import then export | Byte-identical; identical values in canonical form; B6 = 97 and 90, written as `"vsx8": 2` |
| AC-D4.1 | Files of 0 bytes; 1 MiB + 1; 500 000 values in an extra key; `"vsx8": 3`; a missing key; 23 bytes; a byte of 256; a float; a preset slot of 65; a 20-character name; an extra key; a switch value of 9 | Loaded | `Er` for the first nine; name truncated to 12; extra key ignored; the switch is stored as 9 and read as 0 |
| AC-D4.2 | Edit-buffer names `BRASS 1`, an empty name, `___`, `con`; maps named `My Oxygen`, `a/b:c.d`, `???`, `nul` | Export patch; export map | `BRASS 1.vsx8`, `patch.vsx8`, `patch.vsx8`, `con_.vsx8`; `My Oxygen.vsx8midi`, `a_b_c_d.vsx8midi`, `MIDI map.vsx8midi`, `nul_.vsx8midi` |
| AC-D6.1 | Empty storage | Start | The R-D6 state, including the §4.3 and §4.5 defaults |
| AC-D7.1 | The default bank | Slots 1–8 play note 60 in WHOLE; presets A–H recalled | Peak > −60 dBFS for each; names and presets as §15.3 |

### 13.4 Plugin, UI, keyboard, licensing, build, performance

| ID | Given | When | Then |
| --- | --- | --- | --- |
| AC-PL1 | VST3 on macOS, Windows, Linux (xvfb); AU on macOS | pluginval at strictness 5 | Pass |
| AC-PL2 | Plugin | Parameters and programs enumerated; a slot renamed | 98 parameters with §4.8 IDs, types, order, names and strings (no `AudioParameterBool`); 64 programs named after the slots; the rename updates the program name |
| AC-PL3 | `getStateInformation` during playback → `setStateInformation` into a new instance; then `setCurrentProgram` with the panel half's current slot while EDITED | Compared | Identical state; every `render()` call under 50 % of its block's real-time duration (on CI's virtual macOS runner the worst load is reported, not asserted); the EDITED buffer is kept |
| AC-S1.1 | Every patch field at random values (seed 1) drawn from the values all three paths can express | Set via panel, CC and host (plugin-side native test with the real `AudioProcessor`), for the Upper half | Identical core state, one event per change |
| AC-S2.1 | A half Manual with WRITE armed; a pending digit; split learn; SPLIT with panel mode LOWER | Host automation of a patch parameter, a CC, a program change 5; then `f_key_mode` set to WHOLE by the host | Slots (before the program change), Manual, panel mode and the armed or pending states unchanged, EDITED; the program change loads slot 6 and leaves WRITE armed; WHOLE sets the panel mode to UPPER |
| AC-S3.1 | Plugin test host | A patch-preset recall | Each changed host parameter is notified once; within the next 2 s nothing more is notified or re-applied |
| AC-S3.2 | A UI showing a non-default state | Page reload / editor reopen | Every displayed value, the display and the LEDs equal the state before |
| AC-S3.3 | Web with mocked MIDI | CC74 64 injected | The VCF CUTOFF slider shows 5.1 within 100 ms |
| AC-S3.4 | Standalone with the audio device closed; the plugin test host not calling `processBlock`; web with the audio context forced to fail | A slot selected, a slider moved, WRITE completed; then, in the plugin, `setStateInformation` followed at once by `getStateInformation` | The display, slider and LEDs update within 100 ms and `ok` clears after 2 s; the returned state equals the one set; `render()` never runs on two threads at once |
| AC-K1.1 | Play on | Each mapped key | The R-K1 note, octave, velocity, hold pedal, lever or pad effect occurs; keys 4–8 do nothing |
| AC-K2.1 | Play on | Key repeat; octave change while held; blur; text focus; play toggled off; Ctrl+A; `isComposing`; Tab; Space; a play key while WRITE is armed | No repeat note-on; the original note is released; all released; all released; all released; no note; no note; focus moves; hold pedal (and Enter activates the focused control); WRITE stays armed |
| AC-K2.2 | The plugin build | First open | Play is off; M turns it on |
| AC-U1.1 | Sliders, knobs, VCO-2 RANGE, FINE TUNE, switches, selectors, lever | Drag 20 px, Ctrl-drag 20 px, wheel, Shift-wheel, typing 12 / abc; RANGE typed 7, dragged 10 px; FINE typed 10; switch position click; lever drag 30 px, release outside; a focused slider with Up, Shift+Up, End | +20, +5, +1, +10, clamp 255 / revert; RANGE byte 133 (+7 semitones), +2 positions; FINE byte 153 (+9.8 cents); the switch field; lever +0.5, back to 0; +1, +10, 255 |
| AC-U2.1 | — | Each R-U2 shortcut | Its action occurs and no note sounds |
| AC-U3.1 | The panel, the three overlays and learn mode | Tab from the first control to the last; axe-core; contrast script over `theme.css` | Every control receives focus once in R-U3 order with a visible ring; no missing names; in learn mode the R-U5 descriptions; R-U3 pairs ≥ 4.5:1 |
| AC-U4.1 | — | Shift+click SPLIT; Shift+click DUAL | Split learn starts; DUAL is selected as by a plain click |
| AC-U5.1 | Web, learn mode, `VSX-8 classic`, a MIDI input | CC 74 learned onto a slider, a rotary and a button by mouse; another control armed with Tab and Enter, given a CC, and cleared with Delete and Backspace; the CC sent again after each learn | Badge and status line show the CC, the armed control blinks, the control that had the CC is named and shows a dash; a first value of 127 on the rotary selects Step; the learned message itself does not act; afterwards the CC moves the control; a cleared control shows a dash; Learn closes the MIDI window, and Esc and the MIDI button return to it, with the new assignment listed |
| AC-U5.2 | Web, learn mode | On every control: wheel, press, 6 px of movement, release; double-click, Shift+click, arrow keys, Home, End, Enter, Space with keyboard play off, the R-U2 shortcuts; Space and a note key with play on, a MIDI note; Esc twice; the MIDI button; a preset loaded; a slider drag, the lever, the pad and a typed entry in progress at the start; no MIDI input | No patch, setting, slot, mode or overlay changes, and only the armed control does; the pedal and the notes act; Esc cancels, then leaves; the button leaves and cancels; loading ends the learn, not learn mode; each ends at once and arms nothing; the §5.6 text shows |
| AC-SC1 | Chromium on Linux | Screenshots at 50/100/200 % in WHOLE and SPLIT; at 100 % learn mode with a control armed, bank manager, settings, MIDI window | ≤ 0.1 % pixel difference from committed baselines (generated by the implementer) |
| AC-SC2 | Web | Before the gesture; served without COOP/COEP; `requestMIDIAccess` rejected | The start card shows; the isolation message shows; Settings shows "MIDI not available — use the computer keyboard." |
| AC-SC3 | `ui/dist` | Inspected | No png/jpg/gif/webp/bmp files and no `data:image/` raster URIs |
| AC-SC4 | Web, and the desktop page with a stand-in for the native side: the MIDI window | Save as… under a new name, a factory preset's and one in use; Save; Load with and without unsaved changes; Rename, also to a name in use; Delete, also of the active map's preset; Import… of a new map, one with a name in use (replace; another name), one with a factory preset's name, a malformed one; Export… of a preset and of the edited active map; each question and the file dialog cancelled; a mode changed; rows cleared down to the empty map; no storage; 95 assignments and 24-character names; Tab, Esc, a held Enter, a double-click on Clear and on a Save that opens a question, and a click outside | Each as §5.8 with its question and notice; cancelling changes nothing; the second click of a double-click presses nothing; "(edited)" and "(not saved)" as stated; the rows in panel order with a mode choice only for switches and rotaries; the active map still works and exports without storage; nothing leaves the window; the focus stays inside and returns to the MIDI button |
| AC-L1.1 | The repo | The licence check runs; then a test plants the GNU GPL title (joined at run time, R-L3) in a first-party file | Passes; fails |
| AC-L4.1 / L5.1 | Repo | `docs/LICENSES.md` inspected; grep `Roland`, `JUPITER`, `Jupiter-8`, `JP-8` (case-insensitive) in `ui/src`, `plugin/`, built metadata | Contains every R-L4 entry; no hits |
| AC-B1 | A clean checkout | The README commands run on macOS, Windows, Ubuntu, and the emcc build | All targets build and all tests pass |
| AC-B2 | `npm run web` | The page is opened (Chromium, WebKit), the start card dismissed, then a key pressed | Served on `http://localhost:5173` with COOP/COEP; analyser RMS > −60 dBFS; in Chromium a mocked Web MIDI note does the same |
| AC-N1.1 | §9.1 benchmarks | Run in CI | Native < 20 %, WASM < 60 % of real time; µs per 128-sample block reported in the CI log |

### 13.5 Traceability

| Rules / flows | Covered by |
| --- | --- |
| R-E1 – R-E16 | AC-E1.x – AC-E16.x (matching numbers) |
| R-A1 – R-A4 | AC-A1.1, A2.x, A3.x, A4.x |
| R-M1 – R-M5 | AC-M1.x, AC-M2.1, AC-M3.x, AC-D1.1 and AC-D1.2 (R-M3 in the state), AC-M4.1, AC-M5.x, AC-SC4 (R-M5) |
| R-P1 – R-P6 | AC-P1.1, P2.1, P3.x, P4.1 (R-P4, R-P5), P6.1 |
| R-S1 – R-S3 | AC-S1.1, AC-S2.1, AC-S3.1–S3.4, AC-PL3 |
| R-D1 – R-D6 | AC-D1.x, AC-F15.1 (R-D2, R-D5), AC-D3.1, AC-D4.x, AC-D6.1, AC-M5.1 (R-D3, R-D4) and AC-M5.2 (R-D2, R-D5) for the map presets |
| R-K1, R-K2 | AC-K1.1, AC-K2.x |
| R-U1, R-U1a, R-U2 – R-U5 | AC-U1.1 – U4.1, AC-U5.x |
| R-L1 – R-L5 | AC-L1.1 (R-L1 – R-L3), AC-L4.1, AC-L5.1 |
| F-1 – F-15 | AC-F1.1, P2.1 (F-2), F3.1, F4.x, F5.1, F6.x, F6.1 + F13.1 (F-7), F8.1, F9.1, A3.1 (F-10), F11.1 + A4.x, F12.1 + E3.4, F13.x, F14.1, F15.1 |
| §4.8, §5, §9.1–9.4, §15.1–15.3 | AC-PL1–PL3, AC-SC1–SC4 + AC-P3.x, AC-N1.1, AC-S3.4 (§9.4), AC-B1/B2, AC-D7.1 |

## 14. Implementer's latitude

These are yours to decide. Record every such choice in `DECISIONS.md`. Where a recommendation is given, you may follow it or replace it.

- **Filter solver.** Any zero-delay-feedback formulation that satisfies AC-E8.x. Recommended: TPT integrators with one Newton–Raphson iteration per sample on the feedback tanh (two at 2×, one at 4×), per-stage tanh evaluated with the previous-sample estimate; a rational tanh with ≤ 1e−4 error, shared by native and WASM.
- **Retuning D constants** under the precedence rule of the preface.
- **Band-limiting method** (polyBLEP, polyBLAMP, minBLEP, …) as long as AC-E5.3 and AC-E5.4 pass. How discontinuities are band-limited under audio-rate cross-modulation is yours; the goldens pin your result.
- **Own math functions** (`exp2`, `log2`, `sin`, `cos`, `tanh`): method and tables, as long as they are identical in native and WASM builds and the pitch criteria hold.
- **Skipping work for silent voices**, as long as VCO phases, LFOs and generators advance exactly as if rendered and AC-E15.3 holds.
- **Half-band decimator** design as long as stop-band ≥ 100 dB and AC-E1.1 holds.
- **Running without audio** (§9.4): how the wrapper detects that audio has stopped, which thread renders, and how the engine thread is handed over, as long as `render()` never runs on two threads at once, takes no lock, and AC-S3.4 holds.
- **Internal architecture beyond §9.4.**
  - Queues: sizes and overflow policy. Recommended: 4096 entries each; coalesce slider moves per parameter on the producer side; when the event queue is full, drop display events first and count drops.
  - Messages: `Command`/`Event`/`StateBlob` structures. Recommended: ≤ 32-byte PODs, with bulk payloads (banks, files) in preallocated slot pools.
  - Host state save. Recommended: a double-buffered snapshot published by the engine thread, which also serves the §9.4 State calls.
  - UI bridge. Recommended: desktop: JUCE `WebBrowserComponent` with `withNativeIntegrationEnabled`, a resource provider serving `ui/dist` from BinaryData, a native function `vsx8Command(json)` and a batched event `vsx8Events`; web: `AudioWorkletNode.port` with transferable typed arrays.
- **State blob field layout** (documented in `docs/STATE.md`).
- **Build system details:** Pamplejuce or your own CMake; CI structure within the branches, triggers and two phases of §15.1.
- **Repository layout.** Recommended:

  ```
  vsx8/
    SPEC.md  KICKOFF.md
    CMakeLists.txt            # options VSX8_BUILD_PLUGIN / VSX8_BUILD_WEB / VSX8_BUILD_TESTS
    core/include/vsx8/ core/jp/ (vco.cpp mix.cpp hpf.cpp vcf.cpp vca.cpp env.cpp lfo.cpp tune.cpp voice.cpp half.cpp constants.h)
    core/assign/ (pools.cpp assign.cpp arp.cpp hold.cpp) core/panel/ core/files/
    third_party/JUCE (submodule)
    tests/ (engine/ assign/ panel/ golden/)  plugin/  web/ (worklet.cpp, build.sh)
    ui/src/ (panel/ display/ bank/ settings/ bridge.ts keyboard.ts theme.css fonts/)
    banks/ (vsx8-default.vsx8bank, default/*.json)
    tools/ (make_default_bank.py, bench/, capture/)
    docs/  .github/workflows/
  ```
- **Order of work.** Recommended, with gates: 1 one voice without modulation (AC-E2, E4.1, E5.1, E5.4, E6–E10 green) → 2 key CV, computune, portamento, sync and cross-mod (AC-E3, E4.2–E4.4, E5.2–E5.3) → 3 halves, LFOs, output (AC-E11–E14) → 4 assignment, hold, arpeggio (AC-A) → 5 panel logic, files, state → 6 WASM goldens → 7 plugin (pluginval) → 8 UI → 9 web and performance.
- **Visual details** not fixed in §5 and §11: exact spacing inside boxes, cap and knob shapes, tick marks, waveform icons on the selectors, tooltip layout, hover styles, the placement of the wordmark and the three text buttons inside their box, the wording and placement of the status line and its help text in learn mode, and the arrangement of the lists, buttons and fields inside the overlays, and the wording of the MIDI window's questions.
- **The seven default-bank patches' programming** beyond the constraints of §15.3 (sound quality is not gated).
- **`tools/capture/`:** a script that renders the §15.4 measurement protocol as a MIDI file and a results template, so a hardware owner's recordings can be compared with the model using the same analysis code the tests use. Not a gate.

## 15. Delivery

### 15.1 How it is run

The README documents configure, build and test for desktop with CMake ≥ 3.25 (options `VSX8_BUILD_PLUGIN`, `VSX8_BUILD_WEB`, `VSX8_BUILD_TESTS`), the WASM build (`web/build.sh`) and `npm run web`.

**Branches.** `develop` is the integration branch. All work happens on short-lived branches cut from `develop`, and every pull request targets `develop`. A pull request into `develop` is opened only when the full local suite (§13, "Where criteria run") is green on its branch. `main` receives only release pull requests, opened once the full local suite is green on `develop` as a whole. Every pull request is squash-merged. A release is a pull request from `develop` into `main`; after it is merged, `develop` is cut again from the released commit, so the next release pull request does not conflict. Nothing is committed to `main` directly.

**CI** (GitHub Actions) runs at two points only. No workflow triggers on pushes to working branches or `develop`, or on pull requests into `develop`.

1. **Pull request into `main`** (`on: pull_request: branches: [main], types: [opened, reopened, synchronize]`, plus `workflow_dispatch` for a deliberate manual re-run). The matrix covers macOS (universal), Windows (MSVC), Ubuntu 24.04 (webkit2gtk-4.1) and wasm. It runs every §13 criterion, the licence check and the benchmarks, then builds the release packages: one archive per desktop platform with the Standalone app and that platform's plugin formats (§9.2), and one archive of the web build (`ui/dist` with `vsx8.wasm` and its loader). Signing and notarisation steps are present but skipped unless their secrets exist. The run fails if the tag `v` + `VERSION` (§9.3) already exists, so every release raises `VERSION`. Each push to the pull request re-runs the workflow, so fixes are batched into one push.
2. **Merge into `main`** (`on: push: branches: [main]`): the release job. It does not re-run the suite and does not rebuild. It takes the packages from the last successful run of the merged pull request, publishes them as a GitHub Release tagged `v` + `VERSION`, and smoke-tests the published Linux and web packages: the Standalone starts under xvfb and runs for 10 s without error, the VST3 passes pluginval at strictness 1, and the web build, served with COOP/COEP, gets past the start card (§5.7) in headless Chromium. If no such run exists or the tag already exists, the job fails without publishing.

Which criteria must pass locally and which in CI is set out at the start of §13.

### 15.2 Web (local hosting)

`web/build.sh` runs `emcc -O3 -msimd128 -sAUDIO_WORKLET -sWASM_WORKERS -sENVIRONMENT=web,worker,audioworklet` over `vsx8_core` plus `web/worklet.cpp`, producing `ui/public/vsx8.wasm` and its loader. `npm run web` starts the Vite dev server on `http://localhost:5173` with `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`, also for `vite preview`. Page states as §5.7.

### 15.3 Default bank

`banks/vsx8-default.vsx8bank` is generated by `tools/make_default_bank.py` from readable JSON in `banks/default/*.json`.

| Slot | Display | Content |
| --- | --- | --- |
| 1 | `11` | `INIT` (R-P6) |
| 2–8 | `12`–`18` | Seven original patches: `BRASS`, `STRINGS`, `PAD`, `BASS`, `SYNC LEAD` (sync on, ENV-1 to VCO-2 pitch), `XMOD BELL` (cross mod above 0), `SWEEP` |
| 9–64 | `21`–`88` | `INIT` |

| Preset | Key mode | Lower slot | Upper slot |
| --- | --- | --- | --- |
| A | WHOLE | 1 | 2 (`BRASS`) |
| B | WHOLE | 1 | 3 (`STRINGS`) |
| C | WHOLE | 1 | 4 (`PAD`) |
| D | SPLIT | 5 (`BASS`) | 2 (`BRASS`) |
| E | DUAL | 3 (`STRINGS`) | 4 (`PAD`) |
| F | SPLIT | 5 (`BASS`) | 6 (`SYNC LEAD`) |
| G | DUAL | 2 (`BRASS`) | 3 (`STRINGS`) |
| H | WHOLE | 1 | 1 (`INIT`) |

No Roland factory data is included (R-L2).

### 15.4 Human follow-ups (not agent acceptance)

Each row is a D constant or something CI cannot check. Measurements are made on a hardware unit after TUNE, with the panel set by hand, recorded from the Upper output at 96 kHz / 24-bit, and analysed with `tools/capture/analyze.py`.

| Item | Constant(s) | Measurement |
| --- | --- | --- |
| Control-stage knee | soft knee of R-E16, β = 0.1276 (g(0.5) of a hard knee at θ = 0.12) | VCO ENV MOD at slider 0.5, 1, 1.5, 2, 3, 5, 7, 10 with ENV-1 held at full (sustain 10), pitch read. One sweep fits every depth except VCO LFO MOD (R-E4), because they share one topology |
| VCO LFO MOD curve | depth = g^1.5 (D: owner's listening; the circuit is linear in g) | Peak cents of a square-LFO vibrato at VCO LFO MOD 1.0, 1.5, 2.0 and 3.0, with 5 and 10 as anchors |
| Resonance maximum and law; compensation | k = 3.8 × g(u); 0.23 | Noise sweeps at RES 0, 2.5, 5, 7.5, 10 in both slopes; fit k from the peak height and the 100 Hz gain |
| Cutoff end points and key-follow condition of the 442 Hz tuning point | 36.80 Hz, 8.966 octaves | Resonance-peak frequency at cutoff 0, 2, 4, 6, 8, 10 with key follow 0 and 10, middle C |
| VCF LFO, bender and pad depths | 3 octaves each | Peak frequency at the LFO extremes (square LFO), lever at both ends |
| HPF range and law | 8 Hz … 4 kHz, linear in g(u) | Noise sweeps at HPF 0, 2.5, 5, 7.5, 10 |
| Envelope end points, attack shape, key follow | 1 ms…6 s (SN para 20: ATTACK 10 = 6 s) and 1 ms…12 s (D, scaled with the attack); target 1.5; halves at the top key | ENV-2 through the VCA with a square at A/D/R 0, 2.5, 5, 7.5, 10; the same at the lowest and highest key with key follow on |
| LFO rate span | 9.8 octaves below 30 Hz | Period at rate 0…10 |
| LFO delay: span, onset threshold, fade shape | differential pair at balance (`kLfoDelayVr8Offset` = 0 V_T, D; `kLfoDelayExp` = 9.369 V_T, SCH), 12.5 octaves (0.68 ms at slider 0, 132 ms at 5); soft onset, knee at 0.12 of the delay time (R-E16) | Scope the vibrato onset and the time to full depth at delay 0, 5, 10 |
| LOW FREQ range | 2.04 Hz at 8′ | VCO-2 pulse at PWM 0 in LOW through cross mod; period at 16′, 8′, 4′, 2′ |
| Cross-mod law | g(u), anchored at +3 octaves for a held-high square at slider 5 (the polarity, from 0 V for saw and pulse, is SCH) | VCO-1 pitch with VCO-2 in LOW (pulse at PWM 0) at cross mod 2.5, 5, 7.5, 10: both pitches, against VCO-1's own |
| PWM in LFO and ENV-1 modes | square ↔ limit; signed envelope | Scope the pulse at PWM 10 in each mode |
| Waveform polarities; sine and triangle purity | R-E5 | Scope VCO-1 and VCO-2 with sync on |
| VCA LFO MOD full depth and polarity | level 0 at the LFO's negative peak at position 3 (`kTremDepthFull` = 1), negative half deeper (both D); relative depths 0.234, 0.532, 1 and offset 1.427 (SCH) | Level on both halves of a square LFO, and with the switch on before the delay has let the LFO in, at positions 1–3 |
| VCA envelope threshold | 0.06 | Level of a slow release against ENV-2 at TP7 |
| VCA LEVEL input network | knee near byte 2 (SCH); about 1 % (−40 dB) left at LEVEL 0 (D) | Level of a held square at VCA LEVEL 0, 0.5, 1, 2.5, 5 against 10 |
| Random LFO distribution | Gaussian, σ = 0.5, clipped at ±1 | Histogram of the random LFO through VCO LFO MOD (from S/N 202100 the source is pink noise with VCO-2 in LOW) |
| Source-mix law | the VCO LEVEL shaper of board OPH123A into two control stages (SCH); its diode constants (D); gains calculated, not measured | VCO-1 and VCO-2 levels at SOURCE MIX 0, 2.5, 5, 7.5, 10 |
| VCF LFO depth | 3 octaves ("50 % modulation" in calibration para 23 has no clear meaning) | Peak frequency at the LFO extremes with VCF LFO MOD at 10 |
| Bender range, pad rise time, portamento range | 1500 cents; audio taper 15 % at the centre (τ 7 ms…1.1 s); 2 ms…1.5 s | Lever at both ends with sensitivity 10; rise 0, 5 and 10; glide of two octaves at portamento 5 and 10 |
| VCO errors after tuning | S ± 0.1 %, O ± 10 cents, τh ± 0.3 µs, P ± 2 cents; S and the slope share of τh also act on the range term, which the tuning does not reach (preface correction 2) | Per-voice pitch at C0…C5 in 16′ and 2′, right after TUNE and 15 minutes later |
| Other voice deviations and LFO matching | R-E14 | Per-voice level, cutoff and envelope times; both LFO LEDs in WHOLE |
| Noise level and spectrum | RMS 0.167, white | Noise only, filter open |
| Output level reference | −24 dBFS per voice | Line level of one voice against an eight-voice unison |
| Assignment details | POLY 1 same-note reuse (FW 11A9: only when port C5 bit 7 is set, source not identified); UNISON group split (FW 1239, 13B6: three keys on 8 voices give 2 + 2 + 2, two voices silent); UNISON under Hold (D) | Scripted note patterns in test mode and normal mode |
| Arpeggio details | DOWN and U&D order, random selection, earlier steps' gates under Hold (FW 163E, not modelled), list handling, the restart of the voice turn at the highest voice (D) | Scripted patterns at rate 0 |
| Power-on TUNE mute, patch storage of assign mode | not reproduced / not stored | Observation |
| Panel colours and typeface | tokens in §11; decided button colours | Licensed photos, visual judgement |
| Real devices and browsers | — | Safari, Web MIDI devices, audio devices in the standalone, Firefox (CI has none) |
| Signed / notarised installers | — | Apple Developer ID / Windows signing credentials |
| Public web hosting | — | A host that sets COOP/COEP |
| Trade-dress and name check | `VSX-8`, `com.marcofunk.vsx8`, four-character codes, panel likeness | Legal review before public release; replace the bundle ID with an owned reverse domain |
| POLY 2 chord-settle window | kPoly2SettleSec = 8 ms | Logic probe on two gate lines while a chord is pressed: the firmware reassigns for 8 keyboard scans; the window is 8 × the scan period |

### 15.5 Sources

- **Roland documents:** JP-8 Service Notes, Second Edition, December 1982 (specifications; module, module-controller, interface and panel board schematics; adjustment procedures 1–26; Part 2 change information for the 14-bit version, including the computune description); Jupiter-8 Owner's Manual (operation pages 9–23, Figure 1, specifications). Both read from scans supplied by the project owner. The separate "Circuit Description" booklet is not available. Jupiter-8 firmware v3.2 (ROMs A, B, C) and 3.4D (ROM D), read from a disassembly; see docs/fw-review-2026-12-06.md. The VCO LEVEL shaper of SOURCE MIX, calculated from the schematics; see docs/source-mix-review-2026-12-21.md.
- **Project notes:** `Jupiter-8 research notes.md` (block-by-block transcription with provenance; corrected by the preface of this spec); `Juno-60 and 106 research notes.md` and `VJN6-SPEC.md` for the IR3109 and IR3R01 models that carry over.
- **Secondary:** Electric Druid, "Roland filter designs with the IR3109" (the Jupiter-8 filter takes its outputs from stages 2 and 4); AS3109 datasheet (converter law); AMSynths AM8109 description (the original filter did not self-oscillate); Roland Jupiter-8 technical specifications (support.roland.com); Roland JUPITER-08 reference manual (VCO-2 range −12…+24 semitones); Cherry Audio Mercury-8 manual (retrofit system-exclusive files exist in two vendor formats whose layouts are not published; patches hold voice parameters only).
- **Toolchain and licences:** JUCE 9 EULA and CMake API; VST3 SDK (MIT); Pamplejuce; pluginval; Emscripten Wasm Audio Worklets; MDN `KeyboardEvent.code`.
