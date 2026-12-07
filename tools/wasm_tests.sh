#!/usr/bin/env bash
# Build the core test binary with Emscripten and run it in Node (SPEC §13: core
# criteria run natively and under WASM with identical expectations).
# Usage: tools/wasm_tests.sh [catch2 arguments...]
# VJP8_NODE selects the Node binary (CI: Node 22). The build directory build-wasm uses CMake's default
# generator (emcmake picks a Makefile or Ninja generator); set CMAKE_GENERATOR (e.g. Ninja) to choose
# another before build-wasm is first configured. VJP8_JOBS sets the parallel build level (default 4).
# VJP8_WASM_SHARDS=N (default 1) runs the suite as N Catch2 shards in N Node processes side by side
# (tools/gate.sh): every test case still runs exactly once. Each shard's output follows in shard order,
# then one line with the summed counts; the exit status is non-zero if any shard failed.
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v emcc >/dev/null 2>&1; then
  if [ -f "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" ]; then
    # shellcheck disable=SC1091
    source "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" >/dev/null 2>&1
  fi
fi
command -v emcc >/dev/null || { echo "emcc not found: install and activate emsdk" >&2; exit 1; }
emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release -DVJP8_BUILD_TESTS=ON >/dev/null
cmake --build build-wasm --target vjp8_tests --parallel "${VJP8_JOBS:-4}"
shards="${VJP8_WASM_SHARDS:-1}"
if [ "$shards" -le 1 ]; then
  exec "${VJP8_NODE:-node}" build-wasm/tests/vjp8_tests.js --order decl "$@"
fi

out="build-wasm/shards"
rm -rf "$out"
mkdir -p "$out"
pids=""
i=0
while [ "$i" -lt "$shards" ]; do
  "${VJP8_NODE:-node}" build-wasm/tests/vjp8_tests.js --order decl --shard-count "$shards" --shard-index "$i" "$@" \
    > "$out/$i.log" 2>&1 &
  pids="$pids $!"
  i=$((i + 1))
done
rc=0
i=0
for pid in $pids; do
  if ! wait "$pid"; then rc=1; fi
  echo "=== shard $((i + 1)) of $shards"
  cat "$out/$i.log"
  i=$((i + 1))
done
# Catch2 ends a clean shard with "All tests passed (A assertions in T test cases)".
if [ "$rc" -eq 0 ]; then
  cat "$out"/*.log | tr -d '\033' | sed -e 's/\[[0-9;]*m//g' | sed -n 's/^All tests passed (\([0-9]*\) assertions\{0,1\} in \([0-9]*\) test cases\{0,1\})$/\1 \2/p' |
    awk -v n="$shards" '{ a += $1; t += $2; k++ }
      END { if (k != n) { print "wasm shards: " k + 0 " of " n " reported a clean end"; exit 1 }
            print "All tests passed (" a " assertions in " t " test cases, " n " shards)" }' || rc=1
else
  echo "wasm shards: at least one shard failed (see above)"
fi
exit "$rc"
