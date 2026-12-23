# VSX-8

VSX-8 is an eight-voice virtual-analog polysynth that reproduces the sound and the front-panel workflow of the Roland Jupiter-8. One engine and one UI run in three builds: a standalone desktop app, a VST3/AU instrument plugin and a locally hosted web page.

How to play and program it: [docs/USER_GUIDE.md](docs/USER_GUIDE.md).

## What it is

- **Two halves, eight voices.** Upper (voices 1–4) and Lower (voices 5–8) each have their own LFO, noise source and patch, which gives the WHOLE, SPLIT and DUAL key modes.
- **One voice:** two VCOs with hard sync and cross-modulation → mixer → high-pass filter → four-stage resonant low-pass (−24 dB and −12 dB outputs) → VCA, with two envelopes. As on the original, the filter does not self-oscillate.
- **Playing:** SOLO, UNISON, POLY 1 and POLY 2 assign modes; Hold; an arpeggio (UP, DOWN, U&D, RANDOM over 1–4 octaves, with MIDI clock sync).
- **Memory:** 64 patch memories (`11`–`88`) and 8 patch presets (A–H), a bank manager, and JSON patch and bank files (`.vsx8`, `.vsx8bank`). Files saved as `.vjp8` and `.vjp8bank` before the rename still load (D-124).
- **Tuning:** a modelled auto-tune (computune) corrects the modelled VCO errors, with adjustable per-voice variation.
- **Input:** MIDI, the computer keyboard, or a DAW.
- **Deterministic:** the same input renders bit-identically on every platform and in WebAssembly.
- **Offline:** no network access, accounts or telemetry.

