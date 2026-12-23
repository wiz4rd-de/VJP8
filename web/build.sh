#!/usr/bin/env bash
# Builds the web core (SPEC §15.2): vsx8_core plus web/worklet.cpp with Emscripten, producing
# ui/public/vsx8.wasm and its loader ui/public/vsx8.js. Emscripten 6 names the audio worklet
# environment "worklet" and adds it with -sAUDIO_WORKLET, so ENVIRONMENT lists web,worker (DECISIONS.md).
set -euo pipefail
cd "$(dirname "$0")/.."
if ! command -v emcc >/dev/null 2>&1; then
  if [ -f "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" ]; then
    # shellcheck disable=SC1091
    source "${EMSDK:-$HOME/emsdk}/emsdk_env.sh" >/dev/null 2>&1
  fi
fi
command -v emcc >/dev/null || { echo "emcc not found: install and activate emsdk" >&2; exit 1; }
mkdir -p ui/public build-web
VERSION="$(tr -d '[:space:]' < VERSION)"
FLAGS=(-std=c++17 -O3 -msimd128 -ffp-contract=off -fno-fast-math -sWASM_WORKERS
       "-DVSX8_VERSION_STRING=\"$VERSION\"" -Icore/include -Icore)
NEWEST_HEADER=$(find core web -name '*.h' -print0 | xargs -0 ls -t | head -1)
OBJS=()
while IFS= read -r src; do
  obj="build-web/$(echo "$src" | tr '/' '_').o"
  if [ ! -f "$obj" ] || [ "$src" -nt "$obj" ] || [ "$NEWEST_HEADER" -nt "$obj" ]; then
    em++ "${FLAGS[@]}" -c "$src" -o "$obj"
  fi
  OBJS+=("$obj")
done < <( (find core/jp core/assign core/panel core/files core/src -name '*.cpp'; echo web/worklet.cpp) | sort)
EXPORTS=_malloc,_free,_vsx8_init,_vsx8_load_state,_vsx8_save_state,_vsx8_state_size,_vsx8_model_gen,_vsx8_ui,_vsx8_midi_presets,_vsx8_view,_vsx8_events,_vsx8_start_audio,_vsx8_fallback_tick,_vsx8_audio_blocks
RUNTIME=ccall,cwrap,UTF8ToString,stringToUTF8,lengthBytesUTF8,HEAPU8,emscriptenRegisterAudioObject,emscriptenGetAudioObject
em++ -O3 -msimd128 -sAUDIO_WORKLET -sWASM_WORKERS -sENVIRONMENT=web,worker \
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORT_NAME=createVsx8 -sINITIAL_MEMORY=64MB -sSTACK_SIZE=1MB \
  -sEXPORTED_FUNCTIONS="$EXPORTS" -sEXPORTED_RUNTIME_METHODS="$RUNTIME" \
  "${OBJS[@]}" -o ui/public/vsx8.js
ls -l ui/public/vsx8.*
