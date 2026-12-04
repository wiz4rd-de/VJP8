# Decisions

Every choice the spec leaves open (SPEC §14), every gap filled under the KICKOFF rule, every conflict between parts of the spec, and every retuned D constant. Each entry names the spec section it relates to.

## D-001 Build environment is macOS arm64 (SPEC §13 "Where criteria run")

The build machine is macOS 26 on arm64, not Linux x64. By §13 the macOS criteria move from the CI list to the local list: the macOS build, AU and its pluginval run, and VST3 pluginval on macOS run locally. The Linux-only parts (the Ubuntu build, VST3 under xvfb, the Linux native goldens of AC-E1.3) cannot run on this machine and move to CI. AC-E1.3's local check is macOS native against WASM, bit for bit; the cross-OS comparison stays in CI.

## D-002 Vendored Catch2 and the licence check scope (R-L2, R-L3)

Catch2 v3.9.1 is vendored as its amalgamated sources in `third_party/catch2/` (BSL-1.0), so a clean checkout builds without network access. The licence check treats everything under `third_party/` as third-party, like the JUCE submodule it contains.

## D-003 Own math functions (§9.4 Determinism, §14 Own math functions)

`core/jp/mathfn.h` implements exp2 (range reduction to |f| ≤ 0.5 and a degree-13 Taylor series of e^y, scaled with `ldexp`), log2 (`frexp` and the atanh series), sin/cos of a phase in cycles (folding to ±π/2 and a degree-21 Taylor series), and tanh (Taylor series below 0.0625, (e^{2x} − 1)/(e^{2x} + 1) above, ±1 beyond 20). They use only IEEE-exact operations in a fixed order, so the native and WASM builds agree bit for bit, and they are accurate to about 1e−14, far inside the pitch criteria.