The engine is a circuit model, not a clone of one particular unit or a bit-exact emulation. It is "exact where Roland is exact, parametric where the record is soft": every engine constant is tagged with its provenance (service notes, owner's manual, schematics, firmware, or decided). Every decided constant is one named value in `core/jp/constants.h`, so a later measurement on hardware can replace it without touching logic (SPEC §15.4).

VSX-8 ships its own default bank of seven original patches. It does not ship Roland's factory patches.

## Builds and platforms

| Build | Formats | Platforms |
| --- | --- | --- |
| Desktop | Standalone, VST3, AU | macOS 13+ (universal binary) |
| Desktop | Standalone, VST3 | Windows 10 22H2+ / 11 x64 |
| Desktop | Standalone, VST3 | Ubuntu 24.04 x64 with webkit2gtk-4.1 |
| Web | Locally hosted page | Chrome and Edge with Web MIDI; Safari 17+ with the computer keyboard only |

## Tech stack

- **`vsx8_core`:** a C++17 static library with no JUCE dependency that owns all synth and panel state. The plugin and the web build use it unchanged.
- **Plugin and standalone:** JUCE 9 `AudioProcessor` with a `WebBrowserComponent` editor.
- **UI:** Svelte 5 and TypeScript, one bundle for all builds.
- **Web:** the core compiled with Emscripten and run in a Wasm Audio Worklet.
- **Tests:** Catch2 for the core (natively and under WASM in Node 22), Vitest for the keyboard map, the display, the layout and the theme contrast, Playwright for the UI (Chromium and WebKit), pluginval for the plugin formats.

## Building and testing

### Prerequisites

| For | You need |
| --- | --- |
| Everything | CMake 3.25 or newer, a C++17 compiler (Xcode command-line tools on macOS, Visual Studio 2022 on Windows, GCC or Clang on Linux), Python 3, Git; Ninja is optional everywhere, including `tools/wasm_tests.sh` |
| Plugin and standalone | The JUCE submodule; on Ubuntu 24.04 the packages that `tools/ci/linux_deps.sh` installs (webkit2gtk-4.1, ALSA, X11, …) |
| UI and web page | Node.js 22 or newer with npm |
| WASM build and tests | [Emscripten](https://emscripten.org) 6.0.13, activated (`source <emsdk>/emsdk_env.sh`; the scripts also look in `~/emsdk`) |
| pluginval (`tools/pluginval.sh`) | Network access, `curl` and `unzip`: the script downloads pluginval into `tools/pluginval/` on first use |
| Plugin on Windows | Network access at the first configure: CMake downloads the WebView2 SDK (Microsoft.Web.WebView2 1.0.3485.44, checked by its SHA-256) from nuget.org into the build directory; offline, set `-DJUCE_WEBVIEW2_PACKAGE_LOCATION=<folder>` to a folder holding that NuGet package |

On Windows, run the commands below in Git Bash.

On a Linux machine that is not Ubuntu 24.04, `tools/dev/Dockerfile` gives the same toolchain as CI's Ubuntu jobs: the packages of `tools/ci/linux_deps.sh`, Node.js 22, Emscripten 6.0.13 and Playwright's Chromium and WebKit. `tools/dev/docker.sh build` builds the image (`vsx8-u24`). After that, `tools/dev/docker.sh <command>` runs any command below in the checkout as your user, and `tools/dev/docker.sh` alone opens a shell. The container starts Xvfb, so the plugin tests, pluginval and Playwright need no display wrapper. Run the JUCE submodule step below on the host. The script's header lists its options: worktrees, host networking for `npm run web`, and the plugin copy in `~/.vst3`.

### Get the code

```sh
git clone --recurse-submodules https://github.com/wiz4rd-de/VSX-8.git
cd VSX-8
# or, in an existing clone: git submodule update --init
```

### Desktop: core, plugin, standalone app and their tests

These are the commands CI runs on macOS, Windows and Ubuntu (SPEC §15.1, AC-B1). They use CMake's default generator for the platform (Makefiles on macOS and Linux, Visual Studio on Windows); `--config Release` and `-C Release` select the build type of multi-config generators and are harmless elsewhere. The plugin editor embeds the UI bundle, so `ui/dist` is built first (see [Build order](#build-order-and-the-ui-bundle)).

```sh
npm ci --prefix ui
npm run build --prefix ui
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVSX8_BUILD_PLUGIN=ON -DVSX8_BUILD_TESTS=ON
cmake --build build --config Release --parallel 4
tools/ci/run_with_display.sh ctest --test-dir build -C Release --output-on-failure -LE "pluginval|benchmark"
tools/ci/run_with_display.sh ctest --test-dir build -C Release --output-on-failure -L pluginval
```

- `--parallel 4` runs four compile jobs. Raise it to suit your machine (for example `--parallel 8`); a bare `--parallel` with the Makefile generator starts an unbounded `make -j`.
- **macOS universal binary.** CI's macOS job sets the environment variable `CMAKE_OSX_ARCHITECTURES="arm64;x86_64"` for the configure step, which makes every target universal; the configure line itself is the same on every OS. Without it the build is for the Mac's own architecture only. To build the universal binary locally, configure a fresh build directory with the variable set (CMake reads it only on the first configure):

  ```
  CMAKE_OSX_ARCHITECTURES="arm64;x86_64" cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVSX8_BUILD_PLUGIN=ON -DVSX8_BUILD_TESTS=ON
  ```

  Check the result with `lipo -archs build/plugin/VSX8_artefacts/Release/Standalone/VSX-8.app/Contents/MacOS/VSX-8`.
- `ctest` runs the Catch2 suite (`core`: every engine, assignment, panel and file criterion and the golden renders; a few minutes), the plugin criteria that need the real `AudioProcessor` (`plugin`), the Python licence, branding and README checks (`licence`), pluginval on the VST3 and, on macOS, the AU (`AC-PL1_pluginval_VST3`, `AC-PL1_pluginval_AU`; label `pluginval`) and the native benchmark (`AC-N1.1_benchmark`; label `benchmark`, report only). CI runs them in the two steps above and the benchmark with its limit (see [Benchmarks](#benchmarks)); a plain `ctest --test-dir build -C Release` runs all of them, `-LE pluginval` leaves out the pluginval runs and their download.
- `tools/ci/run_with_display.sh` runs its command under `xvfb-run` on Linux when there is no display (a headless Ubuntu machine or CI), and directly everywhere else.
- `tools/pluginval.sh` (run by the `pluginval` tests) downloads pluginval 1.0.4 with `curl` and unpacks it with `unzip` into `tools/pluginval/` (not committed), so its first run needs network access; it then validates at strictness 5.
- The bundles are in `build/plugin/VSX8_artefacts/Release/` (`Standalone/`, `VST3/`, `AU/`); JUCE also copies the plugins into the user's plug-in folders.
- To build only the core library and its tests (no JUCE submodule, no Node), leave out `-DVSX8_BUILD_PLUGIN=ON` and the two `npm` lines. Adding `-G Ninja` to the configure line gives faster builds where Ninja and the compiler are on the path.

The same Catch2 suite compiled with Emscripten and run in Node (the emcc build):

```sh
tools/wasm_tests.sh
```

It configures `build-wasm` with `emcmake` and CMake's default generator; to use Ninja instead, set `CMAKE_GENERATOR=Ninja` before `build-wasm` is first configured. `VSX8_JOBS` sets its parallel build level (default 4). Arguments are passed to the Catch2 test binary.

#### Build order and the UI bundle

The desktop build embeds every file in `ui/dist` except the web core (`vsx8.wasm`, `vsx8.js`), so build the UI bundle before the plugin. Whenever `ui/dist` changes afterwards (for example when the web page section below rebuilds it with the WASM core), the next `cmake --build` prints `GLOB mismatch!` and re-runs the configure step once before it builds: this is expected, and the plugin then embeds the new bundle.

### Web page

```sh
web/build.sh                  # the core with Emscripten: ui/public/vsx8.wasm and its loader vsx8.js
npm ci --prefix ui
npm run build --prefix ui     # the production bundle in ui/dist, with the WASM core
npm run web                   # Vite dev server on http://localhost:5173
```

`npm run web` uses port 5173 and stops if it is taken; for another port pass it through to Vite, for example `npm --prefix ui run web -- --port 5180` (the cross-origin isolation headers are set on any port).

The page needs cross-origin isolation (`Cross-Origin-Opener-Policy: same-origin`, `Cross-Origin-Embedder-Policy: require-corp`). The dev server sets both headers, and so does `npm run preview`, which serves `ui/dist`. `-DVSX8_BUILD_WEB=ON` makes the CMake build run `web/build.sh` and the bundle build.

UI tests (CI runs them on Ubuntu; `--with-deps` installs the browsers' system libraries on Linux):

```sh
npm test --prefix ui                                                   # Vitest (keyboard map, display, layout, theme contrast)
npm run check --prefix ui                                              # svelte-check (types)
npx --prefix ui playwright install --with-deps chromium webkit
tools/ci/run_with_display.sh npm run e2e --prefix ui                   # Playwright, Chromium and WebKit
```

Playwright starts its own test servers on ports 5173 and 5174; `VSX8_PW_PORT=<port>` moves them to `<port>` and `<port> + 1`.

### Benchmarks

```sh
tools/bench/run_native.sh build --enforce     # needs the build directory configured above
tools/bench/run_wasm.sh --enforce             # the same benchmark compiled with emcc, in Node
```

Each prints the five runs, the median as a percentage of real time and the microseconds per 128-sample block (SPEC §9.1, AC-N1.1). `--enforce` fails above the CI limits (native 20 %, WASM 60 %, defined for the GitHub `ubuntu-24.04` runner); without it they only report.

`tools/bench/profile.sh` profiles the native benchmark with Linux `perf` on the host; its header says how to build `build-prof/` for it. The results of the 0.1.2 performance pass are in `docs/perf-profile.md`.

### Comparing with hardware

`tools/capture/` turns the measurement protocol of SPEC §15.4 into MIDI files and a results table, and compares a hardware unit's recordings with the model using the analysis code of the engine tests:

```sh
cmake --build build --config Release --target vsx8_capture
python3 tools/capture/protocol.py                     # build/capture: midi/, protocol.mid, results.csv template
python3 tools/capture/analyze.py --recordings <dir>   # <dir>/NN-<step>.wav, 96 kHz / 24 bit, Upper output
```

### Release packages

CI (SPEC §15.1) packages the builds with `tools/ci/package_desktop.sh <build dir> <macOS|Windows|Ubuntu>` and `tools/ci/package_web.sh` into `dist/vsx8-<VERSION>-<platform>.zip`; `tools/ci/smoke_linux.sh <dir>` and `tools/ci/smoke_web.sh <dir>` smoke-test the published Linux and web packages, where `<dir>` is a directory holding `vsx8-<VERSION>-Ubuntu.zip` or `vsx8-<VERSION>-Web.zip` (for example `dist`). `smoke_linux.sh` needs Linux with Xvfb and the network access of `tools/pluginval.sh`; `smoke_web.sh` uses Playwright's Chromium from the UI's dev dependencies.

## Repository

| File | Purpose |
| --- | --- |
| [`SPEC.md`](SPEC.md) | The product spec and single source of truth |
| [`KICKOFF.md`](KICKOFF.md) | The prompt for the autonomous build: how to work, the definition of done, the final report |
| [`.claude/`](.claude) | Claude Code setup for the build: Claude Opus 5.5 at `high` effort, plus two Claude Fable 5.2 agents that review each slice against the spec and take over stuck slices |

Alongside the spec: `PLAN.md` (slices mapped to requirement IDs), `DECISIONS.md` (every choice the spec leaves open, every conflict and every retuned constant), `REPORT.md` (results and known gaps, written when the build is complete), `CHANGELOG.md` (what each release offers and what changed since the one before), `docs/LICENSES.md` (third-party licences), `docs/STATE.md` (the saved state's format), the reviews of the spec against the service notes (`docs/sn-review-2026-12-05.md`) and the firmware (`docs/fw-review-2026-12-06.md`), the review of the source mix (`docs/source-mix-review-2026-12-21.md`), and the source tree recommended in SPEC §14: `core/`, `plugin/`, `ui/`, `web/`, `tests/`, `banks/`, `tools/` and `third_party/JUCE`.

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

Every acceptance criterion in SPEC §13 is an automated test with its ID (for example `AC-E8.1`) in the test name. Core criteria run natively and under WASM with identical expectations. Most criteria run locally. From a Linux machine, the macOS and Windows builds, AU, the cross-OS comparison of the golden renders and the benchmark thresholds run only in CI on GitHub Actions.

## Branches and releases

The full rules are in SPEC §15.1.

- **`develop`** is the integration branch. Work happens on short-lived branches cut from it, and every pull request targets `develop`. A pull request is opened only when the full local test suite is green on its branch: `tools/gate.sh` runs all of it (on Linux in the image above: `tools/dev/docker.sh tools/gate.sh`) and writes one log per step to `build-gate-logs/`. CI does not run on these branches or pull requests.
- **`main`** holds releases. It receives only release pull requests, opened once everything has passed locally on `develop`. Every pull request, into `develop` or `main`, is squash-merged. A release is a pull request from `develop` into `main`; after it is merged, the Release workflow cuts `develop` again from the released commit, so the next release pull request does not conflict. In a local clone, follow with `git fetch --prune && git checkout -B develop origin/develop`. The release pull request runs the whole CI matrix (macOS, Windows, Ubuntu, WASM): every acceptance criterion, the licence check and the benchmarks. It also builds the release packages.
- **Merging into `main`** publishes the packages that pull request built as a GitHub Release tagged `v<VERSION>`, with `CHANGELOG.md`'s section for that version as its notes, then smoke-tests them. Nothing is rebuilt or re-tested after the merge, and each release needs a new `VERSION`.

## Licensing

VSX-8's own code is released under the MIT licence ([LICENSE](LICENSE)). Third-party components keep their own licences, listed in [docs/LICENSES.md](docs/LICENSES.md); in particular JUCE is not covered by the MIT licence, and anyone building VSX-8 from source needs their own JUCE licence. The spec's rules for third-party code (SPEC §7.9):

- JUCE 9 is used under its free Starter licence, as an unmodified git submodule.
- Nothing under a copyleft licence is linked or shipped. pluginval (GPL-3) is downloaded by CI as a separate tool and never enters the repository.
- A licence check fails the build if a tracked first-party file contains the full title of either GNU licence.
- The fonts (Barlow Condensed, Oswald) are bundled under the SIL Open Font License 1.1.

## Trademarks

Roland, JUPITER and Jupiter-8 are trademarks of Roland Corporation. VSX-8 is an independent project, not affiliated with or endorsed by Roland. It contains no Roland code, images, text or factory patches; the engine's constants are numbers taken from Roland's published service notes and owner's manual. The product, the plugin metadata and the UI carry only the name VSX-8. The project was called VJP8 up to 0.2.1 (D-124); the old repository URL `github.com/wiz4rd-de/VJP8` redirects here.
