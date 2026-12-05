#!/usr/bin/env bash
# Release smoke test of the published Linux package (SPEC §15.1): the Standalone starts under xvfb
# and runs for 10 s without error, and the VST3 passes pluginval at strictness 1.
# Usage: tools/ci/smoke_linux.sh <directory holding vjp8-<VERSION>-Ubuntu.zip>
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
packages="$(cd "$1" && pwd)"
version="$(tr -d '[:space:]' < "$root/VERSION")"
name="vjp8-${version}-Ubuntu"
zip="$(find "$packages" -name "$name.zip" | head -1)"
[ -n "$zip" ] || { echo "no $name.zip in $packages" >&2; exit 1; }

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
unzip -q "$zip" -d "$work"
app="$work/$name/VJP8"
vst3="$work/$name/VJP8.vst3"
[ -x "$app" ] || { echo "the package has no executable Standalone ($name/VJP8)" >&2; exit 1; }
[ -d "$vst3" ] || { echo "the package has no VST3 ($name/VJP8.vst3)" >&2; exit 1; }

echo "== Standalone: 10 s under xvfb"
mkdir -p "$work/state" "$work/home"
log="$work/standalone.log"
# A fresh HOME and state folder: first-run state, no saved devices (there is no audio device on the
# runner, so the app runs its core without audio, §9.4).
HOME="$work/home" VJP8_STATE_DIR="$work/state" "$root/tools/ci/run_with_display.sh" "$app" >"$log" 2>&1 &
pid=$!
for _ in $(seq 1 10); do
  sleep 1
  if ! kill -0 "$pid" 2>/dev/null; then
    set +e; wait "$pid"; code=$?; set -e
    cat "$log"
    echo "the Standalone exited after less than 10 s (exit code $code)" >&2
    exit 1
  fi
done
# xvfb-run runs the app as a child: stop the whole process group of the wrapper.
pkill -TERM -P "$pid" 2>/dev/null || true
kill -TERM "$pid" 2>/dev/null || true
set +e; wait "$pid"; set -e
cat "$log"
if grep -Eiq 'segmentation fault|core dumped|terminate called|assertion|JUCE Assertion' "$log"; then
  echo "the Standalone reported an error" >&2
  exit 1
fi
[ -f "$work/state/state.bin" ] || { echo "the Standalone did not save its state on quit" >&2; exit 1; }
echo "Standalone ran 10 s and quit cleanly."

echo "== VST3: pluginval at strictness 1"
VJP8_PLUGINVAL_STRICTNESS=1 "$root/tools/ci/run_with_display.sh" "$root/tools/pluginval.sh" "$work" "$vst3"
