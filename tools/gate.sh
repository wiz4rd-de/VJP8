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
#
# Three tracks run side by side once their inputs exist: the WASM core tests (from the start), the
# native tests (ctest -j, then pluginval) and the web steps (web build, Vitest, svelte-check,
# Playwright). The web track waits for the native build, because the web build rewrites ui/dist,
# which the plugin build embeds. The core Catch2 suite runs as VJP8_TEST_SHARDS shards natively and
# under WASM (default: half the cores); every test case still runs exactly once.
# Benchmarks are not part of the gate (tools/bench/, report only).
set -uo pipefail
cd "$(dirname "$0")/.."

logs=build-gate-logs
jobs="${VJP8_JOBS:-$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)}"
export VJP8_JOBS="$jobs"
shards="${VJP8_TEST_SHARDS:-$(( jobs / 2 > 1 ? jobs / 2 : 1 ))}"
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
blocked=""
status="$logs/status"
mkdir -p "$status"

plain() { tr -d '\033' < "$1" | sed -e 's/\[[0-9;]*m//g'; }

# run <name> <needs: - or a step name> <command...>
# Writes the step's summary line to $logs/status/<name> and prints it when the step ends. Steps that
# run side by side are in separate subshells, so `blocked` only reaches steps started after it is set.
run() {
  local name="$1" needs="$2"
  shift 2
  local line
  if [ "$needs" != "-" ] && case " $blocked " in *" $needs "*) true ;; *) false ;; esac; then
    blocked="$blocked $name"
    line="$(printf '%-14s SKIPPED (needs %s)' "$name" "$needs")"
    echo "$line" > "$status/$name"
    echo "$line"
    return
  fi
  local t0=$SECONDS rc
  bash -c "$*" > "$logs/$name.log" 2>&1
  rc=$?
  local result=PASS
  if [ $rc -ne 0 ]; then result="FAIL (exit $rc)"; blocked="$blocked $name"; fi
  line="$(printf '%-14s %-14s %4ss  %s' "$name" "$result" "$((SECONDS - t0))" "$(counts "$name")")"
  echo "$line" > "$status/$name"
  echo "$line"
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

header="gate: $(uname -s) $(uname -m), $(git rev-parse --abbrev-ref HEAD) @ $(git rev-parse --short HEAD), jobs $jobs, shards $shards"
echo "$header"
t_start=$SECONDS

run ui          -           'npm ci --prefix ui && npm run build --prefix ui'
( run wasm-tests - "VJP8_WASM_SHARDS=$shards tools/wasm_tests.sh" ) &
track_wasm=$!
run configure   ui          "cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DVJP8_BUILD_PLUGIN=ON -DVJP8_BUILD_TESTS=ON -DVJP8_TEST_SHARDS=$shards"
run build       configure   "cmake --build build --config Release --parallel $jobs"
(
  run ctest     build       "$display ctest --test-dir build -C Release --output-on-failure -j $jobs -LE 'pluginval|benchmark'"
  run pluginval build       "$display ctest --test-dir build -C Release --output-on-failure -L pluginval"
) &
track_native=$!
(
  run web-build -           'web/build.sh && npm run build --prefix ui'
  run vitest    web-build   'npm test --prefix ui'
  run svelte-check web-build 'npm run check --prefix ui'
  run e2e       web-build   "$display npm run e2e --prefix ui"
) &
track_web=$!
wait $track_wasm $track_native $track_web

# The summary, in step order.
failed=0
{
  echo "$header"
  for name in ui configure build ctest pluginval wasm-tests web-build vitest svelte-check e2e; do
    if [ -f "$status/$name" ]; then
      cat "$status/$name"
      [ "$(awk '{ print $2 }' "$status/$name")" = PASS ] || failed=1
    else
      printf '%-14s %s\n' "$name" "NOT RUN"
      failed=1
    fi
  done
  if [ $failed -eq 0 ]; then
    echo "gate: PASS in $((SECONDS - t_start))s"
  else
    echo "gate: FAIL in $((SECONDS - t_start))s (logs in $logs/)"
  fi
} > "$summary"
echo
cat "$summary"
exit $failed
