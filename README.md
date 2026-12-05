# VJP8

VJP8 is an eight-voice virtual-analog polysynth that reproduces the sound and the front-panel workflow of the Roland Jupiter-8. One engine and one UI run in three builds: a standalone desktop app, a VST3/AU instrument plugin and a locally hosted web page.

## What it is

- **Two halves, eight voices.** Upper (voices 1–4) and Lower (voices 5–8) each have their own LFO, noise source and patch, which gives the WHOLE, SPLIT and DUAL key modes.
- **One voice:** two VCOs with hard sync and cross-modulation → mixer → high-pass filter → four-stage resonant low-pass (−24 dB and −12 dB outputs) → VCA, with two envelopes. As on the original, the filter does not self-oscillate.
- **Playing:** SOLO, UNISON, POLY 1 and POLY 2 assign modes; Hold; an arpeggio (UP, DOWN, U&D, RANDOM over 1–4 octaves, with MIDI clock sync).
- **Memory:** 64 patch memories (`11`–`88`) and 8 patch presets (A–H), a bank manager, and JSON patch and bank files (`.vjp8`, `.vjp8bank`).
- **Tuning:** a modelled auto-tune (computune) corrects the modelled VCO errors, with adjustable per-voice variation.
- **Input:** MIDI, the computer keyboard, or a DAW.
- **Deterministic:** the same input renders bit-identically on every platform and in WebAssembly.
- **Offline:** no network access, accounts or telemetry.

