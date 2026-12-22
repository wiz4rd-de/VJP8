# VJP8 build report

**Update (2026-12-22, 0.2.4):** 0.2.3 is released as `v0.2.3` (release pull request #220). `develop` holds the source-mix series and is ready for 0.2.4; see the section "0.2.4: source mix" at the end. The release pull request from `develop` into `main` waits for the owner's go (D-100). The reports below are kept as written.

**Update (2026-12-22, 0.2.3):** 0.2.2 is released as `v0.2.2` (release pull request #211). 0.2.3 holds milestone 0.2.3; see the section "0.2.3: the arpeggio under Hold, and cleanup" at the end. The reports below are kept as written.

**Update (2026-12-21, 0.2.2):** 0.2.1 is released as `v0.2.1` (release pull request #192). 0.2.2 is the VSX-8 release, as `develop` holds it; see the section "0.2.2: VSX-8" at the end. The reports below are kept as written.

**Update (2026-12-09, 0.2.1):** 0.2.0 is released as `v0.2.0` (release pull request #160). With this pull request merged, `develop` is ready for 0.2.1; see the section "0.2.1: open points of the firmware pass" at the end. The release pull request from `develop` into `main` waits for the owner's go (D-100). The reports below are kept as written.

**Status (2026-12-05, `develop` at 387ae8e plus this report):** every slice is merged into `develop`, the full local suite passes, step 5 (manual testing) is complete, and pull request #11 (`develop` → `main`, "VJP8 0.1.0") is open and unmerged. Its CI run 47503861755 passed every job on macOS, Windows, Ubuntu and WASM, so every CI-only criterion below passed in CI. No criterion is reported as passed unless it ran.

## 1. What was built

- **`vjp8_core`** is a C++17 static library with no JUCE dependency. It contains:
  - The sound engine: two halves of four voices, each half with its own LFO, noise source and edit buffer.
  - Per voice: two VCOs with polyBLEP/BLAMP band-limiting, sync and cross-mod, then mixer, HPF, a 4-stage ZDF VCF with AC-coupled resonance and −12/−24 dB outputs, VCA and two envelopes. Oversampling is 2× or 4× with half-band decimators.
  - Computune, voice variation, portamento, the LFO delay, pad and bender, and the output stage.
  - Voice assignment (POLY 1/2, UNISON, SOLO, Hold, arpeggio INT/EXT) and MIDI receive.
  - Panel logic: display, LEDs, WRITE, presets, split learn, TUNE and messages.
  - The bank and NFC-normalised names, the `.vjp8` and `.vjp8bank` readers and their canonical writer, a state blob with CRC32, and the default bank.
  - Own deterministic math functions, so builds are bit-identical across native and WASM.
- **Plugin and standalone (JUCE 9.0.6):**
  - VST3 and AU on macOS; VST3 on Windows and Linux.
  - 98 host parameters and 64 programs.
  - Any-thread state calls, and an engine thread that keeps the panel running when no audio runs.
  - The standalone keeps its own `state.bin` and `bank.vjp8bank`.
  - The editor is a `WebBrowserComponent` serving the embedded UI bundle. The §5.7 fallback label shows when no web view is available.
- **UI** (Svelte 5 + TypeScript, one bundle for all builds): the front panel, bank manager, Settings, tooltips and typed entry, the computer-keyboard map, shortcuts, and accessibility (modal overlays, focus order, contrast).
- **Web:** the core runs under Emscripten in a Wasm Audio Worklet, with a main-thread fallback when no audio runs. The page has a start card, IndexedDB persistence and Web MIDI (with the §10 test double).
- **Tools:**
  - Native and WASM benchmarks.
  - `tools/capture` for the hardware comparison of §15.4.
  - The licence and branding checks.
  - Packaging and smoke scripts.
  - The two CI workflows of §15.1, with the exact triggers given there.

## 2. How to run

README.md has the full commands. These are the same lines `ci.yml` runs (AC-B1):

```sh
git clone --recurse-submodules https://github.com/wiz4rd-de/VJP8.git && cd VJP8
npm ci --prefix ui && npm run build --prefix ui
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVJP8_BUILD_PLUGIN=ON -DVJP8_BUILD_TESTS=ON
cmake --build build --config Release --parallel 4
tools/ci/run_with_display.sh ctest --test-dir build -C Release --output-on-failure
tools/ci/run_with_display.sh tools/pluginval.sh build VST3   # and: tools/pluginval.sh build AU (macOS)
tools/wasm_tests.sh                                          # Catch2 suite under emcc/Node
web/build.sh && npm run build --prefix ui && npm run web     # web page on http://localhost:5173
npm test --prefix ui; npm run check --prefix ui; tools/ci/run_with_display.sh npm run e2e --prefix ui
tools/bench/run_native.sh build; tools/bench/run_wasm.sh     # add --enforce for the CI limits
```

After the build, the bundles are in `build/plugin/VJP8_artefacts/Release/` (`Standalone/`, `VST3/`, `AU/`).

## 3. Test results (local, macOS arm64)

The full local suite ran from a fresh clone of `develop` at f7cea02 using the README commands; logs are in `scratchpad/logs/`. After that, PRs #9 and #10 changed only the UI, plugin, README and scripts. `core/` is unchanged since f7cea02. Each of those PRs ran the affected suites on its branch before merging.

| Suite | Result |
| --- | --- |
| Core, Catch2 native (`ctest core`) | 91/91 test cases (100 %), f7cea02 |
| Core, Catch2 under WASM (Node 26) | 91/91 test cases, 19,183 assertions (100 %), f7cea02. The tests run with identical expectations. |
| Licence, branding and README checks (`ctest licence`, Python) | 7/7 |
| Plugin, Catch2 with the real `AudioProcessor` (`ctest plugin`) | 18/18 at f7cea02. 20/20 on `fix/step5b` (PR #10 added 2). |
| pluginval 1.0.4, strictness 5 | VST3: SUCCESS. AU: SUCCESS. |
| Vitest | 18/18 (4 files) |
| svelte-check | 0 errors, 0 warnings (319 files) |
| Playwright, Chromium + WebKit | 106 passed, 6 skipped, 0 failed, on `fix/step5b` (PR #10). The clean clone of f7cea02 gave 94 passed, 6 skipped, run twice with no flakes. |
| Packaging and smoke tests | The macOS and Web zips were built. `smoke_web.sh` passed on macOS. `smoke_linux.sh` passed in Ubuntu 24.04 under Docker. |

The 6 Playwright skips are all in WebKit:
- AC-S3.3 and AC-F14.1: Safari has no Web MIDI (§9.2, D-030).
- The 4 AC-SC1 screenshot tests: AC-SC1 is defined for Chromium only.

### Benchmarks (§9.1, AC-N1.1)

Setup: WHOLE, UNISON, 8 voices, 2×, 48 kHz, 10 s; median of 5 runs.

| Build | % of real time | µs per 128-sample block |
| --- | --- | --- |
| Native, macOS arm64, Apple clang 21 (f7cea02) | 5.19 % (runs 5.45/5.18/5.19/5.17/5.23) | 138.4 |
| WASM, Node 26 (f7cea02) | 5.74 % | 153.1 |
| Native, before the slice-7 optimisation (D-034) | 8.6 % | 230 |
| Linux x86-64, GCC 13, emulated in Docker (informal) | 8.36 % | 222.9 |
| **CI**, GitHub `ubuntu-24.04`, native (limit < 20 %), run 47503861755 | 10.56 % | 281.6 |
| **CI**, GitHub `ubuntu-24.04`, WASM in Node 22 (limit < 60 %), run 47503861755 | 16.77 % | 447.2 |

## 4. Acceptance criteria (SPEC §13)

**Where criteria run.** The build machine is macOS arm64 (D-001). By §13 that makes the macOS criteria local: the macOS build, AU, and pluginval for both formats on macOS. The Linux-only parts move to CI:
- the Ubuntu build;
- VST3 under xvfb;
- the Linux side of AC-E1.3;
- AC-SC1 against the Linux baselines;
- AC-B1 on Ubuntu.

The Windows build, the cross-OS comparison of AC-E1.3 and the AC-N1.1 thresholds are CI-only by §13 itself.

What the table's labels mean:
- **"native + WASM"** means the same Catch2 test ran natively and under WASM.
- **"PW"** means Playwright in Chromium and WebKit on macOS.
- **"Passed locally"** refers to the runs in §3.

CI re-runs every local criterion on Ubuntu, and the Catch2 and plugin criteria also on Windows and as a macOS universal build; all of them passed in CI run 47503861755 and are not repeated in each row.

| ID | Where | Test (ID in the test name) | Status |
| --- | --- | --- | --- |
| AC-E1.1 | Local, native + WASM | `tests/engine/test_rates.cpp` | Passed locally |
| AC-E1.2 | Local, native + WASM | `tests/engine/test_rates.cpp` | Passed locally |
| AC-E1.3 | Local: macOS native = WASM, bit for bit. CI: Linux and Windows against the same goldens (cross-OS). | `tests/golden/test_goldens.cpp`, goldens in `tests/golden/e13_renders.txt` | Local part: passed. Cross-OS: passed in CI run 47503861755 (Ubuntu and Windows match the committed goldens). |
| AC-E1.4 | Local, native + WASM (core); plugin test (latency reported to the host) | `tests/engine/test_halves.cpp`, `tests/plugin/test_plugin.cpp` | Passed locally |
| AC-E2.1, AC-E2.2 | Local, native + WASM | `tests/engine/test_levels.cpp` | Passed locally |
| AC-E3.1, AC-E3.2, AC-E3.3, AC-E3.5 | Local, native + WASM | `tests/engine/test_keycv.cpp` | Passed locally |
| AC-E3.4 | Local, native + WASM | `tests/engine/test_keycv.cpp`, `tests/panel/test_flows.cpp` | Passed locally |
| AC-E4.1 | Local, native + WASM | `tests/engine/test_vco.cpp` | Passed locally |
| AC-E4.2, AC-E4.3, AC-E4.4 | Local, native + WASM | `tests/engine/test_keycv.cpp` | Passed locally |
| AC-E5.1, AC-E5.4 | Local, native + WASM | `tests/engine/test_vco.cpp` | Passed locally |
| AC-E5.2, AC-E5.3 | Local, native + WASM | `tests/engine/test_keycv.cpp` | Passed locally |
| AC-E6.1 | Local, native + WASM | `tests/engine/test_vco.cpp` | Passed locally |
| AC-E6.2 | Local, native + WASM | `tests/engine/test_laws.cpp` | Added in 0.2.4 (D-132); see the section "0.2.4: source mix" |
| AC-E7.1 | Local, native + WASM | `tests/engine/test_filters.cpp` | Passed locally |
| AC-E8.1 – AC-E8.4 | Local, native + WASM | `tests/engine/test_filters.cpp` | Passed locally |
| AC-E9.1 | Local, native + WASM | `tests/engine/test_vca_env.cpp`, `tests/engine/test_halves.cpp` (velocity part) | Passed locally |
| AC-E10.1 – AC-E10.4 | Local, native + WASM | `tests/engine/test_vca_env.cpp` | Passed locally |
| AC-E11.1 – AC-E11.3 | Local, native + WASM | `tests/engine/test_halves.cpp` | Passed locally |
| AC-E12.1 | Local, native + WASM | `tests/engine/test_halves.cpp` | Passed locally |
| AC-E13.1, AC-E13.2 | Local, native + WASM | `tests/engine/test_halves.cpp` | Passed locally |
| AC-E14.1 | Local, native + WASM | `tests/engine/test_halves.cpp` | Passed locally |
| AC-E15.1 | Local, native + WASM | `tests/engine/test_halves.cpp` | Passed locally |
| AC-E15.2, AC-E15.3 | Local, native + WASM | `tests/engine/test_realtime.cpp` | Passed locally (for the lock and log coverage of AC-E15.2, see D-025) |
| AC-A1.1 – AC-A4.3 (9) | Local, native + WASM | `tests/assign/test_assign.cpp` | Passed locally |
| AC-M1.1 – AC-M1.3 | Local, native + WASM | `tests/assign/test_midi.cpp` | Passed locally |
| AC-M2.1 | Local, native + WASM; PW in Chromium (never sends MIDI) | `tests/assign/test_midi.cpp`, `ui/tests/e2e/pages.spec.ts` | Passed locally |
| AC-P1.1 | Local, PW | `ui/tests/e2e/controls.spec.ts` | Passed locally |
| AC-P2.1 | Local, native + WASM | `tests/panel/test_flows.cpp` | Passed locally |
| AC-P3.1 | Local, native + WASM | `tests/panel/test_panel_matrix.cpp`, golden `tests/golden/panel_matrix.txt` | Passed locally |
| AC-P3.2 | Local, native + WASM; PW | `tests/panel/test_flows.cpp`, `ui/tests/e2e/flows.spec.ts` | Passed locally |
| AC-P4.1 | Local, native + WASM; plugin test (host strings); PW | `tests/panel/test_format_bridge.cpp`, `tests/plugin/test_plugin.cpp`, `ui/tests/e2e/controls.spec.ts` | Passed locally |
| AC-P6.1 | Local, native + WASM | `tests/panel/test_flows.cpp` | Passed locally |
| AC-F1.1 | Local: plugin test (standalone); PW (web) | `tests/plugin/test_plugin.cpp`, `ui/tests/e2e/pages.spec.ts` | Passed locally |
| AC-F3.1, AC-F4.1, AC-F5.1, AC-F6.1, AC-F6.2, AC-F8.1, AC-F9.1, AC-F11.1, AC-F12.1 | Local, native + WASM; PW | `tests/panel/test_flows.cpp`, `ui/tests/e2e/flows.spec.ts` | Passed locally |
| AC-F4.2 | Local, native + WASM | `tests/panel/test_flows.cpp` | Passed locally |
| AC-F13.1 | Local, native + WASM; plugin test; PW | `tests/panel/test_files_state.cpp`, `tests/plugin/test_plugin.cpp`, `ui/tests/e2e/bank.spec.ts` | Passed locally |
| AC-F14.1 | Local, native + WASM; PW in Chromium only (D-030) | `tests/panel/test_flows.cpp`, `ui/tests/e2e/flows.spec.ts` | Passed locally. Skipped in WebKit (no Web MIDI). |
| AC-F15.1 | Local: plugin test (standalone); PW (web) | `tests/plugin/test_plugin.cpp`, `ui/tests/e2e/persistence.spec.ts` | Passed locally |
| AC-D1.1, AC-D1.2, AC-D3.1, AC-D4.2, AC-D6.1 | Local, native + WASM | `tests/panel/test_files_state.cpp` | Passed locally |
| AC-D4.1 | Local, native + WASM; PW (the `Er` of the real load path) | `tests/panel/test_files_state.cpp`, `tests/panel/test_format_bridge.cpp`, `ui/tests/e2e/bank.spec.ts` | Passed locally |
| AC-D7.1 | Local, native + WASM | `tests/panel/test_flows.cpp` | Passed locally |
| AC-PL1 | Local: VST3 and AU on macOS. CI: VST3 on Windows and Linux (xvfb), VST3 and AU in the macOS universal build. | `tools/pluginval.sh` (strictness 5). Step names in `ci.yml` carry "AC-PL1"; this is not a ctest test. | macOS VST3 and AU: passed locally. Windows and Linux VST3, and the macOS universal VST3 + AU: passed in CI run 47503861755. |
| AC-PL2, AC-PL3, AC-S2.1, AC-S3.1 | Local, plugin test | `tests/plugin/test_plugin.cpp` | Passed locally |
| AC-S1.1 | Local, plugin test (real `AudioProcessor`) and native + WASM core part | `tests/plugin/test_plugin.cpp`, `tests/panel/test_flows.cpp` | Passed locally |
| AC-S3.2 | Local, native + WASM; PW | `tests/panel/test_format_bridge.cpp`, `ui/tests/e2e/persistence.spec.ts` | Passed locally |
| AC-S3.3 | Local, PW in Chromium only (D-030) | `ui/tests/e2e/persistence.spec.ts` | Passed locally. Skipped in WebKit (no Web MIDI). |
| AC-S3.4 | Local: plugin test (standalone, plugin, handover); PW (web, failed audio context) | `tests/plugin/test_plugin.cpp`, `ui/tests/e2e/persistence.spec.ts` | Passed locally |
| AC-K1.1 | Local, Vitest | `ui/src/keyboard.test.ts` | Passed locally |
| AC-K2.1 | Local, Vitest; PW (real blur and text focus) | `ui/src/keyboard.test.ts`, `ui/tests/e2e/flows.spec.ts` | Passed locally |
| AC-K2.2 | Local: Vitest (key map), native + WASM (build default), plugin test (first open) | `ui/src/keyboard.test.ts`, `tests/panel/test_format_bridge.cpp`, `tests/plugin/test_plugin.cpp` | Passed locally |
| AC-U1.1 | Local, PW; native + WASM (typed-entry parsing) | `ui/tests/e2e/controls.spec.ts`, `ui/tests/e2e/layout.spec.ts`, `tests/panel/test_format_bridge.cpp` | Passed locally |
| AC-U2.1 | Local, PW | `ui/tests/e2e/flows.spec.ts` | Passed locally |
| AC-U3.1 | Local, PW (axe-core, Tab order); Vitest (contrast) | `ui/tests/e2e/a11y.spec.ts`, `ui/src/theme.test.ts` | Passed locally |
| AC-U4.1 | Local, PW | `ui/tests/e2e/controls.spec.ts` | Passed locally |
| AC-SC1 | Chromium only, by definition. Local: macOS against the darwin baselines. CI: Linux against the Linux baselines (made in Docker, D-029). | `ui/tests/e2e/screens.spec.ts` | macOS Chromium: passed locally. Linux: passed in CI run 47503861755. |
| AC-SC2, AC-SC3 | Local, PW | `ui/tests/e2e/pages.spec.ts` | Passed locally |
| AC-L1.1 | Local; CI `licence` job | `tests/licence/test_licence_check.py` | Passed locally and in CI run 47503861755. |
| AC-L4.1 / L5.1 | Local | `tests/licence/test_licences_doc.py`, `tests/licence/test_branding.py` (sources and built metadata) | Passed locally |
| AC-B1 | Local: macOS and emcc, from a fresh clone of f7cea02, plus `test_readme.py` (README lines = `ci.yml` lines). CI: Windows and Ubuntu. | `tests/licence/test_readme.py` | macOS + emcc: passed locally. Windows and Ubuntu: passed in CI run 47503861755 (the README lines are the ci.yml lines). |
| AC-B2 | Local, PW (Chromium + WebKit; the mocked Web MIDI part in Chromium only) | `ui/tests/e2e/pages.spec.ts` | Passed locally (port: see §5) |
| AC-N1.1 | Numbers: local. Thresholds: CI only. | `tools/bench/` (prints `AC-N1.1`; `--enforce` checks the limits) | Numbers reported in §3. Thresholds: passed in CI run 47503861755 (native 10.56 %, WASM 16.77 %). |

## 5. Criteria or parts not run locally, with the reason

- **CI-only, all passed in CI run 47503861755:**
  - the Windows build and its ctest, pluginval and package;
  - the Ubuntu build, its ctest, VST3 pluginval under xvfb and the native benchmark threshold;
  - the macOS universal build, VST3 and AU pluginval;
  - the cross-OS AC-E1.3 comparison;
  - AC-SC1 against the Linux baselines;
  - the Linux Playwright run;
  - the WASM suite under Node 22;
  - the AC-N1.1 thresholds;
  - AC-B1 on Windows and Ubuntu.
- **WebKit:** Safari has no Web MIDI (D-030), so these parts run in Chromium only:
  - AC-S3.3;
  - AC-F14.1 through the page;
  - the Web MIDI half of AC-B2.

  Their core parts run natively and under WASM. AC-SC1 is defined for Chromium only, so its four tests are skipped in WebKit.
- **AC-PL1 and AC-N1.1** have no ctest test with the ID in its name. They are script steps: `tools/pluginval.sh`, and `tools/bench` printing `AC-N1.1`. Both are named with their ID in `ci.yml`.
- **AC-B2 port:** the criterion asks for 5173. The local Playwright runs used `VJP8_PW_PORT` (5873 and 5973), because the manual `npm run web` session held 5173 at the time. CI uses the default 5173.
- **AC-B1:** after the clean-clone run, PRs #9 and #10 changed the README and the scripts. No second full clean-clone run is recorded; the branch runs and `test_readme.py` covered those changes.

## 6. Process

**Slices and reviews.** Slices 0–7 followed PLAN.md (§14 order). Each slice was built on its own branch from `develop`, passed the full local suite, was reviewed by `spec-reviewer`, and was merged by a PR into `develop` (PRs #1–#8). `stuck-slice-fixer` was never needed. Slices 0–4 were coded by the coordinating session itself. From slice 5 on, coding went to general-purpose subagents (Opus) in git worktrees. The coordinator read each diff, ran the gates and merged. The user-defined senior-engineer and QA agents were not used.

| Slice | PR | Review rounds | Blocking findings per round | Notes |
| --- | --- | --- | --- | --- |
| 0 scaffold | #1 | 2 | 3, 0 | AC-L4.1/L5.1 tests, signing steps, CI pinning |
| 1 voice | #2 | 2 | 4, 0 | retrigger and resonance-switch coverage, resonance law from constants |
| 2 key CV | #3 | 2 | 1, 0 | observable TUNE pass and retrigger, all voices and keys |
| 3 performance | #4 | 3 | 4, 1, 0 | counter kept through settings resets; denormal offset sign; stronger tests |
| 4 panel | #5 | 2 | 4, 0 | host reports per parameter, stronger tests |
| 5 UI and web | #6 | 3 | 12, 2, 0 | See below the table. |
| 6 plugin | #7 | 4 | 6, 1, 1, 1 | See below the table. |
| 7 bench | #8 | 1 | 1 | The README's Windows commands differed from CI, and the AC-B1 test was too weak. The fix was not re-reviewed. |

Slice 5 findings:
- Round 1: overlapping controls; the start-card click passed through; Space on buttons; edit plus reload within 1 s lost; the `L` mark in WHOLE; state loaded only after the gesture; five tests too weak (AC-U3.1, P4.1, U1.1, P1.1, U2.1, K2.1).
- Round 2: a flash of first-run values before the saved state; `rE` lost behind the card.

Slice 6 findings:
- Round 1: editor size; MIDI dropped at the engine-thread handover; the WebKitGTK fallback label; a dead devices button; the AC-PL2 test; standalone criteria not tested in the standalone.
- Rounds 2 and 3: silence at the handover; the engine thread running ahead of host blocks longer than 50 ms.
- Round 4: the editor showed zeros before the complete view. The coordinator verified the round-4 fix with a test that fails without it; there was no fifth review round.

**Step 5 (manual testing).** Every bug found here was fixed in PRs #9 and #10, with regression tests that fail before the fix.

1. **Full suite and benchmarks** from a fresh clone of f7cea02 (§3).
2. **Web, in real Chrome** (Claude in Chrome on `npm run web`):
   - All §6 flows.
   - Then a matrix: WHOLE, SPLIT and DUAL × the four assign modes (12 cells); the arpeggio in every mode and range per key mode, with pitch checked through the analyser; WRITE, protect, split, TUNE, bank and reload per key mode.
   - A no-audio pass over F-1…F-12.
   - All passed, with a clean console, apart from three bugs: the split-point field committed a stale value; a drop into an open bank manager was ignored; a click in the letterbox did not close an overlay.
3. **Linux Standalone** (Ubuntu arm64 in Docker, Xvfb, driven with xdotool, no audio device): every flow that could be exercised passed. Five bugs:
   - the Settings dropdowns were unreadable on WebKitGTK;
   - a non-ASCII rename became `??`;
   - focus was lost after a file dialog;
   - the export notice used the suggested name;
   - the export dialog failed when `~/Documents` was missing.
4. **README fixes** from the clean-clone run (D-039).

What could not be exercised by hand:
- F-14 (no MIDI device).
- Sound judged by ear: audio was checked only through analyser RMS and pitch.
- The web page's file picker and downloads (F-13 load and export; the automated tests cover them).
- The macOS Standalone visually: screen capture was refused, so only non-visual checks were possible.

## 7. Pull request into `main` and CI

- **PR #11**, `develop` → `main`, "VJP8 0.1.0": open and unmerged. Merging it runs `release.yml`, which publishes v0.1.0; that is the owner's decision.
- **CI run 1** (47494593627): licence, tag and WASM/web passed; all three desktop jobs failed. Round 1 (PR #12, D-041): the Windows build lacked the WebView2 SDK (now fetched from nuget.org with a checksum at the first configure); the Linux plugin tests lacked the plugin's GTK/WebKitGTK include directories; a timing test misread a late runner on macOS; scripts kept LF for Git Bash; AC-PL1 and AC-N1.1 became ctest entries with their IDs.
- **CI run 2** (47499567194): Ubuntu passed; macOS and Windows failed on timing tests that counted the runner's late wake-ups as engine lateness. Round 2 (PR #13, D-042): the tests measure gaps as the processor does; the engine thread's catch-up after a stop now counts from the 50 ms point (a real fix: it over-rendered by up to one wake interval); AC-PL3 measures render time as thread CPU time on macOS and Linux.
- **CI run 3** (47503861755): **every job passed.**
  - Desktop macOS (universal), Windows (MSVC), Ubuntu 24.04: ctest core, licence and plugin 3/3; pluginval VST3 (and AU on macOS) at strictness 5; packages built.
  - Ubuntu: native benchmark 10.56 % of real time (281.6 µs per 128-sample block), limit 20 %.
  - WASM and web: the Catch2 suite under WASM (91 cases, 19,183 assertions), Vitest 18/18, svelte-check, Playwright 106 passed / 6 skipped (Chromium + WebKit on Linux, AC-SC1 against the Linux baselines), WASM benchmark 16.77 % (447.2 µs), limit 60 %.
  - Licence check and the free release tag `v0.1.0`.
  - Release packages (artifacts): vjp8-macOS (17.4 MB), vjp8-Windows (8.1 MB), vjp8-Ubuntu (8.3 MB), vjp8-Web (0.2 MB). Signing and notarisation were skipped (no secrets).
- Committing this report to `develop` after run 3 started run 4 (47505936848), a documentation-only run; it was cancelled at the owner's request to save Actions minutes. The next commit (this report's update and `docs/USER_GUIDE.md`, no code) runs CI once more on PR #11; the release workflow needs a successful run on the merged head. Merging PR #11 is the owner's decision.

## 8. Local environment differences

- **Machine:** macOS 26 on arm64, not the Linux x64 that §13 assumes (D-001). Local builds are arm64 only; the universal binary is built only in CI.
- **Node:** 26.13.0 locally, where §13 and CI use Node 22. A request to fetch Node 22 was denied and was not worked around (D-006). `tools/wasm_tests.sh` accepts `VJP8_NODE`.
- **Toolchain:**
  - CMake 4.4.5
  - Apple clang 21.0.0 (Xcode 26.5)
  - Emscripten 6.0.13 (CI pins the same)
  - Playwright 1.65.2 (Chromium 159.0.8154.6, WebKit 27.2)
  - pluginval 1.0.4
  - JUCE 9.0.6
  - Catch2 3.9.1
- **Docker for Linux:**
  - the Linux AC-SC1 baselines, in Playwright's `v1.65.2-noble` amd64 image;
  - a Linux x86-64 GCC 13 check of the goldens and the benchmark (emulated);
  - `smoke_linux.sh` in Ubuntu 24.04;
  - the manual Linux Standalone run (arm64, Xvfb, xdotool);
  - a Linux Playwright run during slice 5 (84 passed, 6 skipped).

  None of these stands in for the CI-only criteria.

## 9. Retuned D constants and spec conflicts

- **Retuned D constants:** none. The only change to `core/jp/constants.h` corrected the provenance tags in two comments for the noise constants; the values are unchanged.
- **Spec conflicts:** none was recorded in DECISIONS.md. Spec gaps were filled under the KICKOFF rule, as listed below.

## 10. Decisions (DECISIONS.md D-001 … D-040)

**Deviations of note:**
- The build environment is macOS, so criteria moved between the local and CI lists (D-001).
- Node 26 was used locally (D-006).
- `-sENVIRONMENT=web,worker`: Emscripten 6.0.13 rejects the `audioworklet` value that §15.2 names (D-026).
- The AC-E1.3 goldens are FNV-1a hashes rather than audio files (D-025).
- AC-E15.2 counts allocations, the core's one lock, and writes to stdout/stderr, instead of interposing `pthread`/`printf` (D-025).
- The Web MIDI criteria run in Chromium only (D-030).
- `Command` is 40 bytes, not the recommended 32 (D-015).
- AC-E3.3 runs the tuning part of `prepare()`, not a full `prepare()` (D-017).
- The standalone's JUCE Options menu is hidden (D-033).
- A JUCE Linux UTF-8 workaround is done in the page; JUCE is not patched (D-040).

**Build, CI, tooling**
- D-001: the macOS arm64 build environment, and which criteria it moves.
- D-002: Catch2 is vendored, and the licence check also scans it.
- D-004: own CMake layout instead of Pamplejuce.
- D-005: CI jobs; the release job takes the PR head's last successful run.
- D-006: Node 26 locally.
- D-035: release zips and the smoke tests.
- D-036: `tools/capture`.
- D-037: README = `ci.yml` lines; the AC-B1 and AC-N1.1 tests.
- D-039: README notes from the clean-clone run.

**Engine and numerics**
- D-003: own exp2, log2, sin/cos and tanh for bit-identical results.
- D-007: 2-point polyBLEP/BLAMP with one oversampled sample of delay; about −78 dB worst alias against the required −70 dB.
- D-008: Kaiser half-band FIRs of 143 and 27 taps, > 100 dB; latency 36 or 39 samples.
- D-009: ZDF filter with Newton–Raphson on the feedback tanh; the 3.4 Hz coupling as a TPT one-pole.
- D-010: control-rate snapshot and linear ramps.
- D-011: cross-mod source and sync details.
- D-018: before its first note a voice sits at Kn 24.
- D-021: oversampling and variation resets keep the sample counter; CC5, CC7 and CC8 scaling.
- D-034: rational [9/8] Padé tanh (max error 6.8e−6), bit-built exp2, filter reciprocals, voice-major order. The exp2 change moved 3 golden hashes, regenerated with that intended change; native, WASM and Linux agree.

**Tests and measurement**
- D-012: FFT segment lengths at the oversampled rate.
- D-013: test-signal choices.
- D-014: the test-build interface.
- D-016: tolerances.
- D-017: pitch measurement from phase accumulation; the AC-E3.3 procedure.
- D-025: goldens as hashes; real-time checks.
- D-029: per-platform screenshot baselines, Linux ones made in Docker; the LFO LEDs masked.
- D-030: the WebKit Web MIDI skips.

**Assignment, panel, files and state**
- D-015: command and MIDI queues, the `at` field, a 16 KB state blob.
- D-019: keys and sources, POLY ties, UNISON and SOLO, Hold, pad, lever, event order.
- D-020: arpeggio details.
- D-022: panel details (WRITE blink, EDITED dots, transients across `prepare()`).
- D-023: NFC tables, strict JSON reader, canonical layout, default-bank generation.
- D-024: snapshots through triple buffers, `loadState`/`saveState`, host-parameter change events.

**UI and web**
- D-026: the web build (flags, shared-memory instrument, main-thread fallback, Web MIDI ports, test-build analyser).
- D-027: switch orientation, drag units, typed entry, tooltips.
- D-028: value formats.
- D-031: packed panel layout with no overlaps, checked by `layout.spec.ts`.
- D-032: web start (state before the card, core frozen until the gesture), saving, modal overlays, keys, keyboard-play defaults.
- D-038: Esc in the overlay text fields.
- D-040: the scrim covers the letterbox; the dropdowns are drawn by the page; ASCII-escaped JSON from the desktop page; focus after file dialogs; export names.

**Plugin and standalone**
- D-033: host writes through the parameter listener; drag gestures; the no-audio engine thread (50 ms rule, renders of at most 64 samples, audio thread takes over at once); standalone `state.bin`; the editor bridge; web-view detection on Linux; window sizing; pluginval setup.

## 11. Known gaps and risks

- **Windows** was built, tested and packaged only in CI (run 47503861755); the WebView2 editor and the Windows focus path were never used interactively.
- **Ubuntu x64** native ran in CI and in Docker; it was not used interactively on real hardware.
- **AU:** validated on macOS arm64 locally and as a universal build in CI.
- **The focus fix after file dialogs (D-040)** was tested only on Linux. The macOS (first responder) and Windows (WebView2 `MoveFocus`) paths are untested.
- **JUCE Linux UTF-8:** the page escapes non-ASCII text because JUCE's WebKitGTK bridge reads UTF-8 as Latin-1 (D-040). This depends on JUCE's current behaviour. JUCE is unpatched, and other JUCE message paths were not audited.
- **`release.yml`** runs only when PR #11 is merged, so the publish job itself has never run. Its smoke scripts did run locally (`smoke_web` on macOS, `smoke_linux` in Docker).
- **Signing and notarisation** are skipped without secrets, so the packages are unsigned (§15.4).
- **pluginval** is downloaded at run time (network, `curl`, `unzip`).
- **The macOS Standalone** was not inspected visually. No output was judged by ear. F-14 has not been tried with a real MIDI device.
- **Chrome profile:** manual testing changed the saved state of the Chrome profile at `localhost:5173` (slots 21/22, preset H).
- **§15.4 human follow-ups** remain for a person to do:
  - all hardware measurements (`tools/capture` is ready);
  - real devices and browsers: Safari, Web MIDI devices, audio devices in the standalone, Firefox;
  - signing credentials;
  - public hosting with COOP/COEP;
  - a trade-dress and name review, and replacing the bundle ID `com.marcofunk.vjp8` with an owned reverse domain.

## 12. Open questions for the owner

1. **Merging PR #11 publishes release v0.1.0.** That is your decision; the build will not merge it.
2. **Default branch:** the repository's default branch was switched to `develop` "for now". Should it move back to `main` after the first release?

## 0.1.1: slider laws corrected against the service notes

A review of the spec against the service-note schematics (`docs/sn-review-2026-12-05.md`, spec v1.4) found that the 0.1.0 slider law was wrong. 0.1.1 replaces the identity law with the two-stage law of R-E16: nine panel pots loaded by resistors, then an OTA control stage with a transistor threshold (θ = 0.12) on almost every depth and level. It also corrects the LFO (30 Hz at slider 10 over 9.8 octaves, rate smoothing τ = 5.3 ms instead of 150 ms, an exponential delay time with the fade-in along the delay ramp, a Gaussian RANDOM wave), makes the VCA LFO MOD a half-wave tremolo that dips on the LFO's negative half, shuts the VCA below 6 % of ENV-2, replaces the resonance law k = 3.8 r^1.5 by the control-stage law, anchors the cross-mod slope at 3 octaves at slider 5, and makes the pad rise an RC charge with an audio-taper knob. The seven default patches were re-voiced for the new laws, and the user guide and capture protocol were updated. Files, saved state, host parameters, MIDI and the UI do not change: the stored byte is still the slider's travel. Existing patches keep their slider positions and sound different.

### Second service-manual pass (tracking issue #68)

This subsection covers the second series; the subsections after it, from "Merged pull requests (milestone 0.1.1, tracking issue #16)" on, describe the first series and are kept as written, except that the first-series constants table marks the constants this pass superseded.

A second check of the service manual (`roland_jp8_service_manual.pdf`) and three decisions by the owner changed ten laws of the first series. The LFO rate smoothing is τ = 0.25 ms (C9 is 0.47 µF, not 10 µF). The envelope A, D and R times are not smoothed (only the sustain bytes keep τ = 10 ms). The envelope maxima follow calibration ¶20: attack 1 ms…6 s, decay and release 1 ms…12 s. The LFO delay time comes from the differential-pair converter (0.68 ms at slider 0, 132 ms at 5, 4 s at 10). The VCA LFO MOD is a full-wave tremolo with an offset, relative depths 0.234, 0.532 and 1. Cross mod takes VCO-2's level from 0 V, so saw and pulse modulate upward only (a sine ±). The control stage has the soft knee of a common-base PNP fed through a resistor instead of a hard threshold. VCA LEVEL runs through its biased input network (knee near byte 2, about −40 dB left at 0). VCF key follow is 1:1 at slider 7.5 (calibration ¶13). VCO LFO MOD depth is g^1.5 (D, the owner's listening against MID STRINGS and CHORUS ORGAN). Files, saved state and host parameters do not change. The default bank and the user guide's recipes were re-voiced (step 11) so that they sound as before, except the deliberately shallower VCO vibrato: VCO LFO MOD keeps its slider positions.

#### Merged pull requests (tracking issue #68)

| Step | PR | Title |
| --- | --- | --- |
| — | #95 | Develop on Linux (Ubuntu 24.04 image) as well as on macOS; GCC 13 without loop unswitching (D-069) |
| 01 | #96 | LFO rate smoothing τ = 0.25 ms: C9 is 0.47 µF (R-E1, D-070) |
| 02 | #97 | Envelope A, D, R times are not smoothed (R-E1, R-E10, D-071) |
| — | #98 | Faster local gate: core tests in shards, three tracks side by side (D-072) |
| 03 | #99 | Envelope maxima from the calibration: attack 6 s, decay and release 12 s (R-E10, D-073) |
| 04 | #100 | LFO delay time from the differential-pair converter, 0.68 ms at slider 0 (R-E11, D-074) |
| 05 | #101 | VCA LFO MOD: full-wave tremolo with an offset, depths 0.234 / 0.532 / 1 (R-E9, D-075) |
| 06 | #102 | Cross mod: VCO-2's level from 0 V, saw and pulse modulate upward only (R-E4, D-076) |
| 07 | #103 | Control stage: soft knee of a common-base PNP fed through a resistor (R-E16, D-077) |
| 08 | #104 | VCA LEVEL: biased input network, knee at byte 2 instead of byte 30 (R-E9, R-E16, D-078) |
| 09 | #105 | VCF key follow 1:1 at slider 7.5, from the calibration (R-E8, D-079) |
| 10 | #106 | VCO LFO MOD depth = g^1.5, a deliberate deviation for the factory vibrato (R-E4, R-E16, D-080) |
| 11 | #107 | Default bank: re-voice the seven patches for the second-pass laws (§15.3, D-081) |
| 12 | #108 | Spec v1.5, user guide, capture protocol and review notes for the second pass (docs, D-082) |
| — | #110 | Cleanup before step 13: named constants, AC-E9.4, AC-E4.4 upper pitch, stale texts (owner-approved, D-083) |
| 13 | #111 | Release readiness 0.1.1 after the second pass: full local run, report (D-084) |
| — | #113 | Follow-ups after the second pass: soft-knee clamp, e2e VOLUME 0, two capture step series, D-081 wording, PLAN.md (owner-approved, #112, D-085) |

#95 and #98 changed only the development setup and the local gate; #110 is the owner-approved cleanup of the step reviews (#109), #113 the owner-approved follow-ups after step 13 (#112). The version stays 0.1.1 (D-068).

#### Test results (local, Linux x86_64, Intel Core i7-4770, `vjp8-u24` image: Ubuntu 24.04, GCC 13.3, Node 22)

Run on `fix/release-0.1.1-second-pass` (`develop` at bba95b5; this branch adds only this report and DECISIONS.md), `tools/dev/docker.sh tools/gate.sh`, the full gate without filters: `gate: PASS` in 620 s.

| Suite | Second pass (Linux) | First series (macOS arm64) |
| --- | --- | --- |
| Core, Catch2 native | 100/100 test cases, 36,760 assertions (`ctest core_1` … `core_4`, 4 shards) | 98/98 test cases, 19,292 assertions (`ctest core`, unsharded) |
| Core, Catch2 under WASM | 100/100 test cases, 36,760 assertions (Node 22, 4 shards) | 98/98 test cases, 19,292 assertions (Node 26, unsharded) |
| Licence, branding and README checks (`ctest licence`) | 7/7 | 7/7 |
| Plugin, Catch2 with the real `AudioProcessor` (`ctest plugin`) | 20/20 test cases, 1,357 assertions | 20/20 test cases, 1,359 assertions |
| pluginval, strictness 5 | VST3: passed (AU runs only on macOS) | VST3: passed. AU: passed. |
| Vitest | 18/18 (4 files) | 18/18 (4 files) |
| svelte-check | 0 errors, 0 warnings | 0 errors, 0 warnings |
| Playwright, Chromium + WebKit | 106 passed, 6 skipped, 0 failed (`linux` screenshots; the same six WebKit skips as 0.1.0: AC-F14.1 and AC-S3.3 without Web MIDI, the four AC-SC1 tests defined for Chromium) | 106 passed, 6 skipped, 0 failed (`darwin` screenshots) |

Benchmarks (AC-N1.1; WHOLE, UNISON, 8 voices, 2×, 48 kHz, 10 s; median of 5 runs; report only), on the Linux machine in the image:

| Build | % of real time | µs per 128-sample block |
| --- | --- | --- |
| Native, Linux x86_64, GCC 13.3 (`tools/dev/docker.sh tools/bench/run_native.sh build`) | 23.69 % (runs 23.76/23.60/23.76/23.69/23.63) | 631.8 |
| WASM, Node 22 (`tools/dev/docker.sh tools/bench/run_wasm.sh`) | 25.09 % (runs 25.15/25.20/25.09/25.09/25.06) | 669.1 |

The first series measured 5.11 % (native) and 5.62 % (WASM) on macOS arm64 (Apple M4 Max); this machine is a 2013 Intel Core i7-4770, so the numbers are not compared with those. On this machine the native median was 18.33 % before the soft knee of step 07 and 23.05 % after it (D-077); the soft knee's Newton steps per control step cost about 26 %, and steps 08-12 add little (23.69 % now). The macOS arm64 median after the second pass is still to be measured on the owner's next Mac session (D-077). CI's limits (20 % native, 60 % WASM) are defined for the GitHub runner, not for this machine.

Manual check (web): `tools/dev/docker.sh` served the page with `VJP8_TEST=1` (the level hook) and a Web MIDI test double, and a Playwright script in Chromium went through memories 11–18 in WHOLE, preset D (SPLIT: `BASS` / `BRASS`) and preset E (DUAL: `STRINGS` / `PAD`). Every patch produced sound (peak RMS between −32.8 and −23.9 dBFS for a three-note chord, six notes across both halves in SPLIT and DUAL). The tooltips read `A 5.0 = 355 ms`, `D 5.0 = 566 ms`, `DELAY TIME 5.0 = 132 ms`, `LFO MOD 2.0 = ±20.6 cents` (VCO MODULATOR), `CROSS MOD 5.0 = 3.02 oct`, `KEY FOLLOW 7.5 = 100 %`, `LEVEL 0.0 = -40.2 dB` and `RATE 10.0 = 30.0 Hz`, as expected. The standalone app was not started: the Linux image's display is virtual, so the standalone check is left to the owner. **No patch was judged by ear: the listening check is left to the owner** (see the list in issue #81: the re-voiced default bank, MID STRINGS and CHORUS ORGAN from a factory-recreation bank, a brass attack, VCA LFO MOD on, and a saw or pulse cross-mod sound).

#### Constants of the second pass (`core/jp/constants.h`)

| Change | Constant | Value | Tag |
| --- | --- | --- | --- |
| changed | `kTauSmoothLfoRate` | 0.0053 → 0.00025 s (C9 0.47 µF, step 01) | SCH |
| removed | `kTauSmoothEnvTimes` | 10 ms (step 02) | D |
| changed | `kEnvAttackRatio` | 5000 → 6000 (attack 10 = 6 s, calibration ¶20, step 03) | SN |
| changed | `kEnvDecayRatio` | 10000 → 12000 (scaled with the attack, step 03) | D |
| removed | `kLfoDelayOct` | 9.8 octaves (step 04) | D |
| new | `kLfoDelayExp` | 9.369 V_T on the TR25 pair (step 04) | SCH |
| new | `kLfoDelayVr8Offset` | 0 V_T, VR8 at balance (#110) | D |
| changed | `kTremDepth` | {0, 0.3, 0.6, 1.0} → {0, 0.234, 0.532, 1.0} (step 05) | relative SCH, full depth D |
| new | `kTremDepthFull` | 1.0, the full depth `kTremDepth` is built from (#110) | D |
| new | `kTremOffset` | 1.427 (3 × R119/R117, step 05) | SCH |
| unchanged | `kXmodOctAtFive` | 1.5; "bipolar" (D) dropped, polarity from 0 V for saw and pulse (step 06) | SN |
| removed | `kOtaThreshold` | 0.12 hard knee (step 07) | D |
| new | `kOtaSlope` | 0.0051704 (V_T / 5 V, step 07) | SCH |
| new | `kOtaVebFull` | 0.1276417 (g(0.5) as the old hard knee at 0.12, step 07) | D |
| new | `kOtaNewtonSteps` | 8 (step 07) | — |
| new | `kVcaLevelScale`, `kVcaLevelBias` | 0.9622, 0.1134 (R91 22k, R92 560k to +15 V, step 08) | SCH |
| removed | `kVcfKeyFollowMax` | 1.2 (printed 0–120 %, step 09) | OM |
| new | `kVcfKeyFollowAt` | 191 (slider 7.5 = 1:1, calibration ¶13, step 09) | SN |
| new | `kVcoLfoModExponent` | 1.5 (step 10) | D |

#### §15.4 rows added or changed by the second pass

- **Control-stage knee** (new; replaces "control-stage threshold"): soft knee of R-E16, β = 0.1276. VCO ENV MOD at 0.5 … 10 with ENV-1 held at full; one sweep fits every depth except VCO LFO MOD.
- **VCO LFO MOD curve** (new): depth = g^1.5 (D). Peak cents of a square-LFO vibrato at 1.0, 1.5, 2.0 and 3.0, with 5 and 10 as anchors.
- **VCA LEVEL input network** (new): knee near byte 2 (SCH), about −40 dB left at LEVEL 0 (D). Level of a held square at 0, 0.5, 1, 2.5, 5 against 10.
- **LFO delay** (changed): the differential pair at balance (`kLfoDelayVr8Offset` D, `kLfoDelayExp` SCH), 0.68 ms at slider 0, 132 ms at 5, soft onset.
- **VCA LFO MOD full depth and polarity** (changed): full wave with an offset; full depth at position 3 and the deeper negative half are D, relative depths and offset SCH; also measured before the delay lets the LFO in.
- **Cross-mod law** (changed): +3 octaves for a held-high square at slider 5; the polarity from 0 V for saw and pulse is SCH.
- **Envelope end points** (changed): 1 ms…6 s (SN, calibration ¶20) and 1 ms…12 s (D, scaled with the attack).

#### Not run locally, left to CI on the pull request into `main`

This run was on the Linux machine, so the macOS build is left to CI as well:

- the macOS build (universal) and its AU pluginval;
- the Windows build, its ctest, pluginval and package;
- the cross-OS AC-E1.3 comparison of the goldens (locally native = WASM on Linux; no golden changed since develop's last regeneration in step 11);
- the AC-N1.1 benchmark limits, which are defined for the GitHub runner (the local numbers above are a report only).

The Ubuntu build, its ctest, VST3 pluginval under Xvfb and the Linux Playwright run with AC-SC1 against the `linux` baselines and the WASM suite under Node 22 ran locally in the CI image's toolchain; CI runs them again.

Not run in this series and not covered by CI either: the Playwright run against the `darwin` baselines. CI runs Playwright only on Ubuntu (`linux` baselines); the `darwin` screenshots are checked only by `tools/gate.sh` on the Mac, so this is left to the owner's next macOS gate run. The risk is low: across the whole second pass the only changes under `ui/`, `plugin/` or `web/` are three lines of `ui/tests/e2e/controls.spec.ts` (one in the series, two in the follow-up #113), and no screenshot baseline changed.

### Merged pull requests (milestone 0.1.1, tracking issue #16)

| PR | Title |
| --- | --- |
| #41 | Spec v1.4: file the service-notes review, add R-E16, update preface, §4.1 and §15.4 |
| #42 | Tooltips: make format.cpp call the law:: functions (no behaviour change) |
| #43 | R-E16 primitives: pot-stage and control-stage functions (no behaviour change) |
| #44 | Envelope A/D/R times: apply the 4.7 kΩ pull-up pot curve (R-E10, R-E16) |
| #45 | SPEC R-E16: nine loaded pots, B2 u(0.5) = 0.337 (owner-approved cleanup) |
| #46 | VCO LFO MOD: loaded pot and control-stage threshold (R-E4, R-E16) |
| #47 | VCO ENV MOD: pot with 560 Ohm base and control-stage threshold (R-E4, R-E16) |
| #48 | Cross mod through the control stage, anchored at slider 5 (R-E4, R-E16) |
| #49 | R-E10: tag envelope time ratios SCH, label the table row T(u) (owner-approved cleanup) |
| #50 | Pulse width mod through the control stage (R-E5, R-E16) |
| #51 | Source mix as two control-stage gains (R-E6, R-E16) |
| #52 | HPF cutoff: control-stage threshold (R-E7, R-E16) |
| #53 | Resonance through the control stage (R-E8, R-E16) |
| #54 | VCF ENV MOD, LFO MOD and KEY FOLLOW through the control stage (R-E8, R-E16) |
| #55 | VCA LEVEL through the control stage (R-E9, R-E16) |
| #56 | LFO rate: 30 Hz at slider 10, 9.8 octaves (R-E11) |
| #57 | LFO rate smoothing: tau = 5 ms, not 150 ms (R-E1) |
| #58 | LFO delay: exponential ramp time, fade-in along the ramp (R-E11, R-E16) |
| #59 | LFO RANDOM wave: Gaussian values instead of uniform (R-E11) |
| #60 | VCA LFO MOD: half-wave tremolo (R-E9) |
| #61 | VCA: shut below 6 % of ENV-2 (R-E9) |
| #62 | Pad rise: RC charge with an audio-taper knob (R-E12) |
| #63 | Default bank: re-voice the seven patches for the corrected laws |
| #64 | User guide and capture protocol text: values for the corrected laws |
| #65 | Capture protocol: steps for the open questions of the service-notes review |
| #66 | Review cleanup before 0.1.1 (owner-approved cleanup; sets τ = 5.3 ms, D-067) |

This step's pull request raises the version to 0.1.1 (D-068).

### Test results (local, macOS arm64, Apple M4 Max, Apple clang 21, Node 26)

Run on `fix/release-0.1.1` (`develop` at 0322496 plus the version change), the full gate without filters.

| Suite | Result |
| --- | --- |
| Core, Catch2 native (`ctest core`) | 98/98 test cases, 19,292 assertions |
| Core, Catch2 under WASM (Node 26) | 98/98 test cases, 19,292 assertions |
| Licence, branding and README checks (`ctest licence`) | 7/7 |
| Plugin, Catch2 with the real `AudioProcessor` (`ctest plugin`) | 20/20 test cases, 1,359 assertions |
| pluginval, strictness 5 | VST3: passed. AU: passed. |
| Vitest | 18/18 (4 files) |
| svelte-check | 0 errors, 0 warnings (320 files) |
| Playwright, Chromium + WebKit | 106 passed, 6 skipped (the same WebKit skips as 0.1.0), 0 failed |

Benchmarks (AC-N1.1; WHOLE, UNISON, 8 voices, 2×, 48 kHz, 10 s; median of 5 runs; report only):

| Build | % of real time | µs per 128-sample block |
| --- | --- | --- |
| Native, macOS arm64 (`tools/bench/run_native.sh build`) | 5.11 % (runs 5.11/5.11/5.11/5.10/5.13) | 136.2 |
| WASM, Node 26 (`tools/bench/run_wasm.sh`) | 5.62 % (runs 5.63/5.61/5.62/5.62/5.62) | 149.9 |

0.1.0 measured 5.19 % and 5.74 % (§3 above).

Manual check (web): `npm run web` (with `VJP8_TEST=1` for the level hook) was driven by a script through memories 11–18 in WHOLE, preset A switched to SPLIT and to DUAL, and the stored SPLIT preset D and DUAL preset E. Every patch produced sound (peak RMS between −32 and −24 dBFS for a three-note chord), and the tooltips read `A 5.0 = 314 ms`, `LFO MOD 1.5 = ±32.3 cents` and `RATE 10.0 = 30.0 Hz` at those slider values. The standalone app (bundle version 0.1.1) was started and quit cleanly; its tooltips and output were not inspected. **No patch was judged by ear: the listening check is left to the owner.**

### Constants (`core/jp/constants.h`)

| Change | Constant | Value | Tag |
| --- | --- | --- | --- |
| removed | `kResExponent` | 1.5 | D |
| removed | `kLfoMinHz` | 0.05 Hz | SN |
| removed | `kLfoRatio` | 800 | D |
| removed | `kLfoDelayFade` | 0.2 s | D |
| removed | `kPadRiseMax` | 3.0 s | D |
| removed | `kXmodOct` | 3.0 octaves at full | SN, D |
| changed | `kTauSmoothLfoRate` | 0.150 → 0.0053 s (5.3 ms; set by the owner after step 15, in the review-cleanup PR #66, D-067) | SCH (superseded by the second pass) |
| new | `kOtaThreshold` | 0.12 (0.6 V of 5 V) | D (superseded by the second pass) |
| new | `kPotOhm` | 10 kΩ | SCH |
| new | `kPotDelayPullUpOhm` | 6.8 kΩ | SCH |
| new | `kPotLfoModBaseOhm`, `kPotLfoModLoadOhm` | 560 Ω, 4.7 kΩ | SCH |
| new | `kPotEnvModBaseOhm` | 560 Ω | SCH |
| new | `kPotEnvTimePullUpOhm` | 4.7 kΩ | SCH |
| new | `kLfoMaxHz` | 30 Hz | SN |
| new | `kLfoSpanOct` | 9.8 octaves | SCH |
| new | `kLfoDelayOct` | 9.8 octaves (4.5 ms at slider 0) | D (superseded by the second pass) |
| new | `kLfoRandomDraws` | 4 | D |
| new | `kLfoRandomScale` | 0.433 (σ 0.5, clipped) | D |
| new | `kVcaEnvThreshold` | 0.06 | D |
| new | `kPadRiseSeriesOhm`, `kPadRisePotOhm`, `kPadRiseFarad` | 3.3 kΩ, 500 kΩ, 2.2 µF | SCH |
| new | `kPadTaperBase` | 32.11 (15 % at the centre) | D |
| new | `kXmodOctAtFive` | 1.5 (3 octaves of swing at slider 5) | SN, D |
| retagged (PR #49) | `kEnvAttackRatio`, `kEnvDecayRatio` | 5000, 10000 (unchanged) | D → SN, exponential law SCH (superseded by the second pass) |

### Not run locally, left to CI on the pull request into `main`

As for 0.1.0, these run only in CI, which starts when the owner opens the pull request from `develop` into `main`:

- the Windows build, its ctest, pluginval and package;
- the Ubuntu build, its ctest, VST3 pluginval under xvfb, and the Linux Playwright run with AC-SC1 against the Linux baselines;
- the macOS universal build;
- the cross-OS AC-E1.3 comparison of the goldens (locally native = WASM on macOS);
- the WASM suite under Node 22;
- the AC-N1.1 benchmark limits, which are defined for the GitHub runner (the local numbers above are a report only).

### New §15.4 follow-ups a hardware owner can now measure

Measured with `tools/capture` (the capture protocol has the steps):

- **No firmware table between pot and DAC** (R-E16): the voltage at TP2 or a sample-and-hold output while VCF CUTOFF moves through 0, 2.5, 5, 7.5, 10.
- **Control-stage threshold and the law above it** (θ = 0.12, linear above): VCO LFO MOD at 1, 1.5, 2, 3, 5, 7, 10 with a square LFO; one sweep fits every depth.
- **Resonance law** (k = 3.8 × g(u)) and **HPF law** (linear in g(u)): noise sweeps at 0, 2.5, 5, 7.5, 10.
- **Envelope end points** (1 ms…5 s and 1 ms…10 s).
- **LFO rate span** (9.8 octaves below 30 Hz) and **LFO delay** span, onset threshold and fade shape (4.5 ms at slider 0, onset at 0.12 of the delay time, linear).
- **Cross-mod law** (g(u), anchored at 3 octaves at slider 5).
- **VCA LFO MOD depths and polarity** (dips on the LFO's negative half).
- **VCA envelope threshold** (0.06): a slow release against ENV-2 at TP7.
- **Random LFO distribution** (Gaussian, σ = 0.5, clipped).
- **Source-mix drive** (complementary voltages into two control stages).
- **VCF LFO depth** (3 octaves).
- **Pad rise time** (audio taper 15 % at the centre, τ 7 ms…1.1 s) at rise 0, 5 and 10.

## 0.1.2: performance pass

The native benchmark (AC-N1.1, SPEC §9.1) rose from 10.56 % of real time in 0.1.0 to 17.52 % in 0.1.1 on CI's Ubuntu runner, against a limit of 20 %. The performance pass of 0.1.2 (tracking issue #119) makes the engine cheaper **without changing a single output sample**: the AC-E1.3 goldens (`tests/golden/e13_renders.txt`) stayed bit-exact and no test expectation changed in any step. Step 01 profiled the benchmark (`tools/bench/profile.sh`, `docs/perf-profile.md`). Steps 02 and 03 compute the control-stage constants once and the laws that depend only on a half once per half instead of once per voice. Step 04 profiled again and listed the remaining candidates. Steps 05 to 08 run the per-sample work in two lanes of 128-bit SIMD (`core/jp/simd2.h`: SSE2, NEON, SIMD128 or plain doubles), each lane with the same IEEE operations in the same order as the scalar `fm::` functions: the VCF Newton step, the four VCF stages and the VCF cutoff of two voices at once, and both VCO frequencies of a voice at once. CI's full matrix ran on every step from 05 on, because only CI runs NEON and MSVC. Files, saved state, host parameters, MIDI and the UI do not change.

### Merged pull requests (tracking issue #119)

| Step | Issue | PR | Title |
| --- | --- | --- | --- |
| 01 | #120 | #125 | Profile the native benchmark: `tools/bench/profile.sh`, `docs/perf-profile.md` (no engine change, D-089) |
| 02 | #121 | #126 | Control-stage constants computed once (bit-exact, D-090) |
| 03 | #122 | #127 | Half-wide law values computed once per half (bit-exact, D-091) |
| 04 | #123 | #128 | Re-profile and list the remaining candidates (docs, D-092) |
| 05 | #129 | #136 | Two doubles per instruction: the VCF Newton step of two voices at once (bit-exact, D-094, D-095) |
| 06 | #130 | #137 | The VCF stages of two voices at once (bit-exact, D-096) |
| 07 | #131 | #138 | Both VCO frequencies of a voice at once (bit-exact, D-097) |
| 08 | #132 | #139 | The VCF cutoff of two voices at once (bit-exact, D-098) |

#133 (the release-tag check runs only on pull requests into `main`, D-093) changed only CI, so that a manual CI run on a branch or on `develop` tests every job. Step 09 (#124) is this pull request: the version raised to 0.1.2 (D-068 lists the places), the full local run and this report (D-099).

### Benchmarks

AC-N1.1 (WHOLE, UNISON, 8 voices, 2×, 48 kHz, 10 s; median of 5 runs; report only), on the Linux machine (Intel Core i7-4770, `vjp8-u24` image: Ubuntu 24.04, GCC 13.3, Node 22, Emscripten 6.0.13):

| Build | Before the pass | Now (`perf/release-0.1.2`) | Change |
| --- | --- | --- | --- |
| Native, GCC 13.3 (`tools/dev/docker.sh tools/bench/run_native.sh build`) | 23.88 %, 636.9 µs per 128-sample block | 14.21 % (runs 14.36/14.17/14.25/14.15/14.21), 378.8 µs | −258.1 µs per block (−40.5 %) |
| WASM, Node 22 (`tools/dev/docker.sh tools/bench/run_wasm.sh`) | 25.14 %, 670.3 µs per 128-sample block | 15.03 % (runs 15.03/15.10/15.03/14.98/14.97), 400.7 µs | −269.6 µs per block (−40.2 %) |

The native figure before the pass is the baseline of `docs/perf-profile.md` (`develop` at `25392d7`). That file has no WASM figure, so the WASM figure before the pass was measured in this run, on the same machine, from a worktree of `25392d7` with its own `tools/bench/run_wasm.sh`. The pass's target for this machine, at least 30 % less time per block than the step-01 baseline, is met on both builds.

For reference, CI's figures of 0.1.1 on the GitHub `ubuntu-24.04` runner (run 47779895584): native 17.52 %, WASM 17.61 % of real time (limits 20 % and 60 %). CI's figures for 0.1.2 come from the release pull request into `main`.

### Gate

`tools/dev/docker.sh tools/gate.sh` on `perf/release-0.1.2` (`develop` at de9556c plus the version change), the full gate without filters:

```
gate: Linux x86_64, perf/release-0.1.2 @ de9556c, jobs 8, shards 4
ui             PASS              3s
configure      PASS              1s
build          PASS            422s
ctest          PASS            210s  100% tests passed, 0 tests failed out of 6
pluginval      PASS              4s  100% tests passed, 0 tests failed out of 1
wasm-tests     PASS            323s  All tests passed (36814 assertions in 111 test cases, 4 shards)
web-build      PASS             19s
vitest         PASS              1s  Tests  18 passed (18)
svelte-check   PASS              5s  svelte-check found 0 errors and 0 warnings
e2e            PASS            277s  6 skipped 106 passed (4.6m)
gate: PASS in 728s
```

The goldens are unchanged (`git diff develop -- tests/golden` is empty). The AU pluginval run and the `darwin` screenshots run only on macOS and were not run in this step; CI runs them on the release pull request into `main`.

## 0.2.0: firmware pass

The owner's review of the v3.2 firmware (`docs/fw-review-2026-12-06.md`) found that the assign modes, the arpeggio and VCO-2 RANGE behaved differently on the instrument than VJP8 had them. The firmware pass of 0.2.0 (tracking issue #82) brings them in line, one rule per step, each with its spec edit, its tests and a decision (D-101 to D-111).

### Merged pull requests (tracking issue #82)

| Step | Issue | PR | What changed |
| --- | --- | --- | --- |
| 01 | #83 | #145 | Spec v1.6, the firmware review filed, the FW provenance tag, the key-CV span corrected (D-101) |
| 02 | #84 | #146 | A key that finds no voice in POLY 1, POLY 2 or UNISON waits and sounds when a voice frees, instead of being dropped (D-102) |
| 03 | #85 | #147 | POLY 1 takes the voice released longest ago (D-103) |
| 04 | #86 | #148 | POLY 2 takes the highest voice whose key is up, other tails release naturally (damped release removed), chord notes settle in pitch order within 8 ms (D-104) |
| 05 | #87 | #149 | SOLO keeps the sounding key; when it goes up, the lowest key still down takes over without a gate-on (D-105) |
| 06 | #88 | #150 | UNISON plays in groups of 1, 2, 4 or 8 voices, one group per key; a key-up silences its group (D-106) |
| 07 | #89 | #151 | The arpeggio note list comes from the voice slots: order played, chords in pitch order, 4 notes in SPLIT and DUAL, Hold replaces one note at a time (D-107) |
| 08 | #90 | #152 | Each arpeggio step plays the next voice in turn and its gate lasts the whole step (D-108) |
| 09 | #91 | #153 | The arpeggio plays no transposed note above the top key, MIDI 96 (D-109) |
| 10 | #92 | #154 | The arpeggio's internal clock runs freely; a new list's first step waits for the next tick (D-110) |
| 11 | #93 | #155 | VCO-2 RANGE follows the firmware table; file and state format 2 migrate version-1 B6 values (D-111) |
| 12 | #94 | #156 | The user guide describes the new behaviour; this section (docs only) |

### Golden hashes (AC-E1.3)

Only step 06 changed golden hashes: every UNISON render plays the chord 48-60-67, which now sounds 2 + 2 + 2 with two voices silent instead of 3 + 3 + 2. All other steps left `tests/golden/e13_renders.txt` unchanged.

| Render | Before | After (#150) |
| --- | --- | --- |
| slot1_unison | a2587aa8e8ee0b23 | 20261ed93307154f |
| slot2_unison | 2012f7239a12d5f3 | 6d6c45fb1984c317 |
| slot3_unison | 54715f64e8b79d43 | a3c5efa5d9e1aa0f |
| slot4_unison | 275eb76e52761edf | d474c3e6f240942b |
| slot5_unison | 7acd668e1deeac87 | f77b5840df119fcf |
| slot6_unison | ea0db677d2e24d13 | 62800eb5acd8da77 |
| slot7_unison | eaf2b2d9f9ac90e3 | 28df69e2b23669c3 |
| slot8_unison | 06a0a3b173887103 | 52c7a836da9cd9cb |

## 0.2.1: open points of the firmware pass

The 0.2.0 firmware pass left 32 open points, collected from its step reports and spec reviews (https://github.com/wiz4rd-de/VJP8/issues/82#issuecomment-7536329512). 0.2.1 (tracking issue #158) settles them: the spec goes to v1.7 with its stale texts and references corrected, FW joins the precedence rules, the VCO range term is recorded as a simplification, and the readings of the firmware pass are confirmed in DECISIONS.md. Three behaviours change: UNISON under Hold with a full list, a re-pressed list key under Hold, and SOLO, which is low-note priority again. The standalone's state store takes its baseline at creation, and AC-PL3 only reports on CI's macOS runner (#142). Decisions D-114 to D-123.

### The owner's decisions

The owner answered #158's questions on Dec 9, 2026 (https://github.com/wiz4rd-de/VJP8/issues/158#issuecomment-7548849005):

| # | Decision |
| --- | --- |
| A | In UNISON under Hold with a full list, a key that goes up gives its group to a new or waiting key, as POLY gives a held voice. UNISON's other Hold rules are tagged D, not FW, because the firmware review did not trace them. |
| B | A re-pressed key that is still in the list keeps its entry and retriggers its group; no second entry. |
| C | The VCO range term stays outside the DAC, recorded as a simplification with its cost stated (see the corrections below). |
| D | FW is an established source like SN, OM and SCH. For what the CPU decides (assignment, Hold, arpeggio) FW ranks above OM; for the analog circuit SN and SCH stay first. An observation of the owner on the original instrument ranks above an FW reading. |
| E | The readings of the firmware pass are confirmed as implemented; [21] (UNISON and SOLO keep the key-down arpeggio list) is tagged D, and [14] says SOLO takes the new key's velocity whenever its voice changes key without a gate-on. |
| F | AC-PL3's render load only reports on CI's macOS job; it stays a hard check on Linux, Windows and local Macs. |
| G | The state store takes its baseline when it is created or loaded. |

**SOLO:** on the original instrument, with a key held, a lower key takes over and a higher key does nothing, legato both ways; releasing the lower key returns the voice to the held key without a new attack. That is the owner's manual's low-note priority, so D-105 (0.2.0, #149) had read the firmware wrongly. Step 06b restores it (D-120, supersedes D-105), and the §15.4 SOLO-priority check is answered.

### Merged pull requests (tracking issue #158)

| Step | Issue | PR | What changed |
| --- | --- | --- | --- |
| 01 | #161 | #172 | Spec v1.7; stale texts and wrong references of the firmware pass corrected (docs only, D-114) |
| 02 | #162 | #173 | FW in the precedence rules, the established column and R-L2; the owner's observation ranks above FW (docs only, D-115) |
| 03 | #163 | #174 | The VCO range term recorded as a simplification of correction 2 (docs only, D-116) |
| 04 | #164 | #175 | The confirmed readings of the firmware pass recorded; R-A2's UNISON retrigger sentence sharpened (docs only, D-117) |
| 05 | #165 | #176 | UNISON under Hold: a full list gives a held key's group to a new or waiting key (D-118) |
| 06 | #166 | #177 | Under Hold, a re-pressed list key keeps its one entry (D-119) |
| 06b | #167 | #178 | SOLO is low-note priority again, as on the original instrument (D-120, supersedes D-105) |
| 07 | #168 | #179 | AC-A2.3 checks the level of every retriggered and every untouched voice (test only) |
| 07b | #169 | #180 | The state store takes its baseline at creation; AC-PL3 reports only on CI's macOS runner (D-121, D-122; also closed #142) |
| 08 | #170 | #181 | The user guide's arpeggio order per assign mode; perf-profile's `v.damped` note (docs only) |
| 09 | #171 | #182 | Version 0.2.1, the changelog section dated, this section (D-123) |

### Corrections the spec reviews made beyond the issue texts

- Step 03: the issue gave the range-term simplification's cost as ±1.2 cents at 2′. Computune's fitted slope also carries a τh share that does not reach the range term, so the worst case is ±2.0 cents at 2′ and ±1.0 cent at 16′ at 50 % voice variation (±1.2 and ±0.6 of it from S). Decision C stands; the owner still has to confirm the figure.
- Step 04: D-117's wording: the end of Hold spares an arpeggio pool only while a key of it is down, and RANDOM draws at most 256 times, the first draw included.
- Step 05: AC-A3.2 also checks that the takeover's gate-on starts from the voice's level; the test order was adjusted and AC-A2.1's UNISON+Hold block updated.
- Step 06: step 05's re-press check was updated and a dead duplicate-entry guard removed. A randomized event harness found no path that creates a duplicate list entry.
- Step 07b: a CI step prints AC-PL3's reported load into the macOS job log (ctest hides a passing test's output), and a new test posts a change straight after start.
- Step 08: the guide's HOLD and arpeggio sentence per assign mode, UNISON's full-list sentence (8 keys in WHOLE, 4 in SPLIT and DUAL) and the SOLO row (one voice in WHOLE).

### Golden hashes (AC-E1.3)

No golden hash changed in the series: no golden render uses Hold or SOLO. `tests/golden/e13_renders.txt` is the same as in 0.2.0 (`git diff v0.2.0 -- tests/golden` is empty).

### Gate

`tools/dev/docker.sh tools/gate.sh` on `release/0.2.1-readiness` (`develop` at bddcd55 plus the version change), the full gate without filters:

```
gate: Linux x86_64, release/0.2.1-readiness @ d36881e, jobs 8, shards 4
ui             PASS              2s
configure      PASS              1s
build          PASS            416s
ctest          PASS            220s  100% tests passed, 0 tests failed out of 6
pluginval      PASS              5s  100% tests passed, 0 tests failed out of 1
wasm-tests     PASS            329s  All tests passed (37897 assertions in 117 test cases, 4 shards)
web-build      PASS              4s
vitest         PASS              2s  Tests  18 passed (18)
svelte-check   PASS              6s  svelte-check found 0 errors and 0 warnings
e2e            PASS            275s  6 skipped 106 passed (4.6m)
gate: PASS in 706s
```

### Open points that need no action

- [8] POLY 2 used the release order in 0.2.0's step 03; its step 04 replaced it.
- [29] The factory recreation bank is not in the repository. It is migrated when it is loaded.
- [30] XMOD BELL's VCO-2 RANGE byte 206 → 207 is the same pitch.
- [31] The user guide's footer was fixed in the 0.2.0 version bump; this step raises it to 0.2.1 and spec v1.7.

### What only the other machine checks

This series ran on the Linux machine. Only macOS checks:

- AU pluginval: the Mac's gate and CI's macOS job on the release pull request into `main`.
- The `darwin` Playwright screenshots: only the Mac's gate. No UI look changed in the series (the only changes under `ui/` are the version in `ui/package.json` and `ui/package-lock.json`), so the `linux` and `darwin` baselines are untouched.
- AC-PL3's report-only path (D-122) and AC-F15.1's timing on the virtual runner (D-121): only CI's macOS job on the release pull request into `main` can confirm them, since every local machine asserts AC-PL3.

## 0.2.2: VSX-8

The owner released 0.2.2 as `develop` held it on Dec 21, 2026 (D-127) and moved the eight issues planned for it (#183 to #190) to milestone 0.2.3. Merged since 0.2.1:

| Pull request | Change |
|---|---|
| #195 | Panel look follows the original instrument (D-125) |
| #196 | Rename to VSX-8, identifiers included (D-124, spec v1.8) |
| #207 | Linux AC-SC1 screenshots from the `vsx8-u24` image |
| #206 | README: old `.vjp8` files still load; the old repository URL redirects |
| #209 | Panel moves are sent at the next frame or after 16 ms (D-126) |

Goldens: no hash changed (`git diff v0.2.1 -- tests/golden/e13_renders.txt` is empty; `test_goldens.cpp` changes only names). The `darwin` screenshots of AC-SC1 follow the new panel only after they are regenerated on the Mac, before the release pull request into `main` is merged.

## 0.2.3: the arpeggio under Hold, and cleanup

Milestone 0.2.3 is the eight issues moved out of 0.2.2 (D-127). The spec goes to v1.9. One behaviour changes: with HOLD on, the arpeggio's note list in UNISON and SOLO follows the rules of the voice lists (D-130). Decisions D-128 to D-131. Merged since 0.2.2:

| Pull request | Issues | Change |
|---|---|---|
| #217 | #184 to #190 | Spec, document and test cleanup; the restart of the arpeggio's voice turn is listed and tested (D-128), the UNISON group split stays a hardware check (D-129) |
| #218 | #183 | The arpeggio list in UNISON and SOLO under Hold: a re-pressed key keeps its place, a full list gives the place of the key that went up longest ago (D-130) |

This release step raises the version (D-131) and brings the README, the user guide, the licence list and the changelog up to date.

Goldens: no hash changed (`git diff v0.2.2 -- tests/golden` is empty).

### Gate

`tools/gate.sh` on `develop` at 573e315 plus the version and document changes, in an Ubuntu 24.04 container with the toolchain of `vsx8-u24` and the browsers of the Playwright 1.65.2 image:

```
gate: Linux x86_64, claude/project-thread-yc0xv7 @ 95e1d64, jobs 4, shards 2
ui             PASS              2s
configure      PASS             72s
build          PASS            458s
ctest          PASS            218s  100% tests passed, 0 tests failed out of 4
pluginval      PASS              5s  100% tests passed, 0 tests failed out of 1
wasm-tests     PASS            298s  All tests passed (38266 assertions in 119 test cases, 2 shards)
web-build      PASS             15s
vitest         PASS              1s  Tests  18 passed (18)
svelte-check   PASS              4s
e2e            PASS            345s  6 skipped 106 passed (5.7m)
gate: PASS in 897s
```

### What only the other machine checks

- AU pluginval: the Mac's gate and CI's macOS job on the release pull request into `main`.
- The `darwin` screenshots of AC-SC1: only the Mac's gate. They still show the panel from before D-125, because 0.2.2 was released without regenerating them, so this step of the Mac's gate fails until they are regenerated there. CI does not compare them. Nothing under `ui/` changed since 0.2.2 except the version numbers.

## 0.2.4: source mix

The owner heard the level drop when mixing both VCOs. SOURCE MIX drove the two level stages straight from the knob, which left each VCO at 43 % at the centre; the original has a shaping circuit in front of them, the VCO LEVEL shaper of the module controller. 0.2.4 (tracking issue #212) models it. The spec goes to v1.10. Decisions D-132 to D-135.

- **Law (R-E6, D-132):** each VCO plays at 68 % at the centre, and the power sum of the two stays within 1.1 dB over the travel. AC-E6.1 has the new gains; AC-E6.2 is new and pins the shaper.
- **Default bank (D-133):** PAD, BASS and XMOD BELL move their SOURCE MIX byte, and two user-guide recipes their knob position, so the balance between the VCOs stays as it was. The patches that mix both VCOs come out 1.6 to 4 dB louder; this is accepted, and more than 8 dB of headroom remain.
- **User patches** are not converted: with the knob away from its ends they get up to about 4 to 5 dB louder and drive the filter a little harder.
- **Files, state and host parameters** are unchanged.

### Merged pull requests (tracking issue #212)

| Step | Issue | PR | What changed |
| --- | --- | --- | --- |
| 01 | #213 | #221 | SOURCE MIX through the VCO LEVEL shaper; spec, tests and goldens (D-132, supersedes D-051) |
| 02 | #214 | #230 | Default bank and recipes keep their VCO balance; goldens (D-133) |
| 03 | #215 | #231 | The review `docs/source-mix-review-2026-12-21.md`, the user guide, the VCO-2 FINE TUNE dead zone recorded and not modelled, spec v1.10 (docs only, D-134) |

Step 04 (#216) raises the version, dates the changelog section and adds this section (D-135).

### Golden hashes (AC-E1.3)

16 of the 18 hashes changed since 0.2.3 (`git diff v0.2.3 -- tests/golden`); native and WASM agree. INIT's two (`slot1_poly1`, `slot1_unison`) are unchanged, because INIT plays VCO-1 alone. SYNC LEAD's two changed although it plays VCO-2 alone: each render starts 0.1 s after the patch change, while the knob's move from INIT's end is still settling. The difference to 0.2.3 peaks at about −110 dBFS in both renders and then falls to single float steps. A second, smaller cause remains after settling: at SOURCE MIX 10 VCO-1's gain is now about −213 dB instead of exactly 0, which alone changes a few samples by one float step.

### Gate

`tools/gate.sh` without filters on c455b98 (`develop` at d2558a1 plus the version and document changes), in an Ubuntu 24.04 cloud container with the gate's toolchain installed natively. The commit after it changes only this report; after that one, only the licence and document tests ran again.

```
gate: Linux x86_64, claude/project-thread-a2ff9j @ c455b98, jobs 4, shards 2
ui             PASS              3s
configure      PASS              1s
build          PASS            548s
ctest          PASS            278s  100% tests passed, 0 tests failed out of 4
pluginval      PASS              5s  100% tests passed, 0 tests failed out of 1
wasm-tests     PASS            393s  All tests passed (38286 assertions in 120 test cases, 2 shards)
web-build      PASS              5s
vitest         PASS              1s  Tests  18 passed (18)
svelte-check   PASS              6s
e2e            PASS            352s  6 skipped 106 passed (5.8m)
gate: PASS in 916s
```

### Benchmark (§9.1, AC-N1.1)

`tools/bench` in the same container (4 cores of an Intel Xeon at 2.10 GHz, GCC 13.3), 14 runs of the native benchmark for 0.2.4 and for 0.2.3, in alternation. Each run reports the median of 5:

| Version | Median of the 14 runs | Range of the 14 runs |
| --- | --- | --- |
| 0.2.3 | 12.1 % of real time | 11.4 to 13.8 % |
| 0.2.4 | 12.9 % of real time | 11.5 to 16.4 % |

The host's own noise is larger than the difference, so a small extra cost of the shaper is likely but not pinned down: it adds two solves per half and control step. Every run is under the limit of 20 %, which AC-N1.1 defines for GitHub's `ubuntu-24.04` runner; CI checks it there on the release pull request. The WASM benchmark was not run.

### Open hardware check (§15.4)

The gains are calculated from the schematics, not measured on an instrument, and the shaper's diode constants are decided (D). §15.4 therefore keeps the check: the VCO-1 and VCO-2 levels at SOURCE MIX 0, 2.5, 5, 7.5 and 10. On a board of S/N 202100 up, IC2 pins 1 and 7 should read about 3.24 V and 3.29 V at the knob's centre.

### What was not run

- **macOS:** AU pluginval (the Mac's gate, and CI's macOS job on the release pull request) and the `darwin` screenshots of AC-SC1 (only the Mac's gate). The `darwin` baselines still show the panel from before D-125 (see the 0.2.3 section). Nothing under `ui/` changed since 0.2.3 except the version numbers.
- **CI:** the full matrix (macOS, Windows, Ubuntu, WASM) did not run on this series. It runs on the release pull request into `main`.
