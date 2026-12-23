# Changelog

What each VSX-8 release (called VJP8 up to 0.2.1) offers and what changed from one release to the next. Every release is a pull request from `develop` into `main`, a `v<version>` tag and a GitHub release with the desktop and web packages. `REPORT.md` has the details of every step, and `DECISIONS.md` gives the reasons (the D-numbers below).

## 0.3.0 (unreleased)

Spec v1.11.

### Added

- **MIDI learn on the panel.** Press **MIDI**, then **Learn**: every control shows its CC. Click a control, or press Enter on it, then move a control on your MIDI device. Delete clears an assignment; Esc or MIDI returns to the MIDI window. Nothing else on the panel reacts meanwhile, but notes still play. (#226, D-139)
- **The MIDI window,** opened by the MIDI button: a list of all assignments, in which you can change a mode or clear a CC, and your map presets with Load, Save, Save as…, Rename, Delete, Import… and Export…. It asks before anything is lost. A `.vsx8midi` file dropped on VSX-8 is imported there. (#227, D-140)
- **Every panel control can follow a MIDI CC,** 95 in all: sliders, knobs, switches, buttons, the bender and the pad. A CC on a switch can also step through its positions, one per press, and a CC on a button acts like a click. The default assignments are unchanged. (#224, D-137)
- **CC assignments can be saved as presets,** shared by all instances (web: all tabs) and exchanged as `.vsx8midi` files. (#225, D-138)

### Changed

- **MIDI CC assignments are saved with the project.** They are now a controller map in the saved state of the plugin, the standalone and the web page. The map starts as the known CC table, now called `VSX-8 classic`, and older projects load with it. (#223, D-136)
- **New state format, version 3.** States of 0.2.x and 0.1.x still load. A 0.2.x release that opens a state saved by 0.3.0 reads its sounds and performance settings, but not its other settings or the controller map. (#223, D-136)

### Fixed

- **Desktop: a patch or bank file dropped on the window** did nothing but open the bank manager; it now loads, as on the web page. (#227, D-140)
- **A click outside an open window of the panel** (bank manager, Settings) closes it and returns the keyboard focus to where it was, as Esc does. (#227, D-140)
- **PATCH PRESET H** reacts to clicks on the right edge of its button too. (#226, D-139)
- **A damaged file of very many small values** no longer freezes the web page; it is refused like any other malformed file. (#225, D-138)

## 0.2.4 (December 23, 2026)

**SOURCE MIX like the original.** Mixing both oscillators no longer costs loudness. Spec v1.10.

### Changed

- **SOURCE MIX no longer drops in the middle:** both oscillators at 5.0 now play at 68 % each instead of 43 %, as the original's circuit does, so mixing two detuned oscillators keeps the loudness of one. Sounds with the knob away from its ends get up to about 4 to 5 dB louder and drive the filter a little harder. (D-132)
- **Default bank:** PAD, BASS and XMOD BELL keep their balance between the two oscillators under the new SOURCE MIX. Your own sounds are not converted: where the knob is off-centre, the quieter oscillator comes out a little stronger than before. (D-133)

### Golden renders

16 of the 18 golden hashes changed: every render except INIT's two, which play VCO-1 alone. BRASS, STRINGS, PAD, BASS, XMOD BELL, SWEEP and the two preset renders follow the new SOURCE MIX, and PAD, BASS and XMOD BELL also their moved knob. SYNC LEAD plays VCO-2 alone and keeps its level; its two hashes changed through the settling after the patch change and a trace of VCO-1 at the knob's end stop (about −213 dB), a difference below −100 dBFS.

## 0.2.3 (December 22, 2026)

**The arpeggio under HOLD.** One change to how the arpeggio holds its notes in UNISON and SOLO, and a cleanup of the spec, the tests and the documents. Spec v1.9.

### Changed

- **Arpeggio with HOLD in UNISON and SOLO:** the held pattern now follows the same rules as held notes without the arpeggio. When the pattern is full (8 notes in WHOLE, 4 in SPLIT and DUAL), a key you press takes the place of the note whose key you lifted first; before, it stayed silent until all the other keys were up or HOLD ended. Pressing a key of the pattern again, while another one is down, keeps its place; before, the note was added a second time. POLY 1 and POLY 2 are unchanged. (#183, D-130)

### Development

- The plugin tests also run with Catch2's `-s` option (show passing checks); three of them failed with it. (#190)
- New tests: the arpeggio starts again at the highest voice after it is turned on, after its last note goes and after a mode change (#185, D-128), and SOLO's velocity on the Lower half in SPLIT (#189).

### Documentation

- Spec v1.9: the arpeggio's rules for UNISON and SOLO under HOLD are written out. The restart of its voice turn is listed as our own decision, still to be checked on the original instrument, and so is how UNISON shares its voices between three keys, as read from the firmware. (#183 to #186, D-128 to D-130)
- The firmware is named as a source of engine constants everywhere the others are, and outdated references are corrected. (#187, #188)
- The README and the licence list say what the UI unit tests cover, and the README lists the review documents. (D-131)

### Golden renders

No golden hash changed: no golden render uses the arpeggio with HOLD.

## 0.2.2 (December 21, 2026)

**VSX-8.** The synth's new name and a front panel modelled on the original instrument. The sound is unchanged. Spec v1.8.

### Changed

- **New name: VSX-8.** The synth is now called VSX-8 everywhere: the plugin, the standalone app, the web page, the files and the release packages. Your DAW lists VSX-8 as a new plugin, so projects saved with VJP8 do not find it; insert VSX-8 and load your sounds again. Patches and banks are now `.vsx8` and `.vsx8bank`; old `.vjp8` and `.vjp8bank` files still open. The standalone saves into a new `VSX-8` folder and takes over VJP8's saved state on its first start, as does the web page; pick your audio and MIDI devices once more in the standalone. (D-124)
- **A front panel that looks like the original instrument:** orange section headers with guide lines down to each control, thin rules between the sections instead of boxes, a vent grille and the `VSX-8` wordmark in the top strip, black slider caps, knurled knobs, LEDs inside the buttons, metal end cheeks and button colours taken from a photo of the original panel. Every control stays where it was. (D-125)

### Fixed

- **Slider and knob moves reach the engine without waiting for the screen:** in Safari a move could wait 100 ms or more for the next frame while the new panel was being drawn. (D-126)

### Development

- The Linux screenshots of AC-SC1 are taken in the `vsx8-u24` image, the same image the Linux gate runs in. (#207)

### Golden renders

No golden hash changed: the rename and the panel do not touch the engine.

## 0.2.1 (December 10, 2026)

**Open points of the firmware pass.** Fixes and clarifications left over from 0.2.0. Spec v1.7 (tracking issue #158).

### Changed

- **SOLO is low-note priority again:** a lower key takes over at once and a higher key does nothing, legato both ways, as on the original instrument. 0.2.0 kept the sounding key instead, from a misreading of the firmware. (#178, D-120)
- **UNISON with HOLD:** when every voice already has its own key (8 keys in WHOLE, 4 in SPLIT and DUAL), a key you press takes the group of the held key you lifted first, as POLY takes a held voice. In 0.2.0 it stayed silent until every key was up. (#176, D-118)

### Fixed

- **UNISON with HOLD:** pressing a held key again, while another key is down, retriggers that key's own voices. In 0.2.0 it added the key a second time and silenced two voices. (#177, D-119)
- **Standalone:** a change made in the first moments after start is now saved; it could count as already saved before. (#180, D-121)

### Development

- CI's macOS job reports the AC-PL3 render load instead of failing on it: the virtual runner inflates CPU time 3 to 14 times. Every other machine still asserts it. (#180, D-122, #142)

### Documentation

- Spec v1.7: texts from the firmware pass that no longer matched 0.2.0 are corrected. (#172, D-114)
- Spec v1.7: values read from the firmware (FW) rank with the service notes and the manual, and an observation on the original instrument ranks above a firmware reading. (#173, D-115)
- Spec v1.7: the VCO range is recorded as a separate analog term, a deliberate simplification of the firmware's key CV (at most ±2 cents at 2′ with the default voice variation). (#174, D-116)
- The user guide explains how the arpeggio orders its notes after a change of assign mode. (#181)

### Golden renders

No golden hash changed: no golden render uses Hold or SOLO.

## 0.2.0 (December 9, 2026)

**The firmware pass.** Voice assignment, the arpeggio and VCO-2 RANGE now behave as the original instrument's v3.2 firmware has them (review: `docs/fw-review-2026-12-06.md`). Patches keep their sound; what changes is how keys get voices and how the arpeggio plays. Spec v1.6 (tracking issue #82, pull requests #145 to #156).

### Changed: voice assignment

- **Keys beyond the polyphony wait.** In POLY 1, POLY 2 and UNISON, a key that finds no free voice waits and sounds as soon as a voice frees, lowest waiting key first. In 0.1.x such a key was dropped. (#146, D-102)
- **POLY 1** gives a new key the voice whose key went up longest ago; voices never used come first. (#147, D-103)
- **POLY 2** always takes the highest-numbered voice whose key is up. Other voices are no longer damped: their release runs its natural course. Keys pressed within 8 ms of each other settle into pitch order across the voices. (#148, D-104)
- **SOLO** no longer uses low-note priority: the sounding key keeps the voice, and a key pressed meanwhile does not take over. When the sounding key goes up, the lowest key still held takes the voice, with a pitch change and no new attack. (#149, D-105)
- **UNISON** splits the voices into groups of 1, 2, 4 or 8, one group per key. A three-key chord on eight voices now plays 2 + 2 + 2 with two voices silent (it was 3 + 3 + 2). A key going up silences its group. (#150, D-106)

### Changed: arpeggio

- **The note list comes from the voice slots:** up to 8 notes in WHOLE and 4 in SPLIT and DUAL (0.1.x took up to 8 everywhere). Further keys wait for a slot. A chord enters in pitch order, and under HOLD a new key replaces one held note at a time. (#151, D-107)
- **Each step plays the next voice in turn**, from the highest down. The gate lasts the whole step (it was 50 %). (#152, D-108)
- **No octave-transposed note above MIDI 96:** UP starts over, UP & DOWN turns back without repeating the top note, DOWN skips the note, and RANDOM draws again. Notes in their own octave always play; the old clamp at note 108 is gone. (#153, D-109)
- **The internal clock runs freely.** The first step of a new pattern waits for the clock's next tick instead of restarting the clock. (#154, D-110)

### Changed: VCO-2 RANGE, files and saved state

- **VCO-2 RANGE** maps through the firmware's table (37 snap positions); typing 7 now gives byte 133. (#155, D-111)
- **New file and state format, version 2.** `.vjp8` and `.vjp8bank` files are written as `"vjp8": 2`, and the plugin's saved state is version 2. Version-1 files and state still load: their VCO-2 RANGE byte is migrated so that every patch keeps its pitch. **0.1.x releases cannot open files saved by 0.2.0.** (#155, D-111)
- Default bank: XMOD BELL's stored VCO-2 RANGE byte moves from 206 to 207, the same pitch. (#155)

### Documentation

- Spec v1.6: the firmware review filed, a new provenance tag FW for values taken from the firmware, the key-CV span corrected. (#145, D-101)
- The user guide describes the new assign modes, HOLD, the arpeggio and VCO-2 RANGE. (#156)

### Golden renders

All eight UNISON golden hashes changed (the new 2 + 2 + 2 voicing, #150). The POLY 1 and preset renders are bit-identical to 0.1.2.

## 0.1.2 (December 7, 2026)

**The performance pass.** The engine needs about 40 % less time per audio block, and every output sample is bit-identical to 0.1.1. Nothing else changes: files, saved state, host parameters, MIDI and the UI are as before. Tracking issue #119.

### Changed

- **Faster engine, same sound.** On the Linux development machine the benchmark (8 voices in UNISON, 2× oversampling, 48 kHz) fell from 23.9 % to 14.2 % of real time natively and from 25.1 % to 15.0 % on the web build. The golden renders did not change. How:
  - control-stage constants are computed once (#126, D-090), and law values that depend only on a half once per half instead of once per voice (#127, D-091);
  - the per-sample work runs two voices or two oscillators at once in 128-bit SIMD (SSE2, NEON, WebAssembly SIMD128, or plain doubles elsewhere), with the same operations in the same order as before. This covers the VCF Newton step (#136), the VCF stages (#137), both VCO frequencies (#138) and the VCF cutoff (#139) (D-094 to D-098).

### Development

- A profiling script, `tools/bench/profile.sh`, and its findings in `docs/perf-profile.md`. (#125, #128)
- `main` is the default branch again; pull requests go to `develop`. (#118, D-088)
- CI's release-tag check runs only on pull requests into `main`. (#133, D-093)

## 0.1.1 (December 7, 2026)

**Slider laws corrected against the service notes and the service manual.** Most sliders now act through the original circuit's control laws instead of a straight line, so the same slider positions sound different. The default bank was re-voiced to keep its sound. Files, saved state, host parameters, MIDI and the UI do not change: a patch keeps its slider positions. Spec v1.3 to v1.5 (tracking issues #16 and #68).

### Changed: how the sliders act

- **The control law.** Almost every depth and level slider runs through a loaded panel pot and then a control stage with a soft knee (R-E16), instead of acting on its value directly. This covers VCO LFO MOD and ENV MOD, cross mod, pulse-width mod, SOURCE MIX, HPF, the VCF depths, resonance and VCA LEVEL. (D-043 to D-055, D-077)
- **LFO:** the rate reaches 30 Hz at slider 10 over 9.8 octaves. Rate changes are smoothed over 0.25 ms (150 ms in 0.1.0). The delay comes from the original's converter: 0.68 ms at slider 0, 132 ms at 5 and 4 s at 10, with the fade-in along the delay. RANDOM takes Gaussian rather than uniform values. (D-056 to D-059, D-070, D-074)
- **Envelopes:** times follow the panel pot's curve. ATTACK reaches 6 s, DECAY and RELEASE 12 s. Time changes are no longer smoothed. (D-046, D-071, D-073)
- **VCA:** LFO MOD is a full-wave tremolo with an offset. The VCA shuts below 6 % of ENV-2. LEVEL runs through its biased input network, leaving about −40 dB at slider 0. (D-060, D-061, D-075, D-078)
- **VCF:** the resonance law comes from the control stage (it was k = 3.8 r^1.5), and KEY FOLLOW tracks 1:1 at slider 7.5. (D-079)
- **VCOs:** cross mod gives 3 octaves at slider 5 and takes VCO-2's level from 0 V, so saw and pulse modulate upward only. VCO LFO MOD depth follows g^1.5, a deliberately shallower vibrato than the circuit gives. (D-076, D-080)
- **Pad:** the LFO pad's rise is an RC charge. (D-062)
- **Default bank** re-voiced twice, once per pass, so the seven patches sound as in 0.1.0. The exception is the deliberately shallower vibrato. (D-063, D-081)

### Licence and documentation

- VJP8's own code is released under the MIT licence (`LICENSE`, also in every package). Third-party components keep their own licences. (#115, D-086)
- The user guide and the hardware capture protocol give the new values.

### Development

- Development on Linux in an Ubuntu 24.04 image, as well as on macOS. (#95, D-069)
- A local gate, `tools/gate.sh`, runs the whole suite in about 10 minutes. (#98, D-072)
- Squash merges for every pull request. (D-087)

## 0.1.0 (December 5, 2026)

**The first release:** an eight-voice virtual-analog synthesizer modelled on a classic eight-voice polysynth of the early 1980s. It runs as a web page, a standalone app and a plugin, built from one C++ core and one panel UI. Spec v1.3.

### Sound engine

- Two halves (Upper and Lower) of four voices each. Each half has its own LFO, noise source and edit buffer.
- **Key modes:** WHOLE (one sound on all eight voices), SPLIT (two sounds side by side, with a split point to learn) and DUAL (two sounds layered).
- **Per voice:** two VCOs with band-limited waveforms, sync and cross mod; source mix; HPF; a four-pole low-pass VCF with resonance and −12 / −24 dB outputs; VCA; two envelopes. Oversampling is 2× or 4×.
- LFO with delay, the LFO pad, bender, portamento, voice variation and Computune tuning.
- **Assign modes** POLY 1, POLY 2, UNISON and SOLO, plus HOLD and a hold pedal.
- **Arpeggio:** UP, DOWN, UP & DOWN and RANDOM over 1 to 4 octaves, on an internal clock or MIDI clock.
- MIDI input for notes, controllers, program changes and clock.
- The native and web builds produce bit-identical output.

### Patches and banks

- 64 patch memories (11 to 88), 8 patch presets A to H, WRITE and memory protect.
- A bank manager, `.vjp8` patch files and `.vjp8bank` bank files, and a default bank of seven patches.
- The display and its messages, and a TUNE function.

### Formats

- **Plugin:** VST3 and AU on macOS, VST3 on Windows and Linux. It has 98 host parameters and 64 programs.
- **Standalone app** with its own saved state and bank.
- **Web page** running the core in WebAssembly in an audio worklet, with Web MIDI and browser storage.

### Panel UI

- The full front panel, tooltips showing each control's value, and typed value entry.
- Playing from the computer keyboard, keyboard shortcuts, and accessible overlays and focus order.
- A user guide, `docs/USER_GUIDE.md`.
