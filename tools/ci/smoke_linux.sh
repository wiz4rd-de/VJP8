#!/usr/bin/env bash
# Release smoke test of the published Linux package (SPEC §15.1): the Standalone starts under xvfb
# and runs for 10 s without error, and the VST3 passes pluginval at strictness 1.
# Usage: tools/ci/smoke_linux.sh <directory holding vsx8-<VERSION>-Ubuntu.zip>
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
packages="$(cd "$1" && pwd)"
version="$(tr -d '[:space:]' < "$root/VERSION")"
name="vsx8-${version}-Ubuntu"
zip="$(find "$packages" -name "$name.zip" | head -1)"
[ -n "$zip" ] || { echo "no $name.zip in $packages" >&2; exit 1; }

work="$(mktemp -d)"
xvfb_pid=""
cleanup() {
  if [ -n "$xvfb_pid" ]; then kill "$xvfb_pid" 2>/dev/null || true; fi
  rm -rf "$work"
}
trap cleanup EXIT
unzip -q "$zip" -d "$work"
app="$work/$name/VSX-8"
vst3="$work/$name/VSX-8.vst3"
[ -x "$app" ] || { echo "the package has no executable Standalone ($name/VSX-8)" >&2; exit 1; }
[ -d "$vst3" ] || { echo "the package has no VST3 ($name/VSX-8.vst3)" >&2; exit 1; }

echo "== Standalone: 10 s under xvfb"
# One Xvfb for the Standalone and pluginval, stopped on exit.
if [ -z "${DISPLAY:-}" ]; then
  Xvfb :97 -screen 0 1920x1080x24 >/dev/null 2>&1 &
  xvfb_pid=$!
  export DISPLAY=:97
  sleep 1
fi
mkdir -p "$work/state" "$work/home"
log="$work/standalone.log"
# A fresh HOME and state folder: first-run state, no saved devices (there is no audio device on the
# runner, so the app runs its core without audio, §9.4).
HOME="$work/home" VSX8_STATE_DIR="$work/state" "$app" >"$log" 2>&1 &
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
# JUCE quits its message loop on SIGINT, so the app shuts down normally and saves its state.
kill -INT "$pid"
code=""
for _ in $(seq 1 20); do
  if ! kill -0 "$pid" 2>/dev/null; then set +e; wait "$pid"; code=$?; set -e; break; fi
  sleep 0.5
done
cat "$log"
[ -n "$code" ] || { kill -KILL "$pid" 2>/dev/null || true; echo "the Standalone did not quit within 10 s" >&2; exit 1; }
[ "$code" = "0" ] || { echo "the Standalone quit with exit code $code" >&2; exit 1; }
# Crash and JUCE assertion texts only (GTK prints routine warnings that must not count).
if grep -Eq 'JUCE Assertion failure|Segmentation fault|core dumped|terminate called|Aborted' "$log"; then
  echo "the Standalone reported an error" >&2
  exit 1
fi
[ -f "$work/state/state.bin" ] || { echo "the Standalone did not save its state on quit" >&2; exit 1; }
echo "Standalone ran 10 s and quit cleanly."

echo "== VST3: pluginval at strictness 1"
VSX8_PLUGINVAL_STRICTNESS=1 "$root/tools/pluginval.sh" "$work" "$vst3"
