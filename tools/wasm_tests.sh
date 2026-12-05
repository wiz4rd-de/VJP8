#!/usr/bin/env bash
# Build the core test binary with Emscripten and run it in Node (SPEC §13: core
# criteria run natively and under WASM with identical expectations).
# Usage: tools/wasm_tests.sh [catch2 arguments...]
# VJP8_NODE selects the Node binary (CI: Node 22). The build directory build-wasm uses CMake's default
# generator (emcmake picks a Makefile or Ninja generator); set CMAKE_GENERATOR (e.g. Ninja) to choose
# another before build-wasm is first configured. VJP8_JOBS sets the parallel build level (default 4).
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
"${VJP8_NODE:-node}" build-wasm/tests/vjp8_tests.js --order decl "$@"