The engine is a circuit model, not a clone of one particular unit or a bit-exact emulation. It is "exact where Roland is exact, parametric where the record is soft": every engine constant is tagged with its provenance (service notes, owner's manual, schematics, or decided). Every decided constant is one named value in `core/jp/constants.h`, so a later measurement on hardware can replace it without touching logic (SPEC §15.4).

VJP8 ships its own default bank of seven original patches. It does not ship Roland's factory patches.

## Builds and platforms

| Build | Formats | Platforms |
| --- | --- | --- |
| Desktop | Standalone, VST3, AU | macOS 13+ (universal binary) |
| Desktop | Standalone, VST3 | Windows 10 22H2+ / 11 x64 |
| Desktop | Standalone, VST3 | Ubuntu 24.04 x64 with webkit2gtk-4.1 |
| Web | Locally hosted page | Chrome and Edge with Web MIDI; Safari 17+ with the computer keyboard only |

## Tech stack

- **`vjp8_core`:** a C++17 static library with no JUCE dependency that owns all synth and panel state. The plugin and the web build use it unchanged.
- **Plugin and standalone:** JUCE 9 `AudioProcessor` with a `WebBrowserComponent` editor.
- **UI:** Svelte 5 and TypeScript, one bundle for all builds.
- **Web:** the core compiled with Emscripten and run in a Wasm Audio Worklet.
- **Tests:** Catch2 for the core (natively and under WASM in Node 22), Vitest for the keyboard map, Playwright for the UI (Chromium and WebKit), pluginval for the plugin formats.

## Building and testing

### Prerequisites

| For | You need |
| --- | --- |
| Everything | CMake 3.25 or newer, a C++17 compiler (Xcode command-line tools on macOS, Visual Studio 2022 on Windows, GCC or Clang on Linux), Python 3, Git; Ninja is optional |
| Plugin and standalone | The JUCE submodule; on Ubuntu 24.04 the packages that `tools/ci/linux_deps.sh` installs (webkit2gtk-4.1, ALSA, X11, …) |
| UI and web page | Node.js 22 or newer with npm |
| WASM build and tests | [Emscripten](https://emscripten.org) 6.0.13, activated (`source <emsdk>/emsdk_env.sh`; the scripts also look in `~/emsdk`) |

On Windows, run the commands below in Git Bash.

### Get the code

```sh
git clone --recurse-submodules https://github.com/wiz4rd-de/VJP8.git
cd VJP8
# or, in an existing clone: git submodule update --init
```

### Desktop: core, plugin, standalone app and their tests

These are the commands CI runs on macOS, Windows and Ubuntu (SPEC §15.1, AC-B1). They use CMake's default generator for the platform (Makefiles on macOS and Linux, Visual Studio on Windows); `--config Release` and `-C Release` select the build type of multi-config generators and are harmless elsewhere. The plugin editor embeds the UI bundle, so `ui/dist` is built first.

```sh
npm ci --prefix ui
npm run build --prefix ui
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVJP8_BUILD_PLUGIN=ON -DVJP8_BUILD_TESTS=ON
cmake --build build --config Release --parallel
tools/ci/run_with_display.sh ctest --test-dir build -C Release --output-on-failure
tools/ci/run_with_display.sh tools/pluginval.sh build VST3
tools/pluginval.sh build AU          # macOS only
```

- `ctest` runs the Catch2 suite (`core`: every engine, assignment, panel and file criterion and the golden renders; a few minutes), the plugin criteria that need the real `AudioProcessor` (`plugin`) and the Python licence, branding and README checks (`licence`).
- `tools/ci/run_with_display.sh` runs its command under `xvfb-run` on Linux when there is no display (a headless Ubuntu machine or CI), and directly everywhere else.
- `tools/pluginval.sh` downloads pluginval 1.0.4 into `tools/pluginval/` (not committed) and validates at strictness 5.
- The bundles are in `build/plugin/VJP8_artefacts/Release/` (`Standalone/`, `VST3/`, `AU/`); JUCE also copies the plugins into the user's plug-in folders.
- To build only the core library and its tests (no JUCE submodule, no Node), leave out `-DVJP8_BUILD_PLUGIN=ON` and the two `npm` lines. Adding `-G Ninja` to the configure line gives faster builds where Ninja and the compiler are on the path.

The same Catch2 suite compiled with Emscripten and run in Node (the emcc build):

```sh
tools/wasm_tests.sh
```

### Web page

```sh
web/build.sh                  # the core with Emscripten: ui/public/vjp8.wasm and its loader vjp8.js
npm ci --prefix ui
npm run build --prefix ui     # the production bundle in ui/dist, with the WASM core
npm run web                   # Vite dev server on http://localhost:5173
```

The page needs cross-origin isolation (`Cross-Origin-Opener-Policy: same-origin`, `Cross-Origin-Embedder-Policy: require-corp`). The dev server sets both headers, and so does `npm run preview`, which serves `ui/dist`. `-DVJP8_BUILD_WEB=ON` makes the CMake build run `web/build.sh` and the bundle build.

UI tests (CI runs them on Ubuntu; `--with-deps` installs the browsers' system libraries on Linux):

```sh
npm test --prefix ui                                                   # Vitest (keyboard map, display, theme contrast)
npm run check --prefix ui                                              # svelte-check (types)
npx --prefix ui playwright install --with-deps chromium webkit
tools/ci/run_with_display.sh npm run e2e --prefix ui                   # Playwright, Chromium and WebKit
```

Playwright starts its own test servers on ports 5173 and 5174; `VJP8_PW_PORT=<port>` moves them to `<port>` and `<port> + 1`.

### Benchmarks

```sh
tools/bench/run_native.sh build --enforce     # needs the build directory configured above
tools/bench/run_wasm.sh --enforce             # the same benchmark compiled with emcc, in Node
```

Each prints the five runs, the median as a percentage of real time and the microseconds per 128-sample block (SPEC §9.1, AC-N1.1). `--enforce` fails above the CI limits (native 20 %, WASM 60 %, defined for the GitHub `ubuntu-24.04` runner); without it they only report.

### Comparing with hardware

`tools/capture/` turns the measurement protocol of SPEC §15.4 into MIDI files and a results table, and compares a hardware unit's recordings with the model using the analysis code of the engine tests:

```sh
cmake --build build --config Release --target vjp8_capture
python3 tools/capture/protocol.py                     # build/capture: midi/, protocol.mid, results.csv template
python3 tools/capture/analyze.py --recordings <dir>   # <dir>/NN-<step>.wav, 96 kHz / 24 bit, Upper output
```

### Release packages

CI (SPEC §15.1) packages the builds with `tools/ci/package_desktop.sh <build dir> <macOS|Windows|Ubuntu>` and `tools/ci/package_web.sh` into `dist/vjp8-<VERSION>-<platform>.zip`; `tools/ci/smoke_linux.sh` and `tools/ci/smoke_web.sh` smoke-test the published Linux and web packages.

## Repository

| File | Purpose |
| --- | --- |
| [`SPEC.md`](SPEC.md) | The product spec (v1.3) and single source of truth |
| [`KICKOFF.md`](KICKOFF.md) | The prompt for the autonomous build: how to work, the definition of done, the final report |
| [`.claude/`](.claude) | Claude Code setup for the build: Claude Opus 5.5 at `high` effort, plus two Claude Fable 5.2 agents that review each slice against the spec and take over stuck slices |

Alongside the spec: `PLAN.md` (slices mapped to requirement IDs), `DECISIONS.md` (every choice the spec leaves open, every conflict and every retuned constant), `REPORT.md` (results and known gaps, written when the build is complete), `docs/LICENSES.md`, `docs/STATE.md`, and the source tree recommended in SPEC §14: `core/`, `plugin/`, `ui/`, `web/`, `tests/`, `banks/`, `tools/` and `third_party/JUCE`.

### Reading the spec

| Section | Covers |
| --- | --- |
| Preface | Where each engine constant comes from, and the precedence rule when numbers collide |
| §1–§3 | Overview, glossary, actors |
| §4 | Data model: patch layout, presets, settings, files, state, host parameters |
| §5–§6 | Screens and user flows (F-1 to F-15) |
| §7 | Rules: sound engine, voice assignment, MIDI, panel, persistence, keyboard, UI, licensing |
| §8–§12 | Edge cases, non-functional requirements, external services, visual direction, out of scope |
| §13 | Acceptance criteria, and which run locally and which only in CI |
| §14 | What the implementer decides |
| §15 | Delivery: how it is run, web hosting, default bank, follow-ups that need hardware |

## Testing

Every acceptance criterion in SPEC §13 is an automated test with its ID (for example `AC-E8.1`) in the test name. Core criteria run natively and under WASM with identical expectations. Most criteria run locally. The macOS and Windows builds, AU, the cross-OS comparison of the golden renders and the benchmark thresholds run only in CI on GitHub Actions.

## Branches and releases

The full rules are in SPEC §15.1.

- **`develop`** is the integration branch. Work happens on short-lived branches cut from it, and every pull request targets `develop`. A pull request is opened only when the full local test suite is green on its branch. CI does not run on these branches or pull requests.
- **`main`** holds releases. It receives only pull requests from `develop`, opened once everything has passed locally. That pull request runs the whole CI matrix (macOS, Windows, Ubuntu, WASM): every acceptance criterion, the licence check and the benchmarks. It also builds the release packages.
- **Merging into `main`** publishes the packages that pull request built as a GitHub Release tagged `v<VERSION>`, then smoke-tests them. Nothing is rebuilt or re-tested after the merge, and each release needs a new `VERSION`.

## Licensing

VJP8 has no licence file yet. The spec's rules for third-party code (SPEC §7.9):

- JUCE 9 is used under its free Starter licence, as an unmodified git submodule.
- Nothing under a copyleft licence is linked or shipped. pluginval (GPL-3) is downloaded by CI as a separate tool and never enters the repository.
- A licence check fails the build if a tracked first-party file contains the full title of either GNU licence.
- The fonts (Barlow Condensed, Oswald) are bundled under the SIL Open Font License 1.1.

## Trademarks

Roland, JUPITER and Jupiter-8 are trademarks of Roland Corporation. VJP8 is an independent project, not affiliated with or endorsed by Roland. It contains no Roland code, images, text or factory patches; the engine's constants are numbers taken from Roland's published service notes and owner's manual. The product, the plugin metadata and the UI carry only the name VJP8.
