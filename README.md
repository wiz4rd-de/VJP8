# VJP8

VJP8 is an eight-voice virtual-analog polysynth that reproduces the sound and the front-panel workflow of the Roland Jupiter-8. One engine and one UI run in three builds: a standalone desktop app, a VST3/AU instrument plugin and a locally hosted web page.

> **Status: specification stage.** This repository holds the product spec and the kickoff prompt for an autonomous build. There is no code yet. The build commands below are the ones the spec requires; they will be replaced with tested commands once the build lands.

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

## Building (planned)

The spec (§15.1, §15.2) requires these entry points. Exact commands and prerequisites will be documented here once the build exists.

```sh
git clone --recurse-submodules https://github.com/wiz4rd-de/VJP8.git

# Desktop: CMake >= 3.25 with the options VJP8_BUILD_PLUGIN, VJP8_BUILD_WEB, VJP8_BUILD_TESTS
cmake -B build -DVJP8_BUILD_PLUGIN=ON -DVJP8_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build

# Web: compile the core to ui/public/vjp8.wasm, then serve it on http://localhost:5173
web/build.sh
npm run web
```

The web page needs cross-origin isolation (`Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`). The dev server and `vite preview` set both headers.

## Repository

| File | Purpose |
| --- | --- |
| [`SPEC.md`](SPEC.md) | The product spec (v1.3) and single source of truth |
| [`KICKOFF.md`](KICKOFF.md) | The prompt for the autonomous build: how to work, the definition of done, the final report |
| [`.claude/`](.claude) | Claude Code setup for the build: Claude Opus 5.5 at `high` effort, plus two Claude Fable 5.2 agents that review each slice against the spec and take over stuck slices |

The build adds `PLAN.md` (slices mapped to requirement IDs), `DECISIONS.md` (every choice the spec leaves open, every conflict and every retuned constant), `REPORT.md` (results and known gaps), `docs/LICENSES.md`, `docs/STATE.md`, and the source tree recommended in SPEC §14: `core/`, `plugin/`, `ui/`, `web/`, `tests/`, `banks/`, `tools/` and `third_party/JUCE`.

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

Every acceptance criterion in SPEC §13 becomes an automated test with its ID (for example `AC-E8.1`) in the test name. Core criteria run natively and under WASM with identical expectations. Most criteria run locally. The macOS and Windows builds, AU, the cross-OS comparison of the golden renders and the benchmark thresholds run only in CI on GitHub Actions.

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
