# VJP8 build plan

Vertical slices in the order recommended by SPEC §14, each on its own branch cut from `develop`, each merged by a pull request into `develop` after the full local suite is green and `spec-reviewer` has passed it. The build environment is macOS arm64, so by SPEC §13 ("Where criteria run") the macOS criteria (macOS build, AU, AU pluginval) are local here and the Linux-only ones (Ubuntu build, VST3 under xvfb, Linux goldens) are CI-only (DECISIONS.md D-001).

## Slice 0 — scaffold (`slice/0-scaffold`)

- CMake ≥ 3.25 project with `VJP8_BUILD_PLUGIN`, `VJP8_BUILD_WEB`, `VJP8_BUILD_TESTS`; `vjp8_core` static library (C++17, `-ffp-contract=off`, no fast-math).
- `third_party/JUCE` submodule (9.0.6, unmodified); Catch2 v3 amalgamated in `third_party/catch2` (BSL-1.0).
- `core/jp/constants.h` (every D constant, tagged), own math functions (`core/jp/mathfn.h`), WASM test runner (`tools/wasm_tests.sh`).
- Licence check `tools/licence_check.py` and its test; `docs/LICENSES.md`; the two CI workflows of §15.1.
- IDs: R-L1, R-L2, R-L3, R-L4, §15.1, §9.4 (determinism flags); AC-L1.1, AC-L4.1 (LICENSES part).

## Slice 1 — one voice (`slice/1-voice`)

- Instrument skeleton with the §9.4 public API, two halves of four voices, control steps, CV smoothing, oversampling 2×/4× with half-band decimators, VCO waveforms with band-limiting, noise, mixer, DC blocker, HPF, VCF (ZDF, Vsat/Vfb tanh, AC-coupled feedback, −12/−24 outputs), VCA, envelopes, output stage basics; test-build interface (§9.4 Test builds).
- IDs: R-E1, R-E2, R-E4 (basic pitch), R-E5 (waveforms, band-limiting), R-E6, R-E7, R-E8, R-E9, R-E10, R-E15 (basics).
- ACs: AC-E1.1, AC-E1.2, AC-E2.1, AC-E2.2, AC-E4.1, AC-E5.1, AC-E5.4, AC-E6.1, AC-E7.1, AC-E8.1, AC-E8.2, AC-E8.3, AC-E8.4, AC-E9.1, AC-E10.1, AC-E10.2, AC-E10.3, AC-E10.4.

## Slice 2 — key CV, computune, portamento, sync, cross-mod (`slice/2-keycv`)

- Per-VCO (W, T) lines, DAC quantisation 14/12 bit, computune passes, post-tune offsets, portamento lags, full R-E4 modulation, sync, cross-mod, PWM modes, LOW FREQ.
- IDs: R-E3, R-E4, R-E5 (sync, cross-mod, PWM).
- ACs: AC-E3.1, AC-E3.2, AC-E3.3, AC-E3.4 (engine part), AC-E3.5, AC-E4.2, AC-E4.3, AC-E4.4, AC-E5.2, AC-E5.3.

## Slice 3 — performance: halves, LFOs, bender/pad, output, variation, assignment, arpeggio, MIDI (`slice/3-perf`)

Slices 3 and 4 of the first plan are one slice: most LFO-delay, pad, block-size and real-time criteria need the note path.

- Per-half LFO with delay and its triggers, random generator, pad and lever with their sources, output stage (balance, routing, master volume, clip, mono), voice variation (R-E14 generators and draw order), subnormal guard; pools per key mode, POLY 1/POLY 2/UNISON/SOLO, stale keys, Hold and the hold pedal, arpeggio (INT and EXT clock); MIDI receive (channel, omni, CC table, program change, pitch bend), running status, sysex skipping; slot selection and patch-preset recall used by program changes.
- IDs: R-E11, R-E12, R-E13, R-E14, R-E15 (subnormals), R-E1 (oversampling change), R-A1, R-A2, R-A3, R-A4, R-M1, R-M2, F-8 (steps 1, 2, 4), F-10, F-11 (engine part), F-14 (core).
- ACs: AC-E11.1, AC-E11.2, AC-E11.3, AC-E12.1, AC-E13.1, AC-E13.2, AC-E14.1, AC-E15.1, AC-E1.4 (core part), AC-E9.1 (velocity part, through note-ons), AC-E9.4 (through the assigner and the LFO delay), AC-A1.1, AC-A2.1, AC-A2.2, AC-A2.3, AC-A2.4, AC-A3.1, AC-A4.1, AC-A4.2, AC-A4.3, AC-M1.1, AC-M1.2, AC-M1.3, AC-M2.1.

