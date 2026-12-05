#!/usr/bin/env bash
# The WASM benchmark (SPEC §9.1): the same benchmark compiled with emcc, run in Node.
# Usage: tools/bench/run_wasm.sh [--enforce]   (with --enforce, fails above 60 % of real time)
set -euo pipefail
cd "$(dirname "$0")/../.."
if ! command -v emcc >/dev/null 2>&1 && [ -f "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" ]; then
  # shellcheck disable=SC1091
  source "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" >/dev/null 2>&1
fi
mkdir -p build-bench-wasm
sources=$(find core/jp core/assign core/panel core/files core/src -name '*.cpp' | sort)
# shellcheck disable=SC2086
em++ -std=c++17 -O3 -msimd128 -ffp-contract=off -fno-fast-math -Icore/include -Icore $sources tools/bench/bench.cpp \
  -sENVIRONMENT=node -sALLOW_MEMORY_GROWTH=1 -o build-bench-wasm/vjp8_bench.js
if [ "${1:-}" = "--enforce" ]; then node build-bench-wasm/vjp8_bench.js --enforce 0.60; else node build-bench-wasm/vjp8_bench.js; fi
