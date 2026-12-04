# Decisions

Every choice the spec leaves open (SPEC §14), every gap filled under the KICKOFF rule, every conflict between parts of the spec, and every retuned D constant. Each entry names the spec section it relates to.

## D-001 Build environment is macOS arm64 (SPEC §13 "Where criteria run")

The build machine is macOS 26 on arm64, not Linux x64. By §13 the macOS criteria move from the CI list to the local list: the macOS build, AU and its pluginval run, and VST3 pluginval on macOS run locally. The Linux-only parts (the Ubuntu build, VST3 under xvfb, the Linux native goldens of AC-E1.3) cannot run on this machine and move to CI. AC-E1.3's local check is macOS native against WASM, bit for bit; the cross-OS comparison stays in CI.

## D-002 Vendored Catch2 and the licence check scope (R-L2, R-L3)

Catch2 v3.9.1 is vendored as its amalgamated sources in `third_party/catch2/` (BSL-1.0), so a clean checkout builds without network access. The licence check excludes only what R-L3 lists (the JUCE submodule, `docs/`, `SPEC.md`, `KICKOFF.md`), so the vendored Catch2 sources are scanned too; they contain neither title.

## D-003 Own math functions (§9.4 Determinism, §14 Own math functions)

`core/jp/mathfn.h` implements exp2 (range reduction to |f| ≤ 0.5 and a degree-13 Taylor series of e^y, scaled with `ldexp`), log2 (`frexp` and the atanh series), sin/cos of a phase in cycles (folding to ±π/2 and a degree-21 Taylor series), and tanh (Taylor series below 0.0625, (e^{2x} − 1)/(e^{2x} + 1) above, ±1 beyond 20). They use only IEEE-exact operations in a fixed order, so the native and WASM builds agree bit for bit, and they are accurate to about 1e−14, far inside the pitch criteria.

## D-004 Build system: own CMake (§14 Build system details)

Plain CMake (≥ 3.25) instead of Pamplejuce: `vjp8_core` (and `vjp8_core_test`, the same sources with the test-build interface) in `core/`, the Catch2 suite in `tests/`, the JUCE plugin in `plugin/` when `VJP8_BUILD_PLUGIN=ON`, and a `vjp8_web` target that runs `web/build.sh` and the UI bundle when `VJP8_BUILD_WEB=ON`. Python 3 is required at configure time when tests are on, because the licence and branding checks (AC-L1.1, AC-L4.1, AC-L5.1) are Python unit tests run by `ctest`.

## D-005 CI structure (§15.1, §14)

- `ci.yml` (pull requests into `main`, and `workflow_dispatch`): `tag` (fails if `v<VERSION>` exists), `licence`, a `desktop` matrix (macOS 15 universal, Windows Server 2022 MSVC, Ubuntu 24.04 with webkit2gtk-4.1) and `wasm` (Ubuntu 24.04, emsdk 6.0.13 to match the local toolchain, Node 22). Each desktop job builds, runs `ctest`, pluginval, signs where the secrets exist (Developer ID signing and notarisation on macOS, signtool on Windows; the steps are skipped without the secrets), and uploads one archive; the wasm job runs the core tests under WASM, Vitest, Playwright and the WASM benchmark and uploads the web archive. The native benchmark threshold runs on the Ubuntu job.
- `release.yml` (push to `main`): finds the merged pull request from the commit, takes the most recent successful `CI` run whose head commit is the pull request's head commit (a `workflow_dispatch` re-run on that commit counts, since §15.1 provides it as a deliberate re-run), downloads its archives, publishes them as `v<VERSION>`, and smoke-tests the Linux and web packages. With no such run, or an existing tag, it fails before publishing.

## D-006 Local WASM runs use the installed Node (§13)

§13 names Node 22 for the WASM test runs. This machine has Node 26 (Homebrew) and emsdk's Node 24, and fetching Node 22 was not possible here, so local WASM runs use the installed Node; `tools/wasm_tests.sh` takes `VJP8_NODE` to select another binary. CI runs the WASM suite under Node 22. The engine uses no Node-version-dependent behaviour (pure WASM, own math functions), so the expectations are the same.
