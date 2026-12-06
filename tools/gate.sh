#!/usr/bin/env bash
# The local gate: every check a change must pass before its pull request into develop, the same on
# both development machines (CLAUDE.md). CI runs the full matrix only on the pull request into main.
#
#   macOS:  tools/gate.sh
#   Linux:  tools/dev/docker.sh tools/gate.sh      (Ubuntu 24.04 image, tools/dev/Dockerfile)
#
# Steps: UI bundle, native build with plugin and tests, ctest (core, licence, plugin), pluginval
# (VST3; AU on macOS), the core tests under WASM, the web build, Vitest, svelte-check, Playwright.
# Each step's full output goes to build-gate-logs/<step>.log; the summary at the end names each
# step's result and the counts. Exit status 0 only when every step passed. A failed setup or build
# step skips the steps that depend on it. VJP8_JOBS sets the build parallelism (default: all cores).
# Benchmarks are not part of the gate (tools/bench/, report only).
set -uo pipefail
cd "$(dirname "$0")/.."

logs=build-gate-logs
jobs="${VJP8_JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)}"
export VJP8_JOBS="$jobs"
display=tools/ci/run_with_display.sh

# ---------------------------------------------------------------- preflight
missing=""
for c in cmake node npm python3 git; do command -v "$c" >/dev/null 2>&1 || missing="$missing $c"; done
if ! command -v emcc >/dev/null 2>&1 && [ ! -f "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" ]; then missing="$missing emcc(emsdk)"; fi
if [ "$(uname -s)" = Linux ] && [ -z "${DISPLAY:-}" ] && ! command -v xvfb-run >/dev/null 2>&1; then missing="$missing xvfb-run"; fi
if [ -n "$missing" ]; then
  echo "gate: missing:$missing" >&2
  [ "$(uname -s)" = Linux ] && echo "gate: on Linux run it in the image: tools/dev/docker.sh tools/gate.sh" >&2
  exit 2
fi
if [ ! -f third_party/JUCE/CMakeLists.txt ]; then
  echo "gate: the JUCE submodule is missing: git submodule update --init (on the host)" >&2
  exit 2
fi

rm -rf "$logs"
mkdir -p "$logs"
summary="$logs/summary.txt"
failed=0
blocked=""

plain() { tr -d '\033' < "$1" | sed -e 's/\[[0-9;]*m//g'; }

# run <name> <needs: - or a step name> <command...>
run() {
  local name="$1" needs="$2"
  shift 2
  if [ "$needs" != "-" ] && case " $blocked " in *" $needs "*) true ;; *) false ;; esac; then
    blocked="$blocked $name"
    printf '%-14s SKIPPED (needs %s)\n' "$name" "$needs" | tee -a "$summary"
    failed=1
    return
  fi
  if [ -t 1 ]; then printf '%-14s ...\r' "$name"; fi
  local t0=$SECONDS rc
  bash -c "$*" > "$logs/$name.log" 2>&1
  rc=$?
  local status=PASS
  if [ $rc -ne 0 ]; then status="FAIL (exit $rc)"; failed=1; blocked="$blocked $name"; fi
  printf '%-14s %-14s %4ss  %s\n' "$name" "$status" "$((SECONDS - t0))" "$(counts "$name")" | tee -a "$summary"
}

# The counts of a step's log, for the summary.
counts() {
  local f="$logs/$1.log"
  case "$1" in
    ctest|pluginval) plain "$f" | grep -E 'tests passed, [0-9]+ tests? failed out of' | tail -1 ;;
    wasm-tests) plain "$f" | grep -E 'All tests passed|^test cases:' | tail -1 ;;
    vitest) plain "$f" | grep -E '^ +Tests ' | tail -1 | sed -e 's/^ *//' ;;
    svelte-check) plain "$f" | grep -E 'svelte-check found' | tail -1 ;;
    e2e) plain "$f" | grep -E '^ +[0-9]+ (passed|failed|skipped|flaky)' | sed -e 's/^ *//' | tr '\n' ' ' ;;
  esac
}

echo "gate: $(uname -s) $(uname -m), $(git rev-parse --abbrev-ref HEAD) @ $(git rev-parse --short HEAD), jobs $jobs" | tee "$summary"

run ui          -           'npm ci --prefix ui && npm run build --prefix ui'
run configure   ui          'cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVJP8_BUILD_PLUGIN=ON -DVJP8_BUILD_TESTS=ON'
run build       configure   "cmake --build build --config Release --parallel $jobs"
run ctest       build       "$display ctest --test-dir build -C Release --output-on-failure -LE 'pluginval|benchmark'"
run pluginval   build       "$display ctest --test-dir build -C Release --output-on-failure -L pluginval"
run wasm-tests  -           'tools/wasm_tests.sh'
run web-build   -           'web/build.sh && npm run build --prefix ui'
run vitest      web-build   'npm test --prefix ui'
run svelte-check web-build  'npm run check --prefix ui'
run e2e         web-build   "$display npm run e2e --prefix ui"

if [ $failed -eq 0 ]; then
  echo "gate: PASS" | tee -a "$summary"
else
  echo "gate: FAIL (logs in $logs/)" | tee -a "$summary"
fi
exit $failed
