#!/usr/bin/env bash
# AC-PL1: downloads pluginval (GPL-3, a separate tool: never committed, never linked; SPEC R-L2) into
# tools/pluginval/ and validates the built plugin formats at strictness 5.
# Usage: tools/pluginval.sh <build dir> <format>...
#   format: VST3 or AU (the build's plugins), or the absolute path of a .vst3 or .component bundle
#   VSX8_PLUGINVAL_STRICTNESS overrides the strictness (the release smoke test uses 1, SPEC §15.1).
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
  # GitHub's Windows runner image dropped unzip from Git Bash (Dec 2026); Python unpacks there.
  if command -v unzip >/dev/null 2>&1; then
    (cd "$dir" && unzip -oq pluginval.zip)
  else
    py="$(command -v python3 || command -v python)"
    (cd "$dir" && "$py" -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extractall(".")' pluginval.zip)
  fi
  rm "$dir/pluginval.zip"
fi
art="$build/plugin/VSX8_artefacts"
[ -d "$art/Release" ] && art="$art/Release"
strictness="${VSX8_PLUGINVAL_STRICTNESS:-5}"
status=0
for fmt in "$@"; do
  case "$fmt" in
    VST3) path="$art/VST3/VSX-8.vst3" ;;
    AU) path="$HOME/Library/Audio/Plug-Ins/Components/VSX-8.component" ;;
    *.vst3|*.component) path="$fmt"; fmt="$(basename "$fmt")" ;;
    *) echo "unknown format $fmt" >&2; exit 1 ;;
  esac
  echo "== pluginval strictness $strictness: $fmt ($path)"
  if ! "$exe" --strictness-level "$strictness" --validate-in-process --output-dir "$build/pluginval-$fmt" --validate "$path"; then
    status=1
  fi
done
exit $status
