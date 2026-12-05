#!/usr/bin/env bash
# The native benchmark (SPEC §9.1). Usage: tools/bench/run_native.sh <build dir> [--enforce]
# With --enforce, fails above 20 % of real time (the CI threshold, defined for the GitHub runner).
set -euo pipefail
cd "$(dirname "$0")/../.."
build="${1:-build}"
cmake --build "$build" --target vjp8_bench --config Release >/dev/null
exe="$build/tools/bench/vjp8_bench"
[ -x "$exe" ] || exe="$build/tools/bench/Release/vjp8_bench.exe"
if [ "${2:-}" = "--enforce" ]; then "$exe" --enforce 0.20; else "$exe"; fi