## Slice 4 — panel logic, files, state, default bank, goldens (`slice/4-panel`)

- Bank, edit buffers, EDITED/Manual, display and LED model with timers and blinking, display messages, WRITE, slot selection, patch presets, split learn, TUNE, memory protect, names (NFC normalisation), `.vjp8`/`.vjp8bank` reading and canonical writing, state blob with CRC32, default bank generator, AC-E1.3 goldens.
- IDs: R-P1, R-P2, R-P3, R-P6, R-S1, R-S2, R-D1, R-D3, R-D4, R-D6, F-2 … F-9, F-11, F-12, F-13 (core), F-14, §4.1–§4.7, §5.3, §5.4, §15.3.
- ACs: AC-P2.1, AC-P3.1, AC-P3.2 (core), AC-P6.1, AC-F3.1, AC-F4.1, AC-F4.2, AC-F5.1, AC-F6.1, AC-F6.2, AC-F8.1, AC-F9.1, AC-F11.1, AC-F12.1, AC-E3.4, AC-F14.1, AC-D1.1, AC-D1.2, AC-D3.1, AC-D4.1 (the reader; the `Er` of the real load path is tested with the bridge in slice 5), AC-D4.2, AC-D6.1, AC-D7.1, AC-E1.3, AC-E15.2, AC-E15.3 (they need notes, commands and key-mode changes).

## Slice 5 — UI and web (`slice/5-ui`)

The UI comes before the plugin because the plugin editor embeds the UI bundle.


- Value formatting (R-P4) and the UI bridge in the core, Svelte 5 + TypeScript front panel (§5.1–§5.7, §11), bank manager, settings, tooltips and typed entry, computer keyboard map, shortcuts, accessibility, bridge for desktop and web; Emscripten build (`web/build.sh`, Wasm Audio Worklet), no-audio fallback in the page, IndexedDB persistence, Web MIDI with test double, analyser tap in test builds; Vitest and Playwright suites.
- IDs: §5, §11, R-P1, R-P4, R-P5, R-K1, R-K2, R-U1, R-U1a, R-U2, R-U3, R-U4, R-D5, F-1 (web), F-13 (UI), F-15 (web), §9.5, §15.2.
- ACs: AC-P1.1, AC-P3.2, AC-P4.1 (panel and tooltips; the host strings, from the same function, are checked in slice 6), AC-S3.2, AC-S3.3, AC-S3.4 (web), AC-K1.1, AC-K2.1, AC-K2.2 (the web keyboard map: play off until M, in Vitest; the plugin's first open is checked in slice 6), AC-U1.1, AC-U2.1, AC-U3.1, AC-U4.1, AC-SC1, AC-SC2, AC-SC3, AC-B2, AC-F1.1 (web), AC-F15.1 (web), AC-F13.1, AC-D4.1 (the Er of the real load path), and end-to-end runs of the F-flows (AC-F3.1 … AC-F14.1) through the real UI.

## Slice 6 — plugin and standalone (`slice/6-plugin`)

- JUCE `AudioProcessor` with the 98 host parameters and 64 programs, host round trip, state calls, engine-thread handover when no audio runs, standalone state files, `WebBrowserComponent` editor with the WebView fallback label, latency reporting, the desktop UI bridge; Playwright-level UI criteria already pass on the web build, the editor shows the same bundle.
- IDs: §4.8, §9.3, §9.4 (threading, no audio running, state calls), R-S3, R-D2, F-1 (standalone, plugin), F-15 (standalone, plugin), §5.7 (desktop fallback).
- IDs also: R-L5 (`plugin/` and the built metadata).
- ACs: AC-PL1 (VST3 + AU on macOS locally), AC-PL2, AC-PL3, AC-S1.1, AC-S2.1, AC-S3.1, AC-S3.4 (standalone, plugin), AC-E1.4 (plugin part), AC-F1.1 (standalone), AC-F15.1 (standalone), AC-P4.1 (host strings), AC-K2.2 (plugin part: first open of the plugin build, play off, M turns it on), AC-L5.1.

## Slice 7 — benchmarks, capture tool, release readiness (`slice/7-bench`)

- `tools/bench` native and WASM, `tools/capture`, README commands verified from a clean checkout, full local run.
- IDs: §9.1, §14 (`tools/capture/`), §15.1, AC-N1.1 (numbers reported locally, threshold in CI), AC-B1.

## Then

- Step 5 of KICKOFF.md: full suite, benchmarks, every §6 flow exercised by hand in the standalone and the web page.
- Step 6: one pull request `develop` → `main`, CI rounds batched on a fix branch, never merged by the build.
