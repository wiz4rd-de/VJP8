#!/usr/bin/env bash
# AC-PL1: downloads pluginval (GPL-3, a separate tool: never committed, never linked; SPEC R-L2) into
# tools/pluginval/ and validates the built plugin formats at strictness 5.
# Usage: tools/pluginval.sh <build dir> <format>... (formats: VST3 AU)
set -euo pipefail
cd "$(dirname "$0")/.."
build="$1"; shift
version="v1.0.4"
dir="tools/pluginval"
case "$(uname -s)" in
  Darwin) asset="pluginval_macOS.zip"; exe="$dir/pluginval.app/Contents/MacOS/pluginval" ;;
  Linux) asset="pluginval_Linux.zip"; exe="$dir/pluginval" ;;
  MINGW*|MSYS*|CYGWIN*) asset="pluginval_Windows.zip"; exe="$dir/pluginval.exe" ;;
  *) echo "unsupported platform" >&2; exit 1 ;;
esac
if [ ! -x "$exe" ]; then
  mkdir -p "$dir"
  curl -sSfL -o "$dir/pluginval.zip" "https://github.com/Tracktion/pluginval/releases/download/${version}/${asset}"
  (cd "$dir" && unzip -oq pluginval.zip && rm pluginval.zip)
fi
art="$build/plugin/VJP8_artefacts"
[ -d "$art/Release" ] && art="$art/Release"
status=0
for fmt in "$@"; do
  case "$fmt" in
    VST3) path="$art/VST3/VJP8.vst3" ;;
    AU) path="$HOME/Library/Audio/Plug-Ins/Components/VJP8.component" ;;
    *) echo "unknown format $fmt" >&2; exit 1 ;;
  esac
  echo "== pluginval strictness 5: $fmt ($path)"
  if ! "$exe" --strictness-level 5 --validate-in-process --output-dir "$build/pluginval-$fmt" --validate "$path"; then
    status=1
  fi
done
exit $status
